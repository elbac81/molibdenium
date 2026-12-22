#pragma once

// v1.03: o ensaio de concerto. Horas de guitarra seguidas (à velocidade do PC, não em tempo real) com o que
// acontece num palco: patches, canais, pedais, botões, modelos e capturas a trocar com o som a passar,
// o looper e pausas. Tudo sorteado com uma semente fixa: o que falhar volta a falhar.
// BactoneTeste --concerto [minutos] [semente]; na suite corre uma versão curta. Inclui-se depois do
// TesteCaptura.h.

#if JUCE_LINUX
 #include <time.h>
#endif

namespace testeConcerto
{
    // A memória residente do processo, em MB (só em Linux; 0 nos outros).
    inline double memoriaMb()
    {
       #if JUCE_LINUX
        const auto campos = juce::StringArray::fromTokens (juce::File ("/proc/self/statm").loadFileAsString(), " ", "");
        return campos.size() > 1 ? campos[1].getDoubleValue() * 4096.0 / 1048576.0 : 0.0;
       #else
        return 0.0;
       #endif
    }

    // O tempo de CPU desta thread, em segundos (em Linux; nos outros, o relógio): o que os outros
    // programas roubam não conta como lentidão do Tonedraw.
    inline double agora()
    {
       #if JUCE_LINUX
        timespec t {};
        clock_gettime (CLOCK_THREAD_CPUTIME_ID, &t);
        return (double) t.tv_sec + 1.0e-9 * (double) t.tv_nsec;
       #else
        return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks());
       #endif
    }

    struct Resultado
    {
        double minutos = 0.0, pior = 0.0, media = 0.0, memInicio = 0.0, memFim = 0.0, piorDesvio = 0.0, piorPausaDb = -200.0;
        float pico = 0.0f;
        int acoes = 0, invalidos = 0, estouros = 0, patches = 0, pausas = 0;
        juce::StringArray avisos, lentos;
    };
}

static testeConcerto::Resultado correConcerto (double sr, int bloco, double minutos, int semente)
{
    using namespace testeConcerto;
    Resultado r;
    const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteConcerto" + juce::String (semente));
    pasta.deleteRecursively();
    pasta.createDirectory();
    const juce::File a2 (juce::String (BACTONE_NAM_EXEMPLOS) + "/A2.nam");
    const auto nano = testeCustoNam::criaWaveNet (pasta.getChildFile ("Nano.nam"), testeCustoNam::arquiteturaA1 (4, 2, 2, false));
    const auto limpo = criaModeloNam (pasta.getChildFile ("Limpo.nam"), "Limpo", "amp_cab", {}, 0.8);
    const auto pedal = criaModeloNam (pasta.getChildFile ("Pedal.nam"), "Pedal", "pedal", {}, 0.5);

    BactoneProcessor p;
    p.setNamQualityFile (pasta.getChildFile ("Qualidade.xml"));
    p.setNamQuality (1);
    p.setNamA2Modo (2);
    p.presets.setFolder (pasta.getChildFile ("Presets"));
    p.setPlayConfigDetails (1, 2, sr, bloco);
    p.prepareToPlay (sr, bloco);
    juce::Random sorte (semente);
    juce::String erro;
    p.loadNamModel (0, limpo, erro);
    p.loadNamModel (1, nano, erro);
    p.loadNamModel (2, a2, erro);
    p.loadCapturaOd (pedal, erro);

    const auto frase = sintetica::frase (sr);
    juce::AudioBuffer<float> buf (2, bloco);
    juce::MidiBuffer midi;
    int pos = 0;
    juce::int64 amostras = 0;
    double gastoTotal = 0.0;
    juce::String ultima = "o arranque";
    // Toca 'segundos' (a frase em volta, ou uma pausa só com o ruído da guitarra) e devolve o RMS em dB
    // a partir de 'desde' segundos.
    auto toca = [&] (double segundos, bool pausa = false, double desde = 0.0)
    {
        double soma = 0.0;
        int conta = 0;
        const int total = (int) (segundos * sr / bloco), salta = (int) (desde * sr / bloco);
        for (int b = 0; b < total; ++b)
        {
            auto* x = buf.getWritePointer (0);
            for (int i = 0; i < bloco; ++i, pos = (pos + 1) % frase.getNumSamples())
                x[i] = pausa ? 1.0e-5f * (sorte.nextFloat() - 0.5f) : frase.getSample (0, pos);
            buf.clear (1, 0, bloco);
            const double t0 = agora();
            p.processBlock (buf, midi);
            const double s = agora() - t0;
            // Os piores blocos e o que se tinha feito antes de cada um.
            if (const double pc = 100.0 * s * sr / bloco; pc > 40.0 && r.lentos.size() < 40)
                r.lentos.add (juce::String (pc, 0) + " % no bloco " + juce::String (b) + " depois de " + ultima);
            midi.clear();
            gastoTotal += s;
            r.pior = juce::jmax (r.pior, s * sr / bloco);
            r.estouros += s * sr > bloco ? 1 : 0;
            amostras += bloco;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < bloco; ++i)
                {
                    const float y = buf.getSample (c, i);
                    if (! std::isfinite (y) || std::abs (y) > 1.0001f)
                    {
                        if (r.invalidos++ == 0)
                            r.avisos.add ("amostra " + juce::String (y) + " depois de " + ultima);
                        continue;
                    }
                    r.pico = juce::jmax (r.pico, std::abs (y));
                    if (b >= salta)
                    {
                        soma += (double) y * y;
                        ++conta;
                    }
                }
        }
        return 10.0 * std::log10 (soma / juce::jmax (1, conta) + 1.0e-20);
    };
    auto poe = [&] (const juce::String& id, float v)
    {
        if (auto* q = p.params.getParameter (id))
            q->setValueNotifyingHost (v);
    };
    // Os interruptores dos pedais e os botões deles (não os níveis, que o sorteio podia pôr a zero).
    juce::StringArray interruptores, botoes;
    for (auto* q : p.getParameters())
        if (auto* comId = dynamic_cast<juce::AudioProcessorParameterWithID*> (q))
        {
            const auto id = comId->paramID;
            const auto dono = id.upToFirstOccurrenceOf ("_", false, false);
            static const juce::StringArray pedais { "comp", "oct", "od", "boost", "phaser", "trem", "univibe", "peq", "geq", "chorus", "delay",
                                                    "reverb", "awah", "pitch", "slicer", "arp", "synth" };
            if (! pedais.contains (dono))
                continue;
            if (id == dono + "_on")
                interruptores.add (id);
            else if (! id.contains ("level") && ! id.contains ("hold") && ! id.contains ("quality") && ! id.endsWith ("_mix"))
                botoes.add (id);
        }

    // Quatro patches: um simples e três com pedais sorteados. O volume de cada um agora é a referência:
    // no fim do concerto têm de soar igual (a 0,5 dB). Só o último pode ter modulação: o Tremolo, o Phaser,
    // o Univibe e o Chorus andam livres e apanham a frase em pontos diferentes (até 3 dB).
    constexpr int numPatches = 4;
    double referencia[numPatches] {};
    auto chama = [&] (int k)
    {
        p.loadPatch (k);
        p.applyPendingNow();
        pos = 0;
        return toca (6.0, false, 2.0);
    };
    static const juce::StringArray modulacao { "trem_on", "phaser_on", "univibe_on", "chorus_on" }, comRitmo { "arp_on", "synth_on", "slicer_on" };
    for (int k = 0; k < numPatches; ++k)
    {
        for (const auto& id : interruptores)
        {
            const bool pode = k > 0 && ! comRitmo.contains (id) && (k == numPatches - 1 || ! modulacao.contains (id));
            poe (id, pode && sorte.nextInt (3) == 0 ? 1.0f : 0.0f);
        }
        liga (p, "amp", (float) (k % 3));
        liga (p, "od_voice", (float) (k == 3 ? fx::Overdrive::captura : k * 4));
        p.savePatch (k, "Patch " + juce::String (k + 1));
    }
    for (int k = 0; k < numPatches; ++k)
    {
        toca (4.0, true);
        referencia[k] = chama (k);
    }
    const double alvo = minutos * 60.0 * sr;
    int volta = 0;
    while ((double) amostras < alvo)
    {
        // Um patch, com a memória dos efeitos já calada: o volume tem de ser o do início.
        const int k = volta % numPatches;
        p.looper.stop();
        p.looper.clear();
        ultima = "chamar o patch " + juce::String (k + 1);
        p.loadPatch (k);
        p.applyPendingNow();
        toca (4.0, true);
        const double db = chama (k);
        ++r.patches;
        const double tolera = k == numPatches - 1 ? 3.0 : 0.5;
        if (const double desvio = std::abs (db - referencia[k]) / tolera; desvio > r.piorDesvio)
        {
            r.piorDesvio = desvio;
            if (desvio > 1.0)
                r.avisos.add ("patch " + juce::String (k + 1) + " a " + juce::String (db, 1) + " dB (era " + juce::String (referencia[k], 1) + ") aos "
                              + juce::String ((double) amostras / sr / 60.0, 1) + " min");
        }
        // O que se faz a meio de uma música.
        const int quantas = 6 + sorte.nextInt (8);
        for (int a = 0; a < quantas; ++a)
        {
            ++r.acoes;
            switch (sorte.nextInt (8))
            {
                case 0: case 1: case 2:
                {
                    const auto id = interruptores[sorte.nextInt (interruptores.size())];
                    const bool on = p.params.getRawParameterValue (id)->load() > 0.5f;
                    ultima = id + (on ? " desligado" : " ligado");
                    poe (id, on ? 0.0f : 1.0f);
                    break;
                }
                case 3: case 4:
                {
                    const auto id = botoes[sorte.nextInt (botoes.size())];
                    const float v = sorte.nextFloat();
                    ultima = id + " a " + juce::String (v, 3);
                    poe (id, v);
                    break;
                }
                case 5: ultima = "trocar de canal"; liga (p, "amp", (float) sorte.nextInt (3)); break;
                case 6: ultima = "o looper"; if (sorte.nextInt (4) == 0) p.looper.undo(); else p.looper.press(); break;
                default:
                {
                    // Um modelo novo num canal ou no pedal, com o som a passar.
                    const auto f = std::array<juce::File, 3> { limpo, nano, pedal }[(size_t) sorte.nextInt (3)];
                    ultima = "carregar " + f.getFileName();
                    if (sorte.nextBool())
                        p.loadCapturaOd (f, erro);
                    else
                        p.loadNamModel (sorte.nextInt (3), f == pedal ? limpo : f, erro);
                    break;
                }
            }
            p.applyPendingNow();
            toca (0.3 + 1.5 * sorte.nextFloat());
        }
        // Entre músicas: o patch simples e silêncio. O que sobra tem de se calar.
        if (volta % 4 == 3)
        {
            p.looper.stop();
            p.looper.clear();
            ultima = "a pausa";
            p.loadPatch (0);
            p.applyPendingNow();
            const double resto = toca (12.0, true, 9.0);
            ++r.pausas;
            r.piorPausaDb = juce::jmax (r.piorPausaDb, resto);
        }
        if (++volta == 4)
            r.memInicio = memoriaMb();   // depois de uma volta a todos os patches
    }
    r.memFim = memoriaMb();
    r.minutos = (double) amostras / sr / 60.0;
    r.media = gastoTotal / ((double) amostras / sr);
    pasta.deleteRecursively();
    return r;
}

static void testaConcerto (double sr, int bloco, double minutos, int semente)
{
    std::printf ("\n--- v1.03: ensaio de concerto (%.0f min) ---\n", minutos);
    const auto r = correConcerto (sr, bloco, minutos, semente);
    std::printf ("      %.0f min de som: %d ações, %d patches, %d pausas; CPU %.1f %% de um núcleo, pior bloco %.0f %%, %d blocos fora de tempo\n"
                 "      pico %.3f, amostras inválidas %d, patch mais desviado %.0f %% da tolerância, pausa mais alta %.1f dB; memória %.0f -> %.0f MB\n",
                 r.minutos, r.acoes, r.patches, r.pausas, 100.0 * r.media, 100.0 * r.pior, r.estouros, (double) r.pico, r.invalidos, 100.0 * r.piorDesvio,
                 r.piorPausaDb, r.memInicio, r.memFim);
    for (const auto& l : r.lentos)
        std::printf ("      lento: %s\n", l.toRawUTF8());
    for (const auto& a : r.avisos)
        std::printf ("      ! %s\n", a.toRawUTF8());
    verifica (r.invalidos == 0, "concerto: nunca sai uma amostra inválida nem acima do máximo");
    verifica (r.patches > 0 && r.piorDesvio < 1.0, "concerto: cada patch soa com o volume do início, por mais que se mexa pelo meio");
    verifica (r.pausas == 0 || r.piorPausaDb < -70.0, "concerto: nas pausas tudo se cala");
    verifica (r.memFim - r.memInicio < 40.0, "concerto: a memória não cresce com as trocas");
}
