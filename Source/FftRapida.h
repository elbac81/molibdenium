#pragma once

#include <juce_core/juce_core.h>
#include <complex>
#include <vector>

// (v1.25) Uma FFT de sinais reais, para a thread de áudio. A do JUCE, sem as bibliotecas da Intel ou da Apple, usa um motor de reserva que
// faz a conta complexa inteira: 120 us em 4096 pontos nesta máquina, contra ~20 desta. O truque é o de sempre: as amostras pares na parte
// real e as ímpares na imaginária de uma FFT complexa de metade do tamanho (radix 2), e no fim separam-se. Só reserva memória no prepare.
class FftRapida
{
public:
    explicit FftRapida (int ordem) { prepare (ordem); }

    void prepare (int ordem)
    {
        n = 1 << ordem;
        const int m = n / 2;
        z.assign ((size_t) m, {});
        giros.resize ((size_t) m);
        aoContrario.resize ((size_t) m);
        for (int i = 0; i < m; ++i)
        {
            const double a = -juce::MathConstants<double>::twoPi * i / n;
            giros[(size_t) i] = { (float) std::cos (a), (float) std::sin (a) };
            int r = 0;
            for (int b = 0; b < ordem - 1; ++b)
                r |= ((i >> b) & 1) << (ordem - 2 - b);
            aoContrario[(size_t) i] = r;
        }
    }
    int tamanho() const { return n; }

    // De n reais para n/2 + 1 pares (real, imaginária). 'x' tem de ter lugar para n + 2 (como a do JUCE, que pede 2n).
    void direta (float* x)
    {
        const int m = n / 2;
        for (int i = 0; i < m; ++i)
            z[(size_t) aoContrario[(size_t) i]] = { x[2 * i], x[2 * i + 1] };
        roda();
        // (em floats soltos e sem tocar no x a meio das leituras: com std::complex esta volta demorava mais do que a FFT)
        const auto* d = reinterpret_cast<const float*> (z.data());
        const auto* w = reinterpret_cast<const float*> (giros.data());
        x[0] = d[0] + d[1];
        x[1] = 0.0f;
        x[n] = d[0] - d[1];
        x[n + 1] = 0.0f;
        for (int k = 1; k < m; ++k)
        {
            const int c = m - k;
            const float ar = d[2 * k], ai = d[2 * k + 1], br = d[2 * c], bi = d[2 * c + 1];
            const float pr = 0.5f * (ar + br), pi = 0.5f * (ai - bi), dr = 0.5f * (ar - br), di = 0.5f * (ai + bi);
            const float wr = w[2 * k], wi = w[2 * k + 1];
            x[2 * k] = pr + di * wr + dr * wi;
            x[2 * k + 1] = pi + di * wi - dr * wr;
        }
    }

    // De n/2 + 1 pares para n reais, já dividido por n (a volta da 'direta' dá o mesmo som).
    void inversa (float* x)
    {
        const int m = n / 2;
        const auto* w = giros.data();
        const float escala = 1.0f / (float) m;
        for (int k = 0; k < m; ++k)
        {
            const float ar = x[2 * k], ai = x[2 * k + 1], br = x[2 * (m - k)], bi = -x[2 * (m - k) + 1];
            const float pr = 0.5f * (ar + br), pi = 0.5f * (ai + bi), dr = 0.5f * (ar - br), di = 0.5f * (ai - bi);
            const float wr = w[k].real(), wi = -w[k].imag();   // o giro ao contrário
            const float ir = dr * wr - di * wi, ii = dr * wi + di * wr;
            // Z = P + i I, conjugado (a inversa faz-se com a direta: conj, FFT, conj).
            z[(size_t) aoContrario[(size_t) k]] = { pr - ii, -(pi + ir) };
        }
        roda();
        for (int i = 0; i < m; ++i)
        {
            x[2 * i] = z[(size_t) i].real() * escala;
            x[2 * i + 1] = -z[(size_t) i].imag() * escala;
        }
    }

private:
    void roda()   // radix 2, no lugar, com a entrada já baralhada
    {
        const int m = n / 2;
        auto* d = reinterpret_cast<float*> (z.data());
        const auto* w = reinterpret_cast<const float*> (giros.data());
        for (int tam = 1, salto = m; tam < m; tam *= 2, salto /= 2)
            for (int g = 0; g < m; g += 2 * tam)
            {
                float* a = d + 2 * g;
                float* b = a + 2 * tam;
                for (int k = 0; k < tam; ++k)
                {
                    const float wr = w[2 * k * salto], wi = w[2 * k * salto + 1];
                    const float br = b[2 * k] * wr - b[2 * k + 1] * wi, bi = b[2 * k] * wi + b[2 * k + 1] * wr;
                    b[2 * k] = a[2 * k] - br;
                    b[2 * k + 1] = a[2 * k + 1] - bi;
                    a[2 * k] += br;
                    a[2 * k + 1] += bi;
                }
            }
    }

    int n = 0;
    std::vector<std::complex<float>> z, giros;
    std::vector<int> aoContrario;
};
