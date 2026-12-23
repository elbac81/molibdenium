#include "Sintetizador.h"
#include "Afinador.h"

namespace synth
{
namespace
{
    float onePole (double seconds, double sr) { return (float) (1.0 - std::exp (-1.0 / (seconds * sr))); }
    float onePoleHz (double hz, double sr)    { return (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / sr)); }

    // PolyBLEP: corrige as amostras à volta de um salto de uma onda (t = fase de 0 a 1, dt = passo).
    float polyBlep (double t, double dt)
    {
        if (t < dt)       { t /= dt;           return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    float saw (double phase, double dt) { return (float) (2.0 * phase - 1.0) - polyBlep (phase, dt); }

    float squareWave (double phase, double dt)
    {
        float v = phase < 0.5 ? 1.0f : -1.0f;
        v += polyBlep (phase, dt);
        v -= polyBlep (std::fmod (phase + 0.5, 1.0), dt);
        return v;
    }
}

void GuitarSynth::prepare (double sampleRate)
{
    rate = sampleRate;
    hpCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 70.0 / sampleRate);
    lpCoef = onePoleHz (1000.0, sampleRate);
    envAttack = onePole (0.001, sampleRate);
    envRelease = onePole (0.12, sampleRate);
    fastRelease = onePole (0.03, sampleRate);
    slowRelease = onePole (0.3, sampleRate);
    refractoryLength = (int) (0.06 * sampleRate);
    trackedCoef = onePole (0.005, sampleRate);
    glide = onePole (0.012, sampleRate);

    decimation = juce::jmax (1, juce::roundToInt (sampleRate / 12000.0));
    decimRate = sampleRate / decimation;
    windowSize = juce::roundToInt (0.032 * decimRate);
    maxLag = (int) std::ceil (decimRate / 60.0);          // até 60 Hz (Dó grave em drop C)
    hop = juce::jmax (16, juce::roundToInt (0.002 * decimRate));   // (v1.08) de 2 em 2 ms logo a seguir a uma palhetada; depois, de 8 em 8
    ring.assign ((size_t) (windowSize + maxLag + 2), 0.0f);
    window.assign (ring.size(), 0.0f);
    scratch.assign ((size_t) maxLag + 2, 0.0f);
    picos.assign (24, 0.0f);
    reset();
}

void GuitarSynth::reset()
{
    hpState = hpPrev = lp1 = lp2 = trackEnv = prevTrack = 0.0f;
    high = false;
    square = sub = -1.0f;
    pendingSquare = pendingSub = 0.0f;
    env = fast = slow = 0.0f;
    refractory = 0;
    swell = 1.0f;
    gate = 0.0f;
    decimCount = sinceAnalysis = ringPos = ringFilled = 0;
    decimSum = 0.0f;
    std::fill (ring.begin(), ring.end(), 0.0f);
    targetHz = hz = 110.0f;
    tracked = false;
    desdePalheta = 1 << 20;
    candidata = 0.0f;
    std::fill (picos.begin(), picos.end(), 0.0f);
    picoPos = picoConta = 0;
    picoAgora = 0.0f;
    trackedGain = 0.0f;
    phase1 = phase2 = phaseSub = 0.0;
    uiHz = 0.0f;
    ic1 = ic2 = 0.0f;
    coefCountdown = 0;
}

bool GuitarSynth::haPalhetada (float a)
{
    picoAgora = juce::jmax (picoAgora, a);
    if (++picoConta < juce::jmax (1, (int) (0.001 * rate)))
        return false;
    picoConta = 0;
    const int n = (int) picos.size();
    picos[(size_t) picoPos] = picoAgora;
    picoAgora = 0.0f;
    // Os últimos 3 ms contra os de há 5 a 22 ms (um período inteiro do Dó grave: uma nota estável não passa disto).
    float agora = 0.0f, antes = 0.0f;
    for (int k = 0; k < 3; ++k)
        agora = juce::jmax (agora, picos[(size_t) ((picoPos - k + n) % n)]);
    for (int k = 5; k < 23; ++k)
        antes = juce::jmax (antes, picos[(size_t) ((picoPos - k + n) % n)]);
    picoPos = (picoPos + 1) % n;
    subida = (agora - 0.004f) / juce::jmax (1.0e-6f, antes);
    return subida > 1.3f;
}

void GuitarSynth::analysePitch()
{
    const int needed = (int) ring.size();
    if (ringFilled < needed || env < 0.004f)
        return;
    // Logo a seguir a uma palhetada, só o som que veio depois dela (menos o primeiro milissegundo, o da palheta): metade para a
    // janela e metade para o período. Com pouco som ainda, só cabem as notas agudas; as graves esperam.
    const int util = desdePalheta - (int) (0.001 * decimRate);
    const bool cedo = util < needed;
    const int janela = cedo ? util / 2 : windowSize, lag = cedo ? juce::jmin (maxLag, util - janela - 2) : maxLag;
    if (cedo && lag < (int) (0.0025 * decimRate))
        return;
    const int quantas = janela + lag + 2;
    for (int i = 0; i < quantas; ++i)
        window[(size_t) i] = ring[(size_t) ((ringPos + needed - quantas + i) % needed)];

    float clarity = 0.0f;
    float found = tuner::PitchTracker::yin (window.data(), janela, lag, decimRate, clarity, scratch.data());
    if (cedo && desdePalheta < (int) (0.045 * decimRate))
    {
        // O som continua a repetir-se no período de antes: não era uma nota nova (as cordas de um acorde a bater), segue-se nela.
        const int deAntes = juce::roundToInt (decimRate / hz);
        if (! tracked && deAntes < lag && scratch[(size_t) deAntes] < 0.25f && clarity < 0.85f)
        {
            tracked = true;
            targetHz = hz;
            uiHz = hz;
            return;
        }
        // Ainda com pouco som: tem de ser claro e repetir-se na análise seguinte.
        const float antes = std::exchange (candidata, clarity >= 0.85f && found > 55.0f && found < 1400.0f ? found : 0.0f);
        if (candidata <= 0.0f || antes <= 0.0f || std::abs (std::log2 (candidata / antes)) > 0.04f)
            return;
    }
    else if (found < 55.0f || found > 1400.0f || clarity < 0.6f)
    {
        // Um acorde: nenhuma altura clara. Sem nota ainda, a que mais se repete (um período comum às cordas: o baixo).
        if (tracked)
            return;
        int melhor = 0;
        for (int tau = juce::jmax (2, (int) (decimRate / 1000.0)); tau <= lag; ++tau)
            if (melhor == 0 || scratch[(size_t) tau] < scratch[(size_t) melhor])
                melhor = tau;
        if (melhor == 0 || scratch[(size_t) melhor] > 0.7f)
            return;
        found = (float) (decimRate / melhor);
    }
    // Uma altura diferente sem palhetada (um ligado, ou um acorde a mudar de ideias) tem de se repetir 3 vezes (24 ms).
    if (tracked && ! cedo && std::abs (std::log2 (found / targetHz)) > 0.04f)
    {
        const bool mesma = candidata > 0.0f && std::abs (std::log2 (found / candidata)) < 0.04f;
        repetida = mesma ? repetida + 1 : 1;
        candidata = found;
        if (repetida < 3)
            return;
    }
    repetida = 0;
    targetHz = found;
    if (! tracked)
    {
        hz = found;   // primeira nota depois do ataque: começa logo na altura certa
        tracked = true;
    }
    uiHz = found;
}

float GuitarSynth::nextTrackedOscillator (Wave wave)
{
    // Portamento curto, em escala logarítmica (recalculado a cada 16 amostras).
    if (--glideCountdown <= 0)
    {
        glideCountdown = 16;
        hz *= std::exp (16.0f * glide * std::log (targetHz / hz));
    }
    const double dt = juce::jmin (0.45, hz / rate);
    float v;
    if (wave == Wave::saw)
    {
        v = saw (phase1, dt);
        phase1 += dt;
    }
    else
    {
        // Pad: dois dentes de serra desafinados (+-7 cents) e uma quadrada uma oitava abaixo.
        constexpr double detune = 1.0040524;   // 2^(7/1200)
        const double dt1 = dt * detune, dt2 = dt / detune, dtSub = dt * 0.5;
        v = 0.4f * (saw (phase1, dt1) + saw (phase2, dt2)) + 0.35f * squareWave (phaseSub, dtSub);
        phase1 += dt1;
        phase2 += dt2;
        phaseSub += dtSub;
        if (phase2 >= 1.0) phase2 -= 1.0;
        if (phaseSub >= 1.0) phaseSub -= 1.0;
    }
    if (phase1 >= 1.0) phase1 -= 1.0;
    return v;
}

void GuitarSynth::process (const float* in, float* out, int n, const Settings& s)
{
    const float attackKnob = juce::jlimit (0.0f, 10.0f, s.attack);
    const bool useSwell = attackKnob > 0.2f;
    const float swellCoef = onePole (0.001 * std::pow (1200.0, attackKnob / 10.0), rate);
    const float envAmount = 4.0f * juce::jlimit (0.0f, 10.0f, s.envelope) / 10.0f;   // oitavas
    const float baseCutoff = cutoffFor (s.filter);
    const float kAlvo = 2.0f - 1.85f * juce::jlimit (0.0f, 10.0f, s.resonance) / 10.0f;
    if (std::exchange (comeca, false))
    {
        k = kAlvo;
        ondaSoa = s.wave;
        ondaGanho = 1.0f;
    }
    const float kCoef = 1.0f - std::exp (-1.0f / (0.01f * (float) rate)), passoOnda = 1.0f / (0.005f * (float) rate);
    // A mesma energia em todas as ondas (um dente de serra tem menos do que uma quadrada).
    if (! tracked)
        uiHz = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float x = in[i];

        // Guitarra filtrada: sem graves de ruído e quase só a fundamental.
        hpState = hpCoef * (hpState + x - hpPrev);
        hpPrev = x;
        lp1 += lpCoef * (hpState - lp1);
        lp2 += lpCoef * (lp1 - lp2);
        const float t = lp2;

        // Envelope da palheta e ataques (um envelope rápido que salta acima de um lento).
        const float a = std::abs (hpState);
        env += (a > env ? envAttack : envRelease) * (a - env);
        fast = a > fast ? a : fast + fastRelease * (a - fast);
        slow += (a > slow ? 0.002f : slowRelease) * (a - slow);
        const bool forte = fast > 2.0f * slow + 0.004f, palhetada = haPalhetada (a);
        if (refractory > 0)
            --refractory;
        else if ((forte && ! tracked) || palhetada)   // com a nota a soar, a «forte» enganava-se com as cordas de um acorde a bater
        {
            refractory = refractoryLength;
            desdePalheta = 0;
            candidata = 0.0f;
            if (useSwell)
                swell = 0.0f;
            // Nota nova: os osciladores esperam pela altura dela. Num aumento pequeno (as cordas de um acorde a bater umas contra
            // as outras parecem uma palhetada) continuam na nota de agora até haver outra.
            if (forte || subida > 1.5f)
                tracked = false;
        }
        swell = useSwell ? swell + swellCoef * (1.0f - swell) : 1.0f;
        gate += 0.002f * (juce::jlimit (0.0f, 1.0f, (env - 0.002f) / 0.004f) - gate);

        // Comparador com histerese: onda quadrada e a oitava abaixo, com PolyBLEP nos saltos.
        const float at = std::abs (t);
        trackEnv += (at > trackEnv ? 0.05f : 0.0005f) * (at - trackEnv);
        const float th = 0.15f * trackEnv + 1.0e-5f;
        const float oldSquare = square, oldSub = sub;
        float stepSquare = 0.0f, stepSub = 0.0f, p = 0.0f;
        if (! high && t > th)
        {
            high = true;
            p = juce::jlimit (0.0f, 0.999f, (th - prevTrack) / juce::jmax (1.0e-9f, t - prevTrack));
            square = 1.0f;
            stepSquare = 2.0f;
            sub = -sub;
            stepSub = 2.0f * sub;
        }
        else if (high && t < -th)
        {
            high = false;
            p = juce::jlimit (0.0f, 0.999f, (-th - prevTrack) / juce::jmin (-1.0e-9f, t - prevTrack));
            square = -1.0f;
            stepSquare = -2.0f;
        }
        prevTrack = t;
        const float before = 0.5f * (1.0f - p) * (1.0f - p), after = -0.5f * p * p;
        const float squareOut = oldSquare + pendingSquare + stepSquare * before;
        const float subOut = oldSub + pendingSub + stepSub * before;
        pendingSquare = stepSquare * after;
        pendingSub = stepSub * after;

        // Seguimento da nota, a ~12 kHz.
        decimSum += t;
        if (++decimCount >= decimation)
        {
            ring[(size_t) ringPos] = decimSum / (float) decimation;
            ringPos = (ringPos + 1) % (int) ring.size();
            ringFilled = juce::jmin (ringFilled + 1, (int) ring.size());
            decimSum = 0.0f;
            decimCount = 0;
            desdePalheta = juce::jmin (desdePalheta + 1, 1 << 20);
            if (++sinceAnalysis >= (desdePalheta < (int) ring.size() ? hop : 4 * hop))
            {
                sinceAnalysis = 0;
                analysePitch();
            }
        }

        ondaGanho = juce::jlimit (0.0f, 1.0f, ondaGanho + (s.wave == ondaSoa ? passoOnda : -passoOnda));
        if (ondaGanho <= 0.0f)
            ondaSoa = s.wave;
        k = std::abs (kAlvo - k) < 1.0e-5f ? kAlvo : k + kCoef * (kAlvo - k);
        const float resonanceComp = 0.35f + 0.65f * k * 0.5f;   // a ressonância não faz saltar o volume
        const float waveGain = ondaGanho * (ondaSoa == Wave::saw ? 1.7f : ondaSoa == Wave::pad ? 2.0f : 1.0f);

        float osc;
        switch (ondaSoa)
        {
            case Wave::square:     osc = squareOut; break;
            case Wave::octaveDown: osc = subOut; break;
            default:
                trackedGain += trackedCoef * ((tracked ? 1.0f : 0.0f) - trackedGain);
                osc = nextTrackedOscillator (ondaSoa) * trackedGain;
                break;
        }

        // Filtro passa-baixo ressonante; a palheta abre-o. Coeficientes a cada 16 amostras.
        if (--coefCountdown <= 0)
        {
            coefCountdown = 16;
            const float envNorm = juce::jmin (1.0f, env / 0.25f);
            const float fc = juce::jmin ((float) rate * 0.45f, baseCutoff * std::exp2 (envAmount * envNorm));
            g = std::tan (juce::MathConstants<float>::pi * fc / (float) rate);
        }
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1, a3 = g * a2;
        const float v3 = osc - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        out[i] = v2 * resonanceComp * waveGain * env * gate * swell;
    }
}
}
