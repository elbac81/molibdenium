#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include "Adaa.h"

// Modelo interno do amplificador (usado quando o canal não tem modelo NAM):
//   Preamp    - até três andares de válvula (triodo), com o filtro de acoplamento antes de cada
//               andar e o corte de agudos (efeito Miller) depois. Corre sobreamostrado.
//   ToneStack - o circuito passivo graves/médios/agudos dos amplificadores clássicos (o "FMV"
//               da Fender e da Marshall), discretizado a partir da função de transferência
//               analógica (D. Yeh e J. O. Smith, DAFx 2006).
//   PowerAmp  - Profundidade (graves) e Presença (agudos), "sag" (a fonte cede com notas fortes)
//               e saturação simétrica do push-pull.

namespace amp
{
    // Filtros de um polo (baratos, para correr à taxa sobreamostrada).
    struct OnePoleHP
    {
        float a = 0.0f, x1 = 0.0f, y1 = 0.0f;
        void setCutoff (double sampleRate, float hz)
        {
            a = (float) (1.0 / (1.0 + juce::MathConstants<double>::twoPi * hz / sampleRate));
        }
        void reset() { x1 = y1 = 0.0f; }
        float process (float x) { y1 = a * (y1 + x - x1); x1 = x; return y1; }
    };

    struct OnePoleLP
    {
        float k = 1.0f, y1 = 0.0f;
        void setCutoff (double sampleRate, float hz)
        {
            k = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / sampleRate));
        }
        void reset() { y1 = 0.0f; }
        float process (float x) { y1 += k * (x - y1); return y1; }
    };

    // Curva do triodo: o lado positivo (a grelha conduz) satura mais cedo e mais suave
    // do que o negativo. A assimetria dá os harmónicos pares típicos da válvula.
    inline float triode (float u)
    {
        return u >= 0.0f ? std::tanh (u) : 1.6f * std::tanh (u / 1.6f);
    }
    inline double triodeD (double u) { return u >= 0.0 ? std::tanh (u) : 1.6 * std::tanh (u / 1.6); }
    inline double triodeAntiderivative (double u)   // contínua em 0 (as duas partes valem 0)
    {
        return u >= 0.0 ? adaa::logCosh (u) : 2.56 * adaa::logCosh (u / 1.6);
    }

    struct StageSpec
    {
        float gainMinDb, gainRangeDb;   // ganho do andar; só o primeiro depende do botão Gain
        float bias;                     // ponto de funcionamento (assimetria)
        float couplingHz;               // condensador de acoplamento antes do andar
        float millerHz;                 // corte de agudos depois do andar
    };

    enum class StackType { fender, marshall };

    struct Voicing
    {
        int numStages;
        std::array<StageSpec, 3> stages;
        float tightHz;                  // corte de graves à entrada do pré-amp
        StackType stack;
        float powerDrive;               // quanto o power amp satura
        float sag;                      // quanto a fonte cede com notas fortes
    };

    const Voicing& voicing (int amp);   // 0 = Clean, 1 = Crunch, 2 = Lead

    // Correção de volume (dB) do amp interno, por canal e posição do Gain (0 a 10): o som
    // distorcido é mais denso e soa mais alto com os mesmos picos. Medida com a guitarra
    // sintética dos testes e a ponderação K (BS.1770), para todos os canais e Gains soarem
    // ao mesmo volume. 'levelTrimEnabled' = false desliga-a (para a calibrar).
    float levelTrimDb (int amp, float gainKnob);
    inline bool levelTrimEnabled = true;

    class Preamp
    {
    public:
        void prepare (double oversampledRate);
        void setVoicing (int amp, float gainKnob, bool immediately);
        void process (float* data, size_t numSamples);   // à taxa sobreamostrada

    private:
        struct Stage
        {
            OnePoleHP coupling;
            OnePoleLP miller;
            adaa::FirstOrder curve;   // a curva do triodo com anti-aliasing
            float shift = 0.0f;       // deslocamento do ponto de funcionamento (resposta à palheta)
            juce::SmoothedValue<float> gain, bias, mix;
        };

        double rate = 192000.0;
        float chargeCoef = 0.0f, dischargeCoef = 0.0f, blockingAmount = 0.6f;

    public:
        // Resposta à palheta ("blocking"): ao tocar forte, a grelha da válvula conduz, carrega o
        // condensador de acoplamento e o ponto de funcionamento desloca-se (o som comprime e muda de
        // cor); depois recupera em ~150 ms. false desliga-a (para os testes compararem).
        static inline bool blockingEnabled = true;

    private:
        std::array<Stage, 3> stages;
        juce::SmoothedValue<float> makeup;
        int lastAmp = -1;
    };

    class ToneStack
    {
    public:
        void prepare (double sampleRate);
        void setControls (StackType type, float bass, float mid, float treble);   // botões de 0 a 10
        void reset() { z1 = z2 = z3 = 0.0; }
        void process (float* data, int numSamples);

        // Resposta do circuito numa frequência (para normalizar e para os testes).
        static double magnitude (StackType type, double sampleRate, float bass, float mid, float treble, double hz);

    private:
        struct Coefficients { double b[4], a[4]; };
        static Coefficients design (StackType type, double sampleRate, float bass, float mid, float treble);

        double rate = 48000.0;
        Coefficients c {};
        double z1 = 0.0, z2 = 0.0, z3 = 0.0;
        std::array<double, 2> makeup { 1.0, 1.0 };   // um por tipo de circuito
        StackType lastType = StackType::fender;
        float lastBass = -1.0f, lastMid = -1.0f, lastTreble = -1.0f;
    };

    class PowerAmp
    {
    public:
        void prepare (double sampleRate);
        void setControls (float presence, float depth, float drive, float sag);   // botões de 0 a 10
        void process (juce::dsp::AudioBlock<float>& mono);

    private:
        using Filter = juce::dsp::IIR::Filter<float>;
        double rate = 48000.0;
        Filter depthFilter, presenceFilter;
        float lastPresence = -1.0f, lastDepth = -1.0f;
        juce::SmoothedValue<float> drive, sag;
        float envelope = 0.0f, attack = 0.0f, release = 0.0f;
        adaa::FirstOrder curve;   // tanh com anti-aliasing (o power amp não é sobreamostrado)
        static double tanhD (double u) { return std::tanh (u); }
    };
}
