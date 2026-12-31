#pragma once

// v1.19: o outboard (duas unidades com capturas NAM, a seguir à coluna). Inclui-se no Teste.cpp depois do
// TesteCaptura.h (usa o 'verifica', o 'liga', o 'processaFrase' e o 'criaModeloNam'). Os modelos fazem-se aqui
// (as capturas de aparelhos verdadeiros são de outras pessoas e não vão para o git).

static void testaOutboard (double sr, int bloco)
{
    std::printf ("\n--- v1.19: outboard (capturas NAM a seguir à coluna) ---\n");
    auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteOutboard");
    pasta.deleteRecursively();
    // Dois «aparelhos» lineares: um a metade do volume (-6 dB) e outro a um quarto (-12 dB).
    const auto metade = criaModeloNam (pasta.getChildFile ("Pre a metade.nam"), "Pre a metade", "outboard", {}, 0.5);
    const auto quarto = criaModeloNam (pasta.getChildFile ("Fita a um quarto.nam"), "Fita a um quarto", "outboard", {}, 0.25);
    auto volume = [&] (BactoneProcessor& p) { return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr); };
    // Um processador com o que se pede: os parâmetros, e as capturas de cada unidade (vazio = nenhuma).
    auto mede = [&] (std::initializer_list<std::pair<const char*, float>> ajustes, const juce::File& um, const juce::File& dois, int* latencia = nullptr)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        for (const auto& [id, v] : ajustes)
            liga (p, id, v);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        if (um != juce::File())
            p.loadOutboard (0, um, erro);
        if (dois != juce::File())
            p.loadOutboard (1, dois, erro);
        if (latencia != nullptr)
            *latencia = p.getLatencySamples();
        return volume (p);
    };
    int latBase = 0, latCom = 0;
    const double base = mede ({}, {}, {}, &latBase);

    // 1. Liga, desliga, sem captura, as duas em série.
    const double ligada = mede ({ { "outb1_on", 1.0f } }, metade, {}, &latCom) - base;
    const double desligada = mede ({ { "outb1_on", 0.0f } }, metade, {}) - base;
    const double semCaptura = mede ({ { "outb1_on", 1.0f }, { "outb2_on", 1.0f } }, {}, {}) - base;
    const double asDuas = mede ({ { "outb1_on", 1.0f }, { "outb2_on", 1.0f } }, metade, quarto) - base;
    const double soASegunda = mede ({ { "outb2_on", 1.0f } }, metade, quarto) - base;
    std::printf ("      Outboard (dB contra o som sem ele): unidade 1 a metade %+.2f, desligada %+.2f, ligadas sem captura %+.2f, as duas (-6 e -12) %+.2f, só a 2.ª %+.2f\n",
                 ligada, desligada, semCaptura, asDuas, soASegunda);
    verifica (std::abs (ligada + 6.0) < 0.3 && std::abs (desligada) < 0.05 && std::abs (semCaptura) < 0.05,
              "outboard: uma unidade ligada toca a sua captura (metade do volume: -6 dB); desligada ou sem captura passa o som");
    verifica (std::abs (asDuas + 18.0) < 0.4 && std::abs (soASegunda + 12.0) < 0.3,
              "outboard: as duas unidades correm em série e cada uma liga-se à parte");
    verifica (latCom == latBase, "outboard: uma captura sem atraso não mexe na latência do programa");

    // 2. O Drive empurra o aparelho e sai compensado (num aparelho linear o volume fica igual); o Nível mexe 2,4 dB por ponto;
    // a Mistura junta o som direto.
    const double driveAlto = mede ({ { "outb1_on", 1.0f }, { "outb1_drive", 9.0f } }, metade, {}) - base;
    const double driveBaixo = mede ({ { "outb1_on", 1.0f }, { "outb1_drive", 2.0f } }, metade, {}) - base;
    const double nivelAlto = mede ({ { "outb1_on", 1.0f }, { "outb1_level", 7.5f } }, metade, {}) - base;
    const double meiaMistura = mede ({ { "outb1_on", 1.0f }, { "outb1_mix", 50.0f } }, metade, {}) - base;
    std::printf ("      Outboard: Drive 9 %+.2f dB e Drive 2 %+.2f (5 dá %+.2f); Nível 7,5 %+.2f; Mistura a 50 %% %+.2f (0,75 = -2,50)\n",
                 driveAlto, driveBaixo, ligada, nivelAlto, meiaMistura);
    verifica (std::abs (driveAlto - ligada) < 0.3 && std::abs (driveBaixo - ligada) < 0.3,
              "outboard: o Drive sai compensado (num aparelho linear o volume não muda)");
    verifica (std::abs (nivelAlto - ligada - 6.0) < 0.3 && std::abs (meiaMistura + 2.5) < 0.3,
              "outboard: o Nível sobe 2,4 dB por ponto e a Mistura junta o som direto");

    // 2b. (v1.26) O Volume estável: um aparelho a um quarto do volume soa ao volume do que lhe chega, com qualquer Drive; o Nível continua a contar.
    // Com um modelo que satura (o A2 dos exemplos), o Drive deixa de mexer no volume.
    {
        // (a frase duas vezes: mede-se a segunda, com o ganho já acertado)
        auto mede = [&] (std::initializer_list<std::pair<const char*, float>> ajustes, const juce::File& um, const juce::File&)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            for (const auto& [id, v] : ajustes)
                liga (p, id, v);
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            if (um != juce::File())
                p.loadOutboard (0, um, erro);
            processaFrase (p, sr, bloco);
            return volume (p);
        };
        const juce::File satura (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
        const double igual = mede ({ { "outb1_on", 1.0f }, { "outb1_estavel", 1.0f } }, quarto, {}) - base;
        const double maisNivel = mede ({ { "outb1_on", 1.0f }, { "outb1_estavel", 1.0f }, { "outb1_level", 2.5f } }, quarto, {}) - base;
        double sem[3], com[3];
        const float drives[] { 1.0f, 5.0f, 9.0f };
        for (int k = 0; k < 3; ++k)
        {
            sem[k] = mede ({ { "outb1_on", 1.0f }, { "outb1_drive", drives[k] } }, satura, {}) - base;
            com[k] = mede ({ { "outb1_on", 1.0f }, { "outb1_drive", drives[k] }, { "outb1_estavel", 1.0f } }, satura, {}) - base;
        }
        std::printf ("      Outboard com o Volume estável: um quarto %+.2f dB, Nível 2,5 %+.2f; a saturar com o Drive a 1, 5 e 9: %+.1f %+.1f %+.1f (sem ele %+.1f %+.1f %+.1f)\n",
                     igual, maisNivel, com[0], com[1], com[2], sem[0], sem[1], sem[2]);
        verifica (std::abs (igual) < 1.5 && std::abs (maisNivel - igual + 6.0) < 0.6 && std::abs (com[0]) < 1.5 && std::abs (com[1]) < 1.5 && std::abs (com[2]) < 1.5,
                  "outboard (v1.26): com o Volume estável a unidade fica ao volume do que lhe chega, com qualquer Drive, e o Nível conta a partir daí");
    }

    // 3. O estado e os presets guardam as capturas; sem o ficheiro neste PC a unidade fica vazia e passa o som.
    juce::MemoryBlock estado;
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "outb1_on", 1.0f);
        liga (p, "outb2_on", 1.0f);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        p.loadOutboard (0, metade, erro);
        p.loadOutboard (1, quarto, erro);
        p.getStateInformation (estado);
    }
    bool guardou = false, esqueceu = false, limpou = false;
    double doEstado = 0.0, semFicheiro = 0.0;
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.setStateInformation (estado.getData(), (int) estado.getSize());
        guardou = p.getOutboardFile (0) == metade && p.getOutboardFile (1) == quarto;
        doEstado = volume (p) - base;
        p.clearOutboard (1);
        limpou = p.getOutboardFile (1) == juce::File() && p.getOutboardFile (0) == metade && ! p.params.state.hasProperty (BactoneProcessor::outboardProperty (1));
    }
    {
        const auto copia = pasta.getChildFile ("Que foi apagado.nam");
        metade.copyFileTo (copia);
        juce::MemoryBlock e2;
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "outb1_on", 1.0f);
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            p.loadOutboard (0, copia, erro);
            p.getStateInformation (e2);
        }
        copia.deleteFile();
        BactoneProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bloco);
        q.prepareToPlay (sr, bloco);
        q.setStateInformation (e2.getData(), (int) e2.getSize());
        esqueceu = q.getOutboardFile (0) == juce::File();
        semFicheiro = volume (q) - base;
    }
    std::printf ("      Outboard no estado: as duas voltam %d (%+.2f dB), limpar uma %d, sem o ficheiro %d (%+.2f dB)\n",
                 (int) guardou, doEstado, (int) limpou, (int) esqueceu, semFicheiro);
    verifica (guardou && std::abs (doEstado - asDuas) < 0.3 && limpou,
              "outboard: o estado guarda as duas capturas e volta a carregá-las; limpar uma não mexe na outra");
    verifica (esqueceu && std::abs (semFicheiro) < 0.05, "outboard: sem o ficheiro neste PC a unidade fica vazia e passa o som");

    // 4. Ligar e trocar de captura com o som a passar não estala.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        p.loadOutboard (0, metade, erro);
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        float anterior = 0.0f, saltoAntes = 0.0f, saltoDepois = 0.0f;
        const int blocos = (int) (2.0 * sr / bloco);
        for (int b = 0; b < blocos; ++b)
        {
            if (b == blocos / 2)
                liga (p, "outb1_on", 1.0f);
            if (b == 3 * blocos / 4)
                p.loadOutboard (0, quarto, erro);
            for (int i = 0; i < bloco; ++i)
                buf.setSample (0, i, 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (b * bloco + i) / sr));
            buf.clear (1, 0, bloco);
            p.processBlock (buf, midi);
            for (int i = 0; i < bloco; ++i)
            {
                const float s = buf.getSample (0, i), salto = std::abs (s - anterior);
                anterior = s;
                if (b > blocos / 4 && b < blocos / 2)
                    saltoAntes = juce::jmax (saltoAntes, salto);
                else if (b >= blocos / 2)
                    saltoDepois = juce::jmax (saltoDepois, salto);
            }
        }
        std::printf ("      Outboard a ligar e a trocar de captura: maior salto entre amostras %.4f (antes, com o seno a passar, %.4f)\n", saltoDepois, saltoAntes);
        verifica (saltoDepois < saltoAntes * 1.5f + 1.0e-4f, "outboard: ligar a unidade e trocar de captura com o som a passar não estala");
    }
    pasta.deleteRecursively();
}

// (v1.19) O ecrã de agora: quatro pedais por fila e as duas unidades do outboard à direita. Os testes de antes correm com as filas
// de seis (BactoneProcessor::filasDeAntes); aqui ligam-se as de agora, sem o Fuzz, como o programa sai.
static void testaOutboardNoEcra (double sr, int bloco)
{
    struct DeAgora
    {
        const bool filas = BactoneProcessor::filasDeAntes, fuzz = BactoneProcessor::fuzzDisponivel;
        DeAgora() { BactoneProcessor::filasDeAntes = false; BactoneProcessor::fuzzDisponivel = false; }
        ~DeAgora() { BactoneProcessor::filasDeAntes = filas; BactoneProcessor::fuzzDisponivel = fuzz; }
    } deAgora;
    std::printf ("\n--- v1.19: quatro pedais por fila e o outboard no ecrã ---\n");

    // 1. De origem: quatro em frente e quatro no loop. Um estado de antes, com cinco por fila: os desligados a mais saem (primeiro
    // o Boost e o Tremolo, que deixaram de ser de origem); os ligados ficam todos.
    auto comFilas = [&] (const char* naFila, std::initializer_list<const char*> ligados)
    {
        BactoneProcessor molde;
        auto t = molde.params.copyState();
        t.setProperty ("naFila", naFila, nullptr);
        for (const char* id : ligados)
            t.getChildWithProperty ("id", id).setProperty ("value", 1.0f, nullptr);
        juce::MemoryBlock m;
        juce::AudioProcessor::copyXmlToBinary (*t.createXml(), m);
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.setStateInformation (m.getData(), (int) m.getSize());
        return p.getNaFila (0).joinIntoString (",") + " | " + p.getNaFila (1).joinIntoString (",");
    };
    {
        BactoneProcessor p;
        const auto origem = p.getNaFila (0).joinIntoString (",") + " | " + p.getNaFila (1).joinIntoString (",");
        const char* deAntes = "COMPRESSOR,OCTAVER,OVERDRIVE,PEDAL NAM,BOOST,EQ,CHORUS,TREMOLO,DELAY,REVERB";
        const auto desligados = comFilas (deAntes, {});
        const auto comDois = comFilas (deAntes, { "boost_on", "trem_on" });
        const auto todos = comFilas (deAntes, { "comp_on", "oct_on", "od_on", "nam_on", "boost_on" });
        std::printf ("      Filas de origem [%s]; de antes desligados [%s]; com o Boost e o Tremolo ligados [%s]; cinco ligados em frente [%s]\n",
                     origem.toRawUTF8(), desligados.toRawUTF8(), comDois.toRawUTF8(), todos.toRawUTF8());
        verifica (origem == "COMPRESSOR,OCTAVER,OVERDRIVE,PEDAL NAM | EQ,CHORUS,DELAY,REVERB" && BactoneProcessor::lugaresDaFila (0) == 4 && BactoneProcessor::lugaresDaFila (1) == 4,
                  "filas (v1.19): de origem quatro em frente (Compressor, Octaver, Overdrive, pedal NAM) e quatro no loop (EQ, Chorus, Delay, Reverb)");
        verifica (desligados == origem, "filas (v1.19): um estado de antes com cinco por fila, tudo desligado, fica com os quatro de origem");
        verifica (comDois.contains ("BOOST") && comDois.contains ("TREMOLO") && comDois.upToFirstOccurrenceOf (" | ", false, false).containsChar (',')
                  && juce::StringArray::fromTokens (comDois.upToFirstOccurrenceOf (" | ", false, false), ",", {}).size() == 4
                  && juce::StringArray::fromTokens (comDois.fromFirstOccurrenceOf (" | ", false, false), ",", {}).size() == 4,
                  "filas (v1.19): os pedais ligados ficam na fila e sai um desligado para dar os quatro");
        verifica (juce::StringArray::fromTokens (todos.upToFirstOccurrenceOf (" | ", false, false), ",", {}).size() == 5,
                  "filas (v1.19): com cinco ligados numa fila ficam os cinco (nenhum som se esconde)");
    }

    // 2. No ecrã, em quatro tamanhos de janela: as unidades à direita das filas, dentro da janela, sem tapar nada; os botões e as
    // setas com tamanho para se usarem; filas cheias sem «+».
    auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteOutboardEcra");
    pasta.deleteRecursively();
    const auto um = criaModeloNam (pasta.getChildFile ("Canal de mesa quente.nam"), "Canal de mesa quente", "studio", {}, 0.5);
    const auto dois = criaModeloNam (pasta.getChildFile ("Fita a 15 ips.nam"), "Fita a 15 ips", "studio", {}, 0.5);
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::String erro;
        p.loadOutboard (0, um, erro);
        juce::StringArray problemas;
        for (const auto& [w, h] : { std::pair<int, int> { 1000, 660 }, { 1100, 700 }, { 1400, 820 }, { 1600, 940 }, { 2400, 1400 } })
        {
            editor->setSize (w, h);
            stage->refresh ({}, {}, {}, {});
            const auto onde = juce::String (w) + "x" + juce::String (h) + ": ";
            const auto coluna = stage->getCartaoColuna().getBounds();
            for (int u = 0; u < BactoneProcessor::numOutboards; ++u)
            {
                auto& un = stage->getOutboard (u);
                const auto b = un.getBounds();
                if (! un.isVisible() || ! stage->getLocalBounds().contains (b) || b.getWidth() < 240 || b.getHeight() < 56)
                    problemas.add (onde + "unidade " + juce::String (u + 1) + " fora da janela ou pequena");
                if (std::abs (b.getRight() - coluna.getRight()) > 3)
                    problemas.add (onde + "unidade " + juce::String (u + 1) + " não alinha com a coluna");
                for (int c = 0; c < 2; ++c)
                {
                    for (const auto& id : stage->filaNoEcra (c))
                        if (auto* pill = stage->getPill (id); pill != nullptr && pill->getBounds().reduced (4).intersects (b))
                            problemas.add (onde + "unidade " + juce::String (u + 1) + " por cima do pedal " + id);
                    if (stage->getAddButton (c)->isVisible())
                        problemas.add (onde + "fila cheia com o «+» à vista");
                }
                for (int i = 0; i < 2; ++i)
                {
                    auto& kn = un.getKnob (i);
                    if (! un.getLocalBounds().contains (kn.getBounds()) || kn.diametro() < (h >= 820 ? 44.0f : 26.0f) || ! kn.nomeCabe())
                        problemas.add (onde + "botão " + kn.getName() + " pequeno ou cortado (" + juce::String (kn.diametro(), 1) + ")");
                }
                for (const int dir : { -1, 1 })
                    if (auto& s = un.getPasso (dir); ! un.getLocalBounds().contains (s.getBounds()) || s.getWidth() < 28 || s.getHeight() < 24
                                                       || s.getBounds().intersects (un.getKnob (0).getBounds()))
                        problemas.add (onde + "‹ › da unidade " + juce::String (u + 1) + " fora do sítio ou pequeno");
                if (un.getLigar().getBounds().intersects (un.getKnob (0).getBounds()) || un.getZonaNome().getWidth() < 70.0f)
                    problemas.add (onde + "o ON / OFF ou o nome da unidade " + juce::String (u + 1) + " sem lugar");
            }
            if (stage->getOutboard (0).getBottom() > stage->getOutboard (1).getY())
                problemas.add (onde + "as duas unidades sobrepõem-se");
            for (int c = 0; c < 2; ++c)
                for (const auto& id : stage->filaNoEcra (c))
                    if (auto* pill = stage->getPill (id); pill == nullptr || pill->getWidth() < 100)
                        problemas.add (onde + "pedal estreito " + id);
        }
        for (const auto& pr : problemas)
            std::printf ("      %s\n", pr.toRawUTF8());
        verifica (problemas.isEmpty(), "outboard no ecrã: de 1000 x 660 a 2400 x 1400 as duas unidades cabem à direita das filas, alinhadas com a coluna, com botões e setas que se usam");

        // 3. O que a unidade mostra e faz: o nome da captura, ligar e desligar, ‹ › pelas capturas da pasta, o menu, o Live mode.
        editor->setSize (1400, 820);
        stage->refresh ({}, {}, {}, {});
        auto& un = stage->getOutboard (0);
        auto ligada = [&] { return p.params.getRawParameterValue ("outb1_on")->load() > 0.5f; };
        const bool mostra = un.temCaptura() && un.getNome() == "Canal de mesa quente" && ! stage->getOutboard (1).temCaptura();
        un.getLigar().onClick();
        const bool ligou = ligada();
        un.getLigar().onClick();
        const bool desligou = ! ligada();
        // ‹ ›: sem capturas marcadas na biblioteca, anda pelas da pasta da que lá está, e liga a unidade.
        un.getPasso (1).onClick();
        const bool seguinte = p.getOutboardFile (0) == dois && ligada();
        un.getPasso (1).onClick();
        const bool volta = p.getOutboardFile (0) == um;
        un.getPasso (-1).onClick();
        const bool anterior = p.getOutboardFile (0) == dois;
        // O menu: as capturas pelo nome, a que toca marcada; «Sem captura» tira-a.
        auto menu = stage->outboardMenu (0);
        juce::StringArray itens;
        for (juce::PopupMenu::MenuItemIterator it (menu.menu); it.next();)
            itens.add (it.getItem().text + (it.getItem().isTicked ? "*" : ""));
        const bool lista = itens.contains ("Canal de mesa quente") && itens.contains ("Fita a 15 ips*");
        menu.escolhe (100);   // a primeira da lista
        menu.escolhe (56);    // (v1.25) o Nível: +6 dB
        const bool escolheu = p.getOutboardFile (0) == um && std::abs (p.params.getRawParameterValue ("outb1_level")->load() - 7.5f) < 0.01f;
        menu.escolhe (50);
        // O Live mode: as setas não mexem; o ON / OFF sim.
        stage->setConcertMode (true);
        stage->refresh ({}, {}, {}, {});
        un.getPasso (1).onClick();
        const bool trancado = p.getOutboardFile (0) == um && un.locked;
        const bool antes = ligada();
        un.getLigar().onClick();
        const bool ligaNoLive = ligada() != antes;
        stage->setConcertMode (false);
        menu = stage->outboardMenu (0);
        menu.escolhe (1);
        stage->refresh ({}, {}, {}, {});
        const bool tirou = p.getOutboardFile (0) == juce::File() && ! un.temCaptura();
        std::printf ("      Unidade do outboard: mostra %d, liga %d, desliga %d, › %d, volta %d, ‹ %d, menu [%s] %d, escolhe %d, Live mode %d %d, sem captura %d\n",
                     (int) mostra, (int) ligou, (int) desligou, (int) seguinte, (int) volta, (int) anterior, itens.joinIntoString (" | ").toRawUTF8(), (int) lista,
                     (int) escolheu, (int) trancado, (int) ligaNoLive, (int) tirou);
        stage->outboardMenu (0).escolhe (1);
        liga (p, "outb1_estavel", 0.0f);
        menu.escolhe (100);
        const bool entraEstavel = p.params.getRawParameterValue ("outb1_estavel")->load() > 0.5f;
        verifica (mostra && ligou && desligou, "outboard no ecrã: a unidade mostra o nome da captura e o ON / OFF liga-a e desliga-a");
        verifica (seguinte && volta && anterior, "outboard no ecrã: ‹ › andam pelas capturas da pasta (em roda) e ligam a unidade");
        verifica (lista && escolheu && tirou && entraEstavel, "outboard no ecrã: o menu lista as capturas, marca a que toca, escolhe outra e tira a captura");
        verifica (trancado && ligaNoLive, "outboard no ecrã: no Live mode as setas não mexem e o ON / OFF continua a responder");

        // 4. As filas de quatro: cheia não entra mais nenhum; tirando um, o «+» aparece e o Boost entra. Abrir um pedal que está
        // fora das filas não rebenta.
        const bool cheia = ! stage->poePedal ("BOOST");
        stage->removePedal ("OCTAVER");
        stage->refresh ({}, {}, {}, {});
        const bool comMais = stage->getAddButton (0)->isVisible() && stage->filaNoEcra (0).size() == 3;
        const bool entrou = stage->poePedal ("BOOST");
        stage->refresh ({}, {}, {}, {});
        const bool outraVez = stage->filaNoEcra (0).contains ("BOOST") && ! stage->getAddButton (0)->isVisible();
        stage->abrePropriedades ("TREMOLO");
        stage->refresh ({}, {}, {}, {});
        std::printf ("      Filas de quatro: cheia %d, «+» ao tirar um %d, o Boost entra %d, cheia outra vez %d\n", (int) cheia, (int) comMais, (int) entrou, (int) outraVez);
        verifica (cheia && comMais && entrou && outraVez, "filas (v1.19): com quatro não entra mais nenhum; ao tirar um aparece o «+» e entra outro");
    }
    pasta.deleteRecursively();
}

// (v1.20) O Nível do EQ gráfico: o fader de volume à saída das bandas.
static void testaNivelDoEq (double sr, int bloco)
{
    std::printf ("\n--- v1.20: o Nível do EQ gráfico ---\n");
    // 1. No pedal: sobe e desce o que diz, com as bandas a zeros; a 0 dB o som sai igual, amostra a amostra, ao de antes.
    auto corre = [&] (float nivelDb, bool comNivel)
    {
        fx::GraphicEq eq;
        eq.prepare (sr);
        fx::GraphicEq::Gains g {};
        g[3] = 4.0f;   // (uma banda mexida, para os filtros correrem)
        std::vector<float> y ((size_t) sr);
        for (size_t i = 0; i < y.size(); ++i)
            y[i] = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * (double) i / sr);
        for (size_t pos = 0; pos < y.size(); pos += 256)
        {
            const int n = (int) juce::jmin ((size_t) 256, y.size() - pos);
            if (comNivel)
                eq.process (y.data() + pos, n, true, 2, g, nivelDb);
            else
                eq.process (y.data() + pos, n, true, 2, g);
        }
        return y;
    };
    auto energia = [] (const std::vector<float>& y)
    {
        double e = 0.0;
        for (size_t i = y.size() / 2; i < y.size(); ++i)
            e += (double) y[i] * y[i];
        return 10.0 * std::log10 (juce::jmax (1.0e-30, e));
    };
    const auto semNivel = corre (0.0f, false);
    const double base = energia (semNivel);
    const double mais = energia (corre (6.0f, true)) - base, menos = energia (corre (-9.0f, true)) - base, demais = energia (corre (40.0f, true)) - base;
    const bool igual = corre (0.0f, true) == semNivel;
    std::printf ("      Nível do EQ: +6 dB dá %+.2f, -9 dB dá %+.2f, +40 pedidos ficam em %+.2f; a 0 dB igual ao de antes %d\n", mais, menos, demais, (int) igual);
    verifica (std::abs (mais - 6.0) < 0.05 && std::abs (menos + 9.0) < 0.05 && std::abs (demais - 15.0) < 0.05 && igual,
              "EQ gráfico (v1.20): o Nível sobe e desce o volume o que diz (até ±15 dB) e a 0 dB o som sai igual, amostra a amostra");

    // 2. No processador: só com o EQ ligado; mexer nele com o som a passar não estala.
    auto volume = [&] (float eqOn, float nivel)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "geq_on", eqOn);
        liga (p, "geq_level", nivel);
        p.prepareToPlay (sr, bloco);
        juce::MidiBuffer midi;
        double e = 0.0;
        for (int b = 0; b < 300; ++b)
        {
            juce::AudioBuffer<float> buf (2, bloco);
            buf.clear();
            for (int i = 0; i < bloco; ++i)
                buf.setSample (0, i, 0.01f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * (double) (b * bloco + i) / sr));
            p.processBlock (buf, midi);
            if (b >= 150)
                for (int i = 0; i < bloco; ++i)
                    e += (double) buf.getSample (0, i) * buf.getSample (0, i);
        }
        return 10.0 * std::log10 (juce::jmax (1.0e-30, e));
    };
    const double ligado = volume (1.0f, 6.0f) - volume (1.0f, 0.0f), desligado = volume (0.0f, 6.0f) - volume (0.0f, 0.0f);
    float maiorSalto = 0.0f, saltoAntes = 0.0f;
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "geq_on", 1.0f);
        liga (p, "gate_on", 0.0f);
        p.prepareToPlay (sr, bloco);
        juce::MidiBuffer midi;
        float anterior = 0.0f;
        const int blocos = (int) (1.5 * sr / bloco);
        for (int b = 0; b < blocos; ++b)
        {
            if (b == blocos / 2)
                liga (p, "geq_level", 12.0f);
            juce::AudioBuffer<float> buf (2, bloco);
            buf.clear();
            for (int i = 0; i < bloco; ++i)
                buf.setSample (0, i, 0.02f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (double) (b * bloco + i) / sr));
            p.processBlock (buf, midi);
            for (int i = 0; i < bloco; ++i)
            {
                const float s = buf.getSample (0, i), salto = std::abs (s - anterior);
                anterior = s;
                if (b > blocos / 4 && b < blocos / 2)
                    saltoAntes = juce::jmax (saltoAntes, salto);
                else if (b >= blocos / 2)
                    maiorSalto = juce::jmax (maiorSalto, salto);
            }
        }
    }
    std::printf ("      Nível do EQ no processador: ligado %+.2f dB a +6, desligado %+.3f; de 0 a +12 dB com o som a passar, maior salto %.5f (antes %.5f, x4 = %.5f)\n",
                 ligado, desligado, maiorSalto, saltoAntes, saltoAntes * 4.0f);
    verifica (std::abs (ligado - 6.0) < 0.2 && desligado == 0.0, "EQ gráfico (v1.20): o Nível só conta com o EQ ligado");
    verifica (maiorSalto < saltoAntes * 4.3f, "EQ gráfico (v1.20): mexer no Nível com o som a passar não estala (sobe em rampa: nenhum salto maior do que o do som já a +12 dB)");

    // 3. Na gaveta: o fader está à vista com as sete e com as dez bandas, em janelas pequenas e grandes, sem tapar os outros.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        juce::StringArray problemas;
        for (const float dez : { 0.0f, 1.0f })
            for (const auto& [w, h] : { std::pair<int, int> { 1000, 660 }, { 1400, 820 }, { 2400, 1400 } })
            {
                liga (p, "geq_dez", dez);
                editor->setSize (w, h);
                stage->refresh ({}, {}, {}, {});
                stage->abrePropriedades ("EQ");
                stage->refresh ({}, {}, {}, {});
                const auto onde = juce::String (w) + "x" + juce::String (h) + (dez > 0.5f ? " (10 bandas): " : " (7 bandas): ");
                auto& painel = stage->getPainelPropriedades();
                stage::AmpKnob* nivel = nullptr;
                std::vector<stage::AmpKnob*> todos;
                for (auto* k : painel.getKnobs())
                {
                    todos.push_back (k);
                    if (k->getParamId() == "geq_level")
                        nivel = k;
                }
                if ((int) todos.size() != (dez > 0.5f ? 11 : 8))
                    problemas.add (onde + juce::String ((int) todos.size()) + " faders");
                if (nivel == nullptr || ! nivel->isVisible() || ! painel.getLocalBounds().contains (nivel->getBounds()) || ! nivel->nomeCabe() || nivel->getWidth() < 30)
                    problemas.add (onde + "o Nível não está à vista ou não cabe");
                for (size_t i = 1; i < todos.size(); ++i)
                    if (todos[i]->getBounds().reduced (1).intersects (todos[i - 1]->getBounds().reduced (1)) || todos[i]->getX() < todos[i - 1]->getX())
                        problemas.add (onde + "faders por cima uns dos outros (" + todos[i]->getName() + ")");
                if (nivel != nullptr && ! todos.empty() && nivel != todos.back())
                    problemas.add (onde + "o Nível não é o último");
            }
        for (const auto& pr : problemas)
            std::printf ("      %s\n", pr.toRawUTF8());
        verifica (problemas.isEmpty(), "EQ gráfico (v1.20): o Nível é o último fader da gaveta, à vista com 7 e com 10 bandas, de 1000 x 660 a 2400 x 1400");
    }
}

// (v1.21, pedido do utilizador: «certifica-te que o YouTube e a backing track nunca são processados pelos pedais; a única coisa a
// passar pelos amps e pedais é a guitarra») A backing track junta-se no fim de tudo, depois dos pedais, do amp, da coluna, do
// outboard, do delay, do reverb e do Output. (O YouTube nem entra no programa: toca pelo navegador, direto para o Windows.)
static void testaFaixaSemEfeitos (double sr, int bloco)
{
    std::printf ("\n--- v1.21: a backing track não passa pelos pedais, pelo amp nem pelo outboard ---\n");
    auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteFaixaSeca");
    pasta.deleteRecursively();
    const auto amp = criaModeloNam (pasta.getChildFile ("Amp.nam"), "Amp", "amp", {}, 0.7);
    const auto pedal = criaModeloNam (pasta.getChildFile ("Pedal.nam"), "Pedal", "pedal", {}, 0.8);
    const auto pre = criaModeloNam (pasta.getChildFile ("Pre.nam"), "Pre", "studio", {}, 0.6);
    // A faixa: 4 s de duas notas, à taxa do programa.
    auto som = std::make_shared<faixa::Som>();
    som->taxa = sr;
    som->nome = "Faixa de teste";
    som->dados.setSize (2, (int) (4.0 * sr));
    for (int i = 0; i < som->dados.getNumSamples(); ++i)
    {
        const double t = (double) i / sr;
        som->dados.setSample (0, i, 0.20f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * t) + 0.08f * (float) std::sin (juce::MathConstants<double>::twoPi * 1245.0 * t));
        som->dados.setSample (1, i, 0.18f * (float) std::sin (juce::MathConstants<double>::twoPi * 247.0 * t));
    }
    // Tudo o que mexe no som, ligado (menos o Synth e o Arpejador, que fazem som próprio a partir da guitarra).
    static const char* const ligados[] { "comp_on", "oct_on", "od_on", "nam_on", "boost_on", "awah_on", "geq_on", "peq_on", "chorus_on", "phaser_on",
                                         "univibe_on", "trem_on", "slicer_on", "delay_on", "reverb_on", "outb1_on", "outb2_on" };
    const int blocos = (int) (2.0 * sr / bloco);
    auto corre = [&] (bool efeitos, bool faixa, float guitarra)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);   // (o gate fechava a guitarra fraca: aqui quer-se tudo aberto)
        if (efeitos)
        {
            for (const char* id : ligados)
                liga (p, id, 1.0f);
            liga (p, "delay_mix", 60.0f);
            liga (p, "delay_fb", 70.0f);
            liga (p, "reverb_mix", 60.0f);
            liga (p, "geq7_800", 9.0f);
            liga (p, "geq_level", 6.0f);
            liga (p, "saida", -6.0f);   // o Output também não mexe na faixa
        }
        p.prepareToPlay (sr, bloco);
        if (efeitos)
        {
            juce::String erro;
            p.loadNamModel (1, amp, erro);
            p.loadCapturaOd (pedal, erro);
            p.loadOutboard (0, pre, erro);
            p.loadOutboard (1, pre, erro);
        }
        if (faixa)
        {
            p.getLeitorFaixa().poe (som);
            p.getLeitorFaixa().toca (true);
        }
        liga (p, "track_vol", 80.0f);
        std::vector<float> saida;
        saida.reserve ((size_t) (2 * blocos * bloco));
        juce::MidiBuffer midi;
        for (int b = 0; b < blocos; ++b)
        {
            juce::AudioBuffer<float> buf (2, bloco);
            buf.clear();
            for (int i = 0; i < bloco && guitarra > 0.0f; ++i)
                buf.setSample (0, i, guitarra * (float) std::sin (juce::MathConstants<double>::twoPi * 196.0 * (double) (b * bloco + i) / sr));
            p.processBlock (buf, midi);
            for (int i = 0; i < bloco; ++i)
            {
                saida.push_back (buf.getSample (0, i));
                saida.push_back (buf.getSample (1, i));
            }
        }
        return saida;
    };
    auto pico = [] (const std::vector<float>& v) { float m = 0.0f; for (const float x : v) m = juce::jmax (m, std::abs (x)); return m; };
    auto diferenca = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        float m = 0.0f;
        for (size_t i = 0; i < juce::jmin (a.size(), b.size()); ++i)
            m = juce::jmax (m, std::abs (a[i] - b[i]));
        return m;
    };
    // 1. Com a guitarra calada: a faixa sai igual, amostra a amostra, com tudo ligado e com tudo desligado.
    const auto limpa = corre (false, true, 0.0f), comTudo = corre (true, true, 0.0f);
    const bool igual = limpa == comTudo;
    // 2. Com a guitarra a tocar: o que a faixa junta ao som é só ela própria (o som com faixa menos o som sem faixa é a faixa limpa).
    const auto guitarra = corre (true, false, 0.05f), guitarraEFaixa = corre (true, true, 0.05f);
    float resto = 0.0f;
    for (size_t i = 0; i < limpa.size(); ++i)
        resto = juce::jmax (resto, std::abs (guitarraEFaixa[i] - guitarra[i] - limpa[i]));
    // (para o teste valer: a faixa ouve-se, os efeitos mexem mesmo no som da guitarra, e nada chega ao corte da saída)
    const auto guitarraSeca = corre (false, false, 0.05f);
    const bool vale = pico (limpa) > 0.1f && diferenca (guitarra, guitarraSeca) > 0.005f && pico (guitarraEFaixa) < 0.85f;
    std::printf ("      Faixa com a guitarra calada: igual com tudo ligado e desligado %d (pico %.3f); com a guitarra a tocar, o que sobra além da faixa %.2e (pico %.3f; os efeitos mexem %.3f na guitarra)\n",
                 (int) igual, pico (limpa), resto, pico (guitarraEFaixa), diferenca (guitarra, guitarraSeca));
    verifica (vale && igual, "backing track (v1.21): com a guitarra calada a faixa sai igual, amostra a amostra, com os pedais, o amp, o outboard, o delay e o reverb ligados ou desligados");
    verifica (vale && resto < 1.0e-6f, "backing track (v1.21): com a guitarra a tocar, a faixa só se soma ao som (não entra nos pedais, no amp, na coluna, no outboard nem nos ecos)");
    pasta.deleteRecursively();
}
