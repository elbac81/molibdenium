#pragma once

// (v1.25) O Arpeggiator: corrigir depressa a primeira leitura, o baixo certo, nada de acordes inventados num bend, e os sons prontos.
static void testaArp (double sr, int bloco)
{
    using A = arp::Arpeggiator;
    const double doisPi = juce::MathConstants<double>::twoPi;
    auto corda = [&] (std::vector<float>& x, double inicio, double hz, double forca)
    {
        for (size_t i = (size_t) (inicio * sr); i < x.size(); ++i)
        {
            const double t = (double) i / sr - inicio;
            for (int h = 1; h <= 7; ++h)
                x[i] += (float) (forca / h * juce::jmin (1.0, t * 400.0) * std::exp (-t * (0.6 + 0.35 * h)) * std::sin (doisPi * hz * h * t + 0.9 * h));
        }
    };
    auto midi = [] (int n) { return 440.0 * std::exp2 ((n - 69) / 12.0); };
    // O que o arpejador diz que soa, ao longo do tempo (o andamento já conhecido).
    auto ouve = [&] (const std::vector<float>& x, const std::function<void (double, const A::Status&)>& ve)
    {
        A a;
        a.prepare (sr, 64);
        a.poeBpm (100.0);
        A::Settings s;
        s.enabled = true;
        s.comoTocado = true;
        std::vector<float> y (64);
        for (size_t i = 0; i + 64 <= x.size(); i += 64)
        {
            juce::MidiBuffer m;
            std::fill (y.begin(), y.end(), 0.0f);
            a.process (x.data() + i, y.data(), 64, m, s);
            ve ((double) i / sr, a.getStatus());
        }
    };

    // 1. Um Sol rasgado de baixo para cima, devagar: as cordas graves chegam no fim e a primeira leitura não as tem.
    {
        std::vector<float> x ((size_t) (2.0 * sr), 0.0f);
        const int notas[] { 67, 62, 59, 55, 47, 43 };
        for (int k = 0; k < 6; ++k)
            corda (x, 0.1 + 0.035 * k, midi (notas[k]), 0.12);
        double certo = -1.0;
        juce::String nome;
        ouve (x, [&] (double t, const A::Status& st)
        {
            const bool ok = st.chord.getName() == "G" && st.chord.bassNote == 43;
            certo = ! ok ? -1.0 : certo < 0.0 ? t - 0.1 : certo;
            nome = st.chord.getName() + " " + arp::noteName (st.chord.bassNote, true);
        });
        std::printf ("      Arpeggiator: um Sol rasgado ao contrário fica certo %.0f ms depois (acaba em %s)\n", 1000.0 * certo, nome.toRawUTF8());
        verifica (certo > 0.0 && certo < 0.6, "arpeggiator (v1.25): corrige depressa o acorde e o baixo depois de um rasgado lento");
    }
    // A FFT da casa contra a do JUCE, e a ida e volta.
    {
        FftRapida nossa (12);
        juce::dsp::FFT deles (12);
        std::vector<float> a (8192, 0.0f), b (8192, 0.0f), x (4096);
        juce::Random acaso (3);
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = a[i] = b[i] = acaso.nextFloat() - 0.5f;
        nossa.direta (a.data());
        deles.performRealOnlyForwardTransform (b.data(), true);
        float pior = 0.0f, volta = 0.0f;
        for (size_t i = 0; i < 4098; ++i)
            pior = juce::jmax (pior, std::abs (a[i] - b[i]));
        nossa.inversa (a.data());
        for (size_t i = 0; i < x.size(); ++i)
            volta = juce::jmax (volta, std::abs (a[i] - x[i]));
        std::printf ("      FFT da casa: difere da do JUCE %.1e (picos de ~50), ida e volta %.1e\n", pior, volta);
        verifica (pior < 1.0e-4f && volta < 1.0e-5f, "FFT rápida (v1.25): dá o mesmo que a do JUCE e volta ao mesmo som");
    }
    // As contas vão às fatias na thread de áudio: o resultado não pode depender do tamanho do bloco.
    {
        std::vector<float> x ((size_t) (2.0 * sr), 0.0f);
        for (int n : { 45, 52, 57, 60, 64 })
            corda (x, 0.1, midi (n), 0.12);
        auto notas = [&] (int quantas)
        {
            A a;
            a.prepare (sr, quantas);
            a.poeBpm (100.0);
            A::Settings s;
            s.enabled = true;
            s.comoTocado = true;
            std::vector<float> y ((size_t) quantas);
            juce::String lista;
            for (size_t i = 0; i + (size_t) quantas <= x.size(); i += (size_t) quantas)
            {
                juce::MidiBuffer m;
                a.process (x.data() + i, y.data(), quantas, m, s);
                for (const auto meta : m)
                    if (meta.getMessage().isNoteOn())
                        lista << meta.getMessage().getNoteNumber() << "@" << (juce::int64) i + meta.samplePosition << " ";
            }
            return lista;
        };
        const auto um = notas (64), outro = notas (512), impar = notas (100);
        // (o fim da frase pode cortar uma nota conforme o bloco: comparam-se as que os três têm)
        const int ate = juce::jmin (um.length(), outro.length(), impar.length());
        verifica (ate > 20 && um.substring (0, ate) == outro.substring (0, ate) && um.substring (0, ate) == impar.substring (0, ate),
                  "arpeggiator (v1.25): toca as mesmas notas nos mesmos instantes com blocos de 64, 100 e 512");
    }
    // 2. Uma nota a meio de dois meios-tons (um bend parado) não é um acorde «madd9».
    {
        std::vector<float> x ((size_t) (1.5 * sr), 0.0f);
        corda (x, 0.1, midi (57) * std::exp2 (0.5 / 12.0), 0.3);
        bool inventou = false;
        juce::String nomes;
        ouve (x, [&] (double, const A::Status& st)
        {
            if (st.chord.isValid() && ! nomes.contains (st.chord.getName() + " "))
                nomes << st.chord.getName() << " ";
            inventou = inventou || st.chord.getName().contains ("9");
        });
        std::printf ("      Uma nota a meio de duas: o arpejador vê %s\n", nomes.toRawUTF8());
        verifica (! inventou, "arpeggiator (v1.25): um bend não inventa um acorde com nona");
    }
    // 3. Os sons prontos: põem-se, reconhecem-se e tocam todos ao mesmo volume.
    {
        std::vector<float> x ((size_t) (6.0 * sr), 0.0f);
        for (int n : { 45, 52, 57, 60, 64 })
            corda (x, 0.1, midi (n), 0.12);
        bool ok = true;
        double minimo = 100.0, maximo = -100.0;
        juce::String linha;
        for (int i = 0; i < (int) BactoneProcessor::sonsArp().size(); ++i)
        {
            BactoneProcessor p;
            p.prepareToPlay (sr, bloco);
            ok = ok && p.arpDeOrigem() && p.somArpAgora() == -1;
            p.aplicaSomArp (i);
            ok = ok && p.somArpAgora() == i;
            p.params.getParameter ("arp_tone")->setValueNotifyingHost (0.5f);
            ok = ok && p.somArpAgora() == i;
            auto v = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
            A a;
            a.prepare (sr, 64);
            a.poeBpm (100.0);
            A::Settings s;
            s.enabled = true;
            s.comoTocado = true;
            s.pattern = (A::Pattern) (int) v ("arp_pattern");
            s.stepsPerBeat = std::array<int, 4> { 2, 4, 3, 1 }[(size_t) v ("arp_division")];
            s.oitavas = 1 + (int) v ("arp_oitavas");
            s.wave = (int) v ("arp_wave");
            s.tone = BactoneProcessor::sonsArp()[(size_t) i].valores[4].second;
            s.synthGain = juce::Decibels::decibelsToGain (v ("arp_level"));
            s.gate = v ("arp_gate") * 0.01f;
            s.numPassos = 1 + (int) v ("arp_passos");
            for (int k = 0; k < 16; ++k)
                s.passos[(size_t) k] = (A::Passo) (int) v (("arp_p" + juce::String (k + 1)).toRawUTF8());
            juce::AudioBuffer<float> y (1, (int) x.size());
            y.clear();
            for (int k = 0; k + 64 <= y.getNumSamples(); k += 64)
            {
                juce::MidiBuffer m;
                a.process (x.data() + k, y.getWritePointer (0, k), 64, m, s);
            }
            const double vol = sintetica::volumeK (y, 0, sr);
            minimo = juce::jmin (minimo, vol);
            maximo = juce::jmax (maximo, vol);
            linha << BactoneProcessor::sonsArp()[(size_t) i].nome << " " << juce::String (vol, 1) << "  ";
        }
        std::printf ("      Sons do Arpeggiator, volume (LUFS): %s\n", linha.toRawUTF8());
        verifica (ok && maximo - minimo < 3.0 && minimo > -45.0, "arpeggiator (v1.25): os seis sons prontos põem-se, reconhecem-se e tocam a volumes parecidos");
    }
}
