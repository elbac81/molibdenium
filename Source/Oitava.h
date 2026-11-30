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

    // Polifónico por sub-bandas (v0.27, o modo "Acordes rápido"): escala de fase em sub-bandas, o
    // método ERB-PS2 (E. Thuillier, "Real-time polyphonic octave doubling for the guitar", Aalto,
    // 2016), com a disposição das bandas do terrarium-poly-octave (S. Schulteis, licença MIT; ver
    // distribuir/LICENCAS-cabecalho.txt). A guitarra passa por um passa-baixo (~3 kHz: o que está
    // acima só daria aspereza) e desce para ~12 kHz; aí, 80 filtros passa-banda complexos (um
    // passa-baixo de 2.ª ordem deslocado para a frequência de cada banda), de 60 Hz a 1,7 kHz,
    // dão cada um um sinal analítico z = a + jb, estreito o bastante para levar um só harmónico.
    // Em cada banda a fase multiplica-se diretamente, sem medir frequências:
    //   +1 oitava: Re (z^2) / |z| = (a^2 - b^2) / r
    //   -1 oitava: +-raiz (r (r + a) / 2), com o sinal trocado a cada passagem da fase por pi
    //              (a < 0 e b a mudar de sinal): o flip-flop dos octavers analógicos, por banda
    //   -2 oitavas: o -1 aplicado ao -1 (complexo)
    // A soma das bandas volta à taxa do programa. Funciona com acordes e responde depressa
    // (a oitava abaixo de um Lá de 220 Hz chega em ~5 ms; a de cima demora mais a encher).
    class PolyOctave
    {
    public:
        static constexpr int numBands = 80;
        void prepare (double sampleRate);
        void reset();
        // Uma amostra; dá as três vozes (a -2 só se for pedida: gasta mais).
        void process (float x, float& down1, float& up1, float* down2 = nullptr);
        int getDecimation() const { return fator; }
        double getInternalRate() const { return taxaInterna; }
        int getLatencySamples() const { return latencia; }   // dos filtros de mudança de taxa

    private:
        void bandas (float x, float& down1, float& up1, float& down2, bool comDown2);

        double rate = 48000.0, taxaInterna = 12000.0;
        int fator = 4, fase = 0, latencia = 0;
        // Passa-baixo antes de descer de taxa (FIR, só uma conta em cada 'fator' amostras) e o de
        // voltar a subir (polifásico): os coeficientes e as entradas guardadas (em dobro, para
        // ler sempre seguido).
        std::vector<float> desceH, desceX, sobeH, sobeX;
        int descePos = 0, sobePos = 0, sobeTaps = 0;
        // As três vozes à taxa interna (a última amostra calculada), para a subida.
        float vozes[3] {};
        std::vector<float> sobeV[3];
        // As bandas, em colunas (para o compilador fazer várias de uma vez).
        alignas (16) float d0[numBands] {}, d1r[numBands] {}, d1i[numBands] {}, d2r[numBands] {}, d2i[numBands] {},
                           c1r[numBands] {}, c1i[numBands] {}, c2r[numBands] {}, c2i[numBands] {};
        alignas (16) float s1r[numBands] {}, s1i[numBands] {}, s2r[numBands] {}, s2i[numBands] {}, yi[numBands] {},
                           sinal1[numBands] {}, sinal2[numBands] {}, b1i[numBands] {};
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
