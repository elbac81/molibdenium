#include "AmpModel.h"
#include <complex>

namespace amp
{
namespace
{
    float dbGain (float db) { return juce::Decibels::decibelsToGain (db); }

    // Nível de referência: um sinal de guitarra típico entra e sai do pré-amp a este nível
    // (cerca de -16 dBFS), seja qual for o canal e o Gain. O Gain muda o carácter, não o volume.
    constexpr float referenceLevel = 0.15f;

    const Voicing voicings[] = {
        // Clean: um andar, pouco ganho, graves cheios. Tonestack Fender.
        { 1, {{ { 0.0f, 18.0f, 0.10f,  40.0f, 12000.0f },
                { 0.0f,  0.0f, 0.00f,  40.0f, 12000.0f },
                { 0.0f,  0.0f, 0.00f,  40.0f, 12000.0f } }},
          60.0f, StackType::fender, 0.8f, 0.10f },

        // Crunch: dois andares. Tonestack Marshall.
        { 2, {{ { 0.0f, 28.0f, 0.15f,  60.0f, 10000.0f },
                { 10.0f, 0.0f, 0.25f, 120.0f,  8000.0f },
                { 0.0f,  0.0f, 0.00f,  40.0f, 12000.0f } }},
          90.0f, StackType::marshall, 1.5f, 0.25f },

        // Lead: três andares, graves apertados entre andares. Tonestack Marshall.
        { 3, {{ { 6.0f, 28.0f, 0.15f, 100.0f,  9000.0f },
                { 14.0f, 0.0f, 0.25f, 200.0f,  7000.0f },
                { 8.0f,  0.0f, 0.20f, 150.0f,  6000.0f } }},
          120.0f, StackType::marshall, 2.0f, 0.35f },
    };
}

const Voicing& voicing (int amp)
{
    return voicings[juce::jlimit (0, 2, amp)];
}

float levelTrimDb (int amp, float gainKnob)
{
    // Gain 0, 1, ..., 10. Calibrado com BactoneTeste.exe --calibra (alvo: -21 LUFS aprox.
    // com a guitarra sintética, que desde nov. 2026 tem o espectro de uma DI a sério). Se mudares o pré-amp, o tonestack ou o power amp, calibra outra vez.
    static const float table[3][11] = {
        { -1.7f, -1.7f, -1.8f, -1.8f, -1.9f, -1.9f, -2.0f, -2.2f, -2.4f, -2.7f, -3.1f },   // Clean
        { -0.5f, -0.9f, -1.5f, -2.2f, -3.0f, -4.0f, -4.9f, -5.7f, -6.4f, -7.0f, -7.5f },   // Crunch
        { -2.6f, -3.5f, -4.2f, -4.9f, -5.4f, -5.9f, -6.3f, -6.6f, -6.9f, -7.2f, -7.4f },   // Lead
    };
    if (! levelTrimEnabled)
        return 0.0f;
    const auto& row = table[juce::jlimit (0, 2, amp)];
    const float g = juce::jlimit (0.0f, 10.0f, gainKnob);
    const int i = juce::jmin (9, (int) g);
    return row[i] + (g - (float) i) * (row[i + 1] - row[i]);
}

// --- Preamp ---

void Preamp::prepare (double oversampledRate)
{
    rate = oversampledRate;
    for (auto& s : stages)
    {
        s.coupling.reset();
        s.miller.reset();
        s.curve.reset (triodeAntiderivative);
        s.shift = 0.0f;
        for (auto* v : { &s.gain, &s.bias, &s.mix })
            v->reset (rate, 0.05);
    }
    makeup.reset (rate, 0.05);
    // Resposta à palheta: carrega em ~2 ms (a grelha a conduzir), descarrega em ~150 ms.
    chargeCoef = (float) (1.0 - std::exp (-1.0 / (0.002 * rate)));
    dischargeCoef = (float) (1.0 - std::exp (-1.0 / (0.15 * rate)));
    lastAmp = -1;
}

void Preamp::setVoicing (int amp, float gainKnob, bool immediately)
{
    const auto& v = voicing (amp);
    static constexpr float blocking[] = { 0.35f, 0.7f, 1.0f };   // Clean, Crunch, Lead
    blockingAmount = blocking[juce::jlimit (0, 2, amp)];

    // Ganho estático da cadeia para um sinal de referência: dá a compensação de volume.
    float level = referenceLevel;
    for (int i = 0; i < 3; ++i)
    {
        const auto& spec = v.stages[(size_t) i];
        const bool active = i < v.numStages;
        const float g = dbGain (spec.gainMinDb + (i == 0 ? gainKnob * 0.1f * spec.gainRangeDb : 0.0f));

        auto& s = stages[(size_t) i];
        s.gain.setTargetValue (g);
        s.bias.setTargetValue (spec.bias);
        s.mix.setTargetValue (active ? 1.0f : 0.0f);

        if (active)
            level = std::abs (triode (level * g + spec.bias) - triode (spec.bias));
    }
    makeup.setTargetValue (referenceLevel / juce::jmax (1.0e-6f, level));

    if (immediately)
    {
        for (auto& s : stages)
            for (auto* sv : { &s.gain, &s.bias, &s.mix })
                sv->setCurrentAndTargetValue (sv->getTargetValue());
        makeup.setCurrentAndTargetValue (makeup.getTargetValue());
    }

    if (amp != lastAmp)
    {
        for (int i = 0; i < 3; ++i)
        {
            stages[(size_t) i].coupling.setCutoff (rate, v.stages[(size_t) i].couplingHz);
            stages[(size_t) i].miller.setCutoff (rate, v.stages[(size_t) i].millerHz);
        }
        lastAmp = amp;
    }
}

void Preamp::process (float* data, size_t numSamples)
{
    for (size_t n = 0; n < numSamples; ++n)
    {
        float x = data[n];
        for (auto& s : stages)
        {
            const float g = s.gain.getNextValue(), b = s.bias.getNextValue(), mix = s.mix.getNextValue();
            if (mix <= 0.0f)
                continue;
            const float in = s.coupling.process (x);
            const float drive = in * g + b - s.shift;
            const float y = s.miller.process (s.curve.process ((double) drive, triodeD, triodeAntiderivative) - triode (b - s.shift));
            if (blockingEnabled)
            {
                // A grelha conduz no lado positivo: o condensador carrega e a polarização desce.
                // Carrega depressa nos picos e descarrega devagar (até ~0,5 no Clean e ~1,5 no Lead).
                const float conduct = drive > 0.0f ? std::tanh (drive) : 0.0f;
                const float target = 1.5f * blockingAmount * conduct;
                s.shift += (target > s.shift ? chargeCoef : dischargeCoef) * (target - s.shift);
            }
            x += mix * (y - x);
        }
        data[n] = x * makeup.getNextValue();
    }
}

// --- ToneStack ---

ToneStack::Coefficients ToneStack::design (StackType type, double fs, float bass, float mid, float treble)
{
    // Componentes do circuito (ohms, farads).
    double R1, R2, R3, R4, C1, C2, C3;
    if (type == StackType::fender)   // '59 Bassman
    {
        R1 = 56e3; R2 = 1e6; R3 = 25e3; R4 = 45e3; C1 = 250e-12; C2 = 20e-9; C3 = 20e-9;
    }
    else                             // Marshall JCM800
    {
        R1 = 33e3; R2 = 1e6; R3 = 25e3; R4 = 56e3; C1 = 470e-12; C2 = 22e-9; C3 = 22e-9;
    }

    // Posição dos potenciómetros (0..1). O dos graves é logarítmico.
    const double t = juce::jlimit (0.0, 1.0, treble / 10.0);
    const double m = juce::jlimit (0.0, 1.0, mid / 10.0);
    const double l = std::exp ((juce::jlimit (0.0, 1.0, bass / 10.0) - 1.0) * 3.4);

    // Função de transferência analógica H(s) = (b1 s + b2 s² + b3 s³) / (1 + a1 s + a2 s² + a3 s³).
    const double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);

    const double b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4)
                    - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
                    + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                    + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);

    const double b3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                    - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                    + m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                    + t * C1 * C2 * C3 * R1 * R3 * R4
                    - t * m * C1 * C2 * C3 * R1 * R3 * R4
                    + t * l * C1 * C2 * C3 * R1 * R2 * R4;

    const double a0 = 1.0;
    const double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);

    const double a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                    - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                    + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
                    + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4
                       + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);

    const double a3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                    - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                    + m * (C1 * C2 * C3 * R3 * R3 * R4 + C1 * C2 * C3 * R1 * R3 * R3 - C1 * C2 * C3 * R1 * R3 * R4)
                    + l * C1 * C2 * C3 * R1 * R2 * R4
                    + C1 * C2 * C3 * R1 * R3 * R4;

    // Transformada bilinear: s = c (1 - z⁻¹) / (1 + z⁻¹), com c = 2 fs.
    const double k = 2.0 * fs, k2 = k * k, k3 = k2 * k;
    Coefficients out;
    out.b[0] =  b1 * k + b2 * k2 +       b3 * k3;
    out.b[1] =  b1 * k - b2 * k2 - 3.0 * b3 * k3;
    out.b[2] = -b1 * k - b2 * k2 + 3.0 * b3 * k3;
    out.b[3] = -b1 * k + b2 * k2 -       b3 * k3;
    out.a[0] =        a0 + a1 * k + a2 * k2 +       a3 * k3;
    out.a[1] =  3.0 * a0 + a1 * k - a2 * k2 - 3.0 * a3 * k3;
    out.a[2] =  3.0 * a0 - a1 * k - a2 * k2 + 3.0 * a3 * k3;
    out.a[3] =        a0 - a1 * k + a2 * k2 -       a3 * k3;

    const double norm = out.a[0];
    for (int i = 0; i < 4; ++i)
    {
        out.b[i] /= norm;
        out.a[i] /= norm;
    }
    return out;
}

double ToneStack::magnitude (StackType type, double fs, float bass, float mid, float treble, double hz)
{
    const auto c = design (type, fs, bass, mid, treble);
    const std::complex<double> z = std::polar (1.0, -juce::MathConstants<double>::twoPi * hz / fs);   // z⁻¹
    std::complex<double> num = 0.0, den = 0.0, zn = 1.0;
    for (int i = 0; i < 4; ++i)
    {
        num += c.b[i] * zn;
        den += c.a[i] * zn;
        zn *= z;
    }
    return std::abs (num / den);
}

void ToneStack::prepare (double sampleRate)
{
    rate = sampleRate;
    reset();

    // Compensa a perda do circuito: com os botões a meio, a resposta média nas frequências
    // da guitarra fica a 0 dB.
    for (auto type : { StackType::fender, StackType::marshall })
    {
        double sum = 0.0;
        const double freqs[] = { 100.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0 };
        for (double f : freqs)
            sum += juce::square (magnitude (type, rate, 5.0f, 5.0f, 5.0f, f));
        makeup[(size_t) type] = 1.0 / std::sqrt (sum / (double) std::size (freqs));
    }

    lastBass = -1.0f;
}

void ToneStack::setControls (StackType type, float bass, float mid, float treble)
{
    if (type == lastType && bass == lastBass && mid == lastMid && treble == lastTreble)
        return;
    c = design (type, rate, bass, mid, treble);
    if (type != lastType)
        reset();
    lastType = type; lastBass = bass; lastMid = mid; lastTreble = treble;
}

void ToneStack::process (float* data, int numSamples)
{
    const double g = makeup[(size_t) lastType];
    for (int i = 0; i < numSamples; ++i)
    {
        // Forma direta transposta II, em double (filtro de 3.ª ordem com polos muito graves).
        const double x = data[i];
        const double y = c.b[0] * x + z1;
        z1 = c.b[1] * x - c.a[1] * y + z2;
        z2 = c.b[2] * x - c.a[2] * y + z3;
        z3 = c.b[3] * x - c.a[3] * y;
        data[i] = (float) (y * g);
    }
}

// --- PowerAmp ---

void PowerAmp::prepare (double sampleRate)
{
    rate = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, 4096, 1 };
    depthFilter.prepare (spec);
    presenceFilter.prepare (spec);
    lastPresence = lastDepth = -1.0f;
    drive.reset (sampleRate, 0.05);
    sag.reset (sampleRate, 0.05);
    envelope = 0.0f;
    curve.reset (adaa::logCosh);
    attack  = 1.0f - std::exp (-1.0f / (0.005f * (float) sampleRate));
    release = 1.0f - std::exp (-1.0f / (0.150f * (float) sampleRate));
}

void PowerAmp::setControls (float presence, float depth, float driveAmount, float sagAmount)
{
    using Coeffs = juce::dsp::IIR::ArrayCoefficients<float>;
    if (presence != lastPresence)
        *presenceFilter.coefficients = Coeffs::makeHighShelf (rate, 3500.0f, 0.707f, dbGain ((presence - 5.0f) * 1.2f));
    if (depth != lastDepth)
        *depthFilter.coefficients = Coeffs::makePeakFilter (rate, 90.0f, 0.8f, dbGain ((depth - 5.0f) * 1.2f));
    lastPresence = presence;
    lastDepth = depth;
    drive.setTargetValue (driveAmount);
    sag.setTargetValue (sagAmount);
}

void PowerAmp::process (juce::dsp::AudioBlock<float>& mono)
{
    juce::dsp::ProcessContextReplacing<float> ctx (mono);
    depthFilter.process (ctx);
    presenceFilter.process (ctx);

    auto* d = mono.getChannelPointer (0);
    for (size_t i = 0; i < mono.getNumSamples(); ++i)
    {
        const float x = d[i];
        const float a = std::abs (x);
        envelope += (a > envelope ? attack : release) * (a - envelope);

        // Sag: com notas fortes a fonte cede e o ganho desce um pouco (compressão "esponjosa").
        const float g = 1.0f / (1.0f + sag.getNextValue() * envelope * 4.0f);

        // Push-pull: saturação simétrica, com ganho unitário para sinais pequenos.
        const float pd = drive.getNextValue();
        d[i] = curve.process ((double) (x * g * pd), tanhD, adaa::logCosh) / pd;
    }
}
}
