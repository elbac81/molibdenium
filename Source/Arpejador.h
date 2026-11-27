#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

// Arpejador: ouve a guitarra, mede o andamento por alguns ataques (2 a 8, 3 por omissão), identifica o acorde
// e toca-o em arpejo, em ciclo, num sintetizador interno e em notas MIDI.
//
// Algoritmos (todos clássicos, escritos de raiz, sem bibliotecas de terceiros):
//   - Ataques: dois envelopes do volume, um rápido e um lento. Há um ataque quando o rápido
//     sobe de repente acima do lento e de um limiar absoluto.
//   - Acorde: uma janela de 150 ms, 100 ms depois do ataque (para fugir ao ruído da palheta),
//     com janela de Hann e FFT de 16384 pontos. Para cada nota da guitarra soma-se a energia
//     da fundamental e dos harmónicos; escolhe-se a nota mais forte, retiram-se os harmónicos
//     dela do espetro e repete-se. As notas encontradas dão um chromagram (12 valores), que
//     se compara com modelos de acordes (maior, menor, sétima, ...). Ganha o que encaixa melhor.
namespace arp
{
    class OnsetDetector
    {
    public:
        void prepare (double sampleRate);
        void reset();
        bool process (float x);   // true na amostra do ataque

    private:
        float fast = 0.0f, slow = 0.0f, peak = 0.0f;
        bool armed = true;
        float fastAttack = 0.0f, fastRelease = 0.0f, slowAttack = 0.0f, slowRelease = 0.0f;
        int holdoff = 0, holdoffLength = 0;
    };

    struct Chord
    {
        int root = -1;            // classe de nota (0 = Dó/C) ou -1 se não identificou
        int type = -1;            // índice em chordTypes()
        float score = 0.0f;       // semelhança com o modelo (0..1)
        int bassNote = -1;        // nota MIDI mais grave que pertence ao acorde
        std::array<int, 8> notes {};   // notas do arpejo, da mais grave para a mais aguda
        int numNotes = 0;

        bool isValid() const { return root >= 0 && numNotes > 0; }
        juce::String getName() const;
    };

    struct ChordType
    {
        const char* suffix;
        std::vector<int> intervals;
    };
    const std::vector<ChordType>& chordTypes();

    juce::String noteName (int midiNote, bool withOctave);

    class ChordDetector
    {
    public:
        static constexpr int fftOrder = 14;
        static constexpr int fftSize = 1 << fftOrder;

        ChordDetector();
        void prepare (double sampleRate);
        Chord analyse (const float* samples, int numSamples);   // sem alocar memória
        const std::array<float, 12>& getChroma() const { return chroma; }

    private:
        float peakAround (double hz) const;
        void removeHarmonics (int midiNote);

        juce::dsp::FFT fft { fftOrder };
        std::vector<float> fftData, spectrum;
        std::array<float, 12> chroma {};
        double rate = 48000.0;
    };

    class Arpeggiator
    {
    public:
        enum class State { off = 0, listening = 1, playing = 2 };
        enum class Pattern { up = 0, down = 1, upDown = 2, random = 3, twoOctaves = 4 };

        // De onde vem o andamento: dos ataques, de batidas no botão Tap, ou do anfitrião (DAW).
        enum class TempoSource { attacks = 0, tap = 1, host = 2 };

        struct Settings
        {
            bool enabled = false;
            Pattern pattern = Pattern::up;
            int stepsPerBeat = 2;    // 2 colcheias, 4 semicolcheias, 3 tercinas, 1 semínimas
            float swing = 0.0f;      // 0..1: atrasa as notas pares até 1/3 do passo (shuffle de tercina)
            float gate = 0.8f;       // duração de cada nota, em fração do passo (0,1 a 1)
            int wave = 0;            // som: 0 pluck, 1 quadrada, 2 dente de serra, 3 sino (FM)
            float tone = 6.0f;       // brilho do som (0..10)
            float synthGain = 0.3f;
            double hostBpm = 0.0;    // > 0: segue o andamento do anfitrião
            int attacksNeeded = 3;   // quantos ataques ouve antes de começar (2 a 8)
        };

        void prepare (double sampleRate, int maxBlockSize);

        // Uma batida de Tap neste bloco, na amostra 'offsetInBlock'. Chamar antes de process(),
        // por ordem. Duas ou mais batidas seguidas dão o andamento; depois basta tocar o acorde uma vez.
        void tap (int offsetInBlock);

        // in: a guitarra (mono). out: o sintetizador é SOMADO aqui. midiOut: recebe as notas.
        void process (const float* in, float* out, int numSamples, juce::MidiBuffer& midiOut, const Settings& settings);

        // Estado para a interface (lido noutra thread).
        struct Status
        {
            State state = State::off;
            int attacks = 0;
            int attacksNeeded = 3;
            float bpm = 0.0f;
            int taps = 0;   // quantas vezes o Tap deu um andamento novo (para o delay o seguir em Livre)
            TempoSource source = TempoSource::attacks;
            Chord chord;
        };
        Status getStatus() const;

        static constexpr int midiChannel = 1;

    private:
        void startCapture (juce::int64 when);
        void feedCapture (const float* in, int numSamples, juce::int64 blockStart);
        void onAttack (juce::int64 when);
        void startStep (int offsetInBlock, juce::MidiBuffer& midiOut, float synthGain);
        void stopNotes (juce::MidiBuffer& midiOut, int offset);
        void onTap (juce::int64 when);
        int nextNote();
        bool tempoIsFixed() const { return source != TempoSource::attacks; }

        double rate = 48000.0;
        juce::int64 now = 0;
        State state = State::off;

        OnsetDetector onsets;
        ChordDetector detector;
        Chord chord;

        // Ataques para o andamento.
        static constexpr int maxAttacks = 8;
        std::array<juce::int64, maxAttacks> attackTimes {};
        int attacksNeeded = 3;
        int numAttacks = 0;
        double beatSamples = 0.0;
        TempoSource source = TempoSource::attacks;

        // Tap: batidas pendentes deste bloco e as últimas batidas.
        std::array<int, 16> pendingTaps {};
        int numPendingTaps = 0;
        std::array<juce::int64, 4> tapTimes {};
        int numTaps = 0;
        juce::Random random { 12345 };
        int lastRandom = -1;

        // Captura do acorde.
        std::vector<float> capture;
        juce::int64 captureStart = -1;
        int captured = 0;

        // Arpejo.
        Pattern pattern = Pattern::up;
        int stepsPerBeat = 2, wave = 0;
        float swing = 0.0f, gate = 0.8f, toneCoef = 1.0f, toneState = 0.0f, releaseCoef = 0.99f;
        bool oddStep = false;   // a próxima nota é a "par" do swing
        double nextStep = 0.0;
        int step = 0;
        int midiNoteOn = -1;
        juce::int64 midiNoteOffAt = -1;

        // Sintetizador: algumas vozes em rotação, cada nota decai sozinha.
        struct Voice { double phase = 0.0, increment = 0.0, modPhase = 0.0; float env = 0.0f, attack = 1.0f; int hold = 0; };
        std::array<Voice, 4> voices;
        int nextVoice = 0;
        float decay = 0.9999f, attackStep = 0.01f;

        // Para a interface.
        std::atomic<int> uiState { 0 }, uiAttacks { 0 }, uiAttacksNeeded { 3 }, uiSource { 0 }, uiRoot { -1 }, uiType { -1 }, uiBass { -1 }, uiNumNotes { 0 };
        std::atomic<float> uiBpm { 0.0f };
        std::atomic<int> uiTaps { 0 };
        std::array<std::atomic<int>, 8> uiNotes {};
        void publish();
    };
}
