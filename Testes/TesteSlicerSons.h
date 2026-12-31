#pragma once

// (v1.26) O Slicer com Filtro, Balanço e Volume estável, e os seis sons prontos.
static void testaSlicerSons (double sr, int bloco)
{
    const double doisPi = juce::MathConstants<double>::twoPi;
    using S = fx::Slicer;
    const int n = (int) (4.0 * sr);
    auto corre = [&] (std::vector<float> x, double passoHz, int padrao, int forma, const S::Extras& e)
    {
        S s;
        s.prepare (sr);
        for (int p = 0; p < (int) x.size(); p += bloco)
            s.process (x.data() + p, nullptr, juce::jmin (bloco, (int) x.size() - p), true, passoHz, padrao, 1.0f, 3.0f, forma, 0.0f, e);
        return x;
    };
    auto tom = [&] (double hz) { std::vector<float> x ((size_t) n); for (int i = 0; i < n; ++i) x[(size_t) i] = 0.2f * (float) std::sin (doisPi * hz * i / sr); return x; };
    auto rms = [&] (const std::vector<float>& x, double de, double ate) { double t = 0.0; const int a = (int) (de * sr), b = (int) (ate * sr); for (int i = a; i < b; ++i) t += x[(size_t) i] * x[(size_t) i]; return std::sqrt (t / (b - a)); };

    // O Filtro a 100: o passo calado do Alternado deixa passar os graves e tira os agudos. (4 passos por segundo: o 2.º vai de 0,25 a 0,5 s)
    {
        S::Extras e;
        e.filtro = 1.0f;
        const auto grave = corre (tom (100.0), 4.0, 0, S::corte, e), agudo = corre (tom (3000.0), 4.0, 0, S::corte, e);
        const double g = 20.0 * std::log10 (rms (grave, 1.3, 1.48) / 0.1414), a = 20.0 * std::log10 (rms (agudo, 1.3, 1.48) / 0.1414), aberto = 20.0 * std::log10 (rms (agudo, 1.05, 1.22) / 0.1414);
        std::printf ("      Slicer com o Filtro a 100, passo fechado: 100 Hz a %+.1f dB, 3 kHz a %+.1f; passo aberto: 3 kHz a %+.1f\n", g, a, aberto);
        verifica (g > -2.0 && a < -35.0 && std::abs (aberto) < 0.6, "slicer (v1.26): o Filtro escurece os passos em vez de os calar");
    }
    // O Balanço a 100: o 2.º passo de cada par começa a 2/3 do par; a 0, a meio. O par acaba sempre no mesmo sítio.
    {
        bool sobe = true;
        double antes = -1.0;
        for (double p = 0.0; p < 16.0; p += 0.001)
        {
            const double q = S::comBalanco (p, 1.0);
            sobe = sobe && q >= antes && std::floor (q * 0.5) == std::floor (p * 0.5);
            antes = q;
        }
        verifica (sobe && (int) S::comBalanco (1.32, 1.0) == 0 && (int) S::comBalanco (1.34, 1.0) == 1 && S::comBalanco (5.7, 0.0) == 5.7,
                  "slicer (v1.26): o Balanço vai até à tercina, e cada par de passos acaba a tempo");
    }
    // Os sons prontos: põem-se, reconhecem-se, a Divisão e a Profundidade não os tiram, e a parte mais forte fica ao volume da guitarra.
    {
        BactoneProcessor p;
        bool certos = BactoneProcessor::sonsSlicer().size() == 6 && p.slicerDeOrigem();
        for (int i = 0; i < 6; ++i)
        {
            p.aplicaSomSlicer (i);
            liga (p, "slicer_div", 1.0f);
            liga (p, "slicer_depth", 80.0f);
            certos = certos && p.somSlicerAgora() == i && ! p.slicerDeOrigem();
        }
        liga (p, "slicer_p2", 1.0f - p.params.getRawParameterValue ("slicer_p2")->load() > 0.0f ? 1.0f : 2.0f);
        certos = certos && p.somSlicerAgora() == -1;
        verifica (certos, "slicer (v1.26): os seis sons prontos põem-se e reconhecem-se; a Divisão e a Profundidade são de quem toca");
    }
    {
        // Notas dedilhadas de dois em dois tempos; compara-se a janela de 0,4 s mais forte, com e sem o Volume estável.
        std::vector<float> x ((size_t) (int) (10.0 * sr));
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = i / sr, d = std::fmod (t, 1.0);
            for (int h = 1; h <= 6; ++h)
                x[i] += (float) (0.15 / h * std::exp (-1.5 * d) * juce::jmin (1.0, d * 500.0) * std::sin (doisPi * 196.0 * h * t + h));
        }
        auto forte = [&] (const std::vector<float>& v) { double m = 0.0; for (double t = 5.0; t < 9.5; t += 0.05) m = juce::jmax (m, rms (v, t, t + 0.4)); return 20.0 * std::log10 (m); };
        const double seco = forte (x);
        double pior = 0.0, piorSem = 0.0;
        for (int padrao : { 0, 2, 5, 10 })
            for (int forma : { 0, 1, 2 })
            {
                S::Extras e;
                piorSem = juce::jmax (piorSem, std::abs (forte (corre (x, 8.0, padrao, forma, e)) - seco));
                e.estavel = true;
                const double com = forte (corre (x, 8.0, padrao, forma, e)) - seco;
                std::printf ("%s%d/%d %+.1f", padrao == 0 && forma == 0 ? "      Slicer, padrao/forma: " : "  ", padrao, forma, com);
                pior = juce::jmax (pior, std::abs (com));
            }
        std::printf ("\n      Slicer, a parte mais forte contra o som direto (4 padrões, 3 formas): pior %.1f dB; sem o Volume estável %.1f\n", pior, piorSem);
        verifica (pior < 2.5 && pior < piorSem - 1.5, "slicer (v1.26): com o Volume estável fica ao volume da guitarra em qualquer padrão e forma");
    }
}
