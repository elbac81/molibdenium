#pragma once

// Testes do Boost da v0.48 (fx::BoostMais e os 4 tipos novos): neutro não mexe em nada, os tipos
// novos ao volume do Médios, a Saturação (harmónicos a subir, volume quase igual, 18 V mais limpo,
// pouco aliasing), os Graves e Agudos, e a Mistura. Inclui-se no Teste.cpp (precisa de 'verifica',
// 'liga', 'processaDI', 'processaFrase' e 'aliasingDb'); BactoneTeste --boost corre só estes.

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
    auto prepara = [&] (BactoneProcessor& p, const Conf& c)
    {
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);
        c (p);
        p.prepareToPlay (sr, bloco);
    };
    // O volume da guitarra sintética (dB) com o processador assim.
    auto volume = [&] (const Conf& c)
    {
        BactoneProcessor p;
        prepara (p, c);
        return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
    };
    // A saída de um seno (dB nessa frequência), com o Master em baixo (sem o limitador da saída).
    auto saiDb = [&] (const Conf& c, double hz, float amp = 0.02f)
    {
        BactoneProcessor p;
        prepara (p, [&] (BactoneProcessor& q) { liga (q, "master", -30.0f); c (q); });
        const auto y = vetor (processaDI (p, buffer (seno (sr, hz, 0.6, amp)), bloco));
        return 10.0 * std::log10 (energia (y, (size_t) (0.3 * sr), hz, sr) + 1.0e-30);
    };
    // Harmónicos 2.º a 10.º de um seno de 220 Hz contra a fundamental (dB).
    auto thd = [&] (const Conf& c, float amp)
    {
        BactoneProcessor p;
        prepara (p, [&] (BactoneProcessor& q) { liga (q, "master", -30.0f); c (q); });
        const auto y = vetor (processaDI (p, buffer (seno (sr, 220.0, 0.6, amp)), bloco));
        const size_t i0 = (size_t) (0.3 * sr);
        const double f = energia (y, i0, 220.0, sr);
        double h = 0.0;
        for (int k = 2; k <= 10; ++k)
            h += energia (y, i0, 220.0 * k, sr);
        return 10.0 * std::log10 ((h + 1.0e-30) / (f + 1.0e-30));
    };

    // 1. Neutro (Saturação 0, Graves e Agudos a 5, Mistura 100 %): não mexe em nada, amostra a amostra.
    {
        fx::BoostMais b;
        b.prepare (sr, bloco);
        auto x = vetor (sintetica::frase (sr));
        auto y = x;
        fx::BoostMais::Ajustes a;
        for (size_t pos = 0; pos < y.size(); pos += (size_t) bloco)
        {
            const int n = (int) juce::jmin ((size_t) bloco, y.size() - pos);
            b.guardaSeco (y.data() + pos, n);
            b.processSaturacao (y.data() + pos, n, true, a);
            b.processTomEMistura (y.data() + pos, n, true, a);
        }
        std::printf ("      Boost, atraso do andar da Saturação (4x): %d amostras\n", b.getLatencia());
        verifica (y == x, "boost (v0.48): com a Saturação a 0, Graves e Agudos a 5 e a Mistura a 100 % não mexe em nada (o som de antes)");
    }

    // 2. Os tipos novos soam tão alto como o Médios com o mesmo Nível.
    {
        const double vm = volume (comBoost ({ { "boost_type", 1.0f } }));
        juce::String texto;
        double pior = 0.0;
        for (int t = 5; t <= 8; ++t)
        {
            const double v = volume (comBoost ({ { "boost_type", (float) t } }));
            texto << BactoneProcessor::boostTypeNames[t] << " " << juce::String (v - vm, 2) << "  ";
            pior = std::max (pior, std::abs (v - vm));
        }
        std::printf ("      Boost, tipos novos em relação ao Médios (Nível 6): %s\n", texto.toRawUTF8());
        verifica (pior < 1.0, "volumes: os tipos novos do boost soam tão alto como o Médios (±1 dB)");
    }

    // 3. A resposta dos tipos novos.
    {
        auto ganho = [&] (int tipo, double hz)
        {
            return saiDb (comBoost ({ { "boost_type", (float) tipo }, { "boost_level", 6.0f } }), hz) - saiDb ([] (BactoneProcessor&) {}, hz);
        };
        const double ge100 = ganho (5, 100.0), ge3k = ganho (5, 3000.0), ti80 = ganho (6, 80.0), ti1k = ganho (6, 1000.0),
                     tr100 = ganho (7, 100.0), tr1k = ganho (7, 1000.0), tr5k = ganho (7, 5000.0), fi100 = ganho (8, 100.0), fi5k = ganho (8, 5000.0);
        std::printf ("      Boost, ganho: Germanium 100 Hz %.1f / 3 kHz %.1f; Tight 80 Hz %.1f / 1 kHz %.1f; Transparent 100 Hz %.1f / 1 kHz %.1f / 5 kHz %.1f; Tape 100 Hz %.1f / 5 kHz %.1f dB\n",
                     ge100, ge3k, ti80, ti1k, tr100, tr1k, tr5k, fi100, fi5k);
        verifica (ge3k > ge100 + 15.0, "boost germânio: treble booster (os agudos bem acima dos graves)");
        verifica (ti1k > ti80 + 8.0, "boost tight: tira os graves (80 Hz bem abaixo do 1 kHz)");
        verifica (std::abs (tr100 - tr1k) < 3.5 && std::abs (tr5k - tr1k) < 3.0, "boost transparent: quase plano (±3 dB entre 100 Hz e 5 kHz)");
        verifica (fi5k > fi100 + 4.0, "boost tape: brilho largo em cima e graves apertados");
    }

    // 4. A Saturação: os harmónicos sobem com ela, o volume quase não muda, 18 V é mais limpo.
    {
        juce::String texto;
        bool sobe = true;
        double piorVol = 0.0;
        for (int tipo : { 0, 4, 5 })
        {
            double antes = -300.0;
            const double v0 = volume (comBoost ({ { "boost_type", (float) tipo }, { "boost_drive", tipo == 5 ? 3.0f : 0.0f } }));
            texto << BactoneProcessor::boostTypeNames[tipo] << ":";
            for (float s : { 2.5f, 5.0f, 7.5f, 10.0f })
            {
                const double h = thd (comBoost ({ { "boost_type", (float) tipo }, { "boost_drive", s } }), 0.3f);
                const double v = volume (comBoost ({ { "boost_type", (float) tipo }, { "boost_drive", s } }));
                texto << " " << juce::String (s, 1) << " -> " << juce::String (h, 0) << " dB (vol " << juce::String (v - v0, 1) << ")";
                if (tipo != 5 || s > 3.0f)
                    sobe = sobe && h > antes - 0.5;
                antes = h;
                piorVol = std::max (piorVol, std::abs (v - v0));
            }
            texto << ";  ";
        }
        std::printf ("      Boost, Saturação (harmónicos de 220 Hz a 0,3; volume em relação à Saturação 0): %s\n", texto.toRawUTF8());
        verifica (sobe, "boost: a Saturação sobe os harmónicos (Clean, Cozy e Germanium Hi)");
        verifica (piorVol < 1.5, "volumes: rodar a Saturação do boost não mexe no volume mais de 1,5 dB");

        const double h9 = thd (comBoost ({ { "boost_type", 0.0f }, { "boost_drive", 5.0f } }), 0.3f);
        const double h18 = thd (comBoost ({ { "boost_type", 0.0f }, { "boost_drive", 5.0f }, { "boost_supply", 1.0f } }), 0.3f);
        const double geSem = thd (comBoost ({ { "boost_type", 5.0f } }), 0.1f), cleanSem = thd (comBoost ({ { "boost_type", 0.0f } }), 0.1f);
        std::printf ("      Boost, Saturação 5 no Clean: 9 V %.0f dB, 18 V %.0f dB; sem Saturação (0,1): Germanium %.0f dB, Clean %.0f dB\n", h9, h18, geSem, cleanSem);
        verifica (h18 < h9 - 4.0, "boost: a 18 V satura menos do que a 9 V (mais folga)");
        verifica (geSem > -45.0 && geSem > cleanSem + 20.0, "boost germânio: satura sempre um pouco, mesmo com a Saturação a 0");

        // Aliasing com a Saturação a fundo (o Nível a 6 dB: a 24 dB entra a saturação do topo, a de
        // antes, sem sobreamostragem).
        double pior = -300.0;
        juce::String txt;
        for (int tipo : { 0, 4, 5, 8 })
        {
            double a = -300.0;
            for (double hz : { 2953.0, 4567.0 })
                a = juce::jmax (a, aliasingDb ([tipo] (BactoneProcessor& p) { liga (p, "master", -20.0f); liga (p, "boost_on", 1.0f); liga (p, "boost_type", (float) tipo);
                                                                                liga (p, "boost_drive", 10.0f); }, sr, hz, 0.3f, 40));
            txt << BactoneProcessor::boostTypeNames[tipo] << " " << juce::String (a, 1) << "  ";
            pior = juce::jmax (pior, a);
        }
        std::printf ("      Boost, Saturação 10, aliasing (pior de 2953 e 4567 Hz): %s\n", txt.toRawUTF8());
        verifica (pior < -50.0, "boost: com a Saturação a fundo, o aliasing fica abaixo de -50 dB (o andar vai a 4x)");
    }

    // 5. Graves e Agudos.
    {
        auto tom = [&] (float g, float a, double hz)
        {
            return saiDb (comBoost ({ { "boost_type", 0.0f }, { "boost_bass", g }, { "boost_treble", a } }), hz)
                   - saiDb (comBoost ({ { "boost_type", 0.0f } }), hz);
        };
        const double g10 = tom (10, 5, 60.0), g0 = tom (0, 5, 60.0), a10 = tom (5, 10, 8000.0), a0 = tom (5, 0, 8000.0), meio = tom (10, 10, 800.0);
        std::printf ("      Boost, Graves 10 / 0 a 60 Hz: %+.1f / %+.1f dB; Agudos 10 / 0 a 8 kHz: %+.1f / %+.1f dB; os dois a 10 a 800 Hz: %+.1f dB\n", g10, g0, a10, a0, meio);
        verifica (g10 > 7.0 && g0 < -7.0 && a10 > 7.0 && a0 < -7.0 && std::abs (meio) < 3.0,
                  "boost: os Graves e os Agudos sobem e descem até ~10 dB nas pontas, sem mexer muito nos médios");
    }

    // 6. Trocar de tipo para um que satura, e rodar a Saturação, com o som a passar: sem saltos.
    {
        BactoneProcessor p;
        prepara (p, comBoost ({ { "boost_type", 1.0f }, { "master", -20.0f } }));
        const auto x = seno (sr, 220.0, 2.0, 0.1f);
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        float pior = 0.0f, piorParado = 0.0f, ant = 0.0f;
        int nBloco = 0;
        for (size_t pos = 0; pos + (size_t) bloco <= x.size(); pos += (size_t) bloco, ++nBloco)
        {
            const bool mexe = nBloco >= 40;
            if (mexe)
            {
                liga (p, "boost_type", (float) (5 + (nBloco / 20) % 4));
                liga (p, "boost_drive", (float) ((nBloco * 3) % 11));
            }
            buf.clear();
            std::copy (x.begin() + (long) pos, x.begin() + (long) pos + bloco, buf.getWritePointer (0));
            p.processBlock (buf, midi);
            for (int i = 0; i < bloco; ++i)
            {
                const float v = buf.getSample (0, i), salto = std::abs (v - ant);
                ant = v;
                if (nBloco > 10)
                    (mexe ? pior : piorParado) = std::max (mexe ? pior : piorParado, salto);
            }
        }
        std::printf ("      Boost, maior salto entre amostras: parado %.4f, a trocar de tipo (que satura) e a rodar a Saturação %.4f\n", piorParado, pior);
        verifica (pior < 3.0f * piorParado + 0.01f, "boost: trocar para um tipo que satura e rodar a Saturação com o som a passar não estala");
    }

    // 7. A Mistura: a 0 é o som sem o boost; a 50 % fica entre os dois.
    {
        const double sem = saiDb ([] (BactoneProcessor&) {}, 440.0), com = saiDb (comBoost ({ { "boost_type", 0.0f }, { "boost_level", 12.0f } }), 440.0);
        const double m0 = saiDb (comBoost ({ { "boost_type", 0.0f }, { "boost_level", 12.0f }, { "boost_mix", 0.0f } }), 440.0);
        const double m50 = saiDb (comBoost ({ { "boost_type", 0.0f }, { "boost_level", 12.0f }, { "boost_mix", 50.0f } }), 440.0);
        std::printf ("      Boost Mistura (Clean, 12 dB): sem boost %.1f, Mistura 0 %.1f, 50 %% %.1f, 100 %% %.1f dB\n", sem, m0, m50, com);
        verifica (std::abs (m0 - sem) < 0.1 && m50 > sem + 3.0 && m50 < com - 3.0, "boost: a Mistura a 0 é o som sem boost, a 50 % fica entre os dois");
    }
}
