#include "Looper.h"

namespace loop
{
void Looper::prepare (double sampleRate, double maxSeconds)
{
    rate = sampleRate;
    buffer.assign ((size_t) (sampleRate * maxSeconds), 0.0f);
    undoBuffer.assign (buffer.size(), 0.0f);
    fade = juce::jmax (1, (int) (0.005 * sampleRate));   // 5 ms nas pontas do loop, sem estalos
    playGain.reset (sampleRate, 0.01);
    playGain.setCurrentAndTargetValue (0.0f);
    length = position = 0;
    playPos = 0.0;
    undoCovered = 0;
    state = State::empty;
    pending = 0;
}

void Looper::restoreUndo()
{
    // Repõe o que estava antes da última sobreposição, nas amostras por onde ela passou.
    for (int k = 0; k < undoCovered; ++k)
    {
        const int i = (undoStart + k) % length;
        buffer[(size_t) i] = undoBuffer[(size_t) i];
    }
    undoCovered = 0;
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
        return;
    }
    if ((cmd & undoCmd) != 0 && length > 0 && undoCovered > 0)
    {
        restoreUndo();
        if (state == State::overdubbing)
            state = State::playing;
    }
    if ((cmd & stopCmd) != 0)
    {
        if (state == State::recording)
            length = position;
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
                break;
            case State::recording:
                length = position;
                position = 0;
                playPos = 0.0;
                state = length > 0 ? State::playing : State::empty;
                break;
            case State::playing:
                // Camada nova: a anterior deixa de se poder desfazer.
                state = State::overdubbing;
                undoStart = juce::jlimit (0, juce::jmax (0, length - 1), (int) playPos);
                undoCovered = 0;
                lastUndoIndex = -1;
                break;
            case State::overdubbing: state = State::playing; break;
            case State::stopped:     state = State::playing; playPos = 0.0; break;
        }
    }
}

float Looper::boundaryGain (int i) const
{
    return juce::jmin (1.0f, (float) i / (float) fade, (float) (length - i) / (float) fade);
}

void Looper::process (float* io, int n, float level)
{
    handleCommands();
    playGain.setTargetValue (state == State::playing || state == State::overdubbing ? 1.0f : 0.0f);
    const double speed = halfSpeed.load() ? 0.5 : 1.0;

    for (int i = 0; i < n; ++i)
    {
        const float in = io[i];
        if (state == State::recording)
        {
            buffer[(size_t) position++] = in;
            if (position >= (int) buffer.size())
            {
                // Chegou ao fim da memória (60 s): o loop fecha e começa a tocar.
                length = position;
                position = 0;
                playPos = 0.0;
                state = State::playing;
            }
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
        }
        if (state == State::overdubbing)
        {
            if (index != lastUndoIndex && undoCovered < length)
            {
                undoBuffer[(size_t) index] = buffer[(size_t) index];   // guarda antes de sobrepor
                ++undoCovered;
                lastUndoIndex = index;
            }
            buffer[(size_t) index] += in * (float) speed;   // a meia velocidade, cada amostra é escrita duas vezes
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
    uiCanUndo = undoCovered > 0 && length > 0;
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
