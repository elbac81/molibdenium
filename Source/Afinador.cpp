#include "Afinador.h"

namespace tuner
{
const juce::StringArray& tuningNames()
{
    static const juce::StringArray names { juce::String::fromUTF8 ("Cromático"), "Standard (Mi)", juce::String::fromUTF8 ("Drop D (Ré)"),
                                           "Meio tom abaixo", juce::String::fromUTF8 ("Ré standard"), juce::String::fromUTF8 ("Drop C (Dó)") };
    return names;
}

std::vector<int> tuningStrings (int tuning)
{
    switch (tuning)
    {
        case 1:  return { 40, 45, 50, 55, 59, 64 };   // Mi Lá Ré Sol Si Mi
        case 2:  return { 38, 45, 50, 55, 59, 64 };   // Ré Lá Ré Sol Si Mi
        case 3:  return { 39, 44, 49, 54, 58, 63 };   // Mib Láb Réb Solb Sib Mib
        case 4:  return { 38, 43, 48, 53, 57, 62 };   // Ré Sol Dó Fá Lá Ré
        case 5:  return { 36, 43, 48, 53, 57, 62 };   // Dó Sol Dó Fá Lá Ré
        default: return {};
    }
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
    const auto strings = tuningStrings (tuning);
    if (! strings.empty())
    {
        size_t best = 0;
        for (size_t i = 1; i < strings.size(); ++i)
            if (std::abs (note - (float) strings[i]) < std::abs (note - (float) strings[best]))
                best = i;
        r.midiNote = strings[best];
        r.string = 6 - (int) best;
    }
    r.cents = 100.0f * (note - (float) r.midiNote);
    return r;
}

void PitchTracker::prepare (double sampleRate)
{
    rate = sampleRate;
    windowSize = juce::roundToInt (0.043 * sampleRate);   // ~2048 amostras a 48 kHz
    maxLag = (int) std::ceil (sampleRate / 60.0);         // até 60 Hz (abaixo do Mi grave, 82 Hz, e do Ré em drop D)
    int size = 1;
    while (size < 2 * (windowSize + maxLag))
        size <<= 1;
    ring.assign ((size_t) size, 0.0f);
    work.assign ((size_t) (windowSize + maxLag), 0.0f);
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
        float sum = 0.0f;
        for (int j = 0; j < W; ++j)
        {
            const float diff = x[j] - x[j + tau];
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

Reading PitchTracker::analyse (float referenceHz, int tuning)
{
    if (ring.empty())
        return {};

    const int needed = windowSize + maxLag + 1;
    const auto mask = (juce::uint32) ring.size() - 1;
    const auto end = written.load (std::memory_order_acquire);
    if (end < (juce::uint32) needed)
        return {};
    if ((int) work.size() < needed)
        work.resize ((size_t) needed);

    double energy = 0.0;
    for (int i = 0; i < needed; ++i)
    {
        const float v = ring[(size_t) ((end - (juce::uint32) needed + (juce::uint32) i) & mask)];
        work[(size_t) i] = v;
        energy += (double) v * v;
    }
    if (std::sqrt (energy / needed) < 0.002)   // abaixo de cerca de -54 dBFS: silêncio
        return {};

    float clarity = 0.0f;
    const float hz = yin (work.data(), windowSize, maxLag, rate, clarity);
    if (hz <= 0.0f || clarity < 0.75f)
        return {};
    return readingFor (hz, referenceHz, tuning);
}

// --- Seguidor de nota em tempo real ---

void LivePitch::prepare (double sampleRate)
{
    rate = sampleRate;
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 60.0 / sampleRate);
    lpCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 1000.0 / sampleRate));
    envAttack = (float) (1.0 - std::exp (-1.0 / (0.001 * sampleRate)));
    envRelease = (float) (1.0 - std::exp (-1.0 / (0.1 * sampleRate)));
    decimation = juce::jmax (1, juce::roundToInt (sampleRate / 12000.0));
    decimRate = sampleRate / decimation;
    windowSize = juce::roundToInt (0.032 * decimRate);
    maxLag = (int) std::ceil (decimRate / 60.0);
    hop = juce::jmax (16, juce::roundToInt (0.005 * decimRate));
    ring.assign ((size_t) (windowSize + maxLag + 2), 0.0f);
    window.assign (ring.size(), 0.0f);
    scratch.assign ((size_t) maxLag + 2, 0.0f);
    reset();
}

void LivePitch::reset()
{
    decimCount = sinceAnalysis = ringPos = ringFilled = misses = 0;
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
    if (found < 55.0f || found > 1400.0f || clarity < 0.6f)
    {
        if (++misses > 6)   // ~30 ms sem nota clara: deixa de haver nota
            hz = 0.0f;
        return;
    }
    misses = 0;
    newNote = hz <= 0.0f || std::abs (std::log2 (found / hz)) > 0.04f;   // mudou mais de meio meio-tom
    hz = found;
}
}
