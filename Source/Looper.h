#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <vector>

// Looper mono, como um pedal de loop com um só botão:
//   vazio -> (botão) a gravar -> (botão) a tocar -> (botão) a sobrepor -> (botão) a tocar -> ...
//   Parar: o loop fica guardado e em silêncio; o botão volta a tocá-lo do início.
//   Apagar: esvazia o loop.
// Os comandos vêm de qualquer thread (interface ou MIDI) e são aplicados na thread de áudio.
namespace loop
{
    class Looper
    {
    public:
        enum class State { empty = 0, recording = 1, playing = 2, overdubbing = 3, stopped = 4 };

        void prepare (double sampleRate, double maxSeconds);

        void press() { pending.fetch_or (pressCmd); }
        void stop()  { pending.fetch_or (stopCmd); }
        void clear() { pending.fetch_or (clearCmd); }
        // Desfaz a última camada sobreposta (só a última, como nos pedais de loop).
        void undo()  { pending.fetch_or (undoCmd); }
        bool canUndo() const { return uiCanUndo.load(); }
        // Meia velocidade: o loop toca uma oitava abaixo e com o dobro da duração. O que se
        // sobrepuser a meia velocidade fica uma oitava acima quando voltar à velocidade normal.
        void setHalfSpeed (bool half) { halfSpeed = half; }
        bool isHalfSpeed() const { return halfSpeed.load(); }

        // io: o som que entra no looper; o loop é SOMADO aqui. level: volume do loop (ganho).
        void process (float* io, int numSamples, float level);

        State getState() const { return (State) uiState.load(); }
        double getLengthSeconds() const { return uiLength.load() / rate; }
        double getPositionSeconds() const { return uiPosition.load() / rate; }

    private:
        static constexpr int pressCmd = 1, stopCmd = 2, clearCmd = 4, undoCmd = 8;
        void handleCommands();
        void restoreUndo();
        float boundaryGain (int index) const;

        double rate = 48000.0;
        std::vector<float> buffer, undoBuffer;
        int length = 0, position = 0, fade = 240;   // position: onde se grava a primeira passagem
        double playPos = 0.0;                        // onde se toca (fracionário a meia velocidade)
        int undoStart = 0, undoCovered = 0, lastUndoIndex = -1;
        std::atomic<bool> halfSpeed { false }, uiCanUndo { false };
        State state = State::empty;
        juce::SmoothedValue<float> playGain;
        std::atomic<int> pending { 0 }, uiState { 0 }, uiLength { 0 }, uiPosition { 0 };
    };

    // Metrónomo: um clique curto em cada tempo, mais agudo no primeiro de cada quatro.
    class Metronome
    {
    public:
        void prepare (double sampleRate);
        // Soma o clique em todos os canais de 'buffer'. bpm <= 0 não toca.
        void process (juce::AudioBuffer<float>& buffer, int numSamples, bool on, double bpm, float level);
        void restart() { samplesToBeat = 0.0; beat = 0; }

    private:
        double rate = 48000.0, samplesToBeat = 0.0, phase = 0.0, increment = 0.0;
        int beat = 0, clickLeft = 0, clickLength = 0;
        float clickEnv = 0.0f, clickDecay = 0.0f;
        bool wasOn = false;
    };
}
