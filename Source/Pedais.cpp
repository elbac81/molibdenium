#include "Pedais.h"

namespace fx
{
namespace
{
    float onePoleCoef (double hz, double sr) { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / sr)); }
}

// --- Octaver ---

void Octaver::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 70.0 / sampleRate);
    lpCoef = onePoleCoef (450.0, sampleRate);      // fica só a fundamental das notas graves e médias
    outCoef = onePoleCoef (900.0, sampleRate);     // arredonda a oitava
    envAttack = onePoleCoef (300.0, sampleRate);
    envRelease = onePoleCoef (8.0, sampleRate);
    octaveLevel.reset (sampleRate, 0.05);
    dryLevel.reset (sampleRate, 0.05);
    reset();
}

void Octaver::reset()
{
    hpState = hpPrev = lp1 = lp2 = out1 = out2 = env = 0.0f;
    high = false;
    sign = 1.0f;
}

void Octaver::process (float* d, int n, bool on, float octave, float dryAmount)
{
    bypass.setOn (on);
    if (! bypass.isActive())
        return;

    octaveLevel.setTargetValue (octave);
    dryLevel.setTargetValue (dryAmount);

    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];

        // Sinal de seguimento: sem graves de ruído e sem harmónicos, para os cruzamentos serem os da nota.
        hpState = hpCoef * (hpState + x - hpPrev);
        hpPrev = x;
        lp1 += lpCoef * (hpState - lp1);
        lp2 += lpCoef * (lp1 - lp2);
        const float track = lp2;

        const float a = std::abs (track);
        env += (a > env ? envAttack : envRelease) * (a - env);

        // Schmitt trigger: um cruzamento só conta se passar 20 % do envelope (ignora o ruído).
        const float threshold = 0.2f * env;
        if (! high && track > threshold)
        {
            high = true;
            sign = -sign;              // muda a cada ciclo da nota: metade da frequência
        }
        else if (high && track < -threshold)
            high = false;

        // O sinal multiplicado pelo flip-flop: a energia passa para a oitava abaixo.
        const float sub = track * sign;
        out1 += outCoef * (sub - out1);
        out2 += outCoef * (out1 - out2);

        const float wet = dryLevel.getNextValue() * x + 2.5f * octaveLevel.getNextValue() * out2;
        const float m = bypass.next();
        d[i] = x + m * (wet - x);
    }
}

// --- Fuzz ---

float Fuzz::shape (float u)
{
    // Polarização: o corte é mais duro de um lado do que do outro (harmónicos pares, como um
    // transístor mal polarizado). Tira-se a componente contínua que a polarização cria.
    constexpr float bias = 0.25f;
    return std::tanh (u + bias) - std::tanh (bias);
}

void Fuzz::prepare (double sampleRate, int maxBlockSize)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    oversampling.initProcessing ((size_t) maxBlockSize);
    oversampling.reset();
    dry.assign ((size_t) maxBlockSize, 0.0f);
    gain.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);
    toneCoef.reset (sampleRate, 0.05);
    preHpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 90.0 / (sampleRate * 4.0));
    dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 15.0 / sampleRate);
    reset();
}

void Fuzz::reset()
{
    preHp = preHpPrev = dcState = dcPrev = toneState = 0.0f;
}

void Fuzz::process (juce::dsp::AudioBlock<float>& mono, bool on, float drive, float tone, float level)
{
    bypass.setOn (on);
    if (! bypass.isActive())
        return;

    const int n = (int) mono.getNumSamples();
    auto* d = mono.getChannelPointer (0);
    if ((int) dry.size() < n)
        return;   // bloco maior do que o preparado: não acontece com um anfitrião correto
    std::copy (d, d + n, dry.begin());

    // Drive 0..10: de +20 a +56 dB de ganho. Nível 5 deixa o fuzz perto do volume da guitarra.
    gain.setTargetValue (juce::Decibels::decibelsToGain (20.0f + 3.6f * juce::jlimit (0.0f, 10.0f, drive)));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (-26.0f + 2.4f * juce::jlimit (0.0f, 10.0f, level)));
    const float toneHz = 700.0f * std::pow (7000.0f / 700.0f, juce::jlimit (0.0f, 10.0f, tone) / 10.0f);
    toneCoef.setTargetValue (onePoleCoef (toneHz, rate));

    auto up = oversampling.processSamplesUp (mono);
    auto* u = up.getChannelPointer (0);
    const int factor = (int) oversampling.getOversamplingFactor();
    for (int i = 0; i < (int) up.getNumSamples(); ++i)
    {
        // Gain só avança uma vez por amostra original.
        const float g = (i % factor == 0) ? gain.getNextValue() : gain.getCurrentValue();
        const float x = u[i];
        preHp = preHpCoef * (preHp + x - preHpPrev);   // menos graves antes do corte: fuzz mais definido
        preHpPrev = x;
        u[i] = shape (preHp * g);
    }
    oversampling.processSamplesDown (mono);

    for (int i = 0; i < n; ++i)
    {
        const float y = d[i];
        dcState = dcCoef * (dcState + y - dcPrev);
        dcPrev = y;
        toneState += toneCoef.getNextValue() * (dcState - toneState);
        const float wet = toneState * outGain.getNextValue();
        const float m = bypass.next();
        d[i] = dry[(size_t) i] + m * (wet - dry[(size_t) i]);
    }
}

// --- Wah ---

void Wah::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    pos.reset (sampleRate, 0.03);
    reset();
}

void Wah::reset()
{
    ic1 = ic2 = 0.0f;
}

void Wah::process (float* d, int n, bool on, float position)
{
    bypass.setOn (on);
    if (! bypass.isActive())
        return;

    pos.setTargetValue (juce::jlimit (0.0f, 1.0f, position));
    constexpr float q = 5.0f, k = 1.0f / q;

    for (int i = 0; i < n; ++i)
    {
        // State variable filter na forma "TPT" (topology-preserving transform): estável a varrer.
        const float g = std::tan (juce::MathConstants<float>::pi * frequencyFor (pos.getNextValue()) / (float) rate);
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float x = d[i];
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        // Passa-banda com ganho 1 no pico, mais um pouco de som direto: o "uá" sem perder corpo.
        const float wet = 2.2f * k * v1 + 0.15f * x;
        const float m = bypass.next();
        d[i] = x + m * (wet - x);
    }
}
}
