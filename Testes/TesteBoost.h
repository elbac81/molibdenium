#pragma once

// Testes dos Agudos do Boost (fx::Prateleira; v0.48, mais fortes na v0.51): a 5 não mexem em nada,
// nas pontas sobem e descem os agudos. (Até à v0.49 testava-se também a Saturação, os Graves, a Mistura e os tipos.)
// Inclui-se no Teste.cpp (precisa de 'verifica', 'liga' e 'processaDI'); BactoneTeste --boost corre
// só estes.

#include "../Source/Pedais.h"
#include "GuitarraSintetica.h"

namespace testeBoost
{
    using Vec = std::vector<float>;

    inline Vec seno (double sr, double hz, double segundos, float amp)
    {
        Vec x ((size_t) (sr * segundos));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        return x;
    }

    inline double energia (const Vec& x, size_t inicio, double hz, double sr)
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (size_t i = inicio; i < x.size(); ++i)
        {
            const double s0 = x[i] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        return s1 * s1 + s2 * s2 - c * s1 * s2;
    }

    inline juce::AudioBuffer<float> buffer (const Vec& x)
    {
        juce::AudioBuffer<float> b (1, (int) x.size());
        std::copy (x.begin(), x.end(), b.getWritePointer (0));
        return b;
    }

    inline Vec vetor (const juce::AudioBuffer<float>& b)
    {
        return Vec (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    }
}

static void testaBoostMais (double sr, int bloco)
{
    using namespace testeBoost;
    using Conf = std::function<void (BactoneProcessor&)>;
    auto comBoost = [] (std::initializer_list<std::pair<const char*, float>> lista) -> Conf
    {
        std::vector<std::pair<const char*, float>> v (lista);
        return [v] (BactoneProcessor& p)
        {
            liga (p, "boost_on", 1.0f);
            for (const auto& [id, x] : v)
                liga (p, id, x);
        };
    };
    // A saída de um seno (dB nessa frequência), com o Master em baixo (sem o limitador da saída).
    auto saiDb = [&] (const Conf& c, double hz, float amp = 0.02f)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);
        liga (p, "master", -30.0f);
        c (p);
        p.prepareToPlay (sr, bloco);
        const auto y = vetor (processaDI (p, buffer (seno (sr, hz, 0.6, amp)), bloco));
        return 10.0 * std::log10 (energia (y, (size_t) (0.3 * sr), hz, sr) + 1.0e-30);
    };

    // 1. Os Agudos a 5: não mexem em nada, amostra a amostra.
    {
        fx::Prateleira b;
        b.prepare (sr, 1200.0, 0.6f);
        auto x = vetor (sintetica::frase (sr));
        auto y = x;
        for (size_t pos = 0; pos < y.size(); pos += (size_t) bloco)
            b.process (y.data() + pos, (int) juce::jmin ((size_t) bloco, y.size() - pos), 0.0f);
        verifica (y == x, "boost (v0.48): com os Agudos a 5 não mexe em nada (o som de antes)");
    }

    // 2. Os Agudos nas pontas.
    {
        auto tom = [&] (float a, double hz)
        {
            return saiDb (comBoost ({ { "boost_treble", a } }), hz) - saiDb (comBoost ({}), hz);
        };
        const double a10 = tom (10, 8000.0), a0 = tom (0, 8000.0), dois10 = tom (10, 2000.0), dois0 = tom (0, 2000.0),
                     mil10 = tom (10, 1000.0), meio = tom (10, 200.0);
        std::printf ("      Boost, Agudos 10 / 0: a 8 kHz %+.1f / %+.1f dB, a 2 kHz %+.1f / %+.1f dB, a 1 kHz %+.1f dB; a 10, a 200 Hz: %+.1f dB\n",
                     a10, a0, dois10, dois0, mil10, meio);
        verifica (a10 > 10.0 && a0 < -10.0 && dois10 > 8.0 && dois0 < -8.0 && mil10 > 4.0 && std::abs (meio) < 2.0,
                  "boost (v0.51): os Agudos sobem e descem ~12 dB nas pontas, já a partir de 1 kHz, sem mexer nos graves");
    }
}
