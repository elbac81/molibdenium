#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>

// Sintetizador de guitarra, para misturar com o som da guitarra. Escrito de raiz, com técnicas
// clássicas e publicadas:
//   - Quadrada: a guitarra filtrada passa por um comparador (Schmitt trigger) e vira onda
//     quadrada, como nos sintetizadores de guitarra analógicos. Segue a guitarra na hora,
//     também com acordes (aí soa mais caótico, como um fuzz-sintetizador).
//   - Oitava abaixo: a mesma quadrada dividida por dois (flip-flop).
//   - Dente de serra e Pad: osciladores que seguem a nota. (v1.25: pela semelhança normalizada de McLeod e Wyvill, 2005, e com a nota já
//     apanhada uma leitura curta de 2 em 2 ms à volta dela, para os bends e o vibrato.) Desde a v1.08, depois de uma
//     palhetada só se analisa o som que veio depois dela, com uma janela que cresce: as notas agudas acertam-se em ~10 ms e as
//     graves em dois períodos, sem tocar a nota anterior pelo meio. Num acorde tocam a nota que ele tem em comum (o baixo).
//   As transições das ondas usam PolyBLEP (V. Välimäki e A. Huovilainen, 2007), para não
//   haver aliasing.
//   - Supersaw (v1.23): sete dentes de serra, com os desvios, a curva da Desafinação e o passa-alto na nota medidos por A. Szabo («How to
//     Emulate the Super Saw», KTH, 2010) no sintetizador dos anos 90 que a inventou.
//   - Filtro de 24 dB (v1.23): quatro passa-baixos em escada com realimentação, resolvidos sem atraso (forma TPT, V. Zavalishin), e a
//     tangente hiperbólica do par diferencial da entrada (A. Huovilainen, DAFx-04): a ressonância canta sem rebentar.
//   - Filtro passa-baixo ressonante (state variable filter, forma TPT de V. Zavalishin) que
//     abre com a força da palheta (Envelope), e um Ataque para o som entrar devagar.
// O volume do sintetizador segue o da guitarra (o envelope da palheta).
namespace synth
{
    class GuitarSynth
    {
    public:
        enum class Wave { square = 0, octaveDown = 1, saw = 2, pad = 3, supersaw = 4 };

        struct Settings
        {
            Wave wave = Wave::square;
            float filter = 6.0f;      // 0..10: corte de 80 Hz a 8 kHz
            float resonance = 3.0f;   // 0..10
            float envelope = 5.0f;    // 0..10: quanto a palheta abre o filtro (até 4 oitavas)
            float attack = 0.0f;      // 0..10: de imediato a ~1,2 s
            float detune = 0.0f;      // (v1.23) 0..1: um segundo oscilador ao lado do primeiro (até 25 cents); no Pad e na Supersaw, abre as vozes
            // (v1.25) Tudo a zero = o som de sempre.
            float sustentacao = 0.0f; // 0..1: quanto a nota aguenta o volume da palhetada, em vez de morrer com a corda
            float sub = 0.0f;         // 0..1: uma quadrada uma oitava abaixo, por baixo da onda
            float queda = 0.0f;       // 0..10: o filtro abre com a palhetada e fecha sozinho (2 s a 40 ms); 0 = segue a corda
            bool quatroPolos = false; // (v1.23) o filtro de 24 dB por oitava, no lugar do de 12
        };

        void prepare (double sampleRate);
        void reset();

        // in: a guitarra crua. out: o som do sintetizador (substitui o que lá estiver), com
        // picos parecidos com os da guitarra.
        void process (const float* in, float* out, int numSamples, const Settings& settings);

        float getTrackedHz() const { return uiHz.load(); }   // 0 = sem nota (para a interface)
        static float cutoffFor (float filterKnob) { return 80.0f * std::pow (100.0f, juce::jlimit (0.0f, 10.0f, filterKnob) / 10.0f); }

    private:
        void analysePitch();
        float procuraAltura (int quantas, int ate, float& clareza);
        bool acompanhaNota();         // (v1.25) a nota que já soa, de perto: bends e vibrato sem atraso
        bool haPalhetada (float a);   // (v1.08) uma nota nova: o pico de agora contra o dos 20 ms anteriores
        float nextTrackedOscillator (Wave wave);
        void deslizaNota();                              // o portamento, uma vez por amostra
        float segundoOscilador (Wave wave);              // (v1.23) o da Desafinação
        float escada (float x);                          // (v1.23) o filtro de 24 dB

        double rate = 48000.0;

        // Seguimento da forma de onda (quadrada e oitava abaixo)
        float hpState = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f, lp1 = 0.0f, lp2 = 0.0f, lpCoef = 0.0f;
        float trackEnv = 0.0f, prevTrack = 0.0f;
        bool high = false;
        float square = -1.0f, sub = -1.0f;
        float pendingSquare = 0.0f, pendingSub = 0.0f;   // um passo da amostra anterior ainda por corrigir

        // Envelope da palheta e deteção de ataques
        float env = 0.0f, envAttack = 0.0f, envRelease = 0.0f;
        float fast = 0.0f, slow = 0.0f, fastRelease = 0.0f, slowRelease = 0.0f;
        int refractory = 0, refractoryLength = 0;
        float swell = 1.0f, gate = 0.0f;

        // Seguimento da nota (decimado para ~12 kHz)
        int decimation = 4, decimCount = 0, hop = 64, sinceAnalysis = 0;
        float decimSum = 0.0f;
        double decimRate = 12000.0;
        std::vector<float> ring, window, scratch;
        int ringPos = 0, ringFilled = 0, windowSize = 384, maxLag = 200;
        float targetHz = 0.0f, hz = 110.0f, glide = 0.0f;
        bool tracked = false;
        // (v1.08) A seguir a uma palhetada: amostras reduzidas desde ela, e a última altura encontrada, à espera de confirmação.
        int desdePalheta = 1 << 20;
        int voltaCompleta = 0;
        float candidata = 0.0f;
        int repetida = 0;
        std::vector<float> picos;     // o pico de cada milissegundo
        int picoPos = 0, picoConta = 0;
        float picoAgora = 0.0f, subida = 0.0f;
        float trackedGain = 0.0f, trackedCoef = 0.0f;
        int glideCountdown = 0;
        double phase1 = 0.0, phase2 = 0.0, phaseSub = 0.0;
        std::atomic<float> uiHz { 0.0f };

        // (v1.25) A Sustentação (o pico desta nota e o ganho que ela dá agora), o sub e a Queda do filtro.
        float notaPico = 0.0f, segura = 1.0f, seguraAlvo = 1.0f, subNow = 0.0f, filtroEnv = 0.0f;
        int desdeAtaque = 1 << 20;
        double faseSubNota = 0.0;

        // Filtro
        float ic1 = 0.0f, ic2 = 0.0f, g = 0.0f, k = 1.0f;
        int coefCountdown = 0;
        std::array<float, 4> degrau {};                  // o filtro de 24 dB
        float escadaMix = 0.0f;                          // a passagem entre os dois filtros
        float detuneNow = 0.0f, detuneRazao = 1.0f, detunePeso = 0.0f;
        double faseB = 0.0;
        std::array<double, 7> fases {}, razoes {};       // a Supersaw
        float altoS1 = 0.0f, altoS2 = 0.0f, altoG = 0.0f;
        // (v1.03) A ressonância desliza; a onda nova espera que a antiga saia (5 ms).
        bool comeca = true;
        Wave ondaSoa = Wave::square;
        float ondaGanho = 1.0f;
    };
}
