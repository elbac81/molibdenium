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
