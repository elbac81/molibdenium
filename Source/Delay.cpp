#include "Delay.h"
#include "Reverb.h"   // limiteSuave

namespace fx
{
namespace
{
    float umPolo (double hz, double rate) { return (float) std::exp (-juce::MathConstants<double>::twoPi * hz / rate); }
    float constanteDeTempo (double segundos, double rate) { return 1.0f - umPolo (1.0 / (juce::MathConstants<double>::twoPi * segundos), rate); }
}

void DelayVoz::prepare (double sampleRate)
{
    rate = sampleRate;
    kAtaque = constanteDeTempo (0.003, rate);
    kLargar = constanteDeTempo (0.25, rate);
    reset();
    ajusta (aj);
}

void DelayVoz::reset()
{
    for (auto& c : canais)
    {
        c.lpD = c.hpX = c.hpY = 0.0f;
        c.hpLigado = false;
    }
    envolvente = 0.0f;
}

void DelayVoz::ajusta (const Ajustes& a)
{
    aj = a;
    comAgudos = a.corteAgudos < agudoDesligado;
    poloD = poloAgudos (a.corteAgudos, rate);

    // Graves: o botão (no mínimo, desligado); e acima de 90 % de repetições um passa-alto que cresce
    // até 40 Hz, para o grave e o DC não ficarem a subir.
    float corte = a.corteGraves > graveDesligado + 0.5f ? a.corteGraves : 0.0f;
    if (a.repeticoes > 0.9f)
        corte = juce::jmax (corte, 40.0f * juce::jmin (1.0f, (a.repeticoes - 0.9f) / 0.2f));
    hpCorte = corte;
    hpA = corte > 0.0f ? umPolo (corte, rate) : 1.0f;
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
    // Repetições cada vez mais escuras (as contas de sempre).
    float r = wet;
    if (comAgudos)
    {
        c.lpD += poloD * (wet - c.lpD);
        r = c.lpD;
    }
    return { wet, passaAlto (c, r) };
}

float DelayVoz::grava (float x)
{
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
