#pragma once

// v1.03: o volume igual entre amps. Cada modelo mede-se com uma guitarra (Source/VolumeNam.h) em vez de se fiar na
// loudness do ficheiro, as IR acertam-se da mesma maneira, e as medidas ficam guardadas. Inclui-se depois do
// TesteConcerto.h.

static void testaVolumes (double sr, int bloco)
{
    std::printf ("\n--- v1.03: volume igual entre amps ---\n");
    const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteVolumes");
    pasta.deleteRecursively();
    pasta.createDirectory();
    juce::String erro;
    const juce::File a2 (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam"), wavenet (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet.nam");

    // Dois amps com a mesma loudness escrita no ficheiro, mas um 30 dB mais alto do que o outro; e os exemplos do NAM,
    // que distorcem. O volume de cada um com a guitarra dos testes, tocada ao nível de uma DI com o Drive de origem.
    const auto baixo = criaModeloNam (pasta.getChildFile ("Baixo.nam"), "Baixo", "amp_cab", {}, 0.1);
    const auto alto = criaModeloNam (pasta.getChildFile ("Alto.nam"), "Alto", "amp_cab", {}, 3.2);
    auto volume = [&] (NamModel& m)
    {
        const auto frase = sintetica::frase (48000.0);
        std::vector<float> x (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());
        for (auto& v : x)
            v *= 0.62f;
        for (size_t i = 0; i < x.size(); i += (size_t) bloco)
            m.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i));
        return volumenam::mede (x, 48000.0);
    };
    std::vector<double> volumes;
    bool carregaram = true;
    for (const auto& f : { baixo, alto, a2, wavenet })
    {
        auto m = NamModel::load (f, 48000.0, bloco, erro);
        carregaram = carregaram && m != nullptr;
        if (m == nullptr)
            continue;
        volumes.push_back (volume (*m));
        std::printf ("      %s: %.1f dB (ganho %.1f dB)\n", f.getFileName().toRawUTF8(), volumes.back(),
                     juce::Decibels::gainToDecibels ((double) m->getOutputNormalisation(), -200.0));
    }
    const auto [menor, maior] = std::minmax_element (volumes.begin(), volumes.end());
    verifica (carregaram && std::abs (volumes[0] - volumes[1]) < 0.05 && *maior - *menor < 3.0,
              "volumes (v1.03): amps com volumes muito diferentes nos ficheiros soam ao mesmo volume com uma guitarra");

    // A captura de um pedal fica como era (a loudness do ficheiro: -18 dB, ganho 1).
    {
        auto pedal = NamModel::load (alto, 48000.0, bloco, erro, 1, false, 1, false);
        verifica (pedal != nullptr && std::abs (pedal->getOutputNormalisation() - 1.0f) < 1.0e-4f, "volumes (v1.03): a captura de um pedal não muda de volume");
    }

    // As IR: uma escura, uma brilhante e uma gravada muito baixo; com um amp, todas ao volume de um que já traz a coluna.
    {
        auto comIr = [&] (int qual)
        {
            juce::AudioBuffer<float> ir (1, 2048);
            juce::Random sorte (7);
            for (int i = 0; i < ir.getNumSamples(); ++i)
                ir.setSample (0, i, (i == 0 ? 1.0f : 0.0f) + 0.1f * (sorte.nextFloat() - 0.5f) * std::exp (-(float) i / 200.0f));
            using C = juce::dsp::IIR::Coefficients<float>;
            juce::dsp::IIR::Filter<float> f;
            f.coefficients = qual == 0 ? C::makeLowPass (sr, 1500.0f) : C::makeHighPass (sr, 900.0f);
            for (int i = 0; i < ir.getNumSamples(); ++i)
                ir.setSample (0, i, f.processSample (ir.getSample (0, i)) * (qual == 2 ? 0.003f : 0.5f));
            const auto ficheiro = pasta.getChildFile ("ir" + juce::String (qual) + ".wav");
            gravaWav (ficheiro, ir, sr);
            BactoneProcessor p;
            criaModeloNam (pasta.getChildFile ("Amp.nam"), "Amp", qual < 0 ? "amp_cab" : "amp", {}, 1.0);
            p.loadNamModel (0, pasta.getChildFile ("Amp.nam"), erro);
            if (qual >= 0)
                p.loadImpulseResponse (0, ficheiro);
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> silencio (1, bloco);
            silencio.clear();
            for (int i = 0; i < 40; ++i)   // a Convolution prepara a IR noutra thread
            {
                processaDI (p, silencio, bloco);
                juce::Thread::sleep (5);
            }
            auto frase = sintetica::frase (sr);
            for (int i = 0; i < frase.getNumSamples(); ++i)
                frase.setSample (0, i, 0.12f * std::tanh (8.0f * frase.getSample (0, i)));
            const auto y = processaDI (p, frase, bloco);
            return volumenam::mede (std::vector<float> (y.getReadPointer (0), y.getReadPointer (0) + y.getNumSamples()), sr, qual < 0);
        };
        const double coluna = comIr (-1), escura = comIr (0), brilhante = comIr (1), fraca = comIr (2);
        std::printf ("      Colunas: incluída %.1f dB, IR escura %.1f, brilhante %.1f, gravada baixo %.1f\n", coluna, escura, brilhante, fraca);
        verifica (std::abs (escura - coluna) < 1.5 && std::abs (brilhante - coluna) < 1.5 && std::abs (fraca - brilhante) < 0.2,
                  "volumes (v1.03): um amp com qualquer IR soa tão alto como um que já traz a coluna");
    }

    // As medidas guardadas: a 2.ª carga usa-as (muito mais depressa e com o mesmo ganho), também noutro arranque e com
    // o ficheiro noutro sítio; linhas estragadas não contam; um modelo com outro conteúdo mede-se outra vez.
    {
        const auto medidas = pasta.getChildFile ("Medidas.txt");
        auto carrega = [&] (const juce::File& f)
        {
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            auto m = NamModel::load (f, 48000.0, bloco, erro, 0);
            return std::make_tuple (juce::Time::getMillisecondCounterHiRes() - t0, m != nullptr ? m->getOutputNormalisation() : 0.0f,
                                    m != nullptr ? m->getDistorcao() : -1.0);
        };
        NamModel::guardaMedidasEm (medidas, true);
        const auto [ms1, g1, d1] = carrega (a2);
        medidas.appendText ("lixo\nabc 1 2\n0123456789abcdef-10-f nan 9\n");
        NamModel::guardaMedidasEm (medidas, true);
        const auto copia = pasta.getChildFile ("Outro nome.nam");
        a2.copyFileTo (copia);
        const auto [ms2, g2, d2] = carrega (copia);
        const auto [ms3, g3, d3] = carrega (baixo);
        const auto [ms4, g4, d4] = carrega (alto);
        const int linhas = juce::StringArray::fromLines (medidas.loadFileAsString().trim()).size();
        medidas.replaceWithText ("tonedraw-medidas-0\nx 1 1\n");
        NamModel::guardaMedidasEm (medidas, true);
        const bool deitouFora = ! medidas.existsAsFile();
        NamModel::guardaMedidasEm ({}, true);
        std::printf ("      Medidas: 1.ª carga %.0f ms, 2.ª %.0f ms; ganhos %.4f e %.4f; %d linhas\n", ms1, ms2, (double) g1, (double) g2, linhas);
        verifica (std::abs (g1 / g2 - 1.0f) < 1.0e-3f && std::abs (d1 - d2) < 1.0e-4 && ms2 < 0.7 * ms1 && std::abs (g3 / g4 - 32.0f) < 0.1f && linhas == 7 && deitouFora,
                  "volumes (v1.03): cada modelo só se mede uma vez, e as medidas ficam para o arranque seguinte");
        juce::ignoreUnused (ms3, ms4, d3, d4);
    }
    pasta.deleteRecursively();
}
