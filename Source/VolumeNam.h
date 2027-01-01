#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>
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
    // Com coluna = false, sem esse filtro (o som já passou por uma coluna; para os testes).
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

    // Quanto pesa cada frequência (de 0 a 24 kHz) no volume de uma guitarra a sair de um amp: o espectro da guitarra
    // de medida com a distorção de um amp a meio, com a ponderação K. Calcula-se uma vez.
    struct Pesos
    {
        std::vector<double> w;
        double passoHz = 1.0, comColuna = 1.0;   // a soma com o filtro de coluna do mede()
    };
    inline const Pesos& pesos()
    {
        static const Pesos p = []
        {
            Pesos r;
            constexpr double taxa = 48000.0;
            constexpr int ordem = 13, tamanho = 1 << ordem;
            auto x = guitarra (taxa);
            for (auto& v : x)
                v = std::tanh (12.0f * v);
            r.w.assign ((size_t) tamanho / 2 + 1, 0.0);
            r.passoHz = taxa / tamanho;
            juce::dsp::FFT fft (ordem);
            std::vector<float> bloco ((size_t) tamanho * 2);
            for (size_t de = 0; de + (size_t) tamanho <= x.size(); de += (size_t) tamanho / 2)
            {
                std::fill (bloco.begin(), bloco.end(), 0.0f);
                for (int i = 0; i < tamanho; ++i)
                    bloco[(size_t) i] = x[de + (size_t) i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) tamanho));
                fft.performRealOnlyForwardTransform (bloco.data(), true);
                for (size_t k = 0; k < r.w.size(); ++k)
                    r.w[k] += (double) bloco[2 * k] * bloco[2 * k] + (double) bloco[2 * k + 1] * bloco[2 * k + 1];
            }
            using C = juce::dsp::IIR::Coefficients<float>;
            const C::Ptr k1 = C::makeHighShelf (taxa, 1681.0f, 0.707f, juce::Decibels::decibelsToGain (4.0f)), k2 = C::makeHighPass (taxa, 38.0f, 0.5f);
            const C::Ptr coluna[] { C::makeHighPass (taxa, 80.0f, 0.707f), C::makeLowPass (taxa, 5000.0f, 0.541f), C::makeLowPass (taxa, 5000.0f, 1.307f) };
            r.comColuna = 0.0;
            for (size_t k = 0; k < r.w.size(); ++k)
            {
                const double hz = juce::jlimit (1.0, taxa * 0.499, (double) k * r.passoHz);
                r.w[k] *= std::pow (k1->getMagnitudeForFrequency (hz, taxa) * k2->getMagnitudeForFrequency (hz, taxa), 2.0);
                double g = 1.0;
                for (const auto& c : coluna)
                    g *= c->getMagnitudeForFrequency (hz, taxa);
                r.comColuna += r.w[k] * g * g * r.passoHz;
            }
            return r;
        }();
        return p;
    }

    // O acerto (dB) de uma IR de coluna: com ele, um amp com esta IR soa tão alto como um que já traz a coluna (o
    // filtro de coluna do mede()). A energia da IR não chega: conta igual os graves e os agudos que uma guitarra
    // não tem, e as IR ficavam 1 a 2 dB abaixo.
    // 'curva' (opcional): o ganho de um filtro a seguir à coluna, pela frequência. Com ela, devolve quanto falta (dB) para o filtro tirar a esta IR
    // o mesmo volume que tira a uma coluna normal (v1.28, para o Corpo).
    inline double acertoDaIr (const float* ir, int n, double taxa, double (*curva) (double hz) = nullptr)
    {
        const auto& p = pesos();
        int ordem = 12;
        while ((1 << ordem) < n)
            ++ordem;
        juce::dsp::FFT fft (ordem);
        std::vector<float> h ((size_t) 2 << ordem, 0.0f);
        std::copy (ir, ir + n, h.begin());
        fft.performRealOnlyForwardTransform (h.data(), true);
        const double passo = taxa / (double) (1 << ordem);
        double soma = 0.0, filtrada = 0.0;
        for (size_t k = 0; k <= (size_t) 1 << (ordem - 1); ++k)
        {
            const double pos = (double) k * passo / p.passoHz;
            const auto i = (size_t) pos;
            if (i + 1 >= p.w.size())
                break;
            const double w = p.w[i] + (pos - (double) i) * (p.w[i + 1] - p.w[i]);
            const double e = w * ((double) h[2 * k] * h[2 * k] + (double) h[2 * k + 1] * h[2 * k + 1]) * passo;
            soma += e;
            if (curva != nullptr)
                filtrada += e * std::pow (curva ((double) k * passo), 2.0);
        }
        if (curva != nullptr)
        {
            static const double normal = [&]
            {
                // (a coluna do mede(), como em pesos())
                using C = juce::dsp::IIR::Coefficients<float>;
                const C::Ptr coluna[] { C::makeHighPass (48000.0, 80.0f, 0.707f), C::makeLowPass (48000.0, 5000.0f, 0.541f), C::makeLowPass (48000.0, 5000.0f, 1.307f) };
                double com = 0.0;
                for (size_t k = 0; k < p.w.size(); ++k)
                {
                    const double hz = juce::jlimit (1.0, 48000.0 * 0.499, (double) k * p.passoHz);
                    double g = curva (hz);
                    for (const auto& c : coluna)
                        g *= c->getMagnitudeForFrequency (hz, 48000.0);
                    com += p.w[k] * g * g * p.passoHz;
                }
                return com / p.comColuna;
            }();
            return soma > 0.0 && filtrada > 0.0 && std::isfinite (soma) ? 10.0 * std::log10 (normal * soma / filtrada) : 0.0;
        }
        return soma > 0.0 && std::isfinite (soma) ? 10.0 * std::log10 (p.comColuna / soma) : 0.0;
    }
}
