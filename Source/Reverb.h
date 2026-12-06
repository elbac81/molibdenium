#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

// O reverb do pedal Narcissist (v0.50: só o Hall). Escrito de raiz a partir dos artigos publicados,
// sem código de outros: uma rede de atrasos com realimentação (FDN, J.-M. Jot e A. Chaigne, AES 1991)
// de 8 linhas cruzadas por uma matriz de Hadamard; o ganho de cada linha vem do seu comprimento
// (todas decaem ao mesmo ritmo) e um filtro de um polo em cada linha encurta os agudos. 4 das 8
// linhas são moduladas devagar, o que tira a cor metálica; leem com um passa-tudo de 1.ª ordem
// (Thiran), que não perde agudos: com o Hold (laço sem perdas) a cauda fica igual durante minutos.
//   - Hold (FREEZE): o laço sem perdas (ganho 1, sem amortecimento) e a entrada cortada, com um
//     cruzamento de 80 ms ao entrar e ao sair.
// Até à v0.49 havia também a Sala (outra FDN), o Plate (o tanque de Dattorro), a Mola, o
// amortecimento e o shimmer: estão no histórico do Git.
namespace fx
{
    // Limitador suave: igual até ao joelho, depois arredonda e nunca passa do teto.
    inline float limiteSuave (float x, float joelho, float teto)
    {
        const float a = std::abs (x);
        if (a <= joelho)
            return x;
        return std::copysign (joelho + (teto - joelho) * std::tanh ((a - joelho) / (teto - joelho)), x);
    }

    // Linha de atraso circular: lê-se antes de escrever (atraso 1 = a amostra anterior).
    class LinhaReverb
    {
    public:
        void prepare (int maxAtraso);
        void reset();
        float ler (int atraso) const { return buf[(size_t) ((escrita - atraso) & mascara)]; }
        // Atraso fracionário por um passa-tudo de 1.ª ordem (o atraso fica entre 0,5 e 1,5 amostras
        // da parte inteira, onde o filtro se porta bem). Precisa de atraso >= 3.
        float lerPassaTudo (float atraso)
        {
            int m = (int) atraso;
            float d = atraso - (float) m;
            if (d < 0.5f) { --m; d += 1.0f; }
            const float eta = (1.0f - d) / (1.0f + d);
            const float y = eta * (ler (m) - apY) + ler (m + 1);
            apY = y;
            return y;
        }
        void escreve (float x) { buf[(size_t) escrita] = x; escrita = (escrita + 1) & mascara; }

    private:
        std::vector<float> buf;
        int mascara = 0, escrita = 0;
        float apY = 0.0f;
    };

    class ReverbAlgoritmico
    {
    public:
        // Os tipos de antes (só para converter os presets: v0.50).
        enum TipoAntigo { sala = 0, plate = 1, hall = 2 };

        struct Ajustes
        {
            float tamanho = 0.5f;          // o botão Tamanho (0 a 1)
            bool hold = false;
        };

        // O tempo de decaimento (T60, s) pelo botão Tamanho: o mesmo do reverb antigo (o de Jezar,
        // de domínio público), cujo laço tinha ganho 0,7 + 0,28 * sala em pentes de 31,3 ms em média.
        // Com 'tipo' dá o dos tipos de antes (para os presets da Sala e do Plate passarem ao Hall).
        static float t60For (int tipo, float tamanho);
        static float t60For (float tamanho) { return t60For (hall, tamanho); }
        // Quanto os agudos encurtam a cauda (T60 a 8 kHz / T60): o do Hall.
        static constexpr float razaoAgudos = 0.40f;
        static constexpr float holdSegundos = 0.08f;
        // O volume (acertado contra o reverb antigo, com a mesma Mistura).
        static constexpr float ganhoSaida = 2.85f;

        void prepare (double sampleRate, int maxBloco);
        void reset();
        // Só o som do reverb (wet): inR e outR podem ser nullptr (mono).
        void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, const Ajustes&);

    private:
        struct PassaTudo   // passa-tudo de Schroeder com a linha dentro (atraso fixo)
        {
            LinhaReverb linha;
            int atraso = 1;
            float g = 0.5f;
            float process (float x)
            {
                const float v = linha.ler (atraso);
                const float u = x + g * v;
                linha.escreve (u);
                return v - g * u;
            }
        };
        // Oscilador por rotação (seno e coseno sem chamar sin a cada amostra).
        struct Lfo
        {
            float s = 0.0f, c = 1.0f, ws = 0.0f, wc = 1.0f;
            void prepare (double sampleRate, double hz, double fase);
            float next() { const float ns = s * wc + c * ws; c = c * wc - s * ws; s = ns; return s; }
            // Mais devagar ('k' de 0 a 1; a 0 pára): com o Hold a modulação pára e o laço fica sem perdas.
            float next (float k)
            {
                if (k >= 1.0f)
                    return next();
                const float ws2 = ws * k, wc2 = 1.0f - 0.5f * ws2 * ws2;   // ângulos pequenos (< 0,001 rad)
                const float ns = s * wc2 + c * ws2;
                c = c * wc2 - s * ws2;
                s = ns;
                return s;
            }
            void normaliza() { const float k = 1.0f / std::sqrt (s * s + c * c); s *= k; c *= k; }
        };

        void limpa();
        void coeficientes (float t60);
        void misturaHold (float h);
        void processaBloco (const float* mono, float* outL, float* outR, int n);

        double rate = 48000.0;
        bool ativo = false;
        juce::SmoothedValue<float> entrada, hold;
        float t60Atual = -1.0f;
        float holdFeito = -1.0f;                // o valor do hold com que os coeficientes foram feitos
        std::array<PassaTudo, 4> difusao;
        static constexpr int N = 8;
        std::array<LinhaReverb, N> linhas;
        std::array<float, N> comprimento {}, g {}, b {}, gEf {}, bEf {}, lp {};
        std::array<Lfo, 4> lfos;
        float excursao = 0.0f;
        std::vector<float> mono, tmpL, tmpR;
    };
}
