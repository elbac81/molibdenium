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
            s.poli = p.somDoArpejo();
            s.swing = v ("arp_swing") * 0.01f;
            ok = ok && s.poli >= 0;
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
        verifica (ok && maximo - minimo < 3.0 && minimo > -45.0, "arpeggiator (v1.27): os doze arpejos prontos, com os sons do Synth, põem-se, reconhecem-se e tocam a volumes parecidos");
    }
    // 4. (v1.27) Os 46 sons do Synth: todos soam, a volumes parecidos com o Pluck, iguais com blocos de 64 e de 512, e calam-se ao desligar.
    {
        std::vector<float> x ((size_t) (3.6 * sr), 0.0f);
        for (int n : { 45, 52, 57, 60, 64 })
            corda (x, 0.1, midi (n), 0.12);
        auto toca = [&] (int poli, int b)
        {
            A a;
            a.prepare (sr, b);
            a.poeBpm (100.0);
            A::Settings s;
            s.comoTocado = true;
            s.stepsPerBeat = 4;
            s.poli = poli;
            s.synthGain = 0.3f;
            s.passos[0] = s.passos[8] = A::Passo::acento;
            s.passos[7] = A::Passo::ratchet2;
            juce::AudioBuffer<float> y (2, (int) x.size());
            y.clear();
            for (int k = 0; k + b <= y.getNumSamples(); k += b)
            {
                s.enabled = k < (int) (2.4 * sr) / 512 * 512;
                juce::MidiBuffer m;
                a.process (x.data() + k, y.getWritePointer (0, k), y.getWritePointer (1, k), b, m, s);
            }
            return y;
        };
        const auto pluck = toca (-1, 64);
        const double base = sintetica::volumeK (pluck, 0, sr);
        double pior = 0.0;
        bool iguais = true, calam = true;
        juce::String linha;
        for (int i = 0; i < synth::SintePoli::numSons(); ++i)
        {
            const auto y = toca (i, 64);
            const double v = sintetica::volumeK (y, 0, sr) - base;
            pior = juce::jmax (pior, std::abs (v));
            if (std::abs (v) > 3.0)
                linha << BactoneProcessor::sonsPoliNomes[i] << " " << juce::String (v, 1) << "  ";
            calam = calam && y.getMagnitude (y.getNumSamples() - 2400, 2400) < 0.2f * y.getMagnitude (0, y.getNumSamples());
            if (i % 9 == 0)
            {
                // (o ruído do sopro e do arco sai por outra ordem, por isso não é ao bit)
                const auto z = toca (i, 512);
                for (int k = 0; k < (int) (2.4 * sr); ++k)
                    iguais = iguais && std::abs (y.getSample (0, k) - z.getSample (0, k)) < 0.1f * y.getMagnitude (0, y.getNumSamples());
            }
        }
        std::printf ("      Arpejador com os sons do Synth: o que mais foge ao Pluck %.1f dB (%s), iguais %d, calam-se %d\n", pior, linha.toRawUTF8(), (int) iguais, (int) calam);
        verifica (pior < 5.0 && iguais && calam, "arpeggiator (v1.27): os 46 sons do Synth tocam a tempo, a volumes parecidos, e calam-se ao desligar");
    }
    // 5. (v1.27) No ecrã: o menu do som tem as famílias e os clássicos, e escolher muda o que soa; um som guardado de antes fica no clássico.
    {
        BactoneProcessor p;
        p.prepareToPlay (sr, bloco);
        const bool deOrigem = p.somDoArpejo() == -1;
        auto editor = abreEditor (p);
        auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        palco->abrePropriedades ("ARPEJO");
        auto& painel = palco->getPainelPropriedades();
        const auto menu = painel.menuDoSomArp();
        painel.escolheSomArp (opcao (menu, "Kalimba"));
        const bool kalimba = p.somDoArpejo() == BactoneProcessor::sonsPoliNomes.indexOf ("Kalimba");
        painel.refresh ({}, {});
        const bool semOnda = ! painel.getKnobIds().contains ("arp_wave");
        painel.escolheSomArp (10 + 3);
        painel.refresh ({}, {});
        const bool classico = p.somDoArpejo() == -1 && (int) p.params.getRawParameterValue ("arp_wave")->load() == 3 && painel.getKnobIds().contains ("arp_wave");
        verifica (deOrigem && kalimba && semOnda && classico, "arpeggiator (v1.27): o som escolhe-se num menu por famílias, com os clássicos à parte");
    }
    // 6. (v1.27) «Ao 1.º acorde»: a tempo livre o arpejo ficava calado, à espera de três palhetadas a tempo. Arranca ao primeiro acorde, a
    // 120, encosta-se a cada palhetada e passa ao andamento de quem toca quando ouve três a tempo. Com «3 ataques» fica como era.
    {
        struct Fim { int notas = 0; double primeira = -1.0, bpm = 0.0; };
        auto toca = [&] (const std::vector<double>& rasgados, int ataques, double dura)
        {
            // (cada rasgado abafa o anterior e morre depressa, como na guitarra a marcar o tempo: as cordas não se somam)
            std::vector<float> x ((size_t) (dura * sr), 0.0f);
            for (size_t r = 0; r < rasgados.size(); ++r)
            {
                std::vector<float> y (x.size(), 0.0f);
                for (int k = 0; k < 5; ++k)
                    corda (y, rasgados[r] + 0.004 * k, midi (std::array<int, 5> { 45, 52, 57, 60, 64 }[(size_t) k]), 0.1);
                const size_t fim = r + 1 < rasgados.size() ? (size_t) (rasgados[r + 1] * sr) : x.size();
                for (size_t i = 0; i < x.size(); ++i)
                    if (i < fim && (double) i >= rasgados[r] * sr)
                        x[i] += y[i] * juce::jmin (1.0f, (float) (fim - i) / (float) (0.01 * sr)) * (float) std::exp (-3.0 * ((double) i / sr - rasgados[r]));
            }
            A a;
            a.prepare (sr, 64);
            A::Settings s;
            s.enabled = true;
            s.comoTocado = true;
            s.seguir = true;
            s.attacksNeeded = ataques;
            std::vector<float> y (64);
            Fim f;
            for (size_t i = 0; i + 64 <= x.size(); i += 64)
            {
                juce::MidiBuffer m;
                std::fill (y.begin(), y.end(), 0.0f);
                a.process (x.data() + i, y.data(), 64, m, s);
                for (const auto meta : m)
                    if (meta.getMessage().isNoteOn())
                    {
                        if (f.notas++ == 0)
                            f.primeira = (double) ((int) i + meta.samplePosition) / sr;
                    }
            }
            f.bpm = a.getStatus().bpm;
            return f;
        };
        const auto um = toca ({ 0.2 }, 1, 3.0), umAntigo = toca ({ 0.2 }, 3, 3.0);
        const auto soltos = toca ({ 0.2, 2.6, 5.0, 7.4 }, 1, 9.5), soltosAntigo = toca ({ 0.2, 2.6, 5.0, 7.4 }, 3, 9.5);
        const auto a90 = toca ({ 0.2, 0.2 + 2.0 / 3.0, 0.2 + 4.0 / 3.0, 2.2, 2.2 + 2.0 / 3.0 }, 1, 4.5);
        std::vector<double> juntas;
        for (int k = 0; k < 20; ++k)
            juntas.push_back (0.2 + 0.2 * k);
        const auto depressa = toca (juntas, 1, 4.5);
        std::printf ("      Arpeggiator ao 1.º acorde: um rasgado dá %d notas (a 1.ª %.0f ms depois; com «3 ataques» %d); acordes soltos %d notas a %.0f BPM (com «3 ataques» %d);\n"
                     "      três rasgados a 90 BPM: fica a %.1f; palhetadas de 0,2 em 0,2 s: %d notas\n",
                     um.notas, 1000.0 * (um.primeira - 0.2), umAntigo.notas, soltos.notas, soltos.bpm, soltosAntigo.notas, a90.bpm, depressa.notas);
        verifica (um.notas >= 4 && um.primeira - 0.2 < 0.7 && soltos.notas >= 25 && std::abs (soltos.bpm - 120.0) < 1.0, "arpeggiator (v1.27): ao 1.º acorde, arranca logo e toca a tempo livre");
        verifica (umAntigo.notas == 0 && soltosAntigo.notas == 0, "arpeggiator (v1.27): com «3 ataques» continua a esperar pelas palhetadas a tempo (os sons guardados ficam como eram)");
        verifica (std::abs (a90.bpm - 90.0) < 4.0 && depressa.notas >= 8, "arpeggiator (v1.27): três palhetadas a tempo dão o andamento de quem toca, e a tocar depressa o arpejo não se cala");
        BactoneProcessor p;
        const bool deOrigem = (int) p.params.getRawParameterValue ("arp_attacks")->load() == 7;
        p.params.getParameter ("arp_attacks")->setValueNotifyingHost (p.params.getParameter ("arp_attacks")->convertTo0to1 (1.0f));
        p.aplicaSomArp (0);
        verifica (deOrigem && (int) p.params.getRawParameterValue ("arp_attacks")->load() == 7 && p.somArpAgora() == 0,
                  "arpeggiator (v1.27): de origem e nos arpejos prontos arranca ao 1.º acorde");
    }
}
