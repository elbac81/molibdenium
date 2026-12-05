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
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 70.0 / sampleRate);
    outCoef = onePoleCoef (900.0, sampleRate);     // arredonda a oitava
    envAttack = onePoleCoef (300.0, sampleRate);
    envRelease = onePoleCoef (8.0, sampleRate);
    upHpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 90.0 / sampleRate);   // tira a parte contínua
    upLpCoef = onePoleCoef (2000.0, sampleRate);   // arredonda a oitava acima
    for (auto* s : { &octaveLevel, &down2Level, &upLevel, &dryLevel })
        s->reset (sampleRate, 0.05);
    toneGain.reset (sampleRate, 0.05);
    toneGain.setCurrentAndTargetValue (1.0f);
    toneTrim.reset (sampleRate, 0.05);
    toneTrim.setCurrentAndTargetValue (1.0f);
    toneCoef = onePoleCoef (400.0, sampleRate);
    for (auto* g : { &gateDown, &gateUp, &gateCut })
    {
        g->reset (sampleRate, 0.006);
        g->setCurrentAndTargetValue (0.0f);
    }
    pitch.prepare (sampleRate);
    rapido.prepare (sampleRate);
    curto.prepare (sampleRate, 0.012, 160.0, 0.0025, 0.8f);
    grave.prepare (sampleRate);
    naturalUp.prepare (sampleRate, 2.0);
    portaCoef = onePoleCoef (100.0, sampleRate);
    running = false;
    idleSamples = 0;
    reset();
}

void Octaver::reset()
{
    hpState = hpPrev = envGuitarra = out1 = out2 = out21 = out22 = env = 0.0f;
    upHp = upHpPrev = upLp = toneLp = 0.0f;
    bandIc1 = bandIc2 = bandEnv = notchIc1 = notchIc2 = 0.0f;
    period = 0.0;
    trackHz = 0.0f;
    setBand (220.0);
    setTrack (0.0);
    armed = high = false;
    lastRelogio = 0.0f;
    relogioA.ic1 = relogioA.ic2 = relogioB.ic1 = relogioB.ic2 = relogioHp.ic1 = relogioHp.ic2 = 0.0f;
    sign = sign2 = 1.0f;
    resetEngines();
}

void Octaver::setBand (double hz)
{
    auto svf = [this] (double f, double k, float& a1, float& a2, float& a3)
    {
        const double g = std::tan (juce::MathConstants<double>::pi * juce::jlimit (30.0, rate * 0.4, f) / rate);
        const double b1 = 1.0 / (1.0 + g * (g + k));
        a1 = (float) b1;
        a2 = (float) (g * b1);
        a3 = (float) (g * g * b1);
    };
    svf (hz, 1.0 / 3.0, bandA1, bandA2, bandA3);   // Q 3: o 2.º harmónico fica ~13 dB abaixo
    svf (hz, 0.5, notchA1, notchA2, notchA3);      // Q 2: o corte na nota
}

void Octaver::PassaBaixo::set (double hz, double sr, double q)
{
    const double g = std::tan (juce::MathConstants<double>::pi * juce::jlimit (20.0, sr * 0.45, hz) / sr);
    const double b1 = 1.0 / (1.0 + g * (g + 1.0 / q));
    a1 = (float) b1;
    a2 = (float) (g * b1);
    a3 = (float) (g * g * b1);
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

void Octaver::setTrack (double hz)
{
    const double corte = hz > 0.0 ? hz : 300.0;
    relogioA.set (corte, rate, 0.5412);   // Butterworth de 4.ª ordem: Q 0,54 e 1,31
    relogioB.set (corte, rate, 1.3066);
    relogioHp.set (hz > 0.0 ? 0.65 * hz : 60.0, rate, 0.7071);
}

void Octaver::resetEngines()
{
    pitch.reset();
    rapido.reset();
    curto.reset();
    portaAcima = 0.0f;
    grave.reset();
    naturalUp.reset();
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
    const Mode modo = v.modo == Mode::classic ? Mode::classic : Mode::moderno;   // 2 e 3 (antigos) tocam com o Moderno
    if (! running || modo != lastMode)
    {
        // Começou ou mudou de modo: os motores começam sem restos de som antigo.
        resetEngines();
        running = true;
        lastMode = modo;
    }

    octaveLevel.setTargetValue (v.nivelAbaixo);
    down2Level.setTargetValue (v.nivelAbaixo2);
    upLevel.setTargetValue (v.nivelAcima);
    dryLevel.setTargetValue (v.direto);
    toneGain.setTargetValue (toneGainFor (v.tom));
    toneTrim.setTargetValue (toneTrimFor (v.tom));
    const float cor = v.cor;

    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        float down, down2, up;
        if (modo == Mode::moderno)
        {
            // A nota pelos dois detetores. Para o filtro da oitava abaixo, a mais baixa das duas
            // (um filtro abaixo da nota divide bem; acima de ~1,6 x a nota já não). Para a de
            // cima, o YIN, que não se engana na oitava; o período rápido quando o YIN ainda não
            // sabe ou se a nota mudou (os dois diferem mais de meio-tom e não por uma oitava).
            pitch.push (x);
            rapido.push (x);
            curto.push (x);
            const float det = pitch.getHz(), rap = rapido.getHz();
            const float hzGrave = notaGrave (det, rap, curto.getHz());
            float hzAcima = det;
            if (rap > 0.0f)
            {
                const float oitavas = det > 0.0f ? std::log2 (rap / det) : 1.0e3f;
                if (std::abs (oitavas) > 0.04f && std::abs (oitavas - 1.0f) > 0.04f)
                    hzAcima = rap;
            }
            grave.process (x, hzGrave, cor, down, down2);
            down *= modernoGain;
            down2 *= modernoGain;
            // A oitava acima cala-se com a guitarra abaixo de ~-70 dBFS (a linha de atraso passava
            // o ruído da entrada tal e qual).
            const float nivel = pitch.getLevel();
            portaAcima += portaCoef * (nivel * nivel / (nivel * nivel + 9.0e-8f) - portaAcima);
            up = modernoUpGain * portaAcima * naturalUp.process (x, hzAcima);
        }
        else
        {
            // A nota pelos detetores do Moderno: só afinam os filtros, a divisão continua a ser o
            // flip-flop.
            pitch.push (x);
            rapido.push (x);
            curto.push (x);
            {
                const float det = pitch.getHz(), rap = rapido.getHz();
                const float hzTrack = notaGrave (det, rap, curto.getHz());
                if (hzTrack > 0.0f && std::abs (hzTrack - trackHz) > 0.01f * hzTrack)
                {
                    trackHz = hzTrack;
                    setTrack (hzTrack);
                }
                float hzBanda = det;
                if (rap > 0.0f && (det <= 0.0f || std::abs (std::log2 (rap / det)) > 0.04f && std::abs (std::log2 (rap / det) - 1.0f) > 0.04f))
                    hzBanda = rap;
                if (hzBanda > 0.0f && std::abs (rate / hzBanda - period) > 0.01 * rate / hzBanda)
                {
                    period = rate / hzBanda;
                    setBand (hzBanda);
                }
            }
            // O relógio do flip-flop: a guitarra sem graves de ruído (70 Hz), por um passa-baixo de
            // 4.ª ordem (Butterworth) na nota e um passa-alto de 2.ª ordem a 0,65 x a nota. Deixa a
            // fundamental 20 dB acima do 2.º harmónico mesmo quando este é mais forte (cordas graves
            // com a palheta perto do cavalete) e tira as cordas soltas que vibram por simpatia. Até à
            // v0.46 era um passa-baixo de 2.ª ordem a 450 Hz afinado pelo próprio flip-flop: um 2.º
            // harmónico forte prendia-o no dobro da nota (a oitava saía a nota original).
            hpState = hpCoef * (hpState + x - hpPrev);
            hpPrev = x;
            float relogio = relogioB.tick (relogioA.tick (hpState));
            relogio -= relogioHp.tick (relogio);   // passa-alto = x - passa-baixo
            const float a = std::abs (relogio);
            env += (a > env ? envAttack : envRelease) * (a - env);
            // O volume da oitava é o da guitarra (sem graves de ruído), não o da fundamental que o
            // relógio deixa: numa nota com a fundamental fraca a oitava ficava sem corpo.
            const float ag = std::abs (hpState);
            envGuitarra += (ag > envGuitarra ? envAttack : envRelease) * (ag - envGuitarra);
            // E a porta: abaixo de ~-70 dBFS a oitava cala-se (expansor suave), para o ruído não
            // dar uma oitava de ruído.
            constexpr float limiar = 3.0e-4f;
            const float porta = envGuitarra * envGuitarra / (envGuitarra * envGuitarra + limiar * limiar);
            const float volume = porta * juce::jmin (4.0f, envGuitarra / (env + 1.0e-6f));

            // Schmitt trigger: um ciclo da nota só conta se passar de -20 % a +20 % do envelope
            // (ignora o ruído e o que sobra dos harmónicos). A troca de sinal (metade da frequência)
            // é na passagem seguinte por zero, a subir: aí o relógio vale zero e a oitava (o relógio
            // multiplicado pelo sinal) não dá degrau.
            const float threshold = 0.2f * env;
            if (! high && relogio > threshold)
            {
                high = true;
                armed = true;
            }
            else if (high && relogio < -threshold)
                high = false;
            if (armed && ! high && relogio >= 0.0f && lastRelogio < 0.0f)
            {
                armed = false;
                sign = -sign;
                if (sign > 0.0f)
                    sign2 = -sign2;   // a cada duas trocas: duas oitavas abaixo
            }
            lastRelogio = relogio;

            // O sinal multiplicado pelo flip-flop: a energia passa para a oitava abaixo.
            const float sub = classicGain * volume * relogio * sign;
            out1 += outCoef * (sub - out1);
            out2 += outCoef * (out1 - out2);
            const float sub2 = classicGain * volume * relogio * sign2;
            out21 += outCoef * (sub2 - out21);
            out22 += outCoef * (out21 - out22);

            // A oitava acima: a fundamental (o filtro de banda na nota) ao quadrado tem o dobro da
            // frequência, mais uma parte contínua, que se tira; a divisão pelo envelope devolve-lhe
            // o volume da nota. O que o 2.º harmónico deixa no filtro dá, ao quadrado, também a
            // própria nota: o corte na nota tira-a (até à v0.30 ficava só 12 dB abaixo, e um
            // afinador lia a oitava acima como a nota original).
            const float v3 = hpState - bandIc2;   // sem o corte de 450 Hz: o filtro de banda já escolhe a fundamental
            const float v1 = bandA1 * bandIc1 + bandA2 * v3;
            const float v2 = bandIc2 + bandA2 * bandIc1 + bandA3 * v3;
            bandIc1 = 2.0f * v1 - bandIc1;
            bandIc2 = 2.0f * v2 - bandIc2;
            const float fundamental = v1 / 3.0f;   // k x v1: ganho 1 na frequência do filtro
            const float af = std::abs (fundamental);
            bandEnv += (af > bandEnv ? envAttack : envRelease) * (af - bandEnv);
            const float square = fundamental * fundamental / (bandEnv + 1.0e-4f);
            upHp = upHpCoef * (upHp + square - upHpPrev);
            upHpPrev = square;
            const float n3 = upHp - notchIc2;
            const float n1 = notchA1 * notchIc1 + notchA2 * n3;
            const float n2 = notchIc2 + notchA2 * notchIc1 + notchA3 * n3;
            notchIc1 = 2.0f * n1 - notchIc1;
            notchIc2 = 2.0f * n2 - notchIc2;
            // O corte só se liga quando já se sabe a nota (antes estava em 220 Hz e tirava a
            // oitava acima dos Lá graves).
            const float semNota = period > 0.0 ? upHp - 0.5f * n1 : upHp;   // notch: x - k x passa-banda
            upLp += upLpCoef * (semNota - upLp);

            down = 3.5f * out2;   // era 2,5 com o amp interno a seguir
            down2 = 3.5f * out22;
            up = classicUpGain * upLp;
        }

        // O Tom da oitava: a parte acima de 400 Hz da oitava abaixo sobe ou desce (e o acerto de
        // volume). Com os ganhos a 1 (Tom 5) a conta dá a própria oitava, amostra a amostra.
        toneLp += toneCoef * (down - toneLp);
        down = (down + (toneGain.getNextValue() - 1.0f) * (down - toneLp)) * toneTrim.getNextValue();

        // Volume constante com qualquer mistura: divide-se pela "soma" das partes, com as oitavas a
        // contar ~1,83 vezes (são mais fortes do que o som direto). Só direto (100 %) fica igual ao
        // som sem pedal; com os botões por omissão fica perto do volume do som sem pedal. Medido à
        // saída do pedal (a guitarra sintética, sem modelo NAM): é esse o nível que entra no modelo,
        // e ligar o pedal não deve mexer no quanto o modelo distorce. O corte tira o som direto:
        // ficam só as oitavas, ao mesmo volume; sem nenhuma, o silêncio.
        const float dryNow = dryLevel.getNextValue() * (1.0f - gateCut.getNextValue());
        const float gd = gateDown.getNextValue();
        const float downNow = octaveLevel.getNextValue() * gd;
        const float down2Now = down2Level.getNextValue() * gd;
        const float upNow = upLevel.getNextValue() * gateUp.getNextValue();
        const float energy = dryNow * dryNow + octaveWeight * octaveWeight * (downNow * downNow + down2Now * down2Now + upNow * upNow);
        const float mixGain = 1.0f / std::sqrt (juce::jmax (0.01f, energy));
        const float wet = mixGain * (dryNow * x + downNow * down + down2Now * down2 + upNow * up);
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

// --- Os díodos (equação de Shockley: i = Is·(e^(v/(n·Vt)) - 1)) ---

void Diodos::configura (int tipo, double r)
{
    constexpr double vt = 0.02585;   // a 27 °C
    struct D { double is, n; };
    // Valores típicos das folhas de dados (1N914, 1N34A, LED vermelho); o Germânio com os dois
    // díodos um pouco diferentes, como são na prática.
    const D si { 2.52e-9, 1.752 }, ge1 { 1.5e-6, 1.6 }, ge2 { 3.0e-6, 1.75 }, ledV { 1.0e-18, 1.9 };
    D um = si, outro = si;
    double nOutro = 1.0;   // quantos díodos em série do lado negativo
    switch (tipo)
    {
        case Overdrive::germanio:    um = ge1; outro = ge2; break;
        case Overdrive::led:         um = outro = ledV; break;
        case Overdrive::assimetrico: nOutro = 2.0; break;
        default: break;
    }
    a1 = um.n * vt;
    a2 = outro.n * vt * nOutro;   // em série: a tensão divide-se pelos dois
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
    dryDelay.reset();
    limpoDelay.reset();
    pre.assign ((size_t) maxBlockSize, 0.0f);
    molhado.assign ((size_t) maxBlockSize, 0.0f);
    seco.assign ((size_t) maxBlockSize, 0.0f);
    limpo.assign ((size_t) maxBlockSize, 0.0f);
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
    voiceFade.reset (sampleRate, 0.005);
    voiceFade.setCurrentAndTargetValue (1.0f);
    hpCoefOrigem = hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 720.0 / sampleRate);
    tightCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 150.0 / sampleRate);
    dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 20.0 / sampleRate);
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
    midEq.reset();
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
    if (quality != lastQuality)
    {
        // Mudou a Qualidade: a sobreamostragem e o atraso do som direto começam limpos.
        lastQuality = quality;
        for (auto* o : { &os2, &os4, &os8, &os16 })
            o->reset();
        dryDelay.reset();
        limpoDelay.reset();
    }
    const int atraso = getQualityLatency (quality);

    bypass.setOn (on);
    if (! bypass.isActive())
    {
        // Desligado, com a Qualidade Alta ou Máxima: o mesmo atraso de quando está ligado.
        if (atraso > 0)
            for (int i = 0; i < n; ++i)
                d[i] = dryDelay.process (d[i], atraso);
        return;
    }

    voice = juce::jlimit (0, numVoices - 1, voice);
    const int diodo = juce::jlimit (0, numDiodos - 1, ex.diodo);
    const bool mudouDiodo = modoDiodos (voice) && diodo != lastDiodo;
    const int alim = juce::jlimit (0, 1, ex.alimentacao);
    if (voice != lastVoice || mudouDiodo || alim != lastAlim)
    {
        // Mudou a voz (ou os díodos, ou a Alimentação) com o som a passar: primeiro o pedal sai
        // (5 ms, ainda com a voz antiga); quando já não se ouve, troca-se a curva e os filtros, e
        // volta a entrar.
        if (voiceFade.getCurrentValue() > 0.0f && bypass.isActive())
        {
            voiceFade.setTargetValue (0.0f);
            voice = lastVoice;
        }
        else
        {
            curve.prevF = (voice == suave ? shapeAntiderivative : asymAntiderivative) (curve.prevX);
            tight = tightPrev = dc = dcPrev = midZ1 = midZ2 = 0.0f;
            hp = hpPrev = toneState = 0.0f;
            lpu = saidaLp = 0.0f;
            limpoDelay.reset();
            lastVoice = voice;
            lastAlim = alim;
            folgaNow = folga (alim);
            if (modoDiodos (voice))
            {
                lastDiodo = diodo;
                diodos.configura (diodo, voice == classico ? 150.0e3 : 1.0e3);
                diodos.reset();
            }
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
    static constexpr float compensacaoDb[3][5] = { { 7.6f, 2.1f, -1.7f, -3.9f, -5.1f },
                                                   { 5.0f, -1.0f, -5.1f, -7.5f, -8.7f },
                                                   { 5.3f, 2.4f, -0.6f, -3.1f, -4.8f } };
    // Os modos de díodos, por díodo (Silício, Germânio, LED, Assimétrico). v0.40: medidos outra vez
    // com a curva A do Drive e o andar de ganho novo do Corte duro (guitarra sintética, +0,9 dB).
    static constexpr float compensacaoDiodosDb[2][4][5] = {
        { { 5.7f, 5.1f, 4.0f, 2.7f, 1.3f }, { 14.7f, 14.4f, 13.7f, 12.3f, 10.4f }, { 0.4f, -1.0f, -3.6f, -6.5f, -8.6f }, { 4.0f, 3.2f, 1.8f, 0.0f, -1.7f } },
        { { 3.0f, 1.7f, 0.1f, -1.4f, -2.6f }, { 8.9f, 7.8f, 6.3f, 4.6f, 3.1f }, { -1.1f, -3.7f, -6.9f, -9.3f, -10.6f }, { 1.3f, -0.4f, -2.6f, -4.5f, -5.9f } } };
    // E o botão Graves: mais graves a entrar dão mais volume, e mais com pouco Drive do que com
    // muito. Acerto por voz, medido nos Graves 0 e 10 com o Drive a 2,5 e a 7,5 (a direito entre
    // os dois e para fora deles); dos Graves 5, onde não há acerto, vai a direito para cada lado.
    static constexpr float gravesDb[5][2][2] = { { { 1.7f, 0.6f }, { -3.2f, -0.9f } },
                                                 { { 1.8f, 0.6f }, { -3.1f, -0.9f } },
                                                 { { 2.9f, 2.4f }, { -4.1f, -2.2f } },
                                                 { { -0.2f, -0.1f }, { -1.9f, -1.3f } },
                                                 { { 0.6f, 0.3f }, { -1.1f, -0.6f } } };
    const float dr = juce::jlimit (0.0f, 10.0f, drive);
    const float posicao = dr / 2.5f;
    const int ponto = juce::jmin (3, (int) posicao);
    const float* tabela = modoDiodos (voice) ? compensacaoDiodosDb[voice - classico][lastDiodo] : compensacaoDb[voice];
    float compensacao = tabela[ponto] + (posicao - (float) ponto) * (tabela[ponto + 1] - tabela[ponto]);
    const float graves = juce::jlimit (0.0f, 10.0f, bass);
    if (graves != 5.0f)
    {
        const auto& g = gravesDb[voice][graves < 5.0f ? 0 : 1];
        compensacao += (g[0] + (dr - 2.5f) / 5.0f * (g[1] - g[0])) * std::abs (graves - 5.0f) / 5.0f;
    }
    // A 18 V (v0.40) as vozes de curva cortam mais acima: o mesmo ganho com pouco sinal, mais
    // volume com muito. Acerto por voz e Drive (0, 2,5, 5, 7,5, 10), com a guitarra sintética
    // (nos modos de díodos a Alimentação não muda o som).
    static constexpr float alim18Db[5][5] = { { -0.5f, -1.7f, -3.5f, -5.2f, -6.3f }, { -0.4f, -1.5f, -3.4f, -5.1f, -6.2f },
                                              { -0.1f, -0.4f, -1.2f, -2.6f, -4.1f }, { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
                                              { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f } };
    if (lastAlim > 0)
        compensacao += alim18Db[voice][ponto] + (posicao - (float) ponto) * (alim18Db[voice][ponto + 1] - alim18Db[voice][ponto]);
    // Os Médios mexem no volume: um terço do que sobem ou descem volta para trás.
    const float mediosDb = (juce::jlimit (0.0f, 10.0f, ex.medios) - 5.0f) * 1.8f;
    if (mediosDb != 0.0f)
        compensacao -= mediosDb / 3.0f;
    if (voice == classico)
        gain.setTargetValue ((float) ganhoClassico (dr));
    else if (voice == corteDuro)
        gain.setTargetValue ((float) ganhoDuro (dr));
    else
        gain.setTargetValue (juce::Decibels::decibelsToGain (voice == transparente ? 6.0f + 2.4f * dr : 12.0f + 3.0f * dr));
    outGain.setTargetValue (juce::Decibels::decibelsToGain (-27.0f + 2.4f * juce::jlimit (0.0f, 10.0f, level) + compensacao));
    const float toneHz = 1200.0f * std::pow (7000.0f / 1200.0f, juce::jlimit (0.0f, 10.0f, tone) / 10.0f);
    toneCoef.setTargetValue (onePoleCoef (toneHz, rate));
    if (voice == classico)
    {
        // No Clássico os Graves acima de 5 juntam som inteiro ao que satura (a 5 nada: o grave fica
        // limpo, como no circuito); abaixo de 5 tiram graves ao som limpo (150 Hz).
        bassNow.setTargetValue (juce::jmax (0.0f, bassMix (bass) - 0.25f));
        finoNow.setTargetValue (juce::jmax (0.0f, (5.0f - graves) / 5.0f));
        // O condensador de 51 pF do laço.
        const double r = 4.7e3 * ganhoClassico (dr);
        lpCoefNow.setTargetValue (onePoleCoef (juce::jmin (1.0 / (juce::MathConstants<double>::twoPi * r * 51.0e-12), 0.45 * rate), rate));
    }
    else
    {
        bassNow.setTargetValue (bassMix (bass) * (voice == transparente ? 2.0f : 1.0f));
        finoNow.setTargetValue (0.0f);
        // Corte duro: o amplificador operacional (largura de banda sobre o ganho). v0.40: 1 MHz, o
        // dos amp. op. dos circuitos clássicos deste tipo (eram 3 MHz com +60 dB: 3 kHz no Drive 10;
        // agora 4,5 kHz).
        lpCoefNow.setTargetValue (onePoleCoef (juce::jlimit (1500.0, 0.45 * rate, 1.0e6 / ganhoDuro (dr)), rate));
    }

    // As opções de todas as vozes. Nos valores de origem não entram nas contas.
    midDbNow.setTargetValue (mediosDb);
    midHzNow.setTargetValue (juce::jlimit (400.0f, 2000.0f, ex.mediosHz));
    mixNow.setTargetValue (juce::jlimit (0.0f, 1.0f, ex.mistura));
    apertoNow.setTargetValue (juce::jlimit (100.0f, 1500.0f, ex.apertoHz));

    const int pedaco = (int) pre.size();
    for (int pos = 0; pos < n; pos += pedaco)
    {
        const int k = juce::jmin (pedaco, n - pos);
        // O Aperto (o passa-altos que alimenta o corte), de pedaço em pedaço.
        if (apertoNow.isSmoothing() || apertoNow.getCurrentValue() != tightOrigem)
        {
            const float hz = apertoNow.isSmoothing() ? apertoNow.skip (k) : apertoNow.getCurrentValue();
            hpCoef = hz == tightOrigem ? hpCoefOrigem : (float) std::exp (-juce::MathConstants<double>::twoPi * hz / rate);
        }
        else
            hpCoef = hpCoefOrigem;
        if (quality > 0)
            stageQuality (d + pos, k, voice, quality);
        else
            stageNormal (d + pos, k, voice);
        stageFinal (d + pos, k, quality > 0);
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

    if (modoDiodos (voice))
    {
        const bool comLimpo = voice == classico;
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            hp = hpCoef * (hp + x - hpPrev);
            hpPrev = x;
            tight = tightCoef * (tight + x - tightPrev);
            tightPrev = x;
            const float u = (hp + bassNow.getNextValue() * x) * gain.getNextValue();
            lpu += lpCoefNow.getNextValue() * (u - lpu);   // o laço (Clássico) ou o amplificador (Corte duro)
            float y = diodos.process ((double) lpu);
            const float fino = finoNow.getNextValue();
            if (comLimpo)
                y += x - fino * (x - tight);   // o som limpo passa sempre (com menos graves abaixo de Graves 5)
            dc = dcCoef * (dc + y - dcPrev);
            dcPrev = y;
            saidaLp += saidaCoef * (dc - saidaLp);
            toneState += toneCoef.getNextValue() * (saidaLp - toneState);
            w[i] = toneState * outGain.getNextValue();
        }
        return;
    }

    const bool comBossa = voice == medios;
    const float limpoMix = voice == transparente ? 2.0f : 0.0f;   // o som limpo somado ao saturado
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
        w[i] = (toneState + limpoMix * x) * outGain.getNextValue();
    }
}

// Com sobreamostragem (2x a 16x; a Normal, a de origem desde a v0.40, é 4x): o mesmo que o
// stageNormal, em três passos. Os filtros de antes da curva à taxa normal; a curva à taxa
// sobreamostrada; e os de depois à taxa normal, com o som direto
// (e o limpo do Clássico) atrasados o mesmo que a sobreamostragem atrasa o saturado.
void Overdrive::stageQuality (float* d, int n, int voice, int quality)
{
    const bool comBossa = voice == medios, diodosOn = modoDiodos (voice), comLimpo = voice == classico;
    const float limpoMix = voice == transparente ? 2.0f : 0.0f;
    auto& os = osDe (quality);
    const int atraso = getQualityLatency (quality);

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
            const float fino = finoNow.getNextValue();
            limpo[(size_t) i] = comLimpo ? x - fino * (x - tight) : 0.0f;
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
            if (comLimpo)
                y += limpoDelay.process (limpo[(size_t) i], atraso);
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
        const float x = dryDelay.process (d[i], atraso);
        seco[(size_t) i] = x;
        w[i] = (toneState + limpoMix * x) * outGain.getNextValue();
    }
}

// A saída: os Médios e a Mistura (só quando não estão na origem) e a rampa de ligar e da troca
// de voz. atrasado: o som direto é o atrasado da Qualidade (em "seco").
void Overdrive::stageFinal (float* d, int n, bool atrasado)
{
    const float* w = molhado.data();
    const bool comMedios = midDbNow.isSmoothing() || midHzNow.isSmoothing() || midDbNow.getCurrentValue() != 0.0f || midEq.aDeslizar();
    const bool comMistura = mixNow.isSmoothing() || mixNow.getCurrentValue() != 1.0f;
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
            const float x = atrasado ? seco[(size_t) i] : d[i];
            float wet = w[i];
            if (comMedios)
                wet = midEq.process (wet);
            if (comMistura)
            {
                const float mx = mixNow.getNextValue();
                wet = wet * mx + x * (1.0f - mx);
            }
            const float m = bypass.next() * voiceFade.getNextValue();
            d[i] = x + m * (wet - x);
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

void Tremolo::process (float* mid, float* side, int n, bool on, float rateHz, float depth, int wave)
{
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
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, depth));
    rateNow.setTargetValue (juce::jlimit (0.1f, 20.0f, rateHz));
    for (int i = 0; i < n; ++i)
    {
        const float hz = rateNow.getNextValue();
        const double rampa = juce::jlimit (0.002, 0.25, 0.004 * hz);   // 4 ms de cada rampa
        float lfo = shape (waveNow, phase, rampa);
        if (waveFade.isSmoothing())
        {
            const float f = waveFade.getNextValue();
            lfo = f * lfo + (1.0f - f) * shape (waveFrom, phase, rampa);
        }
        phase += hz / rate;
        if (phase >= 1.0)
            phase -= 1.0;
        const float g = 1.0f - bypass.next() * depthNow.getNextValue() * lfo;
        mid[i] *= g;
        if (side != nullptr)
            side[i] *= g;
    }
}

// --- Compressor ---

void Compressor::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    attackMsNow = releaseMsNow = -1.0f;
    setTimes (defaultAttackMs, defaultReleaseMs);
    makeup.reset (sampleRate, 0.05);
    mixNow.reset (sampleRate, 0.05);
    mixNow.setCurrentAndTargetValue (1.0f);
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
    // A mesma conta de sempre (com 5 e 150 ms dá exatamente os coeficientes de antes).
    attack = (float) (1.0 - std::exp (-1.0 / ((double) attackMs / 1000.0 * rate)));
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

void Compressor::process (float* d, int n, bool on, float sustain, float level, float attackMs, float releaseMs, float mix)
{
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
    const float threshold = -10.0f - 3.5f * s;
    const float ratio = 2.0f + 0.8f * s;
    // Compensação automática de metade da redução máxima, mais o botão Nível (5 = 0 dB).
    const float autoMakeup = -0.5f * gainDb (-12.0f, threshold, ratio);
    makeup.setTargetValue (juce::Decibels::decibelsToGain (autoMakeup + (juce::jlimit (0.0f, 10.0f, level) - 5.0f) * 2.4f));

    float maxReduction = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        const float xDb = juce::Decibels::gainToDecibels (std::abs (x), -120.0f);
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
    rateNow.setCurrentAndTargetValue (0.5f);
    depthNow.setCurrentAndTargetValue (0.7f);
    fbNow.setCurrentAndTargetValue (0.3f);
    reset();
}

void Phaser::reset()
{
    x1.fill (0.0f);
    y1.fill (0.0f);
    ultimo = 0.0f;
    phase = 0.0;
}

void Phaser::process (float* d, int n, bool on, float rateHz, float depth, float feedback)
{
    bypass.setOn (on);
    if (! bypass.isActive())
        return;
    rateNow.setTargetValue (juce::jlimit (0.05f, 10.0f, rateHz));
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, depth));
    fbNow.setTargetValue (juce::jlimit (0.0f, 1.0f, feedback) * 0.7f);

    // O centro do varrimento (600 Hz) e até onde vai para cada lado (1,6 oitavas com a profundidade toda).
    const float centro = std::log2 (600.0f), meiaLargura = 1.6f;
    float a = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float r = rateNow.getNextValue(), prof = depthNow.getNextValue(), fb = fbNow.getNextValue();
        phase += (double) r / rate;
        if (phase >= 1.0)
            phase -= 1.0;
        if ((i & 7) == 0)   // o filtro acerta-se de 8 em 8 amostras
        {
            // Seno: -1 a 1.
            const float lfo = std::sin (juce::MathConstants<float>::twoPi * (float) phase);
            const float hz = std::exp2 (centro + meiaLargura * prof * lfo);
            const float t = std::tan (juce::MathConstants<float>::pi * juce::jmin (hz, (float) rate * 0.45f) / (float) rate);
            a = (t - 1.0f) / (t + 1.0f);
        }
        const float x = d[i];
        float y = x + fb * ultimo;
        for (int s = 0; s < stages; ++s)
        {
            const float saida = a * y + x1[(size_t) s] - a * y1[(size_t) s];
            x1[(size_t) s] = y;
            y1[(size_t) s] = saida;
            y = saida;
        }
        ultimo = y;
        d[i] = x + bypass.next() * (0.5f * (x + y) - x);
    }
}

void HumFilter::prepare (double sampleRate)
{
    rate = sampleRate;
    const juce::dsp::ProcessSpec spec { sampleRate, 4096, 1 };
    for (auto& f : filtros)
    {
        // Com o tamanho certo desde já (e antes do prepare, que reserva o estado do filtro para
        // essa ordem): ligar o filtro na thread de áudio não reserva memória.
        *f.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeNotch (sampleRate, 50.0f, q);
        f.prepare (spec);
    }
    base = 0;
}

void HumFilter::process (float* d, int n, int baseHz)
{
    if (baseHz != 50 && baseHz != 60)
        baseHz = 0;
    if (baseHz != base)
    {
        base = baseHz;
        for (int h = 0; h < numHarmonics; ++h)
        {
            filtros[(size_t) h].reset();
            if (base != 0)
                *filtros[(size_t) h].coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeNotch (rate, (float) (base * (h + 1)), q);
        }
    }
    if (base == 0)
        return;
    for (int i = 0; i < n; ++i)
    {
        float y = d[i];
        for (auto& f : filtros)
            y = f.processSample (y);
        d[i] = y;
    }
}

double HumFilter::responseDb (double sampleRate, int baseHz, double hz)
{
    double g = 1.0;
    if (baseHz == 50 || baseHz == 60)
        for (int h = 0; h < numHarmonics; ++h)
        {
            juce::dsp::IIR::Coefficients<float> c (juce::dsp::IIR::ArrayCoefficients<float>::makeNotch (sampleRate, (float) (baseHz * (h + 1)), q));
            g *= c.getMagnitudeForFrequency (hz, sampleRate);
        }
    return juce::Decibels::gainToDecibels (g, -200.0);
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
    // O seguidor do piso recomeça a olhar (o piso que já sabia fica).
    ag1 = ag2 = 0.0f;
    bocadoConta = bocadosCheios = bocadoPos = 0;
    bocadoMax = -120.0f;
    bocadoMin = 0.0f;
    bocadoSoma = bocadoEnergia = bocadoAgudos = 0.0;
    bocadoTocado = false;
}

// Fecha um bocado de 250 ms e, com o último segundo, acerta o piso de ruído.
void NoiseGate::pisoAcabaBocado()
{
    bocados[(size_t) bocadoPos] = { bocadoMax, bocadoMin, (float) (bocadoSoma / bocadoN), bocadoTocado, bocadoEnergia, bocadoAgudos };
    bocadoPos = (bocadoPos + 1) % pisoBocados;
    bocadosCheios = juce::jmin (pisoBocados, bocadosCheios + 1);
    bocadoConta = 0;
    bocadoMax = -120.0f;
    bocadoMin = 0.0f;
    bocadoSoma = bocadoEnergia = bocadoAgudos = 0.0;
    bocadoTocado = false;
    if (bocadosCheios < pisoBocados)
        return;

    // O último segundo, do mais antigo (bocadoPos) ao mais novo.
    float maximo = -120.0f, minimo = 1000.0f, metade1 = 0.0f, metade2 = 0.0f;
    bool tocado = false;
    double energia = 0.0, agudos = 0.0;
    for (int j = 0; j < pisoBocados; ++j)
    {
        const auto& b = bocados[(size_t) ((bocadoPos + j) % pisoBocados)];
        tocado = tocado || b.tocado;
        energia += b.energia;
        agudos += b.agudos;
        maximo = juce::jmax (maximo, b.maximo);
        minimo = juce::jmin (minimo, b.minimo);
        (j < pisoBocados / 2 ? metade1 : metade2) += b.media * (2.0f / pisoBocados);
    }
    maximo = juce::jmin (maximo, pisoMaxDb);

    // Desce logo: durante este segundo o ruído nunca passou do máximo.
    if (temPiso && maximo < piso)
    {
        piso = maximo;
        return;
    }
    // Sobe (ou fica a saber, da 1.ª vez) só com um segundo estável: ruído, não uma nota.
    // Energia (não amplitude): agudos / total >= 10^(dB/10).
    const bool soaARuido = energia > 0.0 && agudos >= energia * std::pow (10.0, pisoAgudosDb / 10.0);
    // O pico acima do RMS: a média do envelope (dB) menos o RMS da chave no segundo.
    const double rmsDb = 10.0 * std::log10 (energia / ((double) bocadoN * pisoBocados) + 1.0e-30);
    const bool picosDeRuido = 0.5 * (metade1 + metade2) - rmsDb >= pisoPicoDb;
    const bool estavel = ! tocado && soaARuido && picosDeRuido && maximo - minimo <= pisoVariacaoDb && std::abs (metade2 - metade1) <= pisoInclinacaoDb;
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
        {
            // Para o piso: a energia da chave e a dos agudos dela (passa-alto de 3 kHz).
            const float y = agudosCoef[0] * kc + ag1;
            ag1 = agudosCoef[1] * kc - agudosCoef[3] * y + ag2;
            ag2 = agudosCoef[2] * kc - agudosCoef[4] * y;
            bocadoEnergia += (double) kc * kc;
            bocadoAgudos += (double) y * y;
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
        bocadoMax = juce::jmax (bocadoMax, envDb);
        bocadoMin = bocadoConta == 0 ? envDb : juce::jmin (bocadoMin, envDb);
        bocadoSoma += envDb;
        if (++bocadoConta >= bocadoN)
        {
            pisoAcabaBocado();
            abre = limiarPara (temPiso, piso);
            fecha = abre - hysteresisDb;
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
        bocadoTocado = bocadoTocado || inclinacao > pisoAtaqueDbPorS;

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
        // O corte acerta-se de 16 em 16 amostras, e logo se a nota abriu (um ataque).
        if ((i & 15) == 0 || aberturas[(size_t) i] > ultimaAbertura + 0.02f)
        {
            const float a = ultimaAbertura = aberturas[(size_t) i];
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
    primeiro = true;
    reset();
}

void GraphicEq::reset()
{
    for (auto& f : filters)
        f.reset();
}

BiquadSuave::Coefs GraphicEq::coefs (int modo, int b, float db) const
{
    return BiquadSuave::deJuce (juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
        rate, frequency (modo, b), qFor (modo), juce::Decibels::decibelsToGain (juce::jlimit (-maxDb (modo), maxDb (modo), db))));
}

void GraphicEq::process (float* d, int n, bool on, int modo, const Gains& gainsDb)
{
    bypass.setOn (on);
    if (! bypass.isActive())
        return;

    const int bands = bandCount (modo);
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
float Univibe::lampShape (double phase)
{
    // Sobe (acende) em riseFraction do ciclo e desce (apaga) no resto, cada parte com meio cosseno:
    // a onda é contínua e sem bicos.
    const double p = phase - std::floor (phase), k = (double) riseFraction;
    const double meio = p < k ? 0.5 * p / k : 0.5 + 0.5 * (p - k) / (1.0 - k);
    return (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * meio));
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
    reset();
}

void Univibe::reset()
{
    x1.fill (0.0f);
    y1.fill (0.0f);
    coef.fill (0.0f);
    phase = 0.0;
}

void Univibe::process (float* d, int n, bool on, int mode, float rateHz, float intensity, float level)
{
    bypass.setOn (on);
    if (! bypass.isActive())
        return;
    rateNow.setTargetValue (juce::jlimit (0.1f, 12.0f, rateHz));
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, intensity));
    levelNow.setTargetValue (levelGain (level));
    modeMix.setTargetValue (mode == vibrato ? 1.0f : 0.0f);

    const float limite = (float) rate * 0.45f;
    for (int i = 0; i < n; ++i)
    {
        const float r = rateNow.getNextValue(), prof = depthNow.getNextValue();
        phase += (double) r / rate;
        if (phase >= 1.0)
            phase -= 1.0;
        if ((i & 7) == 0)   // os filtros acertam-se de 8 em 8 amostras
        {
            // A lâmpada (0 a 1) passa a um factor de -1 a +1 oitava, igual para os quatro andares.
            const float oitavas = spanOctaves * prof * (2.0f * lampShape (phase) - 1.0f);
            const float fator = std::exp2 (oitavas);
            for (int s = 0; s < stages; ++s)
            {
                const float hz = juce::jmin (stageHz[(size_t) s] * fator, limite);
                const float t = std::tan (juce::MathConstants<float>::pi * hz / (float) rate);
                coef[(size_t) s] = (t - 1.0f) / (t + 1.0f);
            }
        }
        const float x = d[i];
        float y = x;
        for (int s = 0; s < stages; ++s)
        {
            const float a = coef[(size_t) s];
            const float saida = a * y + x1[(size_t) s] - a * y1[(size_t) s];
            x1[(size_t) s] = y;
            y1[(size_t) s] = saida;
            y = saida;
        }
        const float mm = modeMix.getNextValue();
        const float wet = levelNow.getNextValue() * ((1.0f - mm) * chorusGain * 0.5f * (x + y) + mm * y);
        d[i] = x + bypass.next() * (wet - x);
    }
}

// Reverb de mola

double SpringReverb::dispersionDelayMs (double sampleRate, double hz)
{
    // Atraso de grupo de um passa-tudo de 1.ª ordem (a + z^-1)/(1 + a z^-1) em w:
    // (1 - a^2) / (1 + 2a cos w + a^2); esticado (z -> z^K) fica K vezes o de K·w.
    const int k = stretchFor (sampleRate);
    const double a = dispersionCoef, w = juce::MathConstants<double>::twoPi * hz / sampleRate * k;
    const double tau = (1.0 - a * a) / (1.0 + 2.0 * a * std::cos (w) + a * a) * k;
    return tau * dispersionStages / sampleRate * 1000.0;
}

void SpringReverb::prepare (double sampleRate)
{
    rate = sampleRate;
    stretch = stretchFor (sampleRate);
    auto passaBaixo = [sampleRate] (Biquad& f)
    {
        // Cookbook, Q 0,707.
        const double w = juce::MathConstants<double>::twoPi * cutoffHz / sampleRate;
        const double alfa = std::sin (w) / (2.0 * 0.7071), cw = std::cos (w), a0 = 1.0 + alfa;
        f.b0 = (float) ((1.0 - cw) * 0.5 / a0);
        f.b1 = (float) ((1.0 - cw) / a0);
        f.b2 = f.b0;
        f.a1 = (float) (-2.0 * cw / a0);
        f.a2 = (float) ((1.0 - alfa) / a0);
    };
    passaBaixo (inLp);
    auto umPolo = [sampleRate] (double hz) { return (float) std::exp (-juce::MathConstants<double>::twoPi * hz / sampleRate); };
    inHpA = umPolo (150.0);
    loopHpA = umPolo (40.0);
    for (size_t t = 0; t < tanks.size(); ++t)
    {
        auto& tk = tanks[t];
        passaBaixo (tk.lp);
        tk.delay = juce::jmax (1, (int) std::lround (loopMs[t] * 0.001 * sampleRate));
        tk.line.assign ((size_t) tk.delay + 1, 0.0f);
        tk.apX.assign ((size_t) (dispersionStages * stretch), 0.0f);
        tk.apY.assign ((size_t) (dispersionStages * stretch), 0.0f);
    }
    lastDecay = -1.0f;
    reset();
}

void SpringReverb::reset()
{
    for (auto& tk : tanks)
    {
        std::fill (tk.line.begin(), tk.line.end(), 0.0f);
        std::fill (tk.apX.begin(), tk.apX.end(), 0.0f);
        std::fill (tk.apY.begin(), tk.apY.end(), 0.0f);
        tk.write = tk.apPos = 0;
        tk.lp.z1 = tk.lp.z2 = 0.0f;
        tk.hpX = tk.hpY = tk.last = 0.0f;
    }
    inLp.z1 = inLp.z2 = 0.0f;
    inHpX = inHpY = 0.0f;
}

void SpringReverb::process (const float* in, float* outL, float* outR, int n, float decaySeconds, bool umTanque)
{
    if (tanks[0].line.empty())
        return;
    if (umTanque != soUm)
    {
        // O 2.º tanque volta (ou pára) sem restos: começa em silêncio (sem reservar memória).
        soUm = umTanque;
        auto& tk = tanks[1];
        std::fill (tk.line.begin(), tk.line.end(), 0.0f);
        std::fill (tk.apX.begin(), tk.apX.end(), 0.0f);
        std::fill (tk.apY.begin(), tk.apY.end(), 0.0f);
        tk.lp.z1 = tk.lp.z2 = tk.hpX = tk.hpY = tk.last = 0.0f;
    }
    const size_t quantos = umTanque ? 1 : tanks.size();
    if (decaySeconds != lastDecay)
    {
        // O ganho de cada volta: a volta (linha + o atraso da dispersão nos graves) a descer 60 dB em T60.
        lastDecay = decaySeconds;
        const double t60 = juce::jmax (0.1, (double) decaySeconds);
        const double a = dispersionCoef, atrasoDispersao = (1.0 - a) / (1.0 + a) * stretch * dispersionStages;
        for (size_t t = 0; t < tanks.size(); ++t)
        {
            const double volta = ((double) tanks[t].delay + atrasoDispersao) / rate;
            feedback[t] = (float) std::pow (10.0, -3.0 * volta / t60) * (t == 1 ? -1.0f : 1.0f);
        }
    }
    const float a = dispersionCoef;
    const int stride = stretch;
    for (int i = 0; i < n; ++i)
    {
        // A entrada: passa-alto de 150 Hz (a mola não passa graves) e passa-baixo de 4,5 kHz.
        const float x0 = in[i];
        inHpY = inHpA * (inHpY + x0 - inHpX);
        inHpX = x0;
        const float x = inLp.process (inHpY);
        float saida[2];
        for (size_t t = 0; t < quantos; ++t)
        {
            auto& tk = tanks[t];
            float y = x + feedback[t] * tk.last;
            // A dispersão: cada andar y[n] = a·x[n] + x[n-K] - a·y[n-K]; as memórias de K amostras de
            // todos os andares estão num anel só (apPos anda uma posição por amostra).
            float* ax = tk.apX.data();
            float* ay = tk.apY.data();
            for (int s = 0; s < dispersionStages; ++s)
            {
                const int idx = s * stride + tk.apPos;
                const float v = a * y + ax[idx] - a * ay[idx];
                ax[idx] = y;
                ay[idx] = v;
                y = v;
            }
            // A linha de atraso: escreve o que saiu da dispersão e lê o de há 'delay' amostras.
            const int tamanho = (int) tk.line.size();
            tk.line[(size_t) tk.write] = y;
            int ler = tk.write + 1;
            if (ler >= tamanho)
                ler -= tamanho;
            const float atrasado = tk.line[(size_t) ler];
            if (++tk.write >= tamanho)
                tk.write = 0;
            // A volta: passa-baixo (os agudos morrem mais depressa) e passa-alto de 40 Hz.
            const float lp = tk.lp.process (atrasado);
            tk.hpY = loopHpA * (tk.hpY + lp - tk.hpX);
            tk.hpX = lp;
            tk.last = tk.hpY;
            saida[t] = atrasado;
        }
        for (auto& tk : tanks)
            if (++tk.apPos >= stride)
                tk.apPos = 0;
        if (umTanque)
            saida[1] = saida[0];
        if (outR != nullptr)
        {
            outL[i] = outputGain * saida[0];
            outR[i] = outputGain * saida[1];
        }
        else
            outL[i] = outputGain * (umTanque ? saida[0] : 0.7071f * (saida[0] + saida[1]));   // a mesma energia
    }
}

// EQ paramétrico

std::array<ParametricEq::Coefs, ParametricEq::numFilters> ParametricEq::design (double sr, const Settings& s)
{
    std::array<Coefs, numFilters> r {};
    const double nyq = sr * 0.45, pi2 = juce::MathConstants<double>::twoPi;
    auto normaliza = [] (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return Coefs { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    };
    // Passa-alto e passa-baixo (Q 0,707), desligados nos extremos.
    if (s.hpHz > hpOff + 0.01f)
    {
        const double w = pi2 * juce::jmin ((double) s.hpHz, nyq) / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * 0.7071);
        r[0] = normaliza ((1.0 + cw) * 0.5, -(1.0 + cw), (1.0 + cw) * 0.5, 1.0 + al, -2.0 * cw, 1.0 - al);
    }
    if (s.lpHz < lpOff - 1.0f && s.lpHz < nyq)
    {
        const double w = pi2 * s.lpHz / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * 0.7071);
        r[4] = normaliza ((1.0 - cw) * 0.5, 1.0 - cw, (1.0 - cw) * 0.5, 1.0 + al, -2.0 * cw, 1.0 - al);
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
    return r;
}

double ParametricEq::responseDb (double sampleRate, const Settings& s, double hz)
{
    const auto cs = design (sampleRate, s);
    const std::complex<double> z1 = std::polar (1.0, -juce::MathConstants<double>::twoPi * hz / sampleRate), z2 = z1 * z1;
    double g = 1.0;
    for (const auto& k : cs)
        g *= std::abs ((k.b0 + k.b1 * z1 + k.b2 * z2) / (1.0 + k.a1 * z1 + k.a2 * z2));
    return juce::Decibels::gainToDecibels (g, -200.0);
}

void ParametricEq::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    for (auto& v : now)
        v.reset (sampleRate, 0.05);
    primeiro = true;
    reset();
}

void ParametricEq::reset()
{
    for (auto& zz : z)
        zz.fill (0.0f);
}

void ParametricEq::apply (const Settings& s)
{
    const auto cs = design (rate, s);
    for (int f = 0; f < numFilters; ++f)
        c[(size_t) f] = { (float) cs[(size_t) f].b0, (float) cs[(size_t) f].b1, (float) cs[(size_t) f].b2,
                          (float) cs[(size_t) f].a1, (float) cs[(size_t) f].a2 };
}

void ParametricEq::process (float* d, int n, bool on, const Settings& s)
{
    bypass.setOn (on);
    if (! bypass.isActive())
    {
        primeiro = true;   // ao voltar, os botões começam onde estiverem (sem rampa desde valores velhos)
        return;
    }
    const float alvo[9] = { s.hpHz, s.lowHz, s.lowDb, s.midHz, s.midDb, s.midQ, s.highHz, s.highDb, s.lpHz };
    bool mexe = primeiro;
    for (size_t k = 0; k < now.size(); ++k)
    {
        if (primeiro)
            now[k].setCurrentAndTargetValue (alvo[k]);
        else
            now[k].setTargetValue (alvo[k]);
        mexe = mexe || now[k].isSmoothing();
    }
    if (primeiro)
    {
        apply (s);
        faltaC = 0;
        primeiro = false;
    }

    for (int i = 0; i < n; ++i)
    {
        if (mexe && (i & 15) == 0)
        {
            Settings v;
            float* campos[9] = { &v.hpHz, &v.lowHz, &v.lowDb, &v.midHz, &v.midDb, &v.midQ, &v.highHz, &v.highDb, &v.lpHz };
            const int passo = juce::jmin (16, n - i);
            for (size_t k = 0; k < now.size(); ++k)
                *campos[k] = now[k].skip (passo);
            const auto antes = c;
            apply (v);
            alvoC = c;
            c = antes;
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
        }
        const float x = d[i];
        float y = x;
        for (int f = 0; f < numFilters; ++f)
        {
            auto& k = c[(size_t) f];
            auto& zz = z[(size_t) f];
            const float o = k[0] * y + zz[0];
            zz[0] = k[1] * y - k[3] * o + zz[1];
            zz[1] = k[2] * y - k[4] * o;
            y = o;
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
    const float k = 20.0f * std::pow (10.0f, (juce::jlimit (0.0f, 10.0f, sensibilidade) - 5.0f) / 5.0f);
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
    return tipo == passaBanda ? 2.15f * std::sqrt (q) : 1.0f / (1.0f + 0.06f * q);
}

void AutoWah::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    tipoMix.reset (sampleRate, 0.03);
    nivelNow.reset (sampleRate, 0.05);
    reset();
}

void AutoWah::reset()
{
    env = ic1 = ic2 = 0.0f;
    g = gPasso = kPasso = 0.0f;
    k = 0.25f;
    tipoMix.setCurrentAndTargetValue (tipoAgora == passaBaixo ? 1.0f : 0.0f);
}

void AutoWah::process (float* d, int n, bool on, const Ajustes& a)
{
    const bool estava = bypass.isActive();
    bypass.setOn (on);
    if (! bypass.isActive())
        return;
    const float q = juce::jlimit (0.5f, 12.0f, a.q);
    const float baseHz = juce::jlimit (50.0f, 4000.0f, a.baseHz), alcance = juce::jlimit (0.0f, 5.0f, a.alcance);
    const float limite = (float) rate * 0.45f;
    auto gPara = [this, limite] (float hz) { return std::tan (juce::MathConstants<float>::pi * juce::jmin (hz, limite) / (float) rate); };
    const int tipo = a.tipo == passaBaixo ? passaBaixo : passaBanda;
    if (! estava)
    {
        // A ligar: o filtro começa no ponto de repouso, sem deslizar de onde estava.
        reset();
        tipoAgora = tipo;
        tipoMix.setCurrentAndTargetValue (tipo == passaBaixo ? 1.0f : 0.0f);
        hzAgora = frequencia (0.0f, baseHz, alcance, a.desce);
        g = gPara (hzAgora);
        k = 1.0f / q;
        nivelNow.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((juce::jlimit (0.0f, 10.0f, a.nivel) - 5.0f) * 2.4f));
    }
    tipoAgora = tipo;
    tipoMix.setTargetValue (tipo == passaBaixo ? 1.0f : 0.0f);
    nivelNow.setTargetValue (juce::Decibels::decibelsToGain ((juce::jlimit (0.0f, 10.0f, a.nivel) - 5.0f) * 2.4f));
    const float sobe = 1.0f - std::exp (-1.0f / (juce::jlimit (0.5f, 200.0f, a.ataqueMs) * 0.001f * (float) rate));
    const float desceCoef = 1.0f - std::exp (-1.0f / (juce::jlimit (5.0f, 3000.0f, a.libertacaoMs) * 0.001f * (float) rate));
    const float gBP = ganhoDoTipo (passaBanda, q), gLP = ganhoDoTipo (passaBaixo, q);
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        const float ax = std::abs (x);
        env += (ax > env ? sobe : desceCoef) * (ax - env);
        if ((i & 7) == 0)
        {
            // Os coeficientes de agora até daqui a 8 amostras, a direito.
            hzAgora = frequencia (abertura (env, a.sensibilidade), baseHz, alcance, a.desce);
            gPasso = (gPara (hzAgora) - g) * 0.125f;
            kPasso = (1.0f / q - k) * 0.125f;
        }
        g += gPasso;
        k += kPasso;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        const float t = tipoMix.getNextValue();
        const float wet = nivelNow.getNextValue() * ((1.0f - t) * gBP * k * v1 + t * gLP * v2);
        d[i] = x + bypass.next() * (wet - x);
    }
    juce::dsp::util::snapToZero (ic1);
    juce::dsp::util::snapToZero (ic2);
}

// Pitch

void PitchShifter::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    motor.prepare (sampleRate, 2.0);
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
}

void PitchShifter::poeFiltro (double r, bool logo)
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
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        const float voz = motor.process (lp2.process (lp1.process (x)));
        const float m = mixNow.getNextValue();
        const float wet = mixGain (m) * ((1.0f - m) * x + m * voz);
        d[i] = x + bypass.next() * (wet - x);
    }
    lp1.fimDoBloco();
    lp2.fimDoBloco();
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
    };
    return lista[juce::jlimit (0, numPadroes - 1, p)];
}

float Slicer::ganhoMedio (int p, float depth)
{
    const char* passos = padrao (p);
    const int total = (int) std::strlen (passos);
    int soam = 0;
    for (int i = 0; i < total; ++i)
        soam += passos[i] == 'x' ? 1 : 0;
    const float fracao = (float) soam / (float) total, fundo = 1.0f - juce::jlimit (0.0f, 1.0f, depth);
    const float potencia = fracao + (1.0f - fracao) * fundo * fundo;
    // (Um pouco menos do que a potência toda: nos padrões com poucos passos, a frase de teste
    // ficava acima do direto.)
    return juce::jmin (2.0f, std::pow (juce::jmax (potencia, 0.25f), -0.45f));
}

void Slicer::prepare (double sampleRate)
{
    rate = sampleRate;
    bypass.prepare (sampleRate);
    depthNow.reset (sampleRate, 0.05);
    ganhoNow.reset (sampleRate, 0.1);
    ganhoNow.setCurrentAndTargetValue (1.0f);
    reset();
}

void Slicer::process (float* mid, float* side, int n, bool on, double passoHz, int padraoN, float depth, float suavidadeMs)
{
    const bool estava = bypass.isActive();
    bypass.setOn (on);
    if (! bypass.isActive())
        return;
    const char* passos = padrao (padraoN);
    const int total = (int) std::strlen (passos);
    if (! estava)
    {
        // A ligar: o padrão começa no primeiro passo (ligar no tempo forte acerta-o com a música).
        passoPos = 0.0;
        nivel = passos[0] == 'x' ? 1.0f : 0.0f;
        depthNow.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, depth));
        ganhoNow.setCurrentAndTargetValue (ganhoMedio (padraoN, depth));
    }
    depthNow.setTargetValue (juce::jlimit (0.0f, 1.0f, depth));
    ganhoNow.setTargetValue (ganhoMedio (padraoN, depth));
    const double avanco = juce::jlimit (0.1, 100.0, passoHz) / rate;
    const float passoNivel = 1.0f / juce::jmax (1.0f, juce::jlimit (0.5f, 30.0f, suavidadeMs) * 0.001f * (float) rate);
    for (int i = 0; i < n; ++i)
    {
        const int passo = (int) passoPos;
        const float alvo = passos[passo % total] == 'x' ? 1.0f : 0.0f;
        nivel = alvo > nivel ? juce::jmin (alvo, nivel + passoNivel) : juce::jmax (alvo, nivel - passoNivel);
        passoPos += avanco;
        if (passoPos >= (double) total)
            passoPos -= (double) total;
        const float curva = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * nivel);
        const float gCorte = ganhoNow.getNextValue() * (1.0f - depthNow.getNextValue() * (1.0f - curva));
        const float gFinal = 1.0f + bypass.next() * (gCorte - 1.0f);
        mid[i] *= gFinal;
        if (side != nullptr)
            side[i] *= gFinal;
    }
}
}

// --- O Boost da v0.48 (ver BoostMais em Pedais.h) ---
namespace fx
{
    namespace
    {
        // Andar com polarização b: (tanh (u + b) - tanh b) / (1 - tanh² b). Inclinação 1 e zero em
        // u = 0; com b > 0 um lado comprime mais cedo do que o outro (harmónicos pares).
        double polarizada (double u, double b)
        {
            const double t = std::tanh (b);
            return (std::tanh (u + b) - t) / (1.0 - t * t);
        }
        double polarizadaF (double u, double b)
        {
            const double t = std::tanh (b);
            return (adaa::logCosh (u + b) - adaa::logCosh (b) - t * u) / (1.0 - t * t);
        }
        constexpr double biasFet = 0.35, biasGermanio = 0.85;
    }

    double BoostMais::curvaSimetrica (double u)  { return std::tanh (u); }
    double BoostMais::curvaSimetricaF (double u) { return adaa::logCosh (u); }
    double BoostMais::curvaFet (double u)        { return polarizada (u, biasFet); }
    double BoostMais::curvaFetF (double u)       { return polarizadaF (u, biasFet); }
    double BoostMais::curvaGermanio (double u)   { return polarizada (u, biasGermanio); }
    double BoostMais::curvaGermanioF (double u)  { return polarizadaF (u, biasGermanio); }

    void BoostMais::prepare (double sampleRate, int maxBloco)
    {
        rate = sampleRate;
        this->maxBloco = juce::jmax (1, maxBloco);
        seco.assign ((size_t) this->maxBloco, 0.0f);
        os4.initProcessing ((size_t) this->maxBloco);
        latencia = juce::roundToInt (os4.getLatencyInSamples());
        jassert (latencia < (int) linhaSeco.size());
        secoN = 0;
        for (auto* v : { &quanto, &preGanho, &compensa, &folga, &gravesDb, &agudosDb, &mistura })
            v->reset (sampleRate, 0.03);
        quanto.setCurrentAndTargetValue (0.0f);
        preGanho.setCurrentAndTargetValue (1.0f);
        compensa.setCurrentAndTargetValue (1.0f);
        folga.setCurrentAndTargetValue (1.0f);
        gravesDb.setCurrentAndTargetValue (0.0f);
        agudosDb.setCurrentAndTargetValue (0.0f);
        mistura.setCurrentAndTargetValue (1.0f);
        entradaCoef = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (12000.0, 0.4 * sampleRate) / sampleRate));
        dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 15.0 / sampleRate);
        reset();
    }

    // O andar que satura, a 4x (os ganhos suavizados mudam de amostra em amostra da taxa normal).
    void BoostMais::satura (float* d, int n)
    {
        const auto f = curvaAtual == germanio ? curvaGermanio : curvaAtual == fet ? curvaFet : curvaSimetrica;
        const auto F = curvaAtual == germanio ? curvaGermanioF : curvaAtual == fet ? curvaFetF : curvaSimetricaF;
        for (int pos = 0; pos < n; pos += maxBloco)
        {
            const int k = juce::jmin (maxBloco, n - pos);
            float* p = d + pos;
            for (int i = 0; i < k; ++i)
            {
                entrada += entradaCoef * (p[i] - entrada);   // a capacidade de entrada: o "fizz" não satura
                p[i] = entrada;
            }
            float* canais[1] = { p };
            juce::dsp::AudioBlock<float> bloco (canais, 1, (size_t) k);
            auto alto = os4.processSamplesUp (bloco);
            float* a = alto.getChannelPointer (0);
            const int fator = (int) (alto.getNumSamples() / (size_t) k);
            for (int i = 0; i < k; ++i)
            {
                const float pre = preGanho.getNextValue(), fo = folga.getNextValue();
                for (int j = 0; j < fator; ++j)
                {
                    float& v = a[i * fator + j];
                    v = adaa.process ((double) (v * pre / fo), f, F) * fo;
                }
            }
            os4.processSamplesDown (bloco);
            for (int i = 0; i < k; ++i)
            {
                const float y = p[i];
                dc = dcCoef * (dc + y - dcPrev);   // sem a parte contínua da assimetria
                dcPrev = y;
                p[i] = dc * compensa.getNextValue();
            }
        }
    }

    void BoostMais::reset()
    {
        adaa.reset (curvaAtual == germanio ? curvaGermanioF : curvaAtual == fet ? curvaFetF : curvaSimetricaF);
        entrada = dc = dcPrev = 0.0f;
        os4.reset();
        linhaSeco.fill (0.0f);
        graves.reset();
        agudos.reset();
        poeTom (false, 0);
    }

    void BoostMais::poeTom (bool desliza, int k)
    {
        using Arr = juce::dsp::IIR::ArrayCoefficients<float>;
        const float g = desliza ? gravesDb.skip (k) : gravesDb.getCurrentValue();
        const float a = desliza ? agudosDb.skip (k) : agudosDb.getCurrentValue();
        const auto cg = BiquadSuave::deJuce (Arr::makeLowShelf (rate, 120.0, 0.6f, juce::Decibels::decibelsToGain (g)));
        const auto ca = BiquadSuave::deJuce (Arr::makeHighShelf (rate, juce::jmin (3200.0, 0.4 * rate), 0.6f, juce::Decibels::decibelsToGain (a)));
        if (desliza)
        {
            graves.vaiPara (cg, k);
            agudos.vaiPara (ca, k);
        }
        else
        {
            graves.poe (cg);
            agudos.poe (ca);
        }
    }

    void BoostMais::guardaSeco (const float* d, int n)
    {
        secoN = juce::jmin (n, (int) seco.size());
        std::copy (d, d + secoN, seco.begin());
    }

    void BoostMais::processSaturacao (float* d, int n, bool ligado, const Ajustes& a)
    {
        // Os alvos.
        const float sat = ligado ? juce::jlimit (0.0f, 10.0f, juce::jmax (a.saturacao, a.saturacaoMinima)) : 0.0f;
        const bool querSat = sat > 0.001f;
        const int curva = juce::jlimit (0, 2, a.curva);
        if (curva != curvaAtual && quanto.getCurrentValue() == 0.0f && ! quanto.isSmoothing())
        {
            curvaAtual = curva;   // troca de curva com a saturação fora (sai, troca, volta a entrar)
        }
        if (quanto.getCurrentValue() == 0.0f && ! quanto.isSmoothing() && querSat && curva == curvaAtual)
        {
            // A entrar: começa limpo, com o ganho já certo.
            adaa.reset (curvaAtual == germanio ? curvaGermanioF : curvaAtual == fet ? curvaFetF : curvaSimetricaF);
            entrada = dc = dcPrev = 0.0f;
            os4.reset();
        }
        quanto.setTargetValue (querSat && curva == curvaAtual ? 1.0f : 0.0f);
        if (querSat)
        {
            // Até +18 dB de ganho para dentro da curva; o volume acerta-se à saída (medido com a
            // guitarra sintética dos testes: a Saturação não mexe no volume mais de ~1 dB).
            const float pre = juce::Decibels::decibelsToGain (1.8f * sat);
            const float acerto = juce::Decibels::decibelsToGain (curvaAtual == germanio ? 0.3f * sat + 0.026f * sat * sat - 0.5f * juce::jmax (0.0f, sat - 3.0f)
                                                                                         : 0.028f * sat * sat);
            const bool primeira = quanto.getCurrentValue() == 0.0f && ! quanto.isSmoothing();
            if (primeira)
            {
                preGanho.setCurrentAndTargetValue (pre);
                compensa.setCurrentAndTargetValue (acerto / pre);
                folga.setCurrentAndTargetValue (a.alimentacao == 1 ? 2.0f : 1.0f);
            }
            preGanho.setTargetValue (pre);
            compensa.setTargetValue (acerto / pre);
            folga.setTargetValue (a.alimentacao == 1 ? 2.0f : 1.0f);
        }
        // A saturação (a 4x). O andar atrasa o som 'latencia' amostras: enquanto entra e sai há uma
        // passagem de 30 ms entre o som direto e o atrasado; com ele dentro, o som de antes do pedal
        // (para a Mistura) vai atrasado o mesmo.
        const bool satAtiva = quanto.isSmoothing() || quanto.getCurrentValue() > 0.0f;
        if (satAtiva)
        {
            float x[BiquadSuave::passo * 4];
            for (int pos = 0; pos < n; pos += (int) std::size (x))
            {
                const int k = juce::jmin ((int) std::size (x), n - pos);
                float* p = d + pos;
                std::copy (p, p + k, x);
                satura (p, k);
                for (int i = 0; i < k; ++i)
                {
                    const int at = (posLinha - latencia + (int) linhaSeco.size()) % (int) linhaSeco.size();
                    if (pos + i < secoN)
                    {
                        linhaSeco[(size_t) posLinha] = seco[(size_t) (pos + i)];
                        const float q = quanto.getCurrentValue();
                        seco[(size_t) (pos + i)] += q * (linhaSeco[(size_t) at] - seco[(size_t) (pos + i)]);
                    }
                    posLinha = (posLinha + 1) % (int) linhaSeco.size();
                    const float q = quanto.getNextValue();
                    p[i] = x[i] + q * (p[i] - x[i]);
                }
            }
        }

    }

    void BoostMais::processTomEMistura (float* d, int n, bool ligado, const Ajustes& a)
    {
        gravesDb.setTargetValue (ligado ? (juce::jlimit (0.0f, 10.0f, a.graves) - 5.0f) * 2.0f : 0.0f);
        agudosDb.setTargetValue (ligado ? (juce::jlimit (0.0f, 10.0f, a.agudos) - 5.0f) * 2.0f : 0.0f);
        mistura.setTargetValue (ligado ? juce::jlimit (0.0f, 1.0f, a.mistura * 0.01f) : 1.0f);


        // Graves e Agudos.
        const bool tomMexe = gravesDb.isSmoothing() || agudosDb.isSmoothing();
        if (tomMexe || gravesDb.getCurrentValue() != 0.0f || agudosDb.getCurrentValue() != 0.0f)
        {
            for (int pos = 0; pos < n; pos += BiquadSuave::passo)
            {
                const int k = juce::jmin (BiquadSuave::passo, n - pos);
                if (gravesDb.isSmoothing() || agudosDb.isSmoothing())
                    poeTom (true, k);
                for (int i = pos; i < pos + k; ++i)
                    d[i] = agudos.process (graves.process (d[i]));
            }
            graves.fimDoBloco();
            agudos.fimDoBloco();
        }
        else if (! graves.aDeslizar())
        {
            graves.reset();   // neutro e parado: estados limpos para quando voltar
            agudos.reset();
        }

        // A mistura com o som de antes do pedal.
        if (mistura.isSmoothing() || mistura.getCurrentValue() < 1.0f)
            for (int i = 0; i < n; ++i)
            {
                const float m = mistura.getNextValue();
                if (i < secoN)
                    d[i] = seco[(size_t) i] + m * (d[i] - seco[(size_t) i]);
            }
    }
}
