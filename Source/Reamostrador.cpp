#include "Reamostrador.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace resample
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;
        // Janela de Kaiser para a atenuação pedida (a fórmula de Kaiser para A > 50 dB).
        constexpr double kaiserBetaDe (double attenuation) { return 0.1102 * (attenuation - 8.7); }
        constexpr double cutoffFraction = 1.0;  // do Nyquist da taxa mais baixa (a transição fica à volta dele)

        // Função de Bessel modificada I0 (para a janela de Kaiser), pela série de potências.
        double besselI0 (double x)
        {
            double sum = 1.0, term = 1.0;
            const double half = 0.5 * x;
            for (int k = 1; k < 64; ++k)
            {
                term *= half / (double) k;
                sum += term * term;
                if (term * term < sum * 1.0e-17)
                    break;
            }
            return sum;
        }

        int nextPowerOfTwo (int64_t n)
        {
            int p = 1;
            while (p < n)
                p <<= 1;
            return p;
        }
    }

    void ratio (double fromRate, double toRate, int64_t& num, int64_t& den, int64_t limit)
    {
        const int64_t a = std::max<int64_t> (1, std::llround (fromRate));
        const int64_t b = std::max<int64_t> (1, std::llround (toRate));
        const int64_t g = std::gcd (a, b);
        num = a / g;
        den = b / g;
        if (num <= limit && den <= limit)
            return;

        // Taxas estranhas (47999 Hz...): o último convergente da fração contínua que cabe no
        // limite. O modelo corre a uma taxa que difere uma fração ínfima da dele.
        int64_t p0 = 0, q0 = 1, p1 = 1, q1 = 0;
        double r = (double) a / (double) b;
        for (int i = 0; i < 64; ++i)
        {
            const double whole = std::floor (r);
            const auto c = (int64_t) whole;
            const int64_t p2 = c * p1 + p0, q2 = c * q1 + q0;
            if (p2 > limit || q2 > limit)
                break;
            p0 = p1; q0 = q1; p1 = p2; q1 = q2;
            const double rest = r - whole;
            if (rest < 1.0e-12)
                break;
            r = 1.0 / rest;
        }
        if (q1 == 0) { num = limit; den = 1; return; }
        num = std::max<int64_t> (1, p1);
        den = q1;
    }

    // --- Resampler ---

    int Resampler::zeroCrossingsFor (double lowerRate, double passband, double attenuation)
    {
        // A transição vai da banda (fp) a 'taxa baixa - fp', simétrica à volta do Nyquist: em
        // radianos por amostra da taxa baixa, 2 pi (1 - 2 fp / fs). Kaiser: N = (A - 7,95) / (2,285 dw) + 1.
        const double fs = std::max (8000.0, lowerRate);
        const double fp = std::min (passband, 0.45 * fs);
        const double dw = 2.0 * pi * (1.0 - 2.0 * fp / fs);
        const double n = (attenuation - 7.95) / (2.285 * dw) + 1.0;
        return std::clamp ((int) std::ceil (0.5 * n), 8, 64);
    }

    void Resampler::prepare (int64_t numerator, int64_t denominator, int maxInput, double lowerRate, double passband, double attenuation)
    {
        const double kaiserBeta = kaiserBetaDe (attenuation);
        num = std::max<int64_t> (1, numerator);
        den = std::max<int64_t> (1, denominator);
        maxInput = std::max (1, maxInput);

        // A descer de taxa, o filtro corta mais abaixo (no Nyquist da saída) e fica mais largo
        // em amostras de entrada.
        const double widen = std::max (1.0, (double) num / (double) den);
        halfWidth = (int) std::ceil ((double) zeroCrossingsFor (lowerRate, passband, attenuation) * widen);
        taps = 2 * halfWidth;
        const double cutoff = cutoffFraction / widen;   // 1 = Nyquist da entrada

        // Coeficientes de cada fase: a saída fica a 'f' (0 a 1) depois da amostra 'index';
        // o coeficiente j multiplica a amostra index - halfWidth + 1 + j.
        table.assign ((size_t) (den * taps), 0.0f);
        std::vector<double> h ((size_t) taps);
        const double i0Beta = besselI0 (kaiserBeta);
        for (int64_t phase = 0; phase < den; ++phase)
        {
            const double f = (double) phase / (double) den;
            double sum = 0.0;
            for (int j = 0; j < taps; ++j)
            {
                const double d = f + (double) (halfWidth - 1 - j);   // distância à amostra j
                const double x = d / (double) halfWidth;
                const double window = std::abs (x) < 1.0 ? besselI0 (kaiserBeta * std::sqrt (1.0 - x * x)) / i0Beta : 0.0;
                const double arg = cutoff * d;
                const double sinc = std::abs (arg) < 1.0e-12 ? 1.0 : std::sin (pi * arg) / (pi * arg);
                h[(size_t) j] = cutoff * sinc * window;
                sum += h[(size_t) j];
            }
            // Cada fase soma exatamente 1: um sinal constante passa sem mudar de nível.
            float* row = table.data() + phase * taps;
            for (int j = 0; j < taps; ++j)
                row[j] = (float) (h[(size_t) j] / sum);
        }

        maxOutput = (int) ((maxInput * den + num - 1) / num) + 2;

        const int ringSize = nextPowerOfTwo (maxInput + taps + 4);
        ring.assign ((size_t) ringSize * 2, 0.0f);
        ringMask = ringSize - 1;
        reset();
    }

    void Resampler::reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        written = 0;
        index = 0;
        frac = 0;
    }

    int Resampler::process (const float* input, int numInput, float* output)
    {
        const int64_t size = ringMask + 1;
        for (int i = 0; i < numInput; ++i)
        {
            const auto w = (size_t) (written & ringMask);
            ring[w] = input[i];
            ring[w + (size_t) size] = input[i];   // a cópia espelhada: a janela lê-se sempre seguida
            ++written;
        }

        // Antes do início, o passado é silêncio (o anel começa a zeros).
        int produced = 0;
        while (index < written - halfWidth && produced < maxOutput)
        {
            const float* x = ring.data() + ((index - halfWidth + 1) & ringMask);
            const float* h = table.data() + frac * taps;
            float acc = 0.0f;
            for (int j = 0; j < taps; ++j)
                acc += x[j] * h[j];
            output[produced++] = acc;

            frac += num;
            index += frac / den;
            frac %= den;
        }
        return produced;
    }

    // --- RoundTrip ---

    void RoundTrip::prepare (double hostRate, double innerRate, int block)
    {
        int64_t a = 1, b = 1;
        ratio (hostRate, innerRate, a, b);
        maxBlock = std::max (1, block);
        const double baixa = std::min (hostRate, innerRate);
        // (v1.16) O filtro curto de tempo real, nos dois sentidos (ver Reamostrador.h).
        down.prepare (a, b, maxBlock, baixa, Resampler::passbandTempoRealHz, Resampler::attenuationTempoRealDb);
        up.prepare (b, a, down.getMaxOutput(), baixa, Resampler::passbandTempoRealHz, Resampler::attenuationTempoRealDb);
        innerBuffer.assign ((size_t) down.getMaxOutput(), 0.0f);
        outBuffer.assign ((size_t) up.getMaxOutput(), 0.0f);

        // Cada sentido calcula uma amostra quando já tem halfWidth amostras à frente dela. Com
        // esta folga à saída, há sempre amostras para devolver, seja qual for o tamanho dos blocos:
        // a ida atrasa halfWidth amostras do anfitrião, a volta halfWidth amostras internas.
        latency = down.getHalfWidth() + (int) ((up.getHalfWidth() * a + b - 1) / b);

        const int fifoSize = nextPowerOfTwo (latency + up.getMaxOutput() + 4);
        fifo.assign ((size_t) fifoSize, 0.0f);
        fifoMask = fifoSize - 1;
        reset();
    }

    void RoundTrip::reset()
    {
        down.reset();
        up.reset();
        std::fill (fifo.begin(), fifo.end(), 0.0f);
        fifoRead = 0;
        fifoCount = latency;   // a latência: começa com este silêncio à saída
        underflows = 0;
    }

    void RoundTrip::pushFifo (const float* x, int n)
    {
        for (int i = 0; i < n && fifoCount <= fifoMask; ++i)
        {
            fifo[(size_t) ((fifoRead + fifoCount) & fifoMask)] = x[i];
            ++fifoCount;
        }
    }

    void RoundTrip::popFifo (float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            if (fifoCount > 0)
            {
                x[i] = fifo[(size_t) fifoRead];
                fifoRead = (fifoRead + 1) & fifoMask;
                --fifoCount;
            }
            else
            {
                x[i] = 0.0f;
                ++underflows;
            }
        }
    }
}
