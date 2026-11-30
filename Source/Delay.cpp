#include "Delay.h"
#include "Reverb.h"   // limiteSuave

namespace fx
{
namespace
{
    double tanhD (double x) { return std::tanh (x); }
    float umPolo (double hz, double rate) { return (float) std::exp (-juce::MathConstants<double>::twoPi * hz / rate); }
}

void DelayVoz::Biquad::passaBaixo (double hz, double r)
{
    const double w = juce::MathConstants<double>::twoPi * juce::jmin (hz, 0.45 * r) / r;
    const double alfa = std::sin (w) / (2.0 * 0.7071), cw = std::cos (w), a0 = 1.0 + alfa;
    b0 = (float) ((1.0 - cw) * 0.5 / a0);
    b1 = (float) ((1.0 - cw) / a0);
    b2 = b0;
    a1 = (float) (-2.0 * cw / a0);
    a2 = (float) ((1.0 - alfa) / a0);
}

void DelayVoz::prepare (double sampleRate)
{
    rate = sampleRate;
    kLento = 1.0f - umPolo (1.0 / (juce::MathConstants<double>::twoPi * 0.3), rate);   // ~0,3 s, como um motor
    wWow = juce::MathConstants<double>::twoPi * 0.55 / rate;
    wFlutter = juce::MathConstants<double>::twoPi * 6.3 / rate;
    kRuido = 1.0f - umPolo (0.8, rate);
    kAtaque = 1.0f - umPolo (1.0 / (juce::MathConstants<double>::twoPi * 0.003), rate);
    kLargar = 1.0f - umPolo (1.0 / (juce::MathConstants<double>::twoPi * 0.25), rate);
    reset();
    ajusta (aj, 0.0f);
}

void DelayVoz::reset()
{
    for (auto& c : canais)
    {
        c.lp1 = c.lp2 = c.hpX = c.hpY = 0.0f;
        c.hpLigado = false;
        c.bbdEntrada.z1 = c.bbdEntrada.z2 = c.bbdSaida.z1 = c.bbdSaida.z2 = 0.0f;
        c.sat.reset (adaa::logCosh);
    }
    tempoLento = -1.0f;
    faseWow = faseFlutter = 0.0;
    ruido = 0.0f;
    envolvente = 0.0f;
    bbdHz = -1.0f;
}

void DelayVoz::ajusta (const Ajustes& a, float tempoAmostras)
{
    aj = a;
    aj.voz = juce::jlimit (0, 2, a.voz);
    const float i = juce::jlimit (0.0f, 1.0f, a.idade);
    const bool agudosLigados = a.corteAgudos < agudoDesligado;

    if (aj.voz == digital)
    {
        comAgudos = agudosLigados;
        polo = poloAgudos (a.corteAgudos, rate);
        drive = 1.0f;
        wowAmostras = flutterAmostras = aleatorioAmostras = 0.0f;
    }
    else if (aj.voz == fita)
    {
        // A fita perde agudos em cada passagem pelas cabeças (mais com a idade): dois polos.
        float hz = 6500.0f * (1.0f - 0.55f * i);
        if (agudosLigados)
            hz = juce::jmin (hz, a.corteAgudos);
        comAgudos = true;
        polo = poloAgudos (hz, rate);
        drive = 1.2f + 2.5f * i;
        const float ms = (float) (0.001 * rate);
        wowAmostras = (0.15f + 1.2f * i) * ms;
        flutterAmostras = (0.01f + 0.07f * i) * ms;
        aleatorioAmostras = (0.1f + 0.6f * i) * ms;
    }
    else
    {
        // BBD de 4096 andares: relógio = 4096 / (2 * tempo); os filtros ficam a 80 % da metade dele.
        const double segundos = juce::jmax (0.001, (double) (tempoLento > 0.0f ? tempoLento : tempoAmostras) / rate);
        double hz = juce::jlimit (1200.0, 6000.0, 0.8 * 4096.0 / (4.0 * segundos)) * (1.0 - 0.25 * i);
        if (agudosLigados)
            hz = juce::jmin (hz, (double) a.corteAgudos);
        if (std::abs (hz - bbdHz) > 0.01 * hz)
        {
            bbdHz = (float) hz;
            for (auto& c : canais)
            {
                c.bbdEntrada.passaBaixo (hz, rate);
                c.bbdSaida.passaBaixo (hz, rate);
            }
        }
        comAgudos = false;
        drive = 1.0f + 1.0f * i;
        const float ms = (float) (0.001 * rate);
        wowAmostras = (0.05f + 0.35f * i) * ms;
        flutterAmostras = aleatorioAmostras = 0.0f;
    }

    // Graves: o botão (no mínimo, desligado); a fita corta sempre abaixo dos 40 Hz; e acima de 90 %
    // de repetições um passa-alto que cresce até 40 Hz, para o grave e o DC não ficarem a subir.
    float corte = a.corteGraves > graveDesligado + 0.5f ? a.corteGraves : 0.0f;
    if (aj.voz == fita)
        corte = juce::jmax (corte, 40.0f);
    if (a.repeticoes > 0.9f)
        corte = juce::jmax (corte, 40.0f * juce::jmin (1.0f, (a.repeticoes - 0.9f) / 0.2f));
    hpCorte = corte;
    hpA = corte > 0.0f ? umPolo (corte, rate) : 1.0f;
}

float DelayVoz::tempo (float t, float maxAmostras)
{
    if (aj.voz == digital)
    {
        tempoLento = t;
        return t;
    }
    if (tempoLento < 0.0f)
        tempoLento = t;
    tempoLento += kLento * (t - tempoLento);   // a afinação desliza, como a fita a mudar de velocidade
    float mod = wowAmostras * (float) std::sin (faseWow);
    faseWow += wWow * (aj.voz == analogico ? 0.4 / 0.55 : 1.0);
    if (faseWow > juce::MathConstants<double>::twoPi)
        faseWow -= juce::MathConstants<double>::twoPi;
    if (aj.voz == fita)
    {
        mod += flutterAmostras * (float) std::sin (faseFlutter);
        faseFlutter += wFlutter;
        if (faseFlutter > juce::MathConstants<double>::twoPi)
            faseFlutter -= juce::MathConstants<double>::twoPi;
        // Ruído branco filtrado a ~0,8 Hz, normalizado para desvio padrão ~1.
        semente = semente * 1664525u + 1013904223u;
        const float branco = (float) (semente >> 8) * (2.0f / 16777216.0f) - 1.0f;
        ruido += kRuido * (branco - ruido);
        mod += aleatorioAmostras * ruido * (1.0f / (0.577f * std::sqrt (kRuido / (2.0f - kRuido))));
    }
    return juce::jlimit (1.0f, maxAmostras, tempoLento + mod);
}

float DelayVoz::passaAlto (Canal& c, float x)
{
    if (hpCorte <= 0.0f)
    {
        c.hpLigado = false;
        return x;
    }
    if (! c.hpLigado)   // a ligar: começa como se já estivesse a deixar passar este sinal
    {
        c.hpX = c.hpY = x;
        c.hpLigado = true;
    }
    const float y = hpA * (c.hpY + x - c.hpX);
    c.hpX = x;
    c.hpY = y;
    return y;
}

DelayVoz::Leitura DelayVoz::le (int canal, float wet)
{
    auto& c = canais[(size_t) canal];
    if (aj.voz == digital)
    {
        float r = wet;
        if (comAgudos)
        {
            c.lp1 += polo * (wet - c.lp1);   // repetições cada vez mais escuras (as contas de sempre)
            r = c.lp1;
        }
        return { wet, passaAlto (c, r) };
    }
    if (aj.voz == fita)
    {
        c.lp1 += polo * (wet - c.lp1);
        c.lp2 += polo * (c.lp1 - c.lp2);
        const float r = passaAlto (c, c.lp2);
        return { r, r };
    }
    const float r = passaAlto (c, c.bbdSaida.process (wet));
    return { r, r };
}

float DelayVoz::grava (int canal, float x)
{
    auto& c = canais[(size_t) canal];
    if (aj.voz == analogico)
        x = c.bbdEntrada.process (x);
    if (aj.voz != digital)
        x = c.sat.process ((double) (x * drive), tanhD, adaa::logCosh) / drive;
    return limiteSuave (x, 1.0f, 2.0f);
}

float DelayVoz::ganhoDucking (float seco)
{
    const float a = std::abs (seco);
    envolvente += (a > envolvente ? kAtaque : kLargar) * (a - envolvente);
    if (aj.ducking <= 0.0f)
        return 1.0f;
    // Todo o ducking a partir de -34 dBFS na envolvente; nada abaixo de -54 dBFS.
    return 1.0f - aj.ducking * juce::jlimit (0.0f, 1.0f, (envolvente - 0.002f) * (1.0f / 0.018f));
}
}
