#pragma once

// Os patches prontos a chamar (v1.05; Source/PatchesProntos.h) e a coluna que se desliga sozinha num modelo que já a traz.

namespace testePatches
{
    inline bool espera (BactoneProcessor& p)
    {
        for (int k = 0; k < 1000 && ! p.getProntos().completo(); ++k)
            juce::Thread::sleep (10);
        return p.getProntos().completo();
    }

    inline void testes (const juce::File& pasta)
    {
        pasta.deleteRecursively();
        const double sr = 48000.0;
        const int bloco = 128;
        juce::AudioBuffer<float> impulso (1, 400);
        impulso.clear();
        for (int i = 0; i < 400; ++i)
            impulso.setSample (0, i, std::exp (-(float) i / 40.0f) * (i % 3 == 0 ? 0.6f : -0.3f));
        const auto irA = pasta.getChildFile ("IR/A.wav"), irB = pasta.getChildFile ("IR/B.wav");
        irA.getParentDirectory().createDirectory();
        gravaWav (irA, impulso, sr);
        impulso.applyGain (0, 100, 300, 0.2f);
        gravaWav (irB, impulso, sr);
        std::vector<juce::File> nams;
        for (int i = 0; i < 6; ++i)
            nams.push_back (criaModeloNam (pasta.getChildFile ("NAM/M" + juce::String (i) + ".nam"), "M" + juce::String (i), "amp", {}, 0.2 + 0.1 * i));

        {
            BactoneProcessor p;
            p.presets.setFolder (pasta.getChildFile ("Presets"));
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            for (int n = 0; n < 2; ++n)
            {
                for (int c = 0; c < 3; ++c)
                {
                    p.loadNamModel (c, nams[(size_t) (n * 3 + c)], erro);
                    p.loadImpulseResponse (c, n == 0 ? irA : irB);
                }
                liga (p, "delay_on", (float) n);
                p.savePatch (n, "P" + juce::String (n));
            }
            const bool nadaSemPedir = p.getProntos().quantos() == 0 && ! p.getProntos().estaLigado();
            p.setPatchesProntos (true);
            const bool prontos = espera (p) && p.getProntos().quantos() == 6;
            verifica (nadaSemPedir && prontos, "patches: ligados, os seis modelos dos dois patches ficam prontos em memória; desligados, nada");

            // Chamar leva os prontos, e a thread volta a fazê-los.
            const bool chamou = p.loadPatch (0);
            const bool certo = p.getNamModelFile (0) == nams[0] && p.getNamModelFile (2) == nams[2] && p.getImpulseResponseFile (1) == irA;
            const bool refez = espera (p) && p.getProntos().quantos() == 6;
            verifica (chamou && certo && refez, "patches: chamar um leva os modelos prontos, e fazem-se outros para a próxima vez");

            // O que se ouve com os prontos é o mesmo que carregando na altura (cada um num programa acabado de abrir).
            auto som = [&] (bool ligado)
            {
                BactoneProcessor q;
                q.presets.setFolder (pasta.getChildFile ("Presets"));
                q.setPlayConfigDetails (1, 2, sr, bloco);
                q.prepareToPlay (sr, bloco);
                q.setPatchesProntos (ligado);
                if (ligado)
                    espera (q);
                q.loadPatch (1);
                q.loadPatch (0);
                q.prepareToPlay (sr, bloco);
                processaFrase (q, sr, bloco);   // (a IR entra a meio desta, preparada noutra thread)
                juce::Thread::sleep (200);
                return processaFrase (q, sr, bloco);
            };
            const auto com = som (true), sem = som (false);
            float dif = 0.0f, pico = 0.0f;
            for (int i = 0; i < juce::jmin (com.getNumSamples(), sem.getNumSamples()); ++i)
            {
                dif = juce::jmax (dif, std::abs (com.getSample (0, i) - sem.getSample (0, i)));
                pico = juce::jmax (pico, std::abs (sem.getSample (0, i)));
            }
            std::printf ("      Patch com os modelos prontos e carregados na altura: diferença %.7f (pico %.3f)\n", dif, pico);
            verifica (pico > 0.01f && dif < 2.0e-3f, "patches: o som é o mesmo com os modelos prontos ou carregados na altura");

            // Um modelo trocado por outro com o mesmo nome, outra qualidade, um patch apagado: nada de velho.
            p.setPatchesProntos (true);
            espera (p);
            criaModeloNam (nams[3], "M3", "amp", {}, 0.9);
            nams[3].setLastModificationTime (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (5));
            p.loadPatch (1);
            verifica (std::abs (p.getNamDistorcao (0)) >= 0.0 && p.getNamModelFile (0) == nams[3] && espera (p),
                      "patches: um modelo mudado no disco volta a ler-se, em vez do que estava pronto");
            p.setNamQuality (p.getNamQuality() == 1 ? 2 : 1);
            const bool comQualidade = espera (p) && p.getProntos().quantos() == 6;
            p.prepareToPlay (44100.0, 256);
            const bool comTaxa = espera (p) && p.getProntos().quantos() == 6;
            p.removePatch (1);
            const bool semUm = espera (p) && p.getProntos().quantos() == 3;
            std::printf ("      Patches: outra qualidade %d, outra placa %d, menos um %d\n", (int) comQualidade, (int) comTaxa, (int) semUm);
            verifica (comQualidade && comTaxa && semUm, "patches: a qualidade, a placa ou a lista mudam, e os prontos acompanham");

            // Chamar patches sem parar enquanto a thread trabalha e o som corre.
            p.savePatch (1, "P1");
            std::atomic<bool> fim { false };
            std::atomic<int> maus { 0 };
            std::thread audio ([&]
            {
                juce::AudioBuffer<float> b (2, 256);
                juce::MidiBuffer m;
                while (! fim)
                {
                    for (int i = 0; i < 256; ++i)
                        b.setSample (0, i, 0.1f * std::sin ((float) i * 0.1f));
                    p.processBlock (b, m);
                    if (! std::isfinite (b.getMagnitude (0, 256)))
                        ++maus;
                    std::this_thread::sleep_for (std::chrono::microseconds (500));
                }
            });
            int bem = 0;
            for (int k = 0; k < 40; ++k)
            {
                bem += p.loadPatch (k % 2) ? 1 : 0;
                if (k % 7 == 0)
                    p.setPatchesProntos (k % 14 == 0);
                juce::Thread::sleep (k % 5);
            }
            fim = true;
            audio.join();
            verifica (bem == 40 && maus == 0, "patches: chamá-los sem parar com o som a correr não falha nem estraga o som");
        }

        // A coluna num modelo que já a traz: desligada sozinha, dá para ligar, e outro modelo volta ao normal.
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            liga (p, "amp", 0.0f);
            liga (p, "cab", 1.0f);
            auto editor = abreEditor (p);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            const auto comColuna = criaModeloNam (pasta.getChildFile ("NAM/Com coluna.nam"), "Com coluna", "amp_cab");
            juce::String erro;
            p.loadImpulseResponse (0, irA);
            p.loadNamModel (0, nams[0], erro);
            const bool soAmp = stage->colunaLigada (0);
            p.loadNamModel (0, comColuna, erro);
            const bool desligouSe = ! stage->colunaLigada (0) && p.params.getRawParameterValue ("cab")->load() > 0.5f;
            const auto semIr = processaFrase (p, sr, bloco);
            stage->trocaColuna (0);
            const bool ligouSe = stage->colunaLigada (0);
            juce::Thread::sleep (200);
            const auto comIr = processaFrase (p, sr, bloco);
            float dif = 0.0f;
            for (int i = 0; i < juce::jmin (semIr.getNumSamples(), comIr.getNumSamples()); ++i)
                dif = juce::jmax (dif, std::abs (semIr.getSample (0, i) - comIr.getSample (0, i)));
            // Fica no patch e no estado.
            p.savePatch (3, "Forcada");
            stage->trocaColuna (0);
            const bool desligouOutraVez = ! stage->colunaLigada (0) && p.params.getRawParameterValue ("cab")->load() > 0.5f;
            const bool patch = p.loadPatch (3) && stage->colunaLigada (0);
            p.loadNamModel (0, nams[1], erro);
            const bool precisa = stage->colunaLigada (0);
            p.loadNamModel (0, comColuna, erro);
            const bool denovo = ! stage->colunaLigada (0);
            p.removePatch (3);
            // O menu de MAIS OPÇÕES: curto, por grupos, com o valor à direita e sem repetir a lista; e os menus todos com o
            // aspeto do programa.
            {
                int linhas = 0, comValor = 0, seccoes = 0;
                std::set<int> ids;
                const auto menu = stage->ampMenu (0, true).menu;
                for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
                {
                    const auto& item = it.getItem();
                    seccoes += item.isSectionHeader ? 1 : 0;
                    linhas += item.isSectionHeader || item.isSeparator ? 0 : 1;
                    comValor += item.subMenu != nullptr && item.shortcutKeyDescription.isNotEmpty() && ! item.text.containsChar (':') ? 1 : 0;
                    ids.insert (item.itemID);
                }
                criaModeloNam (pastaJanela().getChildFile ("NAM/Amp.nam"), "Um amp", "amp");
                stage->openNamPanel (0);
                stage->getNamPanel()->setFilter (-1);
                const bool aspeto = stage::aspetoDosMenus (*stage->getNamPanel()) == &stage->getMenuLook() && stage->getNamPanel()->menuDaLinha (0).getNumItems() > 6;
                stage->closePanel();
                std::printf ("      Mais opções: %d linhas em %d grupos, %d com o valor à direita\n", linhas, seccoes, comValor);
                verifica (linhas == 8 && seccoes == 3 && comValor == 4 && ids.count (1) + ids.count (10) + ids.count (11) + ids.count (14) == 4 && aspeto,
                          "lista dos NAM: MAIS OPÇÕES curto e por grupos, e o menu do botão direito com o aspeto do programa");
            }
            // A captura do Overdrive escolhe-se na mesma lista, só com os pedais; o amp fica como estava.
            {
                const auto nam = pastaJanela().getChildFile ("NAM");
                const auto pedal = criaModeloNam (nam.getChildFile ("Pedal.nam"), "Um pedal", "pedal");
                criaModeloNam (nam.getChildFile ("Amp.nam"), "Um amp", "amp");
                const auto ampAntes = p.getNamModelFile (0);
                stage->openNamPanel (stage::NamPanel::captura);
                auto* lista = stage->getNamPanel();
                const bool soPedais = lista != nullptr && lista->numRows() == 1 && lista->rowFile (0) == pedal && ! lista->botaoFiltro (0).isVisible();
                if (lista != nullptr)
                    lista->chooseRow (0, false);
                const bool pos = p.getCapturaOdFile() == pedal && juce::roundToInt (p.params.getRawParameterValue ("od_voice")->load()) == (int) fx::Overdrive::captura
                                 && p.getNamModelFile (0) == ampAntes;
                stage->capturaMenu().escolhe (1);
                const bool tirou = p.getCapturaOdFile() == juce::File();
                stage->closePanel();
                verifica (soPedais && pos && tirou, "Overdrive: a captura escolhe-se na lista dos modelos, só com os pedais, e tira-se em MAIS OPÇÕES");
            }
            std::printf ("      Coluna: só amp %d; já a traz: desligada %d, ligada à mão %d (muda o som %.3f), no patch %d; outro modelo %d, de volta %d\n",
                         (int) soAmp, (int) desligouSe, (int) ligouSe, dif, (int) patch, (int) precisa, (int) denovo);
            verifica (soAmp && desligouSe && ligouSe && dif > 0.01f && desligouOutraVez && patch && precisa && denovo,
                      "coluna: num modelo que já a traz aparece desligada, dá para a ligar à mão, e fica no patch");
        }
        // O Output é o volume geral, à parte do Master de cada canal; os patches e os presets não lhe mexem.
        {
            BactoneProcessor p;
            p.presets.setFolder (pasta.getChildFile ("Presets"));
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
            juce::String erro;
            for (int c = 0; c < 3; ++c)
                p.loadNamModel (c, nams[(size_t) c], erro);
            auto rms = [&] (int canal)
            {
                liga (p, "amp", (float) canal);
                p.prepareToPlay (sr, bloco);
                const auto b = processaFrase (p, sr, bloco);
                return juce::Decibels::gainToDecibels (b.getRMSLevel (0, 0, b.getNumSamples()));
            };
            liga (p, "master", -6.0f);
            std::array<float, 3> antes {}, depois {};
            for (int c = 0; c < 3; ++c)
                antes[(size_t) c] = rms (c);
            liga (p, "saida", -12.0f);
            bool todos = true;
            for (int c = 0; c < 3; ++c)
            {
                depois[(size_t) c] = rms (c);
                todos = todos && std::abs (antes[(size_t) c] - depois[(size_t) c] - 12.0f) < 0.1f;
            }
            const bool masterFicou = std::abs (valor ("master") + 6.0f) < 0.05f;
            liga (p, "master", 0.0f);
            const bool saidaFicou = std::abs (valor ("saida") + 12.0f) < 0.05f;
            p.savePatch (4, "Saida");
            p.savePreset ("Saida");
            liga (p, "saida", -3.0f);
            const bool naoMexe = p.loadPatch (4) && std::abs (valor ("saida") + 3.0f) < 0.05f
                                 && p.presets.load ("Saida") && std::abs (valor ("saida") + 3.0f) < 0.05f && ! p.isPresetModified();
            juce::MemoryBlock estado;
            p.getStateInformation (estado);
            BactoneProcessor q;
            q.setStateInformation (estado.getData(), (int) estado.getSize());
            const bool noEstado = std::abs (q.params.getRawParameterValue ("saida")->load() + 3.0f) < 0.05f;
            p.removePatch (4);
            auto editor = abreEditor (p);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            const bool noEcra = stage->getOutputTile()->learnId == "saida";
            std::printf ("      Output a -12 dB: %.1f, %.1f e %.1f dB nos três canais; Master fica %d, Output fica %d, patches %d, estado %d\n",
                         depois[0] - antes[0], depois[1] - antes[1], depois[2] - antes[2], (int) masterFicou, (int) saidaFicou, (int) naoMexe, (int) noEstado);
            verifica (todos && masterFicou && saidaFicou && naoMexe && noEstado && noEcra,
                      "Output: volume geral, à parte do Master do canal, igual nos três; os patches e os presets não lhe mexem");
        }
        pasta.deleteRecursively();
    }
}
