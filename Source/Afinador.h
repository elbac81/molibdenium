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
        int string = 0;        // com uma afinação escolhida: a corda (6 = a mais grave); 0 = cromático
    };

    // Afinações: 0 = cromático (a nota mais próxima); as outras procuram a corda mais próxima.
    const juce::StringArray& tuningNames();
    // Notas MIDI das cordas, da 6.ª (grave) à 1.ª. Vazio para o cromático.
    std::vector<int> tuningStrings (int tuning);

    // Converte uma frequência na nota (ou corda) mais próxima e no desvio em cents.
    Reading readingFor (float hz, float referenceHz = 440.0f, int tuning = 0);

    class PitchTracker
    {
    public:
        void prepare (double sampleRate);
        void push (const float* samples, int numSamples);   // thread de áudio, sem alocar
        Reading analyse (float referenceHz = 440.0f, int tuning = 0);   // outra thread

        // YIN numa janela já copiada (público para os testes).
        static float yin (const float* x, int windowSize, int maxLag, double sampleRate, float& clarity);
        // O mesmo, sem alocar memória (para a thread de áudio): 'scratch' com maxLag + 2 floats.
        static float yin (const float* x, int windowSize, int maxLag, double sampleRate, float& clarity, float* scratch);

    private:
        double rate = 48000.0;
        std::vector<float> ring, work;
        std::atomic<juce::uint32> written { 0 };
        int windowSize = 2048, maxLag = 800;
    };
}
