#include "Arpejador.h"

namespace arp
{
namespace
{
    float coefficient (double sampleRate, double seconds)
    {
        return (float) (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
    }

    double noteHz (int midiNote) { return 440.0 * std::pow (2.0, (midiNote - 69) / 12.0); }

    constexpr double captureDelaySeconds = ChordDetector::atrasoSegundos;
    constexpr double captureSeconds      = ChordDetector::janelaSegundos;
    constexpr float minChordScore = 0.6f;
    constexpr double revisaoSegundos = 0.12;   // (v0.74) a tocar, analisa o que soa de 120 em 120 ms
}

// --- Nomes ---

juce::String noteName (int midiNote, bool withOctave)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int pc = ((midiNote % 12) + 12) % 12;
    juce::String s (names[pc]);
    if (withOctave)
        s << (midiNote / 12 - 1);
    return s;
}

const std::vector<ChordType>& chordTypes()
{
    static const std::vector<ChordType> types = {
        { "",     { 0, 4, 7 } },        // maior
        { "m",    { 0, 3, 7 } },        // menor
        { "7",    { 0, 4, 7, 10 } },    // sétima (dominante)
        { "maj7", { 0, 4, 7, 11 } },    // sétima maior
        { "m7",   { 0, 3, 7, 10 } },    // menor com sétima
        { "sus4", { 0, 5, 7 } },
        { "sus2", { 0, 2, 7 } },
        { "dim",  { 0, 3, 6 } },
        { "5",    { 0, 7 } },           // power chord
        // (v0.74) Mais cores; as nonas escrevem-se 14 (acima da oitava) e contam como 2.
        { "add9",  { 0, 4, 7, 14 } },
        { "madd9", { 0, 3, 7, 14 } },
        { "6",     { 0, 4, 7, 9 } },
        { "m6",    { 0, 3, 7, 9 } },
        { "9",     { 0, 4, 7, 10, 14 } },
        { "aug",   { 0, 4, 8 } },
        { "dim7",  { 0, 3, 6, 9 } },
        { "m7b5",  { 0, 3, 6, 10 } },
        { "7sus4", { 0, 5, 7, 10 } },
    };
    return types;
}

juce::String Chord::getName() const
{
    if (! isValid())
        return "?";
    auto nome = noteName (root, false) + chordTypes()[(size_t) type].suffix;
    // Inversão (v0.74): o baixo não é a tónica, «C/E».
    if (bassNote >= 0 && ((bassNote % 12) + 12) % 12 != root)
        nome << "/" << noteName (bassNote, false);
    return nome;
}

// --- Ataques ---

void OnsetDetector::prepare (double sampleRate)
{
    fastAttack  = coefficient (sampleRate, 0.001);
    fastRelease = coefficient (sampleRate, 0.030);
    slowAttack  = coefficient (sampleRate, 0.150);
    slowRelease = coefficient (sampleRate, 0.500);
    holdoffLength = (int) (0.12 * sampleRate);   // no máximo um ataque a cada 120 ms
    historia.assign ((size_t) juce::jmax (16, (int) (0.06 * sampleRate)), 0.0f);
    reset();
}

void OnsetDetector::reset()
{
    fast = slow = peak = 0.0f;
    holdoff = 0;
    armed = true;
    std::fill (historia.begin(), historia.end(), 0.0f);
    historiaPos = 0;
    recuo = 0;
}

bool OnsetDetector::process (float x)
{
    const float a = std::abs (x);
    fast += (a > fast ? fastAttack : fastRelease) * (a - fast);
    slow += (fast > slow ? slowAttack : slowRelease) * (fast - slow);
    if (! historia.empty())
    {
        historia[(size_t) historiaPos] = fast;
        historiaPos = (historiaPos + 1) % (int) historia.size();
    }

    // Depois de um ataque, só aceita outro quando o volume tiver descido abaixo de 60 % do pico.
    // Sem isto, o envelope lento ainda a subir dava um falso 2.º ataque uns 120 ms depois.
    peak = juce::jmax (peak, fast);
    if (! armed && fast < 0.6f * peak)
        armed = true;

    if (holdoff > 0)
    {
        --holdoff;
        return false;
    }

    // Ataque: o volume está acima de -40 dBFS e subiu de repente (mais de 1,5x o envelope lento).
    if (armed && fast > 0.01f && fast > slow * 1.5f)
    {
        holdoff = holdoffLength;
        armed = false;
        peak = fast;
        // (v0.75) Para trás, até onde o envelope ainda estava perto do mínimo da janela (30 % do
        // caminho entre o mínimo e agora): aí começou a subida. Com o mínimo, uma nota anterior
        // ainda a soar não empurra o início para o fundo da janela.
        const int n = (int) historia.size();
        float minimo = fast;
        for (float v : historia)
            minimo = juce::jmin (minimo, v);
        const float limiar = minimo + 0.3f * (fast - minimo);
        recuo = 0;
        for (int k = 1; k < n; ++k)
        {
            if (historia[(size_t) ((historiaPos - 1 - k + 2 * n) % n)] < limiar)
                break;
            recuo = k;
        }
        return true;
    }
    return false;
}

// --- Acorde ---

ChordDetector::ChordDetector()
{
    fftData.assign ((size_t) fftSize + 2, 0.0f);
    spectrum.assign ((size_t) fftSize / 2 + 1, 0.0f);
    modelos.resize ((size_t) numNotas);
    gram.assign ((size_t) (numNotas * numNotas), 0.0f);
}

void ChordDetector::prepare (double sampleRate)
{
    passoReduz = juce::jmax (1, juce::roundToInt (sampleRate / 12000.0));
    rate = sampleRate / passoReduz;
    entrada.assign ((size_t) std::ceil (janelaSegundos * sampleRate) + 8, 0.0f);
    // O passa-baixo antes de reduzir: seno cardinal com janela de Blackman, 16 amostras de saída para cada lado, corte a 0,44 da taxa nova.
    const int meio = 8 * passoReduz;
    filtroReduz.assign ((size_t) (2 * meio + 1), 0.0f);
    double soma = 0.0;
    for (int i = -meio; i <= meio; ++i)
    {
        const double fc = 0.44 / passoReduz, x = juce::MathConstants<double>::twoPi * fc * i, w = juce::MathConstants<double>::pi * (i + meio) / meio;
        const double h = (i == 0 ? 1.0 : std::sin (x) / x) * (0.42 - 0.5 * std::cos (w) + 0.08 * std::cos (2.0 * w));
        filtroReduz[(size_t) (i + meio)] = (float) h;
        soma += h;
    }
    for (auto& h : filtroReduz)
        h = (float) (h / soma);
    etapa = 0;
    preparaModelos ((int) std::round ((float) janelaSegundos * rate));
}

void ChordDetector::preparaModelos (int comprimento)
{
    // O modelo de cada nota: os harmónicos (até 4,5 kHz), cada um com a forma do lóbulo principal
    // da janela de Hann (|sinc(x)| / |1 - x²|, x em bins da janela sem zeros acrescentados), e com
    // a amplitude a cair com o número do harmónico, como numa corda dedilhada com o captador.
    comprimentoModelos = juce::jmax (64, comprimento);
    const double binsPorHz = fftSize / rate;
    const double esticar = (double) fftSize / comprimentoModelos;   // bins da FFT por bin da janela
    const int ultimo = (int) spectrum.size() - 1;
    for (int i = 0; i < numNotas; ++i)
    {
        auto& m = modelos[(size_t) i];
        m.clear();
        const double f0 = noteHz (notaMin + i);
        for (int h = 1; h <= 12 && f0 * h < 4500.0; ++h)
        {
            const float amp = 1.0f / (float) h;
            const double centro = f0 * h * binsPorHz;
            const int k0 = (int) std::ceil (centro - 2.0 * esticar), k1 = (int) std::floor (centro + 2.0 * esticar);
            for (int k = juce::jmax (1, k0); k <= juce::jmin (ultimo, k1); ++k)
            {
                const double x = (k - centro) / esticar;
                double w;
                if (std::abs (x) < 1.0e-9)
                    w = 1.0;
                else if (std::abs (std::abs (x) - 1.0) < 1.0e-9)
                    w = 0.5;
                else
                    w = std::abs (std::sin (juce::MathConstants<double>::pi * x) / (juce::MathConstants<double>::pi * x) / (1.0 - x * x));
                // Dois harmónicos da mesma nota no mesmo bin (não acontece nesta gama): soma.
                if (! m.empty() && m.back().k == k)
                    m.back().v += amp * (float) w;
                else
                    m.push_back ({ k, amp * (float) w });
            }
        }
    }
    // Matriz de Gram: o produto de cada par de modelos (os dois vetores estão ordenados por bin).
    for (int i = 0; i < numNotas; ++i)
        for (int j = i; j < numNotas; ++j)
        {
            const auto& a = modelos[(size_t) i];
            const auto& b = modelos[(size_t) j];
            double soma = 0.0;
            size_t p = 0, q = 0;
            while (p < a.size() && q < b.size())
            {
                if (a[p].k == b[q].k) { soma += (double) a[p].v * b[q].v; ++p; ++q; }
                else if (a[p].k < b[q].k) ++p;
                else ++q;
            }
            gram[(size_t) (i * numNotas + j)] = gram[(size_t) (j * numNotas + i)] = (float) soma;
        }
}

Chord ChordDetector::analyse (const float* samples, int numSamples)
{
    comeca (samples, numSamples);
    while (! avanca()) {}
    return acordeFeito;
}

void ChordDetector::comeca (const float* samples, int numSamples)
{
    entradas = juce::jmin (numSamples, (int) entrada.size(), fftSize * passoReduz);
    std::copy (samples, samples + entradas, entrada.begin());
    reduzidas = entradas / passoReduz;
    std::fill (fftData.begin(), fftData.end(), 0.0f);
    chroma.fill (0.0f);
    ativ.fill (0.0f);
    acordeFeito = {};
    posicao = volta = 0;
    etapa = reduzidas > 1 ? 1 : 0;
}

bool ChordDetector::avanca()
{
    switch (etapa)
    {
        case 1:   // reduzir para ~12 kHz, já com a janela de Hann
        {
            const int meio = (int) filtroReduz.size() / 2, fim = juce::jmin (reduzidas, posicao + 300);
            for (; posicao < fim; ++posicao)
            {
                const int c = posicao * passoReduz, de = juce::jmax (0, c - meio), ate = juce::jmin (entradas - 1, c + meio);
                const float* h = filtroReduz.data() + (de - c + meio);
                const float* x = entrada.data() + de;
                float parcial[8] {};
                const int n = ate - de + 1;
                int j = 0;
                for (; j + 8 <= n; j += 8)
                    for (int k = 0; k < 8; ++k)
                        parcial[k] += h[j + k] * x[j + k];
                float y = 0.0f;
                for (float p : parcial)
                    y += p;
                for (; j < n; ++j)
                    y += h[j] * x[j];
                fftData[(size_t) posicao] = y * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) posicao / (float) (reduzidas - 1)));
            }
            if (posicao >= reduzidas)
                etapa = 2;
            return false;
        }
        case 2:
        {
            fft.direta (fftData.data());
            for (size_t k = 0; k < spectrum.size(); ++k)
                spectrum[k] = std::sqrt (fftData[2 * k] * fftData[2 * k] + fftData[2 * k + 1] * fftData[2 * k + 1]);
            maiorEspetro = *std::max_element (spectrum.begin(), spectrum.end());
            posicao = 0;
            etapa = maiorEspetro <= 1.0e-6f ? 0 : 3;
            return etapa == 0;
        }
        case 3:
            // Quanto soa cada nota: mínimos quadrados sem negativos (NNLS), por descida coordenada sobre a
            // matriz de Gram. 'proj' guarda o gradiente (Aᵀy - G·a); mexer numa nota acerta-o nas outras.
            for (int i = 0; i < numNotas; ++i)
            {
                double soma = 0.0;
                for (const auto& b : modelos[(size_t) i])
                    soma += (double) b.v * spectrum[(size_t) b.k];
                proj[(size_t) i] = (float) soma;
            }
            etapa = 4;
            return false;
        case 4:
            for (int fim = juce::jmin (120, volta + 12); volta < fim; ++volta)
            {
                float maior = 0.0f;
                for (int i = 0; i < numNotas; ++i)
                {
                    const float gii = gram[(size_t) (i * numNotas + i)];
                    if (gii <= 0.0f)
                        continue;
                    const float novo = juce::jmax (0.0f, ativ[(size_t) i] + proj[(size_t) i] / gii);
                    const float d = novo - ativ[(size_t) i];
                    if (d == 0.0f)
                        continue;
                    ativ[(size_t) i] = novo;
                    maior = juce::jmax (maior, std::abs (d));
                    const float* g = gram.data() + i * numNotas;
                    for (int j = 0; j < numNotas; ++j)
                        proj[(size_t) j] -= g[j] * d;
                }
                if (maior <= 1.0e-5f * maiorEspetro)
                {
                    volta = 120;
                    break;
                }
            }
            if (volta >= 120)
                etapa = 5;
            return false;
        case 5:
            acordeFeito = nomeia();
            etapa = 0;
            return true;
        default:
            return true;
    }
}

Chord ChordDetector::nomeia()
{
    Chord result;
    const float maxA = *std::max_element (ativ.begin(), ativ.end());
    if (maxA <= 0.0f)
        return result;

    // As notas que soam: pelo menos uma fração da mais forte. Uma nota que cai em cima de um
    // harmónico de outra mais forte (a 12.ª, a 17.ª, a 7.ª menor e a 9.ª duas oitavas acima: o 3.º,
    // 5.º, 7.º e 9.º harmónicos) e que é bem mais fraca do que ela é esse harmónico, não uma nota.
    const float limiar = 0.1f * maxA, sombra = 1.0f;
    std::array<bool, numNotas> soa {};
    for (int i = 0; i < numNotas; ++i)
        soa[(size_t) i] = ativ[(size_t) i] >= limiar;
    for (int i = 0; i < numNotas; ++i)
        if (soa[(size_t) i])
            for (int d : { 19, 28, 31, 38 })
            {
                const int p = i - d;
                if (p >= 0 && soa[(size_t) p] && ativ[(size_t) i] < sombra * ativ[(size_t) p])
                {
                    soa[(size_t) i] = false;
                    break;
                }
            }
    // (v1.25) Duas notas a um meio-tom uma da outra são quase sempre uma só, entre as duas: um bend, um vibrato ou uma corda um pouco
    // desafinada (davam acordes «madd9» que ninguém tocou). Fica a mais forte.
    // Só com poucas notas a soar: num acorde a sério duas vizinhas podem ser mesmo duas cordas.
    const bool poucas = std::count (soa.begin(), soa.end(), true) <= 4;
    for (int i = 0; poucas && i + 1 < numNotas; ++i)
        if (soa[(size_t) i] && soa[(size_t) i + 1])
        {
            const int fica = ativ[(size_t) i] >= ativ[(size_t) i + 1] ? i : i + 1, sai = 2 * i + 1 - fica;
            soa[(size_t) sai] = false;
            ativ[(size_t) sai] = 0.0f;
        }
    std::array<int, numNotas> soam {};
    int numSoam = 0;
    for (int i = 0; i < numNotas; ++i)
        if (soa[(size_t) i])
        {
            soam[(size_t) numSoam++] = notaMin + i;
            chroma[(size_t) ((notaMin + i) % 12)] += ativ[(size_t) i];
        }
    if (numSoam == 0)
        return result;
    // Para o baixo conta também uma nota grave mais fraca (as cordas graves soam menos na janela).
    const float limiarBaixo = 0.2f * maxA;

    float total = 0.0f, maxC = 0.0f;
    for (float c : chroma)
    {
        total += c;
        maxC = juce::jmax (maxC, c);
    }

    // Cada acorde possível: a parte do chromagram que ele explica, menos as notas dele que faltam
    // (a quinta pesa metade nos de 4 notas ou mais: na guitarra tira-se muitas vezes), menos um
    // pouco por cada nota acima de três (a igualdade, o mais simples), com o baixo a desempatar.
    const auto& types = chordTypes();
    float bestScore = -10.0f;
    for (int root = 0; root < 12; ++root)
        for (size_t t = 0; t < types.size(); ++t)
        {
            const auto& iv = types[t].intervals;
            float dentro = 0.0f, falta = 0.0f;
            for (int i : iv)
            {
                const float c = chroma[(size_t) ((root + i) % 12)];
                dentro += c;
                if (c < 0.15f * maxC)
                    falta += (i == 7 && iv.size() >= 4) ? 0.5f : 1.0f;
            }
            float score = dentro / total - 0.12f * falta - 0.07f * (float) juce::jmax (0, (int) iv.size() - 3);
            // O baixo deste acorde: a nota mais grave (mesmo fraca) que pertence a ele.
            int rel = -1;
            for (int k = 0; k < numNotas && rel < 0; ++k)
                if (ativ[(size_t) k] >= limiarBaixo)
                {
                    const int r = ((notaMin + k) % 12 - root + 12) % 12;
                    for (int i : iv)
                        if ((i % 12) == r)
                            rel = r;
                }
            score += rel == 0 ? 0.1f : 0.0f;
            if (score > bestScore)
            {
                bestScore = score;
                result.root = root;
                result.type = (int) t;
            }
        }
    result.score = juce::jlimit (0.0f, 1.0f, bestScore);

    const auto& iv = types[(size_t) result.type].intervals;
    auto inChord = [&] (int note)
    {
        const int rel = ((note % 12) - result.root + 12) % 12;
        for (int i : iv)
            if ((i % 12) == rel)
                return true;
        return false;
    };

    // O baixo: a nota mais grave (mesmo fraca) que pertence ao acorde; se não houver, a tónica na 3.ª oitava.
    result.bassNote = 48 + result.root;
    for (int k = 0; k < numNotas; ++k)
        if (ativ[(size_t) k] >= limiarBaixo && inChord (notaMin + k))
        {
            result.bassNote = notaMin + k;
            break;
        }

    // As notas que se ouviram e pertencem ao acorde, da mais grave para a mais aguda, até duas
    // oitavas acima do baixo (um acorde de guitarra raramente vai além; acima disso, o que o NNLS
    // vê são muitas vezes harmónicos das cordas graves tomados por notas).
    for (int i = 0; i < numSoam && result.numPlayed < (int) result.played.size(); ++i)
        if (inChord (soam[(size_t) i]) && soam[(size_t) i] >= result.bassNote && soam[(size_t) i] <= result.bassNote + 24)
            result.played[(size_t) result.numPlayed++] = soam[(size_t) i];
    // Começa sempre no baixo.
    if (result.numPlayed == 0 || result.played[0] != result.bassNote)
    {
        const int n = juce::jmin (result.numPlayed, (int) result.played.size() - 1);
        for (int i = n; i > 0; --i)
            result.played[(size_t) i] = result.played[(size_t) i - 1];
        result.played[0] = result.bassNote;
        result.numPlayed = n + 1;
    }

    // O acorde arrumado: as notas do modelo a partir do baixo, e a primeira outra vez uma oitava
    // acima no topo (por exemplo A2 C3 E3 A3).
    const int numIv = juce::jmin ((int) iv.size(), (int) result.notes.size() - 1);
    const int rootBelow = result.bassNote - ((result.bassNote % 12) - result.root + 12) % 12;
    for (int octave = 0; octave < 3 && result.numNotes < numIv; ++octave)
        for (int i : iv)
        {
            const int note = rootBelow + (i % 12) + 12 * octave;
            if (note >= result.bassNote && result.numNotes < numIv)
                result.notes[(size_t) result.numNotes++] = note;
        }
    std::sort (result.notes.begin(), result.notes.begin() + result.numNotes);
    result.notes[(size_t) result.numNotes] = result.notes[0] + 12;
    ++result.numNotes;
    return result;
}

// --- Arpejador ---

void Arpeggiator::prepare (double sampleRate, int)
{
    chordTypes();   // (a tabela dos acordes fica feita antes de haver som: da primeira vez reserva memória, 55 vezes)
    rate = sampleRate;
    onsets.prepare (sampleRate);
    detector.prepare (sampleRate);
    capture.assign ((size_t) (captureSeconds * sampleRate), 0.0f);
    recente.assign (capture.size(), 0.0f);
    recentePos = 0;
    proximaRevisao = -1;
    ultimoAtaque = -1;
    candidato = {};
    som.prepare (sampleRate);
    poli.prepare (sampleRate, true);
    somPoli = -1;
    for (auto& pd : pendentes)
        pd.ativa = false;
    state = State::off;
    source = TempoSource::attacks;
    provisorio = false;
    numAttacks = 0;
    numTaps = 0;
    numPendingTaps = 0;
    captureStart = -1;
    midiNoteOn = -1;
    chord = {};
    now = 0;
    publish();
}

void Arpeggiator::novoAcorde (const Chord& found, bool depoisDeAtaque)
{
    auto mesmo = [] (const Chord& a, const Chord& b) { return a.isValid() && b.isValid() && a.root == b.root && a.type == b.type; };
    if (! found.isValid() || found.score < minChordScore)
    {
        candidato = {};
        return;
    }
    // Depois de um ataque entra logo. Numa revisão (sem ataque) um acorde diferente tem de
    // aparecer em duas seguidas; o mesmo acorde fica como estava (as notas do ataque, não as de
    // um som que se apaga).
    // (v1.25) Logo a seguir a um ataque a primeira leitura ainda apanha a palheta e as cordas a entrar uma a uma. Nos 0,8 s seguintes, uma
    // leitura bem mais segura entra à primeira; e o mesmo acorde com o baixo mais grave, ou mais notas, substitui as do ataque.
    const bool fresco = ! depoisDeAtaque && ultimoAtaque >= 0 && now - ultimoAtaque < (juce::int64) (0.8 * rate);
    // As mesmas notas com outro nome (Asus4 é Dsus2), ou mais uma por cima de um acorde já bem lido: fica o que estava.
    if (fresco && chord.isValid() && ! mesmo (found, chord) && chord.score >= 0.8f)
    {
        auto tem = [&found] (int classe)
        {
            const auto& iv = chordTypes()[(size_t) found.type].intervals;
            return std::any_of (iv.begin(), iv.end(), [&] (int i) { return (found.root + i) % 12 == classe; });
        };
        const auto& agora = chordTypes()[(size_t) chord.type].intervals;
        if (agora.size() >= 3 && std::all_of (agora.begin(), agora.end(), [&] (int i) { return tem ((chord.root + i) % 12); }))
        {
            candidato = {};
            return;
        }
    }
    if (fresco && chord.isValid() && ! mesmo (found, chord) && found.numPlayed >= 3 && found.score > chord.score + 0.1f)
    {
        chord = found;
        candidato = {};
        return;
    }
    if (fresco && mesmo (found, chord) && found.score >= 0.9f && (found.bassNote < chord.bassNote || (found.bassNote == chord.bassNote && found.numPlayed > chord.numPlayed)))
        chord = found;
    // Um acorde a apagar-se perde notas (o Sol fica Sol5): a mesma tónica com menos notas, todas do acorde, é o mesmo.
    if (! depoisDeAtaque && ! fresco && chord.isValid() && found.root == chord.root && found.type != chord.type)
    {
        const auto& menos = chordTypes()[(size_t) found.type].intervals;
        const auto& mais = chordTypes()[(size_t) chord.type].intervals;
        bool cabe = menos.size() < mais.size();
        for (int i : menos)
            cabe = cabe && std::any_of (mais.begin(), mais.end(), [i] (int j) { return j % 12 == i % 12; });
        if (cabe)
        {
            candidato = {};
            return;
        }
    }
    if (depoisDeAtaque || mesmo (found, candidato))
    {
        chord = found;
        candidato = {};
    }
    else if (mesmo (found, chord))
        candidato = {};
    else
        candidato = found;
}

void Arpeggiator::startCapture (juce::int64 when)
{
    captureStart = when;
    captured = 0;
}

void Arpeggiator::tap (int offsetInBlock)
{
    if (numPendingTaps < (int) pendingTaps.size())
        pendingTaps[(size_t) numPendingTaps++] = juce::jmax (0, offsetInBlock);
}

void Arpeggiator::onTap (juce::int64 when)
{
    if (source == TempoSource::host)
        return;   // o anfitrião manda no andamento

    // Mais de 2 s sem batidas: recomeça a contagem.
    if (numTaps > 0 && when - tapTimes[(size_t) numTaps - 1] > (juce::int64) (2.0 * rate))
        numTaps = 0;
    if (numTaps == (int) tapTimes.size())
    {
        for (size_t i = 1; i < tapTimes.size(); ++i)
            tapTimes[i - 1] = tapTimes[i];
        --numTaps;
    }
    tapTimes[(size_t) numTaps++] = when;
    if (numTaps < 2)
        return;

    const double interval = (double) (tapTimes[(size_t) numTaps - 1] - tapTimes[0]) / (numTaps - 1);
    const double bpm = 60.0 * rate / interval;
    if (bpm < 40.0 || bpm > 240.0)
    {
        tapTimes[0] = when;
        numTaps = 1;
        return;
    }

    beatSamples = interval;
    source = TempoSource::tap;
    provisorio = false;
    ++uiTaps;

    // A batida também acerta o tempo: o passo seguinte cai nela.
    if (state == State::playing)
    {
        nextStep = (double) when;
        oddStep = false;
        ancora = nextStep;
        ultimaSeguida = -1.0;
    }
    else if (state == State::listening && chord.isValid())
    {
        state = State::playing;
        step = 0;
        passo = 0;
        nextStep = (double) when;
        oddStep = false;
        ancora = nextStep;
        ultimaSeguida = -1.0;
    }
}

void Arpeggiator::onAttack (juce::int64 when)
{
    ultimoAtaque = when;
    if (state == State::playing)
    {
        // A tocar: um ataque novo pode ser um acorde novo. Analisa outra vez; o andamento mantém-se
        // ou (v0.75, «Seguir») acerta-se por ele.
        startCapture (when + (juce::int64) (captureDelaySeconds * rate));
        if (provisorio && source == TempoSource::attacks)
        {
            // (v1.27) Ainda com o andamento de arranque: três palhetadas a tempo dão o andamento de quem toca, e a grelha encosta-se a
            // cada palhetada (a nota seguinte cai um passo depois dela). Palhetadas mais juntas do que passo e meio não a empurram:
            // a tocar depressa, o arpejo nunca chegava a soar.
            const bool achou = aprende (when, false);
            const double umPasso = beatSamples / (double) stepsPerBeat;
            if (achou || (double) when - ultimoEncosto >= 1.5 * umPasso)
            {
                ancora = ultimoEncosto = (double) when;
                nextStep = (double) when + umPasso;
                oddStep = true;
            }
            ultimaSeguida = (double) when;
            provisorio = ! achou;
            return;
        }
        if (seguir && source != TempoSource::host)
            segue (when);
        return;
    }

    if (tempoIsFixed())
    {
        // O andamento já é conhecido (Tap ou anfitrião): basta um ataque para o acorde.
        chord = {};
        startCapture (when + (juce::int64) (captureDelaySeconds * rate));
        state = State::playing;
        step = 0;
        passo = 0;
        nextStep = (double) when + beatSamples;
        oddStep = false;
        ancora = nextStep;
        ultimaSeguida = (double) when;
        return;
    }

    if (aoPrimeiro)
    {
        // (v1.27) Arranca já, com o último andamento que teve (ou 120): a tempo livre, ou com os acordes afastados, as três palhetadas
        // a tempo nunca chegavam e o arpejo ficava calado. A primeira nota cai no primeiro passo depois de o acorde estar lido.
        if (beatSamples < 60.0 * rate / 240.0 || beatSamples > 60.0 * rate / 40.0)
            beatSamples = 60.0 * rate / 120.0;
        numAttacks = 0;
        attackTimes[(size_t) numAttacks++] = when;   // (já conta como a primeira das três)
        chord = {};
        startCapture (when + (juce::int64) (captureDelaySeconds * rate));
        const double umPasso = beatSamples / (double) stepsPerBeat;
        const double passosAteLer = std::ceil ((captureDelaySeconds + captureSeconds + 0.05) * rate / umPasso);
        state = State::playing;
        step = 0;
        passo = 0;
        nextStep = (double) when + passosAteLer * umPasso;
        oddStep = ((int) passosAteLer) % 2 == 1;
        ancora = ultimoEncosto = (double) when;
        ultimaSeguida = (double) when;
        provisorio = true;
        return;
    }

    if (! aprende (when, true))
        return;

    // Começa no tempo seguinte, alinhado com os ataques.
    state = State::playing;
    step = 0;
    passo = 0;
    nextStep = (double) when + beatSamples;
    oddStep = false;
    ancora = nextStep;
    ultimaSeguida = (double) when;
}

bool Arpeggiator::aprende (juce::int64 when, bool captura)
{
    // À escuta: se passaram mais de 2 s desde o último ataque, recomeça a contagem.
    if (numAttacks > 0 && when - attackTimes[(size_t) numAttacks - 1] > (juce::int64) (2.0 * rate))
        numAttacks = 0;

    // Menos de 0,25 s depois do anterior (mais de 240 BPM): não é um tempo, é o volume do acorde
    // a oscilar (as notas fazem batimentos). Não conta.
    if (numAttacks > 0 && when - attackTimes[(size_t) numAttacks - 1] < (juce::int64) (0.25 * rate))
        return false;

    if (numAttacks == 0 && captura)
    {
        chord = {};
        startCapture (when + (juce::int64) (captureDelaySeconds * rate));   // acorde: perto do 1.º ataque
    }
    attackTimes[(size_t) numAttacks++] = when;

    if (numAttacks < attacksNeeded)
        return false;

    // Os intervalos entre ataques seguidos: o andamento é a média deles.
    double shortest = 1.0e30, longest = 0.0, sum = 0.0;
    for (int k = 1; k < numAttacks; ++k)
    {
        const double interval = (double) (attackTimes[(size_t) k] - attackTimes[(size_t) k - 1]);
        shortest = juce::jmin (shortest, interval);
        longest = juce::jmax (longest, interval);
        sum += interval;
    }

    // Intervalos muito diferentes: provavelmente um ataque a mais. Esquece o mais antigo e
    // espera por outro (com 2 ataques só há um intervalo e isto nunca acontece).
    if (longest - shortest > 0.35 * longest)
    {
        for (int k = 1; k < numAttacks; ++k)
            attackTimes[(size_t) k - 1] = attackTimes[(size_t) k];
        --numAttacks;
        return false;
    }

    const double medido = sum / (double) (numAttacks - 1), bpm = 60.0 * rate / medido;
    if (bpm < 40.0 || bpm > 240.0)
    {
        attackTimes[0] = when;
        numAttacks = 1;
        return false;
    }
    beatSamples = medido;
    return true;
}

void Arpeggiator::segue (juce::int64 when)
{
    // O meio tempo da grelha mais perto da palhetada e quanto ela se afasta dele.
    const double meio = beatSamples * 0.5, t = (double) when;
    const double m = std::round ((t - ancora) / meio);
    const double erro = t - (ancora + m * meio);
    // Longe da grelha (mais de 35 % de um meio tempo): uma palhetada solta, não conta.
    if (std::abs (erro) > 0.35 * meio)
        return;

    // Fase: puxa a grelha metade do caminho para a palhetada. (Os ganhos escolheram-se numa
    // simulação com palhetadas a ±10-15 ms: ~20 ms de desvio a acelerar 25 BPM em 14 tempos e com
    // o andamento certo.)
    const double fase = 0.5 * erro;
    ancora += fase;
    nextStep += fase;

    // Andamento: o intervalo desde a palhetada seguida anterior, em meios tempos inteiros, dá um
    // tempo; o andamento anda metade do caminho para ele, no máximo 8 % de cada vez (e entre 40 e 240 BPM).
    if (ultimaSeguida >= 0.0)
    {
        const double intervalo = t - ultimaSeguida;
        const double meios = std::round (intervalo / meio);
        if (meios >= 1.0 && meios <= 16.0)
        {
            const double medido = intervalo / (meios * 0.5);
            const double novo = beatSamples + juce::jlimit (-0.08 * beatSamples, 0.08 * beatSamples, 0.5 * (medido - beatSamples));
            beatSamples = juce::jlimit (60.0 * rate / 240.0, 60.0 * rate / 40.0, novo);
        }
    }
    ultimaSeguida = t;

    // A próxima nota volta a cair na grelha (com o andamento novo, a conta das notas e a da
    // grelha afastavam-se um bocadinho em cada palhetada).
    const double passo = beatSamples / (double) stepsPerBeat;
    nextStep = ancora + std::round ((nextStep - ancora) / passo) * passo;
}

int Arpeggiator::nextNote()
{
    // (v0.74) «Como tocaste»: as notas que se ouviram (com pelo menos duas); senão, o acorde arrumado.
    const bool tocadas = comoTocado && chord.numPlayed >= 2;
    const auto& base = tocadas ? chord.played : chord.notes;
    const int k = tocadas ? chord.numPlayed : chord.numNotes;

    // (v0.76) As notas nas oitavas escolhidas («Duas oitavas» é o «Sobe» com duas, no mínimo).
    const int oct = pattern == Pattern::twoOctaves ? juce::jmax (2, oitavas) : oitavas;
    std::array<int, 32> notas {};
    int n = 0;
    for (int o = 0; o < oct; ++o)
        for (int i = 0; i < k && n < (int) notas.size(); ++i)
            notas[(size_t) n++] = juce::jmin (108, base[(size_t) i] + 12 * o);

    const int s = step++;
    switch (pattern)
    {
        case Pattern::down:   return notas[(size_t) (n - 1 - s % n)];
        case Pattern::upDown:
        {
            if (n < 2)
                return notas[0];
            const int period = 2 * n - 2;   // sobe e desce sem repetir as pontas
            const int p = s % period;
            return notas[(size_t) (p < n ? p : period - p)];
        }
        case Pattern::random:
        {
            // Uma nota ao acaso, sem repetir a anterior.
            int i = random.nextInt (n);
            if (n > 1 && i == lastRandom)
                i = (i + 1 + random.nextInt (n - 1)) % n;
            lastRandom = i;
            return notas[(size_t) i];
        }
        case Pattern::converge:
        case Pattern::diverge:
        {
            // De fora para dentro: a mais grave, a mais aguda, a 2.ª mais grave, a 2.ª mais aguda...
            // De dentro para fora: o mesmo ao contrário.
            int p = s % n;
            if (pattern == Pattern::diverge)
                p = n - 1 - p;
            return notas[(size_t) (p % 2 == 0 ? p / 2 : n - 1 - p / 2)];
        }
        case Pattern::pedal:
        {
            // Baixo alternado: o baixo, uma nota de cima, o baixo, a seguinte...
            if (n < 2)
                return notas[0];
            return s % 2 == 0 ? notas[0] : notas[(size_t) (1 + (s / 2) % (n - 1))];
        }
        case Pattern::twoOctaves:
        case Pattern::up:
        default:              return notas[(size_t) (s % n)];
    }
}

bool Arpeggiator::euclidiano (int i, int hits, int n, int rodar)
{
    if (hits <= 0 || n <= 0)
        return true;
    if (hits >= n)
        return true;
    const int j = ((i - rodar) % n + n) % n;
    return (j * hits) % n < hits;
}

Arpeggiator::Passo Arpeggiator::passoEfetivo (const std::array<Passo, 16>& passos, int i, int n, int hits, int rodar)
{
    const auto t = passos[(size_t) juce::jlimit (0, 15, i)];
    if (hits <= 0)
        return t;
    if (! euclidiano (i, hits, n, rodar))
        return Passo::pausa;
    return (t == Passo::pausa || t == Passo::ligado) ? Passo::nota : t;
}

void Arpeggiator::toca (int offset, juce::MidiBuffer& midiOut, int note, float ganho, int length)
{
    if (midiNoteOn >= 0)
        midiOut.addEvent (juce::MidiMessage::noteOff (midiChannel, midiNoteOn), offset);
    // A força do MIDI: 100 numa nota, 127 num acento (ganho 1,5).
    const int vel = juce::jlimit (1, 127, juce::roundToInt (100.0f * std::pow (ganho, 0.6f)));
    midiOut.addEvent (juce::MidiMessage::noteOn (midiChannel, note, (juce::uint8) vel), offset);
    midiNoteOn = note;
    midiNoteOffAt = now + offset + length;
    if (somPoli >= 0)
        poli.nota (note, 0.62f * ganho, length);
    else
        som.nota (note, ganho, length);
}

void Arpeggiator::startStep (int offset, juce::MidiBuffer& midiOut, float)
{
    // (v0.76) O passo do sequenciador: em pausa ou ligado não começa nota nenhuma (a ligada já
    // vem prolongada da nota de antes).
    const int aqui = passo % numPassos;
    passo = (aqui + 1) % numPassos;
    uiPasso = aqui;
    const auto tipo = passoEfetivo (passos, aqui, numPassos, euHits, euRodar);
    if (tipo == Passo::pausa || tipo == Passo::ligado)
        return;
    // (v0.85) «Talvez»: toca só com a probabilidade escolhida.
    if (tipo == Passo::talvez && acaso.nextFloat() >= chance)
        return;
    // Os passos «ligado» a seguir somam-se à duração desta nota (não num ratchet).
    const int repete = tipo == Passo::ratchet2 ? 2 : tipo == Passo::ratchet3 ? 3 : 1;
    int ligados = 0;
    while (repete == 1 && ligados < numPassos - 1
           && passoEfetivo (passos, (aqui + 1 + ligados) % numPassos, numPassos, euHits, euRodar) == Passo::ligado)
        ++ligados;
    const bool acento = tipo == Passo::acento;

    const int note = nextNote();
    const double stepLength = beatSamples / (double) stepsPerBeat;
    const double parte = stepLength / (double) repete;
    const int length = juce::jmax (1, (int) (((double) ligados + gate) * parte));   // a duração de cada nota

    for (int k = 0; k < repete; ++k)
    {
        float ganho = acento ? 1.5f : 1.0f;   // acento: +3,5 dB
        int atraso = juce::roundToInt ((double) k * parte);
        if (humano > 0.0f)
        {
            // Humanizar: um atraso pequeno ao acaso (não se pode adiantar) e a força a variar.
            atraso += juce::roundToInt (acaso.nextFloat() * humano * 0.012f * (float) rate);
            ganho *= 1.0f + (acaso.nextFloat() * 2.0f - 1.0f) * 0.25f * humano;
        }
        if (atraso == 0)
        {
            toca (offset, midiOut, note, ganho, length);
            continue;
        }
        for (auto& pd : pendentes)
            if (! pd.ativa)
            {
                pd = { now + offset + atraso, note, length, ganho, true };
                break;
            }
    }
}

void Arpeggiator::rendePoli (float* out, float* outDir, int de, int ate, const Settings& settings)
{
    synth::SintePoli::Ajustes a;
    a.som = somPoliSoa;
    a.brilho = juce::jlimit (0.0f, 10.0f, settings.tone - 1.0f);   // (o Tom a 6, o de origem, é o som como foi feito)
    a.leve = settings.leve;
    const float g = settings.synthGain * ganhoPoli (somPoliSoa);
    float e[64], d[64];
    while (de < ate && poli.aSoar())
    {
        const int n = juce::jmin (64, ate - de);
        poli.process (nullptr, e, d, n, a);
        for (int i = 0; i < n; ++i)
        {
            if (outDir != nullptr)
            {
                out[de + i] += g * e[i];
                outDir[de + i] += g * d[i];
            }
            else
                out[de + i] += 0.5f * g * (e[i] + d[i]);
        }
        de += n;
    }
}

float Arpeggiator::ganhoPoli (int som)
{
    // Em dB, pela ordem dos sons do SintePoli: o que falta a cada um para um arpejo ficar ao volume do Pluck (colcheias e semicolcheias a 100, em média).
    static constexpr float dB[] {
        10.9f, 8.8f, 10.0f, 9.9f, 11.6f, 7.4f, 10.5f, 9.8f, 11.8f, 12.1f, 12.4f, 10.5f,
        7.7f, 7.7f, 9.6f, 9.8f, 7.6f, 11.8f, 12.4f, 11.5f, 6.6f, 10.2f, 9.1f, 8.3f,
        7.7f, 9.3f, 7.6f, 8.4f, 7.4f, 6.8f, 11.5f, 7.2f, 6.4f, 6.4f, 5.8f, 10.6f,
        11.3f, 11.9f, 11.7f, 11.8f, 4.1f, 3.9f, 3.7f, 2.2f, 4.6f, -0.7f
    };
    return juce::Decibels::decibelsToGain (som >= 0 && som < (int) std::size (dB) ? dB[som] : 0.0f);
}

void Arpeggiator::stopNotes (juce::MidiBuffer& midiOut, int offset)
{
    if (midiNoteOn >= 0)
        midiOut.addEvent (juce::MidiMessage::noteOff (midiChannel, midiNoteOn), offset);
    midiOut.addEvent (juce::MidiMessage::allNotesOff (midiChannel), offset);
    midiNoteOn = -1;
}

void Arpeggiator::process (const float* in, float* out, float* outDir, int numSamples, juce::MidiBuffer& midiOut, const Settings& settings)
{
    pattern = settings.pattern;
    comoTocado = settings.comoTocado;
    seguir = settings.seguir;
    oitavas = juce::jlimit (1, 4, settings.oitavas);
    numPassos = juce::jlimit (1, maxPassos, settings.numPassos);
    passos = settings.passos;
    chance = juce::jlimit (0.0f, 1.0f, settings.chance);
    humano = juce::jlimit (0.0f, 1.0f, settings.humano);
    euHits = juce::jlimit (0, maxPassos, settings.euHits);
    euRodar = juce::jlimit (0, maxPassos - 1, settings.euRodar);
    stepsPerBeat = juce::jlimit (1, 4, settings.stepsPerBeat);
    swing = (stepsPerBeat == 2 || stepsPerBeat == 4) ? juce::jlimit (0.0f, 1.0f, settings.swing) : 0.0f;
    gate = juce::jlimit (0.1f, 1.0f, settings.gate);
    wave = juce::jlimit (0, SomArpejo::numSons - 1, settings.wave);
    som.ajusta (wave, settings.tone);
    somPoli = juce::jlimit (-1, synth::SintePoli::numSons() - 1, settings.poli);
    if (somPoli >= 0)
        somPoliSoa = somPoli;
    aoPrimeiro = settings.attacksNeeded <= 1;
    attacksNeeded = aoPrimeiro ? 3 : juce::jlimit (2, maxAttacks, settings.attacksNeeded);
    if (numAttacks >= attacksNeeded && (state != State::playing || provisorio))
        numAttacks = 0;   // passou a precisar de menos ataques a meio da contagem: recomeça
    if (provisorio && ! aoPrimeiro)
    {
        // Deixou de arrancar ao primeiro acorde a meio: volta a ouvir os ataques.
        provisorio = false;
        if (state == State::playing && ! tempoIsFixed())
            state = State::listening;
    }

    if (settings.hostBpm > 0.0)
    {
        beatSamples = 60.0 * rate / juce::jlimit (20.0, 400.0, settings.hostBpm);
        source = TempoSource::host;
        provisorio = false;
    }
    else if (source == TempoSource::host)
    {
        // O anfitrião deixou de dar andamento: volta a ouvir os ataques.
        source = TempoSource::attacks;
        if (state == State::playing)
            state = State::listening;
        numAttacks = 0;
    }

    if (! settings.enabled && state != State::off)
    {
        stopNotes (midiOut, 0);
        som.larga();
        poli.larga();
        for (auto& pd : pendentes)
            pd.ativa = false;
        state = State::off;
        provisorio = false;
        numAttacks = 0;
        numTaps = 0;
        captureStart = -1;
        chord = {};
        if (source == TempoSource::tap)
            source = TempoSource::attacks;   // desligar esquece o andamento do Tap
    }
    else if (settings.enabled && state == State::off)
    {
        // Ligar põe o arpejador à escuta (dos ataques, ou de um só se o andamento já é conhecido).
        state = State::listening;
        numAttacks = 0;
        captureStart = -1;
        chord = {};
        onsets.reset();
    }

    if (const float bpm = bpmPedido.exchange (0.0f); bpm > 0.0f && source != TempoSource::host)
    {
        beatSamples = 60.0 * rate / juce::jlimit (40.0f, 240.0f, bpm);
        source = TempoSource::tap;
        provisorio = false;
    }

    int tapIndex = 0, poliFeito = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        const juce::int64 t = now + i;

        while (tapIndex < numPendingTaps && pendingTaps[(size_t) tapIndex] <= i)
        {
            onTap (t);
            ++tapIndex;
        }

        if (state != State::off && onsets.process (in[i]))
            onAttack (t - onsets.getRecuo());

        // Captura e análise do acorde.
        if (captureStart >= 0 && t >= captureStart)
        {
            capture[(size_t) captured++] = in[i];
            if (captured == (int) capture.size())
            {
                detector.comeca (capture.data(), captured);
                analiseDoAtaque = true;
                captureStart = -1;
                proximaRevisao = t + (juce::int64) (0.5 * revisaoSegundos * rate);   // (v1.25) a seguir a um ataque, mais cedo
            }
        }

        // (v0.74) A tocar, sem captura a decorrer: de tempos a tempos analisa o som mais recente.
        recente[(size_t) recentePos] = in[i];
        recentePos = (recentePos + 1) % (int) recente.size();
        // (v1.25) As contas do acorde, uma fatia de 64 em 64 amostras (~40 ms ao todo), seja qual for o tamanho do bloco.
        if (detector.aTrabalhar() && (t & 63) == 0 && detector.avanca())
            novoAcorde (detector.resultado(), analiseDoAtaque);
        if (state == State::playing && captureStart < 0 && proximaRevisao >= 0 && t >= proximaRevisao && ! detector.aTrabalhar())
        {
            const int n = (int) recente.size();
            for (int k = 0; k < n; ++k)
                capture[(size_t) k] = recente[(size_t) ((recentePos + k) % n)];
            detector.comeca (capture.data(), n);
            analiseDoAtaque = false;
            proximaRevisao = t + (juce::int64) ((t - ultimoAtaque < (juce::int64) (0.6 * rate) ? 0.5 : 1.0) * revisaoSegundos * rate);
        }

        // (v0.85) As notas adiadas (ratchet e humanizar).
        for (auto& pd : pendentes)
            if (pd.ativa && t >= pd.quando)
            {
                pd.ativa = false;
                rendePoli (out, outDir, poliFeito, i, settings);   // (até aqui ainda não havia esta nota)
                poliFeito = i;
                if (state == State::playing)
                    toca (i, midiOut, pd.nota, pd.ganho, pd.duracao);
            }

        if (midiNoteOn >= 0 && t >= midiNoteOffAt)
        {
            midiOut.addEvent (juce::MidiMessage::noteOff (midiChannel, midiNoteOn), i);
            midiNoteOn = -1;
        }

        // (v0.75) A âncora da grelha anda um tempo de cada vez (para «Seguir»).
        while (state == State::playing && beatSamples > 0.0 && (double) t >= ancora + beatSamples)
            ancora += beatSamples;

        // Swing: as notas "pares" (a 2.ª de cada par) entram mais tarde, até 1/3 do passo.
        const double stepLength = beatSamples / (double) stepsPerBeat;
        const double swingDelay = oddStep ? swing * stepLength / 3.0 : 0.0;
        if (state == State::playing && (double) t >= nextStep + swingDelay)
        {
            rendePoli (out, outDir, poliFeito, i, settings);
            poliFeito = i;
            if (chord.isValid())
                startStep (i, midiOut, settings.synthGain);
            nextStep += stepLength;   // o andamento pode ter mudado neste bloco
            oddStep = ! oddStep;
        }

        // (v0.84) O sintetizador polifónico, em estéreo (em mono, a média dos dois lados).
        if (som.aSoar())
        {
            float l, r;
            som.tick (l, r);
            const float g = settings.synthGain * 0.25f;
            if (outDir != nullptr)
            {
                out[i] += l * g;
                outDir[i] += r * g;
            }
            else
                out[i] += 0.5f * (l + r) * g;
        }
    }
    rendePoli (out, outDir, poliFeito, numSamples, settings);

    // Batidas para lá do fim do bloco contam na última amostra.
    for (; tapIndex < numPendingTaps; ++tapIndex)
        onTap (now + numSamples - 1);
    numPendingTaps = 0;

    now += numSamples;
    publish();
}

void Arpeggiator::publish()
{
    uiState = (int) state;
    uiAttacks = numAttacks;
    uiAttacksNeeded = attacksNeeded;
    uiSource = (int) source;
    if (state != State::playing)
        uiPasso = -1;
    const bool tempoKnown = state == State::playing || tempoIsFixed();
    uiBpm = tempoKnown && beatSamples > 0.0 ? (float) (60.0 * rate / beatSamples) : 0.0f;
    uiRoot = chord.root;
    uiType = chord.type;
    uiBass = chord.bassNote;
    uiNumNotes = chord.numNotes;
    for (size_t i = 0; i < uiNotes.size(); ++i)
        uiNotes[i] = chord.notes[i];
}

Arpeggiator::Status Arpeggiator::getStatus() const
{
    Status s;
    s.state = (State) uiState.load();
    s.attacks = uiAttacks;
    s.attacksNeeded = uiAttacksNeeded;
    s.bpm = uiBpm;
    s.taps = uiTaps;
    s.source = (TempoSource) uiSource.load();
    s.chord.root = uiRoot;
    s.chord.type = uiType;
    s.chord.bassNote = uiBass;
    s.chord.numNotes = uiNumNotes;
    for (size_t i = 0; i < uiNotes.size(); ++i)
        s.chord.notes[i] = uiNotes[i];
    return s;
}
}
