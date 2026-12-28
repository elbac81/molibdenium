#pragma once

#include <cstdint>
#include <vector>

// Reamostragem de razão fixa, em fluxo contínuo, para correr um modelo NAM à taxa com que foi
// treinado (quase sempre 48 kHz) quando o programa ou o anfitrião trabalham a outra taxa.
//
// O filtro é um sinc com janela de Kaiser (método clássico e livre), com fases exatas: a razão
// entre as taxas é uma fração (44100/48000 = 147/160) e cada uma das fases tem os seus próprios
// coeficientes, sem interpolar entre fases. v0.64 (para a sobreamostragem dos modelos): plano até
// aos 20 kHz (±0,0001 dB) e 100 dB de atenuação a partir de 'taxa baixa - 20 kHz', com o corte no
// Nyquist da taxa mais baixa: o que dobra (aliasing) fica todo acima dos 20 kHz. O comprimento sai
// da fórmula de Kaiser: 20 zeros de cada lado a 48 kHz (0,4 ms em cada sentido), 35 a 44,1 kHz.
// Até à v0.63: corte a 97% do Nyquist, 16 zeros, ~70 dB.
namespace resample
{
    // Uma conversão num só sentido. A razão é inputPerOutput = num / den (amostras de entrada
    // por cada amostra de saída), com num e den inteiros pequenos.
    class Resampler
    {
    public:
        static constexpr double attenuationDb = 100.0;   // fora da banda
        static constexpr double passbandHz = 20000.0;    // plano até aqui (ou 45% da taxa baixa, se for menos)
        // Zeros de cada lado do sinc, contados à taxa mais baixa (a latência de cada sentido), para
        // essa taxa: os da fórmula de Kaiser, entre 8 e 64.
        static int zeroCrossingsFor (double lowerRate, double passband = passbandHz, double attenuation = attenuationDb);
        // (v1.16) O filtro de quem toca em tempo real (a ida e volta dos modelos NAM): plano até aos 16 kHz e 80 dB fora da banda.
        // Fica com menos de metade do comprimento: 18 amostras de atraso na ida e volta a 48 kHz em vez de 40 (0,46 ms a menos), e
        // 20 em vez de 70 a 44,1 kHz. Acima dos 16 kHz desce até 2 dB aos 20 kHz; o aliasing dos modelos está 30 dB acima destes 80.
        static constexpr double passbandTempoRealHz = 16000.0, attenuationTempoRealDb = 80.0;

        // Aloca: fora da thread de áudio. maxInput: o máximo de amostras numa chamada a process().
        // lowerRate: a mais baixa das duas taxas, em Hz (decide a banda e o comprimento).
        void prepare (int64_t num, int64_t den, int maxInput, double lowerRate = 48000.0,
                      double passband = passbandHz, double attenuation = attenuationDb);
        void reset();   // volta ao silêncio, sem alocar

        // Recebe 'numInput' amostras (no máximo maxInput) e escreve em 'output' todas as que já
        // se podem calcular (no máximo getMaxOutput()). Devolve quantas escreveu. Sem alocar.
        int process (const float* input, int numInput, float* output);

        int getMaxOutput() const { return maxOutput; }
        int getHalfWidth() const { return halfWidth; }   // amostras de entrada à frente que cada saída precisa

    private:
        int64_t num = 1, den = 1;
        int halfWidth = 1, taps = 2;
        int maxOutput = 0;
        std::vector<float> table;     // den fases x taps coeficientes
        std::vector<float> ring;      // anel espelhado: 2 x ringSize, cada amostra escrita duas vezes
        int64_t ringMask = 0;
        int64_t written = 0;          // amostras de entrada recebidas desde o reset
        int64_t index = 0;            // posição da próxima saída: index + frac / den (em amostras de entrada)
        int64_t frac = 0;
    };

    // Ida e volta: da taxa do anfitrião para a taxa interna (a do modelo), o processamento
    // interno, e de volta. A latência é fixa (getLatency(), à taxa do anfitrião) e não depende
    // do tamanho dos blocos.
    class RoundTrip
    {
    public:
        // Aloca: fora da thread de áudio. maxBlock: o maior bloco que process() recebe.
        void prepare (double hostRate, double innerRate, int maxBlock);
        void reset();   // sem alocar

        int getLatency() const { return latency; }
        int getMaxInnerBlock() const { return down.getMaxOutput(); }
        // Quantas vezes faltaram amostras à saída (não deve acontecer nunca: é para os testes).
        int getUnderflows() const { return underflows; }

        // Processa 'data' no próprio buffer. 'inner (float* x, int n)' trata cada pedaço à taxa
        // interna, no próprio buffer (n <= getMaxInnerBlock()).
        template <typename Inner>
        void process (float* data, int numSamples, Inner&& inner)
        {
            for (int offset = 0; offset < numSamples; offset += maxBlock)
            {
                const int n = numSamples - offset < maxBlock ? numSamples - offset : maxBlock;
                const int m = down.process (data + offset, n, innerBuffer.data());
                if (m > 0)
                    inner (innerBuffer.data(), m);
                const int k = up.process (innerBuffer.data(), m, outBuffer.data());
                pushFifo (outBuffer.data(), k);
                popFifo (data + offset, n);
            }
        }

    private:
        void pushFifo (const float* x, int n);
        void popFifo (float* x, int n);

        Resampler down, up;
        std::vector<float> innerBuffer, outBuffer, fifo;
        int fifoMask = 0, fifoRead = 0, fifoCount = 0;
        int maxBlock = 1, latency = 0, underflows = 0;
    };

    // A fração mais simples (numerador e denominador até 'limit') para a razão entre duas taxas.
    void ratio (double fromRate, double toRate, int64_t& num, int64_t& den, int64_t limit = 4096);
}
