#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <complex>
#include <vector>

// v1.03: o volume com que um modelo NAM soa a uma guitarra. A "loudness" que vem nos ficheiros .nam mede-se com
// um sinal de treino (ruídos e varrimentos, mais forte do que uma guitarra) e em banda larga: com ela, dois amps
// "ao mesmo volume" ficavam até 9 dB afastados. Aqui passa pelo modelo uma guitarra curta e mede-se o que se ouve
// depois de uma coluna: a ponderação K e as portas da norma ITU-R BS.1770 (a dos LUFS), que é pública.
namespace volumenam
{
    // O nível da guitarra de medida: o melhor para uma DI verdadeira (partes fortes e fracas) e para a guitarra dos
    // testes foi -25 dB, medido com 35 amps de 3 em 3 dB (BactoneTeste --volumes-nam); a isso tira-se 2,4 dB, que
    // é o Drive de origem (4). Mais forte, os amps limpos (que não comprimem) ficavam baixos ao tocar normal; mais
    // fraca, altos.
    constexpr double volumeDaGuitarraDb = -27.4;

    // O volume (dB) de um som, como se saísse de uma coluna de guitarra: 80 Hz a 5 kHz, ponderação K, blocos de
    // 100 ms e a porta relativa de -10 dB (as pausas não contam). -200 se não há som ou não é finito.
    // Com coluna = false, sem esse filtro (o som já passou por uma coluna).
    inline double mede (const std::vector<float>& x, double taxa, bool coluna = true)
    {
        using C = juce::dsp::IIR::Coefficients<float>;
        juce::dsp::IIR::Filter<float> filtros[5];
        filtros[0].coefficients = C::makeHighPass (taxa, 80.0f, 0.707f);
        filtros[1].coefficients = C::makeLowPass (taxa, 5000.0f, 0.541f);   // Butterworth de 4.ª ordem
        filtros[2].coefficients = C::makeLowPass (taxa, 5000.0f, 1.307f);
        filtros[3].coefficients = C::makeHighShelf (taxa, 1681.0f, 0.707f, juce::Decibels::decibelsToGain (4.0f));
        filtros[4].coefficients = C::makeHighPass (taxa, 38.0f, 0.5f);
        const int bloco = juce::jmax (1, (int) (taxa * 0.1));
        std::vector<double> blocos;
        double soma = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            float v = x[i];
            for (int k = coluna ? 0 : 3; k < 5; ++k)
                v = filtros[k].processSample (v);
            soma += (double) v * v;
            if ((int) (i % (size_t) bloco) == bloco - 1)
            {
                if (! std::isfinite (soma))
                    return -200.0;
                blocos.push_back (soma / bloco);
                soma = 0.0;
            }
        }
        double media = 0.0;
        for (const double b : blocos)
            media += b / (double) juce::jmax ((size_t) 1, blocos.size());
        double total = 0.0;
        int conta = 0;
        for (const double b : blocos)
            if (b >= media * 0.1)
            {
                total += b;
                ++conta;
            }
        return conta == 0 || total <= 1.0e-18 ? -200.0 : 10.0 * std::log10 (total / conta) - 0.691;
    }

    // Dois segundos de guitarra, sempre iguais: um acorde, dois power chords abafados e quatro notas, fortes e
    // fracas, com cordas de Karplus-Strong (1983, livre) e o espectro de uma DI verdadeira.
    inline std::vector<float> guitarra (double taxa)
    {
        std::vector<float> out ((size_t) (taxa * 2.0), 0.0f);
        juce::Random sorte (4321);
        auto corda = [&] (double inicio, int midi, double duracao, float amplitude, double t60)
        {
            const double hz = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
            const int n = juce::jmax (2, juce::roundToInt (taxa / hz));
            std::vector<float> linha ((size_t) n);
            float lp = 0.0f, media = 0.0f, pico = 1.0e-6f;
            for (auto& v : linha)
            {
                lp += 0.55f * (sorte.nextFloat() * 2.0f - 1.0f - lp);
                v = lp;
                media += v / (float) n;
            }
            for (auto& v : linha)
                pico = juce::jmax (pico, std::abs (v -= media));
            const float rho = (float) std::pow (10.0, -3.0 / (t60 * hz));
            const int i0 = (int) (inicio * taxa), total = (int) (duracao * taxa);
            float anterior = 0.0f;
            for (int k = 0, p = 0; k < total && i0 + k < (int) out.size(); ++k, p = p + 1 == n ? 0 : p + 1)
            {
                const float x = linha[(size_t) p];
                out[(size_t) (i0 + k)] += x * amplitude / pico;
                linha[(size_t) p] = rho * 0.5f * (x + anterior);
                anterior = x;
            }
        };
        const int acorde[] { 40, 47, 52, 55, 59, 64 }, quinta[] { 45, 52, 57 }, notas[] { 64, 69, 76, 72 };
        const float forcas[] { 0.30f, 0.12f, 0.24f, 0.16f };
        for (int i = 0; i < 6; ++i)
            corda (0.012 * i, acorde[i], 0.85, 0.08f, 2.5);
        for (int vez = 0; vez < 2; ++vez)
            for (int i = 0; i < 3; ++i)
                corda (0.85 + 0.2 * vez + 0.006 * i, quinta[i], 0.2, vez == 0 ? 0.13f : 0.07f, 0.5);
        for (int i = 0; i < 4; ++i)
            corda (1.25 + 0.18 * i, notas[i], i == 3 ? 0.3 : 0.2, forcas[i], 2.0);
        // Cordas e captador: 1.ª ordem a 300 Hz.
        const float a = (float) std::exp (-juce::MathConstants<double>::twoPi * 300.0 / taxa);
        float y = 0.0f;
        for (auto& v : out)
            v = y = (1.0f - a) * v + a * y;
        const float g = (float) std::pow (10.0, (volumeDaGuitarraDb - mede (out, taxa)) / 20.0);
        for (auto& v : out)
            v *= g;
        return out;
    }

    // O acerto (dB) de uma IR de coluna: com ele, um amp com esta IR soa tão alto como um que já traz a coluna (o
    // filtro de coluna do mede()). A energia da IR não chega: conta igual os graves e os agudos que uma guitarra
    // não tem, e as IR ficavam 1 a 2 dB abaixo. O som é a guitarra de medida com a distorção de um amp a meio.
    inline double acertoDaIr (const float* ir, int n, double taxa)
    {
        auto x = guitarra (taxa);
        for (auto& v : x)
            v = std::tanh (12.0f * v);
        const int total = (int) x.size() + n;
        int ordem = 1;
        while ((1 << ordem) < total)
            ++ordem;
        juce::dsp::FFT fft (ordem);
        std::vector<float> a ((size_t) 2 << ordem, 0.0f), b ((size_t) 2 << ordem, 0.0f);
        std::copy (x.begin(), x.end(), a.begin());
        std::copy (ir, ir + n, b.begin());
        fft.performRealOnlyForwardTransform (a.data(), true);
        fft.performRealOnlyForwardTransform (b.data(), true);
        for (size_t k = 0; k <= (size_t) 1 << ordem; k += 2)
        {
            const std::complex<float> p = std::complex<float> (a[k], a[k + 1]) * std::complex<float> (b[k], b[k + 1]);
            a[k] = p.real();
            a[k + 1] = p.imag();
        }
        fft.performRealOnlyInverseTransform (a.data());
        const double depois = mede (std::vector<float> (a.begin(), a.begin() + (long) x.size()), taxa, false);
        return depois <= -200.0 ? 0.0 : mede (x, taxa) - depois;
    }
}
