#pragma once

// (v1.23) O espectro do EQ paramétrico: o que se vê por trás da curva e o «Achar aspereza». Corre na thread das mensagens; do áudio só vem
// uma cópia das últimas amostras. A ideia de achar uma ressonância (o espectro menos ele próprio alisado) é de Grachten, Deruty e Tanguy,
// «Auto-adaptive Resonance Equalization using Dilated Residual Networks» (2018, arXiv 1807.08636); as contas são nossas.

#include "Pedais.h"
#include <array>
#include <atomic>

namespace fx
{
    class EscutaEq
    {
    public:
        static constexpr int tamanho = 4096;
        std::atomic<bool> querem { false };   // só se copia com a gaveta aberta

        void junta (const float* d, int n)   // na thread de áudio
        {
            if (! querem.load (std::memory_order_relaxed))
                return;
            auto p = pos.load (std::memory_order_relaxed);
            for (int i = 0; i < n; ++i, ++p)
                som[p % tamanho].store (d[i], std::memory_order_relaxed);
            pos.store (p, std::memory_order_release);
        }
        juce::uint32 le (float* destino) const
        {
            const auto p = pos.load (std::memory_order_acquire);
            for (juce::uint32 i = 0; i < tamanho; ++i)
                destino[i] = som[(p + i) % tamanho].load (std::memory_order_relaxed);
            return p;
        }

    private:
        std::array<std::atomic<float>, tamanho> som {};
        std::atomic<juce::uint32> pos { 0 };
    };

    class EspectroEq
    {
    public:
        static constexpr int bandas = 120;   // 12 por oitava, de 20 Hz a 20 kHz
        static double hzDe (double b) { return 20.0 * std::pow (1000.0, b / (bandas - 1)); }

        // Uma janela de som (EscutaEq::tamanho amostras) → a força de cada banda, em dB (um seno a 0 dBFS dá 0).
        void analisa (const float* x, double sr, std::array<float, bandas>& db)
        {
            for (int i = 0; i < EscutaEq::tamanho; ++i)
                dados[(size_t) i] = x[i] * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / EscutaEq::tamanho));
            std::fill (dados.begin() + EscutaEq::tamanho, dados.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (dados.data(), true);
            const double porBin = sr / EscutaEq::tamanho;
            for (int b = 0; b < bandas; ++b)
            {
                const double de = hzDe (b - 0.5) / porBin, ate = hzDe (b + 0.5) / porBin;
                double p = 0.0;
                if (ate - de < 2.0)   // nos graves há menos riscas do que bandas: interpola-se
                {
                    const double onde = juce::jlimit (0.0, EscutaEq::tamanho / 2 - 1.0, hzDe (b) / porBin);
                    const auto i = (size_t) onde;
                    const double f = onde - (double) i, m = (1.0 - f) * dados[i] + f * dados[i + 1];
                    p = m * m;
                }
                else
                    for (int i = (int) std::ceil (de); i < juce::jmin (ate, EscutaEq::tamanho / 2.0); ++i)
                        p = juce::jmax (p, (double) dados[(size_t) i] * dados[(size_t) i]);
                db[(size_t) b] = (float) (10.0 * std::log10 (p * 16.0 / ((double) EscutaEq::tamanho * EscutaEq::tamanho) + 1.0e-12));
            }
        }

    private:
        juce::dsp::FFT fft { 12 };
        std::vector<float> dados = std::vector<float> ((size_t) EscutaEq::tamanho * 2, 0.0f);
    };

    // Ouve uns segundos de guitarra e diz que zona dos agudos salta mais para fora das vizinhas.
    class AchaAspereza
    {
    public:
        static constexpr int precisa = 60;   // janelas com som (a 85 ms, cinco segundos)
        struct Resultado { bool ha = false; float hz = 3000.0f, corteDb = 0.0f, q = 2.5f, saltaDb = 0.0f; };

        void comeca() { soma.fill (0.0); janelas = 0; }
        float feito() const { return juce::jmin (1.0f, (float) janelas / precisa); }
        void junta (const std::array<float, EspectroEq::bandas>& db)
        {
            const float topo = *std::max_element (db.begin(), db.end());
            if (topo < -65.0f)   // uma pausa não conta
                return;
            ++janelas;
            for (size_t b = 0; b < db.size(); ++b)
                soma[b] += std::pow (10.0, juce::jmax (-60.0f, db[b] - topo) * 0.1);   // cada janela vale o mesmo, forte ou fraca
        }
        Resultado resultado() const
        {
            std::array<double, EspectroEq::bandas> m {};
            for (size_t b = 0; b < m.size(); ++b)
                m[b] = 10.0 * std::log10 (soma[b] / juce::jmax (1, janelas) + 1.0e-9);
            auto media = [&] (int de, int ate) { double t = 0.0; int n = 0; for (int b = juce::jmax (0, de); b <= juce::jmin (EspectroEq::bandas - 1, ate); ++b, ++n) t += m[(size_t) b]; return t / juce::jmax (1, n); };
            Resultado r;
            double melhor = -100.0;
            for (int b = 0; b < EspectroEq::bandas; ++b)
            {
                const double hz = EspectroEq::hzDe (b);
                if (hz < 1200.0 || hz > 7000.0)
                    continue;
                // A zona (um terço de oitava) contra a linha que une as vizinhas dos dois lados (de meia a uma oitava e um quarto).
                const double salta = media (b - 2, b + 2) - 0.5 * (media (b - 15, b - 6) + media (b + 6, b + 15));
                if (salta > melhor)
                {
                    melhor = salta;
                    r.hz = (float) hz;
                }
            }
            r.saltaDb = (float) melhor;
            r.ha = janelas > 0 && melhor > 1.5;
            r.corteDb = (float) -juce::jlimit (3.0, 9.0, 1.2 * melhor);
            return r;
        }

    private:
        std::array<double, EspectroEq::bandas> soma {};
        int janelas = 0;
    };
}
