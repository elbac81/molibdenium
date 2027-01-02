#pragma once

// (v1.29) Os parâmetros simples e os completos: o que cada gaveta mostra, o interruptor de cada uma, o universal, a instalação nova, e que
// esconder não muda o som.
inline void testaSimples (double sr, int bloco)
{
    const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste-simples");
    pasta.deleteRecursively();
    pasta.createDirectory();
    const juce::StringArray pedais { "COMPRESSOR", "OCTAVER", "BOOST", "OVERDRIVE", "PHASER", "UNIVIBE", "AUTO-WAH", "SLICER", "PARAM EQ", "TREMOLO", "DELAY", "REVERB", "CHORUS", "SINTETIZADOR", "ARPEJO", "GATE", "EQ", "PEDAL NAM", "LOOPER" };
    BactoneProcessor p;
    p.prepareToPlay (sr, bloco);
    auto editor = abreEditor (p);
    auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
    palco->setLayoutFile (pasta.getChildFile ("Palco.json"));
    auto& painel = palco->getPainelPropriedades();
    auto valores = [&p]
    {
        std::vector<float> v;
        for (auto* q : p.getParameters())
            v.push_back (q->getValue());
        return v;
    };
    // Em duas larguras: nos simples, cada gaveta mostra menos botões, todos dentro dela, à vista e sem se taparem; e volta tudo nos completos.
    bool menos = true, dentro = true, volta = true, semMudar = true, estavel = true;
    juce::String mau;
    palco->abrePropriedades ("EQ");   // (abrir o EQ pela primeira vez liga-lhe o «Exato»)
    const auto antes = valores();
    for (const auto tamanho : { juce::Point<int> (1100, 700), juce::Point<int> (1600, 940) })
    {
        editor->setSize (tamanho.x, tamanho.y);
        for (const auto& pedal : pedais)
        {
            palco->setSimples (false);
            palco->abrePropriedades (pedal);
            painel.refresh ({}, {});
            const auto todos = painel.getKnobIds();
            palco->setSimples (true);
            painel.refresh ({}, {});
            const auto simples = painel.getKnobIds();
            const bool tem = stage::PainelPropriedades::temSimples (pedal);
            menos = menos && (tem ? simples.size() < todos.size() && simples.size() >= 1 : simples == todos);
            if (tem ? simples.size() >= todos.size() || simples.isEmpty() : simples != todos)
                mau << pedal << " " << todos.joinIntoString (",") << " -> " << simples.joinIntoString (",") << "; ";
            std::vector<juce::Rectangle<int>> sitios;
            for (auto* k : painel.getKnobs())
                if (tem)
                {
                    const bool ok = k->isVisible() && painel.getLocalBounds().contains (k->getBounds()) && k->getWidth() >= 44;
                    if (! ok)
                        mau << pedal << " " << k->getParamId() << " " << k->getBounds().toString() << "; ";
                    dentro = dentro && ok;
                    sitios.push_back (k->getBounds());
                }
            for (size_t i = 1; i < sitios.size(); ++i)
                if (sitios[i].reduced (1).intersects (sitios[i - 1].reduced (1)))
                {
                    dentro = false;
                    mau << pedal << " tapam-se; ";
                }
            if (auto* c = painel.getCompleto())
            {
                const bool ok = c->isVisible() && painel.getLocalBounds().contains (c->getBounds()) && ! c->escolhida && c->getWidth() > 40
                                && ! c->getBounds().intersects (painel.getLigar().getBounds());
                if (! ok)
                    mau << pedal << " interruptor " << c->getBounds().toString() << "; ";
                dentro = dentro && ok;
                // Não se refaz a cada refresh (a gaveta tremia).
                painel.refresh ({}, {});
                painel.refresh ({}, {});
                estavel = estavel && painel.getCompleto() == c;
                if (painel.getCompleto() != c)
                    mau << pedal << " refaz-se; ";
            }
            else
                dentro = dentro && ! tem;
            palco->setSimples (false);
            painel.refresh ({}, {});
            volta = volta && painel.getKnobIds() == todos;
            if (painel.getKnobIds() != todos)
                mau << pedal << " não volta; ";
        }
    }
    semMudar = valores() == antes;
    if (mau.isNotEmpty())
        std::printf ("      Simples: %s\n", mau.toRawUTF8());
    verifica (menos && volta, "simples (v1.29): cada gaveta mostra só o que se mexe a tocar, e os completos trazem tudo de volta");
    verifica (dentro && estavel, "simples (v1.29): os botões e o interruptor cabem, não se tapam e a gaveta não se refaz sozinha");
    verifica (semMudar, "simples (v1.29): esconder não muda nenhum parâmetro");

    // O interruptor de uma gaveta vale só para ela; o universal põe tudo igual; fica guardado.
    palco->setSimples (true);
    palco->setSimplesDoPedal ("DELAY", false);
    bool um = ! palco->simplesNoPedal ("DELAY") && palco->simplesNoPedal ("REVERB");
    {
        const auto lido = disposicao::Disposicao::le (pasta.getChildFile ("Palco.json"));
        um = um && lido.simples && lido.simplesExcecoes == juce::StringArray { "DELAY" };
    }
    palco->abrePropriedades ("DELAY");
    um = um && painel.getKnobIds().contains ("delay_duck");
    palco->abrePropriedades ("REVERB");
    um = um && ! painel.getKnobIds().contains ("reverb_duck");
    palco->setSimples (true);
    um = um && palco->simplesNoPedal ("DELAY");
    verifica (um, "simples (v1.29): cada pedal tem o seu interruptor, o universal põe-nos iguais, e fica guardado");

    // Um escondido mexido conta-se no interruptor.
    palco->abrePropriedades ("DELAY");
    liga (p, "delay_duck", 5.0f);
    liga (p, "delay_diffusion", 5.0f);
    painel.refresh ({}, {});
    verifica (painel.escondidosMexidos() == 2 && painel.getCompleto()->texto.endsWith ("2"), "simples (v1.29): o interruptor diz quantos dos escondidos estão mexidos");

    // (v1.30) O Auto-wah ligado sem o Volume estável sugere-o, também nos simples; com ele ligado, volta ao nome.
    {
        palco->abrePropriedades ("AUTO-WAH");
        auto texto = [&painel]
        {
            painel.refresh ({}, {});
            for (int i = 0; i < painel.getNumAcoes(); ++i)
                if (painel.getAcao (i)->getComponentID() == "awah_estavel" && painel.getAcao (i)->isVisible())
                    return painel.getAcao (i)->texto;
            return juce::String();
        };
        liga (p, "awah_estavel", 0.0f);
        liga (p, "awah_on", 0.0f);
        const auto parado = texto();
        liga (p, "awah_on", 1.0f);
        const auto sugere = texto();
        liga (p, "awah_estavel", 1.0f);
        const auto feito = texto();
        liga (p, "awah_on", 0.0f);
        verifica (parado.isNotEmpty() && sugere != parado && feito == parado, "auto-wah (v1.30): ligado sem o Volume estável, o botão sugere-o");
    }

    // A coluna: o Corpo e os cortes.
    auto& col = palco->getPainelColuna();
    palco->abreColuna (true);
    col.mostraPagina (1);
    auto aVista = [&col] { int n = 0; for (auto& k : col.getKnobs()) n += k->isVisible() ? 1 : 0; return n; };
    const int nSimples = aVista();
    palco->setSimples (false);
    verifica (nSimples == 3 && aVista() == (int) col.getKnobs().size(), "simples (v1.29): na coluna ficam o Corpo e os cortes");

    // Uma instalação nova começa nos simples; quem já usava o programa vê tudo.
    {
        const auto verdadeira = pastaUtilizadorDeTeste();
        auto abre = [&] (const char* nome, bool jaUsava)
        {
            const auto docs = pasta.getChildFile (nome);
            docs.createDirectory();
            if (jaUsava)
                docs.getChildFile ("Novidades.txt").replaceWithText ("1.28.0");
            pastaUtilizadorDeTeste() = docs;
            stage::StageView::novosEmSimples = true;
            bool s = false;
            for (int vez = 0; vez < 2; ++vez)   // (e à segunda fica na mesma)
            {
                BactoneProcessor q;
                q.prepareToPlay (sr, bloco);
                std::unique_ptr<juce::AudioProcessorEditor> e (q.createEditorIfNeeded());   // (sem o abreEditor: ele escolhe outro Palco.json)
                const bool agora = dynamic_cast<BactoneEditor*> (e.get())->getStageView()->getSimples();
                s = vez == 0 ? agora : s && agora;
                docs.getChildFile ("Novidades.txt").replaceWithText ("1.29.0");
            }
            stage::StageView::novosEmSimples = false;
            pastaUtilizadorDeTeste() = verdadeira;
            return s;
        };
        const bool nova = abre ("nova", false), antiga = abre ("antiga", true);
        verifica (nova && ! antiga, "simples (v1.29): uma instalação nova começa nos simples, e quem já usava o programa continua a ver tudo");
    }
    pasta.deleteRecursively();
}
