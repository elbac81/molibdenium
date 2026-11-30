#include "Oitava.h"

namespace fx
{
namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    // Para -pi..pi. É o fmod (p + pi, 2 pi) de float, sem o fmod (lento), com o mesmo resultado:
    // o resto da divisão calcula-se em double, onde o produto e a subtração são exatos.
    float wrapPhase (float p)
    {
        const float s = p + juce::MathConstants<float>::pi;
        const double dois = (double) twoPi;
        float r = (float) ((double) s - dois * std::trunc ((double) s / dois));
        if (r < 0.0f)
            r += twoPi;
        return r - juce::MathConstants<float>::pi;
    }
}

// --- Natural ---

void NaturalOctave::prepare (double sampleRate, double newRatio)
{
    rate = sampleRate;
    ratio = newRatio;
    pitch.prepare (sampleRate);
    int size = 1;
    while (size < (int) (sampleRate * 0.25))   // 250 ms de memória chegam para notas até 30 Hz
        size <<= 1;
    ring.assign ((size_t) size, 0.0f);
    mask = size - 1;
    minDelay = juce::jmax (32, (int) (0.002 * sampleRate));
    reset();
}

void NaturalOctave::reset()
{
    std::fill (ring.begin(), ring.end(), 0.0f);
    pitch.reset();
    written = 0;
    // A oitava acima lê mais depressa do que se escreve: começa com folga para trás.
    readPos = -(double) minDelay - (ratio > 1.0 ? 0.015 * rate : 0.0);
    nextPos = 0.0;
    fading = false;
    fadePos = 0;
}

float NaturalOctave::read (double position) const
{
    const auto i = (juce::int64) std::floor (position);
    const float frac = (float) (position - (double) i);
    const float a = ring[(size_t) (i & mask)], b = ring[(size_t) ((i + 1) & mask)];
    return a + frac * (b - a);
}

float NaturalOctave::process (float x)
{
    ring[(size_t) (written & mask)] = x;
    pitch.push (x);

    // Período da nota; sem nota (silêncio, ruído), um período fixo de 10 ms.
    const float hz = pitch.getHz();
    const double period = hz > 0.0f ? rate / hz : rate * 0.01;

    float y = readPos >= 0.0 ? read (readPos) : 0.0f;
    if (fading)
    {
        const float f = ((float) fadePos + 0.5f) / (float) fadeLength;
        y += f * ((nextPos >= 0.0 ? read (nextPos) : 0.0f) - y);
        nextPos += ratio;
    }
    readPos += ratio;
    if (fading && ++fadePos >= fadeLength)
    {
        readPos = nextPos;
        fading = false;
    }
    ++written;

    const double delay = (double) written - readPos;
    const int fadeWanted = juce::jlimit (32, (int) (0.02 * rate), (int) (period * 0.5));
    if (ratio < 1.0)
    {
        // A leitura ficou um período para trás: salta um período para a frente, com transição.
        if (! fading && delay > minDelay + period + fadeWanted)
        {
            nextPos = readPos + period;
            fadeLength = fadeWanted;
            fadePos = 0;
            fading = true;
        }
        if (delay > (double) mask - 4.0)   // nunca acontece com notas de guitarra; por segurança
            readPos = (double) written - minDelay;
    }
    else
    {
        // A leitura vai apanhar a escrita: salta para trás um número inteiro de períodos (pelo
        // menos 15 ms, para não estar sempre a saltar). Durante a transição, a leitura atual
        // aproxima-se (ratio - 1) amostras por amostra: começa com folga para isso.
        const int fade = juce::jmin (fadeWanted, (int) (0.01 * rate));
        if (! fading && delay < minDelay + fade * (ratio - 1.0) + 1.0)
        {
            nextPos = readPos - period * std::ceil (0.015 * rate / period);
            fadeLength = fade;
            fadePos = 0;
            fading = true;
        }
        if (delay < 1.0 || delay > (double) mask - 4.0)   // por segurança
        {
            readPos = (double) written - minDelay - 0.015 * rate;
            fading = false;
        }
    }
    return y;
}

// --- Acordes (phase vocoder) ---

void ChordOctave::prepare (double sampleRate, double windowSeconds, int padding, float newRatio, float ratio2)
{
    rate = sampleRate;
    numVoices = ratio2 > 0.0f ? 2 : 1;
    voices[0].ratio = newRatio;
    voices[1].ratio = ratio2 > 0.0f ? ratio2 : newRatio;
    // A janela pode ter qualquer tamanho (múltiplo de 4, para o salto ser um quarto dela).
    size = juce::jmax (256, juce::roundToInt (windowSeconds * sampleRate / 4.0) * 4);
    hop = size / 4;
    // A FFT é pelo menos 4 vezes maior do que a janela (o resto são zeros): a grelha de
    // frequências fica mais fina, e cada pico pode descer para quase a frequência exata. Com a
    // grelha normal, o erro de até meio "bin" separava pior os acordes. Não muda o atraso.
    int order = 1;
    while ((1 << order) < size * padding)
        ++order;
    fftSize = 1 << order;
    bins = fftSize / 2 + 1;
    fft = std::make_unique<juce::dsp::FFT> (order);
    lobeBins = juce::roundToInt (2.0f * (float) fftSize / (float) size);   // meia largura do lóbulo da janela

    window.resize ((size_t) size);
    for (int i = 0; i < size; ++i)   // Hann periódica
        window[(size_t) i] = 0.5f - 0.5f * std::cos (twoPi * (float) i / (float) size);
    // Janelas de Hann na análise e na síntese, sobrepostas a 75 %: a soma dos quadrados é 1,5.
    normalise = 1.0f / 1.5f;
    minFrequency = twoPi * 45.0f / (float) sampleRate;   // abaixo do Mi grave em drop C: ruído

    inRing.assign ((size_t) size, 0.0f);
    buffer.assign ((size_t) fftSize * 2, 0.0f);
    phaseFrame.assign ((size_t) bins, -10);
    for (auto* v : { &magnitude, &phase, &previousPhase, &frequency })
        v->assign ((size_t) bins, 0.0f);
    spectrum.assign ((size_t) bins, {});
    both.assign (numVoices > 1 ? (size_t) fftSize : 0, {});
    peakBins.reserve ((size_t) bins);
    for (auto& voice : voices)
    {
        voice.outAcc.assign ((size_t) size, 0.0f);
        voice.shifted.assign ((size_t) bins, {});
        voice.peaks.reserve ((size_t) bins);
        voice.previousPeaks.reserve ((size_t) bins);
    }
    reset();
}

void ChordOctave::reset()
{
    std::fill (inRing.begin(), inRing.end(), 0.0f);
    std::fill (previousPhase.begin(), previousPhase.end(), 0.0f);
    std::fill (phaseFrame.begin(), phaseFrame.end(), -10);
    frameCount = 0;
    for (auto& voice : voices)
    {
        std::fill (voice.outAcc.begin(), voice.outAcc.end(), 0.0f);
        voice.peaks.clear();
        voice.previousPeaks.clear();
    }
    hopCount = inPos = outPos = 0;
}

void ChordOctave::processFrame()
{
    // Análise: os últimos 'size' valores (inPos aponta para o mais antigo), com janela. Em dois
    // bocados, sem o resto da divisão em cada amostra.
    const int first = size - inPos;
    for (int i = 0; i < first; ++i)
        buffer[(size_t) i] = inRing[(size_t) (inPos + i)] * window[(size_t) i];
    for (int i = first; i < size; ++i)
        buffer[(size_t) i] = inRing[(size_t) (i - first)] * window[(size_t) i];
    std::fill (buffer.begin() + size, buffer.end(), 0.0f);
    fft->performRealOnlyForwardTransform (buffer.data(), true);

    // 'magnitude' guarda o quadrado da magnitude (sem raiz quadrada: só se compara e se usa o
    // logaritmo, que dá o mesmo resultado na interpolação).
    ++frameCount;
    float loudest = 0.0f;
    for (int k = 0; k < bins; ++k)
    {
        const std::complex<float> c (buffer[(size_t) (2 * k)], buffer[(size_t) (2 * k + 1)]);
        spectrum[(size_t) k] = c;
        magnitude[(size_t) k] = std::norm (c);
        loudest = juce::jmax (loudest, magnitude[(size_t) k]);
    }
    const float threshold = loudest * 1.0e-6f + 1.0e-18f;   // -60 dB

    // Fase e frequência instantânea (pela diferença de fase desde a janela anterior) só nos bins
    // com som: são as contas mais caras, e os bins abaixo do limiar nunca são picos.
    for (int k = 0; k < bins; ++k)
    {
        if (magnitude[(size_t) k] <= threshold)
            continue;
        const float ph = std::arg (spectrum[(size_t) k]);
        const bool continuous = phaseFrame[(size_t) k] == frameCount - 1;
        const float binFrequency = twoPi * (float) k / (float) fftSize;   // rad/amostra
        const float deviation = wrapPhase (ph - previousPhase[(size_t) k] - binFrequency * (float) hop);
        frequency[(size_t) k] = continuous ? binFrequency + deviation / (float) hop : -1.0f;   // -1: desconhecida
        previousPhase[(size_t) k] = ph;
        phaseFrame[(size_t) k] = frameCount;
    }

    // Picos do espetro (um por harmónico de cada nota). Um pico tem de ser o maior em +-2 bins
    // da grelha normal: assim os lóbulos laterais da janela não contam como picos.
    peakBins.clear();
    const int reach = lobeBins;
    const int firstBin = juce::jmax (reach, (int) std::ceil (minFrequency * (float) fftSize / twoPi));
    for (int k = firstBin; k < bins - reach; ++k)
    {
        const float m = magnitude[(size_t) k];
        if (m <= threshold)
            continue;
        bool isPeak = true;
        for (int j = 1; j <= reach && isPeak; ++j)
            isPeak = m > magnitude[(size_t) (k - j)] && m >= magnitude[(size_t) (k + j)];
        if (isPeak)
            peakBins.push_back (k);
    }

    for (int v = 0; v < numVoices; ++v)
        shiftVoice (v);

    // Síntese: FFT inversa, janela e soma com as janelas vizinhas.
    if (numVoices == 1)
    {
        const auto& shifted = voices[0].shifted;
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        for (int k = 0; k < bins; ++k)
        {
            buffer[(size_t) (2 * k)] = shifted[(size_t) k].real();
            buffer[(size_t) (2 * k + 1)] = shifted[(size_t) k].imag();
        }
        fft->performRealOnlyInverseTransform (buffer.data());
        auto& outAcc = voices[0].outAcc;
        for (int i = 0; i < size; ++i)
            outAcc[(size_t) ((outPos + i) % size)] += buffer[(size_t) i] * window[(size_t) i] * normalise;
        return;
    }

    // Duas vozes numa só FFT inversa: o espetro de um sinal real é simétrico (hermitiano), e a
    // inversa de A + i·B dá a onda de A na parte real e a de B na imaginária. A parte imaginária
    // do bin 0 e do de Nyquist não conta para a onda (como na inversa real do JUCE).
    const auto& a = voices[0].shifted;
    const auto& b = voices[1].shifted;
    const int half = fftSize / 2;
    both[0] = { a[0].real(), b[0].real() };
    both[(size_t) half] = { a[(size_t) half].real(), b[(size_t) half].real() };
    for (int k = 1; k < half; ++k)
    {
        const auto& x = a[(size_t) k];
        const auto& y = b[(size_t) k];
        both[(size_t) k] = { x.real() - y.imag(), x.imag() + y.real() };              // A + iB
        both[(size_t) (fftSize - k)] = { x.real() + y.imag(), y.real() - x.imag() };  // conj(A) + i·conj(B)
    }
    auto* out = reinterpret_cast<std::complex<float>*> (buffer.data());
    fft->perform (both.data(), out, true);
    auto& accA = voices[0].outAcc;
    auto& accB = voices[1].outAcc;
    const int ate = size - outPos;   // em dois bocados, sem o resto da divisão
    for (int i = 0; i < size; ++i)
    {
        const int j = i < ate ? outPos + i : i - ate;
        const float w = window[(size_t) i] * normalise;
        accA[(size_t) j] += out[i].real() * w;
        accB[(size_t) j] += out[i].imag() * w;
    }
}

void ChordOctave::shiftVoice (int v)
{
    auto& voice = voices[v];
    auto& peaks = voice.peaks;
    auto& previousPeaks = voice.previousPeaks;
    auto& shifted = voice.shifted;
    const float ratio = voice.ratio;
    peaks.clear();
    for (const int k : peakBins)
        peaks.push_back ({ k, 0.0f });

    // Cada pico, com a sua região, desce para metade da frequência (ou sobe para o dobro). A
    // rotação de fase de cada pico continua a do pico mais próximo da janela anterior, para a
    // onda sintetizada não ter saltos de fase (Laroche e Dolson).
    // Ao descer uma oitava, os picos ficam com metade da distância entre eles: se cada um levasse
    // a região toda (até meio caminho do vizinho), as regiões ficavam sobrepostas e interferiam
    // (o volume tremia). Cada região vai só até um quarto da distância aos vizinhos, e depois
    // da descida encostam sem se sobrepor. Ao subir, os picos afastam-se: cada região pode ir até
    // meio caminho do vizinho.
    std::fill (shifted.begin(), shifted.end(), std::complex<float> {});
    size_t previousIndex = 0;
    const int lobe = lobeBins;   // meia largura do lóbulo principal da janela, em bins finos
    const int partes = ratio < 1.0f ? 4 : 2;
    for (size_t i = 0; i < peaks.size(); ++i)
    {
        const int p = peaks[i].bin;
        const int left = i == 0 ? lobe : juce::jmin (lobe, (p - peaks[i - 1].bin - 1) / partes);
        const int right = i + 1 == peaks.size() ? lobe : juce::jmin (lobe, (peaks[i + 1].bin - p - 1) / partes);
        const int lo = juce::jmax (0, p - left), hi = juce::jmin (bins - 1, p + right);

        float rotation = 0.0f;
        while (previousIndex + 1 < previousPeaks.size()
               && std::abs (previousPeaks[previousIndex + 1].bin - p) <= std::abs (previousPeaks[previousIndex].bin - p))
            ++previousIndex;
        const bool continues = previousIndex < previousPeaks.size() && std::abs (previousPeaks[previousIndex].bin - p) <= lobeBins;
        if (continues)
            rotation = previousPeaks[previousIndex].rotation;

        // Frequência do pico: pela diferença de fase desde a janela anterior (precisa) quando o
        // pico já lá estava; num pico novo (o ataque de uma nota) a janela anterior não tem nada
        // a ver, e usa-se a forma do pico (interpolação parabólica do logaritmo da magnitude).
        float w = frequency[(size_t) p];
        if (! continues || w < 0.0f)
        {
            const float a = std::log (magnitude[(size_t) p - 1] + 1.0e-20f), b = std::log (magnitude[(size_t) p] + 1.0e-20f),
                        c = std::log (magnitude[(size_t) p + 1] + 1.0e-20f);
            const float den = a - 2.0f * b + c;
            const float delta = std::abs (den) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den) : 0.0f;
            w = twoPi * ((float) p + delta) / (float) fftSize;
        }
        const float target = ratio * w;
        if (target >= juce::MathConstants<float>::pi * 0.98f)
            continue;   // a oitava acima passaria do limite de Nyquist: este harmónico fica de fora
        const int targetBin = juce::roundToInt (target * (float) fftSize / twoPi);
        const int shift = p - targetBin;
        rotation = wrapPhase (rotation + (float) hop * (target - w));
        peaks[i].rotation = rotation;

        const std::complex<float> turn (std::cos (rotation), std::sin (rotation));
        for (int k = juce::jmax (lo, shift), end = juce::jmin (hi, bins - 1 + shift); k <= end; ++k)
            shifted[(size_t) (k - shift)] += spectrum[(size_t) k] * turn;
    }
    std::swap (peaks, previousPeaks);
}

// --- Polifónico por sub-bandas (ERB-PS2) ---

namespace
{
    // Passa-baixo FIR de fase linear (seno cardinal com janela de Kaiser, beta 7: ~70 dB).
    std::vector<float> passaBaixoKaiser (int taps, double corte, double taxa, double ganho)
    {
        std::vector<float> h ((size_t) taps);
        const double beta = 7.0, meio = 0.5 * (taps - 1), fc = corte / taxa;
        auto bessel0 = [] (double x)
        {
            double soma = 1.0, termo = 1.0;
            for (int k = 1; k < 30; ++k)
            {
                termo *= (x * 0.5 / k) * (x * 0.5 / k);
                soma += termo;
            }
            return soma;
        };
        double total = 0.0;
        for (int i = 0; i < taps; ++i)
        {
            const double t = i - meio;
            const double sinc = t == 0.0 ? 2.0 * fc : std::sin (juce::MathConstants<double>::twoPi * fc * t) / (juce::MathConstants<double>::pi * t);
            const double r = t / juce::jmax (1.0, meio);
            const double w = bessel0 (beta * std::sqrt (juce::jmax (0.0, 1.0 - r * r))) / bessel0 (beta);
            h[(size_t) i] = (float) (sinc * w);
            total += sinc * w;
        }
        for (auto& v : h)
            v = (float) (v * ganho / total);
        return h;
    }
}

void PolyOctave::prepare (double sampleRate)
{
    rate = sampleRate;
    fator = juce::jmax (1, (int) std::lround (sampleRate / 12000.0));
    taxaInterna = sampleRate / fator;

    // Antes de descer: passa até 2,5 kHz e corta o que se dobraria sobre as bandas (de taxa
    // interna - 2,2 kHz para cima). Depois de subir: as vozes vão até ~3,4 kHz (a oitava acima da
    // banda mais alta) e as imagens começam em taxa interna - 3,4 kHz. Filtros curtos: juntos
    // atrasam ~0,8 ms a 48 kHz.
    auto numTaps = [sampleRate] (double transicao)
    {
        const int n = (int) std::ceil (64.0 / (2.285 * juce::MathConstants<double>::twoPi * transicao / sampleRate)) + 1;
        return n | 1;
    };
    if (fator > 1)
    {
        const double paraDesce = taxaInterna - 2200.0, paraSobe = taxaInterna - 3400.0;
        desceH = passaBaixoKaiser (numTaps (juce::jmax (1000.0, paraDesce - 2500.0)), 0.5 * (2500.0 + paraDesce), sampleRate, 1.0);
        sobeH = passaBaixoKaiser (numTaps (juce::jmax (1000.0, paraSobe - 3400.0)), 0.5 * (3400.0 + paraSobe), sampleRate, (double) fator);
    }
    else
    {
        desceH = { 1.0f };
        sobeH = { 1.0f };
    }
    desceX.assign (desceH.size() * 2, 0.0f);
    // A subida em fases: sobeTaps coeficientes por fase, das amostras internas mais recentes.
    sobeTaps = (int) ((sobeH.size() + (size_t) fator - 1) / (size_t) fator);
    sobeH.resize ((size_t) (sobeTaps * fator), 0.0f);
    for (auto& v : sobeV)
        v.assign ((size_t) sobeTaps * 2, 0.0f);
    latencia = (int) (desceH.size() / 2 + sobeH.size() / 2);

    // As bandas (a disposição do terrarium-poly-octave): centros em 480 x 2^(0,027 n) - 420 Hz
    // (n = 0..79: 60 Hz a 1,7 kHz, quase lineares nos graves, exponenciais nos agudos), largura
    // a distância às vizinhas (média harmónica). Cada uma é o passa-baixo de 2.ª ordem do
    // "Audio EQ Cookbook" (R. Bristow-Johnson) com corte em metade da largura, deslocado para o
    // centro (A. Noga, "Complex band-pass filters for analytic signal generation", 2001).
    auto centro = [] (double n) { return 480.0 * std::pow (2.0, 0.027 * n) - 420.0; };
    for (int k = 0; k < numBands; ++k)
    {
        const double f0 = centro (k - 1), f1 = centro (k), f2 = centro (k + 1);
        // (A largura é 1,2 vezes a do terrarium: a oitava abaixo chega ~1 ms mais cedo e os acordes
        // separam-se igual; a oitava acima fica um pouco mais áspera.)
        const double a = f2 - f1, b = f1 - f0, largura = 1.2 * 2.0 * a * b / (a + b);
        const double w0 = juce::MathConstants<double>::pi * largura / taxaInterna;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double a0 = 1.0 + juce::MathConstants<double>::sqrt2 * sw * 0.5;
        const double g = (1.0 - cw) / (2.0 * a0);
        const std::complex<double> e1 = std::polar (1.0, juce::MathConstants<double>::twoPi * f1 / taxaInterna), e2 = e1 * e1;
        const auto D1 = e1 * 2.0 * g, D2 = e2 * g;
        const auto C1 = e1 * (-2.0 * cw / a0), C2 = e2 * ((1.0 - juce::MathConstants<double>::sqrt2 * sw * 0.5) / a0);
        d0[k] = (float) g;
        d1r[k] = (float) D1.real(); d1i[k] = (float) D1.imag();
        d2r[k] = (float) D2.real(); d2i[k] = (float) D2.imag();
        c1r[k] = (float) C1.real(); c1i[k] = (float) C1.imag();
        c2r[k] = (float) C2.real(); c2i[k] = (float) C2.imag();
    }
    reset();
}

void PolyOctave::reset()
{
    std::fill (desceX.begin(), desceX.end(), 0.0f);
    for (auto& v : sobeV)
        std::fill (v.begin(), v.end(), 0.0f);
    descePos = sobePos = 0;
    fase = 0;
    for (auto& v : vozes)
        v = 0.0f;
    for (int k = 0; k < numBands; ++k)
    {
        s1r[k] = s1i[k] = s2r[k] = s2i[k] = yi[k] = b1i[k] = 0.0f;
        sinal1[k] = sinal2[k] = 1.0f;
    }
}

void PolyOctave::bandas (float x, float& down1, float& up1, float& down2, bool comDown2)
{
    float somaAcima = 0.0f, somaAbaixo = 0.0f, somaAbaixo2 = 0.0f;
    for (int k = 0; k < numBands; ++k)
    {
        // O filtro complexo (forma direta II transposta; d0 é real).
        const float ar = s2r[k] + d0[k] * x, ai = s2i[k];
        s2r[k] = s1r[k] + d1r[k] * x - (c1r[k] * ar - c1i[k] * ai);
        s2i[k] = s1i[k] + d1i[k] * x - (c1r[k] * ai + c1i[k] * ar);
        s1r[k] = d2r[k] * x - (c2r[k] * ar - c2i[k] * ai);
        s1i[k] = d2i[k] * x - (c2r[k] * ai + c2i[k] * ar);

        // A fase passou por pi (a < 0 e b mudou de sinal): a oitava abaixo troca de sinal.
        const bool passou = ar < 0.0f && ((ai < 0.0f) != (yi[k] < 0.0f));
        sinal1[k] = passou ? -sinal1[k] : sinal1[k];
        yi[k] = ai;

        const float r2 = ar * ar + ai * ai;
        const float inv = r2 > 1.0e-30f ? 1.0f / std::sqrt (r2) : 0.0f;
        somaAcima += (ar * ar - ai * ai) * inv;   // fase x 2

        // Fase / 2: z x (z / |z|)^(-1/2), com c = cos (fase / 2) e d = sen (fase / 2) (o sinal de d é o de b).
        const float meioCos = 0.5f * ar * inv;
        const float c = std::sqrt (juce::jmax (0.0f, 0.5f + meioCos));
        const float d = std::copysign (std::sqrt (juce::jmax (0.0f, 0.5f - meioCos)), ai);
        const float er = sinal1[k] * (ar * c + ai * d), ei = sinal1[k] * (ai * c - ar * d);
        somaAbaixo += er;
        if (comDown2)
        {
            // A mesma conta sobre a oitava abaixo (complexa): duas oitavas abaixo.
            const bool passou2 = er < 0.0f && ((ei < 0.0f) != (b1i[k] < 0.0f));
            sinal2[k] = passou2 ? -sinal2[k] : sinal2[k];
            b1i[k] = ei;
            const float q2 = er * er + ei * ei;
            const float inv2 = q2 > 1.0e-30f ? 1.0f / std::sqrt (q2) : 0.0f;
            const float meio2 = 0.5f * er * inv2;
            const float c2 = std::sqrt (juce::jmax (0.0f, 0.5f + meio2));
            const float dd = std::copysign (std::sqrt (juce::jmax (0.0f, 0.5f - meio2)), ei);
            somaAbaixo2 += sinal2[k] * (er * c2 + ei * dd);
        }
    }
    down1 = somaAbaixo;
    up1 = somaAcima;
    down2 = somaAbaixo2;
}

void PolyOctave::process (float x, float& down1, float& up1, float* down2)
{
    // Descer de taxa: a entrada vai para o anel (em dobro); de 'fator' em 'fator' amostras, uma
    // amostra interna (o passa-baixo só se calcula nessas).
    const int nd = (int) desceH.size();
    desceX[(size_t) descePos] = x;
    desceX[(size_t) (descePos + nd)] = x;
    if (++descePos == nd)
        descePos = 0;
    if (++fase >= fator)
    {
        fase = 0;
        float u = 0.0f;
        const float* janela = desceX.data() + descePos;   // da mais antiga à mais recente
        for (int i = 0; i < nd; ++i)
            u += desceH[(size_t) (nd - 1 - i)] * janela[i];
        float a, b, c = 0.0f;
        bandas (u, a, b, c, down2 != nullptr);
        vozes[0] = a;
        vozes[1] = b;
        vozes[2] = c;
        // As vozes entram na subida (anel em dobro, da mais antiga à mais recente).
        for (int v = 0; v < 3; ++v)
        {
            sobeV[v][(size_t) sobePos] = vozes[v];
            sobeV[v][(size_t) (sobePos + sobeTaps)] = vozes[v];
        }
        if (++sobePos == sobeTaps)
            sobePos = 0;
    }
    // Subir de taxa (polifásico): a fase 'fase' usa os coeficientes fase, fase + fator, ...
    auto sobe = [this] (const std::vector<float>& anel)
    {
        const float* recentes = anel.data() + sobePos + sobeTaps - 1;   // a mais recente, para trás
        float y = 0.0f;
        for (int j = 0; j < sobeTaps; ++j)
            y += sobeH[(size_t) (fase + j * fator)] * recentes[-j];
        return y;
    };
    down1 = sobe (sobeV[0]);
    up1 = sobe (sobeV[1]);
    if (down2 != nullptr)
        *down2 = sobe (sobeV[2]);
}
}
