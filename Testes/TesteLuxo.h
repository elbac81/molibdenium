#pragma once

// (v1.22) Os testes do «delay de luxo» (Modulação, 2.ª cabeça, Hold e o Analógico feito como um chip de baldes com compander) e do
// «booster de luxo» (Voz, Tight e Cor). Inclui-se no Teste.cpp, depois do TesteBoost.h (usa o 'testeBoost', o 'verifica', o 'liga'
// e o 'processaDI'); BactoneTeste --luxo corre só estes.

#include "../Source/Delay.h"

namespace testeLuxo
{
    using Vec = std::vector<float>;

    // Um tom que entra e sai em 5 ms (sem estalo), de 'de' a 'ate' segundos.
    inline void rajada (Vec& x, double sr, double hz, float amp, double de, double ate)
    {
        const int a = (int) (de * sr), b = juce::jmin ((int) x.size(), (int) (ate * sr)), rampa = (int) (0.005 * sr);
        for (int i = a; i < b; ++i)
        {
            const float g = juce::jmin (1.0f, (float) (i - a) / (float) rampa, (float) (b - 1 - i) / (float) rampa);
            x[(size_t) i] += amp * g * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) (i - a) / sr);
        }
    }

    // A amplitude de um tom numa janela (correlação com seno e cosseno; a janela tem um número inteiro de ciclos).
    inline double amplitude (const Vec& x, double sr, double hz, double de, double dura, double* fase = nullptr)
    {
        const int a = (int) std::llround (de * sr), n = (int) std::llround (dura * sr);
        double s = 0.0, c = 0.0;
        for (int i = 0; i < n && a + i < (int) x.size(); ++i)
        {
            const double w = juce::MathConstants<double>::twoPi * hz * (double) i / sr;
            s += x[(size_t) (a + i)] * std::sin (w);
            c += x[(size_t) (a + i)] * std::cos (w);
        }
        if (fase != nullptr)
            *fase = std::atan2 (c, s);
        return 2.0 * std::sqrt (s * s + c * c) / (double) n;
    }

    inline double db (double a) { return 20.0 * std::log10 (a + 1.0e-30); }

    inline fx::Delay::Ajustes limpo (int tipo, float tempoMs)
    {
        fx::Delay::Ajustes a;
        a.tempoMs = tempoMs;
        a.repeticoes = 0.0f;
        a.mistura = 1.0f;
        a.fita = 0.0f;
        a.corteAgudos = fx::Delay::agudoDesligado;
        a.corteGraves = fx::Delay::graveDesligado;
        a.tipo = tipo;
        return a;
    }

    // Passa 'x' pelo delay (uma pista), com os ajustes que 'quando' der em cada bloco, e devolve só as repetições (o delay soma-as
    // ao som direto, que passa sem lhe tocarem: tira-se).
    inline Vec corre (const Vec& x, double sr, int bloco, const std::function<fx::Delay::Ajustes (double)>& quando)
    {
        fx::Delay d;
        d.prepare (sr);
        Vec y = x;
        for (int pos = 0; pos < (int) y.size(); pos += bloco)
        {
            d.ajusta (quando ((double) pos / sr));
            d.processa (y.data() + pos, nullptr, juce::jmin (bloco, (int) y.size() - pos));
        }
        for (size_t i = 0; i < y.size(); ++i)
            y[i] -= x[i];
        return y;
    }
}

static void testaDelayDeLuxo (double sr, int bloco)
{
    using namespace testeLuxo;

    // 1. A 2.ª cabeça: uma repetição a uma parte do Tempo, ao nível pedido; a principal fica onde estava.
    {
        bool bem = true;
        juce::String linha;
        for (int padrao = 1; padrao < fx::Delay::numPadroes; ++padrao)
        {
            Vec x ((size_t) (sr * 1.2), 0.0f);
            rajada (x, sr, 1000.0, 0.2f, 0.0, 0.05);
            auto a = limpo (fx::Delay::tipoDigital, 400.0f);
            const auto semEla = corre (x, sr, bloco, [&] (double) { return a; });
            a.cabeca2 = fx::Delay::razaoDoPadrao (padrao);
            a.cabeca2Nivel = 0.7f;
            const auto y = corre (x, sr, bloco, [&] (double) { return a; });
            const double onde = 0.4 * fx::Delay::razaoDoPadrao (padrao);
            const double principal = amplitude (y, sr, 1000.0, 0.41, 0.03), sem = amplitude (semEla, sr, 1000.0, 0.41, 0.03),
                         segunda = amplitude (y, sr, 1000.0, onde + 0.01, 0.03), antes = amplitude (y, sr, 1000.0, onde - 0.045, 0.03);
            linha << juce::String (onde * 1000.0, 0) << " ms a " << juce::String (db (segunda / principal), 1) << " dB; ";
            bem = bem && std::abs (db (principal / sem)) < 0.2 && std::abs (db (segunda / principal) - db (0.7)) < 0.6 && antes < 0.02 * principal;
        }
        std::printf ("      Delay, 2.ª cabeça (Tempo 400 ms, nível 70 %%): %s\n", linha.toRawUTF8());
        verifica (bem, "delay (v1.22): a 2.ª cabeça dá uma repetição a 3/4, 2/3, 1/2 e 0,62 do Tempo, ao nível pedido, sem mexer na principal");
    }

    // 2. A Modulação: as repetições desafinam para cima e para baixo; a 0, paradas.
    {
        auto desvio = [&] (float mod, float hz)
        {
            Vec x ((size_t) (sr * 4.0), 0.0f);
            rajada (x, sr, 1000.0, 0.2f, 0.0, 4.0);
            auto a = limpo (fx::Delay::tipoDigital, 400.0f);
            a.modulacao = mod;
            a.modHz = hz;
            const auto y = corre (x, sr, bloco, [&] (double) { return a; });
            // A fase do tom em janelas de 20 ms: o que ela anda de uma para a outra é o desvio da frequência.
            double maior = 0.0, antes = 0.0;
            for (int k = 0; k < 150; ++k)
            {
                double fase = 0.0;
                amplitude (y, sr, 1000.0, 0.9 + 0.02 * k, 0.02, &fase);
                if (k > 0)
                {
                    double d = fase - antes;
                    while (d > juce::MathConstants<double>::pi)  d -= juce::MathConstants<double>::twoPi;
                    while (d < -juce::MathConstants<double>::pi) d += juce::MathConstants<double>::twoPi;
                    const double dHz = d / (juce::MathConstants<double>::twoPi * 0.02);
                    maior = juce::jmax (maior, std::abs (1200.0 * std::log2 (1.0 + dHz / 1000.0)));
                }
                antes = fase;
            }
            return maior;
        };
        const double nada = desvio (0.0f, 1.0f), pouco = desvio (0.3f, 1.0f), tudo = desvio (1.0f, 1.0f), depressa = desvio (0.3f, 4.0f);
        std::printf ("      Delay, Modulação (cents de desafinação, a 1 Hz): a 0 %% %.2f; a 30 %% %.1f; a 100 %% %.1f; a 30 %% e 4 Hz %.1f\n", nada, pouco, tudo, depressa);
        verifica (nada < 0.5 && pouco > 6.0 && pouco < 16.0 && tudo > 25.0 && tudo < 45.0 && std::abs (depressa / pouco - 1.0) < 0.3,
                  "delay (v1.22): a Modulação desafina as repetições (10 cents a 30 %, um terço de meio-tom a fundo, o mesmo com qualquer Ritmo) e a 0 não mexe");
    }

    // 3. O Hold: o que está no delay repete sem morrer nem escurecer, o que se toca a seguir não entra, e ao largar acaba.
    {
        bool bem = true;
        juce::String linha;
        for (int tipo : { (int) fx::Delay::tipoDigital, (int) fx::Delay::tipoFita, (int) fx::Delay::tipoAnalogico })
        {
            Vec x ((size_t) (sr * 46.0), 0.0f);
            rajada (x, sr, 1500.0, 0.2f, 0.0, 0.3);
            Vec comMais = x;
            rajada (comMais, sr, 620.0, 0.2f, 10.0, 12.0);    // tocado com o Hold ligado: não pode entrar
            auto quando = [&] (double t)
            {
                auto a = limpo (tipo, 400.0f);
                a.fita = 1.0f;
                a.repeticoes = 0.4f;
                a.mistura = 0.5f;
                a.corteAgudos = 4000.0f;
                a.hold = t >= 0.35 && t < 40.0;
                return a;
            };
            const auto y = corre (x, sr, bloco, quando), y2 = corre (comMais, sr, bloco, quando);
            // Em cada volta (400 ms) o tom de 1,5 kHz está em 0,3 s dela. O que se tocou com o Hold ligado: a diferença entre as duas voltas.
            double difere = 0.0;
            for (int i = (int) (38.0 * sr); i < (int) (38.4 * sr); ++i)
                difere = juce::jmax (difere, (double) std::abs (y2[(size_t) i] - y[(size_t) i]));
            const double cedo = amplitude (y, sr, 1500.0, 0.4 * 5 + 0.05, 0.2), tarde = amplitude (y, sr, 1500.0, 0.4 * 95 + 0.05, 0.2),
                         intruso = difere, fim = amplitude (y, sr, 1500.0, 45.0, 0.2);
            linha << (tipo == fx::Delay::tipoDigital ? "Digital" : tipo == fx::Delay::tipoFita ? "Fita" : juce::String::fromUTF8 ("Analógico"))
                  << " " << juce::String (db (tarde / cedo), 2) << " dB em 36 s, o que se tocou depois " << juce::String ((int) std::lround (db (intruso / cedo))) << " dB, 5 s depois de largar "
                  << juce::String ((int) std::lround (db (fim / cedo))) << " dB; ";
            bem = bem && cedo > 0.02 && std::abs (db (tarde / cedo)) < 0.5 && intruso < 0.0001 * cedo && fim < 0.01 * cedo;
        }
        std::printf ("      Delay, Hold: %s\n", linha.toRawUTF8());
        verifica (bem, "delay (v1.22): o Hold segura o que lá está (90 voltas sem perder volume, com a Fita a fundo), não deixa entrar o que se toca e larga");
    }

    // 4. O Analógico como um chip: ao volume do som que entrou, pouca distorção a meio do botão, cada repetição mais escura,
    //    o relógio a descer com o Tempo e o ruído a sumir com as repetições.
    {
        auto eco = [&] (float fita, float tempoMs, double hz, float amp, double* terceiro = nullptr)
        {
            Vec x ((size_t) (sr * 2.6), 0.0f);
            rajada (x, sr, hz, amp, 0.0, 1.0);
            auto a = limpo (fx::Delay::tipoAnalogico, tempoMs);
            a.fita = fita;
            const auto y = corre (x, sr, bloco, [&] (double) { return a; });
            const double t0 = 1.0 + tempoMs * 0.001 - 0.25, f = amplitude (y, sr, hz, t0, 0.2);
            if (terceiro != nullptr)
                *terceiro = db (amplitude (y, sr, 3.0 * hz, t0, 0.2) / f);
            return db (f / amp);
        };
        double h3Meio = 0.0, h3Fundo = 0.0;
        const double fraco = eco (0.35f, 300.0f, 440.0, 0.03f), forte = eco (0.35f, 300.0f, 440.0, 0.25f, &h3Meio), fundo = eco (1.0f, 300.0f, 440.0, 0.25f, &h3Fundo),
                     limpinho = eco (0.0f, 300.0f, 440.0, 0.25f);
        const double a3k150 = eco (0.35f, 150.0f, 3000.0, 0.1f), a3k600 = eco (0.35f, 600.0f, 3000.0, 0.1f), a1k600 = eco (0.35f, 600.0f, 1000.0, 0.1f);
        std::printf ("      Delay Analógico: a repetição de um Lá a -30 dBFS %+.2f dB, a -12 dBFS %+.2f dB (3.º harmónico %.0f dB; com a Fita a fundo %+.2f dB e %.0f dB; a 0 %+.2f dB)\n",
                     fraco, forte, h3Meio, fundo, h3Fundo, limpinho);
        std::printf ("      Delay Analógico: 3 kHz aos 150 ms %+.1f dB, aos 600 ms %+.1f dB; 1 kHz aos 600 ms %+.1f dB; relógio aos 300 ms %.0f Hz, aos 1200 ms %.0f Hz; corte %.0f e %.0f Hz\n",
                     a3k150, a3k600, a1k600, fx::Delay::relogioAnalogico (0.3), fx::Delay::relogioAnalogico (1.2), fx::Delay::corteAnalogico (0.3), fx::Delay::corteAnalogico (1.2));
        verifica (std::abs (fraco) < 0.6 && std::abs (limpinho) < 0.3 && forte > -1.5 && forte < 0.3 && h3Meio < -34.0 && h3Meio > -60.0 && fundo > -4.0 && h3Fundo > h3Meio + 6.0,
                  "delay (v1.22): o Analógico devolve a repetição ao volume do que entrou (o compander não mexe no volume) e satura pouco a meio do botão (1 a 2 %)");
        verifica (a3k150 < -3.0 && a3k150 > -10.0 && a3k600 < a3k150 - 15.0 && a1k600 > -3.0
                      && std::abs (fx::Delay::relogioAnalogico (0.3) - 6826.7) < 1.0 && fx::Delay::relogioAnalogico (1.2) > 4500.0 && fx::Delay::relogioAnalogico (0.05) > 40000.0
                      && fx::Delay::corteAnalogico (0.05) == 3200.0 && std::abs (fx::Delay::corteAnalogico (0.3) - 0.3525 * 6826.7) < 2.0,
                  "delay (v1.22): no Analógico os filtros são fixos (3,2 kHz) nos tempos curtos e descem com o relógio do chip nos compridos");

        // O ruído do chip: ouve-se por baixo das repetições e some com elas (o expansor fecha); o delay acaba por parar.
        Vec x ((size_t) (sr * 8.0), 0.0f);
        rajada (x, sr, 440.0, 0.25f, 0.0, 1.0);
        fx::Delay d;
        d.prepare (sr);
        auto a = limpo (fx::Delay::tipoAnalogico, 300.0f);
        a.fita = 0.35f;
        a.repeticoes = 0.5f;
        Vec y = x;
        for (int pos = 0; pos < (int) y.size(); pos += bloco)
        {
            d.ajusta (a);
            d.processa (y.data() + pos, nullptr, juce::jmin (bloco, (int) y.size() - pos));
        }
        for (size_t i = 0; i < y.size(); ++i)
            y[i] -= x[i];
        auto resto = [&] (double de)   // o que sobra depois de tirar o tom e os harmónicos (um passa-alto de 2.ª diferença não chega: mede-se o total acima)
        {
            double e = 0.0, tom = 0.0;
            const int i0 = (int) (de * sr), n = (int) (0.2 * sr);
            for (int i = i0; i < i0 + n; ++i)
                e += juce::square ((double) y[(size_t) i]);
            for (int k = 1; k <= 7; ++k)
                tom += 0.5 * juce::square (amplitude (y, sr, 440.0 * k, de, 0.2));
            return 10.0 * std::log10 (juce::jmax (1.0e-30, e / n - tom));
        };
        const double comSom = resto (1.35), noFim = resto (7.5);
        bool parou = false;
        {
            a.entra = false;   // (só adormece com o pedal desligado)
            d.ajusta (a);
            Vec z ((size_t) bloco, 0.0f);
            for (int k = 0; k < 4000 && ! d.parado(); ++k)
                d.processa (z.data(), nullptr, bloco);
            parou = d.parado();
        }
        std::printf ("      Delay Analógico, ruído do chip: por baixo da 1.ª repetição %.0f dBFS; 6,5 s depois %.0f dBFS; o delay para: %s\n", comSom, noFim, parou ? "sim" : "não");
        verifica (comSom > -85.0 && comSom < -45.0 && noFim < comSom - 30.0 && parou,
                  "delay (v1.22): o ruído do chip fica por baixo das repetições e some com elas (o compander), e o delay acaba por parar");
    }
}

static void testaBoostDeLuxo (double sr, int bloco)
{
    using namespace testeBoost;
    using Par = std::pair<const char*, float>;
    // A saída de um seno com o Boost ligado e estes ajustes (Master em baixo: sem o limitador da saída).
    auto sai = [&] (std::vector<Par> ajustes, double hz, float amp, bool ligado = true)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);
        liga (p, "master", -30.0f);
        liga (p, "boost_on", ligado ? 1.0f : 0.0f);
        for (const auto& [id, v] : ajustes)
            liga (p, id, v);
        p.prepareToPlay (sr, bloco);
        return vetor (processaDI (p, buffer (seno (sr, hz, 0.8, amp)), bloco));
    };
    auto dB = [&] (const Vec& y, double hz) { return 10.0 * std::log10 (energia (y, (size_t) (0.4 * sr), hz, sr) + 1.0e-30); };
    auto curva = [&] (std::vector<Par> ajustes, double hz)
    {
        return dB (sai (ajustes, hz, 0.01f), hz) - dB (sai ({}, hz, 0.01f, false), hz);
    };

    // 1. As vozes (Level a 0 dB): o Limpo é plano, os Médios são os de sempre, os Agudos e o Gordo têm a curva do circuito.
    {
        auto com = [&] (float voz, double hz) { return curva ({ { "boost_level", 0.0f }, { "boost_voz", voz } }, hz); };
        const double l80 = com (0, 80.0), l800 = com (0, 800.0), l5k = com (0, 5000.0);
        const double m80 = com (1, 80.0), m800 = com (1, 800.0), deSempre = curva ({ { "boost_level", 0.0f } }, 800.0);
        const double a100 = com (2, 100.0), a800 = com (2, 800.0), a3k = com (2, 3200.0);
        const double g80 = com (3, 80.0), g800 = com (3, 800.0), g5k = com (3, 5000.0);
        std::printf ("      Boost, vozes (80/100 Hz, 800 Hz, 3 a 5 kHz, em dB): Limpo %+.1f %+.1f %+.1f; Médios %+.1f %+.1f; Agudos %+.1f %+.1f %+.1f; Gordo %+.1f %+.1f %+.1f\n",
                     l80, l800, l5k, m80, m800, a100, a800, a3k, g80, g800, g5k);
        verifica (std::abs (l80) < 0.1 && std::abs (l800) < 0.1 && std::abs (l5k) < 0.1 && m800 == deSempre && std::abs (m80 + 5.4) < 0.5 && std::abs (m800 - 4.9) < 0.5
                      && a100 < -8.0 && a800 < 0.0 && a3k > 4.5 && g80 > 3.0 && std::abs (g800) < 0.6 && g5k < -1.0 && g5k > -3.0,
                  "boost (v1.22): as quatro vozes (Limpo plano, Médios o de sempre, Agudos sem graves e com +6 dB a 3 kHz, Gordo com +4 dB em baixo e o topo macio)");
    }

    // 2. O Tight: tira graves antes do ganho; a 0 não mexe; os agudos ficam.
    {
        auto com = [&] (float t, double hz) { return curva ({ { "boost_level", 0.0f }, { "boost_voz", 0.0f }, { "boost_tight", t } }, hz); };
        const double t5a80 = com (5, 80.0), t10a80 = com (10, 80.0), t10a200 = com (10, 200.0), t10a3k = com (10, 3200.0), t0a80 = com (0, 80.0);
        const bool igual = sai ({ { "boost_tight", 0.0f } }, 110.0, 0.1f) == sai ({}, 110.0, 0.1f);
        std::printf ("      Boost, Tight: a 5, 80 Hz %+.1f dB; a 10, 80 Hz %+.1f dB, 200 Hz %+.1f dB, 3,2 kHz %+.1f dB; a 0 %+.2f dB; canto de %.0f a %.0f Hz\n",
                     t5a80, t10a80, t10a200, t10a3k, t0a80, (double) BactoneProcessor::boostTightHz (0.0f), (double) BactoneProcessor::boostTightHz (10.0f));
        verifica (igual && std::abs (t0a80) < 0.05 && t5a80 < -5.0 && t5a80 > -10.0 && t10a80 < -15.0 && t10a200 < -9.0 && t10a3k > -1.0
                      && std::abs (BactoneProcessor::boostTightHz (10.0f) - 720.0f) < 1.0f,
                  "boost (v1.22): o Tight corta os graves antes do ganho (até -17 dB a 80 Hz) sem tirar agudos, e a 0 é o som de antes");
    }

    // 3. A Cor: quem toca baixo sai limpo, quem toca forte satura; o Limpo satura igual dos dois lados (só harmónicos ímpares),
    //    o Gordo e os Agudos mais de um lado (harmónicos pares); a 0 é o som de antes, amostra a amostra.
    {
        auto harmonicos = [&] (float voz, float cor, float amp, double& h2, double& h3)
        {
            const auto y = sai ({ { "boost_level", 6.0f }, { "boost_voz", voz }, { "boost_cor", cor } }, 220.0, amp);
            const double f = dB (y, 220.0);
            h2 = dB (y, 440.0) - f;
            h3 = dB (y, 660.0) - f;
            return f;
        };
        double h2, h3, fracoH2, fracoH3, limpoH2, limpoH3, gordoH2, gordoH3, meioH2, meioH3;
        harmonicos (0, 10.0f, 0.02f, fracoH2, fracoH3);
        harmonicos (0, 10.0f, 0.4f, limpoH2, limpoH3);
        harmonicos (3, 10.0f, 0.4f, gordoH2, gordoH3);
        harmonicos (3, 5.0f, 0.1f, meioH2, meioH3);
        const double semCor = harmonicos (3, 0.0f, 0.4f, h2, h3), comCor = harmonicos (3, 5.0f, 0.02f, h2, h3), semCorFraco = harmonicos (3, 0.0f, 0.02f, h2, h3);
        const bool igual = sai ({ { "boost_cor", 0.0f } }, 220.0, 0.4f) == sai ({}, 220.0, 0.4f);
        std::printf ("      Boost, Cor a 10 (2.º e 3.º harmónico, dB): Limpo a tocar baixo %.0f %.0f; Limpo forte %.0f %.0f; Gordo forte %.0f %.0f; Gordo com a Cor a 5 e a tocar normal %.0f %.0f\n",
                     fracoH2, fracoH3, limpoH2, limpoH3, gordoH2, gordoH3, meioH2, meioH3);
        juce::ignoreUnused (semCor);
        verifica (igual && fracoH2 < -80.0 && fracoH3 < -80.0 && limpoH3 > -20.0 && limpoH2 < -80.0 && gordoH2 > -30.0 && gordoH3 > -20.0
                      && meioH2 < -40.0 && std::abs (comCor - semCorFraco) < 0.2,
                  "boost (v1.22): a Cor deixa limpo quem toca baixo e satura quem toca forte; o Gordo satura mais de um lado (harmónicos pares), o Limpo não");
    }
}
