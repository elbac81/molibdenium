#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <memory>
#include <atomic>
#include <vector>

// Afinador. A thread de áudio só copia a guitarra para um anel de amostras (push).
// A análise (analyse) corre noutra thread, a da interface, e usa o algoritmo YIN
// (de Cheveigné e Kawahara, 2002, um método publicado e livre): procura o atraso em que o
// sinal mais se parece consigo próprio; esse atraso é o período da nota. A função diferença
// faz-se pela FFT (a correlação), e o período afina-se depois a k períodos de distância
// (v0.34): o erro de uma fração de amostra divide-se por k, e as notas paradas ficam a
// menos de 0,1 cent.
namespace tuner
{
    struct Reading
    {
        bool valid = false;
        float hz = 0.0f;
        int midiNote = -1;     // nota mais próxima
        float cents = 0.0f;    // desvio dessa nota, -50 a +50
        int string = 0;        // com uma afinação escolhida: a corda (1 = a mais aguda); 0 = cromático
        float targetHz = 0.0f; // a frequência certa da nota (ou corda) alvo
    };

    // Afinações: 0 = cromático (a nota mais próxima); as outras procuram a corda mais próxima.
    // A ordem só cresce no fim (o parâmetro tuner_tuning guarda o número).
    const juce::StringArray& tuningNames();
    // Notas MIDI das cordas, da mais grave à 1.ª. Vazio para o cromático.
    std::vector<int> tuningStrings (int tuning);
    // A frequência mais grave que o afinador procura nesta afinação (o cromático chega ao Si
    // grave do baixo de 5 cordas).
    float lowestHz (int tuning, float referenceHz = 440.0f);

    // Converte uma frequência na nota (ou corda) mais próxima e no desvio em cents.
    Reading readingFor (float hz, float referenceHz = 440.0f, int tuning = 0);

    class PitchTracker
    {
    public:
        void prepare (double sampleRate);
        void push (const float* samples, int numSamples);   // thread de áudio, sem alocar
        // Outra thread (a da interface); também não reserva memória.
        Reading analyse (float referenceHz = 440.0f, int tuning = 0);

        // YIN numa janela já copiada (público para os testes).
        static float yin (const float* x, int windowSize, int maxLag, double sampleRate, float& clarity);
        // O mesmo, sem alocar memória (para a thread de áudio): 'scratch' com maxLag + 2 floats.
        static float yin (const float* x, int windowSize, int maxLag, double sampleRate, float& clarity, float* scratch);

    private:
        float coarse (int W, int lag, int fim, float& clarity);
        double refine (double tau, int fim) const;
        double rate = 48000.0;
        std::vector<float> ring, work, fftA, fftB, diff;
        std::vector<double> energy;   // somas acumuladas de x² (para a função diferença)
        std::unique_ptr<juce::dsp::FFT> fft;
        std::atomic<juce::uint32> written { 0 };
        int windowSize = 2048, span = 4800;
    };

    // Seguidor de nota para a thread de áudio (sem alocar): a guitarra é filtrada e reduzida a
    // ~12 kHz, e o YIN corre a cada ~5 ms numa janela de 32 ms. Só notas soltas.
    class LivePitch
    {
    public:
        // janela e passo em segundos; fMin: a nota mais grave que procura; clarezaMin: quanto o
        // período tem de se repetir (1 - o mínimo do YIN) para contar.
        void prepare (double sampleRate, double janela = 0.032, double fMin = 60.0, double passo = 0.005, float clarezaMin = 0.6f);
        void reset();
        void push (float x);                        // uma amostra da guitarra crua
        float getHz() const { return hz; }          // 0 = sem nota
        bool isNewNote() const { return newNote; }  // a última análise deu uma nota diferente
        float getLevel() const { return env; }      // o nível (envolvente) da guitarra filtrada

    private:
        void analyse();
        double rate = 48000.0, decimRate = 12000.0;
        int decimation = 4, decimCount = 0, hop = 60, sinceAnalysis = 0;
        int ringPos = 0, ringFilled = 0, windowSize = 384, maxLag = 200;
        float notaMin = 55.0f, clareza = 0.6f;
        float decimSum = 0.0f, hpState = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f, lp1 = 0.0f, lp2 = 0.0f, lpCoef = 0.0f;
        float env = 0.0f, envAttack = 0.0f, envRelease = 0.0f;
        float hz = 0.0f;
        bool newNote = false;
        int misses = 0, saltos = 0;
        std::vector<float> ring, window, scratch;
    };
}
