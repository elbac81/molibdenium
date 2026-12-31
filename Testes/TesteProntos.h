#pragma once

// (v1.27) Os sons prontos do Phaser, Univibe, Chorus, Tremolo e Reverb: põem-se, reconhecem-se, soam ao volume da guitarra, e o Volume estável
// ouve os dois lados do estéreo.
static void testaProntos (double sr, int bloco)
{
    std::vector<float> x ((size_t) (8.0 * sr));
    const double dp = juce::MathConstants<double>::twoPi;
    for (int nota = 0; nota < 16; ++nota)
    {
        const double inicio = 0.5 * nota, hz = 110.0 * std::exp2 (std::array<double, 4> { 0.0, 7.0, 12.0, 16.0 }[(size_t) (nota % 4)] / 12.0);
        for (size_t i = (size_t) (inicio * sr); i < juce::jmin (x.size(), (size_t) ((inicio + 1.2) * sr)); ++i)
        {
            const double t = (double) i / sr - inicio;
            for (int h = 1; h <= 10; ++h)
                x[i] += (float) (0.09 / h * std::sin (dp * hz * h * t) * std::exp (-t * (1.5 + 0.5 * h)) * juce::jmin (1.0, t * 400.0));
        }
    }
    auto corre = [&] (const juce::String& pedal, int som, std::function<void (BactoneProcessor&)> mexe = {})
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);
        if (pedal.isNotEmpty())
        {
            p.aplicaSomDoPedal (pedal, som);
            liga (p, BactoneProcessor::pedalOnParam (pedal), 1.0f);
        }
        if (mexe)
            mexe (p);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> tudo (2, (int) x.size() / bloco * bloco), buf (2, bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < tudo.getNumSamples(); pos += bloco)
        {
            buf.clear();
            buf.copyFrom (0, 0, x.data() + pos, bloco);
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                tudo.copyFrom (c, pos, buf, c, 0, bloco);
        }
        return tudo;
    };
    // (a energia dos dois lados)
    auto volume = [&] (const juce::AudioBuffer<float>& y)
    {
        double e = 0.0;
        for (int c = 0; c < 2; ++c)
            e += std::pow (10.0, 0.1 * sintetica::volumeK (y, c, sr));
        return 10.0 * std::log10 (0.5 * e);
    };
    const double base = volume (corre ({}, 0));
    bool certos = true, limpos = true;
    double pior = 0.0;
    juce::String linha;
    for (const juce::String pedal : { "PHASER", "UNIVIBE", "CHORUS", "TREMOLO", "REVERB", "OCTAVER" })
        for (int i = 0; i < (int) BactoneProcessor::sonsDoPedal (pedal).size(); ++i)
        {
            BactoneProcessor p;
            certos = certos && (pedal == "REVERB" || pedal == "OCTAVER" || p.somDoPedalAgora (pedal) == -1) && p.pedalDeOrigem (pedal);
            p.aplicaSomDoPedal (pedal, i);
            certos = certos && p.somDoPedalAgora (pedal) == i && (! p.pedalDeOrigem (pedal) || (pedal == "OCTAVER" && i == 0));   // (o primeiro do Octaver é o de origem)
            const auto y = corre (pedal, i);
            const double v = volume (y) - base;
            limpos = limpos && std::isfinite (v) && y.getMagnitude (0, y.getNumSamples()) < 1.0f;
            pior = juce::jmax (pior, std::abs (v));
            if (std::abs (v) > 1.5)
                linha << BactoneProcessor::sonsDoPedal (pedal)[(size_t) i].nome << " " << juce::String (v, 1) << "  ";
        }
    std::printf ("      Sons prontos dos seis pedais: o que mais foge ao volume da guitarra %.1f dB (%s)\n", pior, linha.toRawUTF8());
    verifica (certos, "sons prontos (v1.27): os do Phaser, Univibe, Chorus, Tremolo, Reverb e Octaver põem-se e reconhecem-se");
    verifica (limpos && pior < 4.0, "sons prontos (v1.27): ficam todos perto do volume da guitarra");
    {
        // O pior caso do Phaser: a Ressonância toda, aberto.
        auto poe = [] (bool estavel) { return [estavel] (BactoneProcessor& p) { liga (p, "phaser_fb", 100.0f); liga (p, "phaser_largura", 100.0f); liga (p, "phaser_rate", 1.0f); liga (p, "phaser_estavel", estavel ? 1.0f : 0.0f); }; };
        const double sem = volume (corre ("PHASER", 3, poe (false))) - base, com = volume (corre ("PHASER", 3, poe (true))) - base;
        std::printf ("      Phaser com a Ressonância toda: %+.1f dB sem o Volume estável, %+.1f com ele\n", sem, com);
        verifica (std::abs (com) < 1.0 && std::abs (com) <= std::abs (sem) + 0.1, "phaser (v1.27): o Volume estável conta os dois lados do estéreo");
    }
}
