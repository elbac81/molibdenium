#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Adaa.h"
#include "Oitava.h"

// Pedais novos da v0.7. Todos com técnicas clássicas, escritas de raiz:
//   - Octaver: divisor de frequência por flip-flop (o método dos octavers analógicos dos anos 70).
//     O sinal filtrado muda de sinal a cada dois cruzamentos por zero, o que dá uma oitava abaixo.
//     Só funciona bem com notas soltas (é monofónico), como os pedais clássicos.
//   - Fuzz: muito ganho e corte assimétrico (tanh com polarização), sobreamostrado 4x,
//     com um filtro de Tom e Nível.
//   - Wah: filtro passa-banda ressonante (state variable filter) varrido pelo pedal de expressão,
//     de 350 Hz a 2,2 kHz.
//   - Overdrive: corte suave (tanh) depois de tirar os graves (o "bossa" nos médios dos overdrives
//     clássicos), com Tom e Nível. Mais leve do que o Fuzz: menos ganho e sem polarização.
//   - Tremolo: o volume a subir e a descer com um LFO senoidal (Velocidade e Profundidade).
// Cada um entra e sai com uma rampa curta, sem estalos.
namespace fx
{
    // Rampa de ligar/desligar: 1 = ligado, 0 = desligado.
    class Bypass
    {
    public:
        void prepare (double sampleRate) { mix.reset (sampleRate, 0.02); mix.setCurrentAndTargetValue (0.0f); }
        void setOn (bool on) { mix.setTargetValue (on ? 1.0f : 0.0f); }
        bool isActive() const { return mix.isSmoothing() || mix.getTargetValue() > 0.0f; }
        float next() { return mix.getNextValue(); }

    private:
        juce::SmoothedValue<float> mix;
    };

    // Octaver com três modos:
    //   Clássico - o divisor por flip-flop (ver acima). Sem atraso, som de pedal analógico.
    //   Natural  - notas soltas, a guitarra a meia velocidade (ver Oitava.h). Soa a guitarra.
    //   Acordes  - phase vocoder (ver Oitava.h). Funciona com acordes; a oitava tem ~43 ms de atraso.
    //   Acordes rápido - o mesmo com metade da janela: ~21 ms, mas separa pior os acordes graves.
    class Octaver
    {
    public:
        enum class Mode { classic = 0, natural = 1, chords = 2, chordsFast = 3 };

        void prepare (double sampleRate);
        void reset();
        // octave: nível da oitava abaixo (0..1); dry: nível do som direto (0..1).
        void process (float* data, int numSamples, bool on, float octave, float dry, Mode mode = Mode::classic);

        // Ganhos dos modos novos, para soarem ao mesmo volume que o Clássico (calibrados nos testes).
        static constexpr float naturalGain = 1.7f, chordsGain = 1.7f;

    private:
        NaturalOctave natural;
        ChordOctave chords, chordsFast;
        Mode lastMode = Mode::classic;
        bool wasActive = false;

        double rate = 48000.0;
        Bypass bypass;
        float hpState = 0.0f, hpPrev = 0.0f, lp1 = 0.0f, lp2 = 0.0f, out1 = 0.0f, out2 = 0.0f;
        float hpCoef = 0.0f, lpCoef = 0.0f, outCoef = 0.0f;
        float env = 0.0f, envAttack = 0.0f, envRelease = 0.0f;
        bool high = false;
        float sign = 1.0f;
        juce::SmoothedValue<float> octaveLevel, dryLevel;
    };

    class Fuzz
    {
    public:
        void prepare (double sampleRate, int maxBlockSize);
        void reset();
        // drive, tone e level de 0 a 10.
        void process (juce::dsp::AudioBlock<float>& mono, bool on, float drive, float tone, float level);
        double getLatency() const { return oversampling.getLatencyInSamples(); }

        static float shape (float u);   // a curva de corte (pública para os testes)
        static double shapeD (double u);
        static double shapeAntiderivative (double u);

    private:
        double rate = 48000.0;
        Bypass bypass;
        juce::dsp::Oversampling<float> oversampling { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
        std::vector<float> dry;
        juce::SmoothedValue<float> gain, outGain, toneCoef;
        float preHp = 0.0f, preHpPrev = 0.0f, preHpCoef = 0.0f;
        float dcState = 0.0f, dcPrev = 0.0f, dcCoef = 0.0f;
        float toneState = 0.0f;
        adaa::FirstOrder curve;   // a curva com anti-aliasing (ver Adaa.h)
    };

    // Overdrive: filtro passa-altos de 1.ª ordem a 720 Hz (com um quarto do som inteiro por cima,
    // para não ficar fino), ganho de +12 a +42 dB, tanh com anti-aliasing por antiderivada (ver
    // Adaa.h), filtro de Tom (passa-baixos de 1,2 a 7 kHz) e Nível. Com o Nível a 5, fica perto do
    // volume da guitarra sem pedal com qualquer Drive (o Nível compensa o Drive). Sem
    // sobreamostragem: não junta latência.
    class Overdrive
    {
    public:
        void prepare (double sampleRate);
        void reset();
        // drive, tone e level de 0 a 10.
        void process (float* data, int numSamples, bool on, float drive, float tone, float level);

        static double shapeD (double u) { return std::tanh (u); }
        static double shapeAntiderivative (double u) { return adaa::logCosh (u); }

    private:
        double rate = 48000.0;
        Bypass bypass;
        juce::SmoothedValue<float> gain, outGain, toneCoef;
        float hp = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f, toneState = 0.0f;
        adaa::FirstOrder curve;
    };

    // Tremolo: ganho = 1 - profundidade x (1 - cos)/2, com a fase a rodar à Velocidade. Aplica-se
    // ao canal do meio e ao "lado" do chorus (o estéreo treme junto).
    class Tremolo
    {
    public:
        void prepare (double sampleRate);
        void reset() { phase = 0.0; }
        // rateHz de 0,5 a 12; depth de 0 a 1.
        void process (float* mid, float* side, int numSamples, bool on, float rateHz, float depth);

    private:
        double rate = 48000.0, phase = 0.0;
        Bypass bypass;
        juce::SmoothedValue<float> depthNow, rateNow;
    };

    // EQ gráfico de 5 bandas, ±12 dB cada, nas frequências clássicas dos EQ gráficos para guitarra
    // (80, 240, 750, 2200 e 6600 Hz: graves, corpo, médios, ataque e brilho). Cada banda é um filtro
    // de pico das fórmulas do "Audio EQ Cookbook" de R. Bristow-Johnson (públicas), com Q 0,9 (cerca
    // de 1,5 oitavas, as bandas vizinhas sobrepõem-se um pouco, como num EQ gráfico).
    // Com tudo a 0 dB não mexe no som. Liga e desliga com rampa.
    class GraphicEq
    {
    public:
        static constexpr int numBands = 5;
        static constexpr std::array<float, numBands> frequencies { 80.0f, 240.0f, 750.0f, 2200.0f, 6600.0f };
        static constexpr float q = 0.9f;

        void prepare (double sampleRate);
        void reset();
        void process (float* data, int numSamples, bool on, const std::array<float, numBands>& gainsDb);

        // Resposta (dB) numa frequência, para os testes.
        static double responseDb (double sampleRate, const std::array<float, numBands>& gainsDb, double hz);

    private:
        double rate = 48000.0;
        Bypass bypass;
        std::array<juce::dsp::IIR::Filter<float>, numBands> filters;
        std::array<float, numBands> lastGains { 99.0f, 99.0f, 99.0f, 99.0f, 99.0f };
    };

    // Compressor de pedal, com dois botões como os clássicos: Sustain (quanto comprime) e Nível.
    // Detetor do pico em dB, ataque 5 ms, libertação 150 ms, joelho suave de 6 dB.
    class Compressor
    {
    public:
        void prepare (double sampleRate);
        void reset() { envDb = -120.0f; }
        void process (float* data, int numSamples, bool on, float sustain, float level);
        float getGainReductionDb() const { return reductionDb.load(); }

        // Ganho estático (dB) para um nível de entrada (dB), para os testes.
        static float gainDb (float inputDb, float thresholdDb, float ratio);

    private:
        Bypass bypass;
        float envDb = -120.0f, attack = 0.0f, release = 0.0f;
        juce::SmoothedValue<float> makeup;
        std::atomic<float> reductionDb { 0.0f };
    };

    class Wah
    {
    public:
        void prepare (double sampleRate);
        void reset();
        // position: 0 (calcanhar, graves) a 1 (ponta, agudos).
        void process (float* data, int numSamples, bool on, float position);
        static float frequencyFor (float position) { return 350.0f * std::pow (2200.0f / 350.0f, juce::jlimit (0.0f, 1.0f, position)); }

    private:
        double rate = 48000.0;
        Bypass bypass;
        juce::SmoothedValue<float> pos;
        float ic1 = 0.0f, ic2 = 0.0f;
    };
}
