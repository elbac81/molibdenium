#include "Oitava.h"

namespace fx
{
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

double NaturalOctave::melhorSalto (double de, double alvo, double margem, double comprimento, int sentido) const
{
    // Correlação normalizada entre o troço que se vai ler (de 'de' para a frente) e o mesmo troço
    // L amostras antes (sentido -1) ou depois (+1), para L em alvo ± margem. Saltos de 1 amostra;
    // no fim, uma parábola à volta do melhor dá a fração.
    const auto base = (juce::int64) std::floor (de);
    const int n = juce::jlimit (32, (int) (0.006 * rate), (int) comprimento);
    int lMin = juce::jmax (n, (int) (alvo - margem)), lMax = juce::jmin (mask - n - 4, (int) (alvo + margem));
    if (sentido > 0)
    {
        // Para a frente só há o que já foi escrito.
        lMin = juce::jmax (1, (int) (alvo - margem));
        lMax = juce::jmin (lMax, (int) (written - 1 - n - base));
    }
    if (lMax <= lMin)
        return alvo;
    double energiaA = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const float a = ring[(size_t) ((base + i) & mask)];
        energiaA += (double) a * a;
    }
    int melhor = (int) alvo;
    double melhorC = -2.0, cAntes = 0.0, cDepois = 0.0, cAnterior = -2.0;
    bool guardaDepois = false;
    for (int l = lMin; l <= lMax; ++l)
    {
        double soma = 0.0, energiaB = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const float a = ring[(size_t) ((base + i) & mask)], b = ring[(size_t) ((base + sentido * l + i) & mask)];
            soma += (double) a * b;
            energiaB += (double) b * b;
        }
        const double c = soma / std::sqrt (energiaA * energiaB + 1.0e-30);
        if (guardaDepois)
        {
            cDepois = c;
            guardaDepois = false;
        }
        if (c > melhorC)
        {
            melhorC = c;
            melhor = l;
            cAntes = cAnterior;
            guardaDepois = true;
            cDepois = -2.0;
        }
        cAnterior = c;
    }
    if (melhorC < 0.3)
        return sentido > 0 ? alvo : lMin;   // nada parecido: para trás o salto mais curto, para a frente o pedido   // nada parecido (ruído, o ataque ainda com silêncio para trás): o salto mais curto
    double fracao = 0.0;
    if (cAntes > -2.0 && cDepois > -2.0)
    {
        const double den = cAntes - 2.0 * melhorC + cDepois;
        if (den < 0.0)
            fracao = juce::jlimit (-0.5, 0.5, 0.5 * (cAntes - cDepois) / den);
    }
    return melhor + fracao;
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
    pitch.push (x);
    return process (x, pitch.getHz());
}

float NaturalOctave::process (float x, float hz)
{
    ring[(size_t) (written & mask)] = x;

    // Período da nota; sem nota (silêncio, ruído), um período fixo de 10 ms.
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
        // A leitura ficou para trás: salta para a frente um número inteiro de períodos (pelo
        // menos 5 ms), com transição, acertado pela correlação (como o salto da oitava acima).
        const bool sabe = hz > 0.0f;
        const double alvo = sabe ? period * std::ceil (0.005 * rate / period) : 0.005 * rate;
        // A transição dura pelo menos 60 % do salto (até 10 ms): mais longa, mais suave.
        const int fade = juce::jmin ((int) (0.01 * rate), juce::jmax (fadeWanted, (int) (0.6 * alvo)));
        if (! fading && delay > minDelay + alvo + fade + 2.0)
        {
            const double margem = sabe ? 0.12 * period + 2.0 : 0.004 * rate;
            nextPos = readPos + melhorSalto (readPos, alvo, margem, fade, 1);
            fadeLength = fade;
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
        // (Acima de 2, a transição encurta: a leitura aproxima-se mais depressa.)
        // Abaixo da oitava (o Pitch), a transição é de pelo menos 4 ms; com a razão 2, a de sempre.
        const int fadeMinimo = ratio < 1.9 ? juce::jmax (fadeWanted, (int) (0.004 * rate)) : fadeWanted;
        const int fade = juce::jmax (16, juce::jmin (fadeMinimo, (int) (0.01 * rate / juce::jmax (1.0, ratio - 1.0))));
        if (ratio > 1.0 && ! fading && delay < minDelay + fade * (ratio - 1.0) + 1.0)
        {
            // O salto: um número inteiro de períodos (pelo menos 15 ms), acertado ao ponto em que
            // as duas leituras mais se parecem (como no WSOLA): uma nota desafinada, a nota ainda
            // por saber (o período de 10 ms não é o dela) ou uma mudança de nota não dão uma
            // transição entre ondas desencontradas (que se anulavam a meio: um buraco e um estalo).
            const bool sabe = hz > 0.0f;
            const double minimo = juce::jmax (0.008 * rate, fade * (ratio - 1.0) + 0.004 * rate);
            const double alvo = sabe ? period * std::ceil (minimo / period) : minimo;
            const double margem = sabe ? 0.12 * period + 2.0 : 0.006 * rate;
            nextPos = readPos - melhorSalto (readPos, alvo, margem, juce::jmin (fade * ratio, delay - 2.0));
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

// --- O período rápido ---

void PeriodoRapido::prepare (double sampleRate)
{
    rate = sampleRate;
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 60.0 / sampleRate);
    lpCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 500.0 / sampleRate));
    envSobe = (float) (1.0 - std::exp (-1.0 / (0.0005 * sampleRate)));
    envDesce = (float) (1.0 - std::exp (-1.0 / (0.03 * sampleRate)));
    reset();
}

void PeriodoRapido::reset()
{
    hpState = hpPrev = lp1 = lp2 = env = anterior = hz = 0.0f;
    armado = false;
    desde = ultimo = semNota = 0;
}

void PeriodoRapido::push (float x)
{
    hpState = hpCoef * (hpState + x - hpPrev);
    hpPrev = x;
    lp1 += lpCoef * (hpState - lp1);
    lp2 += lpCoef * (lp1 - lp2);
    const float a = std::abs (lp2);
    env += (a > env ? envSobe : envDesce) * (a - env);
    ++desde;
    if (! armado && lp2 < -0.2f * env && env > 1.0e-4f)
        armado = true;
    else if (armado && lp2 >= 0.0f && anterior < 0.0f)
    {
        armado = false;
        // A passagem por zero, com a fração da amostra (interpolação linear).
        const int periodo = desde;
        desde = 0;
        if (periodo > rate / 1500.0 && periodo < rate / 40.0)
        {
            if (ultimo > 0 && std::abs (periodo - ultimo) < 0.05 * ultimo)
            {
                hz = (float) (rate / (0.5 * (periodo + ultimo)));
                semNota = 0;
            }
            ultimo = periodo;
        }
        else
            ultimo = 0;
    }
    anterior = lp2;
    // Sem passagens há mais de 30 ms (ou sem guitarra): deixa de saber.
    if (desde > (int) (0.03 * rate) || env < 1.0e-4f)
    {
        if (++semNota > 8)
            hz = 0.0f;
        ultimo = desde > (int) (0.03 * rate) ? 0 : ultimo;
    }
}

// --- Moderno: a oitava abaixo ---

void OitavaGrave::Svf::set (double hz, double sr, double q)
{
    const double g = std::tan (juce::MathConstants<double>::pi * juce::jlimit (10.0, sr * 0.45, hz) / sr);
    const double kk = 1.0 / q;
    const double b1 = 1.0 / (1.0 + g * (g + kk));
    k = (float) kk;
    a1 = (float) b1;
    a2 = (float) (g * b1);
    a3 = (float) (g * g * b1);
}

void OitavaGrave::prepare (double sampleRate)
{
    rate = sampleRate;
    // As envolventes (da guitarra até 1,5 kHz e da fundamental): sobem em 0,5 ms, descem em 40 ms.
    envSobe = (float) (1.0 - std::exp (-1.0 / (0.0005 * sampleRate)));
    envDesce = (float) (1.0 - std::exp (-1.0 / (0.04 * sampleRate)));
    lpEntradaCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 1500.0 / sampleRate));
    // O centro do filtro anda em ~1,5 ms (em oitavas).
    passoCentro = (float) (1.0 - std::exp (-1.0 / (0.0015 * sampleRate)));
    reset();
}

void OitavaGrave::reset()
{
    alvo = centro = 70.0f;
    faltaSintonizar = 0;
    antes.ic1 = antes.ic2 = quadratura.ic1 = quadratura.ic2 = 0.0f;
    hp = hpPrev = 0.0f;
    bAnterior = eiAnterior = 0.0f;
    sinal = sinal2 = 1.0f;
    envolvente = fundamental = lpEntrada = porta = saida = saida2 = 0.0f;
    sintoniza();
}

void OitavaGrave::sintoniza()
{
    // O filtro de quadratura no centro (Q 0,7: passa a nota inteira, mesmo desafinado); antes dele
    // um passa-baixo a 1,4 x (tira os harmónicos de cima) e um passa-alto de 1.ª ordem a 0,4 x
    // (o ronco e o ruído grave).
    quadratura.set (centro, rate, 0.7);
    antes.set (1.4 * centro, rate, 0.7071);
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 0.4 * centro / rate);
    // A saída perde as pontas finas da "Cor" acima de ~12 x a oitava.
    saidaCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (rate * 0.4, 8.0 * centro) / rate));
}

void OitavaGrave::process (float x, float hz, float cor, float& abaixo, float& abaixo2)
{
    // O filtro vai para 0,75 x a nota (em oitavas, sem saltos); sem nota fica onde está.
    if (hz > 0.0f)
        alvo = juce::jlimit (40.0f, 1500.0f, 0.75f * hz);
    if (--faltaSintonizar <= 0)
    {
        faltaSintonizar = 16;
        if (std::abs (alvo - centro) > 0.002f * centro)
        {
            centro *= std::pow (alvo / centro, juce::jmin (1.0f, 16.0f * passoCentro));
            sintoniza();
        }
    }

    // A fundamental: passa-baixo, passa-alto e o filtro de quadratura.
    float bpAntes = 0.0f;
    const float lp = antes.tick (x, bpAntes);
    hp = hpCoef * (hp + lp - hpPrev);
    hpPrev = lp;
    float a = 0.0f;
    const float b = -quadratura.tick (hp, a);   // a: passa-banda; -b: passa-baixo, 90 graus atrás

    // Fase / 2, com o flip-flop na passagem por pi (a < 0, b a mudar de sinal).
    const float r2 = a * a + b * b;
    const float inv = r2 > 1.0e-30f ? 1.0f / std::sqrt (r2) : 0.0f;
    if (a < 0.0f && ((b < 0.0f) != (bAnterior < 0.0f)))
        sinal = -sinal;
    bAnterior = b;
    const float meioCos = 0.5f * a * inv;
    const float c = std::sqrt (juce::jmax (0.0f, 0.5f + meioCos));
    const float d = std::copysign (std::sqrt (juce::jmax (0.0f, 0.5f - meioCos)), b);
    const float er = sinal * (a * c + b * d), ei = sinal * (b * c - a * d);
    const float r = r2 * inv;

    // O volume: a envolvente da guitarra (picos, sobe em 0,5 ms, desce em 40 ms), não o da
    // fundamental filtrada: no ataque o filtro ainda pode estar longe da nota (a divisão já está
    // certa, mas a fundamental sai fraca), e numa guitarra com a fundamental fraca a oitava ficava
    // sem corpo. A fundamental só serve de confiança: com ela 30 dB abaixo da guitarra ou mais
    // (sem nota, ruído) a oitava desce na mesma proporção.
    const float ax = std::abs (lpEntrada += lpEntradaCoef * (x - lpEntrada));
    envolvente += (ax > envolvente ? envSobe : envDesce) * (ax - envolvente);
    fundamental += (r > fundamental ? envSobe : envDesce) * (r - fundamental);
    const float confianca = juce::jmin (1.0f, 30.0f * fundamental / (envolvente + 1.0e-12f));
    // A porta: abaixo de ~-74 dBFS a oitava cala-se (expansor suave): o ruído e o fim das notas
    // não dão uma oitava de ruído.
    constexpr float limiar = 2.0e-4f;
    porta = confianca * envolvente * envolvente / (envolvente * envolvente + limiar * limiar);

    // A Cor: tanh (k u) / tanh (k) sobre a onda normalizada; k pequeno é a própria onda.
    const float k = 0.3f + 4.0f * juce::jlimit (0.0f, 1.0f, cor);
    const float u = er * inv;
    // Onde a fundamental quase se anula (um harmónico forte a passar o filtro) a fase roda muito
    // depressa: com o volume da guitarra isso dava um estalo por período. O volume segue também
    // as descidas fundas (r abaixo de 25 % da sua envolvente), como seguia quando era só r.
    const float volume = envolvente * juce::jmin (1.0f, 4.0f * r / (fundamental + 1.0e-12f));
    const float onda = volume * std::tanh (k * u) / std::tanh (k);
    saida += saidaCoef * (onda - saida);
    abaixo = porta * saida;

    // Duas oitavas abaixo: a mesma conta sobre a oitava (complexa).
    if (ei != 0.0f || er != 0.0f)
    {
        if (er < 0.0f && ((ei < 0.0f) != (eiAnterior < 0.0f)))
            sinal2 = -sinal2;
        eiAnterior = ei;
        const float meio2 = 0.5f * er * inv;
        const float c2 = std::sqrt (juce::jmax (0.0f, 0.5f + meio2));
        const float d2 = std::copysign (std::sqrt (juce::jmax (0.0f, 0.5f - meio2)), ei);
        const float u2 = sinal2 * (er * c2 + ei * d2) * inv;
        saida2 += saidaCoef * (volume * std::tanh (k * u2) / std::tanh (k) - saida2);
    }
    abaixo2 = porta * saida2;
}
}
