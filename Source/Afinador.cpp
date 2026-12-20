#include "Afinador.h"

namespace tuner
{
namespace
{
    // As afinações: o nome (em português; o Lingua traduz) e as cordas, da mais grave à 1.ª.
    // Só se junta no fim: o parâmetro guarda o número da escolha.
    struct Afinacao { const char* nome; std::vector<int> cordas; };
    const std::vector<Afinacao>& afinacoes()
    {
        static const std::vector<Afinacao> lista {
            { "Cromático",              {} },
            { "Padrão (Mi)",            { 40, 45, 50, 55, 59, 64 } },       // Mi Lá Ré Sol Si Mi
            { "Drop D (Ré)",            { 38, 45, 50, 55, 59, 64 } },       // Ré Lá Ré Sol Si Mi
            { "Meio tom abaixo",        { 39, 44, 49, 54, 58, 63 } },       // Mib Láb Réb Solb Sib Mib
            { "Um tom abaixo (Ré)",     { 38, 43, 48, 53, 57, 62 } },       // Ré Sol Dó Fá Lá Ré
            { "Drop C (Dó)",            { 36, 43, 48, 53, 57, 62 } },       // Dó Sol Dó Fá Lá Ré
            // v0.34
            { "Drop C# (Dó#)",          { 37, 44, 49, 54, 58, 63 } },       // Dó# Sol# Dó# Fá# Lá# Ré#
            { "DADGAD",                 { 38, 45, 50, 55, 57, 62 } },       // Ré Lá Ré Sol Lá Ré
            { "Open G (Sol)",           { 38, 43, 50, 55, 59, 62 } },       // Ré Sol Ré Sol Si Ré
            { "Open D (Ré)",            { 38, 45, 50, 54, 57, 62 } },       // Ré Lá Ré Fá# Lá Ré
            { "Open E (Mi)",            { 40, 47, 52, 56, 59, 64 } },       // Mi Si Mi Sol# Si Mi
            { "7 cordas (Si)",          { 35, 40, 45, 50, 55, 59, 64 } },   // Si Mi Lá Ré Sol Si Mi
            { "Baixo de 4 cordas",      { 28, 33, 38, 43 } },               // Mi Lá Ré Sol
            { "Baixo de 5 cordas",      { 23, 28, 33, 38, 43 } },           // Si Mi Lá Ré Sol
        };
        return lista;
    }
}

const juce::StringArray& tuningNames()
{
    static const juce::StringArray names = []
    {
        juce::StringArray n;
        for (const auto& a : afinacoes())
            n.add (juce::String::fromUTF8 (a.nome));
        return n;
    }();
    return names;
}

namespace
{
    // As cordas sem copiar (o analyse não reserva memória).
    const std::vector<int>& cordasDe (int tuning)
    {
        const auto& lista = afinacoes();
        return lista[(size_t) juce::jlimit (0, (int) lista.size() - 1, tuning)].cordas;
    }
}

std::vector<int> tuningStrings (int tuning)
{
    return cordasDe (tuning);
}

float lowestHz (int tuning, float referenceHz)
{
    // Uma quinta abaixo da corda mais grave (para a ler mesmo muito desafinada); no cromático,
    // 28 Hz (o Si grave do baixo de 5 cordas é 30,9 Hz).
    const auto& cordas = cordasDe (tuning);
    if (cordas.empty())
        return 28.0f;
    const float grave = referenceHz * std::pow (2.0f, (float) (cordas.front() - 69) / 12.0f);
    return juce::jlimit (25.0f, 60.0f, grave * 0.67f);
}

Reading readingFor (float hz, float referenceHz, int tuning)
{
    Reading r;
    if (hz <= 0.0f || referenceHz <= 0.0f)
        return r;
    const float note = 69.0f + 12.0f * std::log2 (hz / referenceHz);
    r.valid = true;
    r.hz = hz;
    r.midiNote = juce::roundToInt (note);

    // Com uma afinação: a corda mais próxima (e o desvio pode passar de 50 cents).
    const auto& strings = cordasDe (tuning);
    if (! strings.empty())
    {
        size_t best = 0;
        for (size_t i = 1; i < strings.size(); ++i)
            if (std::abs (note - (float) strings[i]) < std::abs (note - (float) strings[best]))
                best = i;
        r.midiNote = strings[best];
        r.string = (int) strings.size() - (int) best;
    }
    r.cents = 100.0f * (note - (float) r.midiNote);
    r.targetHz = referenceHz * std::pow (2.0f, (float) (r.midiNote - 69) / 12.0f);
    return r;
}

void PitchTracker::prepare (double sampleRate)
{
    rate = sampleRate;
    windowSize = juce::roundToInt (0.043 * sampleRate);    // ~2048 amostras a 48 kHz
    const int lagMax = (int) std::ceil (sampleRate / 25.0) + 2;   // até 25 Hz (ver lowestHz)
    // O que se lê de cada vez: 100 ms (para afinar a k períodos), e pelo menos uma janela
    // inteira com o atraso mais longo.
    span = juce::jmax (juce::roundToInt (0.1 * sampleRate), windowSize + lagMax + 2);
    int size = 1;
    while (size < 2 * span)
        size <<= 1;
    ring.assign ((size_t) size, 0.0f);
    work.assign ((size_t) span, 0.0f);
    energy.assign ((size_t) span + 1, 0.0);
    diff.assign ((size_t) lagMax + 2, 0.0f);
    int order = 1;
    while ((1 << order) < windowSize + lagMax + 2)
        ++order;
    fft = std::make_unique<juce::dsp::FFT> (order);
    fftA.assign ((size_t) (2 << order), 0.0f);
    fftB.assign ((size_t) (2 << order), 0.0f);
    written = 0;
}

void PitchTracker::push (const float* samples, int n)
{
    if (ring.empty())
        return;
    const auto mask = (juce::uint32) ring.size() - 1;
    auto w = written.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
        ring[(size_t) ((w + (juce::uint32) i) & mask)] = samples[i];
    written.store (w + (juce::uint32) n, std::memory_order_release);
}

float PitchTracker::yin (const float* x, int W, int maxTau, double sr, float& clarity)
{
    std::vector<float> scratch ((size_t) maxTau + 2, 0.0f);
    return yin (x, W, maxTau, sr, clarity, scratch.data());
}

float PitchTracker::yin (const float* x, int W, int maxTau, double sr, float& clarity, float* d)
{
    clarity = 0.0f;
    const int minTau = juce::jmax (2, (int) (sr / 1400.0));   // até ~1,4 kHz (bem acima do Mi agudo da 24.ª casa)

    // Função diferença e a sua versão normalizada pela média acumulada (os passos 2 e 3 do YIN).
    float running = 0.0f;
    d[0] = 1.0f;
    for (int tau = 1; tau <= maxTau + 1; ++tau)
    {
        // (v0.98, rapidez) Oito somas parciais em vez de uma: o compilador faz o ciclo em SIMD
        // (era 36 % do CPU com o Octaver ligado). Muda só o arredondamento (erro do float).
        float parcial[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
        const float* y = x + tau;
        int j = 0;
        for (; j + 8 <= W; j += 8)
            for (int k = 0; k < 8; ++k)
            {
                const float diff = x[j + k] - y[j + k];
                parcial[k] += diff * diff;
            }
        float sum = ((parcial[0] + parcial[1]) + (parcial[2] + parcial[3])) + ((parcial[4] + parcial[5]) + (parcial[6] + parcial[7]));
        for (; j < W; ++j)
        {
            const float diff = x[j] - y[j];
            sum += diff * diff;
        }
        running += sum;
        d[(size_t) tau] = running > 0.0f ? sum * (float) tau / running : 1.0f;
    }

    // Passo 4: o primeiro mínimo abaixo do limiar. Se nenhum passar, o mínimo absoluto.
    constexpr float threshold = 0.12f;
    int best = -1;
    for (int tau = minTau; tau <= maxTau; ++tau)
        if (d[(size_t) tau] < threshold)
        {
            while (tau + 1 <= maxTau && d[(size_t) tau + 1] < d[(size_t) tau])
                ++tau;
            best = tau;
            break;
        }
    if (best < 0)
    {
        best = minTau;
        for (int tau = minTau; tau <= maxTau; ++tau)
            if (d[(size_t) tau] < d[(size_t) best])
                best = tau;
        if (d[(size_t) best] > 0.35f)
            return 0.0f;   // nada que pareça uma nota
    }

    // Passo 5: interpolação parabólica à volta do mínimo, para precisão abaixo de uma amostra.
    double tau = best;
    if (best > 1 && best < maxTau + 1)
    {
        const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const double den = a - 2.0 * b + c;
        if (std::abs (den) > 1.0e-12)
            tau += 0.5 * (a - c) / den;
    }
    clarity = 1.0f - juce::jlimit (0.0f, 1.0f, d[(size_t) best]);
    return (float) (sr / tau);
}

// O passo grosso: o YIN com a função diferença feita pela FFT, d(t) = E0 + Et - 2 r(t), em que
// r é a correlação da janela com o sinal que vem a seguir. Devolve o período em amostras.
float PitchTracker::coarse (int W, int lag, int fim, float& clarity)
{
    clarity = 0.0f;
    const int L = W + lag + 2;
    const float* x = work.data() + fim - L;
    energy[0] = 0.0;
    for (int i = 0; i < L; ++i)
        energy[(size_t) i + 1] = energy[(size_t) i] + (double) x[i] * x[i];

    const int N = fft->getSize();
    std::fill (fftA.begin(), fftA.end(), 0.0f);
    std::fill (fftB.begin(), fftB.end(), 0.0f);
    std::copy (x, x + W, fftA.begin());
    std::copy (x, x + L, fftB.begin());
    fft->performRealOnlyForwardTransform (fftA.data());
    fft->performRealOnlyForwardTransform (fftB.data());
    for (int k = 0; k < N; ++k)
    {
        // conj(A) * B
        const float ar = fftA[(size_t) 2 * k], ai = fftA[(size_t) 2 * k + 1];
        const float br = fftB[(size_t) 2 * k], bi = fftB[(size_t) 2 * k + 1];
        fftA[(size_t) 2 * k] = ar * br + ai * bi;
        fftA[(size_t) 2 * k + 1] = ar * bi - ai * br;
    }
    fft->performRealOnlyInverseTransform (fftA.data());
    const double e0 = energy[(size_t) W];
    if (e0 <= 0.0 || fftA[0] == 0.0f)
        return 0.0f;
    const double escala = e0 / (double) fftA[0];   // r(0) = E0 (cada FFT escala à sua maneira)

    // A diferença normalizada pela média acumulada (os passos 2 e 3 do YIN).
    double running = 0.0;
    diff[0] = 1.0f;
    for (int tau = 1; tau <= lag + 1; ++tau)
    {
        const double et = energy[(size_t) (tau + W)] - energy[(size_t) tau];
        const double d = juce::jmax (0.0, e0 + et - 2.0 * escala * (double) fftA[(size_t) tau]);
        running += d;
        diff[(size_t) tau] = running > 0.0 ? (float) (d * tau / running) : 1.0f;
    }

    // Passo 4: o primeiro mínimo abaixo do limiar; se nenhum passar, o mínimo absoluto.
    const int minTau = juce::jmax (2, (int) (rate / 1400.0));
    constexpr float threshold = 0.12f;
    int best = -1;
    for (int tau = minTau; tau <= lag; ++tau)
        if (diff[(size_t) tau] < threshold)
        {
            while (tau + 1 <= lag && diff[(size_t) tau + 1] < diff[(size_t) tau])
                ++tau;
            best = tau;
            break;
        }
    if (best < 0)
    {
        best = minTau;
        for (int tau = minTau; tau <= lag; ++tau)
            if (diff[(size_t) tau] < diff[(size_t) best])
                best = tau;
        if (diff[(size_t) best] > 0.35f)
            return 0.0f;
    }
    double tau = best;
    if (best > 1 && best < lag + 1)
    {
        const double a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const double den = a - 2.0 * b + c;
        if (std::abs (den) > 1.0e-12)
            tau += juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den);
    }
    clarity = 1.0f - juce::jlimit (0.0f, 1.0f, diff[(size_t) best]);
    return (float) tau;
}

// O passo fino: a diferença direta (em double) à volta de k períodos, com k a crescer de 4 em 4
// vezes até onde o sinal lido chega. O mínimo a k períodos, com a interpolação parabólica,
// tem o mesmo erro de uma fração de amostra, mas dividido por k. Se o sinal deixar de se
// parecer (a nota mudou a meio), fica o último valor bom.
double PitchTracker::refine (double tau, int fim) const
{
    // Uma janela de um número inteiro de períodos (pelo menos 20 ms): com um pedaço de período a
    // mais, a soma dos quadrados muda com o atraso e puxa o mínimo para o lado (até meio cent).
    const int periodos = juce::jmax (1, (int) std::ceil (0.02 * rate / tau));
    const int Wr = (int) std::lround (periodos * tau);
    const int kMax = (int) std::floor ((fim - Wr - 5) / tau);
    double D[7] {};
    for (int k = 1, anterior = 0; k <= kMax && k != anterior; )
    {
        const int m0 = (int) std::lround (k * tau);
        const float* x = work.data() + fim - (Wr + m0 + 4);
        double e1 = 0.0, e2 = 0.0;
        int melhor = 0;
        for (int i = 0; i < 7; ++i)
        {
            const int m = m0 - 3 + i;
            double s = 0.0;
            for (int j = 0; j < Wr; ++j)
            {
                const double d = (double) x[j] - (double) x[j + m];
                s += d * d;
            }
            D[i] = s;
            if (s < D[melhor])
                melhor = i;
        }
        if (melhor == 0 || melhor == 6)
            break;   // longe do que se esperava: fica o de antes
        for (int j = 0; j < Wr; ++j)
        {
            e1 += (double) x[j] * x[j];
            e2 += (double) x[j + m0] * x[j + m0];
        }
        if (D[melhor] > 0.2 * (e1 + e2))
            break;   // já não se parece: a nota mudou ou acabou
        const double a = D[melhor - 1], b = D[melhor], c = D[melhor + 1];
        const double den = a - 2.0 * b + c;
        double m = m0 - 3 + melhor;
        if (den > 0.0)
            m += juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den);
        tau = m / k;
        anterior = k;
        k = juce::jmin (kMax, k * 4);
    }
    return tau;
}

Reading PitchTracker::analyse (float referenceHz, int tuning)
{
    if (ring.empty() || fft == nullptr)
        return {};

    const int lag = juce::jmin ((int) diff.size() - 2, (int) std::ceil (rate / lowestHz (tuning, referenceHz)));
    const int needed = windowSize + lag + 2;
    const auto mask = (juce::uint32) ring.size() - 1;
    const auto end = written.load (std::memory_order_acquire);
    if (end < (juce::uint32) needed)
        return {};
    const int fim = (int) juce::jmin ((juce::uint32) span, end);
    for (int i = 0; i < fim; ++i)
        work[(size_t) i] = ring[(size_t) ((end - (juce::uint32) fim + (juce::uint32) i) & mask)];

    double e = 0.0;
    for (int i = fim - needed; i < fim; ++i)
        e += (double) work[(size_t) i] * work[(size_t) i];
    if (std::sqrt (e / needed) < 0.002)   // abaixo de cerca de -54 dBFS: silêncio
        return {};

    float clarity = 0.0f;
    const float grosso = coarse (windowSize, lag, fim, clarity);
    if (grosso <= 0.0f || clarity < 0.75f)
        return {};
    const double tau = refine (grosso, fim);
    const float hz = (float) (rate / tau);
    if (hz < lowestHz (tuning, referenceHz) * 0.9f || hz > 1500.0f)
        return {};
    return readingFor (hz, referenceHz, tuning);
}

// --- Seguidor de nota em tempo real ---

void LivePitch::prepare (double sampleRate, double janela, double fMin, double passo, float clarezaMin)
{
    notaMin = (float) (0.92 * fMin);
    clareza = clarezaMin;
    rate = sampleRate;
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 60.0 / sampleRate);
    lpCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 1000.0 / sampleRate));
    envAttack = (float) (1.0 - std::exp (-1.0 / (0.001 * sampleRate)));
    envRelease = (float) (1.0 - std::exp (-1.0 / (0.1 * sampleRate)));
    decimation = juce::jmax (1, juce::roundToInt (sampleRate / 12000.0));
    decimRate = sampleRate / decimation;
    windowSize = juce::roundToInt (janela * decimRate);
    maxLag = (int) std::ceil (decimRate / fMin);
    hop = juce::jmax (8, juce::roundToInt (passo * decimRate));
    ring.assign ((size_t) (windowSize + maxLag + 2), 0.0f);
    window.assign (ring.size(), 0.0f);
    scratch.assign ((size_t) maxLag + 2, 0.0f);
    reset();
}

void LivePitch::reset()
{
    decimCount = sinceAnalysis = ringPos = ringFilled = misses = saltos = 0;
    decimSum = hpState = hpPrev = lp1 = lp2 = env = hz = 0.0f;
    newNote = false;
    std::fill (ring.begin(), ring.end(), 0.0f);
}

void LivePitch::push (float x)
{
    hpState = hpCoef * (hpState + x - hpPrev);
    hpPrev = x;
    lp1 += lpCoef * (hpState - lp1);
    lp2 += lpCoef * (lp1 - lp2);
    const float a = std::abs (hpState);
    env += (a > env ? envAttack : envRelease) * (a - env);

    decimSum += lp2;
    if (++decimCount < decimation)
        return;
    ring[(size_t) ringPos] = decimSum / (float) decimation;
    ringPos = (ringPos + 1) % (int) ring.size();
    ringFilled = juce::jmin (ringFilled + 1, (int) ring.size());
    decimSum = 0.0f;
    decimCount = 0;
    if (++sinceAnalysis >= hop)
    {
        sinceAnalysis = 0;
        analyse();
    }
}

void LivePitch::analyse()
{
    newNote = false;
    const int needed = (int) ring.size();
    if (ringFilled < needed)
        return;
    if (env < 0.003f)
    {
        hz = 0.0f;   // silêncio
        return;
    }
    for (int i = 0; i < needed; ++i)
        window[(size_t) i] = ring[(size_t) ((ringPos + i) % needed)];

    float clarity = 0.0f;
    const float found = PitchTracker::yin (window.data(), windowSize, maxLag, decimRate, clarity, scratch.data());
    if (found < notaMin || found > 1400.0f || clarity < clareza)
    {
        if (++misses > 6)   // ~30 ms sem nota clara: deixa de haver nota
            hz = 0.0f;
        return;
    }
    misses = 0;
    // Um salto de 2, 3 ou 4 vezes para baixo ou para cima (um sub-harmónico, com uma corda solta a
    // vibrar por simpatia, ou um harmónico forte) só conta se se repetir em 3 análises seguidas
    // (~15 ms): uma nota uma oitava ao lado chega na mesma, os enganos de uma análise não.
    if (hz > 0.0f)
    {
        const float oitavas = std::log2 (found / hz);
        bool salto = false;
        for (float k : { 1.0f, 1.585f, 2.0f })   // log2 de 2, 3 e 4
            salto = salto || std::abs (std::abs (oitavas) - k) < 0.04f;
        if (salto)
        {
            if (++saltos < 3)
                return;
        }
        else
            saltos = 0;
    }
    saltos = 0;
    newNote = hz <= 0.0f || std::abs (std::log2 (found / hz)) > 0.04f;   // mudou mais de meio meio-tom
    hz = found;
}
}
