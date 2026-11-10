#include "Looper.h"

namespace loop
{
void Looper::prepare (double sampleRate, double maxSeconds)
{
    rate = sampleRate;
    buffer.assign ((size_t) (sampleRate * maxSeconds), 0.0f);
    fade = juce::jmax (1, (int) (0.005 * sampleRate));   // 5 ms nas pontas do loop, sem estalos
    playGain.reset (sampleRate, 0.01);
    playGain.setCurrentAndTargetValue (0.0f);
    length = position = 0;
    state = State::empty;
    pending = 0;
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
        return;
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
        return;
    }
    if ((cmd & pressCmd) != 0)
    {
        switch (state)
        {
            case State::empty:       state = State::recording; length = position = 0; break;
            case State::recording:   length = position; position = 0; state = length > 0 ? State::playing : State::empty; break;
            case State::playing:     state = State::overdubbing; break;
            case State::overdubbing: state = State::playing; break;
            case State::stopped:     state = State::playing; position = 0; break;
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
                state = State::playing;
            }
            continue;
        }

        const float g = playGain.getNextValue();
        if (length <= 0)
            continue;
        if (g > 0.0f)
            io[i] += level * g * buffer[(size_t) position] * boundaryGain (position);
        if (state == State::overdubbing)
            buffer[(size_t) position] += in;
        if (state == State::playing || state == State::overdubbing || g > 0.0f)
            position = (position + 1) % length;
    }

    uiState = (int) state;
    uiLength = state == State::recording ? position : length;
    uiPosition = position;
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
