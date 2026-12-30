#pragma once

// (v1.24) O EQ gráfico exato: cada fader dá o que marca, os sons guardados não mudam, e os sons prontos ficam ao volume da guitarra.
static void testaGeqExato (double sr, int bloco)
{
    using G = fx::GraphicEq;
    // A resposta medida no som (a do impulso, numa frequência).
    auto medida = [] (double taxa, int modo, const G::Gains& g, bool exato, double hz)
    {
        G eq;
        eq.prepare (taxa);
        std::vector<float> aquece (4096, 0.0f), x ((size_t) 32768, 0.0f);
        for (int k = 0; k < 8; ++k)
            eq.process (aquece.data(), (int) aquece.size(), true, modo, g, 0.0f, exato);
        x[0] = 1.0f;
        eq.process (x.data(), (int) x.size(), true, modo, g, 0.0f, exato);
        std::complex<double> soma {};
        for (size_t i = 0; i < x.size(); ++i)
            soma += (double) x[i] * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * (double) i / taxa);
        return 20.0 * std::log10 (std::abs (soma) + 1.0e-12);
    };
    juce::Random acaso (3);
    double pior = 0.0, piorAntes = 0.0, seis = 0.0, seisAntes = 0.0;
    for (double taxa : { 44100.0, 48000.0, 96000.0 })
        for (int modo : { 1, 2 })
            for (int vez = 0; vez < 6; ++vez)
            {
                G::Gains g {};
                const float max = G::maxDb (modo);
                for (int b = 0; b < G::bandCount (modo); ++b)
                    g[(size_t) b] = vez == 0 ? 6.0f : vez == 1 ? -max : vez == 2 ? (b % 2 == 0 ? max : -max) : (acaso.nextFloat() * 2.0f - 1.0f) * max;
                for (int b = 0; b < G::bandCount (modo); ++b)
                {
                    const double e = std::abs (medida (taxa, modo, g, true, G::frequency (modo, b)) - g[(size_t) b]);
                    const double a = std::abs (medida (taxa, modo, g, false, G::frequency (modo, b)) - g[(size_t) b]);
                    pior = juce::jmax (pior, e);
                    piorAntes = juce::jmax (piorAntes, a);
                    if (vez == 0 && modo == 1 && taxa == 48000.0) { seis = juce::jmax (seis, e); seisAntes = juce::jmax (seisAntes, a); }
                }
            }
    std::printf ("      EQ gráfico: dez faders a +6 dB desviam-se %.2f dB (sem o Exato, %.1f); em 36 desenhos, no pior fader %.2f dB (sem o Exato, %.1f)\n", seis, seisAntes, pior, piorAntes);
    verifica (seis < 0.1 && pior < 0.15 && seisAntes > 3.0, "EQ gráfico (v1.24): com o Exato, cada fader dá o que marca, medido no som, a 44,1, 48 e 96 kHz");

    // Quem já tem um som feito fica como estava; quem tem tudo a zero apanha o Exato, sem mudar nada.
    {
        BactoneProcessor novo, feito;
        const bool deOrigem = novo.params.getRawParameterValue ("geq_exato")->load() < 0.5f;
        novo.poeGeqExatoSePlano();
        auto* f = feito.params.getParameter ("geq7_800");
        f->setValueNotifyingHost (f->convertTo0to1 (4.0f));
        feito.poeGeqExatoSePlano();
        verifica (deOrigem && novo.params.getRawParameterValue ("geq_exato")->load() > 0.5f && feito.params.getRawParameterValue ("geq_exato")->load() < 0.5f,
                  "EQ gráfico (v1.24): o Exato entra em quem começa do zero e não mexe nos sons já feitos");
    }
    // Os sons prontos.
    {
        BactoneProcessor p;
        p.prepareToPlay (sr, bloco);
        const auto frase = sintetica::frase (sr);
        const double v0 = sintetica::volumeK (frase, 0, sr);
        bool ok = true;
        juce::String linha;
        for (int i = (int) BactoneProcessor::sonsGeq().size() - 1; i >= 0; --i)
        {
            p.aplicaSomGeq (i);
            ok = ok && p.somGeqAgora() == i && p.eqModo() == 1;
            G eq;
            eq.prepare (sr);
            juce::AudioBuffer<float> y (frase);
            eq.process (y.getWritePointer (0), y.getNumSamples(), true, 1, p.getGeqFaders(), p.params.getRawParameterValue ("geq_level")->load(), true);
            const double v = sintetica::volumeK (y, 0, sr) - v0;
            const bool solo = i == 1;
            ok = ok && (solo ? v > 1.0 && v < 4.5 : std::abs (v) < 1.5);
            linha << BactoneProcessor::sonsGeq()[(size_t) i].nome << " " << juce::String (v, 1) << "  ";
        }
        std::printf ("      Sons do EQ gráfico, volume (dB): %s\n", linha.toRawUTF8());
        verifica (ok, "EQ gráfico (v1.24): os sete sons prontos põem-se, reconhecem-se e ficam ao volume da guitarra (o Solo sobe)");
    }
}
