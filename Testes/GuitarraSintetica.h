#pragma once

// Uma "guitarra" sintética para os testes: cordas dedilhadas pelo algoritmo de Karplus-Strong
// (K. Karplus e A. Strong, 1983; com as extensões de D. Jaffe e J. O. Smith, 1983). É um
// algoritmo publicado e de uso livre (as patentes expiraram há muito). Não soa como uma
// guitarra a sério, mas tem o que interessa para medir: ataques, acordes e notas que decaem.
//
// O espectro e o nível seguem uma DI a sério (gravada com o Gravar DI, nov. 2026): a energia
// está entre 125 e 500 Hz e cai cerca de 6 dB por oitava acima disso (cordas e captador).
// Sem esse filtro a sintética tinha agudos a mais e a calibração dos volumes dos canais, feita
// com ela, falhava com uma guitarra a sério (o Clean ficava ~9 dB acima do Lead). Picos a -6 dBFS.
//
// Também serve para medir o volume como o ouvido o sente: a ponderação K da norma
// ITU-R BS.1770 (a mesma dos LUFS), que é pública.

#include <juce_dsp/juce_dsp.h>

namespace sintetica
{
    // Uma corda: linha de atraso com um filtro de média (perde agudos a cada volta).
    inline void dedilha (juce::AudioBuffer<float>& out, double sr, double inicio, double hz,
                         double duracao, float amplitude, float abafar, juce::Random& rng)
    {
        const double atraso = sr / hz;
        const int n = (int) atraso + 2;
        std::vector<float> linha ((size_t) n, 0.0f);

        // Excitação: ruído com os agudos suavizados (a palheta), metade da linha.
        float lp = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            lp += 0.55f * ((rng.nextFloat() * 2.0f - 1.0f) - lp);
            linha[(size_t) i] = lp;
        }
        float media = 0.0f;
        for (auto v : linha) media += v;
        media /= (float) n;
        float pico = 1.0e-6f;
        for (auto& v : linha) { v -= media; pico = juce::jmax (pico, std::abs (v)); }
        for (auto& v : linha) v *= amplitude / pico;

        // Decaimento por volta: notas graves duram mais, como numa guitarra. 'abafar' encurta-as.
        const double t60 = juce::jlimit (0.4, 4.0, 3.5 * std::pow (110.0 / hz, 0.5)) * (1.0 - 0.85 * abafar);
        const float rho = (float) std::pow (10.0, -3.0 / (t60 * hz));
        const float brilho = 0.5f - 0.2f * abafar;   // mais abafado: perde agudos mais depressa

        const int i0 = (int) (inicio * sr), total = (int) (duracao * sr);
        const double frac = atraso - std::floor (atraso);
        int escrita = 0;
        float anterior = 0.0f, ap = 0.0f, apIn = 0.0f;
        const float c = (float) ((1.0 - frac) / (1.0 + frac));   // passa-tudo para o atraso fracionário
        const int inteiro = (int) atraso;
        for (int k = 0; k < total && i0 + k < out.getNumSamples(); ++k)
        {
            const int leitura = (escrita - inteiro + n) % n;
            const float x = linha[(size_t) leitura];
            const float y = rho * ((1.0f - brilho) * x + brilho * anterior);
            anterior = x;
            const float apOut = c * y + apIn - c * ap;   // passa-tudo de 1.ª ordem
            apIn = y; ap = apOut;
            linha[(size_t) escrita] = apOut;
            escrita = (escrita + 1) % n;
            out.addSample (0, i0 + k, x);
        }
    }

    inline double hzDe (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

    // 6 segundos: acorde de Mi menor (de cima para baixo), power chord abafado em Lá,
    // e uma frase de notas soltas.
    inline juce::AudioBuffer<float> frase (double sr)
    {
        juce::AudioBuffer<float> out (1, (int) (sr * 6.0));
        out.clear();
        juce::Random rng (1234);

        const int miMenor[] = { 40, 47, 52, 55, 59, 64 };
        for (int i = 0; i < 6; ++i)
            dedilha (out, sr, 0.05 + 0.012 * i, hzDe (miMenor[i]), 2.4, 0.13f, 0.0f, rng);

        const int la5[] = { 45, 52, 57 };
        for (int vez = 0; vez < 4; ++vez)
            for (int i = 0; i < 3; ++i)
                dedilha (out, sr, 2.5 + 0.25 * vez + 0.006 * i, hzDe (la5[i]), 0.25, 0.18f, 0.7f, rng);

        const int notas[] = { 64, 67, 69, 71, 74, 76, 74, 71 };
        for (int i = 0; i < 8; ++i)
            dedilha (out, sr, 3.6 + 0.28 * i, hzDe (notas[i]), i == 7 ? 1.5 : 0.4, 0.22f, 0.0f, rng);

        // Cordas e captador: passa-baixo de 1.ª ordem a 300 Hz, medido contra a DI a sério
        // (bandas de oitava a menos de ~3 dB até 2 kHz). Depois, picos a -6 dBFS.
        const float a = (float) std::exp (-juce::MathConstants<double>::twoPi * 300.0 / sr);
        float y = 0.0f, pico = 1.0e-6f;
        auto* d = out.getWritePointer (0);
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            y = (1.0f - a) * d[i] + a * y;
            d[i] = y;
            pico = juce::jmax (pico, std::abs (y));
        }
        out.applyGain (0.5f / pico);
        return out;
    }

    // Volume percebido de um canal (dB, como LUFS mas sem as janelas de 400 ms).
    inline double volumeK (const juce::AudioBuffer<float>& b, int canal, double sr, int inicio = 0)
    {
        using C = juce::dsp::IIR::ArrayCoefficients<float>;
        juce::dsp::IIR::Filter<float> prato, graves;
        *prato.coefficients  = C::makeHighShelf (sr, 1681.0, 0.707f, juce::Decibels::decibelsToGain (4.0f));
        *graves.coefficients = C::makeHighPass (sr, 38.0, 0.5f);
        double soma = 0.0;
        const auto* d = b.getReadPointer (canal);
        const int n = b.getNumSamples();
        for (int i = 0; i < n; ++i)
        {
            const float y = graves.processSample (prato.processSample (d[i]));
            if (i >= inicio)
                soma += (double) y * y;
        }
        return -0.691 + 10.0 * std::log10 (juce::jmax (1.0e-12, soma / juce::jmax (1, n - inicio)));
    }
}
