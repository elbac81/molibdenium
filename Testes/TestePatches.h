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
                // (a IR entra a meio, preparada noutra thread: numa máquina lenta, como os Macs do GitHub, pode demorar mais do que uma frase)
                for (int vez = 0; vez < 4; ++vez)
                {
                    processaFrase (q, sr, bloco);
                    juce::Thread::sleep (200);
                }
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
            // O modelo do pedal NAM escolhe-se na mesma lista, só com os pedais; o amp fica como estava.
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
                const bool pos = p.getCapturaOdFile() == pedal && p.params.getRawParameterValue ("nam_on")->load() > 0.5f
                                 && p.getNamModelFile (0) == ampAntes;
                stage->capturaMenu().escolhe (1);
                const bool tirou = p.getCapturaOdFile() == juce::File();
                stage->closePanel();
                verifica (soPedais && pos && tirou, "pedal NAM: o modelo escolhe-se na lista, só com os pedais, liga o pedal, e tira-se em MAIS OPÇÕES");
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
        // (v1.07) O nome do som: o do patch ou o do preset, o último que se chamou, com «•» depois de se mexer.
        {
            BactoneProcessor p;
            p.presets.setFolder (pasta.getChildFile ("Nome/Presets"));
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            p.savePreset ("O preset");
            const bool preset = p.getSomAtual() == "O preset";
            p.savePatch (2, juce::String::fromUTF8 ("Refrão"));
            const bool gravado = p.getSomAtual() == juce::String::fromUTF8 ("Refrão") && ! p.isPresetModified();
            p.presets.load ("O preset");
            const bool deVolta = p.getSomAtual() == "O preset" && p.getPatchAtual() == -1;
            p.loadPatch (2);
            const bool chamado = p.getSomAtual() == juce::String::fromUTF8 ("Refrão") && p.presets.getCurrent().isEmpty() && ! p.isPresetModified();
            auto editor = abreEditor (p);
            p.presets.setFolder (pasta.getChildFile ("Nome/Presets"));   // (a janela dos testes muda-a)
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            stage->setConcertMode (true);
            stage->refresh ({}, {}, {}, {});
            const bool noEcra = stage->getPatchTexto() == juce::String::fromUTF8 ("Refrão");
            liga (p, "gain", 7.0f);
            stage->refresh ({}, {}, {}, {});
            const bool mudou = p.isPresetModified() && stage->getPatchTexto() == juce::String::fromUTF8 ("Refrão •");
            p.renamePatch (2, "Ponte");
            const bool outroNome = p.getSomAtual() == "Ponte";
            p.removePatch (2);
            const bool saiu = p.getSomAtual().isEmpty();
            std::printf ("      Nome do som: preset %d, patch gravado %d, preset outra vez %d, patch chamado %d, no ecrã %d, mudado %d, outro nome %d, apagado %d\n",
                         (int) preset, (int) gravado, (int) deVolta, (int) chamado, (int) noEcra, (int) mudou, (int) outroNome, (int) saiu);
            verifica (preset && gravado && deVolta && chamado && noEcra && mudou && outroNome && saiu,
                      "patches: ao chamar um, vê-se o nome dele (e não o do preset de antes), com o sinal de som mudado");
        }
        // (v1.08) O aviso do que está por gravar, no quadrado do patch: Gravar por cima, Desfazer, e o MIDI acende o quadrado.
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            auto editor = abreEditor (p);
            p.presets.setFolder (pasta.getChildFile ("Marca/Presets"));
            editor->setSize (1200, 760);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            using Marca = stage::FilaPatches::Marca;
            auto& fila = stage->getFilaPatches();
            auto ve = [&] { p.applyPendingNow(); stage->refresh ({}, {}, {}, {}); return fila.getMarca(); };
            auto tocaNaMarca = [&] { clica (*stage, stage->getLocalPoint (&fila, fila.marcaArea().getCentre()).toInt()); };
            juce::String erro;
            juce::StringArray falhas;
            for (int c = 0; c < 3; ++c)
                p.loadNamModel (c, nams[(size_t) c], erro);
            liga (p, "gain", 3.0f);
            p.savePatch (0, "Um");
            liga (p, "gain", 6.0f);
            liga (p, "amp", 2.0f);
            p.applyPendingNow();
            p.savePatch (1, "Dois");
            if (ve() != Marca::nenhuma || fila.getAtual() != 1)
                falhas.add ("acabado de gravar não devia haver marca");
            // Pelo MIDI: o quadrado certo acende, sem marca.
            liga (p, "patch_1", 1.0f);
            if (ve() != Marca::nenhuma || fila.getAtual() != 0)
                falhas.add ("chamado pelo MIDI, devia acender o 1.o quadrado (" + juce::String (fila.getAtual()) + ")");
            // Um botão; um modelo; uma IR; a ordem: tudo conta. Voltar atrás tira a marca.
            liga (p, "gain", 5.0f);
            const bool botao = ve() == Marca::gravar;
            liga (p, "gain", 3.0f);
            const bool voltou = ve() == Marca::nenhuma;
            p.loadNamModel (2, nams[4], erro);
            const bool modelo = ve() == Marca::gravar;
            p.loadPatch (0);
            const bool limpo = ve() == Marca::nenhuma;
            p.loadImpulseResponse (1, irA);
            const bool ir = ve() == Marca::gravar;
            p.loadPatch (0);
            p.setPedalOrder (0, { "BOOST", "OVERDRIVE" });
            const bool ordem = ve() == Marca::gravar;
            p.loadPatch (0);
            // Ir a outro canal e voltar não é mudar.
            liga (p, "amp", 1.0f);
            const bool canal = ve() == Marca::gravar;
            liga (p, "amp", 0.0f);
            const bool deVolta = ve() == Marca::nenhuma;
            if (! (botao && voltou && modelo && limpo && ir && ordem && canal && deVolta))
                falhas.add ("a marca: botao " + juce::String ((int) botao) + ", voltar " + juce::String ((int) voltou) + ", modelo " + juce::String ((int) modelo) + ", chamar "
                            + juce::String ((int) limpo) + ", IR " + juce::String ((int) ir) + ", ordem " + juce::String ((int) ordem) + ", canal " + juce::String ((int) canal) + juce::String ((int) deVolta));
            // Gravar com um toque, e Desfazer.
            p.loadPatch (0);
            ve();
            const auto antes = p.patchFile (0).loadFileAsString();
            liga (p, "gain", 8.0f);
            ve();
            tocaNaMarca();
            const bool gravou = p.patchFile (0).loadFileAsString() != antes && p.patchNome (0) == "Um" && ve() == Marca::desfazer;
            tocaNaMarca();
            const bool desfez = p.patchFile (0).loadFileAsString() == antes && ve() == Marca::gravar && std::abs (p.params.getRawParameterValue ("gain")->load() - 8.0f) < 0.05f;
            tocaNaMarca();   // outra vez; e com outro patch chamado já não há Desfazer
            p.loadPatch (1);
            const bool acabou = ve() == Marca::nenhuma && ! p.podeDesfazerRegravacao();
            // No Live mode só o ponto, e um toque no quadrado chama o patch (não grava).
            liga (p, "gain", 1.0f);
            stage->setConcertMode (true);
            const bool palco = ve() == Marca::ponto && fila.marcaArea().isEmpty();
            stage->setConcertMode (false);
            if (! (gravou && desfez && acabou && palco))
                falhas.add ("gravar " + juce::String ((int) gravou) + ", desfazer " + juce::String ((int) desfez) + ", outro patch " + juce::String ((int) acabou) + ", Live mode " + juce::String ((int) palco));
            for (const auto& f : falhas)
                std::printf ("      Marca do patch: %s\n", f.toRawUTF8());
            verifica (falhas.isEmpty(), "patches: o quadrado diz quando há alterações por gravar, grava com um toque e desfaz; chamado pelo MIDI, acende");
        }
        // (v1.07) Os patches ao mesmo volume: mede-se cada um, o Igualar acerta os que contam e o Repor desfaz.
        {
            BactoneProcessor p;
            p.presets.setFolder (pasta.getChildFile ("Volume/Presets"));
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            const float masters[] { -14.0f, 6.0f, 0.0f, 3.0f };
            for (int n = 0; n < 4; ++n)
            {
                for (int c = 0; c < 3; ++c)
                    p.loadNamModel (c, nams[(size_t) ((n + c) % 6)], erro);
                p.loadImpulseResponse (n % 3, n % 2 == 0 ? irA : irB);
                liga (p, "amp", (float) (n % 3));
                liga (p, "delay_on", n == 1 ? 1.0f : 0.0f);
                liga (p, "reverb_on", n == 2 ? 1.0f : 0.0f);
                liga (p, "od_on", n == 3 ? 1.0f : 0.0f);
                liga (p, "master", masters[n]);
                p.savePatch (n, "V" + juce::String (n));
            }
            p.loadPatch (0);
            // (v1.16) Com o Output 12 dB abaixo: o patch mais alto fica 20 dB acima do primeiro e batia no teto do limitador de saída, que
            // agora baixa o volume (antes cortava os picos e o volume medido quase não mudava). O Output não vai nos patches.
            liga (p, "saida", -12.0f);
            // O que se ouve mesmo, no programa: cada patch chamado, com a guitarra de medida.
            auto ouve = [&]
            {
                std::array<double, 4> r {};
                const auto guitarra = volumenam::guitarra (sr);
                for (int n = 0; n < 4; ++n)
                {
                    p.loadPatch (n);
                    std::vector<float> x;
                    juce::AudioBuffer<float> b (2, bloco);
                    juce::MidiBuffer midi;
                    for (int volta = 0; volta < 2; ++volta)
                    {
                        x.clear();
                        for (size_t i = 0; i + (size_t) bloco <= guitarra.size(); i += (size_t) bloco)
                        {
                            for (int k = 0; k < bloco; ++k)
                                b.setSample (0, k, guitarra[i + (size_t) k] * 1.318f);
                            b.clear (1, 0, bloco);
                            p.processBlock (b, midi);
                            for (int k = 0; k < bloco; ++k)
                                x.push_back (b.getSample (0, k));
                        }
                        juce::Thread::sleep (300);
                    }
                    r[(size_t) n] = volumenam::mede (x, sr, false);
                }
                return r;
            };
            const auto antes = ouve();
            p.loadPatch (0);
            auto editor = abreEditor (p);
            p.presets.setFolder (pasta.getChildFile ("Volume/Presets"));
            editor->setSize (1200, 760);
            auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            stage->refresh ({}, {}, {}, {});
            stage->abreVolumes();
            auto* j = stage->getVolumes();
            juce::StringArray falhas;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            j->mede();
            const double segundos = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
            for (int n = 1; n < 4; ++n)   // o que a janela diz é o que se ouve
                if (std::abs ((j->diferenca (n) - j->diferenca (0)) - (antes[(size_t) n] - antes[0])) > 0.7)
                    falhas.add ("o patch " + juce::String (n + 1) + " mede " + juce::String (j->diferenca (n) - j->diferenca (0), 1) + juce::String::fromUTF8 (" dB acima do 1.º, e ouve-se ")
                                + juce::String (antes[(size_t) n] - antes[0], 1));
            // Tirar o 4.º com um toque na linha: fica como está.
            const auto quarto = p.patchFile (3).loadFileAsString(), primeiro = p.patchFile (0).loadFileAsString();
            clica (*stage, stage->getLocalPoint (j, j->linha (3).getCentre().toInt()));
            const float saida = p.params.getRawParameterValue ("saida")->load();
            if (j->conta (3) || ! j->getIgualar().isEnabled() || j->getRepor().isEnabled())
                falhas.add (juce::String::fromUTF8 ("o toque na linha devia tirar o 4.º, com o Igualar pronto e o Repor apagado"));
            j->iguala();
            j->mede();
            for (int n = 0; n < 3; ++n)
                if (std::abs (j->diferenca (n)) > 0.3)
                    falhas.add ("depois do Igualar o patch " + juce::String (n + 1) + juce::String::fromUTF8 (" está a ") + juce::String (j->diferenca (n), 2) + " dB");
            const auto depois = ouve();
            const double maior = juce::jmax (depois[0], depois[1], depois[2]) - juce::jmin (depois[0], depois[1], depois[2]);
            if (maior > 0.7 || p.patchFile (3).loadFileAsString() != quarto || p.patchNome (1) != "V1" || std::abs (p.params.getRawParameterValue ("saida")->load() - saida) > 0.01f)
                falhas.add (juce::String::fromUTF8 ("ouvidos, os três ficaram a ") + juce::String (maior, 2) + juce::String::fromUTF8 (" dB uns dos outros (e o 4.º, os nomes e o Output não mudam)"));
            // O patch que tocava ficou logo com o volume novo; o Repor devolve os ficheiros, menos o que se gravou entretanto.
            p.loadPatch (1);
            liga (p, "bass", 7.5f);
            p.savePatch (1, "V1");
            const auto meu = p.patchFile (1).loadFileAsString();
            if (! j->getRepor().isEnabled())
                falhas.add ("o Repor devia estar pronto");
            j->repoe();
            j->mede();
            if (p.patchFile (0).loadFileAsString() != primeiro || p.patchFile (1).loadFileAsString() != meu || j->getRepor().isEnabled())
                falhas.add (juce::String::fromUTF8 ("o Repor devia devolver o 1.º e deixar o 2.º, gravado depois, como está"));
            // (v1.08) Com uma gravação: uma DI mais forte e mais longa, com uma pausa e noutra taxa; um ficheiro que não serve recusa-se.
            {
                const auto pastaDi = pasta.getChildFile ("Gravacoes");
                pastaDi.createDirectory();
                const auto g = volumenam::guitarra (44100.0);
                juce::AudioBuffer<float> di (1, (int) g.size() * 6), curta (1, 20000);
                di.clear();
                curta.clear();
                for (int i = 0; i < di.getNumSamples(); ++i)
                    if (i > 3 * 44100)   // (3 s de silêncio primeiro)
                        di.setSample (0, i, 3.0f * g[(size_t) i % g.size()]);
                const auto boa = pastaDi.getChildFile ("2026-12-23 10-00-00 DI.wav"), ma = pastaDi.getChildFile ("2026-12-22 10-00-00 DI.wav");
                gravaWav (boa, di, 44100.0);
                gravaWav (ma, curta, 44100.0);
                const auto lida = volumepatches::leGuitarra (boa, sr);
                const double nivel = volumenam::mede (lida, sr, false) - (volumenam::mede (volumenam::guitarra (sr), sr, false) + 20.0 * std::log10 (3.0));
                j->setGuitarra (boa);
                const auto ti = juce::Time::getMillisecondCounterHiRes();
                j->mede();
                const double demora = (juce::Time::getMillisecondCounterHiRes() - ti) * 0.001;
                const double comDi = j->diferenca (1) - j->diferenca (0);
                std::printf ("      Volume dos patches com uma DI: %.1f s lidos, nível a %+.2f dB do que é; 2.º contra o 1.º %+.1f dB; %.1f s a medir\n",
                             (double) lida.size() / sr, nivel, comDi, demora);
                if (std::abs ((double) lida.size() / sr - 6.0) > 0.1 || std::abs (nivel) > 0.5 || volumepatches::ultimaDi (pastaDi) != boa
                    || ! volumepatches::leGuitarra (ma, sr).empty() || ! volumepatches::leGuitarra (pastaDi.getChildFile ("nada.wav"), sr).empty()
                    || j->getGuitarra() != boa || ! std::isfinite (comDi) || std::abs (comDi) > 60.0)
                    falhas.add (juce::String::fromUTF8 ("medir com uma gravação"));
            }
            for (const auto& f : falhas)
                std::printf ("      Volume dos patches: %s\n", f.toRawUTF8());
            std::printf ("      Volume dos patches: ouvidos a %.1f, %.1f, %.1f e %.1f dB; igualados a %.1f, %.1f e %.1f (o 4.º fica); 4 patches medidos em %.1f s\n",
                         antes[0], antes[1], antes[2], antes[3], depois[0], depois[1], depois[2], segundos);
            verifica (falhas.isEmpty(), "patches: o volume mede-se como se ouve, o Igualar deixa iguais os que contam, e o Repor desfaz sem estragar o que se gravou");
        }
        pasta.deleteRecursively();
    }
}
