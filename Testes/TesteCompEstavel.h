#pragma once

// (v1.26) O Volume estável do Compressor: o mesmo volume com a guitarra baixa e alta, com pouco e muito Sustain, em todos os modos.
static void testaCompEstavel (double sr, int bloco)
{
    const double doisPi = juce::MathConstants<double>::twoPi;
    auto corre = [&] (float ganho, std::initializer_list<std::pair<const char*, float>> ajustes)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);
        for (const auto& [id, v] : ajustes)
            liga (p, id, v);
        p.prepareToPlay (sr, bloco);
        const int n = (int) (12.0 * sr) / bloco * bloco;
        juce::AudioBuffer<float> fim (1, n - (int) (6.0 * sr)), buf (2, bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < n; pos += bloco)
        {
            buf.clear();
            for (int i = 0; i < bloco; ++i)
            {
                const double t = (pos + i) / sr, d = std::fmod (t, 0.75);
                double y = 0.0;
                for (int h = 1; h <= 5; ++h)
                    y += 0.3 / h * std::exp (-2.0 * d) * juce::jmin (1.0, d * 500.0) * std::sin (doisPi * 146.8 * h * t + h);
                buf.setSample (0, i, ganho * (float) y);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < bloco; ++i)
                if (const int k = pos + i - (n - fim.getNumSamples()); k >= 0)
                    fim.setSample (0, k, buf.getSample (0, i));
        }
        return sintetica::volumeK (fim, 0, sr);
    };
    double pior = 0.0, piorSem = 0.0;
    for (const float ganho : { 0.12f, 0.7f })
    {
        const double seco = corre (ganho, {});
        for (const float modo : { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f })
            for (const float sustain : { 2.0f, 9.0f })
            {
                piorSem = juce::jmax (piorSem, std::abs (corre (ganho, { { "comp_on", 1.0f }, { "comp_modo", modo }, { "comp_sustain", sustain } }) - seco));
                pior = juce::jmax (pior, std::abs (corre (ganho, { { "comp_on", 1.0f }, { "comp_modo", modo }, { "comp_sustain", sustain }, { "comp_estavel", 1.0f } }) - seco));
            }
    }
    const double nivel = corre (0.3f, { { "comp_on", 1.0f }, { "comp_estavel", 1.0f }, { "comp_level", 3.0f } }) - corre (0.3f, { { "comp_on", 1.0f }, { "comp_estavel", 1.0f } });
    std::printf ("      Compressor, volume contra a guitarra (5 modos, Sustain 2 e 9, baixa e alta): pior %.1f dB; sem o Volume estável %.1f; o Nível a 3 %+.1f dB\n", pior, piorSem, nivel);
    verifica (pior < 1.0 && piorSem > 3.0 && std::abs (nivel + 6.0) < 0.4, "compressor (v1.26): com o Volume estável fica ao volume da guitarra em todos os modos, e o Nível continua a contar");
}
