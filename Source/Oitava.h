#pragma once

#include <juce_dsp/juce_dsp.h>
#include <complex>
#include <vector>
#include "Afinador.h"

// Os dois modos novos do Octaver (o modo Clássico, o divisor dos pedais analógicos, está em Pedais.h).
// Cada um recebe a guitarra e devolve só a oitava (abaixo ou acima, conforme a razão: 0,5 ou 2);
// a mistura com o som direto é feita pelo Octaver.
namespace fx
{
    // Natural (notas soltas): a guitarra é lida a meia velocidade numa linha de atraso, o que a
    // põe uma oitava abaixo (como uma fita a meia velocidade). Como a leitura fica para trás,
    // de vez em quando salta um período inteiro da nota para a frente, com uma transição suave:
    // como o salto é de um período exato, a forma de onda encaixa e o corte não se ouve.
    // Com a razão 2 (oitava acima) é ao contrário: a leitura vai ao dobro da velocidade, apanha a
    // escrita e salta para trás um número inteiro de períodos (pelo menos 15 ms).
    // (Pitch shifting por linha de atraso com cortes síncronos com a nota: K. Lent, "An
    // efficient method for pitch shifting digitally sampled sounds", Computer Music Journal, 1989.)
    // Atraso: de ~2 ms a cerca de um período e meio da nota (13 ms no Mi grave).
    class NaturalOctave
    {
    public:
        void prepare (double sampleRate, double ratio = 0.5);
        void reset();
        float process (float x);
        float getTrackedHz() const { return pitch.getHz(); }

    private:
        float read (double position) const;

        double rate = 48000.0, ratio = 0.5;
        tuner::LivePitch pitch;
        std::vector<float> ring;
        juce::int64 written = 0;
        int mask = 0, minDelay = 96;
        double readPos = 0.0, nextPos = 0.0;
        bool fading = false;
        int fadePos = 0, fadeLength = 1;
    };

    // Acordes (polifónico): phase vocoder. A cada 10,7 ms, os últimos 43 ms da guitarra passam
    // para o domínio da frequência (FFT); cada pico do espetro (cada harmónico de cada nota)
    // desce para metade da frequência (ou sobe para o dobro, com a razão 2), levando consigo a
    // região à volta, com a fase corrigida para continuar de janela em janela. Funciona com
    // acordes. Atraso da oitava: ~43 ms.
    // Pode dar duas oitavas de uma vez (abaixo e acima, duas "vozes"): a análise (a FFT, a fase e
    // os picos) é a mesma para as duas e faz-se uma só vez; cada voz tem o seu deslocamento e a
    // sua síntese. As duas FFT inversas fazem-se numa só FFT complexa (uma voz na parte real,
    // a outra na imaginária). Dá o mesmo som que dois motores separados (diferenças de
    // arredondamento abaixo de 1e-6) com cerca de metade das contas.
    // (Phase vocoder: J. Flanagan e R. Golden, 1966. Deslocamento por regiões à volta dos picos
    // e bloqueio de fase: J. Laroche e M. Dolson, 1999. As patentes destes métodos já expiraram.)
    class ChordOctave
    {
    public:
        // windowSeconds: ~0,04 (43 ms a 48 kHz, separa bem os acordes) ou ~0,02 (21 ms, mais rápido).
        // padding: a FFT é pelo menos este número de vezes maior do que a janela (zeros): 4 separa
        // melhor os acordes graves; 2 gasta metade. ratio: 0,5 (oitava abaixo) ou 2 (acima).
        // ratio2: a razão da segunda voz (0: só uma).
        void prepare (double sampleRate, double windowSeconds = 0.04, int padding = 4, float ratio = 0.5f, float ratio2 = 0.0f);
        void reset();
        // Só a primeira voz.
        float process (float x) { float a, b; process (x, a, b); return a; }
        // As duas vozes (a segunda dá 0 se não houver).
        void process (float x, float& first, float& second)
        {
            inRing[(size_t) inPos] = x;
            if (++inPos == size)
                inPos = 0;
            first = voices[0].outAcc[(size_t) outPos];
            voices[0].outAcc[(size_t) outPos] = 0.0f;
            second = voices[1].outAcc[(size_t) outPos];
            voices[1].outAcc[(size_t) outPos] = 0.0f;
            if (++outPos == size)
                outPos = 0;
            if (++hopCount >= hop)
            {
                hopCount = 0;
                processFrame();
            }
        }
        int getLatencySamples() const { return size; }

    private:
        void processFrame();
        void shiftVoice (int v);

        struct Peak { int bin = 0; float rotation = 0.0f; };
        struct Voice
        {
            float ratio = 0.5f;
            std::vector<float> outAcc;
            std::vector<std::complex<float>> shifted;
            std::vector<Peak> peaks, previousPeaks;
        };
        std::vector<int> phaseFrame;   // em que janela foi calculada a fase de cada bin
        int frameCount = 0;
        int lobeBins = 8;

        double rate = 48000.0;
        int size = 2048, fftSize = 8192, hop = 512, bins = 4097, hopCount = 0, inPos = 0, outPos = 0, numVoices = 1;
        float normalise = 1.0f, minFrequency = 0.0f;
        std::unique_ptr<juce::dsp::FFT> fft;
        std::vector<float> window, inRing, buffer, magnitude, phase, previousPhase, frequency;
        std::vector<std::complex<float>> spectrum, both;
        std::vector<int> peakBins;
        Voice voices[2];
    };
}
