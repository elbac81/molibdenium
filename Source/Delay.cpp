#include "Delay.h"
#include "Reverb.h"   // limiteSuave

namespace fx
{
namespace
{
    double tanhD (double x) { return std::tanh (x); }
    float umPolo (double hz, double rate) { return (float) std::exp (-juce::MathConstants<double>::twoPi * hz / rate); }
    float constanteDeTempo (double segundos, double rate) { return 1.0f - umPolo (1.0 / (juce::MathConstants<double>::twoPi * segundos), rate); }
    // O Modulado e o Reverso são a Digital no laço (o polo dos agudos, sem saturação).
    bool comoDigital (int v) { return v == DelayVoz::digital || v == DelayVoz::modulado || v == DelayVoz::reverso; }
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
    kLento = constanteDeTempo (0.3, rate);    // ~0,3 s, como um motor
    kFundo = constanteDeTempo (0.05, rate);
    wWow = juce::MathConstants<double>::twoPi * 0.55 / rate;
    wFlutter = juce::MathConstants<double>::twoPi * 6.3 / rate;
    kRuido = 1.0f - umPolo (0.8, rate);
    kAtaque = constanteDeTempo (0.003, rate);
    kLargar = constanteDeTempo (0.25, rate);
    cruzarTotal = juce::jmax (1, (int) (0.03 * rate));
    reset();
    ajusta (aj, 0.0f);
}

void DelayVoz::reset()
{
    for (auto& c : canais)
    {
        c.lpD = c.lp1 = c.lp2 = c.hpX = c.hpY = 0.0f;
        c.hpLigado = false;
        c.bbdEntrada.z1 = c.bbdEntrada.z2 = c.bbdSaida.z1 = c.bbdSaida.z2 = 0.0f;
        c.satFita.reset (adaa::logCosh);
        c.satBbd.reset (adaa::logCosh);
    }
    tempoLento = -1.0f;
    deslizarDigital = false;
    cruzar = 0;
    faseWow = faseFlutter = 0.0;
    wowAgora = flutterAgora = aleatorioAgora = 0.0f;
    ruido = 0.0f;
    envolvente = 0.0f;
    bbdHz = -1.0f;
}

void DelayVoz::ajusta (const Ajustes& a, float tempoAmostras)
{
    const int antes = aj.voz;
    aj = a;
    aj.voz = juce::jlimit (0, numVozes - 1, a.voz);
    if (aj.voz != antes)
    {
        vozAntiga = antes;
        cruzar = cruzarTotal;
        if (comoDigital (aj.voz) && tempoLento >= 0.0f)
            deslizarDigital = true;
    }
    const float i = juce::jlimit (0.0f, 1.0f, a.idade);
    const bool agudosLigados = a.corteAgudos < agudoDesligado;
    const float ms = (float) (0.001 * rate);

    // Digital: o polo de sempre.
    comAgudos = agudosLigados;
    poloD = poloAgudos (a.corteAgudos, rate);

    // Fita: perde agudos em cada passagem pelas cabeças (mais com a idade), dois polos.
    float hzFita = 6500.0f * (1.0f - 0.55f * i);
    if (agudosLigados)
        hzFita = juce::jmin (hzFita, a.corteAgudos);
    poloF = poloAgudos (hzFita, rate);
    driveFita = 1.2f + 2.5f * i;

    // Analógico: BBD de 4096 andares, relógio = 4096 / (2 * tempo); os filtros a 80 % de metade dele.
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
    driveBbd = 1.0f + 1.0f * i;

    // A modulação de cada voz (fundas em amostras).
    wowAmostras = flutterAmostras = aleatorioAmostras = 0.0f;
    if (aj.voz == fita)
    {
        wowAmostras = (0.15f + 1.2f * i) * ms;
        flutterAmostras = (0.01f + 0.07f * i) * ms;
        aleatorioAmostras = (0.1f + 0.6f * i) * ms;
    }
    else if (aj.voz == analogico)
        wowAmostras = (0.05f + 0.35f * i) * ms;
    else if (aj.voz == modulado)
        wowAmostras = (0.8f + 4.0f * i) * ms;   // de 0,8 a 4,8 ms: das repetições largas ao chorus fundo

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
    if (cruzar > 0)
        --cruzar;

    // A modulação: as fundas deslizam para as da voz (sem saltos ao trocar de voz).
    float mod = 0.0f;
    const bool modula = wowAmostras + flutterAmostras + aleatorioAmostras + wowAgora + flutterAgora + aleatorioAgora > 1.0e-4f;
    if (modula)
    {
        wowAgora += kFundo * (wowAmostras - wowAgora);
        flutterAgora += kFundo * (flutterAmostras - flutterAgora);
        aleatorioAgora += kFundo * (aleatorioAmostras - aleatorioAgora);
        mod = wowAgora * (float) std::sin (faseWow);
        faseWow += wWow * (aj.voz == analogico ? 0.4 / 0.55 : aj.voz == modulado ? 0.9 / 0.55 : 1.0);
        if (faseWow > juce::MathConstants<double>::twoPi)
            faseWow -= juce::MathConstants<double>::twoPi;
        if (flutterAgora + aleatorioAgora > 1.0e-4f)
        {
            mod += flutterAgora * (float) std::sin (faseFlutter);
            faseFlutter += wFlutter;
            if (faseFlutter > juce::MathConstants<double>::twoPi)
                faseFlutter -= juce::MathConstants<double>::twoPi;
            // Ruído branco filtrado a ~0,8 Hz, normalizado para desvio padrão ~1.
            semente = semente * 1664525u + 1013904223u;
            const float branco = (float) (semente >> 8) * (2.0f / 16777216.0f) - 1.0f;
            ruido += kRuido * (branco - ruido);
            mod += aleatorioAgora * ruido * (1.0f / (0.577f * std::sqrt (kRuido / (2.0f - kRuido))));
        }
    }
    else
        wowAgora = flutterAgora = aleatorioAgora = 0.0f;

    if (comoDigital (aj.voz))
    {
        // Vinda de outra voz, desliza até ao tempo da Digital; depois, o tempo de sempre (no
        // Modulado, com a ondulação).
        if (deslizarDigital)
        {
            tempoLento += kLento * (t - tempoLento);
            if (std::abs (t - tempoLento) > 0.01f)
                return juce::jlimit (1.0f, maxAmostras, tempoLento + mod);
            deslizarDigital = false;
        }
        tempoLento = t;
        return modula ? juce::jlimit (1.0f, maxAmostras, t + mod) : t;
    }
    if (tempoLento < 0.0f)
        tempoLento = t;
    tempoLento += kLento * (t - tempoLento);   // a afinação desliza, como a fita a mudar de velocidade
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

float DelayVoz::mistura (float v0, float v1, float v2) const
{
    const float v[numVozes] = { v0, v1, v2, v0, v0 };
    if (cruzar <= 0)
        return v[aj.voz];
    const float antigo = (float) cruzar / (float) cruzarTotal;
    return v[vozAntiga] * antigo + v[aj.voz] * (1.0f - antigo);
}

DelayVoz::Leitura DelayVoz::le (int canal, float wet)
{
    auto& c = canais[(size_t) canal];
    // Digital: repetições cada vez mais escuras (as contas de sempre).
    float rD = wet;
    if (comAgudos)
    {
        c.lpD += poloD * (wet - c.lpD);
        rD = c.lpD;
    }
    // Fita: dois polos. Analógico: o filtro de saída da BBD. Correm sempre (prontos para a troca).
    c.lp1 += poloF * (wet - c.lp1);
    c.lp2 += poloF * (c.lp1 - c.lp2);
    const float rA = c.bbdSaida.process (wet);
    if (cruzar <= 0 && comoDigital (aj.voz))
        return { wet, passaAlto (c, rD) };
    return { mistura (wet, c.lp2, rA), passaAlto (c, mistura (rD, c.lp2, rA)) };
}

float DelayVoz::grava (int canal, float x)
{
    auto& c = canais[(size_t) canal];
    const float xa = c.bbdEntrada.process (x);   // corre sempre: pronto para quando se trocar de voz
    const bool cruza = cruzar > 0;
    float gF = x, gA = xa;
    if (aj.voz == fita || (cruza && vozAntiga == fita))
        gF = c.satFita.process ((double) (x * driveFita), tanhD, adaa::logCosh) / driveFita;
    if (aj.voz == analogico || (cruza && vozAntiga == analogico))
        gA = c.satBbd.process ((double) (xa * driveBbd), tanhD, adaa::logCosh) / driveBbd;
    return limiteSuave (cruza || ! comoDigital (aj.voz) ? mistura (x, gF, gA) : x, 1.0f, 2.0f);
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

// --- Difusão ---

void DifusorDelay::prepare (double sampleRate, int lado)
{
    static constexpr float ms[2][4] { { 5.3f, 9.7f, 15.1f, 23.3f }, { 6.1f, 10.9f, 16.7f, 21.1f } };
    for (size_t k = 0; k < ap.size(); ++k)
    {
        ap[k].n = juce::jmax (1, (int) (ms[lado & 1][k] * 0.001 * sampleRate));
        ap[k].buf.assign ((size_t) ap[k].n, 0.0f);
        ap[k].pos = 0;
    }
}

void DifusorDelay::reset()
{
    for (auto& a : ap)
    {
        std::fill (a.buf.begin(), a.buf.end(), 0.0f);
        a.pos = 0;
    }
}
}
