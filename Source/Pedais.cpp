#include "Pedais.h"
#include <complex>
#include <cstring>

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
    bypass.prepare (sampleRate, 0.006);   // rápido: as vozes tocam-se ao ritmo
    outCoef = onePoleCoef (900.0, sampleRate);     // arredonda a oitava do Clássico
    for (auto* s : { &octaveLevel, &upLevel, &dryLevel })
        s->reset (sampleRate, 0.05);
    for (auto* g : { &gateDown, &gateUp, &gateCut })
    {
        g->reset (sampleRate, 0.006);
        g->setCurrentAndTargetValue (0.0f);
    }
    modoFade.reset (sampleRate, 0.01);
    modoFade.setCurrentAndTargetValue (1.0f);
    pitch.prepare (sampleRate);
    rapido.prepare (sampleRate);
    curto.prepare (sampleRate, 0.012, 160.0, 0.0025, 0.8f);
    grave.prepare (sampleRate);
    naturalUp.prepare (sampleRate, 2.0);
    portaCoef = onePoleCoef (100.0, sampleRate);
    palheta.prepare (sampleRate);
    copia.prepare (sampleRate);
    desafinaNow.reset (sampleRate, 0.05);
    desafinaNow.setCurrentAndTargetValue (0.0f);
    running = false;
    idleSamples = 0;
    reset();
}

void Desafinada::prepare (double sampleRate)
{
    rate = sampleRate;
    som.assign ((size_t) juce::nextPowerOfTwo ((int) (0.04 * sampleRate) + 4), 0.0f);
    pos = 0;
    fase = 0.0;
}

float Desafinada::process (float x, float cents)
{
    const int mascara = (int) som.size() - 1;
    som[(size_t) pos] = x;
    const double janela = 0.03 * rate;
    // Ler mais depressa do que se escreve: o atraso encolhe 'razão - 1' amostras por amostra.
    fase -= (std::exp2 ((double) cents / 1200.0) - 1.0) / janela;
    fase -= std::floor (fase);
    auto le = [&] (double f)
    {
        const double atraso = 1.0 + f * janela;
        const int a = (int) atraso;
        const float t = (float) (atraso - a);
        const float s0 = som[(size_t) ((pos - a) & mascara)], s1 = som[(size_t) ((pos - a - 1) & mascara)];
        return s0 + t * (s1 - s0);
    };
    const double outra = fase < 0.5 ? fase + 0.5 : fase - 0.5;
    const float s = std::sin (juce::MathConstants<float>::pi * (float) fase);
    const float y = s * s * le (fase) + (1.0f - s * s) * le (outra);
    pos = (pos + 1) & mascara;
    return y;
}

void Octaver::reset()
{
    out1 = out2 = 0.0f;
    resetEngines();
}

// A nota para os filtros da oitava abaixo, pelos três detetores: o YIN longo (det, certo mas ~30 ms
// atrasado), o período rápido (rap, engana-se nas cordas graves) e o YIN curto (cur, 12 ms, só acima
// de ~160 Hz). Dois que concordam (3 %) ganham, salvo se os dois rápidos dão um harmónico da nota do
// YIN longo; assim um engano de um só (o YIN longo num sub-harmónico numa nota a morrer) não cala a
// oitava. Senão, a mais baixa das duas primeiras (um filtro abaixo da nota divide bem; acima não).
float Octaver::notaGrave (float det, float rap, float cur)
{
    {
        auto iguais = [] (float a, float b) { return a > 0.0f && b > 0.0f && std::abs (a - b) < 0.03f * a; };
        if (iguais (det, rap) || iguais (det, cur))
            return det;
        if (iguais (rap, cur))
        {
            bool harmonico = false;
            for (float k = 2.0f; k <= 4.0f && det > 0.0f; k += 1.0f)
                harmonico = harmonico || std::abs (std::log2 (cur / (k * det))) < 0.05f;
            if (! harmonico)
                return cur;
        }
    }
    return det > 0.0f && rap > 0.0f ? juce::jmin (det, rap) : juce::jmax (det, rap);
}

void Octaver::resetEngines()
{
    pitch.reset();
    rapido.reset();
    curto.reset();
    portaAcima = 0.0f;
    out1 = out2 = 0.0f;
    grave.reset();
    naturalUp.reset();
    palheta.reset();
    copia.reset();
    cresce = 1.0f;
    aFechar = 0;
}

void Octaver::process (float* d, int n, const Vozes& v)
{
    const bool active = v.abaixo || v.acima || v.corte;
    bypass.setOn (active);
    gateDown.setTargetValue (v.abaixo ? 1.0f : 0.0f);
    gateUp.setTargetValue (v.acima ? 1.0f : 0.0f);
    gateCut.setTargetValue (v.corte ? 1.0f : 0.0f);
    const bool soundOn = bypass.isActive();

    // Os motores ouvem enquanto o pedal soa e mais 3 s; depois param (e não gastam nada).
    if (soundOn)
        idleSamples = 0;
    else
        idleSamples = juce::jmin (idleSamples + n, 1 << 30);
    if (! soundOn && (! running || idleSamples > (int) (3.0 * rate)))
    {
        running = false;
        return;
    }
    Mode modo = v.modo == Mode::classic ? Mode::classic : Mode::moderno;   // 2 e 3 (antigos) tocam com o Moderno
    if (! running || (modo != lastMode && (! soundOn || modoFade.getCurrentValue() <= 0.0f)))
    {
        // Começou ou mudou de modo: os motores começam sem restos de som antigo.
        resetEngines();
        running = true;
        lastMode = modo;
        modoFade.setTargetValue (1.0f);
    }
    else if (modo != lastMode)
    {
        modoFade.setTargetValue (0.0f);   // (v1.03) primeiro as oitavas saem (10 ms, ainda no modo antigo)
        modo = lastMode;
    }
    else
        modoFade.setTargetValue (1.0f);

    octaveLevel.setTargetValue (v.nivelAbaixo);
    upLevel.setTargetValue (v.nivelAcima);
    dryLevel.setTargetValue (v.direto);
    const bool classico = modo == Mode::classic;
    desafinaNow.setTargetValue (juce::jlimit (0.0f, 30.0f, v.desafina));
    // O Ataque: a cada nota as oitavas saem em 4 ms e voltam a crescer (com a curva de um seno ao quadrado) no tempo pedido.
    const bool devagar = v.ataque > 0.005f;
    const float passoCresce = 1.0f / ((devagar ? v.ataque : 0.02f) * (float) rate), passoFecha = 1.0f / (0.004f * (float) rate);

    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        // A nota pelos três detetores. Para o filtro da oitava abaixo, a mais baixa (um filtro
        // abaixo da nota divide bem; acima de ~1,6 x a nota já não). Para a de cima, o YIN, que não
        // se engana na oitava; o período rápido quando o YIN ainda não sabe ou se a nota mudou (os
        // dois diferem mais de meio-tom e não por uma oitava).
        pitch.push (x);
        rapido.push (x);
        curto.push (x);
        const float det = pitch.getHz(), rap = rapido.getHz();
        const float hzGrave = notaGrave (det, rap, curto.getHz());
        float down;
        if (classico)
        {
            // O Clássico (v0.51): a mesma divisão do Moderno, mas com a onda quase quadrada e
            // arredonda por dois passa-baixos a 900 Hz, como a dos pedais analógicos. Até à v0.50
            // era um flip-flop a sério (o OC-2): sujo na oitava acima, lento nela (40 ms) e a falhar
            // notas ligadas; está no histórico do Git.
            const float onda = grave.process (x, hzGrave, corClassico);
            out1 += outCoef * (onda - out1);
            out2 += outCoef * (out1 - out2);
            down = classicGain * out2;
        }
        else
            down = modernoGain * grave.process (x, hzGrave);
        // A oitava acima cala-se com a guitarra abaixo de ~-70 dBFS (a linha de atraso passava o
        // ruído da entrada tal e qual).
        const float nivel = pitch.getLevel();
        portaAcima += portaCoef * (nivel * nivel / (nivel * nivel + 9.0e-8f) - portaAcima);
        const float up = (classico ? classicUpGain : modernoUpGain) * portaAcima * naturalUp.process (x, gateUp.getTargetValue() > 0.0f || gateUp.getCurrentValue() > 0.0f);

        // Volume constante com qualquer mistura: divide-se pela "soma" das partes, com as oitavas a
        // contar ~1,83 vezes (são mais fortes do que o som direto). Só direto (100 %) fica igual ao
        // som sem pedal; com os botões por omissão fica perto do volume do som sem pedal. Medido à
        // saída do pedal (a guitarra sintética, sem modelo NAM): é esse o nível que entra no modelo,
        // e ligar o pedal não deve mexer no quanto o modelo distorce. O corte tira o som direto:
        // ficam só as oitavas, ao mesmo volume; sem nenhuma, o silêncio.
        const float dryNow = dryLevel.getNextValue() * (1.0f - gateCut.getNextValue());
        if (palheta.push (x) && devagar)
            aFechar = 1;
        if (aFechar > 0)
        {
            cresce -= passoFecha;
            if (cresce <= 0.0f)
            {
                cresce = 0.0f;
                aFechar = 0;
            }
        }
        else if (cresce < 1.0f)
            cresce = juce::jmin (1.0f, cresce + passoCresce);
        const float mf = modoFade.getNextValue();
        const float gd = gateDown.getNextValue() * mf;
        const float downNow = octaveLevel.getNextValue() * gd;
        const float upNow = upLevel.getNextValue() * gateUp.getNextValue() * mf;
        const float energy = dryNow * dryNow + octaveWeight * octaveWeight * (downNow * downNow + upNow * upNow);
        const float mixGain = 1.0f / std::sqrt (juce::jmax (0.01f, energy));
        float oitavas = downNow * down + upNow * up;
        const float cents = desafinaNow.getNextValue(), outra = copia.process (oitavas, cents);
        if (cents > 0.0f)
        {
            // A cópia entra toda até aos 3 cents; as duas vozes somam-se com a mesma potência que uma.
            const float quanto = juce::jmin (1.0f, cents / 3.0f);
            oitavas = (oitavas + quanto * outra) / std::sqrt (1.0f + quanto * quanto);
        }
        if (cresce < 1.0f)
        {
            const float s = std::sin (juce::MathConstants<float>::halfPi * cresce);
            oitavas *= s * s;
        }
        const float wet = mixGain * (dryNow * x + oitavas);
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

double Fuzz::shapeD (double u)
{
    constexpr double bias = 0.25;
    return std::tanh (u + bias) - std::tanh (bias);
}

double Fuzz::shapeAntiderivative (double u)
{
    constexpr double bias = 0.25;
    return adaa::logCosh (u + bias) - std::tanh (bias) * u;
}

void Fuzz::prepare (double sampleRate, int maxBlockSize)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    oversampling.initProcessing ((size_t) maxBlockSize);
    oversampling.reset();
    os8.initProcessing ((size_t) maxBlockSize);
    os16.initProcessing ((size_t) maxBlockSize);
    os8.reset();
    os16.reset();
    dryDelay.reset();
    dry.assign ((size_t) maxBlockSize, 0.0f);
    gain.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);
    toneCoef.reset (sampleRate, 0.05);
    preHpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 90.0 / (sampleRate * 4.0));
    // O mesmo filtro às taxas da Qualidade (8x e 16x).
    preHpCoefQ[0] = preHpCoef;
    preHpCoefQ[1] = (float) std::exp (-juce::MathConstants<double>::twoPi * 90.0 / (sampleRate * 8.0));
    preHpCoefQ[2] = (float) std::exp (-juce::MathConstants<double>::twoPi * 90.0 / (sampleRate * 16.0));
    dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 15.0 / sampleRate);
    reset();
}

void Fuzz::reset()
{
    preHp = preHpPrev = dcState = dcPrev = toneState = 0.0f;
    curve.reset (shapeAntiderivative);
}

int Fuzz::getQualityLatency (int quality) const
{
    quality = juce::jlimit (0, 2, quality);
    return quality == 0 ? 0 : juce::roundToInt ((quality == 1 ? os8 : os16).getLatencyInSamples());
}

void Fuzz::process (juce::dsp::AudioBlock<float>& mono, bool on, float drive, float tone, float level, int quality)
{
    quality = juce::jlimit (0, 2, quality);
    if (quality != lastQuality)
    {
        // Mudou a Qualidade: a outra sobreamostragem começa limpa (um clique pequeno, numa
        // escolha que não se faz a tocar).
        lastQuality = quality;
        os8.reset();
        os16.reset();
        oversampling.reset();
        dryDelay.reset();
        reset();
    }
    const int atraso = getQualityLatency (quality);

    bypass.setOn (on);
    const int n = (int) mono.getNumSamples();
    auto* d = mono.getChannelPointer (0);
    if (! bypass.isActive())
    {
        // Desligado, com a Qualidade Alta ou Máxima: o som passa com o mesmo atraso de quando está
        // ligado (o que se diz ao anfitrião), para não saltar de sítio ao ligar o pedal.
        if (atraso > 0)
            for (int i = 0; i < n; ++i)
                d[i] = dryDelay.process (d[i], atraso);
        return;
    }

    if ((int) dry.size() < n)
        return;   // bloco maior do que o preparado: não acontece com um anfitrião correto
    std::copy (d, d + n, dry.begin());

    // Drive 0..10: de +20 a +56 dB de ganho. Nível 5 deixa o fuzz ao volume da guitarra sem pedal
    // (a meio caminho entre uma DI a sério e a guitarra sintética; na v0.19 era -26, uns 8 dB acima).
    gain.setTargetValue (juce::Decibels::decibelsToGain (20.0f + 3.6f * juce::jlimit (0.0f, 10.0f, drive)));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (-32.4f + 2.4f * juce::jlimit (0.0f, 10.0f, level)));
    const float toneHz = 700.0f * std::pow (7000.0f / 700.0f, juce::jlimit (0.0f, 10.0f, tone) / 10.0f);
    toneCoef.setTargetValue (onePoleCoef (toneHz, rate));

    auto& os = quality == 0 ? oversampling : quality == 1 ? os8 : os16;
    const float hpCoef = preHpCoefQ[quality];
    auto up = os.processSamplesUp (mono);
    auto* u = up.getChannelPointer (0);
    const int factor = (int) os.getOversamplingFactor();
    for (int i = 0; i < (int) up.getNumSamples(); ++i)
    {
        // Gain só avança uma vez por amostra original.
        const float g = (i % factor == 0) ? gain.getNextValue() : gain.getCurrentValue();
        const float x = u[i];
        preHp = hpCoef * (preHp + x - preHpPrev);   // menos graves antes do corte: fuzz mais definido
        preHpPrev = x;
        u[i] = curve.process ((double) (preHp * g), shapeD, shapeAntiderivative);
    }
    os.processSamplesDown (mono);

    for (int i = 0; i < n; ++i)
    {
        const float y = d[i];
        dcState = dcCoef * (dcState + y - dcPrev);
        dcPrev = y;
        toneState += toneCoef.getNextValue() * (dcState - toneState);
        const float wet = toneState * outGain.getNextValue();
        const float m = bypass.next();
        const float seco = atraso > 0 ? dryDelay.process (dry[(size_t) i], atraso) : dry[(size_t) i];
        d[i] = seco + m * (wet - seco);
    }
}

// --- Overdrive ---

double Overdrive::asymD (double u)
{
    return std::tanh (u + bias) - std::tanh (bias);
}

double Overdrive::asymAntiderivative (double u)
{
    return adaa::logCosh (u + bias) - u * std::tanh (bias);
}

float Overdrive::bassMix (float bass)
{
    // 0 -> 0, 5 -> 0,25 (o de sempre), 10 -> 1.
    const float b = juce::jlimit (0.0f, 10.0f, bass);
    return b <= 5.0f ? b / 20.0f : 0.25f + (b - 5.0f) * 0.15f;
}

double Overdrive::ganhoClassico (float drive)
{
    // O potenciómetro de 500k mais os 51k fixos, sobre os 4,7k. v0.40: com a curva A dos
    // potenciómetros a sério (antes o quadrado): igual no 0 e no 10, menos ganho a meio, onde
    // o pedal fica mais perto do ponto em que limpa ao baixar o volume da guitarra.
    return (51.0e3 + 500.0e3 * curvaA ((double) drive / 10.0)) / 4.7e3;
}

double Overdrive::ganhoDuro (float drive)
{
    // v0.40: o andar de ganho do circuito (amp. op. não inversor, 1 + R/4,7k), com 47k fixos e um
    // potenciómetro de 1M de curva A: +21 dB no 0 (os +20 de antes), +30 dB a meio (eram +40) e
    // +47 dB no 10 (eram +60, que nenhum amp. op. a 9 V dá: a saída batia nas linhas muito antes).
    return 1.0 + (47.0e3 + 1.0e6 * curvaA ((double) drive / 10.0)) / 4.7e3;
}

// --- Os modos de circuito (v0.88; ver Circuito.h) ---

// O overdrive de médios clássico (valores do esquema publicado, o mesmo de sempre nos textos de
// análise deste circuito): tampão de entrada (0,02 µF, 510k), acoplamento de 1 µF com 10k, amp. op.
// não inversor com o laço (51k + 500k do Drive, curva A) || 51 pF || díodos e o ramo à massa de 4,7k
// com 0,047 µF (os 720 Hz do Aperto); e o andar de tom: 1k com 0,22 µF, amp. op. com 1k no laço e o
// potenciómetro de 20k (curva W) entre as duas entradas, com o cursor a 220 Ω + 0,22 µF da massa.
// Graves acima de 5: uma resistência ao lado do condensador do ramo à massa (o som inteiro passa a
// entrar no ganho). O Apertado é uma variante nossa do mesmo circuito: o acoplamento antes do ganho
// corta os graves também no som limpo (a um quarto do Aperto: 180 Hz), menos ganho (10k + 250k),
// e o andar de tom mais aberto (0,1 µF: 1,6 kHz em vez de 720 Hz).
void Overdrive::redesClassico (circuito::Rede& a, circuito::Rede& b, bool apert, float drive, float tom, float graves, float apertoHz)
{
    const double pi2 = juce::MathConstants<double>::twoPi;
    const double dr = curvaA ((double) drive / 10.0), t = curvaW ((double) tom / 10.0);
    const double ap = juce::jlimit (100.0, 1500.0, (double) apertoHz);
    a = circuito::Rede();
    b = circuito::Rede();
    {
        const int in = a.no(), a1 = a.no(), b1 = a.no(), np = a.no(), nm = a.no(), o1 = a.no(), ng = a.no();
        a.fonte (in);
        a.c (in, a1, 0.02e-6);
        a.r (a1, 0, 510.0e3);
        a.ampop (a1, b1, b1);
        a.c (b1, np, apert ? 1.0 / (pi2 * 10.0e3 * ap * 0.25) : 1.0e-6);
        a.r (np, 0, 10.0e3);
        a.ampop (np, nm, o1);
        a.r (nm, ng, 4.7e3);
        a.c (ng, 0, 1.0 / (pi2 * 4.7e3 * ap));
        if (graves > 5.0f)
        {
            const double g = juce::jmin (0.75, ((double) graves - 5.0) * 0.15);
            a.r (ng, 0, 4.7e3 * (1.0 - g) / g);
        }
        a.r (o1, nm, apert ? 10.0e3 + 250.0e3 * dr : 51.0e3 + 500.0e3 * dr);
        // os 51 pF do esquema, mais o que o circuito verdadeiro tem ao lado deles e só se nota com o
        // Drive alto (1,5 dB aos 6 kHz no máximo): os 4 pF de cada díodo e a largura de banda do amp.
        // op. (3 MHz), que no ganho alto vale por um condensador de 1/(2 pi x 3 MHz x 4,7k) = 11 pF.
        // Sem eles o pedal ficava mais brilhante do que o circuito.
        a.c (o1, nm, 51.0e-12 + 8.0e-12 + 11.3e-12);
        a.parDeDiodos (o1, nm);
        a.saida (o1);
    }
    {
        const int e = b.no(), na = b.no(), nm2 = b.no(), o2 = b.no(), nw = b.no(), nz = b.no();
        b.fonte (e);
        b.r (e, na, 1.0e3);
        b.c (na, 0, apert ? 0.1e-6 : 0.22e-6);
        b.ampop (na, nm2, o2);
        b.r (o2, nm2, 1.0e3);
        b.r (na, nw, 20.0e3 * t + 1.0);
        b.r (nw, nm2, 20.0e3 * (1.0 - t) + 1.0);
        b.r (nw, nz, 220.0);
        b.c (nz, 0, 0.22e-6);
        b.saida (o2);
    }
}

// O overdrive transparente (o som limpo somado ao cortado, com díodos de germânio à massa). Valores
// do esquema publicado em J. Chowdhury, "A Comparison of Virtual Analog Modelling Techniques for
// Desktop and Embedded Implementations", arXiv:2009.02833, fig. 10 e 11. O potenciómetro de ganho é
// duplo: uma metade manda o sinal para o andar de ganho (e tira-lhe a resistência do ramo à massa),
// a outra mistura o limpo com o cortado no somador. Sistema a: o tampão e o andar de ganho, o único
// amp. op. que bate nas linhas (a 9 V); sistema b: o corte, as duas redes do limpo, o somador e o
// tom (estes dois amp. op. têm +16/-8 V no circuito: não chegam às linhas).
// Aperto: o condensador do ramo à massa do ganho (82 nF nos 720 Hz de origem). Os Graves ficam
// antes do circuito (ver stageCircuito): neste, o grave vai quase todo pelo caminho limpo.
void Overdrive::redesTransparente (circuito::Rede& a, circuito::Rede& b, float drive, float tom, float, float apertoHz)
{
    const double g = juce::jlimit (0.0, 1.0, (double) drive / 10.0), t = juce::jlimit (0.0, 1.0, (double) tom / 10.0);
    const double ap = juce::jlimit (100.0, 1500.0, (double) apertoHz);
    a = circuito::Rede();
    b = circuito::Rede();
    {
        const int in = a.no(), n1 = a.no(), p3 = a.no(), tamp = a.no(), n1g = a.no(), p = a.no(), q0 = a.no(), q = a.no(),
                  m = a.no(), o7 = a.no(), x16 = a.no();
        a.fonte (in);
        a.r (in, n1, 10.0e3);
        a.c (n1, p3, 0.1e-6);
        a.r (p3, 0, 1.0e6);
        a.ampop (p3, tamp, tamp);
        a.c (tamp, n1g, 0.1e-6);
        a.r (n1g, p, 10.0e3);
        a.c (n1g, p, 68.0e-9);
        a.r (p, 0, 100.0e3 * g + 1.0);
        a.r (q0, 0, 100.0e3 * (1.0 - g) + 1.0);
        a.r (q0, q, 2.0e3);
        a.r (q, m, 15.0e3);
        a.c (q, m, 82.0e-9 * 720.0 / ap);
        a.r (m, o7, 422.0e3);
        a.c (m, o7, 390.0e-12);
        a.ampopQueSatura (p, m, o7);
        a.r (n1g, x16, 1.5e3);       // a rede do limpo que vai ao somador (carrega este nó)
        a.c (x16, 0, 1.0e-6);
        a.r (x16, 0, 15.0e3);
        a.saida (o7);
        a.saida (tamp);
        a.saida (x16);
    }
    {
        const int o7 = b.no(), tamp = b.no(), x16 = b.no(), d9 = b.no(), d = b.no(), e = b.no(), sum = b.no(), j11 = b.no(),
                  f = b.no(), gg = b.no(), hh = b.no(), j12 = b.no(), so = b.no(), tm = b.no(), to = b.no(), rvb = b.no(),
                  w = b.no(), rvt = b.no(), lv = b.no();
        b.fonte (o7);
        b.fonte (tamp);
        b.fonte (x16);
        b.c (o7, d9, 1.0e-6);
        b.r (d9, d, 1.0e3);
        b.parDeDiodos (d, 0);
        b.c (d, e, 1.0e-6);
        b.r (e, sum, 47.0e3);
        b.c (e, j11, 2.2e-9);
        b.r (j11, f, 22.0e3);
        b.r (tamp, gg, 5.1e3);
        b.c (tamp, gg, 68.0e-9);
        b.r (gg, 0, 1.5e3);
        b.c (gg, hh, 390.0e-9);
        b.r (hh, 0, 1.0e3);
        b.r (gg, f, 100.0e3 * g + 1.0);
        b.r (f, 0, 100.0e3 * (1.0 - g) + 1.0);
        b.r (f, sum, 27.0e3);
        b.c (f, j12, 27.0e-9);
        b.r (j12, sum, 12.0e3);
        b.r (x16, sum, 15.0e3);
        b.ampop (0, sum, so);
        b.r (sum, so, 392.0e3);
        b.c (sum, so, 820.0e-12);
        b.r (so, tm, 100.0e3);
        b.r (tm, to, 100.0e3);
        b.r (so, rvb, 1.8e3);
        b.r (rvb, w, 10.0e3 * (1.0 - t) + 1.0);
        b.r (w, rvt, 10.0e3 * t + 1.0);
        b.r (rvt, to, 4.7e3);
        b.c (w, tm, 3.9e-9);
        b.ampop (0, tm, to);
        b.r (to, lv, 560.0);         // a saída (o condensador de saída do circuito fica no passa-altos de 20 Hz)
        b.r (lv, 0, 10.0e3);
        b.saida (lv);
    }
}

// v0.91: as distorções. Três circuitos com o mesmo desenho: um andar de ganho com o amp. op. (o
// primeiro sistema: bate nas linhas, ou tem os díodos no laço) e, depois do condensador de saída,
// uma resistência com o par de díodos à massa e o filtro ou o tom (o segundo sistema). O amp. op.
// tem a sua largura de banda (ver ampReal); a velocidade máxima da saída fica entre os dois
// sistemas (stageCircuito).
//   Rato (o de amp. op. lento, 1978): entrada de 22 nF com 1M e o filtro de 1k com 1 nF; ganho de
//      1 + Distorção (100k, curva A) sobre os dois ramos à massa (47 ohm com 2,2 uF e 560 ohm com
//      4,7 uF), 100 pF no laço; 4,7 uF, 1k, os díodos e o Filtro (1,5k + 100k, curva A ao contrário,
//      com 3,3 nF; o Tom para cima abre-o), com o 1M do tampão de saída.
//   Laranja (transístor + amp. op. + corte duro, 1978): o andar do transístor como ganho fixo de
//      +21 dB (47k sobre 4,7k com 0,47 uF à massa: corta abaixo dos 72 Hz, e 250 pF: acima dos
//      13,5 kHz); 47 nF com 100k; ganho de 1 + (4,7k + 100k, curva A) sobre 4,7k com 0,47 uF;
//      1 uF, 2,2k, os díodos com 10 nF; o tom com cava (passa-baixo de 6,8k com 0,1 uF e
//      passa-alto de 22 nF com 6,8k, misturados pelo potenciómetro de 20k).
//   Setenta (amp. op. e díodos à massa, anos 70, sem tom): 10 nF com 1M; ganho de 1 + 1M sobre
//      4,7k + Distorção (500k, curva A ao contrário) com 47 nF; 1 uF, 10k, os díodos e o
//      condensador ao lado deles (1 nF; aqui o Tom troca-o de 10 nF a 0,1 nF, de escuro a aberto)
//      e o Volume de 10k como carga.
// O Aperto escala o condensador do ramo à massa do ganho (720 Hz é o valor do circuito).
void Overdrive::redesNovas (circuito::Rede& a, circuito::Rede& b, circuito::Rede& c, int voice, float drive, float tom, float apertoHz, int onde, bool lento)
{
    const double pi2 = juce::MathConstants<double>::twoPi;
    const double dr = juce::jlimit (0.0, 1.0, (double) drive / 10.0), t = juce::jlimit (0.0, 1.0, (double) tom / 10.0);
    const double esc = 720.0 / juce::jlimit (50.0, 3000.0, (double) apertoHz);   // (com o B3, de 50 a 3000)
    const double gbw = lento ? gbwLento : gbwRapido;
    const bool laco = onde == cortaNoLaco || onde == cortaOsDois, massa = onde == cortaAMassa || onde == cortaOsDois;
    // O amp. op. com a sua largura de banda: um integrador diferencial (a saída é o integral de v+ - v-
    // com a frequência de ganho unitário GBW: 10M com 1/(2 pi GBW 10M) em cada entrada), em vez do
    // amp. op. ideal. A largura de banda anda assim com o ganho em cada frequência, como no circuito.
    auto ampReal = [&] (int p, int nm, int o1)
    {
        const int up = a.no(), um = a.no();
        const double r = 10.0e6, c = 1.0 / (pi2 * gbw * r);
        a.r (p, up, r);
        a.cEuler (up, 0, c);
        a.r (nm, um, r);
        a.cEuler (um, o1, c);
        if (laco) { a.ampop (up, um, o1); a.parDeDiodos (o1, nm); }
        else a.ampopQueSatura (up, um, o1);
    };
    a = circuito::Rede();
    b = circuito::Rede();
    c = circuito::Rede();
    if (voice == rato)
    {
        const int in = a.no(), n1 = a.no(), p = a.no(), nm = a.no(), o1 = a.no(), x1 = a.no(), x2 = a.no();
        a.fonte (in);
        a.c (in, n1, 22.0e-9);
        a.r (n1, 0, 1.0e6);
        a.r (n1, p, 1.0e3);
        a.c (p, 0, 1.0e-9);
        a.r (o1, nm, 100.0e3 * curvaA (dr) + 1.0);
        a.c (o1, nm, 100.0e-12);
        a.r (nm, x1, 47.0);
        a.c (x1, 0, 2.2e-6);
        a.r (nm, x2, 560.0);
        a.c (x2, 0, 4.7e-6 * esc);
        ampReal (p, nm, o1);
        a.saida (o1);

        const int e = b.no(), q = b.no(), d = b.no(), f1 = b.no(), f = b.no();
        b.fonte (e);
        b.c (e, q, 4.7e-6);
        b.r (q, d, 1.0e3);
        b.r (d, f1, 1.5e3);
        b.r (f1, f, 100.0e3 * curvaA (1.0 - t) + 1.0);
        b.c (f, 0, 3.3e-9);
        b.r (f, 0, 1.0e6);
        if (massa) b.parDeDiodos (d, 0);
        b.saida (f);
    }
    else if (voice == laranja)
    {
        // O andar do transístor é um sistema à parte (o primeiro), porque também bate nas linhas com a
        // guitarra forte.
        {
            const int in = c.no(), n1 = c.no(), bm = c.no(), b1 = c.no(), bg = c.no();
            c.fonte (in);
            c.c (in, n1, 47.0e-9);
            c.r (n1, 0, 470.0e3);
            c.ampopQueSatura (n1, bm, b1);
            c.r (b1, bm, 47.0e3);
            c.c (b1, bm, 250.0e-12);
            c.r (bm, bg, 4.7e3);
            c.c (bg, 0, 0.47e-6);
            c.saida (b1);
        }
        const int b1 = a.no(), p = a.no(), nm = a.no(), o1 = a.no(), ng = a.no();
        a.fonte (b1);
        a.c (b1, p, 47.0e-9);
        a.r (p, 0, 100.0e3);
        a.r (o1, nm, 4.7e3 + 100.0e3 * curvaA (dr));
        a.c (o1, nm, 100.0e-12);
        a.r (nm, ng, 4.7e3);
        a.c (ng, 0, 0.47e-6 * esc);
        ampReal (p, nm, o1);
        a.saida (o1);

        const int e = b.no(), q = b.no(), d = b.no(), lp = b.no(), hn = b.no(), w = b.no();
        b.fonte (e);
        b.c (e, q, 1.0e-6);
        b.r (q, d, 2.2e3);
        b.c (d, 0, 10.0e-9);
        b.r (d, lp, 6.8e3);
        b.c (lp, 0, 0.1e-6);
        b.c (d, hn, 22.0e-9);
        b.r (hn, 0, 6.8e3);
        b.r (lp, w, 20.0e3 * t + 1.0);
        b.r (w, hn, 20.0e3 * (1.0 - t) + 1.0);
        b.r (w, 0, 1.0e6);
        if (massa) b.parDeDiodos (d, 0);
        b.saida (w);
    }
    else if (voice == setenta)
    {
        const int in = a.no(), p = a.no(), nm = a.no(), o1 = a.no(), ng = a.no();
        const double rg = 4.7e3 + 500.0e3 * curvaA (1.0 - dr);
        a.fonte (in);
        a.c (in, p, 10.0e-9);
        a.r (p, 0, 1.0e6);
        a.r (o1, nm, 1.0e6);
        a.r (nm, ng, rg);
        a.c (ng, 0, 47.0e-9 * esc);
        ampReal (p, nm, o1);
        a.saida (o1);

        const int e = b.no(), q = b.no(), d = b.no();
        b.fonte (e);
        b.c (e, q, 1.0e-6);
        b.r (q, d, 10.0e3);
        b.c (d, 0, 1.0e-9 * std::pow (10.0, (0.5 - t) * 2.0));
        b.r (d, 0, 10.0e3);
        if (massa) b.parDeDiodos (d, 0);
        b.saida (d);
    }
    else
    {
        // Os modos da fase 3 têm todos o mesmo esqueleto: (um andar fixo à frente, que bate nas linhas,
        // no sistema c) um andar de ganho (amp. op. com a sua banda; o Drive na realimentação) e, depois
        // do condensador de saída, uma resistência para os díodos à massa e o tom. Cada linha da tabela
        // são os valores do modo:
        //   cIn/rIn: a entrada (passa-altos); rf0 + rfp·A(Drive): a realimentação, com cf ao lado;
        //   rg com cg (vezes o Aperto) à massa; rs: a resistência para os díodos, com cd à massa;
        //   e o tom (tipo 0: passa-baixo, rt0 + rtp·(1 - Tom) com ct; tipo 1: prateleira de agudos,
        //   rt0 em série com ct·(0,2 + 2 Tom) ao lado, e rtp à massa).
        //   Azul (pouco ganho, banda larga, díodos no laço: dois em série de cada lado);
        //   Aberto (MOSFET à massa, muito ganho, sem bossa; as linhas a 9 ou 18 V contam);
        //   Discreto (dois andares de transístor em cascata, o primeiro com pouca banda, brilhante; corta no laço e à massa);
        //   Natural (corte suave no laço e duro à massa, banda larga, o Tom é o Espectro);
        //   Britânica (LED à massa, médios à frente: o ramo à massa nos 720 Hz);
        //   Metal (um andar fixo de +34 dB com os graves cortados aos 160 Hz, depois o ganho).
        struct Valores { double cIn, rIn, rf0, rfp, cf, rg, cg, rs, cd; int tomTipo; double rt0, rtp, ct; double fixo, fixoRg, fixoCg, fixoCf; };
        static constexpr Valores vs[] = {
            { 47.0e-9, 1.0e6, 10.0e3, 100.0e3, 47.0e-12, 3.3e3, 0.47e-6, 1.0e3, 0.0, 0, 2.2e3, 10.0e3, 10.0e-9, 0.0, 0.0, 0.0, 0.0 },        // Azul
            { 0.1e-6, 1.0e6, 1.0e3, 1.0e6, 100.0e-12, 4.7e3, 0.47e-6, 2.2e3, 1.0e-9, 0, 1.0e3, 25.0e3, 10.0e-9, 0.0, 0.0, 0.0, 0.0 },      // Aberto
            { 47.0e-9, 100.0e3, 1.0e3, 100.0e3, 100.0e-12, 2.2e3, 0.22e-6, 4.7e3, 2.2e-9, 1, 10.0e3, 10.0e3, 2.2e-9, 10.0, 2.2e3, 4.7e-6, 470.0e-12 }, // Discreto
            { 0.1e-6, 1.0e6, 4.7e3, 100.0e3, 100.0e-12, 4.7e3, 0.47e-6, 2.2e3, 0.0, 1, 4.7e3, 10.0e3, 1.0e-9, 0.0, 0.0, 0.0, 0.0 },         // Natural
            { 47.0e-9, 1.0e6, 10.0e3, 220.0e3, 100.0e-12, 2.2e3, 0.1e-6, 1.0e3, 4.7e-9, 0, 1.0e3, 22.0e3, 10.0e-9, 0.0, 0.0, 0.0, 0.0 },    // Britânica
            { 22.0e-9, 100.0e3, 2.2e3, 100.0e3, 100.0e-12, 2.2e3, 0.1e-6, 2.2e3, 4.7e-9, 0, 2.2e3, 22.0e3, 4.7e-9, 48.0, 1.0e3, 1.0e-6, 100.0e-12 } // Metal
        };
        const auto& v = vs[juce::jlimit (0, 5, voice - azul)];
        int entrada = 0;
        if (v.fixo > 0.0)
        {
            const int in = c.no(), p1 = c.no(), bm = c.no(), b1 = c.no(), bg = c.no();
            c.fonte (in);
            c.c (in, p1, v.cIn);
            c.r (p1, 0, 470.0e3);
            c.ampopQueSatura (p1, bm, b1);
            c.r (b1, bm, v.fixoRg * (v.fixo - 1.0));
            c.c (b1, bm, v.fixoCf);   // (a largura de banda do andar: o transístor não vai muito acima dos 15 a 30 kHz)
            c.r (bm, bg, v.fixoRg);
            c.c (bg, 0, v.fixoCg);
            c.saida (b1);
            entrada = a.no();
            a.fonte (entrada);
        }
        else
        {
            entrada = a.no();
            a.fonte (entrada);
        }
        const int p = a.no(), nm = a.no(), o1 = a.no(), ng = a.no();
        a.c (entrada, p, v.fixo > 0.0 ? 47.0e-9 : v.cIn);
        a.r (p, 0, v.rIn);
        a.r (o1, nm, v.rf0 + v.rfp * curvaA (dr));
        a.c (o1, nm, v.cf);
        a.r (nm, ng, v.rg);
        a.c (ng, 0, v.cg * esc);
        ampReal (p, nm, o1);
        a.saida (o1);

        const int e = b.no(), q = b.no(), d = b.no(), out = b.no();
        b.fonte (e);
        b.c (e, q, 1.0e-6);
        b.r (q, d, v.rs);
        if (v.cd > 0.0)
            b.c (d, 0, v.cd);
        if (v.tomTipo == 0)
        {
            b.r (d, out, v.rt0 + v.rtp * (1.0 - t));
            b.c (out, 0, v.ct);
            b.r (out, 0, 1.0e6);
        }
        else
        {
            b.r (d, out, v.rt0);
            b.c (d, out, v.ct * (0.2 + 2.0 * t));
            b.r (out, 0, v.rtp);
        }
        if (massa) b.parDeDiodos (d, 0);
        b.saida (out);
    }
}

void Overdrive::montaCircuito (int voice, double T, float drive, float tom, float graves, float apertoHz)
{
    circuito::Rede a, b, c;
    if (voice == transparente)
        redesTransparente (a, b, drive, tom, graves, apertoHz);
    else if (modoNovo (voice))
        redesNovas (a, b, c, voice, drive, tom, apertoHz, lastOnde, lastLento);
    else
        redesClassico (a, b, voice == apertado, drive, tom, graves, apertoHz);
    if (circT != T)
    {
        // Outra taxa (a Qualidade mudou) ou outra voz: as histórias começam do zero.
        andarA.reset();
        andarB.reset();
        andarC.reset();
        andarA.pronto = andarB.pronto = andarC.pronto = false;
    }
    andarA.atualiza (a, T);
    andarB.atualiza (b, T);
    comC = c.nNos > 0 && andarC.atualiza (c, T);
    andarA.linha = andarC.linha = linhaDe (lastAlim);
    andarA.joelho = andarC.joelho = modoNovo (voice) ? joelhoDist : 0.9;
    // Os díodos veem a rede como uma resistência K (a equação é a de sempre: v + K·i(v) = p). A
    // média (anti-aliasing): a dos díodos entra nas histórias; a do amp. op. do Transparente só
    // nas saídas (ver Circuito.h).
    using Andar = circuito::Andar<Diodos>;
    if (voice == transparente)
    {
        diodos.configura (germanio, andarB.s.K);
        andarA.media = Andar::nasSaidas;
        andarB.media = Andar::nasHistorias;
    }
    else if (modoNovo (voice))
    {
        // Os modos novos: os díodos do laço (se os houver) no primeiro sistema, os da massa no segundo,
        // cada par com a sua curva. O amp. op. que bate nas linhas leva a média só nas saídas.
        if (andarA.s.tipo == circuito::Rede::diodos)
            diodos.configura (lastDiodo, andarA.s.K, lastSerie);
        if (andarB.s.tipo == circuito::Rede::diodos)
            diodos2.configura (lastDiodo, andarB.s.K, lastSerie);
        // (v1.28) No Metal e no Laranja, com sobreamostragem, entra também nas histórias: a mesma conta, e na Normal o aliasing de uma nota aguda
        // com o Drive no máximo desce de -60 para -68 dB (Metal) e de -68 para -81 (Laranja), com o timbre a menos de 0,4 dB. Nas outras vozes
        // mexia mais no brilho do que no aliasing.
        const bool tambemNasHistorias = (voice == metal || voice == laranja) && T * rate < 0.13;
        andarA.media = andarA.s.tipo == circuito::Rede::diodos || tambemNasHistorias ? Andar::nasHistorias : Andar::nasSaidas;
        andarB.media = andarB.s.tipo == circuito::Rede::diodos ? Andar::nasHistorias : Andar::semMedia;
        andarC.media = Andar::nasSaidas;
        andarA.acertaMedia (diodos);
        andarB.acertaMedia (diodos2);
        if (comC)
            andarC.acertaMedia (diodos);
        circT = T;
        circDrive = drive;
        circTom = tom;
        circGraves = graves;
        circAperto = apertoHz;
        return;
    }
    else
    {
        diodos.configura (lastDiodo, andarA.s.K, lastSerie);
        andarA.media = Andar::nasHistorias;
        andarB.media = Andar::semMedia;
    }
    andarA.acertaMedia (diodos);
    andarB.acertaMedia (diodos);
    circT = T;
    circDrive = drive;
    circTom = tom;
    circGraves = graves;
    circAperto = apertoHz;
}

// --- Os díodos (equação de Shockley: i = Is·(e^(v/(n·Vt)) - 1)) ---

void Diodos::configura (int tipo, double r, int serie)
{
    constexpr double vt = 0.02585;   // a 27 °C
    struct D { double is, n; };
    // Valores típicos das folhas de dados (1N914, 1N34A, LED vermelho); o Germânio com os dois
    // díodos um pouco diferentes, como são na prática.
    // v0.91: o MOSFET ligado como díodo (porta à fonte: joelho largo e alto, ~1,2 V a 1 mA, como o
    // BS170 dos circuitos de corte a MOSFET) e o Schottky (BAT41: ~0,3 V a 1 mA). Sem díodos: oito de
    // silício em série (~4,7 V), acima das linhas do amp. op. a 9 V: quem corta é o amp. op.
    const D si { 2.52e-9, 1.752 }, ge1 { 1.5e-6, 1.6 }, ge2 { 3.0e-6, 1.75 }, ledV { 1.0e-18, 1.9 },
            mos { 1.0e-10, 3.0 }, sch { 4.0e-8, 1.07 };
    D um = si, outro = si;
    double nUm = 1.0, nOutro = 1.0;   // quantos díodos em série de cada lado
    switch (tipo)
    {
        case Overdrive::germanio:    um = ge1; outro = ge2; break;
        case Overdrive::led:         um = outro = ledV; break;
        case Overdrive::assimetrico: nOutro = 2.0; break;
        case Overdrive::mosfet:      um = outro = mos; break;
        case Overdrive::schottky:    um = outro = sch; break;
        case Overdrive::semDiodos:   nUm = nOutro = 8.0; break;
        default: break;
    }
    if (tipo != Overdrive::semDiodos)
    {
        // (o índice 0, «do modo», já chega aqui resolvido: Overdrive::serieDe)
        static constexpr double emSerie[Overdrive::numSeries][2] = { { 1.0, 1.0 }, { 1.0, 1.0 }, { 2.0, 1.0 }, { 2.0, 2.0 }, { 3.0, 2.0 } };
        const auto& e = emSerie[juce::jlimit (0, Overdrive::numSeries - 1, serie)];
        nUm *= e[0];
        nOutro *= e[1];
    }
    a1 = um.n * vt * nUm;         // em série: a tensão divide-se pelos díodos do mesmo lado
    a2 = outro.n * vt * nOutro;
    k1 = r * um.is;
    k2 = r * outro.is;
}

double Diodos::resolve (double u, double palpite) const
{
    double e1 = 0.0, e2 = 0.0, vE = 0.0;
    return resolve (u, palpite, e1, e2, vE);
}

double Diodos::resolve (double u, double palpite, double& e1, double& e2, double& vE) const
{
    // Para u < 0, o mesmo problema com os lados trocados.
    e1 = e2 = 1.0;
    vE = 0.0;
    if (! std::isfinite (u))
        return 0.0;
    const bool neg = u < 0.0;
    const double au = std::min (std::abs (u), 1.0e6);
    const double A1 = neg ? a2 : a1, A2 = neg ? a1 : a2, K1 = neg ? k2 : k1, K2 = neg ? k1 : k2;
    // f(v) = v + K1 (e^(v/A1) - 1) - K2 (e^(-v/A2) - 1) - au: convexa e a subir; a partir de um
    // ponto acima da raiz, o método de Newton desce até ela sem passar. De um ponto abaixo, a
    // primeira volta salta para cima dela (convexa) e daí desce; o salto não passa de vMax, que
    // está sempre acima da raiz.
    // vMax só se calcula quando é preciso (custa um logaritmo): sem palpite, ou quando um passo
    // sobe (só da primeira volta, a partir de um palpite abaixo da raiz). O palpite é a raiz de um
    // u vizinho (poucos volts): as exponenciais dele não transbordam; e a raiz nunca passa de au.
    double vMax = -1.0;
    auto teto = [&] { if (vMax < 0.0) vMax = std::min (au, A1 * std::log1p (au / K1)); return vMax; };
    double v = std::isfinite (palpite) ? juce::jlimit (0.0, au, neg ? -palpite : palpite) : teto();
    double p1 = 1.0, p2 = 1.0;   // as exponenciais no v devolvido
    bool chegou = false;
    // A segunda exponencial tira-se da primeira quando os dois lados têm a mesma inclinação
    // (silício, LED: 1/e1) ou o dobro (o assimétrico: 1/raiz de e1): uma exponencial por volta.
    const double razao = A1 / A2;
    const int atalho = std::abs (razao - 1.0) < 1.0e-12 ? 1 : std::abs (razao - 0.5) < 1.0e-12 ? 2 : std::abs (razao - 2.0) < 1.0e-12 ? 3 : 0;
    auto exps = [&] (double vv)
    {
        p1 = std::exp (vv / A1);
        p2 = atalho == 1 ? 1.0 / p1 : atalho == 2 ? 1.0 / std::sqrt (p1) : atalho == 3 ? 1.0 / (p1 * p1) : std::exp (-vv / A2);
    };
    for (int it = 0; it < 30 && ! chegou; ++it)
    {
        exps (v);
        const double f = v + K1 * (p1 - 1.0) - K2 * (p2 - 1.0) - au;
        const double passo = f / (1.0 + K1 * p1 / A1 + K2 * p2 / A2);
        // Já perto (o passo que falta é menos de uma parte em dez mil milhões): este v e as suas
        // exponenciais servem à antiderivada (que não sai do sítio com um erro tão pequeno em v)
        // sem as calcular outra vez; o v devolvido leva ainda esse último passo.
        chegou = std::abs (passo) < 1.0e-10 * (1.0 + v);
        if (chegou)
        {
            vE = neg ? -v : v;
            v -= passo;
        }
        else
            v = passo < 0.0 ? std::min (v - passo, teto()) : v - passo;
    }
    if (! chegou)
    {
        exps (v);
        vE = neg ? -v : v;
    }
    // Do lado negativo, e1 é a do díodo de cima (a1) com -v: são as mesmas duas, trocadas.
    e1 = neg ? p2 : p1;
    e2 = neg ? p1 : p2;
    return neg ? -v : v;
}

double Diodos::antiderivada (double u) const
{
    double v = 0.0;
    return antiderivada (u, std::numeric_limits<double>::quiet_NaN(), v);
}

double Diodos::antiderivada (double u, double palpite, double& v) const
{
    // F(u) = u·v - ∫0^v u(w) dw = u·v - v²/2 - K1 a1 (e1 - 1) + K1 v - K2 a2 (e2 - 1) - K2 v.
    v = 0.0;
    if (! std::isfinite (u))
        return 0.0;
    u = juce::jlimit (-1.0e6, 1.0e6, u);
    double e1 = 1.0, e2 = 1.0, w = 0.0;
    v = resolve (u, palpite, e1, e2, w);
    return u * w - 0.5 * w * w - k1 * a1 * (e1 - 1.0) + k1 * w - k2 * a2 * (e2 - 1.0) - k2 * w;
}

void Overdrive::prepare (double sampleRate, int maxBlockSize)
{
    rate = sampleRate;
    maxBlockSize = juce::jmax (1, maxBlockSize);
    for (auto* o : { &os2, &os4, &os8, &os16 })
    {
        o->initProcessing ((size_t) maxBlockSize);
        o->reset();
    }
    osDentro.initProcessing ((size_t) maxBlockSize * 16);
    osDentro.reset();
    semSalto.prepare (sampleRate);
    atrasoSoa = -1;
    dryDelay.reset();
    pre.assign ((size_t) maxBlockSize, 0.0f);
    molhado.assign ((size_t) maxBlockSize, 0.0f);
    seco.assign ((size_t) maxBlockSize, 0.0f);
    capturaAnel.assign ((size_t) capturaAtrasoMax, 0.0f);
    capturaEscrita = 0;
    capturaGanho.reset (sampleRate, 0.05);
    capturaGanho.setCurrentAndTargetValue (1.0f);
    bypass.prepare (sampleRate);
    gain.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);
    toneCoef.reset (sampleRate, 0.05);
    bassNow.reset (sampleRate, 0.05);
    bassNow.setCurrentAndTargetValue (0.25f);
    lpCoefNow.reset (sampleRate, 0.05);
    finoNow.reset (sampleRate, 0.05);
    finoNow.setCurrentAndTargetValue (0.0f);
    midDbNow.reset (sampleRate, 0.05);
    midDbNow.setCurrentAndTargetValue (0.0f);
    midHzNow.reset (sampleRate, 0.05);
    midHzNow.setCurrentAndTargetValue (800.0f);
    mixNow.reset (sampleRate, 0.05);
    mixNow.setCurrentAndTargetValue (1.0f);
    apertoNow.reset (sampleRate, 0.05);
    apertoNow.setCurrentAndTargetValue (tightOrigem);
    driveNow.reset (sampleRate, 0.05);
    tomNow.reset (sampleRate, 0.05);
    gravesNow.reset (sampleRate, 0.05);
    driveNow.setCurrentAndTargetValue (5.0f);
    tomNow.setCurrentAndTargetValue (5.0f);
    gravesNow.setCurrentAndTargetValue (5.0f);
    voltsNow = voltsOrigem;
    circT = 0.0;
    hiCutHzNow.reset (sampleRate, 0.05);
    hiCutHzNow.setCurrentAndTargetValue (corteAgudosDesligado);
    tomPosNow.reset (sampleRate, 0.05);
    tomPosNow.setCurrentAndTargetValue (5.0f);
    tomGravesNow.reset (sampleRate, 0.05);
    tomGravesNow.setCurrentAndTargetValue (5.0f);
    ganhoNow.reset (sampleRate, 0.05);
    ganhoNow.setCurrentAndTargetValue (1.0f);
    limpoNow.reset (sampleRate, 0.03);
    limpoNow.setCurrentAndTargetValue (0.0f);
    soloNow.reset (sampleRate, 0.03);
    soloNow.setCurrentAndTargetValue (1.0f);
    luzAgora = 0.0f;
    luzCorte.store (0.0f);
    lastTipoTom = tomDoModo;
    hiCutMix.reset (sampleRate, 0.03);
    hiCutMix.setCurrentAndTargetValue (0.0f);
    brilhoEq.prepare (sampleRate, juce::jmin (3500.0, 0.4 * sampleRate), 0.7f);
    brilhoDb = 0.0f;
    voiceFade.reset (sampleRate, 0.005);
    voiceFade.setCurrentAndTargetValue (1.0f);
    hpCoefOrigem = hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 720.0 / sampleRate);
    tightCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 150.0 / sampleRate);
    dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 20.0 / sampleRate);
    hp70Coef = (float) std::exp (-juce::MathConstants<double>::twoPi * 70.0 / sampleRate);
    saidaCoef = onePoleCoef (juce::jmin (8500.0, 0.4 * sampleRate), sampleRate);
    {
        // A bossa da voz Médios: +6 dB a 800 Hz, Q 0,8 (filtro de pico do "Audio EQ Cookbook" de
        // R. Bristow-Johnson, de uso livre).
        const double A = std::pow (10.0, 6.0 / 40.0);
        const double w = juce::MathConstants<double>::twoPi * juce::jmin (800.0, 0.45 * sampleRate) / sampleRate;
        const double alpha = std::sin (w) / (2.0 * 0.8), a0 = 1.0 + alpha / A;
        midB0 = (float) ((1.0 + alpha * A) / a0);
        midB1 = (float) (-2.0 * std::cos (w) / a0);
        midB2 = (float) ((1.0 - alpha * A) / a0);
        midA1 = midB1;
        midA2 = (float) ((1.0 - alpha / A) / a0);
    }
    lastVoice = suave;
    lastDiodo = silicio;
    lastAlim = 0;
    folgaNow = 1.0f;
    diodos.configura (silicio, 150.0e3);
    reset();
}

void Overdrive::reset()
{
    hp = hpPrev = toneState = 0.0f;
    tight = tightPrev = dc = dcPrev = midZ1 = midZ2 = 0.0f;
    lpu = saidaLp = 0.0f;
    curve.reset (lastVoice == suave ? shapeAntiderivative : asymAntiderivative);
    diodos.reset();
    diodos2.reset();
    slewAntes = 0.0;
    linhaAntesX = linhaAntesF = 0.0;
    hp70 = hp70Prev = 0.0f;
    tomEqA.reset();
    tomEqB.reset();
    limpoLpW = limpoLpS = 0.0f;
    midEq.reset();
    andarA.reset();
    andarB.reset();
    andarC.reset();
    hiCut.reset();
    brilhoEq.reset();
    std::fill (capturaAnel.begin(), capturaAnel.end(), 0.0f);
}

// F2: a perda de sinal/ruído (dB, ponderação A) de cada modo com o Drive a 2,5, 5, 7,5 e 10, medida
// pelo teste do ruído (TesteOverdrive.h, a guitarra sintética e um piso de -93 dBFS); entre os pontos
// a direito, abaixo dos 2,5 até 0 no Drive 0 (com pouco ganho o pedal quase não levanta ruído).
float Overdrive::ruidoDb (int voice, float drive)
{
    static constexpr float med[numVoices][4] = {
        { 0.9f, 4.3f, 9.5f, 15.7f }, { -1.8f, 1.6f, 6.7f, 12.9f }, { 2.2f, 4.6f, 8.6f, 25.1f }, { 7.7f, 11.3f, 17.1f, 24.0f },
        { 4.5f, 8.8f, 14.9f, 21.4f }, { 1.4f, 6.1f, 13.2f, 21.1f }, { 23.2f, 33.7f, 40.7f, 44.9f }, { 19.9f, 23.6f, 29.6f, 36.9f },
        { 12.9f, 19.6f, 27.6f, 35.9f }, { -1.0f, 1.6f, 6.7f, 14.0f }, { -0.7f, 7.7f, 16.0f, 22.7f }, { 18.0f, 24.9f, 33.2f, 41.6f },
        { 5.8f, 9.0f, 14.7f, 21.9f }, { -0.8f, 2.7f, 8.9f, 16.4f }, { 30.4f, 36.5f, 44.6f, 53.3f } };
    if (voice == captura)
        return 0.0f;   // F5: o ruído de uma captura depende do modelo (não se sabe)
    const auto& m = med[juce::jlimit (0, numVoices - 1, voice)];
    const float dr = juce::jlimit (0.0f, 10.0f, drive);
    if (dr < 2.5f)
        return juce::jmax (0.0f, m[0]) * dr / 2.5f;
    const float pos = dr / 2.5f - 1.0f;
    const int i = juce::jmin (2, (int) pos);
    return juce::jmax (0.0f, m[i] + (pos - (float) i) * (m[i + 1] - m[i]));
}

int Overdrive::getQualityLatency (int quality) const
{
    quality = juce::jlimit (0, numQualidades - 1, quality);
    return quality == 0 ? 0 : juce::roundToInt (osDe (quality).getLatencyInSamples());
}

void Overdrive::process (float* d, int n, bool on, float drive, float tone, float level, int voice, float bass, int quality)
{
    process (d, n, on, drive, tone, level, voice, bass, quality, Extras());
}

void Overdrive::process (float* d, int n, bool on, float drive, float tone, float level, int voice, float bass, int quality, const Extras& ex)
{
    quality = juce::jlimit (0, numQualidades - 1, quality);
    // Mudou a Qualidade: a sobreamostragem começa limpa (v1.03: com o pedal a tocar, só depois de ele sair,
    // como nas trocas de voz).
    const bool mudouQualidade = quality != lastQuality;
    auto trocaQualidade = [this, quality]
    {
        lastQuality = quality;
        for (auto* o : { &os2, &os4, &os8, &os16 })
            o->reset();
        osDentro.reset();
    };
    // F5: no modo Captura NAM o atraso é o da captura (o som direto espera por ela; a Qualidade não conta).
    const bool emCaptura = voice == captura;
    if (emCaptura && ex.captura != nullptr)
        ex.captura->apanha();
    const int atrasoCaptura = latenciaCaptura (ex.captura);
    // (v1.03) As duas linhas do som direto recebem-no sempre, para a que passar a soar já estar cheia. Se o atraso
    // que se ouve mudar, ou se a captura ganhar ou perder o modelo, o semSalto tapa o salto.
    auto direto = [this, atrasoCaptura] (float* x, int num, bool captado, int q)
    {
        const int daQualidade = getQualityLatency (q), agora = captado ? atrasoCaptura : daQualidade;
        if (atrasoSoa >= 0 && agora != atrasoSoa)
            semSalto.trocou();
        atrasoSoa = agora;
        for (int i = 0; i < num; ++i)
        {
            const float a = dryDelay.process (x[i], daQualidade), b = capturaSeco (x[i], atrasoCaptura);
            x[i] = captado ? b : a;
        }
    };

    const bool estava = bypass.isActive();
    bypass.setOn (on);
    if (! bypass.isActive())
    {
        if (mudouQualidade)
            trocaQualidade();
        luzAgora = 0.0f;
        luzCorte.store (0.0f, std::memory_order_relaxed);
        // Desligado, com a Qualidade Alta ou Máxima: o mesmo atraso de quando está ligado.
        direto (d, n, emCaptura, quality);
        semSalto.process (d, n);
        return;
    }

    if (const bool tem = emCaptura && ex.captura != nullptr && ex.captura->temModelo(); std::exchange (tinhaModelo, tem) != tem && emCaptura && lastVoice == captura)
        semSalto.trocou();
    voice = juce::jlimit (0, (int) captura, voice);
    const int diodo = diodoDe (voice, ex.diodo);
    const int serie = serieDe (voice, ex.serie);
    const bool mudouDiodo = modoDiodos (voice) && (diodo != lastDiodo || serie != lastSerie);
    const int alim = juce::jlimit (0, numAlim - 1, ex.alimentacao);
    const int onde = cortaDe (voice, juce::jlimit (0, numOndes - 1, ex.ondeCorta));
    const bool lento = lentoDe (voice, juce::jlimit (0, numAmps - 1, ex.ampOp));
    // B4: o tom à parte só nos modos novos (nos de antes o Tom é sempre o do modo).
    // (F5: na captura também; lá o «do modo» é sem tom.)
    const int tipoTom = modoNovo (voice) || voice == captura ? juce::jlimit (0, numTipoTom - 1, ex.tipoTom) : (int) tomDoModo;
    const bool mudouDist = modoNovo (voice) && (onde != lastOnde || lento != lastLento || tipoTom != lastTipoTom);
    bool trocouAgora = false;
    if (voice != lastVoice || mudouDiodo || alim != lastAlim || mudouDist || (tipoTom != lastTipoTom && ! modoNovo (voice)) || mudouQualidade)
    {
        // Mudou a voz (ou os díodos, ou a Alimentação) com o som a passar: primeiro o pedal sai
        // (5 ms, ainda com a voz antiga); quando já não se ouve, troca-se a curva e os filtros, e
        // volta a entrar.
        // (v1.03) Acabado de ligar, o pedal ainda não se ouve: troca-se logo.
        if (voiceFade.getCurrentValue() > 0.0f && estava)
        {
            voiceFade.setTargetValue (0.0f);
            voice = lastVoice;
            quality = lastQuality;
        }
        else
        {
            trocouAgora = true;
            if (mudouQualidade)
                trocaQualidade();
            curve.prevF = (voice == suave ? shapeAntiderivative : asymAntiderivative) (curve.prevX);
            tight = tightPrev = dc = dcPrev = midZ1 = midZ2 = 0.0f;
            hp = hpPrev = toneState = 0.0f;
            lpu = saidaLp = 0.0f;
            lastVoice = voice;
            lastAlim = alim;
            folgaNow = folga (alim);
            if (modoDiodos (voice))
            {
                lastDiodo = diodo;
                lastSerie = serie;
                diodos.configura (diodo, 1.0e3, serie);
                diodos.reset();
                diodos2.reset();
            }
            if (modoNovo (voice))
            {
                lastOnde = onde;
                lastLento = lento;
            }
            lastTipoTom = tipoTom;
            tomEqA.reset();
            tomEqB.reset();
            tomPosNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 10.0f, tone));
            tomGravesNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 10.0f, ex.tomGraves));
            tomEqA.poe (coefsTom (tipoTom == tomDoModo ? -1 : tipoTom, tomPosNow.getCurrentValue(), tomGravesNow.getCurrentValue()));
            tomEqB.poe (coefsTom (tipoTom == tomDoModo ? -1 : 10 + tipoTom, tomPosNow.getCurrentValue(), tomGravesNow.getCurrentValue()));
            slewAntes = 0.0;
            linhaAntesX = linhaAntesF = 0.0;
            hp70 = hp70Prev = 0.0f;
            // Os modos de circuito: as matrizes fazem-se outra vez, com as histórias a zero e os
            // botões já no sítio.
            circT = 0.0;
            driveNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 10.0f, drive));
            tomNow.setCurrentAndTargetValue (tipoTom == tomDoModo ? juce::jlimit (0.0f, 10.0f, tone) : 5.0f);
            gravesNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 10.0f, bass));
            voiceFade.setTargetValue (1.0f);
        }
    }
    else
        voiceFade.setTargetValue (1.0f);

    // O Nível compensa o Drive: sem isto, com o Nível a 5, o volume ia de -7 dB (Drive 0) a +6,3 dB
    // (Drive 10) do som sem pedal. Medido nos Drive 0, 2,5, 5, 7,5 e 10 (Tom 5) e interpolado entre
    // eles, como os outros pedais: a meio caminho entre a guitarra sintética dos testes (onde fica
    // de +0,6 a +1,2 dB) e a DI de referência de ..\audicao (de -0,6 a -1,2 dB).
    // As vozes de 29/11/2026 e as da v0.26 foram medidas só com a guitarra sintética (não havia a
    // DI à mão) e postas onde a Suave fica com ela, cerca de +0,9 dB.
    static constexpr float compensacaoDb[2][5] = { { 7.6f, 2.1f, -1.7f, -3.9f, -5.1f },
                                                   { 5.0f, -1.0f, -5.1f, -7.5f, -8.7f } };
    // O Corte duro, por díodo (Silício, Germânio, LED, Assimétrico). v0.40: medido outra vez com a
    // curva A do Drive e o andar de ganho novo (guitarra sintética, +0,9 dB).
    static constexpr float compDuroDb[numDiodos][5] = { { 3.0f, 1.7f, 0.1f, -1.4f, -2.6f }, { 8.9f, 7.8f, 6.3f, 4.6f, 3.1f },
                                                        { -1.1f, -3.7f, -6.9f, -9.3f, -10.6f }, { 1.3f, -0.4f, -2.6f, -4.5f, -5.9f },
                                                        { -1.2f, -3.3f, -6.1f, -8.4f, -10.0f }, { 6.7f, 5.8f, 4.4f, 3.1f, 1.9f }, { -3.0f, -6.3f, -11.3f, -16.4f, -19.9f } };
    // v0.88: os modos de circuito, com a guitarra em volts (placa de 12 dBu) e a guitarra sintética
    // (+0,9 dB): o Clássico e o Apertado por díodo, e o Transparente.
    // (Com a guitarra tão forte quem manda no volume é o som limpo que estes circuitos deixam
    // passar: quase não muda com o Drive. Tabelas feitas com docs/dsp/bancada-overdrive/nivel.py.)
    static constexpr float compClassicoDb[numDiodos][5] = { { 13.2f, 13.1f, 13.0f, 12.9f, 12.8f }, { 16.4f, 16.3f, 16.3f, 16.3f, 16.3f },
                                                            { 7.1f, 6.6f, 6.0f, 5.4f, 4.9f }, { 11.6f, 11.4f, 11.2f, 11.0f, 10.8f },
                                                            { 8.4f, 8.1f, 7.6f, 7.1f, 6.7f }, { 15.1f, 15.1f, 15.0f, 15.0f, 15.0f }, { 3.8f, 2.9f, 1.3f, -0.3f, -1.4f } };
    static constexpr float compApertadoDb[numDiodos][5] = { { 13.9f, 13.2f, 12.6f, 12.2f, 11.9f }, { 16.4f, 16.3f, 16.2f, 16.2f, 16.2f },
                                                            { 12.0f, 9.9f, 7.0f, 4.9f, 3.8f }, { 13.2f, 12.2f, 11.0f, 10.2f, 9.8f },
                                                            { 11.0f, 9.5f, 7.5f, 6.1f, 5.4f }, { 14.4f, 14.3f, 14.1f, 14.0f, 13.9f }, { 10.4f, 7.9f, 3.9f, 0.0f, -2.3f } };
    // v0.91: os modos novos, por díodo (onde corta e o amp. op. do modo). Estas e as linhas novas
    // dos díodos (MOSFET, Schottky, Sem díodos) a meio caminho entre a guitarra sintética e uma DI
    // verdadeira (a do utilizador, 18/12/2026; docs/dsp/bancada-overdrive/nivel_dist.py).
    static constexpr float compNovoDb[numVoices - rato][numDiodos][5] = {
        { { 17.9f, 9.5f, 8.5f, 8.1f, 8.0f }, { 22.8f, 15.6f, 14.6f, 14.2f, 14.1f }, { 16.0f, 1.3f, 0.0f, -0.5f, -0.7f }, { 16.8f, 6.2f, 5.2f, 4.7f, 4.6f },
          { 16.2f, 3.6f, 2.4f, 1.9f, 1.7f }, { 21.5f, 15.4f, 14.5f, 14.2f, 14.1f }, { 15.9f, -2.9f, -4.8f, -5.4f, -5.6f } },
        { { 20.6f, 20.3f, 19.7f, 19.1f, 18.6f }, { 27.2f, 26.9f, 26.3f, 25.7f, 25.2f }, { 13.0f, 12.5f, 11.7f, 10.8f, 10.1f }, { 17.6f, 17.2f, 16.6f, 15.9f, 15.3f },
          { 15.1f, 14.7f, 13.9f, 13.1f, 12.5f }, { 26.4f, 26.2f, 25.7f, 25.2f, 24.7f }, { 10.9f, 10.3f, 9.3f, 8.2f, 7.4f } },
        { { 16.2f, 13.3f, 11.3f, 10.2f, 9.7f }, { 23.9f, 21.2f, 19.2f, 18.1f, 17.5f }, { 12.4f, 7.3f, 3.7f, 1.8f, 1.0f }, { 14.6f, 10.9f, 8.4f, 7.1f, 6.6f },
          { 13.1f, 8.8f, 5.8f, 4.3f, 3.6f }, { 21.0f, 18.9f, 17.4f, 16.5f, 16.1f }, { 12.3f, 7.1f, 3.3f, 1.3f, 0.5f } },
        { { 7.4f, 6.9f, 6.1f, 5.2f, 4.7f }, { 11.5f, 11.4f, 11.3f, 11.1f, 11.0f }, { 5.0f, 3.9f, 1.6f, -1.1f, -3.2f }, { 6.4f, 5.6f, 4.4f, 3.0f, 2.1f }, { 5.3f, 4.3f, 2.6f, 0.6f, -0.7f }, { 10.3f, 10.1f, 9.9f, 9.6f, 9.4f }, { 5.0f, 3.9f, 1.7f, -1.1f, -3.2f } },
        { { 18.2f, 12.7f, 11.0f, 10.3f, 9.9f }, { 24.4f, 19.6f, 17.8f, 17.0f, 16.5f }, { 15.6f, 5.6f, 2.7f, 1.5f, 1.0f }, { 16.9f, 9.9f, 7.8f, 6.9f, 6.5f }, { 16.0f, 7.5f, 5.0f, 4.1f, 3.6f }, { 22.4f, 18.5f, 17.1f, 16.5f, 16.1f }, { 15.5f, 3.0f, -1.5f, -3.3f, -4.1f } },
        { { 16.6f, 16.3f, 16.1f, 16.0f, 15.9f }, { 24.2f, 24.2f, 24.1f, 24.1f, 24.1f }, { 8.7f, 7.6f, 6.9f, 6.4f, 6.1f }, { 13.6f, 13.2f, 12.8f, 12.6f, 12.5f }, { 11.0f, 10.2f, 9.7f, 9.4f, 9.2f }, { 22.8f, 22.7f, 22.6f, 22.5f, 22.5f }, { 5.9f, 4.4f, 2.9f, 1.9f, 1.4f } },
        { { 18.5f, 17.8f, 16.7f, 15.8f, 15.3f }, { 25.9f, 25.7f, 25.5f, 25.4f, 25.3f }, { 14.5f, 12.9f, 10.1f, 7.3f, 5.6f }, { 16.8f, 15.8f, 14.2f, 12.9f, 12.2f }, { 15.3f, 14.0f, 11.9f, 10.0f, 8.9f }, { 23.4f, 23.1f, 22.6f, 22.3f, 22.1f }, { 14.0f, 12.1f, 8.5f, 4.3f, 1.3f } },
        { { 14.1f, 13.2f, 11.9f, 10.8f, 10.0f }, { 20.2f, 19.4f, 18.2f, 17.0f, 16.2f }, { 8.5f, 6.8f, 4.5f, 2.6f, 1.5f }, { 11.7f, 10.5f, 8.9f, 7.5f, 6.7f }, { 9.9f, 8.4f, 6.5f, 4.8f, 3.9f }, { 19.4f, 18.7f, 17.7f, 16.7f, 16.0f }, { 6.9f, 4.6f, 1.1f, -1.8f, -3.4f } },
        { { 9.5f, 9.4f, 9.2f, 8.9f, 8.8f }, { 16.2f, 16.0f, 15.8f, 15.5f, 15.4f }, { 0.8f, 0.6f, 0.3f, 0.0f, -0.2f }, { 6.2f, 6.0f, 5.8f, 5.5f, 5.4f }, { 3.3f, 3.1f, 2.8f, 2.6f, 2.4f }, { 15.7f, 15.6f, 15.4f, 15.2f, 15.0f }, { -4.2f, -4.5f, -5.0f, -5.4f, -5.6f } } };
    static constexpr float compTransparenteDb[5] = { 2.2f, 2.6f, 2.7f, 2.4f, 2.3f };
    // E o botão Graves: mais graves a entrar dão mais volume, e mais com pouco Drive do que com
    // muito. Acerto por voz, medido nos Graves 0 e 10 com o Drive a 2,5 e a 7,5 (a direito entre
    // os dois e para fora deles); dos Graves 5, onde não há acerto, vai a direito para cada lado.
    static constexpr float gravesDb[numVoices][2][2] = { { { 1.7f, 0.6f }, { -3.2f, -0.9f } },
                                                         { { 1.8f, 0.6f }, { -3.1f, -0.9f } },
                                                         { { 0.7f, 0.5f }, { -1.2f, -0.8f } },
                                                         { { 0.6f, 0.6f }, { -1.8f, -1.8f } },
                                                         { { 0.6f, 0.3f }, { -1.1f, -0.6f } },
                                                         { { 0.6f, 0.5f }, { -1.7f, -1.4f } },
                                                         { { 0.1f, 0.0f }, { -0.2f, -0.1f } },
                                                         { { 0.3f, 0.2f }, { -0.5f, -0.3f } },
                                                         { { 0.2f, 0.1f }, { -0.4f, -0.1f } },
                                                         { { 0.4f, 0.3f }, { -0.9f, -0.7f } },
                                                         { { 0.2f, 0.2f }, { -0.5f, -0.3f } },
                                                         { { 0.1f, 0.0f }, { -0.2f, -0.1f } },
                                                         { { 0.2f, 0.2f }, { -0.5f, -0.3f } },
                                                         { { 0.3f, 0.1f }, { -0.4f, -0.3f } },
                                                         { { 0.1f, 0.0f }, { -0.1f, -0.1f } } };
    const float dr = juce::jlimit (0.0f, 10.0f, drive);
    const float posicao = dr / 2.5f;
    const int ponto = juce::jmin (3, (int) posicao);
    // F5: na captura o Nível a 5 deixa o volume do modelo (-27 + 12 + 15 = 0 dB).
    const int vt = voice == captura ? suave : voice;   // (as tabelas são só dos circuitos)
    const float* tabela = voice == classico ? compClassicoDb[lastDiodo] : voice == apertado ? compApertadoDb[lastDiodo]
                        : voice == corteDuro ? compDuroDb[lastDiodo] : voice == transparente ? compTransparenteDb
                        : modoNovo (voice) ? compNovoDb[voice - rato][lastDiodo] : compensacaoDb[vt];
    float compensacao = voice == captura ? 15.0f : tabela[ponto] + (posicao - (float) ponto) * (tabela[ponto + 1] - tabela[ponto]);
    const float graves = juce::jlimit (0.0f, 10.0f, bass);
    if (graves != 5.0f && voice != captura)
    {
        const auto& g = gravesDb[vt][graves < 5.0f ? 0 : 1];
        compensacao += (g[0] + (dr - 2.5f) / 5.0f * (g[1] - g[0])) * std::abs (graves - 5.0f) / 5.0f;
    }
    // A 18 V (v0.40) as vozes de curva cortam mais acima: o mesmo ganho com pouco sinal, mais
    // volume com muito. Acerto por voz e Drive (0, 2,5, 5, 7,5, 10), com a guitarra sintética
    // (nos modos de díodos a Alimentação não muda o som).
    static constexpr float alim18Db[numVoices][5] = { { -0.5f, -1.7f, -3.5f, -5.2f, -6.3f }, { -0.4f, -1.5f, -3.4f, -5.1f, -6.2f },
                                                      { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
                                                      { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
                                                      { 0.0f, -0.1f, -0.4f, -0.5f, -0.6f }, { -0.2f, -0.2f, -0.3f, -0.4f, -0.5f },
                                                      { 0.0f, -0.1f, -0.3f, -0.5f, -0.6f },
                                                      { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
                                                      { 0.0f, 0.0f, -0.2f, -0.4f, -0.6f },
                                                      { -0.1f, -0.1f, -0.1f, -0.1f, -0.1f },
                                                      { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
                                                      { 0.0f, 0.0f, 0.0f, -0.1f, -0.3f },
                                                      { -0.4f, -0.4f, -0.5f, -0.5f, -0.6f } };
    if (lastAlim == alim18V && voice != captura)
        compensacao += alim18Db[vt][ponto] + (posicao - (float) ponto) * (alim18Db[vt][ponto + 1] - alim18Db[vt][ponto]);
    // Os Médios mexem no volume: um terço do que sobem ou descem volta para trás.
    const float mediosDb = (juce::jlimit (0.0f, 10.0f, ex.medios) - 5.0f) * 1.8f;
    if (mediosDb != 0.0f)
        compensacao -= mediosDb / 3.0f;
    const bool circ = modoCircuito (voice);
    if (voice == corteDuro)
        gain.setTargetValue ((float) ganhoDuro (dr));
    else
        gain.setTargetValue (juce::Decibels::decibelsToGain (12.0f + 3.0f * dr));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (-27.0f + 2.4f * juce::jlimit (0.0f, 10.0f, level) + compensacao));
    // F5: o Drive da captura é o nível que entra no modelo (-12 a +12 dB; 5 = 0 dB), mais a calibração.
    capturaGanho.setTargetValue (juce::Decibels::decibelsToGain (2.4f * (dr - 5.0f) + juce::jlimit (-30.0f, 30.0f, ex.capturaDb)));
    // (v1.03) Acabada uma troca, com o pedal calado, os ganhos começam já nos do modo novo (deslizavam dos do antigo,
    // que podem estar 20 dB acima).
    if (trocouAgora)
        for (auto* g : { &gain, &outGain, &capturaGanho })
            g->setCurrentAndTargetValue (g->getTargetValue());
    const float toneHz = 1200.0f * std::pow (7000.0f / 1200.0f, juce::jlimit (0.0f, 10.0f, tone) / 10.0f);
    toneCoef.setTargetValue (onePoleCoef (toneHz, rate));
    bassNow.setTargetValue (bassMix (bass));
    // Corte duro: o amplificador operacional (largura de banda sobre o ganho). v0.40: 1 MHz, o
    // dos amp. op. dos circuitos clássicos deste tipo (eram 3 MHz com +60 dB: 3 kHz no Drive 10;
    // agora 4,5 kHz).
    lpCoefNow.setTargetValue (onePoleCoef (juce::jlimit (1500.0, 0.45 * rate, 1.0e6 / ganhoDuro (dr)), rate));
    // Os modos de circuito: os botões entram nas peças (suavizados); os Graves abaixo de 5 tiram
    // graves (150 Hz) ao que entra no circuito; e os volts da escala toda.
    driveNow.setTargetValue (dr);
    // B4: com um tom à parte, o do circuito fica a meio e o Tom comanda o de fora.
    tomNow.setTargetValue (lastTipoTom == tomDoModo ? juce::jlimit (0.0f, 10.0f, tone) : 5.0f);
    tomPosNow.setTargetValue (juce::jlimit (0.0f, 10.0f, tone));
    tomGravesNow.setTargetValue (juce::jlimit (0.0f, 10.0f, ex.tomGraves));
    gravesNow.setTargetValue (graves);
    // B3: os graves antes do corte (só nos modos novos): o Aperto a metade (Cheio) ou o dobro.
    {
        static constexpr float fatores[numGraves] = { 0.5f, 1.0f, 2.0f };
        fatorAperto = modoNovo (voice) ? fatores[juce::jlimit (0, numGraves - 1, ex.graves)] : 1.0f;
    }
    // B6: o que entra no circuito (-8, 0, +8 dB); sai dividido, para o volume ficar parecido.
    {
        static constexpr float ganhos[numGanhos] = { 0.4f, 1.0f, 2.5f };
        ganhoNow.setTargetValue (circ ? ganhos[juce::jlimit (0, numGanhos - 1, ex.ganho)] : 1.0f);
    }
    // B8: abaixo de limpoHz passa o som limpo (um cruzamento de 1.ª ordem, que soma ao som de entrada
    // quando o pedal não mexe em nada).
    if (ex.limpoHz > 1.0f)
        limpoHzAgora = juce::jlimit (40.0f, 600.0f, ex.limpoHz);
    limpoNow.setTargetValue (ex.limpoHz > 1.0f ? 1.0f : 0.0f);
    // F4: o Solo (um ganho depois do pedal, que entra e sai com ele).
    soloNow.setTargetValue (juce::Decibels::decibelsToGain (juce::jlimit (0.0f, 12.0f, ex.soloDb)));
    // (No Transparente os Graves acima de 5 sobem os graves que entram, até +6 dB: finoNow negativo.
    // No Clássico e no Apertado acima de 5 mexem numa peça: ver redesClassico.)
    finoNow.setTargetValue (! circ ? 0.0f : voice == transparente || modoNovo (voice) ? (5.0f - graves) / 5.0f
                                          : juce::jmax (0.0f, (5.0f - graves) / 5.0f));
    voltsNow = juce::jlimit (0.3f, 30.0f, std::isfinite (ex.voltsFS) ? ex.voltsFS : voltsOrigem);

    // As opções de todas as vozes. Nos valores de origem não entram nas contas.
    midDbNow.setTargetValue (mediosDb);
    midHzNow.setTargetValue (juce::jlimit (400.0f, 2000.0f, ex.mediosHz));
    mixNow.setTargetValue (juce::jlimit (0.0f, 1.0f, ex.mistura));
    apertoNow.setTargetValue (juce::jlimit (100.0f, 1500.0f, ex.apertoHz));
    // O Corte de agudos (no fim do curso desliga-se) e o Brilho.
    {
        const float hz = juce::jlimit (3000.0f, corteAgudosDesligado, ex.corteAgudosHz);
        hiCutMix.setTargetValue (hz < corteAgudosDesligado - 0.5f ? 1.0f : 0.0f);
        hiCutHzNow.setTargetValue (hz);
        brilhoDb = (juce::jlimit (0.0f, 10.0f, ex.brilho) - 5.0f) * 1.2f;
        if (std::abs (brilhoDb) < 0.005f)
            brilhoDb = 0.0f;
    }

    const int pedaco = (int) pre.size();
    for (int pos = 0; pos < n; pos += pedaco)
    {
        const int k = juce::jmin (pedaco, n - pos);
        // O Aperto (o passa-altos que alimenta o corte), de pedaço em pedaço. Nos modos de circuito
        // é uma peça: anda com os outros botões (ver stageCircuito).
        if (circ)
            hpCoef = hpCoefOrigem;
        else if (apertoNow.isSmoothing() || apertoNow.getCurrentValue() != tightOrigem)
        {
            const float hz = apertoNow.isSmoothing() ? apertoNow.skip (k) : apertoNow.getCurrentValue();
            hpCoef = hz == tightOrigem ? hpCoefOrigem : (float) std::exp (-juce::MathConstants<double>::twoPi * hz / rate);
        }
        else
            hpCoef = hpCoefOrigem;
        // O som direto, atrasado como o do pedal.
        std::copy (d + pos, d + pos + k, seco.begin());
        direto (seco.data(), k, voice == captura, quality);
        dentroNaLeve = quality == 0 && modoNovo (voice);
        if (voice == captura)
            stageCaptura (d + pos, k, ex.captura);
        else if (circ)
            stageCircuito (d + pos, k, voice, quality);
        else if (quality > 0)
            stageQuality (d + pos, k, voice, quality);
        else
            stageNormal (d + pos, k, voice);
        if (lastTipoTom != tomDoModo)
            tomAParte (k);
        agudos (k);
        {
            // F2: a luz de corte, de 20 em 20 ms: a razão entre o pico e a média (RMS) do som do pedal. Um
            // seno limpo tem 1,41 (e uma guitarra limpa mais); cortado a fundo fica quase quadrado (perto
            // de 1). Sobe logo e desce em ~150 ms.
            const float* w = molhado.data();
            for (int i = 0; i < k; ++i)
            {
                luzPico = juce::jmax (luzPico, std::abs (w[i]));
                luzSoma += w[i] * w[i];
            }
            luzN += k;
            if (luzN >= (int) (0.02 * rate))
            {
                const float rms = std::sqrt (luzSoma / (float) luzN);
                const float alvo = rms > 1.0e-4f ? juce::jlimit (0.0f, 1.0f, (1.38f - luzPico / rms) / 0.28f) : 0.0f;
                const float desce = std::exp (-(float) luzN / (0.15f * (float) rate));
                luzAgora = alvo > luzAgora ? alvo : alvo + (luzAgora - alvo) * desce;
                luzPico = luzSoma = 0.0f;
                luzN = 0;
            }
            luzCorte.store (luzAgora * voiceFade.getCurrentValue(), std::memory_order_relaxed);
        }
        stageFinal (d + pos, k);
    }
    semSalto.process (d, n);
}

// F5: a captura. O Drive leva o som ao nível do modelo, o modelo corre no próprio buffer e sai pelo
// Nível; o som direto fica em 'seco', atrasado como ela. Sem modelo passa o som direto.
void Overdrive::stageCaptura (const float* d, int n, FonteCaptura* c)
{
    float* w = molhado.data();
    const float* s = seco.data();
    for (int i = 0; i < n; ++i)
        w[i] = d[i] * capturaGanho.getNextValue();
    if (c != nullptr && c->temModelo())
    {
        c->processa (w, n);
        for (int i = 0; i < n; ++i)
            w[i] = std::isfinite (w[i]) ? w[i] * outGain.getNextValue() : 0.0f;
    }
    else
    {
        outGain.skip (n);
        std::copy (s, s + n, w);
    }
}

// O que o pedal faz (sem a mistura com o som de entrada), à taxa normal (a Qualidade Leve), para "molhado".
void Overdrive::stageNormal (const float* d, int n, int voice)
{
    float* w = molhado.data();
    const float r = folgaNow;   // a folga da Alimentação nas vozes de curva (1 a 9 V)
    if (voice == suave)
    {
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            hp = hpCoef * (hp + x - hpPrev);   // menos graves antes do corte: o médio à frente
            hpPrev = x;
            const float y = curve.process ((double) ((hp + bassNow.getNextValue() * x) * gain.getNextValue() / r), shapeD, shapeAntiderivative) * r;
            toneState += toneCoef.getNextValue() * (y - toneState);
            w[i] = toneState * outGain.getNextValue();
        }
        return;
    }

    if (voice == corteDuro)
    {
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            hp = hpCoef * (hp + x - hpPrev);
            hpPrev = x;
            tight = tightCoef * (tight + x - tightPrev);
            tightPrev = x;
            const float u = (hp + bassNow.getNextValue() * x) * gain.getNextValue();
            lpu += lpCoefNow.getNextValue() * (u - lpu);   // o amplificador
            float y = diodos.process ((double) lpu);
            dc = dcCoef * (dc + y - dcPrev);
            dcPrev = y;
            saidaLp += saidaCoef * (dc - saidaLp);
            toneState += toneCoef.getNextValue() * (saidaLp - toneState);
            w[i] = toneState * outGain.getNextValue();
        }
        return;
    }

    const bool comBossa = voice == medios;
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        hp = hpCoef * (hp + x - hpPrev);
        hpPrev = x;
        tight = tightCoef * (tight + x - tightPrev);   // os graves apertados (só a voz Médios os usa)
        tightPrev = x;
        const float cheio = comBossa ? tight : x;
        float y = curve.process ((double) ((hp + bassNow.getNextValue() * cheio) * gain.getNextValue() / r), asymD, asymAntiderivative) * r;
        dc = dcCoef * (dc + y - dcPrev);   // sem a parte contínua do corte assimétrico
        dcPrev = y;
        y = dc;
        if (comBossa)
        {
            const float o = midB0 * y + midZ1;
            midZ1 = midB1 * y - midA1 * o + midZ2;
            midZ2 = midB2 * y - midA2 * o;
            y = o;
        }
        toneState += toneCoef.getNextValue() * (y - toneState);
        w[i] = toneState * outGain.getNextValue();
    }
}

// Com sobreamostragem (2x a 16x; a Normal, a de origem desde a v0.40, é 4x): o mesmo que o
// stageNormal, em três passos. Os filtros de antes da curva à taxa normal; a curva à taxa
// sobreamostrada; e os de depois à taxa normal, com o som direto atrasado o mesmo que a
// sobreamostragem atrasa o saturado. (Os modos de circuito têm o seu: stageCircuito.)
void Overdrive::stageQuality (float* d, int n, int voice, int quality)
{
    const bool comBossa = voice == medios, diodosOn = voice == corteDuro;
    auto& os = osDe (quality);

    float* p = pre.data();
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        hp = hpCoef * (hp + x - hpPrev);
        hpPrev = x;
        float cheio = x;
        if (voice != suave)
        {
            tight = tightCoef * (tight + x - tightPrev);
            tightPrev = x;
            if (comBossa)
                cheio = tight;
        }
        p[i] = (hp + bassNow.getNextValue() * cheio) * gain.getNextValue();
        if (diodosOn)
        {
            lpu += lpCoefNow.getNextValue() * (p[i] - lpu);
            p[i] = lpu;
        }
    }

    juce::dsp::AudioBlock<float> bloco (&p, 1, (size_t) n);
    auto up = os.processSamplesUp (bloco);
    auto* u = up.getChannelPointer (0);
    const float r = folgaNow;
    for (int j = 0; j < (int) up.getNumSamples(); ++j)
        u[j] = voice == suave ? curve.process ((double) (u[j] / r), shapeD, shapeAntiderivative) * r
             : diodosOn ? diodos.process ((double) u[j])
                        : curve.process ((double) (u[j] / r), asymD, asymAntiderivative) * r;
    os.processSamplesDown (bloco);

    float* w = molhado.data();
    for (int i = 0; i < n; ++i)
    {
        float y = p[i];
        if (diodosOn)
        {
            dc = dcCoef * (dc + y - dcPrev);
            dcPrev = y;
            saidaLp += saidaCoef * (dc - saidaLp);
            y = saidaLp;
        }
        else if (voice != suave)
        {
            dc = dcCoef * (dc + y - dcPrev);
            dcPrev = y;
            y = dc;
            if (comBossa)
            {
                const float o = midB0 * y + midZ1;
                midZ1 = midB1 * y - midA1 * o + midZ2;
                midZ2 = midB2 * y - midA2 * o;
                y = o;
            }
        }
        toneState += toneCoef.getNextValue() * (y - toneState);
        w[i] = toneState * outGain.getNextValue();
    }
}

// Os modos de circuito (v0.88): antes, à taxa normal, os Graves (abaixo de 5 tiram os graves ao que
// entra, com um passa-altos de 150 Hz; no Transparente, acima de 5 sobem-nos) e os volts; o circuito
// (os dois sistemas, com as linhas do amp. op. no meio) à taxa sobreamostrada (ou à normal, na
// Qualidade Leve); depois, à taxa normal, o passa-altos de 20 Hz (o condensador de saída), a volta à
// escala e o Nível.
void Overdrive::stageCircuito (float* d, int n, int voice, int quality)
{
    const int fatorFora = quality > 0 ? 1 << quality : 1;
    // v0.91: as distorções, com sobreamostragem, calculam-se ao dobro dessa taxa (a Normal a 8x): o
    // ganho delas faz do amp. op. uma onda quase quadrada, e a 4x sobrava ruído inarmónico.
    // (v1.30: também na Leve, sem a de fora: a 1x ficava a -36 dB de aliasing e com os agudos ásperos)
    const bool dentro = modoNovo (voice);
    const int fator = dentro ? 2 * fatorFora : fatorFora;
    const double T = 1.0 / (rate * (double) fator);
    const float volts = voltsNow;
    float* p = pre.data();
    const bool dist = modoNovo (voice);
    float* gs = molhado.data();   // (B6: o ganho de cada amostra; 'molhado' serve de rascunho até ao fim)
    for (int i = 0; i < n; ++i)
    {
        gs[i] = ganhoNow.getNextValue();
        float x = d[i] * gs[i];
        if (dist)
        {
            // v0.91: nas distorções nada abaixo dos 70 Hz entra no ganho (o zumbido da rede e o
            // que os captadores apanham lá em baixo não sobem com o Drive).
            hp70 = hp70Coef * (hp70 + x - hp70Prev);
            hp70Prev = x;
            x = hp70;
        }
        tight = tightCoef * (tight + x - tightPrev);
        tightPrev = x;
        p[i] = (x - finoNow.getNextValue() * (x - tight)) * volts;
    }

    juce::dsp::AudioBlock<float> bloco (&p, 1, (size_t) n);
    float* u = p;
    int total = n;
    juce::dsp::AudioBlock<float> blocoFora;
    if (fatorFora > 1)
    {
        blocoFora = osDe (quality).processSamplesUp (bloco);
        u = blocoFora.getChannelPointer (0);
        total = (int) blocoFora.getNumSamples();
        if (dentro)
        {
            auto up = osDentro.processSamplesUp (blocoFora);
            u = up.getChannelPointer (0);
            total = (int) up.getNumSamples();
        }
    }
    else if (dentro)
    {
        blocoFora = bloco;
        auto up = osDentro.processSamplesUp (blocoFora);
        u = up.getChannelPointer (0);
        total = (int) up.getNumSamples();
    }
    const bool tr = voice == transparente;
    const double linha = linhaDe (lastAlim);
    // O somador e o tom do Transparente têm no circuito uma alimentação mais alta (+16/-8 V, de um
    // conversor): só batem nas linhas com a guitarra muito forte e o Tom no máximo.
    constexpr double linhaSomador = 10.0;
    const int passoAlto = 16 * fator;
    for (int pos = 0; pos < total; pos += passoAlto)
    {
        const int k = juce::jmin (passoAlto, total - pos), kb = juce::jmax (1, k / fator);
        const float dv = driveNow.skip (kb), tv = tomNow.skip (kb), gv = gravesNow.skip (kb), ap = apertoNow.skip (kb) * fatorAperto;
        if (circT != T || dv != circDrive || tv != circTom || gv != circGraves || ap != circAperto)
            montaCircuito (voice, T, dv, tv, gv, ap);
        if (dist)
        {
            // As distorções: o andar de ganho, as linhas (se o amp. op. não as tiver dentro do
            // sistema), a velocidade máxima da saída do amp. op. e o segundo sistema.
            const bool satDentro = andarA.s.tipo == circuito::Rede::saturacao;
            const double vmax = (lastLento ? slewLento : slewRapido) * T;
            for (int j = pos; j < pos + k; ++j)
            {
                double in = (double) u[j];
                double y[circuito::maxSaidas], o = 0.0;
                if (comC)
                {
                    andarC.passo (&in, y, diodos);
                    in = y[0];
                }
                andarA.passo (&in, y, diodos);
                double o1 = y[0];
                if (! satDentro)
                {
                    // As linhas do amp. op. com a média (anti-aliasing de 1.ª ordem): a saída dele é
                    // quase quadrada com o Drive alto, e cortada a seco amostra a amostra sobrava ruído
                    // inarmónico nos modos brilhantes.
                    double z, f;
                    circuito::linhasEAntiderivada (o1, linha, joelhoDist, z, f);
                    const double dq = o1 - linhaAntesX;
                    o1 = std::abs (dq) > 1.0e-6 ? (f - linhaAntesF) / dq : circuito::linhas (0.5 * (o1 + linhaAntesX), linha, joelhoDist);
                    linhaAntesX = y[0];
                    linhaAntesF = f;
                }
                // (suave: a corrente do andar de entrada do amp. op. satura como uma tangente hiperbólica;
                // longe do limite, que é quase sempre, a série dela chega)
                const double r = (o1 - slewAntes) / vmax;
                o1 = slewAntes + vmax * (std::abs (r) < 0.3 ? r * (1.0 - r * r * (1.0 / 3.0 - r * r * (2.0 / 15.0))) : std::tanh (r));
                slewAntes = o1;
                andarB.passo (&o1, &o, diodos2);
                u[j] = (float) o;
            }
        }
        else if (tr)
            for (int j = pos; j < pos + k; ++j)
            {
                const double in = (double) u[j];
                double y[circuito::maxSaidas], o = 0.0;
                andarA.passo (&in, y, diodos);    // o andar de ganho bate nas linhas dentro do sistema
                andarB.passo (y, &o, diodos);
                u[j] = (float) circuito::linhas (o, linhaSomador);
            }
        else
            for (int j = pos; j < pos + k; ++j)
            {
                const double in = (double) u[j];
                double y[circuito::maxSaidas], o = 0.0;
                andarA.passo (&in, y, diodos);
                const double o1 = circuito::linhas (y[0], linha);
                andarB.passo (&o1, &o, diodos);
                u[j] = (float) o;
            }
    }
    andarA.fimDoBloco();
    andarB.fimDoBloco();
    andarC.fimDoBloco();
    if (dentro)
        osDentro.processSamplesDown (blocoFora);
    if (fatorFora > 1)
        osDe (quality).processSamplesDown (bloco);

    float* w = molhado.data();
    const float inv = 1.0f / volts;
    for (int i = 0; i < n; ++i)
    {
        // (w ainda tem o ganho do B6 de cada amostra; à saída só uma parte volta para trás: com o
        // circuito a cortar, mais sinal à entrada quase não sobe o volume)
        const float y = p[i] * inv / (w[i] == 1.0f ? 1.0f : std::pow (w[i], 0.4f));
        dc = dcCoef * (dc + y - dcPrev);
        dcPrev = y;
        w[i] = dc * outGain.getNextValue();
    }
}

// B4: o tom à parte, depois do circuito (o do circuito fica a meio). qual: -1 nada; 1 a 4 o 1.º
// filtro de cada tipo, 11 a 14 o 2.º.
BiquadSuave::Coefs Overdrive::coefsTom (int qual, float tom, float graves) const
{
    using C = juce::dsp::IIR::ArrayCoefficients<float>;
    const double topo = 0.45 * rate;
    const float t = juce::jlimit (0.0f, 10.0f, tom), gr = juce::jlimit (0.0f, 10.0f, graves);
    switch (qual)
    {
        case tomInclinacao:      return BiquadSuave::deJuce (C::makeLowShelf (rate, 800.0, 0.7f, juce::Decibels::decibelsToGain (-(t - 5.0f) * 1.2f)));
        case 10 + tomInclinacao: return BiquadSuave::deJuce (C::makeHighShelf (rate, juce::jmin (800.0, topo), 0.7f, juce::Decibels::decibelsToGain ((t - 5.0f) * 1.2f)));
        case tomCava:            return BiquadSuave::deJuce (C::makePeakFilter (rate, 500.0, 0.7f, juce::Decibels::decibelsToGain (-1.0f * t)));
        case tomFiltro:          return BiquadSuave::deJuce (C::makeLowPass (rate, juce::jmin ((double) (500.0f * std::pow (24.0f, t / 10.0f)), topo), 0.7071f));
        case tomGraveAgudo:      return BiquadSuave::deJuce (C::makeLowShelf (rate, 150.0, 0.7f, juce::Decibels::decibelsToGain ((gr - 5.0f) * 2.4f)));
        case 10 + tomGraveAgudo: return BiquadSuave::deJuce (C::makeHighShelf (rate, juce::jmin (3000.0, topo), 0.7f, juce::Decibels::decibelsToGain ((t - 5.0f) * 2.4f)));
        default:                 return { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    }
}

void Overdrive::tomAParte (int n)
{
    float* w = molhado.data();
    for (int pos = 0; pos < n; pos += BiquadSuave::passo)
    {
        const int k = juce::jmin (BiquadSuave::passo, n - pos);
        if (tomPosNow.isSmoothing() || tomGravesNow.isSmoothing())
        {
            const float t = tomPosNow.skip (k), gr = tomGravesNow.skip (k);
            tomEqA.vaiPara (coefsTom (lastTipoTom, t, gr), k);
            tomEqB.vaiPara (coefsTom (10 + lastTipoTom, t, gr), k);
        }
        for (int i = pos; i < pos + k; ++i)
            w[i] = tomEqB.process (tomEqA.process (w[i]));
    }
    tomEqA.fimDoBloco();
    tomEqB.fimDoBloco();
}

// O Corte de agudos (Butterworth de 2.ª ordem; entra e sai em 30 ms) e o Brilho (prateleira acima
// dos 3,5 kHz), no som do pedal. Desligados (o de origem) não mexem em nada, amostra a amostra.
void Overdrive::agudos (int n)
{
    float* w = molhado.data();
    if (hiCutMix.isSmoothing() || hiCutMix.getCurrentValue() > 0.0f)
    {
        for (int pos = 0; pos < n; pos += BiquadSuave::passo)
        {
            const int k = juce::jmin (BiquadSuave::passo, n - pos);
            const bool mexe = hiCutHzNow.isSmoothing();
            const auto coefs = BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (
                                   rate, juce::jmin (hiCutHzNow.skip (k), (float) (0.45 * rate)), 0.7071f));
            if (mexe)
                hiCut.vaiPara (coefs, k);
            else if (! hiCut.aDeslizar())
                hiCut.poe (coefs);
            for (int i = pos; i < pos + k; ++i)
            {
                const float m = hiCutMix.getNextValue();
                w[i] += m * (hiCut.process (w[i]) - w[i]);
            }
        }
        hiCut.fimDoBloco();
        if (! hiCutMix.isSmoothing() && hiCutMix.getCurrentValue() == 0.0f)
            hiCut.reset();   // acabou de se desligar
    }
    else
        hiCutHzNow.skip (n);
    brilhoEq.process (w, n, brilhoDb);
}

// A saída: os Médios e a Mistura (só quando não estão na origem) e a rampa de ligar e da troca
// de voz. O som direto é o atrasado (em "seco").
void Overdrive::stageFinal (float* d, int n)
{
    const float* w = molhado.data();
    const bool comMedios = midDbNow.isSmoothing() || midHzNow.isSmoothing() || midDbNow.getCurrentValue() != 0.0f || midEq.aDeslizar();
    const bool comMistura = mixNow.isSmoothing() || mixNow.getCurrentValue() != 1.0f;
    const bool comLimpo = limpoNow.isSmoothing() || limpoNow.getCurrentValue() > 0.0f;
    const float limpoCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * limpoHzAgora / (float) rate);
    if (! comLimpo)
        limpoLpW = limpoLpS = 0.0f;
    if (comMedios && midDbNow.getCurrentValue() == 0.0f && ! midDbNow.isSmoothing() && ! midEq.aDeslizar())
        midEq.reset();   // acabou de voltar aos 0 dB
    for (int pos = 0; pos < n; pos += BiquadSuave::passo)
    {
        const int k = juce::jmin (BiquadSuave::passo, n - pos);
        if (comMedios && (midDbNow.isSmoothing() || midHzNow.isSmoothing()))
            midEq.vaiPara (BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
                               rate, juce::jmin (midHzNow.skip (k), (float) (0.45 * rate)), 0.9f, juce::Decibels::decibelsToGain (midDbNow.skip (k)))), k);
        for (int i = pos; i < pos + k; ++i)
        {
            const float x = seco[(size_t) i];
            // (v1.30) Para a Mistura e os Graves limpos, atrasado como a duplicação de dentro (2,3 amostras na Leve).
            const float xm = dentroNaLeve ? secoAntes[1] : x;
            secoAntes[1] = secoAntes[0];
            secoAntes[0] = x;
            float wet = w[i];
            if (comMedios)
                wet = midEq.process (wet);
            if (comLimpo)
            {
                limpoLpW += limpoCoef * (wet - limpoLpW);
                limpoLpS += limpoCoef * (xm - limpoLpS);
                wet += limpoNow.getNextValue() * (limpoLpS - limpoLpW);
            }
            if (comMistura)
            {
                const float mx = mixNow.getNextValue();
                wet = wet * mx + xm * (1.0f - mx);
            }
            const float b = bypass.next(), m = b * voiceFade.getNextValue();
            const float solo = soloNow.getNextValue();
            d[i] = (x + m * (wet - x)) * (1.0f + b * (solo - 1.0f));
        }
    }
    midEq.fimDoBloco();
}

// --- Tremolo ---

void Tremolo::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    depthNow.reset (sampleRate, 0.05);
    rateNow.reset (sampleRate, 0.05);
    waveFade.reset (sampleRate, 0.03);
    waveFade.setCurrentAndTargetValue (1.0f);
    modoFade.reset (sampleRate, 0.03);
    modoFade.setCurrentAndTargetValue (1.0f);
    modoNow = modoFrom = normal;
    coefGrave = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * corteHarmonico / (float) sampleRate);
    kFecha = 1.0f - std::exp (-1.0f / (0.005f * (float) sampleRate));   // a fotocélula: 5 ms a fechar, 50 ms a abrir
    kAbre = 1.0f - std::exp (-1.0f / (0.05f * (float) sampleRate));
    fotoLuz = 0.0f;
    simetriaNow.reset (sampleRate, 0.05);
    simetriaNow.setCurrentAndTargetValue (0.5f);
    dinamicaNow.reset (sampleRate, 0.05);
    dinamicaNow.setCurrentAndTargetValue (0.0f);
    const auto k = [&] (double s) { return (float) (1.0 - std::exp (-1.0 / (s * sampleRate))); };
    kSobe = k (0.004); kDesce = k (0.12); kRef = k (5.0); kRecolhe = k (0.03);
    contaDin = 0;
    alvoRecolhe = 0.0f;
    reset();
}

float Tremolo::shape (int wave, double p, double rampa)
{
    if (wave == triangular)
        return (float) (p < 0.5 ? 2.0 * p : 2.0 - 2.0 * p);
    if (wave == quadrada)
    {
        // Sobe em 0,5 e desce em 0 (= 1), cada rampa centrada aí e com a largura "rampa".
        auto sobe = [] (double x) { return 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * x); };
        const double h = rampa * 0.5;
        if (p < h)              return (float) (1.0 - sobe ((p + h) / rampa));
        if (p < 0.5 - h)        return 0.0f;
        if (p < 0.5 + h)        return (float) sobe ((p - (0.5 - h)) / rampa);
        if (p < 1.0 - h)        return 1.0f;
        return (float) (1.0 - sobe ((p - (1.0 - h)) / rampa));
    }
    return (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * p));
}

void Tremolo::process (float* mid, float* side, int n, bool on, float rateHz, float depth, int wave, int modo, float simetria, float dinamica)
{
    simetriaNow.setTargetValue (juce::jlimit (0.2f, 0.8f, simetria));
    dinamicaNow.setTargetValue (juce::jlimit (0.0f, 1.0f, dinamica));
    bypass.setOn (on);
    if (! bypass.isActive())
        return;
    wave = juce::jlimit ((int) suave, (int) quadrada, wave);
    if (wave != waveNow)
    {
        waveFrom = waveNow;
        waveNow = wave;
        waveFade.setCurrentAndTargetValue (0.0f);
        waveFade.setTargetValue (1.0f);
    }
    modo = juce::jlimit ((int) normal, (int) fotocelula, modo);
    if (modo != modoNow && ! modoFade.isSmoothing())
    {
        modoFrom = modoNow;
        modoNow = modo;
        modoFade.setCurrentAndTargetValue (0.0f);
        modoFade.setTargetValue (1.0f);
    }
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, depth));
    rateNow.setTargetValue (juce::jlimit (0.1f, 20.0f, rateHz));
    const bool precisaGraves = modoNow == harmonico || modoFrom == harmonico;
    for (int i = 0; i < n; ++i)
    {
        const float hz = rateNow.getNextValue();
        double rampa = juce::jlimit (0.002, 0.25, 0.004 * hz);   // 4 ms de cada rampa
        double fase = phase;
        if (const float sim = simetriaNow.getNextValue(); sim != 0.5f)
        {
            fase = torce (phase, sim);
            rampa = juce::jmin (0.25, rampa * 0.5 / juce::jmin (sim, 1.0f - sim));   // (do lado mais curto a volta anda mais depressa: 4 ms na mesma)
        }
        float lfo = shape (waveNow, fase, rampa);
        if (waveFade.isSmoothing())
        {
            const float f = waveFade.getNextValue();
            lfo = f * lfo + (1.0f - f) * shape (waveFrom, fase, rampa);
        }
        phase += hz / rate;
        if (phase >= 1.0)
            phase -= 1.0;
        float d = bypass.next() * depthNow.getNextValue();
        if (const float din = dinamicaNow.getNextValue(); din > 0.0f)
        {
            const float a = juce::jmax (std::abs (mid[i]), side != nullptr ? std::abs (side[i]) : 0.0f);
            envRapida += (a > envRapida ? kSobe : kDesce) * (a - envRapida);
            envRef = juce::jmax (envRapida, envRef - kRef * envRef);
            if (--contaDin <= 0)
            {
                // Todo recolhido até 3 dB abaixo da palhetada mais forte; de volta por inteiro 15 dB abaixo dela.
                contaDin = 16;
                const float db = 20.0f * std::log10 (juce::jmax (1.0e-6f, envRapida) / juce::jmax (0.003f, envRef));
                alvoRecolhe = juce::jlimit (0.0f, 1.0f, (db + 15.0f) / 12.0f);
            }
            recolhe += kRecolhe * (alvoRecolhe - recolhe);
            d *= 1.0f - din * recolhe;
        }
        const float g = 1.0f - d * lfo, gOposto = 1.0f - d * (1.0f - lfo);
        // A fotocélula: a lâmpada só acende a partir de certa tensão (de 55 a 95 % da onda) e a fotorresistência fecha depressa (o volume
        // desce) e abre devagar. (v1.13: acendia de 30 a 70 % e abria em 90 ms; ficava fechada tempo a mais e era preciso subir o som
        // 3,5 dB, com os picos acima dos do Normal. Assim fica ao volume do Normal sem ganho nenhum: a menos de 1 dB de 3 a 5 Hz.)
        {
            const float t = juce::jlimit (0.0f, 1.0f, (lfo - 0.55f) * 2.5f), lampada = t * t * (3.0f - 2.0f * t);
            fotoLuz += (lampada > fotoLuz ? kFecha : kAbre) * (lampada - fotoLuz);
        }
        const float m = mid[i], s = side != nullptr ? side[i] : 0.0f;
        if (precisaGraves)
        {
            graveMeio += coefGrave * (m - graveMeio);
            graveLado += coefGrave * (s - graveLado);
        }
        // O meio e o lado de cada modo (no Normal, o de sempre).
        auto aplica = [&] (int qual, float& mo, float& so)
        {
            if (qual == panoramico)
            {
                // Esquerda (meio + lado) com g, direita (meio - lado) com o oposto.
                const float soma = 0.5f * (g + gOposto), dif = 0.5f * (g - gOposto);
                mo = m * soma + s * dif;
                so = m * dif + s * soma;
            }
            else if (qual == harmonico)
            {
                mo = graveMeio * g + (m - graveMeio) * gOposto;
                so = graveLado * g + (s - graveLado) * gOposto;
            }
            else if (qual == valvulas)
            {
                // A zona morta do cruzamento cresce com o volume em baixo; em cima, as válvulas arredondam os picos.
                const float zona = 0.012f * d * lfo, y = m * g;
                mo = dobraBranda (zona > 1.0e-6f ? y - zona * std::tanh (y / zona) : y, 0.35f, 1.4f) * 1.04f;
                so = s * g;
            }
            else if (qual == fotocelula)
            {
                const float gf = 1.0f - d * fotoLuz;   // (v1.13) sem ganho a mais: os picos são os do Normal
                mo = m * gf;
                so = s * gf;
            }
            else
            {
                mo = m * g;
                so = s * g;
            }
        };
        float mo, so;
        aplica (modoNow, mo, so);
        if (modoFade.isSmoothing())
        {
            const float f = modoFade.getNextValue();
            float m2, s2;
            aplica (modoFrom, m2, s2);
            mo = f * mo + (1.0f - f) * m2;
            so = f * so + (1.0f - f) * s2;
        }
        float sobe = compensacao (d);
        if (waveNow == quadrada)
            if (const float sim = simetriaNow.getCurrentValue(); sim != 0.5f)   // (v1.23) mais ou menos tempo em cima: o volume médio fica
            {
                const float baixo = (1.0f - d) * (1.0f - d);
                sobe *= std::pow (0.5f * (1.0f + baixo) / (sim + (1.0f - sim) * baixo), 0.42f);
            }
        mid[i] = mo * sobe;
        if (side != nullptr)
            side[i] = so * sobe;
    }
}

// --- Compressor ---

void Compressor::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    attackMsNow = releaseMsNow = -1.0f;
    setTimes (defaultAttackMs, defaultReleaseMs);
    picoJanela = juce::jmax (1, juce::roundToInt (0.0085 * sampleRate));   // meia onda de 59 Hz (o si grave das 7 cordas são 62)
    makeup.reset (sampleRate, 0.05);
    mixNow.reset (sampleRate, 0.05);
    mixNow.setCurrentAndTargetValue (1.0f);
    sustainNow.reset (sampleRate, 0.05);
    racioNow.reset (sampleRate, 0.05);
    reset();
}

void Compressor::setTimes (float attackMs, float releaseMs)
{
    // Arredondados a 0,01 ms: o valor de um parâmetro passa pela escala normalizada (anfitrião,
    // presets) e volta com um erro mínimo (5 ms chega como 4,9999995); assim os de omissão dão
    // sempre os coeficientes de antes.
    attackMs = std::round (juce::jlimit (0.1f, 1000.0f, attackMs) * 100.0f) / 100.0f;
    releaseMs = std::round (juce::jlimit (1.0f, 5000.0f, releaseMs) * 100.0f) / 100.0f;
    if (attackMs == attackMsNow && releaseMs == releaseMsNow)
        return;
    attackMsNow = attackMs;
    releaseMsNow = releaseMs;
    // (v1.08) Com o pico seguro o detetor sobe sem parar, e antes só subia em parte de cada onda: 1,6 vezes mais
    // lento deixa passar o mesmo ataque da palheta (medido com guitarra).
    attack = (float) (1.0 - std::exp (-1.0 / (1.6 * (double) attackMs / 1000.0 * rate)));
    release = (float) (1.0 - std::exp (-1.0 / ((double) releaseMs / 1000.0 * rate)));
}

float Compressor::gainDb (float x, float threshold, float ratio)
{
    constexpr float knee = 6.0f;
    const float over = x - threshold;
    if (over <= -knee * 0.5f)
        return 0.0f;
    if (over >= knee * 0.5f)
        return over * (1.0f / ratio - 1.0f);
    const float k = over + knee * 0.5f;   // dentro do joelho: transição quadrática
    return (1.0f / ratio - 1.0f) * k * k / (2.0f * knee);
}

float Compressor::compensacaoDb (float sustain)
{
    // O que uma guitarra normal (-25 dB) perde com cada Sustain: medido com três DI e a guitarra dos testes, a menos de 1,5 dB.
    const float s = juce::jlimit (0.0f, 10.0f, sustain);
    return -gainDb (-20.5f, limiarDb (s), racio (s));
}

float Compressor::compensacaoDb (float sustain, float racioFixo)
{
    const float s = juce::jlimit (0.0f, 10.0f, sustain);
    return racioFixo > 1.0f ? -gainDb (-20.5f, limiarDb (s), racioFixo) : compensacaoDb (s);
}

float Compressor::compensacaoDeAntesDb (float sustain)
{
    const float s = juce::jlimit (0.0f, 10.0f, sustain);
    return -0.5f * gainDb (-12.0f, limiarDb (s), racio (s));   // metade da redução máxima
}

void Compressor::process (float* d, int n, bool on, float sustain, float level, float attackMs, float releaseMs, float mix,
                          float filtroHz, float racioFixo)
{
    const bool estava = bypass.isActive();
    bypass.setOn (on);
    if (! bypass.isActive())
    {
        reductionDb = 0.0f;
        return;
    }
    setTimes (attackMs, releaseMs);
    mixNow.setTargetValue (std::round (juce::jlimit (0.0f, 1.0f, mix) * 10000.0f) / 10000.0f);   // a 100 %, exatamente 1

    // Sustain 0..10: limiar de -10 a -45 dB e rácio de 2:1 a 10:1.
    const float s = juce::jlimit (0.0f, 10.0f, sustain);
    constexpr float acertoDoPico = 7.0f;   // o pico seguro lê uma guitarra 7 dB acima do detetor de antes: comprime o mesmo
    float threshold = limiarDb (s) + acertoDoPico;
    float ratio = racio (s);
    // A compensação automática, mais o botão Nível (5 = 0 dB).
    makeup.setTargetValue (juce::Decibels::decibelsToGain (compensacaoDb (s, racioFixo) + (juce::jlimit (0.0f, 10.0f, level) - 5.0f) * dbPorNivel));
    // (v1.12) O rácio fixo: desliza 50 ms ao trocar. No Auto, fora das trocas, fica tudo como era (o rácio do Sustain, amostra a amostra).
    const bool fixo = racioFixo > 1.0f;
    if (estava && (fixo || eraFixo || racioNow.isSmoothing()))
        racioNow.setTargetValue (fixo ? racioFixo : ratio);
    else
        racioNow.setCurrentAndTargetValue (fixo ? racioFixo : ratio);
    eraFixo = fixo;

    // O passa-alto do detetor (Butterworth, Q 0,707). Ao ligar começa limpo.
    const bool filtra = filtroHz > filtroDesligado;
    if (filtra && ! filtroLigado)
        hpS1 = hpS2 = 0.0f;
    filtroLigado = filtra;
    const float hg = std::tan (juce::MathConstants<float>::pi * juce::jlimit (filtroDesligado, 0.45f * (float) rate, filtroHz) / (float) rate);
    constexpr float hk = 1.41421356f;
    const float ha1 = 1.0f / (1.0f + hg * (hg + hk)), ha2 = hg * ha1, ha3 = hg * ha2;

    // (v1.03) O limiar e o rácio deslizam com a compensação (50 ms): com um salto, o som saltava.
    if (estava)
        sustainNow.setTargetValue (s);
    else
        sustainNow.setCurrentAndTargetValue (s);

    float maxReduction = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        if (sustainNow.isSmoothing())
        {
            const float a = sustainNow.getNextValue();
            threshold = limiarDb (a) + acertoDoPico;
            ratio = racio (a);
        }
        if (fixo || racioNow.isSmoothing())
            ratio = racioNow.getNextValue();
        float det = x;
        if (filtra)
        {
            const float v3 = x - hpS2;
            const float v1 = ha1 * hpS1 + ha2 * v3;
            const float v2 = hpS2 + ha2 * hpS1 + ha3 * v3;
            hpS1 = 2.0f * v1 - hpS1;
            hpS2 = 2.0f * v2 - hpS2;
            det = x - hk * v1 - v2;
        }
        picoAgora = juce::jmax (picoAgora, std::abs (det));
        const float xDb = juce::Decibels::gainToDecibels (juce::jmax (picoAgora, picoAntes), -120.0f);
        if (++picoConta >= picoJanela)
        {
            picoConta = 0;
            picoAntes = picoAgora;
            picoAgora = 0.0f;
        }
        envDb += (xDb > envDb ? attack : release) * (xDb - envDb);
        const float g = gainDb (envDb, threshold, ratio);
        maxReduction = juce::jmin (maxReduction, g);
        float wet = x * juce::Decibels::decibelsToGain (g) * makeup.getNextValue();
        // Em paralelo: com a Mistura a 1 fica wet tal e qual (1 x wet + 0 x x).
        const float mx = mixNow.getNextValue();
        wet = mx * wet + (1.0f - mx) * x;
        const float m = bypass.next();
        d[i] = x + m * (wet - x);
    }
    reductionDb = maxReduction;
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
        const float p = pos.getNextValue();
        const float g = std::tan (juce::MathConstants<float>::pi * frequencyFor (p) / (float) rate);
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
        // O passa-banda deixa passar menos da guitarra quanto mais aberto está o pedal; a
        // compensação (0 dB fechado, +4 dB a meio, +6 dB aberto) põe-no perto do volume sem wah
        // em todo o curso, à saída do pedal (o nível que entra no modelo NAM). Com o amp interno
        // a seguir era 4 dB mais alta.
        const float makeup = juce::Decibels::decibelsToGain (p * (9.0f - 3.0f * p));
        const float wet = makeup * (2.2f * k * v1 + 0.15f * x);
        const float m = bypass.next();
        d[i] = x + m * (wet - x);
    }
}
}

// --- EQ gráfico de 5 bandas ---

namespace fx
{
void Phaser::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    rateNow.reset (sampleRate, 0.05);
    depthNow.reset (sampleRate, 0.05);
    fbNow.reset (sampleRate, 0.05);
    centroNow.reset (sampleRate, 0.05);
    andaresFade.reset (sampleRate, 0.03);
    rateNow.setCurrentAndTargetValue (0.5f);
    depthNow.setCurrentAndTargetValue (0.7f);
    fbNow.setCurrentAndTargetValue (0.3f);
    centroNow.setCurrentAndTargetValue (std::log2 (600.0f));
    andaresFade.setCurrentAndTargetValue (1.0f);
    andaresNow = andaresDe = 0;
    larguraNow.reset (sampleRate, 0.05);
    larguraNow.setCurrentAndTargetValue (0.0f);
    corNow.reset (sampleRate, 0.05);
    corNow.setCurrentAndTargetValue (0.0f);
    reset();
}

void Phaser::reset()
{
    lados = {};
    escadas = {};
    aDois = false;
    phase = 0.0;
}

float Phaser::voltaClassica (float f)
{
    // Lido das figuras 7 e 8 do artigo: sobe em 45 % da volta e desce nos outros 55 %, com as pontas curvas de um condensador a carregar.
    f -= std::floor (f);
    constexpr float subida = 0.45f, curva = 0.8f;
    const float u = f < subida ? f / subida : (f - subida) / (1.0f - subida);
    const float v = (1.0f - std::exp (-curva * u)) / (1.0f - std::exp (-curva));
    return f < subida ? v : 1.0f - v;
}

void Phaser::afinaEscada (Escada& e, double fase, bool sobe, float centro, float prof, float fb) const
{
    const int quantos = opcoesAndares[(size_t) andaresNow];
    const float base = std::exp2 (centro) * 0.1f;   // 60 Hz com o Centro nos 600
    for (int tipo = 0; tipo < 2; ++tipo)
    {
        double f = (sobe ? fase : -fase) + 0.5 * tipo;   // os picos a meio caminho entre os vales
        f -= std::floor (f);
        auto& bandas = e.bandas[(size_t) tipo];
        // Deu a volta: cada filtro passa o que tem ao seguinte (o da ponta, sem ganho, sai; o que nasce entra vazio).
        if (auto& antes = e.onde[(size_t) tipo]; antes >= 0.0 && std::abs (f - antes) > 0.5)
        {
            if (sobe) { for (int m = stages - 1; m > 0; --m) bandas[(size_t) m] = bandas[(size_t) m - 1]; bandas[0] = {}; }
            else      { for (int m = 0; m + 1 < stages; ++m) bandas[(size_t) m] = bandas[(size_t) m + 1]; bandas[(size_t) quantos - 1] = {}; }
        }
        e.onde[(size_t) tipo] = f;
        for (int m = 0; m < stages; ++m)
        {
            auto& b = bandas[(size_t) m];
            if (m >= quantos)
            {
                b.menos = 0.0f;
                continue;
            }
            const float p = (float) (((double) m + f) / quantos);
            const float cos2 = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * p);   // o cosseno levantado
            const float hz = juce::jmin (base * std::exp2 (7.5f * p), 0.42f * (float) rate);
            b.g = std::tan (juce::MathConstants<float>::pi * hz / (float) rate);
            const float db = tipo == 0 ? -30.0f * std::sqrt (prof) * cos2 : 13.0f * fb * cos2;
            b.menos = 1.0f - std::pow (10.0f, 0.05f * db);
        }
    }
}

float Phaser::passaEscada (Escada& e, float x, float cor) const
{
    if (cor > 0.0f)
        x = dobraBranda (x, cor, 4.0f);
    for (auto& bandas : e.bandas)
        for (auto& b : bandas)
        {
            if (b.menos == 0.0f)
                continue;
            const float v1 = (b.ic1 + b.g * (x - b.ic2)) / (1.0f + b.g * (b.g + kDaEscada)), v2 = b.ic2 + b.g * v1;
            b.ic1 = 2.0f * v1 - b.ic1;
            b.ic2 = 2.0f * v2 - b.ic2;
            x -= b.menos * kDaEscada * v1;   // a banda, com ganho 1 no centro: tira-se (vale) ou soma-se (pico)
        }
    return x;
}

float Phaser::coefDe (float centro, float prof, double fase, float cor) const
{
    // Até onde vai para cada lado (1,6 oitavas com a profundidade toda) à volta do Centro.
    constexpr float meiaLargura = 1.6f;
    if (modoSoa == classico)
    {
        const float c = std::exp2 (centro), hzC = c * (1.0f - prof * 2.0f / 3.0f + prof * (5.0f / 3.0f) * voltaClassica ((float) fase));
        const float tc = std::tan (juce::MathConstants<float>::pi * juce::jmin (hzC, (float) rate * 0.45f) / (float) rate);
        return (tc - 1.0f) / (tc + 1.0f);
    }
    float lfo = std::sin (juce::MathConstants<float>::twoPi * (float) fase);   // seno: -1 a 1
    if (cor > 0.0f)   // com a Cor, o triângulo (anda por igual, sem parar nas pontas) e mais longe
        lfo = (1.0f + 0.45f * cor) * (lfo + cor * (2.0f / juce::MathConstants<float>::pi * std::asin (0.98f * lfo) - lfo));
    const float hz = std::exp2 (centro + meiaLargura * prof * lfo);
    const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (hz, (float) rate * 0.45f) / (float) rate);
    return (t - 1.0f) / (t + 1.0f);
}

float Phaser::passa (Lado& l, float x, float a, float fb, float w, int corre, float cor) const
{
    // A realimentação: a do número de andares que soa (a de antes ainda, a meio de uma passagem).
    const float ultimo = w * l.ultimos[(size_t) andaresNow] + (1.0f - w) * l.ultimos[(size_t) andaresDe];
    float y = x + fb * ultimo, direto = x;
    if (cor > 0.0f)
    {
        // O som direto da soma passa a sair depois da realimentação, como nos phasers clássicos: a ressonância levanta os picos sem encher
        // os vales. A entrada e a realimentação dobram (os FET), e por isso a ressonância pode ir mais acima sem rebentar.
        const float entra = dobraBranda (x, cor, 4.0f);
        y = entra + dobraBranda (fbDaCor (fb, cor) * ultimo, cor, 2.0f);
        direto = entra + cor * (y - entra);
    }
    float saidaNow = 0.0f, saidaDe = 0.0f;
    for (int s = 0; s < corre; ++s)
    {
        const float saida = a * y + l.x1[(size_t) s] - a * l.y1[(size_t) s];
        l.x1[(size_t) s] = y;
        l.y1[(size_t) s] = saida;
        y = saida;
        if (s + 1 == opcoesAndares[(size_t) andaresNow]) saidaNow = saida;
        if (s + 1 == opcoesAndares[(size_t) andaresDe]) saidaDe = saida;
    }
    l.ultimos[(size_t) andaresNow] = saidaNow;
    l.ultimos[(size_t) andaresDe] = saidaDe;
    if (modoSoa == vibrato)
        return volumeCor * (w * saidaNow + (1.0f - w) * saidaDe);
    return 0.5f * ganho * volumeCor * (direto + w * saidaNow + (1.0f - w) * saidaDe);
}

// Há som no lado? (Um chorus antes, por exemplo.)
static bool temLado (const float* side, int n)
{
    return side != nullptr && (juce::FloatVectorOperations::findMaximum (side, n) > 0.0f || juce::FloatVectorOperations::findMinimum (side, n) < 0.0f);
}

void Phaser::process (float* d, float* side, int n, bool on, float rateHz, float depth, float feedback, int andares, float centroHz, float largura, float cor, int modo)
{
    bypass.setOn (on);
    if (! bypass.isActive())
    {
        modoSoa = modo;
        modoPeso = 1.0f;
        aDois = false;
        corNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, cor));
        return;
    }
    corNow.setTargetValue (juce::jlimit (0.0f, 1.0f, cor));
    rateNow.setTargetValue (juce::jlimit (0.03f, 16.0f, rateHz));
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, depth));
    fbNow.setTargetValue (juce::jlimit (0.0f, 1.0f, feedback) * 0.7f);
    centroNow.setTargetValue (std::log2 (juce::jlimit (200.0f, 2000.0f, centroHz)));
    larguraNow.setTargetValue (side != nullptr ? juce::jlimit (0.0f, 1.0f, largura) : 0.0f);
    int quer = 0;
    for (int k = 0; k < (int) opcoesAndares.size(); ++k)
        if (andares >= opcoesAndares[(size_t) k])
            quer = k;
    if (quer != andaresNow && ! andaresFade.isSmoothing())
    {
        andaresDe = andaresNow;
        andaresNow = quer;
        andaresFade.setCurrentAndTargetValue (0.0f);
        andaresFade.setTargetValue (1.0f);
        // Os andares que entram agora começam limpos (estavam parados com restos de outra vez).
        for (auto& l : lados)
        {
            for (int s = opcoesAndares[(size_t) andaresDe]; s < opcoesAndares[(size_t) andaresNow]; ++s)
                l.x1[(size_t) s] = l.y1[(size_t) s] = 0.0f;
            l.ultimos[(size_t) andaresNow] = 0.0f;
        }
    }
    // Só correm os andares que soam (o maior dos dois durante uma passagem).
    const int corre = opcoesAndares[(size_t) juce::jmax (andaresNow, andaresDe)];
    // A direita só trabalha quando pode ser diferente da esquerda; ao começar, parte de onde a esquerda está.
    const bool estereo = side != nullptr && (larguraNow.getCurrentValue() > 0.0f || larguraNow.isSmoothing() || (aDois && afastados) || temLado (side, n));
    if (estereo && ! aDois)
    {
        lados[1] = lados[0];
        escadas[1] = escadas[0];
    }
    aDois = estereo;
    float distancia = 0.0f;

    float a = 0.0f, aDir = 0.0f;
    const float passoModo = 1.0f / (0.01f * (float) rate);
    kDaEscada = 4.0f / (1.4f * (float) opcoesAndares[(size_t) andaresNow]);   // (mais vales, mais estreitos)
    for (int i = 0; i < n; ++i)
    {
        if (modo != modoSoa || modoPeso < 1.0f)
        {
            modoPeso = juce::jlimit (0.0f, 1.0f, modoPeso + (modo == modoSoa ? passoModo : -passoModo));
            if (modoPeso <= 0.0f && modo != modoSoa)
            {
                modoSoa = modo;
                escadas = {};
            }
        }
        const bool semFim = modoSoa >= sobeSemFim;
        const float r = rateNow.getNextValue(), prof = depthNow.getNextValue(), fb = fbNow.getNextValue();
        const float centro = centroNow.getNextValue(), larg = larguraNow.getNextValue(), co = corNow.getNextValue();
        phase += (double) r / rate;
        if (phase >= 1.0)
            phase -= 1.0;
        if ((i & 7) == 0)   // o filtro acerta-se de 8 em 8 amostras
        {
            volumeCor = co > 0.0f ? 1.0f + co * (1.08f * std::pow (1.0f - fbDaCor (fb, co), 0.3f) - 1.0f) : 1.0f;
            if (semFim)
            {
                // Com a mudança de andares a meio, os vales trocam quando o efeito está em baixo da passagem (ver w).
                afinaEscada (escadas[0], phase, modoSoa == sobeSemFim, centro, prof, fb);
                if (estereo)
                    afinaEscada (escadas[1], phase + 0.5 * larg, modoSoa == sobeSemFim, centro, prof, fb);
            }
            a = coefDe (centro, prof, phase, co);
            if (estereo)
                aDir = coefDe (centro, prof, phase + 0.5 * larg * std::sqrt (larg), co);   // (a curva: já abria quase tudo a meio do botão)
        }
        const float w = andaresFade.getNextValue(), b = bypass.next() * modoPeso;
        // (os do sem fim deixam um som mais baixo do que o direto: os vales tiram)
        const float volEscada = semFim ? 1.0f + 0.35f * prof - 0.35f * fb : 1.0f;
        auto efeito = [&] (size_t l, float x, float coef) { return semFim ? volEscada * passaEscada (escadas[l], x, co) : passa (lados[l], x, coef, fb, w, corre, co); };
        if (! estereo)
        {
            const float x = d[i];
            d[i] = x + b * (efeito (0, x, a) - x);
            continue;
        }
        const float e = d[i] + side[i], dir = d[i] - side[i];
        const float se = e + b * (efeito (0, e, a) - e), sd = dir + b * (efeito (1, dir, aDir) - dir);
        d[i] = 0.5f * (se + sd);
        side[i] = 0.5f * (se - sd);
        distancia = juce::jmax (distancia, std::abs (side[i]));
    }
    afastados = distancia > 1.0e-6f;
}

// --- O Chorus largo (v1.11) ---

void ChorusLargo::prepare (double sampleRate)
{
    rate = sampleRate;
    tamanho = (int) (0.030 * sampleRate) + 8;
    linha.assign ((size_t) tamanho * 2, 0.0f);
    for (auto* v : { &rateNow, &ampNow, &razaoB, &corNow, &balancoNow })
        v->reset (sampleRate, 0.05);
    analogNow.reset (sampleRate, 0.03);
    analogNow.setCurrentAndTargetValue (0.0f);
    ensNow.reset (sampleRate, 0.03);
    ensNow.setCurrentAndTargetValue (0.0f);
    igCor = -1.0f;
    corteFeito = 0.0f;   // (a 1.ª vez põe-se logo no sítio)
    graveNow.reset (sampleRate, 0.05);
    balancoNow.setCurrentAndTargetValue (balancoMs (0.35f));
    corNow.setCurrentAndTargetValue (0.0f);
    rateNow.setCurrentAndTargetValue (0.8f);
    ampNow.setCurrentAndTargetValue (ampMs (0.8f, 0.35f));
    razaoB.setCurrentAndTargetValue (0.79f);
    kGrave = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 120.0 / sampleRate));
    kAgudo = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (9000.0, 0.4 * sampleRate) / sampleRate));
    reset();
}

void ChorusLargo::reset()
{
    std::fill (linha.begin(), linha.end(), 0.0f);
    pos = 0;
    faseA = faseB = 0.0;
    grave.fill (0.0f);
    agudo.fill (0.0f);
    vagarA = vagarB = 0.0;
    voltaEsq = voltaDir = 0.0f;
    faseC = 0.0;
    ingreme = {};
}

void ChorusLargo::acertaIngreme (float cor)
{
    static constexpr float qs[2] { 0.54120f, 1.30656f };
    igG = std::tan (juce::MathConstants<float>::pi * juce::jmin (filtroHz * (1.0f - 0.35f * cor), 0.45f * (float) rate) / (float) rate);
    for (int a = 0; a < 2; ++a)
    {
        igA1[a] = 1.0f / (1.0f + igG * (igG + 1.0f / qs[a]));
        igA2[a] = igG * igA1[a];
    }
    igCor = cor;
}

float ChorusLargo::passaIngreme (Ingreme& f, float x) const
{
    for (int a = 0; a < 2; ++a)
    {
        float &s1 = f.s[2 * a], &s2 = f.s[2 * a + 1];
        const float v3 = x - s2, v1 = igA1[a] * s1 + igA2[a] * v3, v2 = s2 + igA2[a] * s1 + igG * igA2[a] * v3;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        x = v2;
    }
    return x;
}

float ChorusLargo::ampMs (float rateHz, float profundidade)
{
    // De 4 a 30 cents para cada lado; muito devagar o caminho seria comprido demais: até 4 ms.
    const float cents = 4.0f + 26.0f * juce::jlimit (0.0f, 1.0f, profundidade);
    return juce::jmin (4.0f, 1000.0f * (std::exp2 (cents / 1200.0f) - 1.0f) / (juce::MathConstants<float>::twoPi * juce::jmax (0.02f, rateHz)));
}

float ChorusLargo::le (double atrasado) const
{
    // Cúbico de Hermite, como na leitura do Pitch: o linear comia agudos ao sabor da volta.
    const double onde = (double) (pos + tamanho) - atrasado;
    const int i = (int) std::floor (onde);
    const float f = (float) (onde - i);
    const float* s = linha.data() + i;
    const float a0 = s[-1], a1 = s[0], a2 = s[1], a3 = s[2];
    return a1 + 0.5f * f * (a2 - a0 + f * (2.0f * a0 - 5.0f * a1 + 4.0f * a2 - a3 + f * (3.0f * (a1 - a2) + a3 - a0)));
}

void ChorusLargo::process (const float* entra, float* esq, float* dir, int n, float rateHz, float profundidade, bool aTempo, float cor, int modo, float corteHz)
{
    analogNow.setTargetValue (modo == analogico ? 1.0f : 0.0f);
    ensNow.setTargetValue (modo == ensemble ? 1.0f : 0.0f);
    if (corteHz != corteFeito)
    {
        const auto k = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jlimit (20.0, 2000.0, (double) corteHz) / rate));
        if (corteFeito > 0.0f)
            graveNow.setTargetValue (k);
        else
            graveNow.setCurrentAndTargetValue (k);
        corteFeito = corteHz;
    }
    // A 2.ª volta do Ensemble: 3 a 8 cents, a 3 a 7 Hz.
    const float rapida = rapidaHz (rateHz);
    const double ampRapida = 1000.0 * (std::exp2 ((3.0 + 5.0 * juce::jlimit (0.0f, 1.0f, profundidade)) / 1200.0) - 1.0) / (juce::MathConstants<double>::twoPi * rapida);
    balancoNow.setTargetValue (balancoMs (profundidade));
    corNow.setTargetValue (juce::jlimit (0.0f, 1.0f, cor));
    rateNow.setTargetValue (juce::jlimit (0.02f, 16.0f, rateHz));
    ampNow.setTargetValue (ampMs (rateHz, profundidade));
    razaoB.setTargetValue (aTempo ? 0.5f : 0.79f);
    // Os atrasos (ms) das vozes: o 1.º par (esquerda, direita) e o 2.º, mais atrás.
    constexpr float base[4] { 7.3f, 9.1f, 14.9f, 18.7f };
    const double ms = rate / 1000.0, volta = juce::MathConstants<double>::twoPi;
    for (int i = 0; i < n; ++i)
    {
        pos = pos + 1 >= tamanho ? 0 : pos + 1;
        const float co = corNow.getNextValue();
        // Com a Cor: um pouco das vozes volta para trás, trocadas de lado, e a linha dobra com força.
        linha[(size_t) pos] = linha[(size_t) (pos + tamanho)] = co > 0.0f ? dobraBranda (entra[i] + 0.22f * co * (voltaEsq - voltaDir), co, 4.0f) : entra[i];
        const double r = rateNow.getNextValue(), amp = ampNow.getNextValue() * (1.0 + 0.8 * corNow.getCurrentValue());   // (a Cor desafina mais)
        faseA += r / rate;
        faseB += r * razaoB.getNextValue() / rate;
        faseA -= std::floor (faseA);
        faseB -= std::floor (faseB);
        // O 2.º par começa um quarto de volta à frente: as quatro vozes nunca passam juntas pelo mesmo sítio.
        double a = amp * std::sin (volta * faseA), b = amp * std::cos (volta * faseB);
        if (co > 0.0f)
        {
            // Vagueia devagar por cima da volta certa (como um oscilador antigo): nunca se repete igual.
            vagarA += 0.23 / rate;
            vagarB += 0.37 / rate;
            vagarA -= std::floor (vagarA);
            vagarB -= std::floor (vagarB);
            a += 0.5 * co * std::sin (volta * vagarA);
            b += 0.5 * co * std::sin (volta * vagarB);
        }
        const float qual = analogNow.getNextValue(), balanco = balancoNow.getNextValue();
        kGrave = graveNow.getNextValue();
        const float ens = ensNow.getNextValue(), doLargo = juce::jmax (0.0f, 1.0f - qual - ens);
        const float kA = kAgudo * (1.0f - 0.45f * co);   // e as vozes escurecem
        float l = 0.0f, d = 0.0f, il = 0.0f, id = 0.0f;   // as do Largo, e as das linhas de baldes (com os filtros delas)
        if (doLargo > 0.0f)
        {
            const float g = doLargo * ganho * juce::MathConstants<float>::sqrt2 * 0.5f;
            l = g * (le ((base[0] + a) * ms) + le ((base[2] + b) * ms));
            d = g * (le ((base[1] - a) * ms) + le ((base[3] - b) * ms));
        }
        if (qual > 0.0f)
        {
            // O Analógico: o atraso anda em triângulo (o relógio da linha de baldes), um lado ao contrário do outro.
            const double tri = 4.0 * std::abs (faseA - 0.5) - 1.0, anda = (double) balanco * tri * (1.0 + 0.3 * co);
            const float g = qual * ganhoAnalogico;
            il += g * le ((centroAnalogico + anda) * ms);
            id += g * le ((centroAnalogico - anda) * ms);
        }
        faseC += rapida / rate;
        faseC -= std::floor (faseC);
        if (ens > 0.0f)
        {
            float v[3];
            for (int q = 0; q < 3; ++q)
            {
                double anda = amp * std::sin (volta * (faseA + q / 3.0)) + ampRapida * std::sin (volta * (faseC + q / 3.0));
                if (co > 0.0f)
                    anda += 0.3 * co * std::sin (volta * (vagarA + q / 3.0));
                v[q] = le ((centroEnsemble + anda) * ms);
            }
            const float g = ens * ganhoEnsemble;
            il += g * (v[0] + 0.7071f * v[1]);
            id += g * (v[2] + 0.7071f * v[1]);
        }
        if (qual + ens > 0.0f)
        {
            if (std::abs (co - igCor) > 0.004f)
                acertaIngreme (co);
            il = passaIngreme (ingreme[0], il);
            id = passaIngreme (ingreme[1], id);
        }
        float* const vozes[2] { &l, &d };
        const float baldes[2] { il, id };
        for (size_t c = 0; c < 2; ++c)
        {
            agudo[c] += kA * (*vozes[c] - agudo[c]);
            const float tudo = agudo[c] + baldes[c];
            grave[c] += kGrave * (tudo - grave[c]);
            *vozes[c] = tudo - grave[c];
        }
        voltaEsq = l;
        voltaDir = d;
        const float meio = 0.5f * (l + d), lado = 0.5f * (abre + (qual + ens) * (abreAnalogico - abre)) * (l - d);
        esq[i] = meio + lado;
        dir[i] = meio - lado;
    }
}

void HumFilter::prepare (double sampleRate)
{
    rate = sampleRate;
    mu = 2.0 / (tauS * sampleRate);
    fllN = juce::jmax (1, juce::roundToInt (fllBlocoS * sampleRate));
    retencaoN = juce::roundToInt (retencaoS * sampleRate);
    descida = (float) (1.0 - std::exp (-1.0 / (envolventeS * sampleRate)));
    sobe = (float) std::pow (10.0, pisoSobeDbPorS / 10.0 / sampleRate);   // em potência
    limiar = (float) std::pow (10.0, tocaDb / 10.0);
    teto = (float) std::pow (10.0, tetoDb / 10.0);
    volta = (float) (1.0 - std::exp (-1.0 / (voltaS * sampleRate)));
    parado = (float) std::pow (10.0, paradoDb / 10.0);
    bocadoN = juce::jmax (1, juce::roundToInt (bocadoS * sampleRate));
    arranqueN = juce::roundToInt (arranqueS * sampleRate);
    atraso = juce::jmax (1, juce::roundToInt (atrasoS * sampleRate));
    restoAtras.assign ((size_t) atraso, 0.0f);
    base = 0;
    reset();
}

void HumFilter::reset()
{
    a.fill (0.0f); b.fill (0.0f); peso.fill (1.0f);
    antesA.fill (0.0); antesB.fill (0.0);
    f0 = base;
    fase = 0.0;
    harmonicos = base > 0 ? juce::jmin (maxHarmonics, (int) (juce::jmin (maxHz, 0.45 * rate) / base)) : 0;
    fllConta = 0;
    limpos = 0;
    alisa = 1.0f;
    alisaConta = 0;
    aLisa.fill (0.0f); bLisa.fill (0.0f); aSai.fill (0.0f); bSai.fill (0.0f);
    restoBloco = 0.0;
    retencao = 0;
    tocaHa = 0.0;
    envolvente = 0.0f;
    piso = 1.0f;
    bocadoConta = bocadosCheios = 0;
    bocadoMax = 0.0f;
    bocadoMin = std::numeric_limits<float>::max();
    arranque = arranqueN;
    std::fill (restoAtras.begin(), restoAtras.end(), 0.0f);
    atrasoPos = 0;
    acerta();
}

void HumFilter::acerta()
{
    const double w = juce::MathConstants<double>::twoPi * f0 / rate;
    for (int h = 0; h < harmonicos; ++h)
    {
        c[(size_t) h] = (float) std::cos ((h + 1) * fase);
        s[(size_t) h] = (float) std::sin ((h + 1) * fase);
        passoC[(size_t) h] = (float) std::cos ((h + 1) * w);
        passoS[(size_t) h] = (float) std::sin ((h + 1) * w);
        cAtras[(size_t) h] = (float) std::cos ((h + 1) * (fase - atraso * w));
        sAtras[(size_t) h] = (float) std::sin ((h + 1) * (fase - atraso * w));
    }
}

double HumFilter::copiaRms() const
{
    double p = 0.0;
    for (int h = 0; h < harmonicos; ++h)
        p += 0.5 * ((double) a[(size_t) h] * a[(size_t) h] + (double) b[(size_t) h] * b[(size_t) h]);
    return std::sqrt (p);
}

void HumFilter::fll()
{
    // A cópia de cada harmónico, (a, b), roda à velocidade do erro de frequência vezes h: est =
    // a cos + b sin = Re ((a - jb) e^{jθ}), por isso arg (z z_antes*) = -h Δω T, com z = a + jb.
    // Média pesada pela potência de cada um vezes h (os altos dizem mais, os fracos não contam).
    double num = 0.0, den = 0.0;
    double copia = 0.0;
    for (int h = 0; h < harmonicos; ++h)
        copia += 0.5 * ((double) a[(size_t) h] * a[(size_t) h] + (double) b[(size_t) h] * b[(size_t) h]);
    const bool zumbidoManda = restoBloco / fllN < fllRestoMax * copia;
    restoBloco = 0.0;
    if (limpos >= fllEsperaBlocos && zumbidoManda)
        for (int h = 0; h < harmonicos; ++h)
        {
            const double za = a[(size_t) h], zb = b[(size_t) h], pa = antesA[(size_t) h], pb = antesB[(size_t) h];
            const double re = za * pa + zb * pb, im = zb * pa - za * pb;
            const double p = za * za + zb * zb;
            if (p <= 0.0 || (re == 0.0 && im == 0.0))
                continue;
            num += p * (h + 1) * std::atan2 (im, re);
            den += p * (h + 1) * (h + 1);
        }
    for (int h = 0; h < harmonicos; ++h)
    {
        antesA[(size_t) h] = a[(size_t) h];
        antesB[(size_t) h] = b[(size_t) h];
    }
    if (den > 1.0e-18)
    {
        const double T = fllN / rate;
        const double df = -(num / den) / (juce::MathConstants<double>::twoPi * T);
        f0 = juce::jlimit (base - desvioMaxHz, base + desvioMaxHz, f0 + (T / fllS) * juce::jlimit (-fllPassoMaxHz, fllPassoMaxHz, df));
    }
    acerta();
}

void HumFilter::process (float* d, int n, int baseHz)
{
    if (baseHz != 50 && baseHz != 60)
        baseHz = 0;
    if (baseHz != base)
    {
        base = baseHz;
        reset();
    }
    if (base == 0)
        return;
    const int H = harmonicos;
    double w = juce::MathConstants<double>::twoPi * f0 / rate;
    float* pa = a.data(); float* pb = b.data(); float* pc = c.data(); float* ps = s.data();
    const float* qc = passoC.data(); const float* qs = passoS.data(); float* pp = peso.data();
    float* la = aLisa.data(); float* lb = bLisa.data(); float* sa = aSai.data(); float* sb = bSai.data();
    for (int i = 0; i < n; ++i)
    {
        // A cópia que sai: a aprendida (alisada nos silêncios compridos) vezes o peso.
        if (--alisaConta < 0)
        {
            alisaConta = alisaN - 1;
            const float k = alisa;
            for (int h = 0; h < H; ++h)
            {
                la[h] = k >= 1.0f ? pa[h] : la[h] + k * (pa[h] - la[h]);
                lb[h] = k >= 1.0f ? pb[h] : lb[h] + k * (pb[h] - lb[h]);
                sa[h] = pp[h] * la[h];
                sb[h] = pp[h] * lb[h];
            }
        }
        const float x = d[i];
        float est = 0.0f, estPeso = 0.0f;
        for (int h = 0; h < H; ++h)
        {
            est += pa[h] * pc[h] + pb[h] * ps[h];
            estPeso += sa[h] * pc[h] + sb[h] * ps[h];
        }
        const float e = x - est;
        d[i] = x - estPeso;
        restoBloco += (double) e * e;

        // O detetor: a potência da entrada (média de 10 ms: ondula pouco com o zumbido, que se
        // repete de 20 em 20 ms, e sobe em menos de 1 ms com uma palhetada) contra o piso (que
        // desce logo e sobe devagar). Da entrada e não do que sobra: com a cópia parada a tocar,
        // o que sobra no fim da nota é o zumbido todo, e o detetor ficava preso em «a tocar».
        envolvente += descida * (x * x - envolvente);
        piso = envolvente < piso || arranque > 0 ? juce::jmax (envolvente, 1.0e-18f) : piso * sobe;
        if (arranque > 0)
            --arranque;
        bocadoMax = juce::jmax (bocadoMax, envolvente);
        bocadoMin = juce::jmin (bocadoMin, envolvente);
        if (++bocadoConta >= bocadoN)
        {
            for (size_t k = maximos.size() - 1; k > 0; --k)
            {
                maximos[k] = maximos[k - 1];
                minimos[k] = minimos[k - 1];
            }
            maximos[0] = bocadoMax;
            minimos[0] = bocadoMin;
            bocadoConta = 0;
            bocadoMax = 0.0f;
            bocadoMin = std::numeric_limits<float>::max();
            if (++bocadosCheios >= (int) maximos.size())
            {
                bocadosCheios = (int) maximos.size();
                const float mx = *std::max_element (maximos.begin(), maximos.end());
                const float mn = *std::min_element (minimos.begin(), minimos.end());
                if (mx < mn * parado && mn > piso)
                    piso = mn;
            }
        }
        if (envolvente > teto || (arranque == 0 && envolvente > piso * limiar))
        {
            if (retencao == 0)
                tocaHa = 0.0;
            retencao = retencaoN;
            limpos = 0;
            alisa = 1.0f;
        }
        else if (retencao > 0)
            --retencao;

        // A amostra de há 'atraso' aprende-se agora, se nada tocou desde então (nem nos 150 ms antes).
        const float eAtras = restoAtras[(size_t) atrasoPos];
        restoAtras[(size_t) atrasoPos] = e;
        if (++atrasoPos == atraso)
            atrasoPos = 0;
        if (retencao == 0)
        {
            const float m = (float) mu * eAtras;
            for (int h = 0; h < H; ++h)
            {
                pa[h] += m * cAtras[(size_t) h];
                pb[h] += m * sAtras[(size_t) h];
                pp[h] += volta * (1.0f - pp[h]);
            }
        }
        else
            tocaHa += 1.0 / rate;

        float* ac = cAtras.data(); float* as = sAtras.data();
        for (int h = 0; h < H; ++h)
        {
            const float cc = pc[h] * qc[h] - ps[h] * qs[h];
            ps[h] = ps[h] * qc[h] + pc[h] * qs[h];
            pc[h] = cc;
            const float ca = ac[h] * qc[h] - as[h] * qs[h];
            as[h] = as[h] * qc[h] + ac[h] * qs[h];
            ac[h] = ca;
        }
        fase += w;
        if (fase > juce::MathConstants<double>::twoPi)
            fase -= juce::MathConstants<double>::twoPi;

        if (++fllConta >= fllN)
        {
            fllConta = 0;
            if (retencao > 0)
            {
                // A tocar: os harmónicos altos vão-se apagando (a fase perde-se).
                for (int h = 0; h < H; ++h)
                    pp[h] = juce::jmin (pp[h], (float) std::exp (-(h + 1) * tocaHa * tocaHa / esqueceS2));
                limpos = 0;
            }
            else
            {
                ++limpos;
                const double quanto = juce::jlimit (0.0, 1.0, (limpos * fllBlocoS - alisaEsperaS) / alisaRampaS);
                alisa = quanto <= 0.0 ? 1.0f : (float) (1.0 - std::exp (-alisaN / (quanto * alisaS * rate)));
            }
            fll();   // com menos de fllEsperaBlocos limpos só guarda a cópia de agora e acerta os osciladores
            w = juce::MathConstants<double>::twoPi * f0 / rate;
        }
    }
}

std::array<float, 5> NoiseGate::Chave::butterworth (double sampleRate, double hz, bool passaAlto)
{
    // Butterworth de 2.ª ordem (as contas do "Audio EQ Cookbook", com Q = 1/raiz de 2).
    const double w = juce::MathConstants<double>::twoPi * juce::jmin (hz, sampleRate * 0.45) / sampleRate;
    const double alfa = std::sin (w) / juce::MathConstants<double>::sqrt2, c = std::cos (w);
    const double a0 = 1.0 + alfa;
    const double b1 = passaAlto ? -(1.0 + c) : 1.0 - c, b0 = passaAlto ? (1.0 + c) * 0.5 : (1.0 - c) * 0.5;
    return { (float) (b0 / a0), (float) (b1 / a0), (float) (b0 / a0), (float) (-2.0 * c / a0), (float) ((1.0 - alfa) / a0) };
}

void NoiseGate::Chave::prepare (double sampleRate)
{
    hp = butterworth (sampleRate, 80.0, true);
    lp = butterworth (sampleRate, 5000.0, false);
    reset();
}

void NoiseGate::prepare (double sampleRate, int maxBlock)
{
    rate = sampleRate;
    gains.assign ((size_t) juce::jmax (8192, maxBlock), 1.0f);
    aberturas.assign (gains.size(), 1.0f);
    captura.assign ((size_t) (sampleRate * 3.0), 0.0f);   // até 3 s de medição
    chave.prepare (sampleRate);
    janela = juce::jmax (1, (int) std::lround (windowMs * 0.001 * sampleRate));
    int tamanho = 2;
    while (tamanho < janela + 2)
        tamanho <<= 1;
    filaValor.assign ((size_t) tamanho, 0.0f);
    filaPos.assign ((size_t) tamanho, 0);
    filaMask = tamanho - 1;
    regM = juce::jmax (2, (int) std::lround (slopeMs * 0.001 * sampleRate));
    regAnel.assign ((size_t) regM, 0.0f);
    bocadoN = juce::jmax (1, (int) std::lround (pisoBocadoMs * 0.001 * sampleRate));
    agudosCoef = Chave::butterworth (sampleRate, pisoAgudosHz, true);
    {
        // Os agudos à saída: passa-banda à volta de 4,5 kHz (Q 0,7), energia em ~10 ms; o piso sobe
        // em ~1 s e desce em ~0,1 s (o chiado de um modelo novo pode ser mais baixo).
        const float g = std::tan (juce::MathConstants<float>::pi * juce::jmin (saidaAgudosHz, (float) (sampleRate * 0.4)) / (float) sampleRate);
        const float k = 1.0f / 0.7f;
        bpA1 = 1.0f / (1.0f + g * (g + k));
        bpA2 = g * bpA1;
        bpA3 = g * bpA2;
        kEnergiaSaida = 1.0f - (float) std::exp (-1.0 / (0.010 * sampleRate));
        kPisoSobe = 1.0f - (float) std::exp (-1.0 / (1.0 * sampleRate));
        kPisoDesce = 1.0f - (float) std::exp (-1.0 / (0.1 * sampleRate));
        kSaidaDesce = 1.0f - (float) std::exp (-16.0 / (0.030 * sampleRate));   // de 16 em 16 amostras
        pisoSaidaMinN = juce::jmax (1, (int) (saidaPisoMinS * sampleRate));
        pisoSaidaN = 0;   // placa nova: o chiado aprende-se de novo
        pisoSaida = 0.0f;
    }
    for (int z = 0; z < 2; ++z)
    {
        const size_t periodo = (size_t) juce::jmax (1, (int) std::lround (sampleRate / (z == 0 ? 50.0 : 60.0)));
        periodoChave[(size_t) z].assign (periodo, 0.0f);
        periodoAgudos[(size_t) z].assign (periodo, 0.0f);
    }
    estado.store (0);
    // Placa nova (ou outra taxa): o piso aprende-se de novo.
    temPiso = false;
    piso = -120.0f;
    semente.store (std::numeric_limits<float>::quiet_NaN());
    pisoVisto.store (std::numeric_limits<float>::quiet_NaN());
    reset();
}

void NoiseGate::reset()
{
    chave.reset();
    filaIni = filaFim = 0;
    posicao = 0;
    std::fill (regAnel.begin(), regAnel.end(), 0.0f);
    regPos = regCheio = 0;
    somaY = somaIY = 0.0;
    envDb = -120.0f;
    inclinacao = 0.0f;
    gainDb = 0.0f;
    hold = 0;
    open = true;
    abertura = 1.0f;
    s1 = s2 = 0.0f;
    corteAtual = 20000.0f;
    bp1 = bp2 = 0.0f;
    energiaSaida = aberturaSaida = 0.0f;   // o chiado aprendido fica
    // O seguidor do piso recomeça a olhar (o piso que já sabia fica).
    ag1 = ag2 = 0.0f;
    bocadoConta = bocadosCheios = bocadoPos = 0;
    bocadoMax = -120.0f;
    bocadoMin = 0.0f;
    bocadoSoma = bocadoEnergia = bocadoAgudos = 0.0;
    bocadoResto = bocadoRestoAgudos = {};
    bocadoTocado = false;
    pisoEspera = (int) std::lround (pisoEsperaMs * 0.001 * rate);
    for (int z = 0; z < 2; ++z)
    {
        std::fill (periodoChave[(size_t) z].begin(), periodoChave[(size_t) z].end(), 0.0f);
        std::fill (periodoAgudos[(size_t) z].begin(), periodoAgudos[(size_t) z].end(), 0.0f);
    }
    periodoPos = {};
    zumbidoSegundos = zumbidoQual = 0;
    zumbidoVisto.store (0);
}

// Fecha um bocado de 250 ms e, com o último segundo (a 1.ª vez, meio), acerta o piso de ruído.
void NoiseGate::pisoAcabaBocado()
{
    bocados[(size_t) bocadoPos] = { bocadoMax, bocadoMin, (float) (bocadoSoma / bocadoN), bocadoTocado, bocadoEnergia, bocadoAgudos, bocadoResto, bocadoRestoAgudos };
    bocadoPos = (bocadoPos + 1) % pisoBocados;
    bocadosCheios = juce::jmin (pisoBocados, bocadosCheios + 1);
    bocadoConta = 0;
    bocadoMax = -120.0f;
    bocadoMin = 0.0f;
    bocadoSoma = bocadoEnergia = bocadoAgudos = 0.0;
    bocadoResto = bocadoRestoAgudos = {};
    bocadoTocado = false;
    // Sem piso ainda, olha só para o último meio segundo: ao arrancar o gate fecha mais cedo.
    const int usa = temPiso ? pisoBocados : pisoBocadosPrimeiro;
    if (bocadosCheios < usa)
        return;

    // Os últimos bocados, do mais antigo ao mais novo.
    float maximo = -120.0f, minimo = 1000.0f, metade1 = 0.0f, metade2 = 0.0f, menorMaximo = 1000.0f;
    bool tocado = false;
    double energia = 0.0, agudos = 0.0, energiaMaior = 0.0, energiaMenor = 1.0e30;
    std::array<double, 2> resto {}, restoAgudos {};
    for (int j = 0; j < usa; ++j)
    {
        const auto& b = bocados[(size_t) ((bocadoPos + pisoBocados - usa + j) % pisoBocados)];
        tocado = tocado || b.tocado;
        energia += b.energia;
        agudos += b.agudos;
        energiaMaior = juce::jmax (energiaMaior, b.energia);
        energiaMenor = juce::jmin (energiaMenor, b.energia);
        for (size_t z = 0; z < 2; ++z)
        {
            resto[z] += b.resto[z];
            restoAgudos[z] += b.restoAgudos[z];
        }
        maximo = juce::jmax (maximo, b.maximo);
        menorMaximo = juce::jmin (menorMaximo, b.maximo);
        minimo = juce::jmin (minimo, b.minimo);
        (j < usa / 2 ? metade1 : metade2) += b.media * (2.0f / (float) usa);
    }
    const float maximoVisto = maximo;
    maximo = juce::jmin (maximo, pisoMaxDb);

    // O zumbido da corrente: o que sobra depois de tirar o que se repete a 50 ou a 60 Hz (o menor
    // dos dois) é pouco ao pé do todo. Um som que não se repete assim (ruído, uma nota) sobra a dobrar.
    const size_t z = resto[0] <= resto[1] ? 0 : 1;
    const bool audivel = energia > (double) bocadoN * usa * std::pow (10.0, pisoZumbidoMinDb / 10.0);
    const bool zumbe = audivel && resto[z] < energia * pisoZumbidoParte;
    const bool paradoZumbido = maximoVisto - menorMaximo <= pisoZumbidoMaxDb
                                && energiaMaior <= energiaMenor * std::pow (10.0, pisoZumbidoEnergiaDb / 10.0)
                                && std::abs (metade2 - metade1) <= pisoInclinacaoDb;
    // O resto (o que não é zumbido) soa a ruído, ou é tão pouco que não interessa.
    const double agudosParte = std::pow (10.0, pisoAgudosDb / 10.0);
    const bool restoSoaARuido = resto[z] < energia * pisoZumbidoPuro || restoAgudos[z] >= resto[z] * agudosParte;
    const bool estavelZumbido = zumbe && paradoZumbido && restoSoaARuido;
    // Para o filtro de zumbido automático: há quantos segundos seguidos está parado e é da mesma corrente.
    if (estavelZumbido && resto[z] < energia * 0.2)
    {
        const int qual = z == 0 ? 50 : 60;
        zumbidoSegundos = qual == zumbidoQual ? zumbidoSegundos + 1 : 1;
        zumbidoQual = qual;
        if (zumbidoSegundos >= pisoBocados)   // quatro vezes seguidas (perto de dois segundos parado)
            zumbidoVisto.store (qual, std::memory_order_relaxed);
    }
    else
        zumbidoSegundos = 0;
    // O zumbido é um som parado: o envelope fica sempre no máximo (o do chiado anda uns dB abaixo do
    // pico do segundo). Para o gate chegar ao fundo do range, o piso fica um pouco acima dele.
    if (estavelZumbido)
        maximo = juce::jmin (maximo + pisoZumbidoFolgaDb, pisoMaxDb);

    // Desce logo: durante este segundo o ruído nunca passou do máximo.
    if (temPiso && maximo < piso)
    {
        piso = maximo;
        return;
    }
    // Sobe (ou fica a saber, da 1.ª vez) só com um segundo estável: ruído, não uma nota.
    // Energia (não amplitude): agudos / total >= 10^(dB/10).
    const bool soaARuido = energia > 0.0 && agudos >= energia * agudosParte;
    // O pico acima do RMS: a média do envelope (dB) menos o RMS da chave no segundo.
    const double rmsDb = 10.0 * std::log10 (energia / ((double) bocadoN * usa) + 1.0e-30);
    const bool picosDeRuido = 0.5 * (metade1 + metade2) - rmsDb >= pisoPicoDb;
    const bool estavel = estavelZumbido
                         || (! tocado && soaARuido && picosDeRuido && maximo - minimo <= pisoVariacaoDb && std::abs (metade2 - metade1) <= pisoInclinacaoDb);
    if (! estavel)
        return;
    if (! temPiso)
    {
        piso = maximo;
        temPiso = true;
    }
    else
        piso = juce::jmin (maximo, piso + pisoSobeDbPorS * pisoBocadoMs * 0.001f);
}

void NoiseGate::detect (const float* in, int n, const Ajustes& a)
{
    n = juce::jmin (n, (int) gains.size());   // o prepare recebe o bloco maior
    reducao = a.on ? juce::jlimit (0.0f, 1.0f, a.reducao) : 0.0f;
    const float range = juce::jlimit (-120.0f, 0.0f, a.rangeDb);
    // Fechado de todo só conta com o range a -60 dB ou abaixo: com menos, o amp ainda se ouve.
    ganhoFechado = a.on && range <= -60.0f ? std::pow (10.0f, (range + 1.0f) / 20.0f) : 0.0f;
    // «Medir o ruído» semeia o seguidor do piso.
    if (const float s = semente.exchange (std::numeric_limits<float>::quiet_NaN()); ! std::isnan (s))
    {
        piso = juce::jlimit (-120.0f, pisoMaxDb, s);
        temPiso = true;
    }
    // O limiar: o do botão ou, com o Auto, o maior entre ele e o sugerido para o piso (muda de
    // 250 em 250 ms, quando o piso muda).
    auto limiarPara = [&a, range] (bool sabe, float p)
    {
        return a.automatico && sabe ? juce::jmax (a.limiarDb, suggestedThreshold (p, range, a.razao)) : a.limiarDb;
    };
    float abre = limiarPara (temPiso, piso), fecha = abre - hysteresisDb;
    const float porDbAbaixo = juce::jmax (0.0f, a.razao - 1.0f);
    const int holdN = (int) (juce::jmax (0.0f, a.holdMs) * 0.001 * rate);
    const float porAmostra = (float) (1.0 / rate);
    const float minDesce = minFallFor (a.fechoMs) * porAmostra;
    const float sobeAberto = openDbPerMs * 1000.0f * porAmostra, sobeFechado = closedRiseDbPerS * porAmostra;
    const float kDesce = 1.0f - (float) std::exp (-1.0 / (0.060 * rate));   // o passa-baixo do chiado desce em ~60 ms
    const float porDb = 1.0f / trackRangeDb;
    // Regressão linear em i = 0..m-1 (o mais antigo é 0): inclinação = (m Siy - Si Sy) / (m Sii - Si^2).
    const double m = (double) regM, si = m * (m - 1.0) * 0.5, sii = (m - 1.0) * m * (2.0 * m - 1.0) / 6.0;
    const double escalaInclinacao = rate / (m * sii - si * si);
    const float lnPorDb = 0.11512925465f;   // ln (10) / 20

    for (int i = 0; i < n; ++i)
    {
        // Envelope: o máximo de |chave| nos últimos 16 ms (fila monotónica: cada valor entra e sai uma vez).
        const float kc = chave.process (in[i]);
        const float k = std::abs (kc);
        const bool olha = pisoEspera <= 0;   // depois de um reset, os filtros a assentar não contam
        {
            // Para o piso: a energia da chave e a dos agudos dela (passa-alto de 3 kHz), e as do
            // que sobra de uma e de outros ao tirar o que havia um período da corrente antes.
            const float y = agudosCoef[0] * kc + ag1;
            ag1 = agudosCoef[1] * kc - agudosCoef[3] * y + ag2;
            ag2 = agudosCoef[2] * kc - agudosCoef[4] * y;
            for (size_t z = 0; z < 2; ++z)
            {
                auto& pos = periodoPos[z];
                const float rk = kc - periodoChave[z][(size_t) pos], ry = y - periodoAgudos[z][(size_t) pos];
                periodoChave[z][(size_t) pos] = kc;
                periodoAgudos[z][(size_t) pos] = y;
                if (++pos >= (int) periodoChave[z].size())
                    pos = 0;
                if (olha)
                {
                    bocadoResto[z] += (double) rk * rk;
                    bocadoRestoAgudos[z] += (double) ry * ry;
                }
            }
            if (olha)
            {
                bocadoEnergia += (double) kc * kc;
                bocadoAgudos += (double) y * y;
            }
        }
        while (filaFim != filaIni && filaValor[(size_t) ((filaFim - 1) & filaMask)] <= k)
            --filaFim;
        filaValor[(size_t) (filaFim & filaMask)] = k;
        filaPos[(size_t) (filaFim & filaMask)] = posicao;
        ++filaFim;
        while (filaPos[(size_t) (filaIni & filaMask)] <= posicao - janela)
            ++filaIni;
        ++posicao;
        envDb = juce::Decibels::gainToDecibels (filaValor[(size_t) (filaIni & filaMask)], -120.0f);

        // O seguidor do piso de ruído (o limiar automático), sobre este envelope.
        if (! olha)
            --pisoEspera;
        else
        {
            bocadoMax = juce::jmax (bocadoMax, envDb);
            bocadoMin = bocadoConta == 0 ? envDb : juce::jmin (bocadoMin, envDb);
            bocadoSoma += envDb;
            if (++bocadoConta >= bocadoN)
            {
                pisoAcabaBocado();
                abre = limiarPara (temPiso, piso);
                fecha = abre - hysteresisDb;
            }
        }

        // Inclinação do envelope (dB/s): regressão nos últimos 24 ms, com as somas atualizadas em O(1).
        if (! regCheio)
        {
            // A 1.ª amostra: a janela começa cheia dela (inclinação 0).
            std::fill (regAnel.begin(), regAnel.end(), envDb);
            somaY = m * envDb;
            somaIY = si * envDb;
            regCheio = 1;
        }
        const float saiY = regAnel[(size_t) regPos];
        regAnel[(size_t) regPos] = envDb;
        somaIY = somaIY - (somaY - saiY) + (m - 1.0) * envDb;
        somaY += envDb - saiY;
        if (++regPos == regM)
        {
            // Uma vez por janela, as somas refazem-se do anel (os arredondamentos não se acumulam).
            regPos = 0;
            double y = 0.0, iy = 0.0;
            for (int j = 0; j < regM; ++j)
            {
                y += regAnel[(size_t) j];
                iy += (double) j * regAnel[(size_t) j];
            }
            somaY = y;
            somaIY = iy;
        }
        inclinacao = (float) ((m * somaIY - si * somaY) * escalaInclinacao);
        const float desceMedida = juce::jmax (0.0f, -inclinacao);
        bocadoTocado = bocadoTocado || (olha && inclinacao > pisoAtaqueDbPorS);

        // Estado: aberto acima do limiar; abaixo do fecho, depois da retenção (que uma paragem
        // seca não espera), começa a fechar.
        if (envDb >= abre)
        {
            open = true;
            hold = holdN;
        }
        else if (open && envDb < fecha)
        {
            if (hold > 0 && desceMedida < stopDbPerS)
                --hold;
            else
                open = false;
        }

        // Alvo do expansor (dB, <= 0) e limites de velocidade.
        float alvo = 0.0f, sobe = sobeAberto;
        if (a.on && ! open)
        {
            alvo = juce::jlimit (range, 0.0f, (envDb - fecha) * porDbAbaixo);
            sobe = sobeFechado;
        }
        const float desce = juce::jmax (minDesce, 1.5f * desceMedida * porAmostra);
        gainDb += juce::jlimit (-desce, sobe, alvo - gainDb);
        gains[(size_t) i] = gainDb >= 0.0f ? 1.0f : std::exp (gainDb * lnPorDb);

        // Quanto a nota está acima do fecho do gate de antes (6 dB abaixo do limiar), de 0 a 1 (30 dB
        // acima ou mais): a redução de chiado fica como era.
        const float acima = juce::jlimit (0.0f, 1.0f, (envDb - (abre - 6.0f)) * porDb);
        // Abre logo (o ataque de uma nota não pode ficar abafado) e desce devagar.
        abertura = acima > abertura ? acima : abertura + (acima - abertura) * kDesce;
        aberturas[(size_t) i] = abertura;
    }
    pisoVisto.store (temPiso ? piso : std::numeric_limits<float>::quiet_NaN(), std::memory_order_relaxed);
    limiarVisto.store (abre, std::memory_order_relaxed);
}

bool NoiseGate::fechadoNoBloco (int n) const
{
    n = juce::jmin (n, (int) gains.size());
    if (ganhoFechado <= 0.0f || n <= 0)
        return false;
    for (int i = 0; i < n; ++i)
        if (gains[(size_t) i] > ganhoFechado)
            return false;
    return true;
}

void NoiseGate::apply (float* d, int n)
{
    n = juce::jmin (n, (int) gains.size());
    if (reducao <= 0.001f)
    {
        if (filtroAtivo)   // desligou-se: o filtro recomeça limpo da próxima vez
        {
            filtroAtivo = false;
            s1 = s2 = 0.0f;
            corteAtual = 20000.0f;
        }
        for (int i = 0; i < n; ++i)
            d[i] *= gains[(size_t) i];
        return;
    }
    filtroAtivo = true;
    // O corte vai de fMin (nota a morrer) até 20 kHz (nota forte), em escala logarítmica.
    const float teto = (float) juce::jmin (20000.0, rate * 0.45);
    const float fMin = teto * std::pow (minCutoffHz / teto, reducao);
    const float razao = teto / fMin;
    float g = 0.0f, k = 1.41421356f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, mistura = 1.0f, ultimaAbertura = -1.0f;
    for (int i = 0; i < n; ++i)
    {
        // v0.68: os agudos à saída, antes do filtro. Com o gate fechado (a nota já foi) são o chiado:
        // aprende-se o piso deles. A tocar, quanto estão acima do piso abre o filtro (aberturaSaida).
        if (seguirSaida)
        {
            const float v3 = d[i] - bp2;
            const float v1 = bpA1 * bp1 + bpA2 * v3;
            const float v2 = bp2 + bpA2 * bp1 + bpA3 * v3;
            bp1 = 2.0f * v1 - bp1;
            bp2 = 2.0f * v2 - bp2;
            energiaSaida += kEnergiaSaida * (v1 * v1 - energiaSaida);
            if (gains[(size_t) i] < 0.03f && aberturas[(size_t) i] < 0.05f)
            {
                if (pisoSaidaN < pisoSaidaMinN)   // a primeira vez: a média
                    pisoSaida += (energiaSaida - pisoSaida) / (float) (++pisoSaidaN);
                else
                    pisoSaida += (energiaSaida > pisoSaida ? kPisoSobe : kPisoDesce) * (energiaSaida - pisoSaida);
            }
            if ((i & 15) == 0)
            {
                float alvo = 0.0f;
                if (pisoSaidaN >= pisoSaidaMinN && pisoSaida > 1.0e-20f)
                {
                    const float snr = 10.0f * std::log10 (energiaSaida / pisoSaida + 1.0e-20f);
                    alvo = juce::jlimit (0.0f, 1.0f, (snr - saidaMargemDb) / saidaFaixaDb);
                }
                // Abre logo, fecha em ~30 ms (sem tremer com a nota).
                aberturaSaida = alvo > aberturaSaida ? alvo : aberturaSaida + (alvo - aberturaSaida) * kSaidaDesce;
            }
        }
        const float aqui = juce::jmax (aberturas[(size_t) i], seguirSaida ? aberturaSaida : 0.0f);
        // O corte acerta-se de 16 em 16 amostras, e logo se a nota abriu (um ataque).
        if ((i & 15) == 0 || aqui > ultimaAbertura + 0.02f)
        {
            const float a = ultimaAbertura = aqui;
            corteAtual = fMin * std::pow (razao, a * std::sqrt (a));   // a^1,5: fecha mais cedo na cauda da nota
            g = std::tan (juce::MathConstants<float>::pi * corteAtual / (float) rate);
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
            // Com a nota forte (a > 0,85) passa a ser o som direto: nada de agudos perdidos.
            const float t = juce::jlimit (0.0f, 1.0f, (a - 0.85f) / 0.15f);
            mistura = t * t * (3.0f - 2.0f * t);
        }
        const float x = d[i];
        const float v3 = x - s2;
        const float v1 = a1 * s1 + a2 * v3;
        const float v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;
        d[i] = (v2 + mistura * (x - v2)) * gains[(size_t) i];
    }
}

void NoiseGate::learn (double seconds)
{
    if (estado.load() == 1)
        return;
    capturaAlvo = juce::jlimit (1, (int) captura.size(), (int) (seconds * rate));
    capturaPos = 0;
    estado.store (1);
}

void NoiseGate::record (const float* in, int n)
{
    if (estado.load() != 1)
        return;
    const int cabe = juce::jmin (n, capturaAlvo - capturaPos);
    std::copy (in, in + cabe, captura.begin() + capturaPos);
    capturaPos += cabe;
    if (capturaPos >= capturaAlvo)
        estado.store (2);
}

std::optional<NoiseGate::Medida> NoiseGate::takeLearned()
{
    if (estado.load() != 2)
        return std::nullopt;
    const auto medida = analisa (captura.data(), capturaAlvo, rate);
    semente.store (medida.ruidoDb);   // o seguidor do piso parte daqui
    estado.store (0);
    return medida;
}

NoiseGate::Medida NoiseGate::analisa (const float* amostras, int n, double sampleRate)
{
    Medida m;
    if (n < 64)
        return m;
    // A potência numa frequência (Goertzel, com janela de Hann).
    auto potencia = [&] (double hz)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * hz / sampleRate, c = 2.0 * std::cos (w);
        double a = 0.0, b = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double janela = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (n - 1));
            const double x = amostras[i] * janela + c * a - b;
            b = a;
            a = x;
        }
        return a * a + b * b - c * a * b;
    };
    // Zumbido: os primeiros harmónicos (50, 100, 150 ou 60, 120, 180) bem acima do que há ao lado.
    double melhor = 0.0;
    for (const int base : { 50, 60 })
    {
        double sinal = 0.0, lado = 0.0;
        for (int h = 1; h <= 3; ++h)
        {
            sinal += potencia (base * h);
            lado += 0.5 * (potencia (base * h - 13.0) + potencia (base * h + 13.0));
        }
        const double quanto = sinal / juce::jmax (1.0e-30, lado);
        if (quanto > 20.0 && quanto > melhor)   // 13 dB acima do ruído à volta
        {
            melhor = quanto;
            m.zumbidoHz = base;
        }
    }
    // O pico do ruído como o detetor o vê (a chave: 80 Hz a 5 kHz), depois de tirado o zumbido.
    std::vector<float> copia (amostras, amostras + n);
    if (m.zumbidoHz != 0)
    {
        HumFilter filtro;
        filtro.prepare (sampleRate);
        filtro.process (copia.data(), n, m.zumbidoHz);
    }
    Chave chave;
    chave.prepare (sampleRate);
    float pico = 0.0f;
    const int salta = juce::jmin (n / 4, (int) (0.3 * sampleRate));   // os filtros a assentar
    for (int i = 0; i < n; ++i)
    {
        const float y = chave.process (copia[(size_t) i]);
        if (i >= salta)
            pico = juce::jmax (pico, std::abs (y));
    }
    m.ruidoDb = juce::Decibels::gainToDecibels (pico, -120.0f);
    return m;
}

void GraphicEq::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    for (auto& g : gainsNow)
        g.reset (sampleRate, 0.05);
    nivel.reset (sampleRate, 0.05);
    nivel.setCurrentAndTargetValue (1.0f);
    primeiro = true;
    for (int m = 0; m < 3; ++m)
        acertos[(size_t) m].prepare (sampleRate, m);
    reset();
}

double GraphicEq::Acerto::banda (int b, double db, double cosW) const
{
    // |H|² de um sino (o makePeakFilter do JUCE) direto pelo cosseno: sem números complexos.
    const double a = std::pow (10.0, db / 40.0), al = alfa[(size_t) b], c = cosseno[(size_t) b], s2 = (1.0 - cosW * cosW);
    const double comum = 4.0 * (cosW - c) * (cosW - c);
    const double cima = comum + 4.0 * al * al * a * a * s2, baixo = comum + 4.0 * al * al / (a * a) * s2;
    return 10.0 * std::log10 (juce::jmax (1.0e-20, cima) / juce::jmax (1.0e-20, baixo));
}

void GraphicEq::Acerto::prepare (double sampleRate, int m)
{
    rate = sampleRate;
    modo = m;
    bandas = bandCount (m);
    for (int b = 0; b < bandas; ++b)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jmin ((double) frequency (m, b), sampleRate * 0.49) / sampleRate;
        cosseno[(size_t) b] = std::cos (w);
        alfa[(size_t) b] = std::sin (w) / (2.0 * qFor (m));
    }
    // A matriz da influência (por dB, medida com 6 dB) e a inversa dela (Gauss-Jordan com a melhor linha).
    std::array<std::array<double, 2 * maxBands>, maxBands> t {};
    for (int i = 0; i < bandas; ++i)
    {
        for (int j = 0; j < bandas; ++j)
            t[(size_t) i][(size_t) j] = banda (j, 6.0, cosseno[(size_t) i]) / 6.0;
        t[(size_t) i][(size_t) (bandas + i)] = 1.0;
    }
    for (int k = 0; k < bandas; ++k)
    {
        int melhor = k;
        for (int i = k + 1; i < bandas; ++i)
            if (std::abs (t[(size_t) i][(size_t) k]) > std::abs (t[(size_t) melhor][(size_t) k]))
                melhor = i;
        std::swap (t[(size_t) k], t[(size_t) melhor]);
        const double d = t[(size_t) k][(size_t) k];
        for (auto& v : t[(size_t) k])
            v /= d;
        for (int i = 0; i < bandas; ++i)
            if (i != k)
            {
                const double f = t[(size_t) i][(size_t) k];
                for (int j = 0; j < 2 * bandas; ++j)
                    t[(size_t) i][(size_t) j] -= f * t[(size_t) k][(size_t) j];
            }
    }
    for (int i = 0; i < bandas; ++i)
        for (int j = 0; j < bandas; ++j)
            inversa[(size_t) i][(size_t) j] = t[(size_t) i][(size_t) (bandas + j)];
}

GraphicEq::Gains GraphicEq::Acerto::certos (const Gains& pedidos) const
{
    std::array<double, maxBands> g {}, falta {};
    bool plano = true;
    for (int b = 0; b < bandas; ++b)
    {
        falta[(size_t) b] = pedidos[(size_t) b];
        plano = plano && std::abs (pedidos[(size_t) b]) < 1.0e-4f;
    }
    Gains saida {};
    if (plano)
        return saida;
    for (int volta = 0; volta < 6; ++volta)
    {
        for (int i = 0; i < bandas; ++i)
            for (int j = 0; j < bandas; ++j)
                g[(size_t) i] += inversa[(size_t) i][(size_t) j] * falta[(size_t) j];
        for (auto& v : g)
            v = juce::jlimit (-(double) acertoMaxDb, (double) acertoMaxDb, v);
        double pior = 0.0;
        for (int i = 0; i < bandas; ++i)
        {
            double soma = 0.0;
            for (int j = 0; j < bandas; ++j)
                soma += banda (j, g[(size_t) j], cosseno[(size_t) i]);
            falta[(size_t) i] = pedidos[(size_t) i] - soma;
            pior = juce::jmax (pior, std::abs (falta[(size_t) i]));
        }
        if (pior < 0.05)
            break;
    }
    for (int b = 0; b < bandas; ++b)
        saida[(size_t) b] = (float) g[(size_t) b];
    return saida;
}

GraphicEq::Gains GraphicEq::ganhosCertos (double sampleRate, int modo, const Gains& gainsDb)
{
    Acerto a;
    a.prepare (sampleRate, juce::jlimit (0, 2, modo));
    return a.certos (gainsDb);
}

void GraphicEq::reset()
{
    for (auto& f : filters)
        f.reset();
}

BiquadSuave::Coefs GraphicEq::coefs (int modo, int b, float db) const
{
    return BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
        rate, frequency (modo, b), qFor (modo), juce::Decibels::decibelsToGain (juce::jlimit (-acertoMaxDb, acertoMaxDb, db))));
}

void GraphicEq::process (float* d, int n, bool on, int modo, const Gains& pedidosAgora, float nivelDb, bool exato)
{
    const bool estava = bypass.isActive();
    bypass.setOn (on);
    if (! bypass.isActive())
        return;
    // O Nível: a 0 dB é exatamente 1 (e sem rampa a correr o som nem passa pela conta). Ao ligar entra já no valor.
    const float alvo = nivelDb == 0.0f ? 1.0f : juce::Decibels::decibelsToGain (juce::jlimit (-nivelMaxDb, nivelMaxDb, nivelDb));
    if (estava)
        nivel.setTargetValue (alvo);
    else
        nivel.setCurrentAndTargetValue (alvo);
    const bool comNivel = nivel.isSmoothing() || alvo != 1.0f;

    const int bands = bandCount (modo);
    // Só se refaz a conta quando um fader mexe (ou se liga ou desliga o Exato).
    if (primeiro || modo != lastModo || exato != exatoAntes || pedidosAgora != pedidos)
    {
        pedidos = pedidosAgora;
        exatoAntes = exato;
        Gains dentro {};
        for (int b = 0; b < bands; ++b)
            dentro[(size_t) b] = juce::jlimit (-maxDb (modo), maxDb (modo), pedidos[(size_t) b]);
        alvos = exato ? acertos[(size_t) juce::jlimit (0, 2, modo)].certos (dentro) : dentro;
    }
    const auto& gainsDb = alvos;
    if (modo != lastModo || primeiro)
    {
        // Mudou o número de bandas (ou é a primeira vez): os filtros passam a outras frequências,
        // começam do zero e já com os ganhos certos.
        lastModo = modo;
        primeiro = false;
        reset();
        for (int b = 0; b < bands; ++b)
        {
            gainsNow[(size_t) b].setCurrentAndTargetValue (gainsDb[(size_t) b]);
            filters[(size_t) b].poe (coefs (modo, b, gainsDb[(size_t) b]));
        }
    }
    for (int b = 0; b < bands; ++b)
        gainsNow[(size_t) b].setTargetValue (gainsDb[(size_t) b]);

    for (int pos = 0; pos < n; pos += BiquadSuave::passo)
    {
        const int k = juce::jmin (BiquadSuave::passo, n - pos);
        for (int b = 0; b < bands; ++b)
            if (gainsNow[(size_t) b].isSmoothing())
                filters[(size_t) b].vaiPara (coefs (modo, b, gainsNow[(size_t) b].skip (k)), k);
        for (int i = pos; i < pos + k; ++i)
        {
            const float x = d[i];
            float y = x;
            for (int b = 0; b < bands; ++b)
                y = filters[(size_t) b].process (y);
            if (comNivel)
                y *= nivel.getNextValue();
            d[i] = x + bypass.next() * (y - x);
        }
    }
}

double GraphicEq::responseDb (double sampleRate, int modo, const Gains& gainsDb, double hz)
{
    double gain = 1.0;
    for (int b = 0; b < bandCount (modo); ++b)
    {
        juce::dsp::IIR::Coefficients<float> c (juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
            sampleRate, frequency (modo, b), qFor (modo), juce::Decibels::decibelsToGain (gainsDb[(size_t) b])));
        gain *= c.getMagnitudeForFrequency (hz, sampleRate);
    }
    return juce::Decibels::gainToDecibels (gain);
}
}

// --- v0.25: Univibe, reverb de mola, EQ paramétrico ---

namespace fx
{
void Univibe::Lampada::prepare (double sampleRate)
{
    auto k = [&] (float segundos) { return (float) (1.0 - std::exp (-1.0 / (segundos * sampleRate))); };
    kAquece = k (aqueceS);
    kArrefece = k (arrefeceS);
    kAcende = k (acendeS);
    kApaga = k (apagaS);
    reset();
}

void Univibe::Lampada::reset()
{
    temperatura = centro;
    condutancia = centro * centro;
}

float Univibe::Lampada::process (float osc)
{
    // O filamento aquece mais depressa do que arrefece; a luz vai com o quadrado da temperatura.
    temperatura += (osc > temperatura ? kAquece : kArrefece) * (osc - temperatura);
    const float luz = temperatura * temperatura;
    // A LDR segue a luz depressa quando acende e devagar quando apaga.
    condutancia += (luz > condutancia ? kAcende : kApaga) * (luz - condutancia);
    return oitavas (condutancia);
}

void Univibe::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    for (auto* v : { &rateNow, &depthNow, &levelNow })
        v->reset (sampleRate, 0.05);
    modeMix.reset (sampleRate, 0.03);
    rateNow.setCurrentAndTargetValue (1.5f);
    depthNow.setCurrentAndTargetValue (0.7f);
    levelNow.setCurrentAndTargetValue (1.0f);
    modeMix.setCurrentAndTargetValue (0.0f);
    larguraNow.reset (sampleRate, 0.05);
    larguraNow.setCurrentAndTargetValue (0.0f);
    corNow.reset (sampleRate, 0.05);
    corNow.setCurrentAndTargetValue (0.0f);
    kContinua = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 12.0 / sampleRate));
    modeloMix.reset (sampleRate, 0.03);
    modeloMix.setCurrentAndTargetValue (0.0f);
    for (auto& l : lados)
        l.lampada.prepare (sampleRate);
    reset();
}

void Univibe::reset()
{
    for (auto& l : lados)
    {
        l.x1.fill (0.0f);
        l.y1.fill (0.0f);
        l.coef.fill (0.0f);
        l.xo.fill (0.0f);
        l.yo.fill (0.0f);
        l.a1.fill (0.0f);
        l.b0.fill (0.0f);
        l.b1.fill (0.0f);
        l.lampada.reset();
        l.pulso = 1.0f;
        l.continua = 0.0f;
    }
    aDois = false;
    phase = 0.0;
}

float Univibe::passa (Lado& l, float x, double fase, float prof, bool acerta, float cor) const
{
    // A lâmpada e a LDR andam a cada amostra; os filtros acertam-se de 8 em 8.
    const float oitavas = l.lampada.process (oscilador (fase, prof)) * (1.0f + 0.8f * cor);
    if (acerta)
    {
        const float limite = (float) rate * 0.45f;
        l.pulso = cor > 0.0f ? std::exp2 (0.5f * cor * oitavas) : 1.0f;
        for (int s = 0; s < stages; ++s)
        {
            const float hz = juce::jmin (stageHz[(size_t) s] * std::exp2 (sensibilidade[(size_t) s] * oitavas), limite);
            const float t = std::tan (juce::MathConstants<float>::pi * hz / (float) rate);
            l.coef[(size_t) s] = (t - 1.0f) / (t + 1.0f);
        }
    }
    float y = x;
    for (int s = 0; s < stages; ++s)
    {
        const float a = l.coef[(size_t) s];
        const float saida = a * y + l.x1[(size_t) s] - a * l.y1[(size_t) s];
        l.x1[(size_t) s] = y;
        l.y1[(size_t) s] = saida;
        y = saida;
    }
    return y;
}

float Univibe::resistencia (int n, float condutancia)
{
    // 0 com a lâmpada toda acesa, 1 apagada; o expoente põe a média medida na condutância de repouso.
    const auto& a = medido[(size_t) n];
    const float escuro = std::log (1.0f / 0.02f);
    const float u = juce::jlimit (0.0f, 1.0f, std::log (1.0f / juce::jlimit (0.02f, 1.0f, condutancia)) / escuro);
    const float repouso = std::log (1.0f / (Lampada::centro * Lampada::centro)) / escuro;
    const float q = std::log (std::log (a.rMedia / a.rMin) / std::log (a.rMax / a.rMin)) / std::log (repouso);
    return a.rMin * std::pow (a.rMax / a.rMin, std::pow (u, q));
}

float Univibe::centroHz (int n, float condutancia)
{
    const auto& a = medido[(size_t) n];
    return (bloqueio + a.farads) / (juce::MathConstants<float>::twoPi * (resistencia (n, condutancia) + r6) * a.farads * bloqueio);
}

float Univibe::passaOriginal (Lado& l, float x, double fase, float prof, bool acerta, float cor, bool andaALampada) const
{
    if (andaALampada)   // (a meio de uma troca já andou no outro circuito)
        l.lampada.process (oscilador (fase, prof));
    if (acerta)
    {
        const float limite = (float) rate * 0.45f;
        l.pulso = cor > 0.0f ? std::exp2 (0.5f * cor * Lampada::oitavas (l.lampada.condutancia)) : 1.0f;
        for (int s = 0; s < stages; ++s)
        {
            // H(s) = (g0·w0 − beta·s) / (s + w0), pela transformada bilinear com a frequência acertada.
            const auto& a = medido[(size_t) s];
            const float kc = a.farads / (a.farads + bloqueio), ke = bloqueio / (a.farads + bloqueio), g0 = a.alfa * ke - a.beta * kc;
            const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (centroHz (s, l.lampada.condutancia), limite) / (float) rate);
            l.b0[(size_t) s] = (g0 * t - a.beta) / (1.0f + t);
            l.b1[(size_t) s] = (g0 * t + a.beta) / (1.0f + t);
            l.a1[(size_t) s] = (t - 1.0f) / (t + 1.0f);
        }
    }
    float y = x;
    for (int s = 0; s < stages; ++s)
    {
        const float saida = l.b0[(size_t) s] * y + l.b1[(size_t) s] * l.xo[(size_t) s] - l.a1[(size_t) s] * l.yo[(size_t) s];
        l.xo[(size_t) s] = y;
        l.yo[(size_t) s] = saida;
        y = saida;
        if (cor > 0.0f)
        {
            // (v1.23) O corte do andar; a tensão contínua que ele deixa sai (com a lâmpada a andar ouvia-se como um baque).
            const float dif = cortaAndar (saida) - saida;
            l.dc[(size_t) s] += kContinua * (dif - l.dc[(size_t) s]);
            y += cor * (dif - l.dc[(size_t) s]);
        }
    }
    return y;
}

void Univibe::process (float* d, float* side, int n, bool on, int mode, float rateHz, float intensity, float level, float largura, float cor, int modelo)
{
    bypass.setOn (on);
    if (! bypass.isActive())
    {
        aDois = false;
        corNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, cor));
        modeloMix.setCurrentAndTargetValue (modelo == original ? 1.0f : 0.0f);
        return;
    }
    // Trocar de circuito a tocar: os dois correm sempre (são oito filtros de 1.ª ordem) e cruzam-se em 30 ms. Recomeçar o que entra dava
    // um baque: os andares dos graves do circuito medido levam mais do que isso a assentar.
    modeloMix.setTargetValue (modelo == original ? 1.0f : 0.0f);
    corNow.setTargetValue (juce::jlimit (0.0f, 1.0f, cor));
    rateNow.setTargetValue (juce::jlimit (0.03f, 16.0f, rateHz));   // (v1.10: dos 4 compassos devagar à 1/16 depressa)
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, intensity));
    levelNow.setTargetValue (levelGain (level));
    modeMix.setTargetValue (mode == vibrato ? 1.0f : 0.0f);
    larguraNow.setTargetValue (side != nullptr ? juce::jlimit (0.0f, 1.0f, largura) : 0.0f);
    const bool estereo = side != nullptr && (larguraNow.getCurrentValue() > 0.0f || larguraNow.isSmoothing() || (aDois && afastados) || temLado (side, n));
    if (estereo && ! aDois)
        lados[1] = lados[0];
    aDois = estereo;
    float distancia = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float r = rateNow.getNextValue(), prof = depthNow.getNextValue(), larg = larguraNow.getNextValue();
        phase += (double) r / rate;
        if (phase >= 1.0)
            phase -= 1.0;
        const bool acerta = (i & 7) == 0;
        const float mm = modeMix.getNextValue(), nivel = levelNow.getNextValue(), b = bypass.next();
        const float co = corNow.getNextValue(), qualModelo = modeloMix.getNextValue();
        float suaveY = 0.0f;
        const auto lado = [&] (Lado& l, float x, double fase)
        {
            float e = x;
            if (co > 0.0f)
            {
                // O transístor: dobra mais para um lado (harmónicos pares), sem deixar tensão contínua.
                constexpr float desvio = 0.12f;
                const float dobrado = dobraBranda (x + desvio, 1.0f, 3.5f) - dobraBranda (desvio, 1.0f, 3.5f);
                l.continua += kContinua * (dobrado - l.continua);
                e = x + co * (dobrado - l.continua - x);
            }
            const float pulsoSuave = [&] { const float y = passa (l, e, fase, prof, acerta, co); suaveY = y; return l.pulso; }();
            const float yo = passaOriginal (l, e, fase, prof, acerta, co, false);
            const float pulsoOriginal = l.pulso;
            l.pulso = pulsoSuave + qualModelo * (pulsoOriginal - pulsoSuave);
            const float som = (1.0f - qualModelo) * ((1.0f - mm) * chorusGain * 0.5f * (e + suaveY) + mm * suaveY)
                              + qualModelo * ((1.0f - mm) * ganhoOriginal (prof) * 0.5f * (e + yo) + mm * ganhoOriginalVibrato * yo);
            return x + b * (nivel * (co > 0.0f ? l.pulso * (1.0f + ganhoCor * co) : 1.0f) * som - x);
        };
        if (! estereo)
        {
            d[i] = lado (lados[0], d[i], phase);
            continue;
        }
        const float e = d[i] + side[i], dir = d[i] - side[i];
        const float se = lado (lados[0], e, phase), sd = lado (lados[1], dir, phase + 0.5 * larg);
        d[i] = 0.5f * (se + sd);
        side[i] = 0.5f * (se - sd);
        distancia = juce::jmax (distancia, std::abs (side[i]));
    }
    afastados = distancia > 1.0e-6f;
}

// EQ paramétrico

// (v1.23) 1/Q dos dois andares de um Butterworth de 4.ª ordem.
static constexpr double kCorte1 = 1.8477590650, kCorte2 = 0.7653668647;

std::array<ParametricEq::Coefs, ParametricEq::numFilters> ParametricEq::design (double sr, const Settings& s)
{
    std::array<Coefs, numFilters> r {};
    const double nyq = sr * 0.45, pi2 = juce::MathConstants<double>::twoPi;
    auto normaliza = [] (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return Coefs { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    };
    // Passa-alto e passa-baixo, desligados nos extremos: Q 0,707; a 24 dB (v1.23), dois filtros com os Q de um Butterworth de 4.ª ordem.
    const double qc = 1.0 / (std::sqrt (2.0) + s.corte24 * (kCorte1 - std::sqrt (2.0)));
    if (s.hpHz > hpOff + 0.01f)
    {
        const double w = pi2 * juce::jmin ((double) s.hpHz, nyq) / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * (s.corte24 > 0.0f ? qc : 0.7071)), al2 = std::sin (w) * 0.5 * kCorte2;
        r[0] = normaliza ((1.0 + cw) * 0.5, -(1.0 + cw), (1.0 + cw) * 0.5, 1.0 + al, -2.0 * cw, 1.0 - al);
        if (s.corte24 > 0.5f)
            r[6] = normaliza ((1.0 + cw) * 0.5, -(1.0 + cw), (1.0 + cw) * 0.5, 1.0 + al2, -2.0 * cw, 1.0 - al2);
    }
    if (s.lpHz < lpOff - 1.0f && s.lpHz < nyq)
    {
        const double w = pi2 * s.lpHz / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * (s.corte24 > 0.0f ? qc : 0.7071)), al2 = std::sin (w) * 0.5 * kCorte2;
        r[4] = normaliza ((1.0 - cw) * 0.5, 1.0 - cw, (1.0 - cw) * 0.5, 1.0 + al, -2.0 * cw, 1.0 - al);
        if (s.corte24 > 0.5f)
            r[7] = normaliza ((1.0 - cw) * 0.5, 1.0 - cw, (1.0 - cw) * 0.5, 1.0 + al2, -2.0 * cw, 1.0 - al2);
    }
    // Prateleiras (S = 1) e o sino.
    auto prateleira = [&] (double hz, double db, bool grave)
    {
        if (std::abs (db) < 1.0e-4)
            return Coefs {};
        const double A = std::pow (10.0, db / 40.0), w = pi2 * juce::jmin (hz, nyq) / sr, cw = std::cos (w);
        const double al = std::sin (w) / 2.0 * std::sqrt (2.0), ra = 2.0 * std::sqrt (A) * al;
        if (grave)
            return normaliza (A * ((A + 1) - (A - 1) * cw + ra), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - ra),
                              (A + 1) + (A - 1) * cw + ra, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - ra);
        return normaliza (A * ((A + 1) + (A - 1) * cw + ra), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - ra),
                          (A + 1) - (A - 1) * cw + ra, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - ra);
    };
    r[1] = prateleira (s.lowHz, s.lowDb, true);
    r[3] = prateleira (s.highHz, s.highDb, false);
    if (std::abs (s.midDb) >= 1.0e-4)
    {
        const double A = std::pow (10.0, s.midDb / 40.0), w = pi2 * juce::jmin ((double) s.midHz, nyq) / sr, cw = std::cos (w);
        const double al = std::sin (w) / (2.0 * juce::jmax (0.1, (double) s.midQ));
        r[2] = normaliza (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
    }
    if (std::abs (s.mid2Db) >= 1.0e-4)
    {
        const double A = std::pow (10.0, s.mid2Db / 40.0), w = pi2 * juce::jmin ((double) s.mid2Hz, nyq) / sr, cw = std::cos (w);
        const double al = std::sin (w) / (2.0 * juce::jmax (0.1, (double) s.mid2Q));
        r[5] = normaliza (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
    }
    return r;
}

double ParametricEq::responseDb (double sampleRate, const Settings& s, double hz)
{
    const auto cs = design (sampleRate, s);
    const std::complex<double> z1 = std::polar (1.0, -juce::MathConstants<double>::twoPi * hz / sampleRate), z2 = z1 * z1;
    double g = 1.0;
    for (const auto& k : cs)
        g *= std::abs ((k.b0 + k.b1 * z1 + k.b2 * z2) / (1.0 + k.a1 * z1 + k.a2 * z2));
    if (s.inclinaDb != 0.0f)
    {
        const double gt = std::tan (juce::MathConstants<double>::pi * eixoInclina / sampleRate);
        const auto baixo = (gt / (1.0 + gt)) * (1.0 + z1) / (1.0 - (1.0 - gt) / (1.0 + gt) * z1);
        g *= std::abs (baixo * std::pow (10.0, -s.inclinaDb / 20.0) + (1.0 - baixo) * std::pow (10.0, s.inclinaDb / 20.0));
    }
    return juce::Decibels::gainToDecibels (g, -200.0) + s.nivelDb;
}

float ParametricEq::Ouvido::decide (float dt)
{
    // Quanto a zona está acima da média dos últimos 6 s (em dB; as pausas não contam): de 2 a 8 dB, o sino abre de nada a tudo.
    const float agoraDb = 10.0f * std::log10 (forca + 1.0e-12f);
    if (agoraDb > -70.0f && (conta <= 0.0f || agoraDb > mediaDb - 24.0f))
    {
        conta = juce::jmin (6.0f, conta + dt);
        mediaDb += juce::jmin (1.0f, dt / conta) * (agoraDb - mediaDb);
    }
    const float t = juce::jlimit (0.0f, 1.0f, (agoraDb - mediaDb - 2.0f) / 6.0f);
    return abre = agoraDb > -70.0f ? t * t * (3.0f - 2.0f * t) : 0.0f;
}

void ParametricEq::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    for (auto& v : now)
        v.reset (sampleRate, 0.05);
    ganhoBaixo.reset (sampleRate, 0.05);
    ganhoAlto.reset (sampleRate, 0.05);
    const float gt = std::tan (juce::MathConstants<float>::pi * eixoInclina / (float) sampleRate);
    inclinaG = gt / (1.0f + gt);
    sobeOuvido = 1.0f - (float) std::exp (-1.0 / (0.006 * sampleRate));
    desceOuvido = 1.0f - (float) std::exp (-1.0 / (0.09 * sampleRate));
    primeiro = true;
    reset();
}

void ParametricEq::reset()
{
    for (auto& zz : z)
        zz.fill (0.0f);
    ouvidos = {};
    for (auto& v : atua)
        v = 0.0f;
    inclinaZ = 0.0f;
}

// As mesmas respostas do design (as do "Audio EQ Cookbook"), na forma TPT. O passa-alto e o passa-baixo
// desligados (0) ficam com os pesos (1, 0, 0): a saída é a entrada, e o estado continua a acompanhar o som.
std::array<std::array<float, 5>, ParametricEq::numFilters> ParametricEq::desenhaTpt (double sr, const Settings& s, float hpLigado, float lpLigado)
{
    std::array<std::array<float, 5>, numFilters> r {};
    const double nyq = sr * 0.45, q = s.corte24 > 0.0f ? 1.0 / (1.0 / 0.7071 + s.corte24 * (kCorte1 - 1.0 / 0.7071)) : 0.7071;
    auto tg = [&] (double hz) { return std::tan (juce::MathConstants<double>::pi * juce::jmin (hz, nyq) / sr); };
    auto poe = [&] (int f, double g, double k, double m0, double m1, double m2)
    {
        r[(size_t) f] = { (float) g, (float) k, (float) m0, (float) m1, (float) m2 };
    };
    poe (0, tg (juce::jmax (hpOff, s.hpHz)), 1.0 / q, 1.0, -hpLigado / q, -hpLigado);
    poe (4, tg (juce::jmin (lpOff, s.lpHz)), 1.0 / q, 1.0 - lpLigado, 0.0, lpLigado);
    const double h2 = hpLigado * s.corte24, l2 = lpLigado * s.corte24;
    poe (6, r[0][0], kCorte2, 1.0, -h2 * kCorte2, -h2);
    poe (7, r[4][0], kCorte2, 1.0 - l2, 0.0, l2);
    const double ab = std::pow (10.0, s.lowDb / 40.0), am = std::pow (10.0, s.midDb / 40.0), aa = std::pow (10.0, s.highDb / 40.0);
    const double raiz = std::sqrt (2.0), qm = juce::jmax (0.1, (double) s.midQ);
    poe (1, tg (s.lowHz) / std::sqrt (ab), raiz, 1.0, raiz * (ab - 1.0), ab * ab - 1.0);
    poe (2, tg (s.midHz), 1.0 / (qm * am), 1.0, (am * am - 1.0) / (qm * am), 0.0);
    poe (3, tg (s.highHz) * std::sqrt (aa), raiz, aa * aa, raiz * (1.0 - aa) * aa, 1.0 - aa * aa);
    const double am2 = std::pow (10.0, s.mid2Db / 40.0), qm2 = juce::jmax (0.1, (double) s.mid2Q);
    poe (5, tg (s.mid2Hz), 1.0 / (qm2 * am2), 1.0, (am2 * am2 - 1.0) / (qm2 * am2), 0.0);
    return r;
}

void ParametricEq::contas()
{
    for (size_t f = 0; f < (size_t) numFilters; ++f)
    {
        const float g = c[f][0], a1 = 1.0f / (1.0f + g * (g + c[f][1]));
        a[f] = { a1, g * a1, g * g * a1 };
    }
}

void ParametricEq::apply (const Settings& s, float hpLigado, float lpLigado)
{
    c = desenhaTpt (rate, s, hpLigado, lpLigado);
    contas();
}

void ParametricEq::process (float* d, int n, bool on, const Settings& s)
{
    bypass.setOn (on);
    if (! bypass.isActive())
    {
        primeiro = true;   // ao voltar, os botões começam onde estiverem (sem rampa desde valores velhos)
        return;
    }
    const float hpLiga = s.hpHz > hpOff + 0.01f ? 1.0f : 0.0f, lpLiga = s.lpHz < lpOff - 1.0f && s.lpHz < 0.45 * rate ? 1.0f : 0.0f;
    const float alvo[17] = { s.hpHz, s.lowHz, s.lowDb, s.midHz, s.midDb, s.midQ, s.highHz, s.highDb, s.lpHz, hpLiga, lpLiga, s.mid2Hz, s.mid2Db, s.mid2Q, s.corte24, s.midDin, s.mid2Din };
    bool mexe = primeiro;
    for (size_t k = 0; k < now.size(); ++k)
    {
        if (primeiro)
            now[k].setCurrentAndTargetValue (alvo[k]);
        else
            now[k].setTargetValue (alvo[k]);
        mexe = mexe || now[k].isSmoothing();
    }
    // (v1.23) A inclinação e o nível: dois ganhos, dos lados dos graves e dos agudos.
    const float gb = juce::Decibels::decibelsToGain (s.nivelDb - s.inclinaDb), ga = juce::Decibels::decibelsToGain (s.nivelDb + s.inclinaDb);
    if (primeiro)
    {
        ganhoBaixo.setCurrentAndTargetValue (gb);
        ganhoAlto.setCurrentAndTargetValue (ga);
    }
    ganhoBaixo.setTargetValue (gb);
    ganhoAlto.setTargetValue (ga);
    const bool inclina = ganhoBaixo.isSmoothing() || ganhoAlto.isSmoothing() || gb != 1.0f || ga != 1.0f;
    const bool dinamico = s.midDin > 0.0f || s.mid2Din > 0.0f || now[15].isSmoothing() || now[16].isSmoothing();
    mexe = mexe || dinamico;
    if (primeiro)
    {
        apply (s, hpLiga, lpLiga);
        reset();
        faltaC = 0;
        primeiro = false;
    }

    for (int i = 0; i < n; ++i)
    {
        if (mexe && (i & 15) == 0)
        {
            Settings v;
            float hpAgora = 0.0f, lpAgora = 0.0f;
            float* campos[17] = { &v.hpHz, &v.lowHz, &v.lowDb, &v.midHz, &v.midDb, &v.midQ, &v.highHz, &v.highDb, &v.lpHz, &hpAgora, &lpAgora,
                                  &v.mid2Hz, &v.mid2Db, &v.mid2Q, &v.corte24, &v.midDin, &v.mid2Din };
            const int passo = juce::jmin (16, n - i);
            for (size_t k = 0; k < now.size(); ++k)
                *campos[k] = now[k].skip (passo);
            if (dinamico)
            {
                // Os sinos que esperam pela guitarra: abrem com o que o ouvido de cada um diz.
                const float pares[2][3] { { v.midHz, v.midQ, v.midDin }, { v.mid2Hz, v.mid2Q, v.mid2Din } };
                for (size_t o = 0; o < 2; ++o)
                {
                    ouvidos[o].poe (std::tan (juce::MathConstants<float>::pi * juce::jmin (pares[o][0], 0.45f * (float) rate) / (float) rate), juce::jmax (0.7f, pares[o][1]));
                    const float abre = ouvidos[o].decide ((float) passo / (float) rate);
                    (o == 0 ? v.midDb : v.mid2Db) *= 1.0f - pares[o][2] + pares[o][2] * abre;
                    atua[o].store (abre, std::memory_order_relaxed);
                }
            }
            alvoC = desenhaTpt (rate, v, hpAgora, lpAgora);
            for (size_t f = 0; f < (size_t) numFilters; ++f)
                for (size_t j = 0; j < 5; ++j)
                    deltaC[f][j] = (alvoC[f][j] - c[f][j]) / (float) passo;
            faltaC = passo;
        }
        if (faltaC > 0)
        {
            if (--faltaC == 0)
                c = alvoC;
            else
                for (size_t f = 0; f < (size_t) numFilters; ++f)
                    for (size_t j = 0; j < 5; ++j)
                        c[f][j] += deltaC[f][j];
            contas();
        }
        const float x = d[i];
        float y = x;
        if (dinamico)
            for (auto& o : ouvidos)
                o.ouve (x, sobeOuvido, desceOuvido);
        for (int f = 0; f < numFilters; ++f)
        {
            const auto& k = c[(size_t) f];
            const auto& q = a[(size_t) f];
            auto& zz = z[(size_t) f];
            const float v3 = y - zz[1], v1 = q[0] * zz[0] + q[1] * v3, v2 = zz[1] + q[1] * zz[0] + q[2] * v3;
            zz[0] = 2.0f * v1 - zz[0];
            zz[1] = 2.0f * v2 - zz[1];
            y = k[2] * y + k[3] * v1 + k[4] * v2;
        }
        {
            const float v = (y - inclinaZ) * inclinaG, baixo = v + inclinaZ;
            inclinaZ = baixo + v;
            if (inclina)
                y = ganhoBaixo.getNextValue() * baixo + ganhoAlto.getNextValue() * (y - baixo);
        }
        d[i] = x + bypass.next() * (y - x);
    }
}
}

// --- v0.34: Flanger, Auto-wah, Pitch e Slicer ---

namespace fx
{
// Flanger

float Flanger::delayAt (float delayMs, float depth, double phase)
{
    const float lfo = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * phase));
    return juce::jmin (maxDelayMs, delayMs * std::exp2 (sweepOctaves * depth * lfo));
}

float Flanger::Linha::read (float atraso) const
{
    // Hermite de 4 pontos (Catmull-Rom) entre as amostras com atraso i e i + 1. O atraso é de
    // pelo menos 2 amostras: o ponto mais novo (i - 1) já foi escrito.
    const int i = (int) atraso;
    const float f = atraso - (float) i;
    auto s = [this] (int k) { return buf[(size_t) ((pos - k) & mask)]; };
    const float x0 = s (i - 1), x1 = s (i), x2 = s (i + 1), x3 = s (i + 2);
    const float c1 = 0.5f * (x2 - x0);
    const float c2 = x0 - 2.5f * x1 + 2.0f * x2 - 0.5f * x3;
    const float c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
    return ((c3 * f + c2) * f + c1) * f + x1;
}

void Flanger::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    for (auto* v : { &rateNow, &depthNow, &fbNow, &delayNow, &mixNow })
        v->reset (sampleRate, 0.05);
    rateNow.setCurrentAndTargetValue (0.3f);
    depthNow.setCurrentAndTargetValue (0.7f);
    fbNow.setCurrentAndTargetValue (0.5f);
    delayNow.setCurrentAndTargetValue (1.0f);
    mixNow.setCurrentAndTargetValue (0.5f);
    int tamanho = 1;
    while (tamanho < (int) (sampleRate * maxDelayMs * 0.001) + 8)
        tamanho <<= 1;
    for (auto& l : linhas)
    {
        l.buf.assign ((size_t) tamanho, 0.0f);
        l.mask = tamanho - 1;
    }
    reset();
}

void Flanger::reset()
{
    for (auto& l : linhas)
    {
        std::fill (l.buf.begin(), l.buf.end(), 0.0f);
        l.pos = 0;
    }
    phase = 0.0;
}

void Flanger::process (float* mid, float* side, int n, bool on, bool estereo, float rateHz, float depth,
                       float feedback, float delayMs, float mix)
{
    // Ligar: as linhas recomeçam limpas (nada de som de quando esteve ligado) e enchem-se com o
    // som de agora antes de a rampa começar (senão a rampa apanhava o degrau de quando a linha
    // passa de vazia a cheia: um estalo).
    if (! on)
        enche = -1;
    else if (! bypass.isActive() && enche < 0)
    {
        reset();
        enche = (int) (rate * maxDelayMs * 0.001) + 4;
    }
    bypass.setOn (on && enche <= 0);
    if (! bypass.isActive() && enche <= 0)
        return;
    rateNow.setTargetValue (juce::jlimit (0.02f, 10.0f, rateHz));
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, depth));
    fbNow.setTargetValue (juce::jlimit (-0.95f, 0.95f, feedback));
    delayNow.setTargetValue (juce::jlimit (0.1f, maxDelayMs, delayMs));
    mixNow.setTargetValue (juce::jlimit (0.0f, 1.0f, mix));
    const bool doisLados = estereo && side != nullptr;
    const float msParaAmostras = (float) rate * 0.001f;
    for (int i = 0; i < n; ++i)
    {
        const float r = rateNow.getNextValue(), prof = depthNow.getNextValue(), fb = fbNow.getNextValue();
        const float atrasoMs = delayNow.getNextValue(), mx = mixNow.getNextValue();
        phase += (double) r / rate;
        if (phase >= 1.0)
            phase -= 1.0;
        const float molhado = std::sqrt (1.0f - fb * fb), g = mixGain (mx), b = bypass.next();
        float saida[2];
        const float m = mid[i], s = doisLados ? side[i] : 0.0f;
        for (int c = 0; c < (doisLados ? 2 : 1); ++c)
        {
            const float x = doisLados ? (c == 0 ? m + s : m - s) : m;
            const float atraso = juce::jmax (2.0f, delayAt (atrasoMs, prof, phase + 0.25 * c) * msParaAmostras);
            auto& l = linhas[(size_t) c];
            const float y = l.read (atraso);
            l.write (x + fb * y);
            const float wet = g * ((1.0f - mx) * x + mx * molhado * y);
            saida[c] = x + b * (wet - x);
        }
        if (doisLados)
        {
            mid[i] = 0.5f * (saida[0] + saida[1]);
            side[i] = 0.5f * (saida[0] - saida[1]);
        }
        else
            mid[i] = saida[0];
    }
    if (enche > 0)
        enche = juce::jmax (0, enche - n);
    for (auto& l : linhas)   // denormais na realimentação
        for (int k = 1; k <= 4; ++k)
            juce::dsp::util::snapToZero (l.buf[(size_t) ((l.pos - k) & l.mask)]);
}

// Auto-wah

float AutoWah::abertura (float envolvente, float sensibilidade)
{
    // De 1/4 a 4 vezes (v1.08; de 1/10 a 10 quando o botão também tinha de compensar a guitarra: acima do meio, o filtro ficava aberto).
    const float k = 20.0f * std::pow (4.0f, (juce::jlimit (0.0f, 10.0f, sensibilidade) - 5.0f) / 5.0f);
    return 1.0f - std::exp (-k * juce::jmax (0.0f, envolvente));
}

float AutoWah::frequencia (float a, float baseHz, float alcance, bool desce)
{
    return baseHz * std::exp2 (alcance * (desce ? 1.0f - a : a));
}

float AutoWah::ganhoDoTipo (int tipo, float q)
{
    // O passa-banda com ganho 1 no pico deixa passar uma banda de largura ~f/Q: mais estreito,
    // menos som. O passa-baixo perde os agudos mas ganha na ressonância. Medidos com a guitarra
    // sintética, a meio do curso (ver os testes "auto-wah").
    // (v1.23) O passa-alto tira os graves, onde está quase todo o som da guitarra: sobe mais. Os formantes já trazem o ganho do Q.
    if (tipo == passaAlto)
        return 3.3f / (1.0f + 0.5f * q);
    if (tipo == vogal)
        return 0.87f * std::sqrt (3.0f + q);
    return tipo == passaBanda ? 2.15f * std::sqrt (q) : 1.0f / (1.0f + 0.06f * q);
}

float AutoWah::formante (int qual, float ab)
{
    const float p = juce::jlimit (0.0f, 1.0f, ab) * (float) (numVogais - 1);
    const int v = juce::jmin (numVogais - 2, (int) p);
    const float de = formantes[v][qual], para = formantes[v + 1][qual];
    return de * std::pow (para / de, p - (float) v);
}

void AutoWah::prepare (double sampleRate)
{
    igual.prepare (sampleRate, 0.0f, 0.12f, 9.0f);
    lfoMix.reset (sampleRate, 0.05);
    rate = sampleRate;
    bypass.prepare (sampleRate);
    for (auto& p : pesoTipo)
        p.reset (sampleRate, 0.03);
    misturaNow.reset (sampleRate, 0.05);
    corNow.reset (sampleRate, 0.05);
    nivelNow.reset (sampleRate, 0.05);
    qNow.reset (sampleRate, 0.05);
    baseNow.reset (sampleRate, 0.03);
    guitarra.assign ((size_t) guitarraMax, 0.0f);
    guitarraHa = 0;
    forca = forcaReferencia;
    aprendido = 0;
    ganhoAntes = 1.0f;
    envGuitarra = envAqui = mediaGuitarra = 0.0f;
    aAcertar = 0;
    ouviu = false;
    reset();
}

void VolumeIgual::prepare (double sampleRate, float seguraS, float ganhoS, float maximoDb, float energiaS)
{
    const float rate = (float) sampleRate;
    cHp = std::exp (-juce::MathConstants<float>::twoPi * 100.0f / rate);
    cAlto = std::exp (-juce::MathConstants<float>::twoPi * 1500.0f / rate);
    kEnergia = 1.0f - std::exp (-1.0f / (energiaS * rate));
    kGanho = 1.0f - std::exp (-1.0f / (ganhoS * rate));
    kSegura = seguraS > 0.0f ? std::exp (-2.0f / (seguraS * rate)) : 0.0f;
    maximo = juce::Decibels::decibelsToGain (maximoDb);
    reset();
}

void AutoWah::reset()
{
    env = luz = luzPico = luzMix = 0.0f;
    lados = {};
    haLado = false;
    gV[0] = gV[1] = gVPasso[0] = gVPasso[1] = 0.0f;
    fase = 0.0;
    igual.reset();
    g = gPasso = kPasso = 0.0f;
    k = 0.25f;
    for (int t = 0; t < numTipos; ++t)
        pesoTipo[(size_t) t].setCurrentAndTargetValue (t == tipoAgora ? 1.0f : 0.0f);
}

// A envolvente com que se comparam a entrada da fila e a do pedal (8 ms a subir, 150 a descer). Devolve a média do bloco.
static float envolventeMedia (const float* d, int n, float& env, double rate)
{
    const float sobe = 1.0f - std::exp (-1.0f / (0.008f * (float) rate)), desce = 1.0f - std::exp (-1.0f / (0.15f * (float) rate));
    float soma = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float ax = std::abs (d[i]);
        env += (ax > env ? sobe : desce) * (ax - env);
        soma += env;
    }
    return soma / (float) juce::jmax (1, n);
}

void AutoWah::ouveGuitarra (const float* d, int n)
{
    ouviu = true;
    // (v1.16) Fica guardada para o process() deste bloco (no loop, o filtro segue-a). Um bloco maior do que cabe não se guarda.
    guitarraHa = n <= (int) guitarra.size() ? n : 0;
    if (guitarraHa > 0)
        std::copy (d, d + n, guitarra.begin());
    mediaGuitarra = envolventeMedia (d, n, envGuitarra, rate);
    if (mediaGuitarra < juce::jmax (0.004f, 0.12f * forca))
        return;   // silêncio
    const float t = (float) n / (float) rate * (aprendido < (int) (4.0 * rate) ? 6.0f : 1.0f);
    if (mediaGuitarra > forca)
        forca += (1.0f - std::exp (-t / 0.6f)) * (mediaGuitarra - forca);
    else
        forca *= std::pow (10.0f, -0.5f / 20.0f * t);
    forca = juce::jlimit (forcaReferencia / 8.0f, forcaReferencia * 8.0f, forca);
    aprendido = juce::jmin ((int) (4.0 * rate), aprendido + n);
}

void AutoWah::process (float* d, float* side, int n, bool on, const Ajustes& a)
{
    const bool estava = bypass.isActive();
    bypass.setOn (on);
    if (! bypass.isActive())
    {
        ouviu = false;
        guitarraHa = 0;
        return;
    }
    if (! ouviu)
        ouveGuitarra (d, n);
    ouviu = false;
    // (v1.16) No loop: a envolvente vem da guitarra à entrada da fila, não do som que chega do amp.
    const float* chave = a.pelaGuitarra && guitarraHa == n ? guitarra.data() : nullptr;
    guitarraHa = 0;
    if (! estava)
    {
        envAqui = envGuitarra * ganhoAntes;
        aAcertar = (int) (0.15 * rate);   // a ligar, o ganho dos pedais de antes acerta-se logo
    }
    if (const float aqui = envolventeMedia (d, n, envAqui, rate); mediaGuitarra > juce::jmax (0.004f, 0.12f * forca) && aqui > 1.0e-5f)
    {
        const float tempo = aAcertar > 0 ? 0.03f : 0.2f;
        aAcertar = juce::jmax (0, aAcertar - n);
        ganhoAntes *= std::pow (juce::jlimit (0.03f, 60.0f, aqui / mediaGuitarra) / ganhoAntes, 1.0f - std::exp (-(float) n / (tempo * (float) rate)));
    }
    const float escala = forcaReferencia / (forca * (chave != nullptr ? 1.0f : ganhoAntes));
    const float q = juce::jlimit (0.5f, 12.0f, a.q);
    const float baseHz = juce::jlimit (50.0f, 4000.0f, a.baseHz), alcance = juce::jlimit (0.0f, 5.0f, a.alcance);
    const float limite = (float) rate * 0.45f;
    auto gPara = [this, limite] (float hz) { return std::tan (juce::MathConstants<float>::pi * juce::jmin (hz, limite) / (float) rate); };
    const int tipo = juce::jlimit (0, numTipos - 1, a.tipo);
    if (! estava)
    {
        // A ligar: o filtro começa no ponto de repouso, sem deslizar de onde estava.
        tipoAgora = tipo;
        reset();
        misturaNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, a.mistura));
        corNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, a.cor));
        luzMix = a.controlo == fotocelula ? 1.0f : 0.0f;
        estavelMix = a.estavel ? 1.0f : 0.0f;
        hzAgora = frequencia (0.0f, baseHz, alcance, a.desce);
        g = gPara (hzAgora);
        k = 1.0f / q;
        qNow.setCurrentAndTargetValue (q);
        baseNow.setCurrentAndTargetValue (baseHz);
        nivelNow.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((juce::jlimit (0.0f, 10.0f, a.nivel) - 5.0f) * 2.4f));
        lfoMix.setCurrentAndTargetValue (a.controlo == lfo ? 1.0f : 0.0f);
    }
    lfoMix.setTargetValue (a.controlo == lfo ? 1.0f : 0.0f);
    const double passoFase = juce::jlimit (0.02, 20.0, (double) a.lfoHz) / rate;
    if (tipo == vogal && pesoTipo[vogal].getCurrentValue() <= 0.0f)
        for (auto& l : lados)   // os formantes estavam parados com restos de outra vez
            l.v1[0] = l.v1[1] = l.v2[0] = l.v2[1] = 0.0f;
    tipoAgora = tipo;
    for (int t = 0; t < numTipos; ++t)
        pesoTipo[(size_t) t].setTargetValue (t == tipo ? 1.0f : 0.0f);
    misturaNow.setTargetValue (juce::jlimit (0.0f, 1.0f, a.mistura));
    corNow.setTargetValue (juce::jlimit (0.0f, 1.0f, a.cor));
    // A Cor dobra os estados do filtro à medida da força com que se toca (a mesma com qualquer guitarra e com qualquer pedal antes).
    const float forcaCor = 2.2f * forcaReferencia / (forca * ganhoAntes);
    // A fotorresistência: a fechar vai como 1 / (1 + t), do que lá estava: depressa e depois devagar.
    const float passoLuz = 8.0f / (3.0f * juce::jlimit (5.0f, 3000.0f, a.libertacaoMs) * 0.001f * (float) rate);
    haLado = side != nullptr && (haLado || temLado (side, n));
    nivelNow.setTargetValue (juce::Decibels::decibelsToGain ((juce::jlimit (0.0f, 10.0f, a.nivel) - 5.0f) * 2.4f));
    const float sobe = 1.0f - std::exp (-1.0f / (juce::jlimit (0.5f, 200.0f, a.ataqueMs) * 0.001f * (float) rate));
    const float desceCoef = 1.0f - std::exp (-1.0f / (juce::jlimit (5.0f, 3000.0f, a.libertacaoMs) * 0.001f * (float) rate));
    qNow.setTargetValue (q);   // (v1.03) o Q desliza, com o ganho que o acompanha, e a frequência também
    baseNow.setTargetValue (baseHz);
    const float passoEstavel = 1.0f / (0.05f * (float) rate);   // (o Volume estável entra e sai em 50 ms)
    const bool comEstavel = a.estavel || estavelMix > 0.0f;
    float qAgora = qNow.getCurrentValue(), gBP = ganhoDoTipo (passaBanda, qAgora), gLP = ganhoDoTipo (passaBaixo, qAgora),
          gHP = ganhoDoTipo (passaAlto, qAgora), gVo = ganhoDoTipo (vogal, qAgora);
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        const float ax = std::abs (chave != nullptr ? chave[i] : x);
        env += (ax > env ? sobe : desceCoef) * (ax - env);
        const float lm = lfoMix.getNextValue();
        if (lm > 0.0f)
        {
            fase += passoFase;
            if (fase >= 1.0)
                fase -= 1.0;
        }
        if ((i & 7) == 0)
        {
            // Os coeficientes de agora até daqui a 8 amostras, a direito.
            float ab = abertura (env * escala, a.sensibilidade);
            if (ab >= luz)
                luz = luzPico = ab;
            else
                luz = juce::jmax (ab, luz - passoLuz * luz * luz / juce::jmax (1.0e-3f, luzPico));
            const float querLuz = a.controlo == fotocelula ? 1.0f : 0.0f;
            luzMix = juce::jlimit (juce::jmin (luzMix, querLuz), juce::jmax (luzMix, querLuz), luzMix + (querLuz > luzMix ? 8.0f : -8.0f) / (0.05f * (float) rate));
            if (luzMix > 0.0f)
                ab += luzMix * (luz - ab);
            if (lm > 0.0f)
                ab += lm * (0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * fase) - ab);
            aberturaAgora = ab;
            hzAgora = frequencia (ab, baseNow.isSmoothing() ? baseNow.skip (8) : baseHz, alcance, a.desce);
            gPasso = (gPara (hzAgora) - g) * 0.125f;
            kPasso = (1.0f / (qNow.isSmoothing() ? qNow.getCurrentValue() : q) - k) * 0.125f;
            if (pesoTipo[vogal].isSmoothing() || tipo == vogal)
            {
                // A Frequência base leva as vogais todas para cima ou para baixo (a voz mais aguda ou mais grave); o Alcance, até que vogal chega.
                const float percorre = ab * juce::jmin (1.0f, alcance * 0.4f), voz = std::sqrt (juce::jlimit (0.4f, 2.5f, baseHz / 350.0f));
                for (int f = 0; f < 2; ++f)
                {
                    const float quer = gPara (voz * formante (f, a.desce ? 1.0f - percorre : percorre));
                    if (gV[f] <= 0.0f)
                        gV[f] = quer;
                    gVPasso[f] = (quer - gV[f]) * 0.125f;
                }
            }
            else
                gV[0] = gV[1] = gVPasso[0] = gVPasso[1] = 0.0f;
        }
        if (qNow.isSmoothing())
        {
            qAgora = qNow.getNextValue();
            gBP = ganhoDoTipo (passaBanda, qAgora);
            gLP = ganhoDoTipo (passaBaixo, qAgora);
            gHP = ganhoDoTipo (passaAlto, qAgora);
            gVo = ganhoDoTipo (vogal, qAgora);
        }
        g += gPasso;
        k += kPasso;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        gV[0] += gVPasso[0];
        gV[1] += gVPasso[1];
        const float pBP = pesoTipo[passaBanda].getNextValue(), pLP = pesoTipo[passaBaixo].getNextValue(), pHP = pesoTipo[passaAlto].getNextValue(),
                    pVo = pesoTipo[vogal].getNextValue();
        const float mist = misturaNow.getNextValue(), co = corNow.getNextValue(), nivel = nivelNow.getNextValue(), b = bypass.next();
        // (o corte tira volume à ressonância: devolve-se)
        const float kV = 1.0f / (3.0f + qAgora), sobeCor = 1.0f + 0.2f * co;
        float ganhoEstavel = 1.0f;
        if (comEstavel)
        {
            estavelMix = a.estavel ? juce::jmin (1.0f, estavelMix + passoEstavel) : juce::jmax (0.0f, estavelMix - passoEstavel);
            ganhoEstavel = igual.ganho();
        }
        for (int c = 0; c < (haLado ? 2 : 1); ++c)
        {
            auto& l = lados[(size_t) c];
            float& s = c == 0 ? d[i] : side[i];
            const float xc = s;
            const float v3 = xc - l.ic2, v1 = a1 * l.ic1 + a2 * v3, v2 = l.ic2 + a2 * l.ic1 + a3 * v3;
            l.ic1 = 2.0f * v1 - l.ic1;
            l.ic2 = 2.0f * v2 - l.ic2;
            if (co > 0.0f)
                l.ic1 = dobraBranda (l.ic1, co, forcaCor);
            float wet = pBP * gBP * k * v1 + pLP * gLP * v2;
            if (pHP > 0.0f)
                wet += pHP * gHP * (xc - k * v1 - v2);
            if (pVo > 0.0f)
                for (int f = 0; f < 2; ++f)
                {
                    const float g1 = gV[f], h1 = 1.0f / (1.0f + g1 * (g1 + kV)), h2 = g1 * h1, h3 = g1 * h2;
                    const float u3 = xc - l.v2[f], u1 = h1 * l.v1[f] + h2 * u3, u2 = l.v2[f] + h2 * l.v1[f] + h3 * u3;
                    l.v1[f] = 2.0f * u1 - l.v1[f];
                    l.v2[f] = 2.0f * u2 - l.v2[f];
                    if (co > 0.0f)
                        l.v1[f] = dobraBranda (l.v1[f], co, 0.5f * forcaCor);   // (os formantes ressoam mais)
                    wet += pVo * gVo * (f == 0 ? 1.0f : 1.4f) * kV * u1;
                }
            if (co > 0.0f)
                wet *= sobeCor;
            const float semNivel = wet;
            wet *= nivel;
            if (mist < 1.0f)
                wet = xc + mist * (wet - xc);
            if (comEstavel)
            {
                const float tudo = mist < 1.0f ? xc + mist * (semNivel - xc) : semNivel;
                if (c == 0)
                    igual.ouve (xc, tudo);
                wet += estavelMix * (ganhoEstavel * nivel * tudo - wet);
            }
            s = xc + b * (wet - xc);
        }
    }
    float resto = 0.0f;
    for (auto& l : lados)
        for (float* v : { &l.ic1, &l.ic2, &l.v1[0], &l.v1[1], &l.v2[0], &l.v2[1] })
        {
            juce::dsp::util::snapToZero (*v);
            if (&l == &lados[1])
                resto = juce::jmax (resto, std::abs (*v));
        }
    haLado = haLado && resto > 1.0e-7f;
}

// Pitch

void PitchShifter::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    motor.prepare (sampleRate, 2.0);
    motor2.prepare (sampleRate, 2.0, true);
    peso2.reset (sampleRate, 0.03);
    peso2.setCurrentAndTargetValue (0.0f);
    mixNow.reset (sampleRate, 0.05);
    mixNow.setCurrentAndTargetValue (0.5f);
    razaoAgora = 2.0;
    poeFiltro (razaoAgora, true);
    reset();
}

void PitchShifter::reset()
{
    motor.reset();
    lp1.reset();
    lp2.reset();
    motor2.reset();
    lp3.reset();
    lp4.reset();
    motor2Corre = false;
    enche2 = -1;
    peso2.setCurrentAndTargetValue (0.0f);
}

void PitchShifter::poeFiltroDe (BiquadSuave& lp1, BiquadSuave& lp2, double r, bool logo)
{
    // Butterworth de 4.ª ordem (dois andares, Q 0,54 e 1,31) abaixo do Nyquist da leitura.
    const double corte = juce::jmin (0.42 * rate / juce::jmax (1.0, r), 0.45 * rate);
    const auto a = BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (rate, (float) corte, 0.5412f));
    const auto b = BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass (rate, (float) corte, 1.3066f));
    if (logo)
    {
        lp1.poe (a);
        lp2.poe (b);
    }
    else
    {
        lp1.vaiPara (a, 256);
        lp2.vaiPara (b, 256);
    }
}

void PitchShifter::process (float* d, int n, bool on, float semitons, float cents, float mix)
{
    const double r = razao (juce::jlimit (-24.0f, 24.0f, std::round (semitons)), juce::jlimit (-50.0f, 50.0f, cents));
    // Ligar: a razão primeiro (o reset do motor dá a folga para o lado certo), depois limpo; a
    // rampa só começa quando a leitura já tem som (30 ms), como no Flanger.
    if (! on)
        enche = -1;
    else if (! bypass.isActive() && enche < 0)
    {
        razaoAgora = r;
        motor.setRatio (r);
        poeFiltro (r, true);
        reset();
        mixNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, mix));
        enche = (int) (0.03 * rate);
    }
    bypass.setOn (on && enche <= 0);
    if (! bypass.isActive() && enche <= 0)
        return;
    if (r != razaoAgora)
    {
        razaoAgora = r;
        motor.setRatio (r);
        poeFiltro (r, false);
    }
    mixNow.setTargetValue (juce::jlimit (0.0f, 1.0f, mix));
    // A 2.ª voz: arranca limpa (30 ms a encher) e só então entra, em rampa; ao sair, a rampa desce antes de parar.
    const double r2 = razao (juce::jlimit (-24.0f, 24.0f, std::round (semi2)), juce::jlimit (-50.0f, 50.0f, cents));
    if (! v2Pedida)
        enche2 = -1;
    else if (! motor2Corre && enche2 < 0)
    {
        razao2 = r2;
        motor2.setRatio (r2);
        poeFiltroDe (lp3, lp4, r2, true);
        motor2.reset();
        lp3.reset();
        lp4.reset();
        peso2.setCurrentAndTargetValue (0.0f);
        enche2 = (int) (0.03 * rate);
    }
    peso2.setTargetValue (v2Pedida && enche2 <= 0 ? 1.0f : 0.0f);
    motor2Corre = enche2 > 0 || v2Pedida || peso2.isSmoothing() || peso2.getCurrentValue() > 0.0f;
    if (motor2Corre && r2 != razao2)
    {
        razao2 = r2;
        motor2.setRatio (r2);
        poeFiltroDe (lp3, lp4, r2, false);
    }
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        float voz = motor.process (lp2.process (lp1.process (x)));
        if (motor2Corre)
        {
            const float v2 = motor2.process (lp4.process (lp3.process (x)));
            const float w = peso2.getNextValue();
            voz = (1.0f - w * 0.2928932f) * voz + w * 0.70710678f * v2;
        }
        const float m = mixNow.getNextValue();
        const float wet = mixGain (m) * ((1.0f - m) * x + m * voz);
        d[i] = x + bypass.next() * (wet - x);
    }
    lp1.fimDoBloco();
    lp2.fimDoBloco();
    if (motor2Corre)
    {
        lp3.fimDoBloco();
        lp4.fimDoBloco();
        if (enche2 > 0)
            enche2 = juce::jmax (0, enche2 - n);
    }
    if (enche > 0)
        enche = juce::jmax (0, enche - n);
}

// Slicer

const char* Slicer::padrao (int p)
{
    static const char* lista[numPadroes] = {
        "x.x.x.x.x.x.x.x.",   // Alternado
        "x.xxx.xxx.xxx.xx",   // Galope (x.xx)
        "x..x..x...x.x...",   // Clave (3-2)
        "x.x.xx.x.x.xx.x.",   // Sincopado
        "xxx.xxx.xxx.xxx.",   // Três e pausa
        "x...x...x...x...",   // Pulsos
        "xx..xx..xx..xx..",   // Pares (v1.12, daqui para baixo)
        "x..x..x.x..x..x.",   // Tresillo
        "..x...x...x...x.",   // Contratempo
        "..xx..xx..xx..xx",   // Pares fora
        "xxxxxxx.xxxxxxx.",   // Corrida
        "x.xx..x.x..xx.x.",   // Quebrado
    };
    return lista[juce::jlimit (0, numPadroes - 1, p)];
}

float Slicer::envolvente (int forma, float dentro)
{
    // Exponencial de 1 a fundoForma ao longo do passo (ou ao contrário, no Crescendo).
    static const float k = std::log (1.0f / fundoForma);
    if (forma == decaimento)
        return std::exp (-k * dentro);
    if (forma == crescendo)
        return std::exp (-k * (1.0f - dentro));
    return 1.0f;
}

Slicer::Niveis Slicer::niveisDe (int p)
{
    const char* passos = padrao (p);
    Niveis n {};
    for (size_t i = 0; i < n.size(); ++i)
        n[i] = passos[i] == 'x' ? 1.0f : 0.0f;
    return n;
}

float Slicer::ganhoMedio (int p, float depth, int forma, float duracao)
{
    // (A Duração não sobe o volume: passos mais curtos soam mais curtos, não mais fortes. A primeira versão compensava e os cortes
    // curtos batiam no limitador de saída.)
    juce::ignoreUnused (duracao);
    return ganhoMedio (niveisDe (p), depth, forma);
}

float Slicer::ganhoMedio (const Niveis& niveis, float depth, int forma)
{
    const float d = juce::jlimit (0.0f, 1.0f, depth);
    const float fundo = 1.0f - d;
    // A potência média de um passo que soa (com a forma; no Corte, 1).
    float soando = 1.0f;
    if (forma != corte)
    {
        soando = 0.0f;
        constexpr int pontos = 64;
        for (int i = 0; i < pontos; ++i)
        {
            const float g = 1.0f - d * (1.0f - envolvente (forma, (i + 0.5f) / pontos));
            soando += g * g / pontos;
        }
    }
    float potencia = 0.0f;
    for (float nv : niveis)
    {
        const float g = 1.0f - d * (1.0f - nv);
        potencia += (nv > 0.0f ? soando * g * g : fundo * fundo) / (float) niveis.size();
    }
    // (Um pouco menos do que a potência toda: nos padrões com poucos passos, a frase de teste
    // ficava acima do direto.)
    // (v0.96: o chão e o teto desceram e subiram para as formas, que tiram mais som; o Corte nunca
    // passa de 0,25 nem chega a 2, por isso não muda.)
    // (v1.13) Metade da compensação de antes (o expoente era -0,45, quase a potência toda): desde que cada palhetada recomeça o padrão,
    // o ataque de cada nota cai sempre num passo que soa, e saía 3 a 5 dB acima do som sem o pedal (medido com uma DI). Assim o
    // ataque fica ~1,5 dB acima e a média ~1,5 dB abaixo, no padrão Alternado.
    return juce::jmin (2.0f, std::pow (juce::jmax (potencia, 0.08f), -0.225f));
}

void Slicer::prepare (double sampleRate)
{
    rate = sampleRate;
    envDesce = 1.0f - std::exp (-1.0f / (0.05f * (float) sampleRate));
    kLentoSobe = 1.0f - std::exp (-1.0f / (0.03f * (float) sampleRate));
    kLentoDesce = 1.0f - std::exp (-1.0f / (0.06f * (float) sampleRate));   // (60 ms e 1,6 vezes: na DI apanha as palhetadas todas, sem falsas)
    envLento = 0.0f;
    semPalhetada = 0;
    env = 0.0f;
    pausa = entrada = 0;
    recomeca = false;
    preso = -1.0;
    bypass.prepare (sampleRate);
    depthNow.reset (sampleRate, 0.05);
    ganhoNow.reset (sampleRate, 0.1);
    estereoNow.reset (sampleRate, 0.05);
    filtroNow.reset (sampleRate, 0.05);
    filtroNow.setCurrentAndTargetValue (0.0f);
    igual.prepare (sampleRate, 3.0f, 0.25f, 8.0f);
    ganhoNow.setCurrentAndTargetValue (1.0f);
    estereoNow.setCurrentAndTargetValue (0.0f);
    reset();
}

void Slicer::ouveGuitarra (const float* d, int n, float forca)
{
    // Calada: abaixo de 5 % da força do costume durante 0,3 s. A palhetada seguinte passa bem acima disso.
    const float baixo = juce::jlimit (0.002f, 0.03f, 0.05f * forca);
    for (int i = 0; i < n; ++i)
    {
        const float a = std::abs (d[i]);
        env = a > env ? a : env + envDesce * (a - env);
        if (env < baixo)
            pausa = juce::jmin (pausa + 1, 1 << 30);
        else if (env > 2.5f * baixo)
        {
            recomeca = recomeca || pausa > (int) (0.3 * rate);
            pausa = 0;
        }
        // (v1.12) Uma palhetada a meio da frase: o nível salta para mais de 1,6 vezes o que vinha a soar. O padrão recomeça aí, e o
        // ataque da nota ouve-se sempre (antes, uma nota tocada num passo calado ficava sem ataque).
        envLento += (env > envLento ? kLentoSobe : kLentoDesce) * (env - envLento);
        semPalhetada = juce::jmin (semPalhetada + 1, 1 << 30);
        if (env > 2.5f * baixo && env > 1.6f * envLento && semPalhetada > (int) (0.08 * rate))
        {
            recomeca = true;
            semPalhetada = 0;
        }
    }
}

double Slicer::comBalanco (double pos, double balanco)
{
    if (balanco <= 0.0)
        return pos;
    // De dois em dois passos: o primeiro alonga-se até 4/3 e o segundo encolhe o mesmo.
    const double par = 2.0 * std::floor (pos * 0.5), u = pos - par, meio = 1.0 + juce::jmin (1.0, balanco) / 3.0;
    return par + (u < meio ? u / meio : juce::jmin (1.0 + (u - meio) / (2.0 - meio), 1.999999));
}

void Slicer::process (float* mid, float* side, int n, bool on, double passoHz, int padraoN, float depth, float suavidadeMs,
                      int forma, float estereo, const Extras& extras)
{
    const double dura = juce::jlimit (0.1, 1.0, (double) extras.duracao);
    const float filtro = juce::jlimit (0.0f, 1.0f, extras.filtro);
    const bool curto = dura < 0.999;
    const bool estava = bypass.isActive();
    bypass.setOn (on);
    if (! bypass.isActive())
        return;
    forma = juce::jlimit (0, 2, forma);
    const Niveis niveis = padraoN == meu ? niveisMeu : niveisDe (padraoN);
    constexpr int total = 16;
    // (com o Filtro tira-se menos volume, e no Volume estável quem o acerta é o ouvido)
    const float ganhoDoPadrao = extras.estavel ? 1.0f : 1.0f + (ganhoMedio (niveis, depth, forma) - 1.0f) * (1.0f - filtro);
    // O volume de um passo desenhado, na escala da rampa (que passa por um cosseno).
    Niveis alvos;
    for (size_t i = 0; i < alvos.size(); ++i)
        alvos[i] = niveis[i] >= 1.0f ? 1.0f : niveis[i] <= 0.0f ? 0.0f : std::acos (1.0f - 2.0f * niveis[i]) / juce::MathConstants<float>::pi;
    // O lado de cada passo que soa: alternam, a começar na direita (os calados não mexem na panorâmica).
    std::array<float, 32> lado {};
    for (int i = 0, k = 0; i < juce::jmin (total, (int) lado.size()); ++i)
        if (niveis[(size_t) i] > 0.0f)
            lado[(size_t) i] = (k++ % 2 == 0) ? 1.0f : -1.0f;
    if (! estava)
    {
        // A ligar: o padrão começa no primeiro passo (ligar no tempo forte acerta-o com a música).
        passoPos = 0.0;
        nivel = alvos[0];
        formaNivel = envolvente (forma, 0.0f);
        pan = 0.0f;
        depthNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, depth));
        ganhoNow.setCurrentAndTargetValue (ganhoDoPadrao);
        filtroNow.setCurrentAndTargetValue (filtro);
        filtros = {};
        gFiltro = 0.0f;
        igual.reset();
        estavelMix = extras.estavel ? 1.0f : 0.0f;
        estereoNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, estereo));
    }
    if (preso >= 0.0)
        passoPos = std::fmod (preso, (double) total);
    else if (recomeca && estava)
    {
        // A palhetada depois de uma pausa: o 1.º passo (soa em todos os padrões), a abrir em 1 ms, para o ataque se ouvir todo.
        passoPos = 0.0;
        entrada = (int) (0.002 * rate);
    }
    recomeca = false;
    preso = -1.0;
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, depth));
    ganhoNow.setTargetValue (ganhoDoPadrao);
    filtroNow.setTargetValue (filtro);
    estereoNow.setTargetValue (side != nullptr ? juce::jlimit (0.0f, 1.0f, estereo) : 0.0f);
    const double avanco = juce::jlimit (0.1, 100.0, passoHz) / rate;
    const float passoNivel = 1.0f / juce::jmax (1.0f, juce::jlimit (0.5f, 30.0f, suavidadeMs) * 0.001f * (float) rate);
    const float passoSaiForma = 1.0f / (0.02f * (float) rate);
    const bool comFiltro = filtro > 0.0f || filtroNow.getCurrentValue() > 0.0f, comEstavel = extras.estavel || estavelMix > 0.0f;
    const float passoEstavel = 1.0f / (0.05f * (float) rate);
    for (int i = 0; i < n; ++i)
    {
        const double pos = posVista = comBalanco (passoPos, extras.balanco);
        const int passo = (int) pos;
        const bool soa = niveis[(size_t) (passo % total)] > 0.0f && (! curto || pos - (double) passo < dura);
        const float alvo = soa ? alvos[(size_t) (passo % total)] : 0.0f;
        const float sobe = entrada > 0 ? juce::jmax (passoNivel, 1.0f / (0.001f * (float) rate)) : passoNivel;
        entrada -= entrada > 0 ? 1 : 0;
        nivel = alvo > nivel ? juce::jmin (alvo, nivel + sobe) : juce::jmax (alvo, nivel - passoNivel);
        if (forma != corte || formaNivel != 1.0f)
        {
            // A forma só mexe nos passos que soam (nos calados fica onde estava).
            const float f = forma == corte ? 1.0f : (soa ? envolvente (forma, (float) (pos - passo)) : formaNivel);
            const float passoForma = forma == corte ? juce::jmin (passoNivel, passoSaiForma) : passoNivel;   // (v1.03) sai da forma em 20 ms
            formaNivel = f > formaNivel ? juce::jmin (f, formaNivel + passoForma) : juce::jmax (f, formaNivel - passoForma);
        }
        const float est = estereoNow.getNextValue();
        if (side != nullptr && (est > 0.0f || pan != 0.0f))
        {
            const float p = soa ? est * lado[(size_t) (passo % total) % lado.size()] : pan;
            pan = p > pan ? juce::jmin (p, pan + passoNivel) : juce::jmax (p, pan - passoNivel);
        }
        passoPos += avanco;
        if (passoPos >= (double) total)
            passoPos -= (double) total;
        const float curva = (0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * nivel)) * formaNivel;
        const float fechado = depthNow.getNextValue() * (1.0f - curva), fil = filtroNow.getNextValue();
        float gCorte = ganhoNow.getNextValue() * (1.0f - fechado * (1.0f - fil));
        const float b = bypass.next();
        const float entrou = mid[i];
        if (comFiltro)
        {
            // O passa-baixo (de estado, 12 dB por oitava, sem ressonância) desce dos 18 kHz aos 220 Hz com o passo fechado.
            if ((i & 7) == 0)
            {
                const float hz = 18000.0f * std::pow (220.0f / 18000.0f, juce::jmin (1.0f, 2.0f * fil) * fechado);
                const float quer = std::tan (juce::MathConstants<float>::pi * juce::jmin (hz, 0.45f * (float) rate) / (float) rate);
                if (gFiltro <= 0.0f)
                    gFiltro = quer;
                gFiltroPasso = (quer - gFiltro) * 0.125f;
            }
            gFiltro += gFiltroPasso;
            const float a1 = 1.0f / (1.0f + gFiltro * (gFiltro + 1.414f)), a2 = gFiltro * a1, a3 = gFiltro * a2, entra = b * juce::jmin (1.0f, 10.0f * fil);
            for (int c = 0; c < (side != nullptr ? 2 : 1); ++c)
            {
                float& s = c == 0 ? mid[i] : side[i];
                auto& e = filtros[(size_t) c];
                const float v3 = s - e.ic2, v1 = a1 * e.ic1 + a2 * v3, v2 = e.ic2 + a2 * e.ic1 + a3 * v3;
                e.ic1 = 2.0f * v1 - e.ic1;
                e.ic2 = 2.0f * v2 - e.ic2;
                s += entra * (v2 - s);
            }
        }
        if (comEstavel)
        {
            estavelMix = extras.estavel ? juce::jmin (1.0f, estavelMix + passoEstavel) : juce::jmax (0.0f, estavelMix - passoEstavel);
            igual.ouve (entrou, mid[i] * gCorte);
            gCorte *= 1.0f + estavelMix * (igual.ganho() - 1.0f);
        }
        const float gFinal = 1.0f + b * (gCorte - 1.0f);
        mid[i] *= gFinal;
        if (side != nullptr)
        {
            side[i] *= gFinal;
            if (pan != 0.0f)
            {
                // Potência constante: no meio os dois a 1; num lado, esse a √2 e o outro a 0.
                const float th = juce::MathConstants<float>::pi * 0.25f * (1.0f + b * pan);
                const float gl = juce::MathConstants<float>::sqrt2 * std::cos (th), gr = juce::MathConstants<float>::sqrt2 * std::sin (th);
                const float m = mid[i], sd = side[i], soma = 0.5f * (gl + gr), dif = 0.5f * (gl - gr);
                mid[i] = m * soma + sd * dif;
                side[i] = m * dif + sd * soma;
            }
        }
    }
    for (auto& f : filtros)
    {
        juce::dsp::util::snapToZero (f.ic1);
        juce::dsp::util::snapToZero (f.ic2);
    }
}
}

// --- Prateleira (ver Pedais.h) ---
namespace fx
{
    void Prateleira::prepareSino (double sampleRate, double hz, float q)
    {
        prepare (sampleRate, hz, q, false);
        sino = true;
        reset();
    }

    void Prateleira::prepare (double sampleRate, double hz, float q, bool grave)
    {
        graves = grave;
        sino = false;
        rate = sampleRate;
        freq = hz;
        qNow = q;
        db.reset (sampleRate, 0.03);
        db.setCurrentAndTargetValue (0.0f);
        reset();
    }

    void Prateleira::reset()
    {
        filtro.reset();
        poe (false, 0);
    }

    void Prateleira::poe (bool desliza, int k)
    {
        using Arr = juce::dsp::IIR::ArrayCoefficients<float>;
        const float a = desliza ? db.skip (k) : db.getCurrentValue();
        const auto c = BiquadSuave::deJuce (sino   ? Arr::makePeakFilter (rate, juce::jmin (freq, 0.4 * rate), qNow, juce::Decibels::decibelsToGain (a))
                                            : graves ? Arr::makeLowShelf (rate, juce::jmin (freq, 0.4 * rate), qNow, juce::Decibels::decibelsToGain (a))
                                                     : Arr::makeHighShelf (rate, juce::jmin (freq, 0.4 * rate), qNow, juce::Decibels::decibelsToGain (a)));
        if (desliza)
            filtro.vaiPara (c, k);
        else
            filtro.poe (c);
    }

    void Prateleira::process (float* d, int n, float alvoDb)
    {
        db.setTargetValue (alvoDb);
        if (db.isSmoothing() || db.getCurrentValue() != 0.0f)
        {
            for (int pos = 0; pos < n; pos += BiquadSuave::passo)
            {
                const int k = juce::jmin (BiquadSuave::passo, n - pos);
                if (db.isSmoothing())
                    poe (true, k);
                for (int i = pos; i < pos + k; ++i)
                    d[i] = filtro.process (d[i]);
            }
            filtro.fimDoBloco();
        }
        else if (! filtro.aDeslizar())
            filtro.reset();   // neutro e parado: estado limpo para quando voltar
    }
}
