#pragma once

#include "FftRapida.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

// Que notas soam na guitarra, em acordes também, de 11 em 11 ms (v1.26; mais depressa na v1.27.1). Uma rede neuronal pequena (19 400 pesos), escrita e treinada de raiz com o
// GuitarSet (CC BY 4.0, ver OuvidoPesos.h). Num guitarrista que ela nunca ouviu, em acordes: 94 % das notas certas e 11 % a mais.
//   - Entram três espetros do som que já passou (janelas de 125, 43 e 21 ms, a ~12 kHz), em meios de meio-tom.
//   - Para cada nota olha-se para onde estariam os harmónicos dela (de 0,5 a 10 vezes), agora e há 11, 32 e 85 ms, sempre com os mesmos pesos; depois
//     cada nota ouve o que as vizinhas e as que partilham harmónicos com ela dizem.
//   - Saem duas probabilidades por nota: a soar, e a começar agora.
// As contas vão às fatias, uma por amostra reduzida (nada de picos), e não reserva memória depois do prepare. A altura fina (bends, vibrato) vem à
// parte, da fase de um filtro estreito por meio-tom.
namespace synth
{
    class OuvidoCordas
    {
    public:
        static constexpr int notaMin = 38, numNotas = 51;   // de Ré2 a Mi6

        void prepare (double sampleRate);
        void reset();
        bool push (float x);   // verdadeiro quando há probabilidades novas
        // Para processadores lentos: a rede corre trama sim, trama não (de 21 em 21 ms), e o espetro sempre.
        void setMetade (bool m) { metade = m; }

        const std::array<float, numNotas>& aSoar() const { return soa; }
        const std::array<float, numNotas>& aComecar() const { return comeca; }
        // A frequência da nota i neste momento (a da afinação certa, se não se consegue medir).
        float frequencia (int i) const;
        float forca (int i) const { return amplitude[(size_t) i]; }
        double periodo() const { return (double) salto / taxa; }   // entre duas respostas (s)

    private:
        static constexpr int numGrelha = 204, ordemFft = 12, tamanhoFft = 1 << ordemFft, trilhos = 9;
        static constexpr int numHarmonicos = 10, numAfastados = 5, numVizinhas = 24, numEntradas = 124, numJanelas = 3;
        static constexpr int h1 = 64, h2 = 32, hq = 8, h3 = 40;
        void espetro (int janela);     // a FFT
        void paraGrelha (int janela);
        void primeira (int nota);      // as duas camadas de cada nota
        void segunda (int nota);       // com as vizinhas
        void altura();

        double taxa = 12000.0;
        int reduz = 4, salto = 128, conta = 0, ate = 0, etapa = -1;
        std::vector<float> filtro, linha;    // o passa-baixo da redução
        int linhaPos = 0;
        std::vector<float> som;              // o anel, escrito duas vezes
        int somPos = 0, anel = 0;
        std::array<std::vector<float>, numJanelas> hann;
        std::vector<float> bufferFft, modulo;
        FftRapida fft { ordemFft };
        std::array<int, numGrelha> de {}, a {}, em {};
        std::array<float, numGrelha> fracao {};
        std::array<bool, numGrelha> dentro {};
        // os espetros das últimas tramas, e a de agora (já com o logaritmo)
        std::array<std::array<float, numJanelas * numGrelha>, trilhos> tramas {};
        int trama = 0;
        std::array<std::array<float, numGrelha>, 8> vista {};
        float nivel = 0.0f, nivelCurto = 0.0f, pico = 0.0f;
        std::array<std::array<float, h2>, numNotas> meio {};
        std::array<std::array<float, hq>, numNotas> diz {};
        std::array<float, numNotas> soa {}, comeca {}, soaNova {}, comecaNova {};

        // A altura fina
        static constexpr int numBandas = numNotas + 13;
        std::array<float, numBandas> pr {}, pj {}, gb {}, x1r {}, x1i {}, x2r {}, x2i {}, ar {}, ai {}, freq {}, amplitude {}, centro {}, antes {};
        std::array<int, numBandas> firme {};
        int faltaAltura = 0;
        bool metade = false, saltou = false;
    };
}
