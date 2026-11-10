#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <vector>

// Afinador. A thread de áudio só copia a guitarra para um anel de amostras (push).
// A análise (analyse) corre noutra thread, a da interface, e usa o algoritmo YIN
// (de Cheveigné e Kawahara, 2002, um método publicado e livre): procura o atraso em que o
// sinal mais se parece consigo próprio; esse atraso é o período da nota.
namespace tuner
{
    struct Reading
    {
        bool valid = false;
        float hz = 0.0f;
        int midiNote = -1;     // nota mais próxima
        float cents = 0.0f;    // desvio dessa nota, -50 a +50
    };

    // Converte uma frequência na nota mais próxima e no desvio em cents (Lá = 440 Hz).
    Reading readingFor (float hz);

    class PitchTracker
    {
    public:
        void prepare (double sampleRate);
        void push (const float* samples, int numSamples);   // thread de áudio, sem alocar
        Reading analyse();                                   // outra thread

        // YIN numa janela já copiada (público para os testes).
        static float yin (const float* x, int windowSize, int maxLag, double sampleRate, float& clarity);

    private:
        double rate = 48000.0;
        std::vector<float> ring, work;
        std::atomic<juce::uint32> written { 0 };
        int windowSize = 2048, maxLag = 800;
    };
}
