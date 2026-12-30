#pragma once

// (v1.26) O Volume estável do Auto-wah: o mesmo volume com um riff abafado, um acorde e notas agudas, sem parar o filtro.
static void testaWahEstavel (double sr, int bloco)
{
    const double doisPi = juce::MathConstants<double>::twoPi;
    auto toca = [&] (std::vector<double> hz, double cada, double morre)   // as notas todas ao mesmo tempo, repetidas de 'cada' em 'cada' segundos
    {
        juce::AudioBuffer<float> x (1, (int) (5.0 * sr));
        x.clear();
        for (int i = 0; i < x.getNumSamples(); ++i)
        {
            const double t = i / sr, d = std::fmod (t, cada);
            double y = 0.0;
            for (double f : hz)
                for (int h = 1; h <= 6; ++h)
                    y += 0.25 / (h * std::sqrt ((double) hz.size())) * std::exp (-d * morre * (1.0 + 0.2 * h)) * juce::jmin (1.0, d * 500.0) * std::sin (doisPi * f * h * t + h);
            x.setSample (0, i, (float) y);
        }
        return x;
    };
    const juce::AudioBuffer<float> casos[] { toca ({ 82.4, 123.5 }, 0.19, 22.0), toca ({ 110.0, 164.8, 220.0, 277.2, 329.6 }, 2.4, 0.8), toca ({ 587.3 }, 0.8, 1.5) };
    auto corre = [&] (const juce::AudioBuffer<float>& x, const std::vector<std::pair<const char*, float>>& valores, bool estavel, float volume)
    {
        auto v = [&] (const char* id) { for (const auto& [i, k] : valores) if (juce::String (i) == id) return k; return 0.0f; };
        fx::AutoWah w;
        w.prepare (sr);
        fx::AutoWah::Ajustes a;
        a.tipo = (int) v ("awah_type");
        a.desce = v ("awah_dir") > 0.5f;
        a.sensibilidade = v ("awah_sens");
        a.baseHz = v ("awah_freq");
        a.alcance = v ("awah_range");
        a.q = v ("awah_q");
        a.cor = v ("awah_cor") * 0.01f;
        a.mistura = v ("awah_mix") * 0.01f;
        a.ataqueMs = v ("awah_attack");
        a.libertacaoMs = v ("awah_release");
        a.nivel = volume;
        a.estavel = estavel;
        juce::AudioBuffer<float> y (x);
        for (int i = 0; i < y.getNumSamples(); i += bloco)
            w.process (y.getWritePointer (0, i), juce::jmin (bloco, y.getNumSamples() - i), true, a);
        // (o primeiro segundo é o de ele ouvir)
        juce::AudioBuffer<float> fim (1, y.getNumSamples() - (int) sr), antes (1, fim.getNumSamples());
        fim.copyFrom (0, 0, y, 0, (int) sr, fim.getNumSamples());
        antes.copyFrom (0, 0, x, 0, (int) sr, fim.getNumSamples());
        return sintetica::volumeK (fim, 0, sr) - sintetica::volumeK (antes, 0, sr);
    };
    double pior = 0.0, piorSem = 0.0, sobe = 0.0;
    for (const auto& s : BactoneProcessor::sonsWah())
        for (const auto& x : casos)
        {
            const double com = corre (x, s.valores, true, 5.0f);
            pior = juce::jmax (pior, std::abs (com));
            piorSem = juce::jmax (piorSem, std::abs (corre (x, s.valores, false, 5.0f)));
            sobe = juce::jmax (sobe, std::abs (corre (x, s.valores, true, 6.0f) - com - 2.4));
        }
    std::printf ("      Auto-wah, volume contra o som direto (seis sons, três maneiras de tocar): pior %.1f dB (sem o Volume estável %.1f); o botão do Volume erra %.2f dB\n", pior, piorSem, sobe);
    verifica (pior < 1.6 && piorSem > 4.0 && sobe < 0.3, "auto-wah (v1.26): com o Volume estável soa ao volume da guitarra, toque-se como se tocar, e o Volume continua a mandar");
}
