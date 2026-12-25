#include "Looper.h"

namespace loop
{
void Looper::prepare (double sampleRate, double maxSeconds)
{
    if (juce::exactlyEqual (sampleRate, rate) && buffer.size() == (size_t) (sampleRate * maxSeconds) && length > 0
        && state != State::empty && state != State::recording)
    {
        // (v1.05) A mesma placa a reabrir (soltou-se o cabo): o loop fica, parado; o botão volta a tocá-lo.
        playGain.reset (sampleRate, 0.01);
        playGain.setCurrentAndTargetValue (0.0f);
        playPos = 0.0;
        state = State::stopped;
        pending = 0;
        return;
    }
    rate = sampleRate;
    buffer.assign ((size_t) (sampleRate * maxSeconds), 0.0f);
    undoBuffer.assign (buffer.size(), 0.0f);
    lado.assign (buffer.size(), 0.0f);
    undoLado.assign (buffer.size(), 0.0f);
    fechaEm = 0;
    desfeito = false;
    numPicos = (int) buffer.size() / passoPico + 1;
    picosGuardados.reset (new std::atomic<float>[(size_t) numPicos]);
    for (int i = 0; i < numPicos; ++i)
        picosGuardados[(size_t) i].store (0.0f);
    fade = juce::jmax (1, (int) (0.005 * sampleRate));   // 5 ms nas pontas do loop, sem estalos
    playGain.reset (sampleRate, 0.01);
    playGain.setCurrentAndTargetValue (0.0f);
    length = position = 0;
    playPos = 0.0;
    undoCovered = 0;
    layers = 0;
    state = State::empty;
    pending = 0;
}

void Looper::restoreUndo()
{
    // Troca o loop com o que estava antes da última sobreposição, nas amostras por onde ela passou: desfaz, e outra vez refaz.
    for (int k = 0; k < undoCovered; ++k)
    {
        const int i = (undoStart + k) % length;
        std::swap (buffer[(size_t) i], undoBuffer[(size_t) i]);
        std::swap (lado[(size_t) i], undoLado[(size_t) i]);
    }
}

int Looper::fechoAcertado (int amostras) const
{
    if (bpmAcerto <= 0.0 || amostras <= 0)
        return amostras;
    const double tempo = 60.0 * rate / bpmAcerto, compasso = 4.0 * tempo;
    const double unidade = (double) amostras >= 0.75 * compasso ? compasso : tempo;
    double alvo = juce::jmax (1.0, std::round ((double) amostras / unidade)) * unidade;
    while (alvo > (double) buffer.size() && alvo > unidade)   // não cabe na memória: o compasso de antes
        alvo -= unidade;
    return alvo > (double) buffer.size() ? amostras : juce::roundToInt (alvo);
}

void Looper::fechaGravacao (int comprimento)
{
    length = juce::jlimit (0, (int) buffer.size(), comprimento);
    position = 0;
    playPos = 0.0;
    fechaEm = 0;
    state = length > 0 ? State::playing : State::empty;
    layers = length > 0 ? 1 : 0;
}

void Looper::handleCommands()
{
    const int cmd = pending.exchange (0);
    if (cmd == 0)
        return;

    if ((cmd & clearCmd) != 0)
    {
        state = State::empty;
        length = position = 0;
        playPos = 0.0;
        undoCovered = 0;
        layers = 0;
        fechaEm = 0;
        desfeito = false;
        return;
    }
    if ((cmd & undoCmd) != 0 && length > 0 && desfeito && state != State::recording)
    {
        // (v1.12) Refazer: a camada desfeita volta.
        restoreUndo();
        refazPicos();
        desfeito = false;
        ++layers;
    }
    else if ((cmd & undoCmd) != 0 && length > 0 && (undoCovered > 0 || state == State::overdubbing))
    {
        // (a sobrepor sem nada escrito ainda: a camada acabada de abrir sai na mesma)
        restoreUndo();
        refazPicos();
        desfeito = undoCovered > 0;
        layers = juce::jmax (1, layers - 1);
        if (state == State::overdubbing)
            state = State::playing;
    }
    if ((cmd & stopCmd) != 0)
    {
        if (state == State::recording)
        {
            // A parar não se espera pelo compasso: fica o que cabe até aqui (ou tudo, se nem um coube).
            const int alvo = fechoAcertado (position);
            length = alvo <= position ? alvo : position;
            layers = length > 0 ? 1 : 0;
            fechaEm = 0;
        }
        if (state != State::empty && length > 0)
            state = State::stopped;
        else
            state = State::empty;
        position = 0;
        playPos = 0.0;
        return;
    }
    if ((cmd & pressCmd) != 0)
    {
        switch (state)
        {
            case State::empty:
                state = State::recording;
                length = position = 0;
                undoCovered = 0;
                fechaEm = 0;
                desfeito = false;
                for (int b = 0; b < numPicos; ++b)
                    picosGuardados[(size_t) b].store (0.0f, std::memory_order_relaxed);
                break;
            case State::recording:
                if (fechaEm > 0)
                    break;   // já está à espera do compasso
                if (const int alvo = fechoAcertado (position); alvo > position)
                    fechaEm = alvo;   // continua a gravar até lá
                else
                    fechaGravacao (alvo);
                break;
            case State::playing:
                // Camada nova: a anterior deixa de se poder desfazer.
                state = State::overdubbing;
                undoStart = juce::jlimit (0, juce::jmax (0, length - 1), (int) playPos);
                undoCovered = 0;
                desfeito = false;
                lastUndoIndex = -1;
                ++layers;
                break;
            case State::overdubbing: state = State::playing; break;
            case State::stopped:     state = State::playing; playPos = 0.0; break;
        }
    }
}

void Looper::notaPico (int index, float valor)
{
    auto& p = picosGuardados[(size_t) (index / passoPico)];
    const float a = std::abs (valor);
    if (a > p.load (std::memory_order_relaxed))
        p.store (a, std::memory_order_relaxed);
}

void Looper::refazPicos()
{
    for (int b = 0; b * passoPico < length; ++b)
    {
        float m = 0.0f;
        for (int i = b * passoPico; i < juce::jmin (length, (b + 1) * passoPico); ++i)
            m = juce::jmax (m, std::abs (buffer[(size_t) i]));
        picosGuardados[(size_t) b].store (m, std::memory_order_relaxed);
    }
}

void Looper::picos (float* saida, int n) const
{
    const int total = uiLength.load();
    const int usados = juce::jmin (numPicos, (total + passoPico - 1) / passoPico);
    for (int i = 0; i < n; ++i)
    {
        float m = 0.0f;
        if (usados > 0)
        {
            const int de = i * usados / n, ate = juce::jmax (de + 1, (i + 1) * usados / n);
            for (int b = de; b < ate && b < usados; ++b)
                m = juce::jmax (m, picosGuardados[(size_t) b].load (std::memory_order_relaxed));
        }
        saida[i] = juce::jmin (1.0f, m);
    }
}

float Looper::boundaryGain (int i) const
{
    return juce::jmin (1.0f, (float) i / (float) fade, (float) (length - i) / (float) fade);
}

void Looper::process (float* io, float* side, int n, float level)
{
    handleCommands();
    playGain.setTargetValue (state == State::playing || state == State::overdubbing ? 1.0f : 0.0f);
    const double speed = halfSpeed.load() ? 0.5 : 1.0;

    for (int i = 0; i < n; ++i)
    {
        const float in = io[i], sideIn = side != nullptr ? side[i] : 0.0f;
        if (state == State::recording)
        {
            notaPico (position, in);
            lado[(size_t) position] = side != nullptr ? side[i] : 0.0f;
            buffer[(size_t) position++] = in;
            // Chegou ao compasso por que esperava, ou ao fim da memória: o loop fecha e começa a tocar.
            if ((fechaEm > 0 && position >= fechaEm) || position >= (int) buffer.size())
                fechaGravacao (position);
            continue;
        }

        const float g = playGain.getNextValue();
        if (length <= 0)
            continue;

        const int index = juce::jlimit (0, length - 1, (int) playPos);
        const float frac = (float) (playPos - (double) index);
        const int next = (index + 1) % length;
        if (g > 0.0f)
        {
            const float sample = buffer[(size_t) index] + frac * (buffer[(size_t) next] - buffer[(size_t) index]);
            io[i] += level * g * sample * boundaryGain (index);
            if (side != nullptr)
                side[i] += level * g * (lado[(size_t) index] + frac * (lado[(size_t) next] - lado[(size_t) index])) * boundaryGain (index);
        }
        if (state == State::overdubbing)
        {
            if (index != lastUndoIndex && undoCovered < length)
            {
                undoBuffer[(size_t) index] = buffer[(size_t) index];   // guarda antes de sobrepor
                undoLado[(size_t) index] = lado[(size_t) index];
                ++undoCovered;
                lastUndoIndex = index;
            }
            buffer[(size_t) index] += in * (float) speed;   // a meia velocidade, cada amostra é escrita duas vezes
            if (side != nullptr)
                lado[(size_t) index] += sideIn * (float) speed;
            notaPico (index, buffer[(size_t) index]);
        }
        if (state == State::playing || state == State::overdubbing || g > 0.0f)
        {
            playPos += speed;
            if (playPos >= (double) length)
                playPos -= (double) length;
        }
    }

    uiState = (int) state;
    uiLength = state == State::recording ? position : length;
    uiPosition = state == State::recording ? position : (int) playPos;
    uiCanUndo = undoCovered > 0 && length > 0 && ! desfeito;
    uiCanRedo = desfeito && length > 0;
    uiLayers = state == State::empty ? 0 : layers;
}

// --- O modo de um só botão ---

int BotaoUnico::carregou (double t, Looper::State estado)
{
    if (premido)
        largaVisto = false;   // carregou outra vez sem largar: este controlador não diz quando se larga
    premido = true;
    tPremido = t;
    nivelSegurar = 0;
    if (t - tUltimo <= duploToque)
    {
        // O segundo toque: para, e desfaz o que o primeiro começou.
        tUltimo = -100.0;
        segurarBloqueado = true;
        int a = para;
        if (antes == Looper::State::playing)
            a |= desfaz;   // começou uma camada: sai
        else if (antes == Looper::State::empty)
            a = apaga;     // começou a gravar: não fica nada
        return a;
    }
    antes = estado;
    tUltimo = t;
    segurarBloqueado = false;
    return carrega;
}

int BotaoUnico::largou (double)
{
    premido = false;
    largaVisto = true;
    return nada;
}

int BotaoUnico::avanca (double t)
{
    if (! premido || ! largaVisto || segurarBloqueado)
        return nada;
    if (nivelSegurar < 2 && t - tPremido >= segurarApaga)
    {
        nivelSegurar = 2;
        tUltimo = -100.0;
        return apaga;
    }
    if (nivelSegurar < 1 && t - tPremido >= segurarDesfaz)
    {
        nivelSegurar = 1;
        tUltimo = -100.0;
        return desfaz;
    }
    return nada;
}

void aplica (Looper& l, int a)
{
    // A ordem conta: o looper faz o desfazer antes do parar no mesmo bloco (handleCommands).
    if ((a & BotaoUnico::desfaz) != 0) l.undo();
    if ((a & BotaoUnico::apaga) != 0)  l.clear();
    if ((a & BotaoUnico::para) != 0)   l.stop();
    if ((a & BotaoUnico::carrega) != 0) l.press();
}

// --- Metrónomo ---

void Metronome::prepare (double sampleRate)
{
    rate = sampleRate;
    clickLength = (int) (0.03 * sampleRate);
    clickDecay = (float) std::exp (-1.0 / (0.006 * sampleRate));
    restart();
}

void Metronome::process (juce::AudioBuffer<float>& out, int n, bool on, double bpm, float level)
{
    if (! on || bpm <= 0.0)
    {
        wasOn = false;
        if (clickLeft <= 0)
            return;
    }
    else if (! wasOn)
    {
        wasOn = true;
        restart();
    }

    const double beatSamples = bpm > 0.0 ? 60.0 * rate / bpm : 0.0;
    for (int i = 0; i < n; ++i)
    {
        if (wasOn && samplesToBeat <= 0.0)
        {
            const double hz = beat == 0 ? 1600.0 : 1000.0;   // o primeiro tempo do compasso é mais agudo
            increment = juce::MathConstants<double>::twoPi * hz / rate;
            phase = 0.0;
            clickEnv = beat == 0 ? 1.0f : 0.6f;
            clickLeft = clickLength;
            beat = (beat + 1) % 4;
            ++tempos;
            samplesToBeat += beatSamples;
        }
        samplesToBeat -= 1.0;

        if (clickLeft > 0)
        {
            const float s = level * clickEnv * (float) std::sin (phase);
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.getWritePointer (ch)[i] += s;
            phase += increment;
            clickEnv *= clickDecay;
            --clickLeft;
        }
    }
}
}
