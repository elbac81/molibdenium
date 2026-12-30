#pragma once

// (v1.23) A qualidade dos modelos adapta-se ao processador: prevê ao carregar, desce quando não chega e volta a subir com
// folga. O custo dos modelos é dado (NamModel::custoDeTeste), para o teste não depender da máquina em que corre.
static void testaAutomatico (double sr, int bloco)
{
    juce::ignoreUnused (sr);
    const auto ficheiro = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("Tonedraw-automatico", ".xml");
    const juce::File a2 (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
    const double antes = NamModel::custoDeTeste.load();
    struct Nivel { int fases; bool lite; bool operator== (const Nivel& o) const { return fases == o.fases && lite == o.lite; } };
    auto nivel = [] (BactoneProcessor& p) { return Nivel { p.getNamOversampling (0), p.getNamA2Lite() }; };
    auto novo = [&] (double custo)
    {
        NamModel::custoDeTeste = custo;
        auto p = std::make_unique<BactoneProcessor>();
        p->setNamQualityFile (ficheiro);
        p->setPlayConfigDetails (1, 2, 48000.0, bloco);
        p->prepareToPlay (48000.0, bloco);
        return p;
    };
    juce::String erro;

    // 1. De um PC folgado a um muito lento: cada um arranca já no que aguenta, sem ter falhado antes.
    {
        bool sempreCabe = true, soDesce = true;
        double pesoAntes = 1.0e9;
        juce::String linha;
        for (double custo : { 0.03, 0.12, 0.2, 0.3, 0.6, 2.0 })
        {
            ficheiro.deleteFile();
            auto p = novo (custo);
            p->loadNamModel (0, a2, erro);
            const auto n = nivel (*p);
            const double peso = n.fases * (n.lite ? 1.0 / NamModel::fullSobreLite : 1.0);
            const double gasta = custo * peso;
            sempreCabe = sempreCabe && (gasta <= BactoneProcessor::cargaFolga || (n.fases == 1 && n.lite));
            soDesce = soDesce && peso <= pesoAntes;
            pesoAntes = peso;
            linha << juce::String (custo * 100.0, 0) << "%: " << n.fases << "x " << (n.lite ? "Lite" : "Full") << "   ";
        }
        std::printf ("      Custo de um A2 Full a 1x -> o que toca: %s\n", linha.toRawUTF8());
        verifica (sempreCabe && soDesce, "automático (v1.23): ao carregar, cada PC fica com a melhor qualidade que cabe em metade de um núcleo");
    }

    // 2. O pedal NAM e o outboard contam para a mesma conta.
    {
        ficheiro.deleteFile();
        auto p = novo (0.13);
        p->loadNamModel (0, a2, erro);
        const auto so = nivel (*p);
        liga (*p, "nam_on", 1.0f);
        p->loadCapturaOd (a2, erro);
        for (int u = 0; u < 2; ++u)
        {
            liga (*p, BactoneProcessor::outboardParam (u, "on").toRawUTF8(), 1.0f);
            p->loadOutboard (u, a2, erro);
        }
        const auto cheio = nivel (*p);
        verifica (! so.lite && cheio.lite && p->cargaPrevista (p->getNamTetoAuto(), true) <= BactoneProcessor::cargaFolga,
                  "automático (v1.23): o pedal NAM e o outboard juntam-se ao amp na conta, e tudo junto cabe");
    }

    // 3. A escolha à mão manda: nada muda sozinho.
    {
        ficheiro.deleteFile();
        auto p = novo (0.9);
        p->setNamQuality (4);
        p->setNamA2Modo (1);
        p->loadNamModel (0, a2, erro);
        verifica (nivel (*p) == Nivel { 4, false }, "automático (v1.23): com a Qualidade e o A2 escolhidos à mão, não mexe em nada");
    }

    // 3b. (v1.26) A Qualidade numa escolha só: põe as fases e o Full / Lite, vê-se qual está, fica guardada, e o peso só sobe.
    {
        ficheiro.deleteFile();
        auto p = novo (0.05);
        p->loadNamModel (0, a2, erro);
        using P = BactoneProcessor;
        const Nivel quer[] { { 0, false }, { 1, true }, { 2, true }, { 2, false }, { 4, false } };
        bool certas = p->getQualidade() == P::automatica, sobe = true, guarda = true;
        double pesoAntes = 0.0;
        for (int q = P::baixa; q < P::numQualidades; ++q)
        {
            p->setQualidade (q);
            certas = certas && p->getQualidade() == q && nivel (*p) == quer[q];
            const double peso = p->cargaDaQualidade (q);
            sobe = sobe && peso > pesoAntes && std::abs (peso - p->cargaPrevista (4, quer[q].lite)) < 1.0e-9;
            pesoAntes = peso;
            guarda = guarda && novo (0.05)->getQualidade() == q;
        }
        p->setNamQuality (1);
        const bool minha = p->getQualidade() == P::aMinha;
        p->setQualidade (P::automatica);
        verifica (certas && sobe && guarda && minha && p->getQualidade() == P::automatica && ! p->getNamA2Lite(),
                  "qualidade (v1.26): uma escolha só põe a sobreamostragem e o Full / Lite, fica guardada e diz o peso de cada uma");

        auto editor = abreEditor (*p);
        auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        palco->menuDaQualidade().escolhe (stage::StageView::idDaQualidade + P::baixa);
        const bool baixa = p->getQualidade() == P::baixa && palco->getPoupanca();
        palco->styleMenu().escolhe (stage::StageView::idDaQualidade + P::alta);
        verifica (baixa && p->getQualidade() == P::alta && ! palco->getPoupanca(),
                  "qualidade (v1.26): escolhe-se nas Opções e no medidor do DSP; a Baixa liga também a poupança, e sair dela desliga-a");
    }

    // 3c. (v1.26) O peso de cada parte: com um modelo no amp e outro no outboard, as duas contam, e juntas não passam do total.
    {
        ficheiro.deleteFile();
        auto p = novo (0.01);
        p->loadNamModel (0, a2, erro);
        liga (*p, "amp", 0.0f);
        liga (*p, "gate_on", 0.0f);
        liga (*p, BactoneProcessor::outboardParam (0, "on").toRawUTF8(), 1.0f);
        p->loadOutboard (0, a2, erro);
        processaFrase (*p, 48000.0, bloco);
        const auto partes = p->getPartesDaCarga();
        float soma = 0.0f;
        for (float q : partes)
            soma += q;
        std::printf ("      O peso de cada parte: amp %.1f %%, outboard %.1f %%, total %.1f %%\n", 100.0f * partes[BactoneProcessor::parteAmp], 100.0f * partes[BactoneProcessor::parteOutboard],
                     100.0f * p->getCargaMedia());
        auto editor = abreEditor (*p);
        const auto noMenu = dynamic_cast<BactoneEditor*> (editor.get())->getStageView()->menuDaQualidade().menu;
        verifica (opcao (noMenu, "Outboard") == stage::StageView::idDaQualidade + 9 && partes[BactoneProcessor::parteAmp] > 0.0f && partes[BactoneProcessor::parteOutboard] > 0.0f && partes[BactoneProcessor::partePedalNam] < 0.002f
                      && soma <= p->getCargaMedia() * 1.02f, "qualidade (v1.26): o menu diz o que gasta cada parte, e a soma bate certo");
    }

    // 4. Desce com o PC ocupado, volta ao topo quando ele fica livre (só com a guitarra calada), e não anda para cima e para baixo.
    {
        ficheiro.deleteFile();
        auto p = novo (0.02);
        p->loadNamModel (0, a2, erro);
        const auto topo = nivel (*p);
        int degraus = 0;
        for (int s = 0; s < 40; ++s)
            degraus += p->verificaCarga (0.9f, false) ? 1 : 0;
        const auto fundo = nivel (*p);
        for (int s = 0; s < 60; ++s)
            p->verificaCarga (0.04f, false);
        const bool esperouPeloSilencio = nivel (*p) == fundo;
        int segundos = 0;
        while (! (nivel (*p) == topo) && segundos < 300)
        {
            p->verificaCarga (0.04f, true);
            ++segundos;
        }
        std::printf ("      Topo %dx %s, desceu %d degraus até %dx %s, voltou ao topo em %d s de silêncio\n", topo.fases, topo.lite ? "Lite" : "Full",
                     degraus, fundo.fases, fundo.lite ? "Lite" : "Full", segundos);
        verifica (! topo.lite && degraus >= 2 && fundo == Nivel { 1, true } && esperouPeloSilencio && nivel (*p) == topo && segundos < 120,
                  "automático (v1.23): desce com o PC ocupado e volta ao topo com folga, com a guitarra calada");
        const int espera = p->getEsperaSubir();
        for (int s = 0; s < 3; ++s)
            p->verificaCarga (0.9f);
        verifica (p->getEsperaSubir() > espera, "automático (v1.23): uma subida que não chegou a servir faz a próxima esperar mais");
    }

    // 5. Quase sem folga, não sobe: ia falhar outra vez.
    {
        ficheiro.deleteFile();
        auto p = novo (0.02);
        p->loadNamModel (0, a2, erro);
        for (int s = 0; s < 40; ++s)
            p->verificaCarga (0.9f);
        const auto fundo = nivel (*p);
        for (int s = 0; s < 200; ++s)
            p->verificaCarga (0.4f);
        verifica (nivel (*p) == fundo, "automático (v1.23): sem folga para o degrau de cima, fica onde está");
    }

    // 5b. (v1.26) Com a média em baixo, mas com blocos a passar do tempo: uma falha isolada não mexe, três segundos em dez descem um degrau, e
    // enquanto houver falhas não se volta a subir.
    {
        ficheiro.deleteFile();
        auto p = novo (0.02);
        p->loadNamModel (0, a2, erro);
        const auto topo = nivel (*p);
        for (int s = 0; s < 60; ++s)
            p->verificaCarga (0.3f, true, s % 8 == 0);   // uma de vez em quando
        const bool ficou = nivel (*p) == topo;
        int desceuEm = 0;
        for (int s = 1; s <= 12 && desceuEm == 0; ++s)
            if (p->verificaCarga (0.3f, true, s % 3 == 0))
                desceuEm = s;
        const auto depois = nivel (*p);
        for (int s = 0; s < 100; ++s)
            p->verificaCarga (0.04f, true, s % 9 == 0);
        std::printf ("      Falhas com a média a 30 %%: desceu ao fim de %d s\n", desceuEm);
        verifica (ficou && desceuEm > 0 && desceuEm <= 9 && ! (depois == topo) && nivel (*p) == depois,
                  "automático (v1.26): desce também quando o som falha com a média em baixo, e não sobe enquanto falhar");
    }

    // 5c. (v1.26) O Synth polifónico adapta-se: com o PC ocupado desce primeiro ele, sem tocar nos modelos; com folga volta; e a Qualidade escolhida manda.
    {
        ficheiro.deleteFile();
        using P = BactoneProcessor;
        auto p = novo (0.02);
        p->loadNamModel (0, a2, erro);
        const auto topo = nivel (*p);
        for (int s = 0; s < 6; ++s)
            p->verificaCarga (0.9f);
        const bool semSynth = p->getSynthLeve() == 0;   // desligado: não é ele que pesa
        p->setQualidade (P::automatica);
        p->aplicaSomPoli (0);
        liga (*p, "synth_on", 1.0f);
        for (int s = 0; s < 3; ++s)
            p->verificaCarga (0.9f);
        const bool primeiro = p->getSynthLeve() == 1 && nivel (*p) == topo;
        for (int s = 0; s < 40; ++s)
            p->verificaCarga (0.9f);
        const bool fundo = p->getSynthLeve() == 2 && nivel (*p) == Nivel { 1, true };
        const bool guardado = novo (0.02)->getSynthLeve() == 2;
        int segundos = 0;
        for (; segundos < 600 && ! (p->getSynthLeve() == 0 && nivel (*p) == topo); ++segundos)
            p->verificaCarga (0.04f);
        p->setQualidade (P::baixa);
        bool manda = p->getSynthLeve() == 2;
        p->setQualidade (P::media);
        manda = manda && p->getSynthLeve() == 1;
        p->setQualidade (P::maxima);
        for (int s = 0; s < 20; ++s)
            p->verificaCarga (0.9f);
        manda = manda && p->getSynthLeve() == 0;
        p->setPoupanca (true);
        manda = manda && p->getSynthLeve() == 2;
        std::printf ("      Synth: sem ele %d, primeiro %d, fundo %d, guardado %d, voltou em %d s, a escolha manda %d\n", (int) semSynth, (int) primeiro, (int) fundo, (int) guardado, segundos, (int) manda);
        verifica (semSynth && primeiro && fundo && guardado && segundos < 200 && manda, "automático (v1.26): o Synth polifónico adapta-se ao processador antes dos modelos, e volta com folga");
    }

    // 6. A medida a sério: finita, positiva, e o Lite mais leve do que o Full.
    {
        NamModel::custoDeTeste = -1.0;
        auto full = NamModel::load (a2, 48000.0, 128, erro, 1, false), lite = NamModel::load (a2, 48000.0, 128, erro, 1, true);
        const double f = full != nullptr ? full->getCusto() : 0.0, l = lite != nullptr ? lite->getCusto() : 0.0;
        std::printf ("      Medido nesta máquina: A2 Full %.1f %%, Lite %.1f %% de um núcleo\n", f * 100.0, l * 100.0);
        verifica (std::isfinite (f) && l > 0.0 && f > l, "automático (v1.23): o custo de cada modelo mede-se ao carregar");
    }
    NamModel::custoDeTeste = antes;
    ficheiro.deleteFile();
}
