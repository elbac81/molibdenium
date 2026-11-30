#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

// Reverb algorítmico da v0.27 (os tipos Sala, Plate e Hall; a Mola continua em Pedais.h).
// Escrito de raiz a partir dos artigos publicados, sem código de outros:
//   - Plate: o "tanque" em forma de oito de J. Dattorro ("Effect Design, Part 1: Reverberator and
//     Other Filters", JAES 45(9), 1997): difusão de entrada com 4 passa-tudo e um laço de duas
//     metades, cada uma com um passa-tudo modulado, atrasos, amortecimento e mais um passa-tudo.
//   - Sala e Hall: uma rede de atrasos com realimentação (FDN, J.-M. Jot e A. Chaigne, AES 1991)
//     de 8 linhas cruzadas por uma matriz de Hadamard; o ganho de cada linha vem do seu comprimento
//     (todas decaem ao mesmo ritmo) e um filtro de um polo em cada linha encurta os agudos. 4 das
//     8 linhas são moduladas devagar, o que tira a cor metálica.
// As linhas moduladas leem com um passa-tudo de 1.ª ordem (Thiran), que não perde agudos: com o
// Hold (laço sem perdas) a cauda fica igual durante minutos.
//   - Shimmer: um transpositor granular de dois grãos dentro do laço (cada volta sobe um intervalo),
//     com passa-alto de 200 Hz e passa-baixo de 8 kHz no ramo e um limitador suave.
//   - Hold: o laço sem perdas (ganho 1, sem amortecimento) e a entrada cortada, com um cruzamento
//     de 80 ms ao entrar e ao sair. O shimmer pára de subir enquanto dura.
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

    // Transpositor granular de dois grãos (60 ms, janelas que somam 1): sobe 'razao' vezes.
    class Transpositor
    {
    public:
        void prepare (double sampleRate);
        void reset();
        float process (float x, float razao);

    private:
        LinhaReverb linha;
        float grao = 2880.0f, fase = 0.0f;
    };

    class ReverbAlgoritmico
    {
    public:
        enum Motor { sala = 0, plate = 1, hall = 2 };
        static constexpr int numMotores = 3;

        struct Ajustes
        {
            int motor = sala;
            float tamanho = 0.5f;          // o botão Tamanho (0 a 1)
            float amortecimento = 0.5f;    // 0 = agudos sem perdas, 0,5 = o de cada tipo, 1 = escuro
            float shimmer = 0.0f;          // 0 a 1
            int semitons = 12;             // intervalo do shimmer (12 ou 7)
            bool hold = false;
        };

        // O tempo de decaimento (T60, s) de cada tipo pelo botão Tamanho: o mesmo do reverb antigo
        // (o de Jezar, de domínio público), cujo laço tinha ganho 0,7 + 0,28 * sala em pentes de
        // 31,3 ms em média. Assim os presets antigos ficam com a cauda do mesmo comprimento.
        static float t60For (int motor, float tamanho);
        // Quanto o amortecimento encurta a cauda nos agudos (T60 a 8 kHz / T60).
        static float razaoAgudos (int motor, float amortecimento);
        static constexpr float holdSegundos = 0.08f;
        // O volume de cada motor (acertado contra o reverb antigo, com a mesma Mistura).
        static constexpr std::array<float, numMotores> ganhoSaida { 2.14f, 4.32f, 2.85f };
        // O shimmer: quanto devolve ao laço no máximo e quanto tira à realimentação normal.
        // O plate trabalha com a entrada a 1/4 (o tanque soma muito): o limitador do shimmer fica igual nos dois.
        static constexpr float entradaPlate = 0.25f;
        static constexpr float shimmerRetorno = 2.0f, shimmerRetornoPlate = 4.0f, shimmerCompensa = 0.5f;

        void prepare (double sampleRate, int maxBloco);
        void reset();
        // Só o som do reverb (wet): inR e outR podem ser nullptr (mono). Com tudo parado (o motor
        // escolhido e as caudas dos outros), as saídas ficam a zero.
        void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, const Ajustes&);
        // Para os testes: se o motor está a correr (o escolhido, ou um outro com a cauda a soar).
        bool motorAtivo (int m) const { return motores[(size_t) m].ativo; }

    private:
        struct Biquad
        {
            float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
            float process (float x)
            {
                const float y = b0 * x + z1;
                z1 = b1 * x - a1 * y + z2;
                z2 = b2 * x - a2 * y;
                return y;
            }
        };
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

        struct Motor_
        {
            int tipo = sala;
            bool ativo = false;
            int silencio = 0;                       // amostras seguidas em silêncio (sem entrada)
            juce::SmoothedValue<float> entrada, hold, shimmer;
            float t60Atual = -1.0f, razaoAtual = -1.0f, shimAtual = -1.0f;
            float holdFeito = -1.0f;                // o valor do hold com que os coeficientes foram feitos
            std::array<PassaTudo, 4> difusao;
            Transpositor transpositor;
            Biquad shimHp, shimLp;
            float razaoShimmer = 2.0f;

            // FDN (Sala e Hall)
            static constexpr int N = 8;
            std::array<LinhaReverb, N> linhas;
            std::array<float, N> comprimento {}, g {}, b {}, gEf {}, bEf {}, lp {};
            std::array<Lfo, 4> lfos;
            float excursao = 0.0f;

            // Plate (Dattorro)
            LinhaReverb apL1, apR1, apL2, apR2, atL1, atR1, atL2, atR2;
            int nApL2 = 0, nApR2 = 0, nAtL1 = 0, nAtR1 = 0, nAtL2 = 0, nAtR2 = 0;
            float baseApL1 = 0.0f, baseApR1 = 0.0f;
            std::array<int, 14> tomadas {};
            Lfo lfoPlate;
            float decay = 0.5f, dd2 = 0.5f, amort = 0.0f, decayEf = 0.5f, amortEf = 0.0f;
            float dampL = 0.0f, dampR = 0.0f, caudaL = 0.0f, caudaR = 0.0f;
        };

        void preparaMotor (Motor_&, int tipo);
        void limpaMotor (Motor_&);
        void coeficientes (Motor_&, float t60, float razao, float shim);
        void misturaHold (Motor_&, float h);
        void processaMotor (Motor_&, const float* mono, float* outL, float* outR, int n);

        double rate = 48000.0;
        std::array<Motor_, numMotores> motores;
        std::vector<float> mono, tmpL, tmpR;
        int semitonsAtuais = 12;
    };
}
