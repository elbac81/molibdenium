#pragma once

// v1.03: à procura de estalos. Um tom puro e contínuo (110 Hz) passa por um amp limpo; mexe-se num só parâmetro
// de cada vez (interruptores, botões de uma ponta à outra, modos), e troca-se de canal, de patch, de modelo, de
// captura e de IR. Um estalo é energia nos agudos (acima dos 5 kHz) só no instante da troca: compara-se com a
// que já lá estava antes e com a que fica depois (um fuzz tem agudos, mas tem-nos sempre). Tudo ao mesmo tempo que
// se toca, como num concerto. BactoneTeste --estalos lista tudo; inclui-se depois do TesteVolumes.h.

namespace testeEstalos
{
    struct Caso { juce::String nome; double nivelDb = -200.0, acimaDb = 0.0; };   // o pico da troca (dBFS) e quanto passa do resto

    // Os que não são para ouvir contínuos: tocam por si (metrónomo), mandam recados ou só mostram.
    inline bool fora (const juce::String& id)
    {
        static const juce::StringArray ids { "met_on", "met_bpm", "met_level", "nam_next", "nam_prev", "loop_btn", "loop_1btn", "loop_half", "loop_level", "midi_clock",
                                             "pc_out", "pc_channel", "per_channel", "combo", "tuner_ref", "tuner_tuning", "expr", "expr_mode", "expr_invert",
                                             "expr_target", "expr_min", "expr_max", "oct_down_key", "oct_up_key", "amp",
                                             "fuzz_quality" };   // (o Fuzz saiu na v0.49)
        return ids.contains (id) || id.startsWith ("patch_") || id.startsWith ("arp_passo") || id.startsWith ("loop_");
    }
}

static std::vector<testeEstalos::Caso> procuraEstalos (double sr, int bloco)
{
    using namespace testeEstalos;
    const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteEstalos");
    pasta.deleteRecursively();
    pasta.createDirectory();
    const auto limpo = criaModeloNam (pasta.getChildFile ("Limpo.nam"), "Limpo", "amp", {}, 0.8);
    const auto outro = criaModeloNam (pasta.getChildFile ("Outro.nam"), "Outro", "amp", {}, -0.5);
    const auto nano = testeCustoNam::criaWaveNet (pasta.getChildFile ("Nano.nam"), testeCustoNam::arquiteturaA1 (4, 2, 2, false));
    const auto pedal = criaModeloNam (pasta.getChildFile ("Pedal.nam"), "Pedal", "pedal", {}, 0.5);
    auto criaIr = [&] (const char* nome, float corte)
    {
        juce::AudioBuffer<float> ir (1, 1024);
        ir.clear();
        ir.setSample (0, 0, 1.0f);
        juce::dsp::IIR::Filter<float> f;
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, corte);
        for (int i = 0; i < ir.getNumSamples(); ++i)
            ir.setSample (0, i, f.processSample (ir.getSample (0, i)));
        gravaWav (pasta.getChildFile (nome), ir, sr);
        return pasta.getChildFile (nome);
    };
    const auto ir1 = criaIr ("a.wav", 4000.0f), ir2 = criaIr ("b.wav", 2000.0f);

    std::vector<Caso> casos;
    juce::String erro;
    // Um processador novo por grupo (pedal), para um não sujar o outro.
    auto grupo = [&] (const std::function<void (BactoneProcessor&)>& prepara,
                      const std::vector<std::pair<juce::String, std::function<void (BactoneProcessor&)>>>& acoes)
    {
        BactoneProcessor p;
        p.setNamQualityFile (pasta.getChildFile ("Qualidade.xml"));
        p.setNamQuality (1);
        p.presets.setFolder (pasta.getChildFile ("Presets"));
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        for (int a = 0; a < 3; ++a)
        {
            p.loadNamModel (a, a == 0 ? limpo : a == 1 ? outro : nano, erro);
            p.loadImpulseResponse (a, ir1);
        }
        prepara (p);
        using C = juce::dsp::IIR::Coefficients<float>;
        juce::dsp::IIR::Filter<float> alto[2][2];
        for (auto& c : alto)
        {
            c[0].coefficients = C::makeHighPass (sr, 5000.0f, 0.541f);
            c[1].coefficients = C::makeHighPass (sr, 5000.0f, 1.307f);
        }
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        double fase = 0.0;
        // O pico dos agudos nos próximos 'segundos'.
        auto toca = [&] (double segundos)
        {
            float pico = 0.0f;
            for (int b = 0, n = (int) std::ceil (segundos * sr / bloco); b < n; ++b)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i, fase += juce::MathConstants<double>::twoPi * 110.0 / sr)
                    buf.setSample (0, i, (float) (0.15 * std::sin (fase)));
                p.processBlock (buf, midi);
                midi.clear();
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < bloco; ++i)
                        pico = juce::jmax (pico, std::abs (alto[c][1].processSample (alto[c][0].processSample (buf.getSample (c, i)))));
            }
            return pico;
        };
        toca (0.5);
        juce::Thread::sleep (30);   // a Convolution prepara a IR noutra thread
        toca (0.8);
        for (const auto& [nome, faz] : acoes)
        {
            const float antes = toca (0.25);
            faz (p);
            p.applyPendingNow();
            const float troca = toca (0.12);
            toca (0.25);
            const float depois = toca (0.25);
            const float resto = juce::jmax (antes, depois, 1.0e-6f);
            casos.push_back ({ nome, juce::Decibels::gainToDecibels ((double) troca, -200.0), juce::Decibels::gainToDecibels ((double) (troca / resto), -200.0) });
        }
    };
    auto poe = [] (const juce::String& id, float v) { return [id, v] (BactoneProcessor& p) { p.params.getParameter (id)->setValueNotifyingHost (v); }; };

    // Os parâmetros, pedal a pedal: ligar, cada botão de uma ponta à outra e de volta, desligar.
    std::map<juce::String, juce::StringArray> porPedal;
    std::map<juce::String, float> deOrigem;
    {
        BactoneProcessor p;
        for (auto* q : p.getParameters())
            if (auto* comId = dynamic_cast<juce::AudioProcessorParameterWithID*> (q); comId != nullptr && ! fora (comId->paramID))
            {
                const auto dono = comId->paramID.upToFirstOccurrenceOf ("_", false, false);
                porPedal[p.params.getParameter (dono + "_on") != nullptr ? dono : juce::String ("amp")].add (comId->paramID);
                deOrigem[comId->paramID] = q->getValue();
            }
    }
    for (const auto& [dono, ids] : porPedal)
    {
        std::vector<std::pair<juce::String, std::function<void (BactoneProcessor&)>>> acoes;
        const auto liga = dono + "_on";
        const bool jaLigado = deOrigem.count (liga) > 0 && deOrigem[liga] > 0.5f;
        if (dono != "amp" && ! jaLigado)
            acoes.push_back ({ liga + " ligar", poe (liga, 1.0f) });
        for (const auto& id : ids)
            if (id != liga)
            {
                const float origem = deOrigem[id], longe = origem < 0.5f ? 1.0f : 0.0f;
                acoes.push_back ({ id + " " + juce::String (origem, 2) + " -> " + juce::String (longe, 0), poe (id, longe) });
                acoes.push_back ({ id + " " + juce::String (longe, 0) + " -> " + juce::String (origem, 2), poe (id, origem) });
            }
        if (dono != "amp")
        {
            acoes.push_back ({ liga + " desligar", poe (liga, 0.0f) });
            if (jaLigado)
                acoes.push_back ({ liga + " ligar", poe (liga, 1.0f) });
        }
        grupo ([] (BactoneProcessor&) {}, acoes);
    }

    // As trocas grandes: canal, patch, modelo, captura, IR.
    grupo ([&] (BactoneProcessor& p)
           {
               p.savePatch (0, "Limpo");
               liga (p, "od_on", 1.0f);
               liga (p, "delay_on", 1.0f);
               liga (p, "reverb_on", 1.0f);
               liga (p, "chorus_on", 1.0f);
               p.savePatch (1, "Com pedais");
               p.loadPatch (0);
           },
           { { "canal 1 -> 2", [] (BactoneProcessor& p) { liga (p, "amp", 1.0f); } },
             { "canal 2 -> 3", [] (BactoneProcessor& p) { liga (p, "amp", 2.0f); } },
             { "canal 3 -> 1", [] (BactoneProcessor& p) { liga (p, "amp", 0.0f); } },
             { "patch 1 -> 2", [] (BactoneProcessor& p) { p.loadPatch (1); } },
             { "patch 2 -> 1", [] (BactoneProcessor& p) { p.loadPatch (0); } },
             { "modelo: outro", [&] (BactoneProcessor& p) { p.loadNamModel (0, nano, erro); } },
             { "modelo: de volta", [&] (BactoneProcessor& p) { p.loadNamModel (0, limpo, erro); } },
             { "modelo: tirar", [&] (BactoneProcessor& p) { p.clearNamModel (0); } },
             { "modelo: pôr", [&] (BactoneProcessor& p) { p.loadNamModel (0, limpo, erro); } },
             { "IR: outra", [&] (BactoneProcessor& p) { p.loadImpulseResponse (0, ir2); } },
             { "IR: tirar", [&] (BactoneProcessor& p) { p.clearImpulseResponse (0); } },
             { "IR: pôr", [&] (BactoneProcessor& p) { p.loadImpulseResponse (0, ir1); } } });
    grupo ([&] (BactoneProcessor& p)
           {
               liga (p, "od_voice", (float) fx::Overdrive::captura);
               p.loadCapturaOd (pedal, erro);
           },
           { { "captura: ligar", [] (BactoneProcessor& p) { liga (p, "od_on", 1.0f); } },
             { "captura: outra", [&] (BactoneProcessor& p) { p.loadCapturaOd (nano, erro); } },
             { "captura: de volta", [&] (BactoneProcessor& p) { p.loadCapturaOd (pedal, erro); } },
             { "captura: tirar", [] (BactoneProcessor& p) { p.clearCapturaOd(); } },
             { "captura: pôr", [&] (BactoneProcessor& p) { p.loadCapturaOd (pedal, erro); } },
             { "captura: desligar", [] (BactoneProcessor& p) { liga (p, "od_on", 0.0f); } } });
    grupo ([] (BactoneProcessor&) {},
           { { "looper: gravar", [] (BactoneProcessor& p) { p.looper.press(); } },
             { "looper: tocar", [] (BactoneProcessor& p) { p.looper.press(); } },
             { "looper: por cima", [] (BactoneProcessor& p) { p.looper.press(); } },
             { "looper: tocar outra vez", [] (BactoneProcessor& p) { p.looper.press(); } },
             { "looper: desfazer", [] (BactoneProcessor& p) { p.looper.undo(); } },
             { "looper: parar", [] (BactoneProcessor& p) { p.looper.stop(); } },
             { "looper: apagar", [] (BactoneProcessor& p) { p.looper.clear(); } } });
    pasta.deleteRecursively();
    return casos;
}

static void testaEstalos (double sr, int bloco, bool tudo)
{
    std::printf ("\n--- v1.03: estalos nas trocas ---\n");
    auto casos = procuraEstalos (sr, bloco);
    // Um estalo: passa do que lá estava e ouve-se (o tom sai a uns -15 dBFS).
    constexpr double limiteDb = -50.0, margemDb = 6.0;
    std::sort (casos.begin(), casos.end(), [] (const auto& a, const auto& b) { return a.nivelDb > b.nivelDb; });
    int estalos = 0;
    for (const auto& c : casos)
        if (const bool mau = c.nivelDb > limiteDb && c.acimaDb > margemDb; mau || (tudo && c.acimaDb > margemDb && c.nivelDb > -80.0))
        {
            estalos += mau ? 1 : 0;
            std::printf ("      %s %-34s %6.1f dBFS, %5.1f dB acima do resto\n", mau ? "ESTALO" : "      ", c.nome.toRawUTF8(), c.nivelDb, c.acimaDb);
        }
    std::printf ("      %d trocas, %d estalos\n", (int) casos.size(), estalos);
    verifica (casos.size() > 300 && estalos == 0, "estalos (v1.03): nenhuma troca nem nenhum botão estala com um tom limpo a passar");
}
