#pragma once

// (v1.25) O Synth: seguir bends e vibrato sem atraso, a Sustentação, o Sub, a Queda e os sons prontos.
static void testaSynth (double sr, int bloco)
{
    using G = synth::GuitarSynth;
    const double doisPi = juce::MathConstants<double>::twoPi;
    // Uma corda com vários harmónicos, a morrer, com a altura a variar no tempo.
    auto corda = [&] (double segundos, double morre, const std::function<double (double)>& hz)
    {
        std::vector<float> x ((size_t) (segundos * sr), 0.0f);
        double fase = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            fase += doisPi * hz (t) / sr;
            for (int h = 1; h <= 6; ++h)
                x[i] += (float) (0.2 / h * std::exp (-t * morre * (1.0 + 0.2 * h)) * std::sin (h * fase + 0.7 * h));
        }
        return x;
    };
    auto corre = [&] (const std::vector<float>& x, const G::Settings& s, const std::function<void (double, float)>& ve = {})
    {
        G g;
        g.prepare (sr);
        std::vector<float> y (x.size());
        for (size_t i = 0; i < x.size(); i += 32)
        {
            const int n = (int) juce::jmin ((size_t) 32, x.size() - i);
            g.process (x.data() + i, y.data() + i, n, s);
            if (ve)
                ve ((double) (i + (size_t) n) / sr, g.getTrackedHz());
        }
        return y;
    };
    auto rms = [&] (const std::vector<float>& y, double de, double ate)
    {
        double e = 0.0;
        for (size_t i = (size_t) (de * sr); i < (size_t) (ate * sr); ++i)
            e += (double) y[i] * y[i];
        return 10.0 * std::log10 (e / ((ate - de) * sr) + 1.0e-14);
    };
    G::Settings serra;
    serra.wave = G::Wave::saw;

    // 1. Um vibrato largo (um meio-tom para cada lado, 6 vezes por segundo) e um bend de um tom em 100 ms.
    {
        auto vibrato = [] (double t) { return 587.3 * std::exp2 (std::sin (juce::MathConstants<double>::twoPi * 6.0 * t) / 12.0 * juce::jlimit (0.0, 1.0, (t - 0.2) * 5.0)); };
        auto bend = [] (double t) { return 392.0 * std::exp2 (2.0 / 12.0 * juce::jlimit (0.0, 1.0, (t - 0.4) / 0.1)); };
        double pior[2] {}, soma[2] {};
        int contas[2] {};
        for (int qual = 0; qual < 2; ++qual)
        {
            const std::function<double (double)> f = qual == 0 ? std::function<double (double)> (vibrato) : std::function<double (double)> (bend);
            corre (corda (1.2, 1.0, f), serra, [&] (double t, float hz)
            {
                if (t < 0.15 || t > 1.1)
                    return;
                const double e = hz > 0.0f ? 1200.0 * std::abs (std::log2 (hz / f (t))) : 1200.0;
                pior[qual] = juce::jmax (pior[qual], e);
                soma[qual] += e;
                ++contas[qual];
            });
        }
        std::printf ("      Synth a seguir: num vibrato de um meio-tom desvia-se %.0f cents em média (pior %.0f); num bend de um tom, %.0f (pior %.0f)\n",
                     soma[0] / contas[0], pior[0], soma[1] / contas[1], pior[1]);
        verifica (soma[0] / contas[0] < 25.0 && pior[0] < 60.0 && soma[1] / contas[1] < 12.0 && pior[1] < 70.0, "synth (v1.25): segue bends e vibrato de perto, sem andar ao contrário");
    }
    // 2. A Sustentação segura o volume e cala-se com a corda; a zero, tudo como antes.
    {
        auto s = serra;
        s.envelope = 0.0f;
        const auto x = corda (4.0, 1.2, [] (double) { return 196.0; });
        const auto sem = corre (x, s);
        s.sustentacao = 1.0f;
        const auto com = corre (x, s);
        const double cai0 = rms (sem, 0.2, 0.4) - rms (sem, 1.6, 1.8), cai1 = rms (com, 0.2, 0.4) - rms (com, 1.6, 1.8);
        auto y = x;
        y.resize (x.size() + (size_t) sr, 0.0f);
        const double fim = rms (corre (y, s), 4.8, 4.95);
        std::printf ("      Sustentação: em 1,4 s o som cai %.1f dB sem ela e %.1f com ela; depois de a corda parar fica a %.0f dB\n", cai0, cai1, fim);
        verifica (cai0 > 8.0 && std::abs (cai1) < 2.0 && fim < -70.0, "synth (v1.25): a Sustentação segura a nota, e cala-se quando a corda se cala");
    }
    // 3. O Sub põe energia uma oitava abaixo; a Queda fecha o filtro mais depressa do que a corda.
    {
        auto energiaEm = [&] (const std::vector<float>& y, double hz, double de, double ate)
        {
            std::complex<double> z {};
            for (size_t i = (size_t) (de * sr); i < (size_t) (ate * sr); ++i)
                z += (double) y[i] * std::polar (0.5 - 0.5 * std::cos (doisPi * ((double) i / sr - de) / (ate - de)), -doisPi * hz * (double) i / sr);
            return 20.0 * std::log10 (std::abs (z) / ((ate - de) * sr) + 1.0e-9);
        };
        const auto x = corda (1.5, 0.8, [] (double) { return 220.0; });
        auto s = serra;
        s.envelope = 0.0f;
        s.filter = 8.0f;
        const double sem = energiaEm (corre (x, s), 110.0, 0.4, 0.9);
        s.sub = 1.0f;
        const double com = energiaEm (corre (x, s), 110.0, 0.4, 0.9);
        s.sub = 0.0f;
        s.filter = 3.0f;
        s.envelope = 10.0f;
        const auto segue = corre (x, s);
        s.queda = 8.0f;
        const auto cai = corre (x, s);
        const double brilho0 = energiaEm (segue, 1760.0, 0.5, 0.8) - energiaEm (segue, 220.0, 0.5, 0.8), brilho1 = energiaEm (cai, 1760.0, 0.5, 0.8) - energiaEm (cai, 220.0, 0.5, 0.8);
        std::printf ("      Sub: 110 Hz numa nota de 220 passam de %.0f a %.0f dB; Queda: o 8.º harmónico meio segundo depois passa de %.0f a %.0f dB\n", sem, com, brilho0, brilho1);
        verifica (com > sem + 25.0 && brilho1 < brilho0 - 6.0, "synth (v1.25): o Sub dá a oitava abaixo e a Queda fecha o filtro sozinha");
    }
    // 4. Os sons prontos.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        bool ok = p.synthDeOrigem() && p.somSynthAgora() == -1;
        juce::String linha;
        const auto semSynth = processaFrase (p, sr, bloco);
        const double v0 = sintetica::volumeK (semSynth, 0, sr);
        for (int i = 0; i < (int) BactoneProcessor::sonsSynth().size(); ++i)
        {
            BactoneProcessor q;
            q.setPlayConfigDetails (1, 2, sr, bloco);
            q.aplicaSomSynth (i);
            q.params.getParameter ("synth_on")->setValueNotifyingHost (1.0f);
            q.prepareToPlay (sr, bloco);
            const auto y = processaFrase (q, sr, bloco);
            const double v = sintetica::volumeK (y, 0, sr) - v0;
            linha << BactoneProcessor::sonsSynth()[(size_t) i].nome << " " << juce::String (v, 1) << "  ";
            ok = ok && std::isfinite (v) && y.getMagnitude (0, y.getNumSamples()) <= 1.0f && std::abs (v) < 4.0 && q.somSynthAgora() == i;
            q.params.getParameter ("synth_mix")->setValueNotifyingHost (0.2f);
            ok = ok && q.somSynthAgora() == i;
        }
        std::printf ("      Sons do Synth, volume contra a guitarra (dB): %s\n", linha.toRawUTF8());
        verifica (ok, "synth (v1.25): os seis sons prontos põem-se, reconhecem-se e ficam perto do volume da guitarra");
    }
}
