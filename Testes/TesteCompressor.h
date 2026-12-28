#pragma once

// O compressor (v1.08): a limpeza nas cordas graves, o volume ao ligar e o que as notas ganham em duração.

namespace testeCompressor
{
    struct Botoes { float sustain = 5.0f, level = 5.0f, ataque = 5.0f, libertacao = 150.0f, mistura = 1.0f, filtro = 20.0f; };

    inline std::vector<float> passa (std::vector<float> x, double sr, const Botoes& b, float* reducao = nullptr)
    {
        fx::Compressor c;
        c.prepare (sr);
        // (os botões e a rampa do ligar assentam antes, em silêncio)
        std::vector<float> nada ((size_t) (sr * 0.2), 0.0f);
        c.process (nada.data(), (int) nada.size(), true, b.sustain, b.level, b.ataque, b.libertacao, b.mistura, b.filtro);
        float menor = 0.0f;
        for (size_t i = 0; i < x.size(); i += 128)
        {
            c.process (x.data() + i, (int) juce::jmin ((size_t) 128, x.size() - i), true, b.sustain, b.level, b.ataque, b.libertacao, b.mistura, b.filtro);
            menor = juce::jmin (menor, c.getGainReductionDb());
        }
        if (reducao != nullptr)
            *reducao = menor;
        return x;
    }

    // A distorção (dB, harmónicos 2 a 12 contra a nota) de um seno já com o compressor assente.
    inline double distorcao (double hz, float nivelDb, double sr, const Botoes& b)
    {
        const int n = (int) (sr * 2.0);
        std::vector<float> x ((size_t) n);
        const float a = juce::Decibels::decibelsToGain (nivelDb);
        for (int i = 0; i < n; ++i)
            x[(size_t) i] = a * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr);
        x = passa (x, sr, b);
        auto potencia = [&] (double f)
        {
            double re = 0.0, im = 0.0;
            const int de = n / 2, total = n - de;
            for (int i = 0; i < total; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / total);
                re += w * x[(size_t) (de + i)] * std::cos (juce::MathConstants<double>::twoPi * f * i / sr);
                im += w * x[(size_t) (de + i)] * std::sin (juce::MathConstants<double>::twoPi * f * i / sr);
            }
            return re * re + im * im;
        };
        double h = 0.0;
        for (int k = 2; k <= 12; ++k)
            h += potencia (hz * k);
        return 10.0 * std::log10 (h / potencia (hz) + 1.0e-15);
    }

    inline void medidas (const juce::StringArray& gravacoes)
    {
        const double sr = 48000.0;
        for (const float s : { 3.0f, 5.0f, 8.0f, 10.0f })
        {
            std::printf ("Distorção, Sustain %2.0f:", s);
            for (const double hz : { 61.7, 82.4, 110.0, 196.0, 440.0 })
                std::printf ("  %.0f Hz %5.1f / %5.1f dB", hz, distorcao (hz, -15.0f, sr, { s }), distorcao (hz, -15.0f, sr, { s, 5.0f, 5.0f, 40.0f }));
            std::printf ("   (libertação 150 / 40 ms)\n");
        }
        std::vector<std::pair<juce::String, std::vector<float>>> sons { { "sintética", volumenam::guitarra (sr) } };
        for (const auto& g : gravacoes)
        {
            juce::AudioFormatManager m;
            m.registerBasicFormats();
            if (std::unique_ptr<juce::AudioFormatReader> r { m.createReaderFor (juce::File (g)) })
            {
                juce::AudioBuffer<float> b (1, (int) juce::jmin ((juce::int64) (r->sampleRate * 20.0), r->lengthInSamples));
                r->read (&b, 0, b.getNumSamples(), 0, true, false);
                sons.push_back ({ juce::File (g).getFileName(), { b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples() } });
            }
        }
        for (const auto& [nome, som] : sons)
            for (const float nivel : { -35.0f, -29.0f, -23.0f, -17.0f })
            {
                auto x = som;
                const float g = juce::Decibels::decibelsToGain (nivel - (float) volumenam::mede (x, sr, false));
                for (auto& v : x)
                    v *= g;
                std::printf ("Ligar muda o volume, %-12s a %.0f dB:", nome.toRawUTF8(), nivel);
                for (const float s : { 0.0f, 2.0f, 5.0f, 8.0f, 10.0f })
                {
                    float red = 0.0f;
                    const auto y = passa (x, sr, { s }, &red);
                    std::printf ("  S%.0f %+5.1f (red. %.0f)", s, volumenam::mede (y, sr, false) - volumenam::mede (x, sr, false), red);
                }
                std::printf ("\n");
            }
    }

    inline void testes()
    {
        const double sr = 48000.0;
        // 1. As cordas graves ficam limpas, mesmo com a libertação rápida.
        double pior = -200.0;
        for (const float s : { 5.0f, 10.0f })
            for (const double hz : { 61.7, 82.4, 110.0, 440.0 })
                for (const float lib : { 40.0f, 150.0f })
                    pior = juce::jmax (pior, distorcao (hz, -15.0f, sr, { s, 5.0f, 5.0f, lib }));
        std::printf ("      Compressor: distorção no pior caso %.0f dB\n", pior);
        verifica (pior < -90.0, "compressor: não distorce as cordas graves (o detetor segura o pico)");

        // 2. Rodar o Sustain não baixa o som: com a guitarra normal fica a menos de 3 dB do som sem o pedal (antes, até
        // -14 dB). A compensação está a meio entre a guitarra sintética (um pouco alta) e três DI (um pouco baixas).
        const auto guitarra = [&]
        {
            auto x = volumenam::guitarra (sr);
            const float g = juce::Decibels::decibelsToGain (-25.0f - (float) volumenam::mede (x, sr, false));
            for (auto& v : x)
                v *= g;
            return x;
        }();
        const double sem = volumenam::mede (guitarra, sr, false);
        double maior = 0.0;
        juce::String conta;
        for (int s = 0; s <= 10; ++s)
        {
            const double d = volumenam::mede (passa (guitarra, sr, { (float) s }), sr, false) - sem;
            maior = juce::jmax (maior, std::abs (d));
            conta << juce::String (d, 1) << " ";
        }
        std::printf ("      Compressor: ligar muda o volume, Sustain 0 a 10: %sdB\n", conta.toRawUTF8());
        verifica (maior < 3.0, "compressor: em todo o Sustain, ligar o pedal deixa o som ao mesmo volume");

        // 3. Um patch de antes (sem a marca) soa ao mesmo volume que soava, e um de agora não se mexe.
        double piorAntes = 0.0;
        for (const float s : { 2.0f, 5.0f, 8.0f, 10.0f })
        {
            BactoneProcessor p;
            liga (p, "comp_sustain", s);
            liga (p, "comp_level", 6.0f);
            auto t = p.params.copyState();
            t.removeProperty (BactoneProcessor::marcaComp108, nullptr);
            juce::MemoryBlock b;
            if (auto xml = t.createXml())
                juce::AudioProcessor::copyXmlToBinary (*xml, b);
            BactoneProcessor q;
            q.setStateInformation (b.getData(), (int) b.getSize());
            const float nivel = q.params.getRawParameterValue ("comp_level")->load();
            const double antes = fx::Compressor::compensacaoDeAntesDb (s) + (6.0 - 5.0) * fx::Compressor::dbPorNivel;
            const double agora = fx::Compressor::compensacaoDb (s) + (nivel - 5.0) * fx::Compressor::dbPorNivel;
            piorAntes = juce::jmax (piorAntes, std::abs (antes - agora));
            juce::MemoryBlock outra;   // outra volta: já vai com a marca
            q.getStateInformation (outra);
            BactoneProcessor r;
            r.setStateInformation (outra.getData(), (int) outra.getSize());
            piorAntes = juce::jmax (piorAntes, (double) std::abs (r.params.getRawParameterValue ("comp_level")->load() - nivel) * 10.0);
        }
        std::printf ("      Compressor: patches de antes, volume a %.2f dB do que era\n", piorAntes);
        verifica (piorAntes < 0.1, "compressor: um patch de antes fica com o mesmo volume, e só se acerta uma vez");

        // 4. Igualar volume: com uma guitarra forte, acerta o Nível.
        {
            BactoneProcessor p;
            const int bloco = 128;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            liga (p, "comp_on", 1.0f);
            liga (p, "gate_on", 0.0f);
            liga (p, "comp_sustain", 7.0f);
            auto toca = [&]
            {
                juce::AudioBuffer<float> b (2, bloco);
                juce::MidiBuffer midi;
                for (size_t i = 0; i + (size_t) bloco <= guitarra.size(); i += (size_t) bloco)
                {
                    for (int k = 0; k < bloco; ++k)
                        b.setSample (0, k, juce::jlimit (-1.0f, 1.0f, guitarra[i + (size_t) k] * 2.5f));
                    b.clear (1, 0, bloco);
                    p.processBlock (b, midi);
                }
            };
            p.igualarComp.pede();
            for (int k = 0; k < 12 && p.igualarComp.estado.load() < 2; ++k)
                toca();
            const float db = p.igualarComp.db.load();
            p.applyPendingNow();
            const float nivel = p.params.getRawParameterValue ("comp_level")->load();
            p.igualarComp.pede();
            for (int k = 0; k < 12 && p.igualarComp.estado.load() < 2; ++k)
                toca();
            const float depois = p.igualarComp.db.load();
            std::printf ("      Compressor: Igualar volume com uma guitarra forte: %+.1f dB, Nível a %.1f, depois %+.1f dB\n", db, nivel, depois);
            verifica (db < -2.0f && std::abs (depois) < 0.5f, "compressor: o Igualar volume acerta o Nível");
        }

        // 5. Na gaveta: os oito botões (o Filtro, desde a v1.12 a Razão e desde a v1.18 o Tom), o Igualar volume e a redução.
        {
            BactoneProcessor p;
            auto editor = abreEditor (p);
            editor->setSize (1400, 820);
            auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            const auto nomes = stage::PedalDesenhado::paramsNaCara ("COMPRESSOR");
            palco->abrePropriedades ("COMPRESSOR");
            palco->refresh ({}, {}, {}, {});
            verifica (nomes.contains ("comp_filtro") && nomes.contains ("comp_ratio") && nomes.contains ("comp_tom") && nomes.size() == 8 && palco->getPropriedades() == "COMPRESSOR",
                      "compressor: o Filtro (graves) está na gaveta com os outros botões");
        }
    }
}
