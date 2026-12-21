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
    std::printf ("\n--- v0.92: Overdrive, captura NAM de pedal ---\n");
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
        liga (p, "od_on", 1.0f);
        liga (p, "od_voice", (float) OD::captura);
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
        liga (p, "od_on", 1.0f);
        liga (p, "od_voice", (float) OD::captura);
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
        liga (p, "od_on", 1.0f);
        liga (p, "od_voice", (float) OD::captura);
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
        liga (p, "od_voice", (float) OD::captura);
        p.applyPendingNow();
        const int atrasoCaptura = p.getLatencySamples();
        const auto y = processaFrase (p, sr2, bloco);
        bool valido = true;
        for (int i = 0; i < y.getNumSamples(); ++i)
            valido = valido && std::isfinite (y.getSample (0, i));
        std::printf ("      Captura reamostrada (48 kHz a 44,1 kHz): atraso %d amostras (no Rato %d)\n", atrasoCaptura, atrasoRato);
        verifica (ok && valido && atrasoCaptura != atrasoRato && atrasoCaptura > 0, "captura: um modelo reamostrado atrasa o som e o programa anuncia esse atraso");
    }

    // 5. (v0.94) No modo Captura NAM os díodos não servem: o seletor deles esconde-se e volta nos outros modos.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto editor = abreEditor (p);
        editor->setSize (1400, 820);
        auto* stage = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
        stage->abrePropriedades ("OVERDRIVE");
        auto& painel = stage->getPainelPropriedades();
        auto ve = [&] (int modo)
        {
            liga (p, "od_voice", (float) modo);
            painel.refresh ({}, {});
            return painel.getSeletor2() != nullptr && painel.getSeletor2()->isVisible();
        };
        const bool normal = ve (OD::rato);
        const bool escondido = ! ve (OD::captura);
        const bool volta = ve (OD::rato);
        std::printf ("      Captura: díodos à vista no Rato %d, escondidos em Captura %d, de volta %d\n", (int) normal, (int) escondido, (int) volta);
        verifica (normal && escondido && volta, "captura (v0.94): o seletor dos díodos esconde-se no modo Captura NAM e volta nos outros");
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
        mede (OD::captura, 0, OD::tomGraveAgudo);
        mede (OD::rato, 0, OD::tomGraveAgudo);
        mede (OD::captura, 1, OD::tomDoModo);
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
                    && modo->fazMenu().getNumItems() == OD::numVoicesParam + 3 && modo2->fazMenu().getNumItems() == OD::numVoices + 2;
            modo->escolheNoMenu (OD::captura);
            painel->refresh ({}, {});
            const bool emCaptura = (int) p.params.getRawParameterValue ("od_voice")->load() == OD::captura && diodos->semEfeito() && ! drive->semEfeito();
            modo->escolheNoMenu (OD::rato);
            painel->refresh ({}, {});
            certo = certo && emCaptura && ! diodos->semEfeito() && modo2->semEfeito();
        }
        verifica (certo, "overdrive (v1.02): no painel o Modo e os Díodos são menus, e os díodos ficam esbatidos no modo Captura NAM");
    }
    pasta.deleteRecursively();
}
