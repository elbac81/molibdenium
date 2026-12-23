#pragma once

// v0.92 (F5): a captura NAM do Overdrive. Inclui-se no Teste.cpp depois do TesteCustoNam.h (usa o
// 'verifica', o 'liga', o 'processaFrase', o 'criaModeloNam' e o 'criaWaveNet'). Os modelos fazem-se
// aqui (os de pedais verdadeiros são de outras pessoas e não vão para o git).

namespace testeCaptura
{
    using OD = fx::Overdrive;

    // Uma captura falsa: multiplica por 'ganho' e atrasa 'atraso' amostras.
    struct Falsa : OD::FonteCaptura
    {
        float ganho = 1.0f;
        int atraso = 0;
        bool com = true;
        std::vector<float> anel = std::vector<float> (4096, 0.0f);
        int w = 0;
        void processa (float* x, int n) override
        {
            for (int i = 0; i < n; ++i)
            {
                anel[(size_t) w] = x[i];
                x[i] = ganho * anel[(size_t) ((w - atraso) & 4095)];
                w = (w + 1) & 4095;
            }
        }
        int latencia() const override { return atraso; }
        bool temModelo() const override { return com; }
    };

    inline std::vector<float> correCaptura (const std::vector<float>& x, double sr, int bloco, Falsa* f, float drive, float mistura = 1.0f)
    {
        OD od;
        od.prepare (sr, bloco);
        OD::Extras e;
        e.captura = f;
        e.mistura = mistura;
        auto y = x;
        for (size_t pos = 0; pos + (size_t) bloco <= y.size(); pos += (size_t) bloco)
            od.process (y.data() + pos, bloco, true, drive, 5.0f, 5.0f, OD::captura, 5.0f, 2, e);
        return y;
    }

    // A maior diferença entre y e x atrasado 'atraso', da metade em diante (depois das rampas).
    inline double difere (const std::vector<float>& y, const std::vector<float>& x, int atraso, float escala = 1.0f)
    {
        double d = 0.0;
        for (size_t i = y.size() / 2; i < y.size() - 512; ++i)
            d = juce::jmax (d, (double) std::abs (y[i] - escala * x[i - (size_t) atraso]));
        return d;
    }
}

static void testaCapturaOd (double sr, int bloco)
{
    using namespace testeCaptura;
    std::printf ("\n--- v0.92: pedal NAM (até à v1.05, a captura do Overdrive) ---\n");
    auto frase = sintetica::frase (sr);
    const std::vector<float> x (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());

    // 1. O pedal: com o Drive e o Nível a 5 a captura sai como o modelo a deixa; o Drive a 10 leva
    // +12 dB ao modelo; o som direto espera pelo atraso dela (com a Mistura a meio, os dois somam
    // certos); sem modelo passa o som direto.
    {
        Falsa um;
        const double d1 = difere (correCaptura (x, sr, bloco, &um, 5.0f), x, 0);
        Falsa meio;
        meio.ganho = 0.5f;
        const double d2 = difere (correCaptura (x, sr, bloco, &meio, 10.0f), x, 0, 0.5f * juce::Decibels::decibelsToGain (12.0f));
        Falsa atrasada;
        atrasada.atraso = 37;
        const double d3 = difere (correCaptura (x, sr, bloco, &atrasada, 5.0f, 0.5f), x, 37);
        Falsa sem;
        sem.com = false;
        const double d4 = difere (correCaptura (x, sr, bloco, &sem, 8.0f), x, 0);
        std::printf ("      Captura no pedal, maior diferença: igual %.1e, Drive 10 %.1e, atrasada 37 com Mistura a meio %.1e, sem modelo %.1e\n", d1, d2, d3, d4);
        verifica (d1 < 1.0e-4 && d2 < 1.0e-3 && d3 < 1.0e-4 && d4 < 1.0e-4,
                  "captura: o Drive é o nível que entra no modelo (+12 dB a 10), o som direto espera pelo atraso dela e sem modelo passa o som");
        OD od;
        verifica (od.getLatencia (OD::captura, 2, &atrasada) == 37 && od.getLatencia (OD::captura, 2, &sem) == 0
                  && od.getLatencia (OD::rato, 2, &atrasada) == od.getQualityLatency (2) && OD::ruidoDb (OD::captura, 10.0f) == 0.0f,
                  "captura: o atraso do pedal é o da captura no modo Captura NAM e o da Qualidade nos outros");
    }

    // 2. No processador, com um modelo NAM a sério (Linear, metade do volume, «pedal»): toca, o
    // preset guarda o ficheiro e volta a carregá-lo; sem o ficheiro neste PC o pedal passa o som.
    auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteCaptura");
    pasta.deleteRecursively();
    const auto m1 = criaModeloNam (pasta.getChildFile ("Pedal um.nam"), "Pedal um", "pedal", {}, 0.5);
    const auto m2 = criaModeloNam (pasta.getChildFile ("Pedal dois.nam"), "Pedal dois", "pedal", {}, 1.0);
    auto volume = [&] (BactoneProcessor& p) { return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr); };
    double semPedal = 0.0;
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        semPedal = volume (p);
    }
    juce::MemoryBlock estado;
    double comCaptura = 0.0, semModelo = 0.0, recarregado = 0.0;
    bool carregou = false, guardou = false;
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "nam_on", 1.0f);
        p.prepareToPlay (sr, bloco);
        semModelo = volume (p) - semPedal;
        juce::String erro;
        carregou = p.loadCapturaOd (m1, erro);
        comCaptura = volume (p) - semPedal;
        p.getStateInformation (estado);
    }
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.setStateInformation (estado.getData(), (int) estado.getSize());
        guardou = p.getCapturaOdFile() == m1;
        recarregado = volume (p) - semPedal;
    }
    double semFicheiro = 0.0;
    bool esqueceu = false;
    {
        const auto copia = pasta.getChildFile ("Que foi apagado.nam");
        m1.copyFileTo (copia);
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "nam_on", 1.0f);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        p.loadCapturaOd (copia, erro);
        juce::MemoryBlock e2;
        p.getStateInformation (e2);
        copia.deleteFile();
        BactoneProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bloco);
        q.prepareToPlay (sr, bloco);
        q.setStateInformation (e2.getData(), (int) e2.getSize());
        esqueceu = q.getCapturaOdFile() == juce::File();
        semFicheiro = volume (q) - semPedal;
    }
    std::printf ("      Captura no processador (dB contra o som sem pedal): sem modelo %+.1f, modelo a metade %+.1f, do preset %+.1f, sem o ficheiro %+.1f\n",
                 semModelo, comCaptura, recarregado, semFicheiro);
    verifica (carregou && std::abs (semModelo) < 0.5 && std::abs (comCaptura + 6.0) < 1.0 && std::abs (semFicheiro) < 0.5,
              "captura: um modelo NAM de pedal toca no lugar do circuito (metade do volume: -6 dB) e sem modelo o pedal passa o som");
    verifica (guardou && std::abs (recarregado - comCaptura) < 0.3 && esqueceu,
              "captura: o preset guarda o ficheiro e volta a carregá-lo; sem o ficheiro neste PC fica sem captura");

    // 3. Trocar de captura com o som a passar não estala (40 ms de crossfade entre os dois modelos).
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "nam_on", 1.0f);
        liga (p, "gate_on", 0.0f);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        p.loadCapturaOd (m1, erro);
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        float anterior = 0.0f, saltoAntes = 0.0f, saltoTroca = 0.0f;
        const int blocos = (int) (1.5 * sr / bloco);
        for (int b = 0; b < blocos; ++b)
        {
            if (b == blocos / 2)
                p.loadCapturaOd (m2, erro);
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
                else if (b >= blocos / 2 && b < blocos / 2 + 8)
                    saltoTroca = juce::jmax (saltoTroca, salto);
            }
        }
        std::printf ("      Captura, maior salto entre amostras: antes %.4f, ao trocar de modelo %.4f\n", saltoAntes, saltoTroca);
        verifica (p.getCapturaOdFile() == m2 && saltoTroca < 2.2f * saltoAntes, "captura: trocar de modelo com o som a passar não estala");
    }

    // 4. Um modelo de 48 kHz a 44,1 kHz é reamostrado e atrasa: o programa anuncia esse atraso no
    // modo Captura NAM (e o da Qualidade nos outros modos).
    {
        const auto wn = testeCustoNam::criaWaveNet (pasta.getChildFile ("Pedal WaveNet.nam"), testeCustoNam::arquiteturaA1 (4, 2, 2, false));
        const double sr2 = 44100.0;
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr2, bloco);
        liga (p, "od_on", 1.0f);
        liga (p, "od_voice", (float) OD::rato);
        p.prepareToPlay (sr2, bloco);
        const int atrasoRato = p.getLatencySamples();
        juce::String erro;
        const bool ok = p.loadCapturaOd (wn, erro);
        p.applyPendingNow();
        const int atrasoCaptura = p.getLatencySamples();
        const auto y = processaFrase (p, sr2, bloco);
        bool valido = true;
        for (int i = 0; i < y.getNumSamples(); ++i)
            valido = valido && std::isfinite (y.getSample (0, i));
        std::printf ("      Captura reamostrada (48 kHz a 44,1 kHz): atraso %d amostras (no Rato %d)\n", atrasoCaptura, atrasoRato);
        verifica (ok && valido && atrasoCaptura > atrasoRato, "captura: um modelo reamostrado atrasa o som e o programa anuncia esse atraso");
    }

    // 5. (v1.06) Os estados, patches e presets de antes, com a captura como modo do Overdrive: abrem com o pedal NAM ligado e com
    // os mesmos valores; o Overdrive fica desligado (ou com o segundo andar, se o havia).
    {
        auto deAntes = [&] (std::vector<std::pair<const char*, float>> valores, const char* ordemFrente = nullptr, const char* naFila = nullptr)
        {
            BactoneProcessor p;
            juce::String erro;
            p.loadCapturaOd (m1, erro);
            auto t = p.params.copyState();
            for (int i = t.getNumChildren(); --i >= 0;)
                if (t.getChild (i).getProperty ("id").toString().startsWith ("nam_"))
                    t.removeChild (i, nullptr);
            for (const auto& [id, v] : valores)
                t.getChildWithProperty ("id", id).setProperty ("value", v, nullptr);
            t.setProperty ("ordemV", 2, nullptr);
            if (ordemFrente != nullptr)
                t.setProperty ("ordemFrente", ordemFrente, nullptr);
            t.setProperty ("naFila", naFila != nullptr ? naFila : "COMPRESSOR,OCTAVER,OVERDRIVE,BOOST,EQ,DELAY", nullptr);
            juce::MemoryBlock m;
            juce::AudioProcessor::copyXmlToBinary (*t.createXml(), m);
            return m;
        };
        auto abre = [&] (BactoneProcessor& p, const juce::MemoryBlock& m)
        {
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            p.setStateInformation (m.getData(), (int) m.getSize());
        };
        auto v = [] (BactoneProcessor& p, const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto perto = [] (float a, float b) { return std::abs (a - b) < 0.02f * juce::jmax (1.0f, std::abs (b)); };

        BactoneProcessor a, b, c, d, e;
        abre (a, deAntes ({ { "od_on", 1.0f }, { "od_voice", 15.0f }, { "od_drive", 7.0f }, { "od_level", 4.0f }, { "od_mix", 80.0f },
                            { "od_hicut", 6000.0f }, { "od_bright", 6.0f }, { "od_tone", 9.0f } }));
        const bool valores = v (a, "nam_on") > 0.5f && v (a, "od_on") < 0.5f && v (a, "od_voice") < 0.5f && perto (v (a, "nam_drive"), 7.0f)
                             && perto (v (a, "nam_level"), 4.0f) && perto (v (a, "nam_mix"), 80.0f) && perto (v (a, "nam_hicut"), 6000.0f)
                             && perto (v (a, "nam_bright"), 6.0f) && perto (v (a, "nam_tone"), 5.0f) && a.getCapturaOdFile() == m1
                             && a.getNaFila (0).joinIntoString (",") == "COMPRESSOR,OCTAVER,OVERDRIVE,PEDAL NAM,BOOST";
        // O som é o do motor de sempre com aqueles valores.
        juce::AudioBuffer<float> entrada (1, (int) sr);
        entrada.copyFrom (0, 0, frase, 0, 0, entrada.getNumSamples());
        BactoneProcessor direto;
        direto.setPlayConfigDetails (1, 2, sr, bloco);
        direto.prepareToPlay (sr, bloco);
        juce::String erro;
        direto.loadCapturaOd (m1, erro);
        for (const auto& [id, x] : { std::pair<const char*, float> { "nam_on", 1.0f }, { "nam_drive", 7.0f }, { "nam_level", 4.0f }, { "nam_mix", 80.0f },
                                     { "nam_hicut", 6000.0f }, { "nam_bright", 6.0f } })
            liga (direto, id, x);
        // Um segundo andar em série (o Rato depois da captura): fica no Overdrive, a seguir ao pedal NAM.
        abre (b, deAntes ({ { "od_on", 1.0f }, { "od_voice", 15.0f }, { "od_stack", 1.0f }, { "od_voice2", 6.0f }, { "od_drive2", 8.0f } }));
        const auto ordemB = b.getPedalOrder (0);
        const bool andares = v (b, "nam_on") > 0.5f && v (b, "od_on") > 0.5f && perto (v (b, "od_voice"), 6.0f) && perto (v (b, "od_drive"), 8.0f)
                             && v (b, "od_stack") < 0.5f && ordemB.indexOf ("PEDAL NAM") + 1 == ordemB.indexOf ("OVERDRIVE");
        // O Overdrive mudado de sítio: o pedal NAM vai para ao lado dele. Com a captura desligada, desligado.
        abre (c, deAntes ({ { "od_on", 0.0f }, { "od_voice", 15.0f } }, "OVERDRIVE,COMPRESSOR,OCTAVER,BOOST"));
        const bool lugar = v (c, "nam_on") < 0.5f && v (c, "od_on") < 0.5f && c.getPedalOrder (0).joinIntoString (",").startsWith ("OVERDRIVE,PEDAL NAM,COMPRESSOR");
        // Sem captura: o Overdrive fica como estava; e uma fila cheia não ganha mais um.
        abre (d, deAntes ({ { "od_on", 1.0f }, { "od_voice", 6.0f }, { "od_drive", 3.0f } }, nullptr, "COMPRESSOR,OCTAVER,OVERDRIVE,BOOST,AUTO-WAH,PITCH,EQ"));
        const bool intacto = v (d, "nam_on") < 0.5f && v (d, "od_on") > 0.5f && perto (v (d, "od_voice"), 6.0f) && perto (v (d, "od_drive"), 3.0f)
                             && ! d.getNaFila (0).contains ("PEDAL NAM");
        // Um estado de agora, com o pedal tirado da fila, não o ganha outra vez.
        a.setNaFila ("PEDAL NAM", false);
        liga (a, "nam_on", 0.0f);
        juce::MemoryBlock m;
        a.getStateInformation (m);
        abre (e, m);
        const bool fica = ! e.getNaFila (0).contains ("PEDAL NAM");
        std::printf ("      Patches de antes: valores %d, dois andares %d, lugar %d, sem captura %d, tirado fica tirado %d\n",
                     (int) valores, (int) andares, (int) lugar, (int) intacto, (int) fica);
        verifica (valores && andares && lugar && intacto && fica,
                  "pedal NAM: um patch de antes com a captura no Overdrive abre com o pedal NAM no mesmo sítio e com os mesmos valores");
    }

    // 6. (v1.06) Os dois tocam ao mesmo tempo, e o Igualar volume do pedal NAM acerta o Nível dele.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        juce::String erro;
        p.loadCapturaOd (m1, erro);
        liga (p, "nam_on", 1.0f);
        const double soNam = volume (p);
        liga (p, "nam_on", 0.0f);
        liga (p, "od_on", 1.0f);
        liga (p, "od_voice", (float) OD::rato);
        const double soOd = volume (p);
        liga (p, "nam_on", 1.0f);
        const double osDois = volume (p);
        liga (p, "od_on", 0.0f);
        p.igualarNam.pede();
        for (int k = 0; k < 12 && p.igualarNam.estado.load() < 2; ++k)
            processaFrase (p, sr, bloco);
        p.applyPendingNow();
        const double igualado = volume (p) - semPedal;
        std::printf ("      Pedal NAM %.1f dB, Overdrive %.1f, os dois %.1f; volume igualado a %+.1f dB do som sem pedal (Nível %.2f)\n",
                     soNam, soOd, osDois, igualado, p.params.getRawParameterValue ("nam_level")->load());
        verifica (std::abs (osDois - soOd + 6.0) < 1.0 && std::abs (igualado) < 1.0 && p.params.getRawParameterValue ("od_level")->load() == 5.0f,
                  "pedal NAM: toca ao mesmo tempo que o Overdrive, e o Igualar volume acerta só o Nível dele");
    }

    // 7. (v1.06) As gavetas: o pedal NAM com a caixa do modelo e quatro botões; o Overdrive com o Modo e os Díodos em menus, sem captura.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        const auto nam = pastaJanela().getChildFile ("NAM");
        const auto um = criaModeloNam (nam.getChildFile ("Pedal A.nam"), "Pedal A", "pedal"), dois = criaModeloNam (nam.getChildFile ("Pedal B.nam"), "Pedal B", "pedal");
        criaModeloNam (nam.getChildFile ("Amp.nam"), "Um amp", "amp");
        auto& painel = stage->getPainelPropriedades();
        juce::String problemas;
        for (const auto& [w, h] : { std::pair<int, int> { 1000, 660 }, { 1400, 820 }, { 1600, 940 }, { 2400, 1400 } })
        {
            editor->setSize (w, h);
            for (const char* id : { "COMPRESSOR", "ARPEJO", "REVERB", "TREMOLO", "BOOST", "PEDAL NAM", "OVERDRIVE" })   // (o Overdrive em último: vê-se a seguir)
            {
                liga (p, "reverb_mode", 3.0f);   // (a Mola é o modo com mais botões)
                stage->abrePropriedades (id);
                painel.refresh ({}, {});
                std::vector<juce::Component*> pecas { &painel.getLigar() };
                for (int i = 0; i < painel.getNumAcoes(); ++i)
                    pecas.push_back (painel.getAcao (i));
                for (juce::Component* x : std::initializer_list<juce::Component*> { painel.getVisorNam(), painel.getSeletor(), painel.getSeletor2() })
                    if (x != nullptr)
                        pecas.push_back (x);
                for (auto* k : painel.getKnobs())
                    if (k->isVisible())   // (o arpejador tem duas páginas nas janelas estreitas)
                        pecas.push_back (k);
                for (size_t i = 0; i < pecas.size(); ++i)
                {
                    if (! painel.getLocalBounds().contains (pecas[i]->getBounds()) || pecas[i]->getWidth() < 40 || pecas[i]->getHeight() < 18)
                        problemas << id << " " << w << ": peça " << (int) i << " em " << pecas[i]->getBounds().toString() << "; ";
                    for (size_t j = i + 1; j < pecas.size(); ++j)
                        if (pecas[i]->getBounds().reduced (3).intersects (pecas[j]->getBounds().reduced (3)))
                            problemas << id << " " << w << ": " << (int) i << " por cima de " << (int) j << "; ";
                }
            }
        }
        const bool od = painel.getSeletor() != nullptr && painel.getSeletor2() != nullptr && ! painel.getSeletor()->grupos.empty() && ! painel.getSeletor2()->grupos.empty()
                        && painel.getNumAcoes() == 2 && painel.getVisorNam() == nullptr;
        // (v1.08) Os botões que existiam e não se viam: Reverb, Tremolo e Boost. A Tensão só com a Mola.
        auto tem = [&] (const char* id, const juce::StringArray& quais)
        {
            stage->abrePropriedades (id);
            painel.refresh ({}, {});
            const auto ids = painel.getKnobIds();
            return std::all_of (quais.begin(), quais.end(), [&ids] (const auto& q) { return ids.contains (q); });
        };
        const bool vistos = tem ("REVERB", { "reverb_tom", "reverb_duck", "reverb_width", "reverb_tensao" }) && tem ("TREMOLO", { "trem_modo" }) && tem ("BOOST", { "boost_graves" });
        liga (p, "reverb_mode", 0.0f);
        const bool semMola = tem ("REVERB", { "reverb_tom" }) && ! painel.getKnobIds().contains ("reverb_tensao") && ! painel.getKnobIds().contains ("reverb_oitava");
        liga (p, "reverb_mode", 5.0f);   // o Shimmer tem o botão dele
        painel.refresh ({}, {});
        const bool shimmer = painel.getKnobIds().contains ("reverb_oitava") && ! painel.getKnobIds().contains ("reverb_tensao");
        const bool arpejador = tem ("ARPEJO", { "arp_wave", "arp_tone", "arp_attacks" });
        stage->abrePropriedades ("REVERB");
        liga (p, "reverb_mode", 3.0f);
        painel.refresh ({}, {});
        const bool comMola = painel.getKnobIds().contains ("reverb_tensao");
        std::printf ("      Gavetas: botões à vista %d, Tensão só com a Mola %d%d\n", (int) vistos, (int) semMola, (int) comMola);
        verifica (shimmer && arpejador, "gavetas: o Shimmer tem o botão dele, e o Arpejador o Som, o Tom e os Ataques");
        verifica (vistos && semMola && comMola, "gavetas: o Reverb (Tom, Ducking, Largura, Tensão), o Tremolo (Modo) e o Boost (Graves) têm os botões à vista");
        stage->abrePropriedades ("PEDAL NAM");
        const bool quatro = painel.getKnobIds().joinIntoString (",") == "nam_drive,nam_tone,nam_level,nam_mix" && painel.getVisorNam() != nullptr;
        painel.getVisorNam()->onStep (1);
        const bool primeiro = p.getCapturaOdFile() == um && p.params.getRawParameterValue ("nam_on")->load() > 0.5f;
        painel.getVisorNam()->onStep (1);
        const bool segundo = p.getCapturaOdFile() == dois;
        painel.getVisorNam()->onStep (1);
        const bool volta = p.getCapturaOdFile() == um;
        painel.refresh ({}, {});
        stage->refresh ({}, {}, {}, {});   // (v1.08) no quadrado, o nome do modelo por baixo do do pedal
        const bool nome = painel.getVisorNam()->caraSub == "Pedal A" && stage->getPill ("PEDAL NAM")->getModelo() == "Pedal A" && stage->getPill ("BOOST")->getModelo().isEmpty();
        liga (p, "nam_hicut", 6000.0f);
        painel.refresh ({}, {});
        const bool aparece = painel.getKnobIds().contains ("nam_hicut");
        std::printf ("      Gavetas: Overdrive %d; pedal NAM %d, setas %d%d%d, nome %d, botão de um patch de antes %d; problemas: %s\n", (int) od, (int) quatro,
                     (int) primeiro, (int) segundo, (int) volta, (int) nome, (int) aparece, problemas.isEmpty() ? "nenhum" : problemas.toRawUTF8());
        verifica (od && quatro && primeiro && segundo && volta && nome && aparece && problemas.isEmpty(),
                  "pedal NAM, Overdrive e as outras gavetas mexidas: têm o que devem, sem nada cortado nem por cima, de 1000 a 2400 px");
    }
    pasta.deleteRecursively();
}

// (v1.02) O painel inteiro do Overdrive: os menus e os botões esbatidos. BactoneTeste --od-painel corre só isto.
void testaPainelOd (double sr, int bloco)
{
    using namespace testeCaptura;
    const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste painel OD");
    pasta.deleteRecursively();
    const auto m1 = criaModeloNam (pasta.getChildFile ("Pedal um.nam"), "Pedal um", "pedal", {}, 0.5);
    // 1. Os botões do Overdrive que o painel mostra esbatidos são os que não mudam o som, e só
    // esses: mede-se cada um, em cada modo, nos valores todos (os de escolha) ou nos extremos (menos de -80 dB não conta).
    {
        const char* const ids[] { "od_diode", "od_series", "od_clip", "od_opamp", "od_tonetype", "od_tonebass", "od_tone", "od_bass", "od_tight",
                                  "od_lows", "od_gain", "od_supply", "od_quality", "od_mid", "od_mid_freq", "od_bright", "od_hicut", "od_cleanlo",
                                  "od_drive", "od_level", "od_mix", "od_voice2", "od_drive2", "od_solo_db" };
        const auto curta = [&]
        {
            const auto frase = sintetica::frase (sr);
            juce::AudioBuffer<float> b (1, (int) (sr * 0.25));
            b.copyFrom (0, 0, frase, 0, 0, b.getNumSamples());
            return b;
        }();
        juce::StringArray erros;
        int esbatidos = 0, medidos = 0;
        auto mede = [&] (int modo, int andares, int tom)
        {
            auto som = [&] (const char* id, float v01, bool& sem)
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "od_on", 1.0f);
                liga (p, "od_drive", 8.0f);
                liga (p, "od_mid", 7.0f);
                liga (p, "od_voice", (float) modo);
                liga (p, "od_stack", (float) andares);
                liga (p, "od_voice2", (float) OD::suave);
                liga (p, "od_tonetype", (float) tom);
                if (id != nullptr)
                {
                    sem = p.odSemEfeito (id);
                    p.params.getParameter (id)->setValueNotifyingHost (v01);
                }
                juce::String erro;
                p.loadCapturaOd (m1, erro);
                p.prepareToPlay (sr, bloco);
                return processaDI (p, curta, bloco);
            };
            bool nada = false;
            for (const auto* id : ids)
            {
                std::vector<float> valores { 0.0f, 1.0f };
                BactoneProcessor q;
                if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (q.params.getParameter (id)))
                {
                    valores.clear();
                    for (int k = 0; k < c->choices.size(); ++k)
                        valores.push_back (c->convertTo0to1 ((float) k));
                }
                bool sem = false;
                const auto primeiro = som (id, valores[0], sem);
                float dif = 0.0f;
                for (size_t k = 1; k < valores.size() && dif < 1.0e-4f; ++k)
                {
                    const auto y = som (id, valores[k], nada);
                    for (int i = 0; i < y.getNumSamples(); ++i)
                        dif = juce::jmax (dif, std::abs (y.getSample (0, i) - primeiro.getSample (0, i)));
                }
                ++medidos;
                esbatidos += sem ? 1 : 0;
                if (sem != (dif < 1.0e-4f))
                    erros.add (juce::String (id) + " no modo " + juce::String (modo) + "/" + juce::String (andares) + "/" + juce::String (tom)
                               + (sem ? " muda o som e está esbatido" : " não muda o som e não está esbatido") + " (" + juce::String (dif, 7) + ")");
            }
        };
        for (int modo = 0; modo < OD::numVoicesParam; ++modo)
            mede (modo, 0, OD::tomDoModo);
        mede (OD::rato, 0, OD::tomGraveAgudo);
        mede (OD::suave, 1, OD::tomDoModo);
        std::printf ("      Overdrive: %d botões medidos, %d esbatidos; erros: %s\n", medidos, esbatidos,
                     erros.isEmpty() ? "nenhum" : erros.joinIntoString ("\n        ").toRawUTF8());
        verifica (erros.isEmpty(), "overdrive (v1.02): os botões esbatidos no painel são os que não mudam o som, em cada modo");
    }
    // 2. No painel inteiro, o Modo, o Modo 2 e os Díodos são menus (com os grupos), e em Captura os díodos ficam esbatidos.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->openPanel ("OVERDRIVE");
        auto* painel = stage->getPanel();
        auto cartao = [&] (const juce::String& id) -> stage::ParamCard*
        {
            for (int i = 0; painel != nullptr && i < painel->getNumCards(); ++i)
                if (painel->getCard (i)->learnId == id)
                    return painel->getCard (i);
            return nullptr;
        };
        auto *modo = cartao ("od_voice"), *modo2 = cartao ("od_voice2"), *diodos = cartao ("od_diode"), *drive = cartao ("od_drive");
        bool certo = modo != nullptr && modo2 != nullptr && diodos != nullptr && drive != nullptr;
        if (certo)
        {
            certo = modo->eMenu() && modo2->eMenu() && diodos->eMenu() && ! drive->eMenu()
                    && modo->fazMenu().getNumItems() == OD::numVoicesParam + 2 && modo2->fazMenu().getNumItems() == OD::numVoices + 2;
            modo->escolheNoMenu (OD::suave);
            painel->refresh ({}, {});
            const bool semDiodos = (int) p.params.getRawParameterValue ("od_voice")->load() == OD::suave && diodos->semEfeito() && ! drive->semEfeito();
            modo->escolheNoMenu (OD::rato);
            painel->refresh ({}, {});
            certo = certo && semDiodos && ! diodos->semEfeito() && modo2->semEfeito();
        }
        verifica (certo, "overdrive (v1.02): no painel o Modo e os Díodos são menus, e os díodos ficam esbatidos num modo que não os usa");
    }
    pasta.deleteRecursively();
}
