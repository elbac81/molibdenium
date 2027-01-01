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
// v0.58 («o reverb é desinteressante»): três modos na mesma FDN.
//   - Hall: o de sempre.
//   - Sala: as linhas a um terço, cauda curta (0,25 a 1,2 s) e as primeiras reflexões (10 por lado,
//     de 4 a 50 ms, um padrão diferente em cada lado): dá espaço sem lavar o som.
//   - Ambiente: a entrada chega à FDN por 16 tomadas espalhadas por 0,25 a 0,7 s, cada vez mais
//     fortes, por isso a cauda cresce devagar depois da nota; linhas 1,25 x mais compridas, cauda
//     1,6 x a do Hall, mais escura e com o triplo da modulação.
// Trocar de modo desce a saída em 50 ms, limpa as linhas e volta a subir, com a entrada em rampa
// (50 ms) para nada começar de repente. A Sala sobe com o Tamanho (cauda curta) para
// ficar ao volume do Hall.
// v0.86 (pesquisa de reverbs de guitarra, pedido do utilizador):
//   - Mola: o reverb dos combos. Duas molas (esquerda e direita, 33,7 e 41,3 ms de viagem), cada uma
//     uma linha de atraso num laço com uma cadeia de 64 passa-tudo de 1.ª ordem, que atrasa mais os
//     graves do que os agudos (a dispersão da mola: cada eco começa pelos agudos e "pinga" para os
//     graves). Modelo de V. Välimäki, J. Parker e J. Abel («Parametric Spring Reverberation Effect»,
//     JAES 2010) e J. Parker (EURASIP 2011), simplificado. A Tensão muda a dispersão; o comprimento
//     de cada mola oscila um pouco com ruído filtrado, como na mola verdadeira.
//   - Entrada estéreo: a esquerda e a direita têm difusão própria e entram em linhas diferentes da
//     FDN (com a guitarra em mono o som é o de antes, amostra a amostra).
//   - Graves a decair mais depressa: em cada linha, uma prateleira de 1.ª ordem nos 200 Hz dá aos
//     graves 0,75 x o T60 (como o «Bass Mult» do ValhallaRoom): a cauda não enche o fundo.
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
        // Atraso fracionário por interpolação linear (para o transpositor do Shimmer e o Plate).
        float lerLinear (float atraso) const
        {
            const int m = (int) atraso;
            const float f = atraso - (float) m;
            return (1.0f - f) * ler (m) + f * ler (m + 1);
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

        // (v1.12) Catedral: o Hall com as linhas mais compridas, a cauda de 3 a 12 s e mais escura. Cortada: o reverb «gated» dos anos 80 — um
        // bloco denso de reflexões todas com a mesma força (de 0,1 a 0,5 s, pelo Tamanho) que acaba de repente, sem cauda.
        enum Modo { modoHall = 0, modoSala = 1, modoAmbiente = 2, modoMola = 3, modoPlate = 4, modoShimmer = 5, modoCatedral = 6, modoCortada = 7 };
        static constexpr int numModos = 8;
        static float ganhoCatedral, ganhoCortada;   // o volume contra o Hall (medidos com ruído, o Tamanho a meio)
        static float duracaoCortada (float tamanho) { return 0.10f + 0.40f * juce::jlimit (0.0f, 1.0f, tamanho); }   // s

        struct Ajustes
        {
            float tamanho = 0.5f;          // o botão Tamanho (0 a 1)
            bool hold = false;
            int modo = modoHall;
            float tensao = 0.5f;           // a Tensão da Mola (0 a 1)
            float oitava = 0.65f;          // o botão Shimmer (0 a 1): quanto da cauda sobe uma oitava
            // (v1.23) A meio, os dois são o de sempre.
            float modulacao = 0.5f;        // quanto a cauda ondula: 0 parada, 1 duas vezes e meia a de sempre
            float graves = 0.5f;           // quanto os graves da cauda duram (nos modos todos menos a Mola): 0 metade, 1 o dobro
        };
        static float quantoOndula (float botao) { const float b = juce::jlimit (0.0f, 1.0f, botao); return b <= 0.5f ? 2.0f * b : 1.0f + 3.0f * (b - 0.5f); }
        static constexpr float ondulaMax = 2.5f;
        static float quantoGraves (float botao) { return std::exp2 (2.0f * juce::jlimit (0.0f, 1.0f, botao) - 1.0f); }

        // O tempo de decaimento (T60, s) pelo botão Tamanho: o mesmo do reverb antigo (o de Jezar,
        // de domínio público), cujo laço tinha ganho 0,7 + 0,28 * sala em pentes de 31,3 ms em média.
        // Com 'tipo' dá o dos tipos de antes (para os presets da Sala e do Plate passarem ao Hall).
        static float t60For (int tipo, float tamanho);
        static float t60For (float tamanho) { return t60For (hall, tamanho); }
        // O T60 de cada modo (o do Hall é o t60For).
        static float t60Modo (int modo, float tamanho);
        // Quanto os agudos encurtam a cauda (T60 a 8 kHz / T60): o do Hall.
        static constexpr float razaoAgudos = 0.40f;
        static constexpr float holdSegundos = 0.08f;
        // O volume (acertado contra o reverb antigo, com a mesma Mistura).
        static constexpr float ganhoSaida = 2.85f;
        // O volume da Sala e do Ambiente contra o Hall (medido com ruído, o Tamanho a meio), as primeiras
        // reflexões e a soma das tomadas do Ambiente (1 / raiz de soma de (k + 1)^2).
        static constexpr float ganhoSala = 0.85f, ganhoAmbiente = 0.89f, ganhoReflexoes = 0.5f;
        static float ganhoMola;   // o volume da Mola contra o Hall (medido com a guitarra sintética)
        static float ganhoPlate, ganhoShimmer;   // o volume do Plate e do Shimmer contra o Hall (medidos com ruído)
        // (v1.08) Com o botão Shimmer no máximo: quanto da guitarra entra no reverb já uma oitava acima, e quanto da cauda volta
        // a subir (as oitavas seguintes). Até à v1.07 só a cauda subia, com 0,40: a oitava ficava 20 dB abaixo da nota.
        static float shimmerEntrada, shimmerRealim;
        // A oitava junta som: a saída baixa para o volume ficar o do Hall, em qualquer posição do botão (medido).
        static float volumeDoShimmer (float botao) { const float e = shimmerEntrada * botao; return 1.0f / std::sqrt (1.0f + 1.05f * e * e); }
        // Os graves (abaixo de ~200 Hz) decaem com esta fração do T60 (v0.86).
        static constexpr float razaoGraves = 0.75f, cortePrateleira = 200.0f;
        static constexpr float tomadaNorma = 0.025854f;

        void prepare (double sampleRate, int maxBloco);
        void reset();
        // (v1.27) O mesmo que o reset, uma peça por chamada, para ir limpando enquanto o reverb não soa: ligá-lo deixa de custar um
        // bloco pesado (limpava tudo de uma vez, 0,1 ms a 48 kHz e 1 ms a 192 kHz). true quando ficou limpo; um reset() a meio recomeça.
        bool limpaAosPoucos();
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
        bool limpaPasso (int& passo);   // uma peça de cada vez; false quando já não há mais
        void aplicaModo (int modo, bool limpar);
        void coeficientes (float t60);
        void misturaHold (float h);
        void processaBloco (const float* inL, const float* inR, float* outL, float* outR, int n);
        void coeficientesMola (float t60, float tensao);
        void coeficientesPlate (float t60);

        // O Plate (v0.95): o tanque em forma de oito de J. Dattorro (JAES 1997), escrito a partir do artigo.
        // Cada ramo: passa-tudo modulado, linha, passa-baixo (amortecimento), passa-tudo, linha; a saída de
        // um ramo entra no outro. Os comprimentos são os do artigo (a 29 761 Hz), postos à taxa de agora.
        struct RamoPlate
        {
            LinhaReverb ap1, atraso1, ap2, atraso2;
            int nAp1 = 1, nAtraso1 = 1, nAp2 = 1, nAtraso2 = 1;
            float lp = 0.0f, saida = 0.0f, grave = 0.0f;
        };
        std::array<RamoPlate, 2> tanque;
        float plateDecay = 0.8f, plateDecayEf = 0.8f, plateAmort = 0.3f, plateAmortEf = 0.3f, plateExc = 0.0f;
        std::array<int, 7> plateTapL {}, plateTapR {};
        Lfo plateLfo[2];
        float plateT60 = -1.0f;
        float plateGrave = 1.0f, plateGraveEf = 1.0f, plateKGrave = 0.0f;   // (v1.23) o que os graves ganham ou perdem em cada ramo
        juce::SmoothedValue<float> ondula;
        float gravesFeito = 0.5f;
        // O Shimmer (v0.95): o Hall com a cauda a voltar à entrada uma oitava acima (transpositor de dois
        // grãos com janelas de Hann, passa-alto 200 Hz e passa-baixo 8 kHz no ramo, limitador).
        LinhaReverb shimLinha;
        juce::SmoothedValue<float> shimQuanto;
        float shimFase = 0.0f, shimJanela = 1.0f, shimHp = 0.0f, shimLp = 0.0f, shimHpA = 0.0f, shimLpA = 0.0f;

        // Uma mola (v0.86): o laço com a linha de viagem, os passa-tudo da dispersão e um passa-baixo.
        struct Mola
        {
            static constexpr int numPassaTudo = 64;
            // (v1.27) Cada passa-tudo atrasa 'molaK' amostras (1 até 48 kHz, 2 a 88/96, 4 a 176/192): a dispersão fica a mesma em Hz.
            // Com uma só amostra, a 96 kHz a mola tinha metade da dispersão, uma oitava acima.
            static constexpr int maxK = 4;
            LinhaReverb linha;
            std::array<float, numPassaTudo * maxK> apX {}, apY {};
            int fase = 0;
            float viagem = 1000.0f;      // amostras
            float lp = 0.0f, ruido = 0.0f;
            juce::uint32 semente = 1;
            void limpa() { linha.reset(); apX.fill (0.0f); apY.fill (0.0f); fase = 0; lp = 0.0f; ruido = 0.0f; }
        };
        std::array<Mola, 2> molas;
        float molaA = -0.6f, molaG = 0.9f, molaB = 0.3f, molaGEf = 0.9f, molaBEf = 0.3f, molaExc = 1.0f, molaKRuido = 0.0f;
        int molaK = 1;
        float tensaoFeita = -1.0f, molaT60 = -1.0f;

        double rate = 48000.0;
        bool ativo = false;
        int passoDaLimpeza = 0;   // (v1.27) onde vai o limpaAosPoucos
        bool jaLimpo = false;     // (v1.27) nada soou desde a última limpeza: o primeiro bloco não precisa de limpar outra vez
        juce::SmoothedValue<float> entrada, hold;
        float t60Atual = -1.0f;
        float holdFeito = -1.0f;                // o valor do hold com que os coeficientes foram feitos
        std::array<PassaTudo, 4> difusao, difusaoDir;
        static constexpr int N = 8;
        std::array<LinhaReverb, N> linhas;
        std::array<float, N> comprimento {}, g {}, b {}, gEf {}, bEf {}, lp {};
        // A prateleira dos graves de cada linha (v0.86): b0 b1 a1 e o estado.
        std::array<float, N> prB0 {}, prB1 {}, prB0Ef {}, prB1Ef {}, prX {}, prY {};
        float prA1 = 0.0f;
        std::array<Lfo, 4> lfos;
        float excursao = 0.0f, excursaoBase = 0.0f;
        // O modo (v0.58): o que soa, o pedido e a descida/subida da saída ao trocar.
        int modoAtual = modoHall, modoPedido = modoHall;
        juce::SmoothedValue<float> troca;
        float ganhoModo = 1.0f, razaoModo = razaoAgudos;
        float molaVolTensao = 1.0f;   // a compensação do volume pela Tensão da mola
        // As primeiras reflexões da Sala e as tomadas do Ambiente (atrasos em amostras, pelo Tamanho).
        static constexpr int numReflexoes = 10, numTomadas = 16;
        LinhaReverb primeiras, nuvem;
        std::array<int, numReflexoes> refEsq {}, refDir {};
        std::array<int, numTomadas> tomadas {};
        float tamanhoFeito = -1.0f;
        void atrasosDoTamanho (float tamanho);
        std::vector<float> monoL, monoR, tmpL, tmpR;
    };
}
