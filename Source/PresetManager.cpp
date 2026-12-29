#include "PresetManager.h"
#include "PluginProcessor.h"
#include "PastaUtilizador.h"

namespace
{
    const juce::String extension = ".bactone";

    // O que um preset pode guardar além dos parâmetros, e que os de fábrica não têm.
    const char* const propriedadesDoUtilizador[] = { "irPath", "irPath0", "irPath1", "irPath2", "nam0", "nam1", "nam2",
                                                     "knobs0", "knobs1", "knobs2",
                                                     "irForcada0", "irForcada1", "irForcada2", "irB0", "irB1", "irB2" };
    // O que os presets guardavam do amp nativo e da coluna nativa (até à v0.59): já não existem, e
    // um preset que os traga abre sem eles.
    const char* const propriedadesAntigas[] = { "nativo0", "nativo1", "nativo2", "nativoVar0", "nativoVar1", "nativoVar2",
                                                "coluna0", "coluna1", "coluna2", "nativoFabrica", "colunaFabrica" };
    // Os presets de fábrica do amp nativo (v0.42 a v0.59): saem da pasta se ninguém lhes mexeu.
    const char* const fabricaRetirados[] = { "Amp Nativo Limpo", "Amp Nativo Blues", "Amp Nativo Rock", "Amp Nativo Alto Ganho" };

    // Os valores que os presets de fábrica tiveram até à v0.19, quando ainda não havia marcas:
    // servem só para reconhecer, nas pastas dessas versões, os que ninguém alterou. Daí para
    // a frente as marcas tratam disto, e não é preciso acrescentar nada aqui.
    struct VersaoAntiga { const char* name; std::vector<PresetManager::FactoryValue> values; };

    const std::vector<VersaoAntiga>& versoesAntigas()
    {
        static const std::vector<VersaoAntiga> lista = {
            { "Sintetizador Quadrada", { { "master", 0.0f } } },
            { "Pad Ambiente",          { { "master", 4.5f } } },
            { "Oitava em Acordes",     { { "master", -1.0f } } },
            { "Fuzz com Oitava",       { { "master", -12.0f } } },
            { "Arpejo Sobe e Desce",   { { "master", -2.0f } } },
            { "Arpejo Sobe e Desce",   { { "master", -3.0f } } },   // v0.12 a v0.14
        };
        return lista;
    }

    void aplicaValores (juce::ValueTree& tree, const std::vector<PresetManager::FactoryValue>& values)
    {
        for (const auto& v : values)
            if (auto child = tree.getChildWithProperty ("id", juce::String (v.id)); child.isValid())
                child.setProperty ("value", v.value, nullptr);
    }

    // O que os presets de fábrica do amp nativo levavam (o canal e a coluna nativa): só conta para a
    // marca, para reconhecer na pasta os que ninguém alterou (ver fabricaRetirados).
    const juce::Identifier nativoDeFabrica ("nativoFabrica");
    const juce::Identifier colunaDeFabrica ("colunaFabrica");

    // O estado de onde partem os presets de fábrica: o estado por omissão de cada parâmetro (e só
    // isso); cada preset muda só o que define.
    juce::ValueTree baseDeFabrica (juce::AudioProcessorValueTreeState& apvts)
    {
        juce::ValueTree base = apvts.copyState();
        for (auto* p : apvts.processor.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                if (auto child = base.getChildWithProperty ("id", rp->getParameterID()); child.isValid())
                {
                    // Os presets de fábrica partem dos valores de antes da v0.47 (os botões dos pedais
                    // passaram a começar a meio, mas os presets soam como sempre).
                    const auto& antes = BactoneProcessor::valoresDeAntes();
                    const auto a = antes.find (rp->getParameterID());
                    child.setProperty ("value", a != antes.end() ? a->second : rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
                }
        for (auto* property : propriedadesDoUtilizador)
            base.removeProperty (property, nullptr);
        for (auto* property : propriedadesAntigas)
            base.removeProperty (property, nullptr);
        // Sem a ordem dos pedais nem as filas de quem os cria: um preset de fábrica soa com a ordem de
        // sempre (a de até à v0.35, que o processador põe ao carregá-lo; ver BactoneProcessor::leOrdemDoEstado)
        // e mostra os pedais de origem e os que liga.
        for (auto* property : { "ordemFrente", "ordemLoop", "ordemV", "naFila" })
            base.removeProperty (property, nullptr);
        return base;
    }

    juce::ValueTree leArvore (const juce::File& file)
    {
        if (auto xml = juce::XmlDocument::parse (file))
            return juce::ValueTree::fromXml (*xml);
        return {};
    }

    juce::String marcaDeArvore (const juce::ValueTree& tree)
    {
        // Só o que conta para o som, por ordem fixa e com casas decimais fixas: o resto do
        // estado (a vista da janela, por exemplo) não diz nada sobre o preset.
        juce::StringArray linhas;
        for (auto child : tree)
            if (child.hasType ("PARAM"))
                linhas.add (child.getProperty ("id").toString() + "="
                            + juce::String ((double) child.getProperty ("value"), 3));
        for (auto* propriedade : propriedadesDoUtilizador)
            if (const auto valor = tree.getProperty (propriedade).toString(); valor.isNotEmpty())
                linhas.add (juce::String (propriedade) + "=" + valor);
        // Só nos que a têm: as marcas dos outros ficam as mesmas de antes.
        if (tree.hasProperty (nativoDeFabrica))
            linhas.add (nativoDeFabrica.toString() + "=" + tree.getProperty (nativoDeFabrica).toString());
        if (tree.hasProperty (colunaDeFabrica))
            linhas.add (colunaDeFabrica.toString() + "=" + tree.getProperty (colunaDeFabrica).toString());
        linhas.sort (false);

        // FNV-1a de 64 bits: dá o mesmo em todas as versões e sistemas.
        juce::uint64 marca = 14695981039346656037ull;
        const auto texto = linhas.joinIntoString ("\n");
        for (auto* c = texto.toRawUTF8(); *c != 0; ++c)
        {
            marca ^= (juce::uint8) *c;
            marca *= 1099511628211ull;
        }
        return juce::String::toHexString ((juce::int64) marca);
    }

    // Os parâmetros que o ficheiro tem valem o mesmo que na referência? Os que só existem de um
    // dos lados não contam: as versões antigas tinham menos parâmetros.
    bool mesmosValores (const juce::ValueTree& ficheiro, const juce::ValueTree& referencia)
    {
        for (auto* propriedade : propriedadesDoUtilizador)
            if (ficheiro.getProperty (propriedade).toString().isNotEmpty())
                return false;
        for (auto child : ficheiro)
            if (child.hasType ("PARAM"))
                if (auto outro = referencia.getChildWithProperty ("id", child.getProperty ("id")); outro.isValid())
                    if (std::abs ((double) child.getProperty ("value") - (double) outro.getProperty ("value")) > 0.001)
                        return false;
        return true;
    }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, std::function<void()> afterLoad,
                              std::function<void()> beforeSave)
    : apvts (state), onLoaded (std::move (afterLoad)), onSaving (std::move (beforeSave)),
      presetFolder (pastaUtilizador().getChildFile ("Presets"))
{
    // O produto chamava-se Bactone: na primeira vez, traz os presets da pasta antiga.
    const auto oldFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                               .getChildFile ("Bactone").getChildFile ("Presets");
    if (! presetFolder.exists() && oldFolder.isDirectory())
        oldFolder.copyDirectoryTo (presetFolder);
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return presetFolder.getChildFile (juce::File::createLegalFileName (name.trim()) + extension);
}

juce::StringArray PresetManager::getNames() const
{
    juce::StringArray names;
    for (const auto& f : presetFolder.findChildFiles (juce::File::findFiles, false, "*" + extension))
        names.add (f.getFileNameWithoutExtension());
    names.sortNatural();
    return names;
}

bool PresetManager::writeTree (const juce::ValueTree& tree, const juce::String& name) const
{
    if (! presetFolder.createDirectory())
        return false;
    if (auto xml = tree.createXml())
        return xml->writeTo (fileFor (name));
    return false;
}

bool PresetManager::save (const juce::String& name)
{
    if (name.trim().isEmpty())
        return false;
    if (onSaving)
        onSaving();
    if (! writeTree (apvts.copyState(), name))
        return false;
    current = name.trim();
    return true;
}

void PresetManager::pedalNamDeAntes (juce::ValueTree& tree)
{
    if (tree.getChildWithProperty ("id", "nam_on").isValid())
        return;
    auto le = [&tree] (const char* id, float omissao)
    {
        const auto p = tree.getChildWithProperty ("id", id);
        return p.isValid() ? (float) (double) p.getProperty ("value") : omissao;
    };
    auto poe = [&tree] (const char* id, float v)
    {
        auto p = tree.getChildWithProperty ("id", id);
        if (! p.isValid())
        {
            p = juce::ValueTree ("PARAM");
            p.setProperty ("id", id, nullptr);
            tree.appendChild (p, nullptr);
        }
        p.setProperty ("value", v, nullptr);
    };
    const bool usava = juce::roundToInt (le ("od_voice", 0.0f)) >= (int) fx::Overdrive::captura;
    const bool ligada = usava && le ("od_on", 0.0f) > 0.5f;
    poe ("nam_on", ligada ? 1.0f : 0.0f);
    if (usava)
    {
        // O que mexia no som da captura (medido na v1.02: os outros botões não faziam nada).
        const float solo = le ("od_solo", 0.0f) > 0.5f ? le ("od_solo_db", 6.0f) : 0.0f;
        poe ("nam_drive", le ("od_drive", 5.0f));
        poe ("nam_level", juce::jlimit (0.0f, 10.0f, le ("od_level", 5.0f) + solo / 2.4f));   // (2,4 dB por passo do Nível)
        poe ("nam_tone", juce::roundToInt (le ("od_tonetype", 0.0f)) == (int) fx::Overdrive::tomInclinacao ? le ("od_tone", 5.0f) : 5.0f);
        poe ("nam_mix", le ("od_mix", 100.0f));
        poe ("nam_hicut", le ("od_hicut", fx::Overdrive::corteAgudosDesligado));
        poe ("nam_bright", le ("od_bright", 5.0f));
        poe ("nam_mid", le ("od_mid", 5.0f));
        poe ("nam_mid_freq", le ("od_mid_freq", 800.0f));
        // Com dois andares em série, o Overdrive fica com o segundo (depois do pedal NAM, ou antes).
        const int andares = juce::roundToInt (le ("od_stack", 0.0f));
        poe ("od_on", ligada && (andares == 1 || andares == 2) ? 1.0f : 0.0f);
        poe ("od_voice", andares != 0 ? le ("od_voice2", 0.0f) : 0.0f);
        if (andares != 0)
        {
            poe ("od_drive", le ("od_drive2", 5.0f));
            poe ("od_level", 5.0f);
            poe ("od_mix", 100.0f);
            poe ("od_diode", (float) fx::Overdrive::diodoDoModo);
        }
        poe ("od_stack", 0.0f);
        poe ("od_solo", 0.0f);
        if (andares == 1)   // a captura tocava antes do outro andar
            for (const char* lista : { "ordemFrente", "ordemLoop" })
                if (tree.hasProperty (lista))
                {
                    auto l = juce::StringArray::fromTokens (tree.getProperty (lista).toString(), ",", {});
                    if (const int k = l.indexOf ("OVERDRIVE"); k >= 0 && ! l.contains ("PEDAL NAM"))
                    {
                        l.insert (k, "PEDAL NAM");
                        tree.setProperty (lista, l.joinIntoString (","), nullptr);
                    }
                }
                else if (juce::String (lista) == "ordemFrente" && (int) tree.getProperty ("ordemV", 0) >= 2
                         && ! tree.getProperty ("ordemLoop").toString().contains ("OVERDRIVE"))
                    tree.setProperty (lista, "COMPRESSOR,SINTETIZADOR,ARPEJO,OCTAVER,FUZZ,PEDAL NAM,OVERDRIVE,BOOST,AUTO-WAH,PITCH", nullptr);
    }
    // A fila do ecrã: ao lado do Overdrive, se lá houver lugar (ou se a captura estava a tocar).
    if (tree.hasProperty ("naFila"))
    {
        auto l = juce::StringArray::fromTokens (tree.getProperty ("naFila").toString(), ",", {});
        int emFrente = 0;
        for (const auto& id : l)
            emFrente += BactoneProcessor::defaultPedalChain (id) == 0 ? 1 : 0;
        if (! l.contains ("PEDAL NAM") && (usava || (l.contains ("OVERDRIVE") && emFrente < BactoneProcessor::lugaresDaFila (0))))
        {
            l.add ("PEDAL NAM");
            tree.setProperty ("naFila", l.joinIntoString (","), nullptr);
        }
    }
}

void PresetManager::mantemSaida (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree)
{
    // O volume geral e a track do YouTube (v1.08) ficam como estão.
    for (const auto* id : { "saida", "track_vol", "track_toca", "track_repete", "track_vel", "tap_btn" })
    {
        auto p = tree.getChildWithProperty ("id", id);
        if (! p.isValid())
        {
            p = juce::ValueTree ("PARAM");
            p.setProperty ("id", id, nullptr);
            tree.appendChild (p, nullptr);
        }
        p.setProperty ("value", state.getRawParameterValue (id)->load(), nullptr);
    }
}

void PresetManager::sanitise (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree)
{
    pedalNamDeAntes (tree);
    for (auto child : tree)
    {
        if (! child.hasType ("PARAM"))
            continue;
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (child.getProperty ("id").toString()));
        if (p == nullptr)
            continue;
        const float value = (float) (double) child.getProperty ("value");
        const float fixed = std::isfinite (value) ? p->getNormalisableRange().getRange().clipValue (value)
                                                  : p->convertFrom0to1 (p->getDefaultValue());
        child.setProperty ("value", fixed, nullptr);
    }
    // v0.47: os botões dos pedais que passaram a começar a meio do curso. Um estado ou preset que
    // não os guardou fica com o valor de antes (não com o meio), para soar como soava.
    for (const auto& [id, valor] : BactoneProcessor::valoresDeAntes())
        if (! tree.getChildWithProperty ("id", id).isValid())
        {
            juce::ValueTree novo ("PARAM");
            novo.setProperty ("id", id, nullptr);
            novo.setProperty ("value", valor, nullptr);
            tree.appendChild (novo, nullptr);
        }
    // v1.11: o Phaser e o Univibe em estéreo. E o Chorus largo. Num estado de antes com o pedal ligado a Largura e a Cor ficam a 0 e o Chorus no Clássico
    // (o som não muda); desligado, os de origem.
    for (const auto& [pedal, botao] : { std::pair { "phaser", "_largura" }, std::pair { "univibe", "_largura" }, std::pair { "chorus", "_modo" },
                                         std::pair { "phaser", "_cor" }, std::pair { "univibe", "_cor" }, std::pair { "chorus", "_cor" },
                                         std::pair { "univibe", "_modelo" } })
        if (const auto id = juce::String (pedal) + botao; ! tree.getChildWithProperty ("id", id).isValid())
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id)))
            {
                const auto on = tree.getChildWithProperty ("id", juce::String (pedal) + "_on");
                juce::ValueTree novo ("PARAM");
                novo.setProperty ("id", id, nullptr);
                novo.setProperty ("value", on.isValid() && (double) on.getProperty ("value") > 0.5 ? 0.0f : p->convertFrom0to1 (p->getDefaultValue()), nullptr);
                tree.appendChild (novo, nullptr);
            }
    // Parâmetros novos que, num estado de antes, ficam com outro valor que não o de origem (para
    // o som não mudar): o limiar automático do gate (v0.31) vem desligado.
    if (tree.getChildWithProperty ("id", "gate_on").isValid() && ! tree.getChildWithProperty ("id", "gate_auto").isValid())
    {
        juce::ValueTree novo ("PARAM");
        novo.setProperty ("id", "gate_auto", nullptr);
        novo.setProperty ("value", 0.0f, nullptr);
        tree.appendChild (novo, nullptr);
    }
    gateDaV061 (tree, juce::JUCEApplicationBase::isStandaloneApp());
    // v0.70: a oitava acima do Octaver deixou de ter botão (soa pela percentagem). Um estado de
    // antes fica com a percentagem que tinha se o botão estava ligado, senão 0 %, e o botão desliga.
    if (! tree.getChildWithProperty ("id", "oct_up_mix").isValid())
    {
        auto botao = tree.getChildWithProperty ("id", "oct_up_on");
        auto nivel = tree.getChildWithProperty ("id", "oct_up_level");
        const bool ligado = botao.isValid() && (double) botao.getProperty ("value") > 0.5;
        juce::ValueTree novo ("PARAM");
        novo.setProperty ("id", "oct_up_mix", nullptr);
        novo.setProperty ("value", ligado ? (nivel.isValid() ? (float) (double) nivel.getProperty ("value") : 60.0f) : 0.0f, nullptr);
        tree.appendChild (novo, nullptr);
        if (botao.isValid())
            botao.setProperty ("value", 0.0f, nullptr);
    }
    // v0.49: o Ping-pong do Delay passou a botão. Um estado de antes com o modo em Ping-pong fica
    // com o botão a 100 % (o mesmo som) e o modo em Mono (o botão é que manda).
    auto modo = tree.getChildWithProperty ("id", "delay_mode");
    if (modo.isValid() && ! tree.getChildWithProperty ("id", "delay_pingpong").isValid())
    {
        juce::ValueTree novo ("PARAM");
        novo.setProperty ("id", "delay_pingpong", nullptr);
        novo.setProperty ("value", (int) (double) modo.getProperty ("value") == 1 ? 100.0f : 0.0f, nullptr);
        tree.appendChild (novo, nullptr);
        modo.setProperty ("value", 0.0f, nullptr);
    }
    delayDaV062 (tree, juce::JUCEApplicationBase::isStandaloneApp());
    compressorDaV108 (tree);
    // v0.49: o EQ gráfico é só o de 7 bandas de oitava. Um estado de antes com o de 5 ou o de 10
    // passa às 7: cada banda nova fica com o ganho da curva de antes na sua frequência (a direito
    // entre as bandas de antes, em oitavas; fora delas, o da banda da ponta).
    auto bandas = tree.getChildWithProperty ("id", "geq_bands");
    const int modoEq = bandas.isValid() ? juce::roundToInt ((double) bandas.getProperty ("value"))
                                        : tree.getChildWithProperty ("id", "geq_80").isValid() ? 0 : 2;
    if (modoEq != 2)
    {
        const bool dez = modoEq == 1;
        static const float f5[] = { 80.0f, 240.0f, 750.0f, 2200.0f, 6600.0f };
        static const float f10[] = { 100.0f, 160.0f, 250.0f, 400.0f, 630.0f, 1000.0f, 1600.0f, 2500.0f, 4000.0f, 6300.0f };
        const int n = dez ? 10 : 5;
        std::vector<float> f, g;
        for (int b = 0; b < n; ++b)
        {
            const auto banda = tree.getChildWithProperty ("id", juce::String (BactoneProcessor::eqBandaId (dez ? 1 : 0, b)));
            f.push_back (std::log2 (dez ? f10[b] : f5[b]));
            g.push_back (banda.isValid() ? (float) (double) banda.getProperty ("value") : 0.0f);
        }
        static const float f7[] = { 100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f };
        for (int b = 0; b < 7; ++b)
        {
            const float x = std::log2 (f7[b]);
            float ganho = x <= f.front() ? g.front() : g.back();
            for (int k = 0; k + 1 < n; ++k)
                if (x >= f[(size_t) k] && x <= f[(size_t) k + 1])
                    ganho = g[(size_t) k] + (g[(size_t) k + 1] - g[(size_t) k]) * (x - f[(size_t) k]) / (f[(size_t) k + 1] - f[(size_t) k]);
            const juce::String id (BactoneProcessor::eqBandaId (2, b));
            auto banda = tree.getChildWithProperty ("id", id);
            if (! banda.isValid())
            {
                banda = juce::ValueTree ("PARAM");
                banda.setProperty ("id", id, nullptr);
                tree.appendChild (banda, nullptr);
            }
            banda.setProperty ("value", juce::jlimit (-15.0f, 15.0f, ganho), nullptr);
        }
        if (! bandas.isValid())
        {
            bandas = juce::ValueTree ("PARAM");
            bandas.setProperty ("id", "geq_bands", nullptr);
            tree.appendChild (bandas, nullptr);
        }
        bandas.setProperty ("value", 2.0f, nullptr);
    }
    tiraComandosDaV050 (state, tree);
}

// v0.50: os comandos que saíram dos pedais (ficaram só os dos desenhos aprovados). Os parâmetros
// continuam no estado, para os presets e sessões de antes abrirem, mas ficam presos ao valor de
// origem; onde dá, um botão que ficou faz o que eles faziam (medido nos testes):
//   - Reverb: só o Hall. Os outros tipos passam ao Hall com o Tamanho que dá a mesma cauda (T60;
//     a Sala e o Plate mais curtos que o Hall mais curto ficam no mínimo) e o Pré-atraso que dá o
//     mesmo atraso total (o Hall já leva 35 ms; o que era menos fica nos 35); a Mola com menos
//     Mistura (ver misturaDaMola). Sem amortecimento
//     (fica no de origem) nem shimmer.
//   - Delay: (v0.62) é um só, uma máquina de fita em estéreo; as vozes de antes passam à
//     quantidade de Fita (ver delayDaV062).
//   - Octaver: sem a segunda oitava abaixo, o tom, a cor e as teclas (ficam a Segurar).
//   - Boost: só o tipo Standout Mid, sem graves, saturação, mistura nem alimentação (o acerto de
//     volume de cada tipo deixava-os todos ao volume do Standout Mid com o mesmo Nível).
//   - Overdrive: sem graves, médios, aperto, mistura, alimentação nem qualidade.
void PresetManager::tiraComandosDaV050 (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree)
{
    auto filho = [&tree] (const juce::String& id)
    {
        auto c = tree.getChildWithProperty ("id", id);
        if (! c.isValid())
        {
            c = juce::ValueTree ("PARAM");
            c.setProperty ("id", id, nullptr);
            tree.appendChild (c, nullptr);
        }
        return c;
    };
    auto le = [&tree] (const juce::String& id, float omissao)
    {
        const auto c = tree.getChildWithProperty ("id", id);
        return c.isValid() ? (float) (double) c.getProperty ("value") : omissao;
    };

    const int tipo = juce::roundToInt (le ("reverb_type", 2.0f));
    if (tipo != 2)
    {
        const float s = le ("reverb_size", 50.0f) * 0.01f;
        const float t60 = tipo == 3 ? 1.0f + 3.0f * juce::jlimit (0.0f, 1.0f, s)   // a Mola: de 1 a 4 s
                                    : fx::ReverbAlgoritmico::t60For (juce::jlimit (0, 1, tipo), s);
        filho ("reverb_size").setProperty ("value", tamanhoDoHall (t60), nullptr);
        const float preTipo = tipo == 1 ? 12.0f : 0.0f;
        filho ("reverb_predelay").setProperty ("value", juce::jlimit (0.0f, 250.0f, le ("reverb_predelay", 0.0f) + preTipo - 35.0f), nullptr);
        // A Sala e o Plate passam ao Hall a menos de 1 dB (medido com a guitarra sintética); a Mola
        // ficava 7 dB mais forte: a Mistura desce na mesma conta.
        if (tipo == 3)
            filho ("reverb_mix").setProperty ("value", le ("reverb_mix", 20.0f) * misturaDaMola, nullptr);
    }

    for (const char* id : comandosTirados())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id)))
            filho (id).setProperty ("value", p->convertFrom0to1 (p->getDefaultValue()), nullptr);
}

const std::vector<const char*>& PresetManager::comandosTirados()
{
    static const std::vector<const char*> ids {
        "oct_down2", "oct_tone", "oct_color", "oct_down_key", "oct_up_key",
        "boost_type", "boost_focus", "boost_bass", "boost_drive", "boost_mix", "boost_supply",
        "reverb_type", "reverb_damp", "reverb_shimmer", "reverb_shimmer_int",
        "reverb_lowcut", "reverb_highcut" };   // v0.60: fixos a 100 Hz e 1,2 kHz
    // v0.53: os do Overdrive (graves, médios, aperto, mistura, alimentação e qualidade) voltaram.
    return ids;
}

void PresetManager::gateDaV061 (juce::ValueTree& tree, bool noPrograma)
{
    // v0.61 (o ruído com os modelos NAM): no programa, um estado ou preset guardado antes fica com
    // o gate de origem de agora no que ainda estava como o de origem de antes: fechado tira 70 dB
    // com a razão 12 (eram 40 e 8), o limiar automático liga-se (se o limiar não saiu dos -60: um
    // estado de antes da v0.31 ficou sem ele, e com bobinas simples o gate nunca fechava) e o filtro
    // de zumbido passa a Auto (se estava desligado). Só uma vez: a marca vai no estado. Num
    // anfitrião não: as sessões gravadas têm de soar como soavam.
    if (tree.hasProperty (BactoneProcessor::marcaGate061))
        return;
    tree.setProperty (BactoneProcessor::marcaGate061, true, nullptr);
    if (! noPrograma)
        return;
    auto valor = [&tree] (const char* id) { return tree.getChildWithProperty ("id", id); };
    auto igual = [] (const juce::ValueTree& p, float v) { return p.isValid() && std::abs ((float) (double) p.getProperty ("value") - v) < 1.0e-3f; };
    if (auto p = valor ("gate_range"); igual (p, fx::NoiseGate::rangeDeAntesDb))
        p.setProperty ("value", fx::NoiseGate::defaultRangeDb, nullptr);
    if (auto p = valor ("gate_ratio"); igual (p, fx::NoiseGate::razaoDeAntes))
        p.setProperty ("value", fx::NoiseGate::defaultRatio, nullptr);
    if (auto p = valor ("gate_auto"); igual (p, 0.0f))
        if (auto limiar = valor ("gate_thresh"); ! limiar.isValid() || igual (limiar, -60.0f))
            p.setProperty ("value", 1.0f, nullptr);
    if (auto p = valor ("hum"); igual (p, 0.0f))
        p.setProperty ("value", 3.0f, nullptr);
}

void PresetManager::compressorDaV108 (juce::ValueTree& tree)
{
    if (tree.hasProperty (BactoneProcessor::marcaComp108))
        return;
    tree.setProperty (BactoneProcessor::marcaComp108, true, nullptr);
    auto valor = [&tree] (const char* id, float origem)
    {
        const auto p = tree.getChildWithProperty ("id", id);
        return p.isValid() ? (float) (double) p.getProperty ("value", origem) : origem;
    };
    const float s = valor ("comp_sustain", 5.0f);
    const float nivel = juce::jlimit (0.0f, 10.0f, valor ("comp_level", 5.0f)
                                                       + (fx::Compressor::compensacaoDeAntesDb (s) - fx::Compressor::compensacaoDb (s)) / fx::Compressor::dbPorNivel);
    auto p = tree.getChildWithProperty ("id", "comp_level");
    if (! p.isValid())
    {
        p = juce::ValueTree ("PARAM");
        p.setProperty ("id", "comp_level", nullptr);
        tree.appendChild (p, nullptr);
    }
    p.setProperty ("value", nivel, nullptr);
}

void PresetManager::delayDaV062 (juce::ValueTree& tree, bool noPrograma)
{
    // v0.62 (o delay é um só: uma máquina de fita com duas cabeças, em estéreo). As vozes acabaram
    // e a "Idade" passou a ser a Fita. Um estado ou preset de antes:
    //   - voz Digital ou Reverso: num anfitrião fica com a Fita a 0 (limpo, o mais parecido com o que
    //     soava); no programa passa à Fita de origem de agora.
    //   - voz Fita, Analógico ou Modulado: a Idade que tinha fica como a Fita.
    //   - só no programa: o que ainda estava como o de origem de antes passa ao de agora (a Largura
    //     a 0 passa a 50 % e o corte de graves desligado passa a 100 Hz). Num anfitrião não: as
    //     sessões gravadas ficam o mais perto possível do que soavam.
    // Só uma vez: a marca vai no estado.
    if (tree.hasProperty (BactoneProcessor::marcaDelay062))
        return;
    tree.setProperty (BactoneProcessor::marcaDelay062, true, nullptr);
    auto valor = [&tree] (const char* id) { return tree.getChildWithProperty ("id", id); };
    auto igual = [] (const juce::ValueTree& p, float v) { return p.isValid() && std::abs ((float) (double) p.getProperty ("value") - v) < 1.0e-3f; };
    auto poe = [&tree, &valor] (const char* id, float v)
    {
        auto p = valor (id);
        if (! p.isValid())
        {
            p = juce::ValueTree ("PARAM");
            p.setProperty ("id", id, nullptr);
            tree.appendChild (p, nullptr);
        }
        p.setProperty ("value", v, nullptr);
    };
    const auto voz = valor ("delay_voice");
    const int qual = voz.isValid() ? juce::roundToInt ((double) voz.getProperty ("value")) : 0;
    if (qual == 0 || qual == 4)
        poe ("delay_age", noPrograma ? fx::Delay::fitaOrigem * 100.0f : 0.0f);
    if (voz.isValid())
        tree.removeChild (voz, nullptr);
    if (! noPrograma)
        return;
    if (auto p = valor ("delay_pingpong"); ! p.isValid() || igual (p, 0.0f))
        poe ("delay_pingpong", fx::Delay::larguraOrigem * 100.0f);
    if (auto p = valor ("delay_lowcut"); ! p.isValid() || igual (p, fx::Delay::graveDesligado))
        poe ("delay_lowcut", fx::Delay::graveOrigem);
}

float PresetManager::tamanhoDoHall (float t60)
{
    // O inverso de fx::ReverbAlgoritmico::t60For no Hall (sala = 0,60 + 0,38 x tamanho).
    const double fb = std::pow (10.0, -3.0 * (1378.375 / 44100.0) / juce::jmax (0.05, (double) t60));
    const double sala = (fb - 0.7) / 0.28;
    return (float) juce::jlimit (0.0, 100.0, (sala - 0.60) / 0.38 * 100.0);
}

bool PresetManager::load (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (fileFor (name));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    sanitise (apvts, tree);
    mantemSaida (apvts, tree);

    // Um preset sem modelos NAM nem IR guardados (os de fábrica, ou um guardado antes de haver
    // modelos) fica com os que estão nos canais: sem amp interno, um canal sem modelo passa a
    // guitarra direta, e o preset deixava os três canais sem som de amp.
    static const char* const doSom[] = { "nam0", "nam1", "nam2", "irPath", "irPath0", "irPath1", "irPath2",
                                         "irForcada0", "irForcada1", "irForcada2", "irB0", "irB1", "irB2" };
    if (std::none_of (std::begin (doSom), std::end (doSom), [&] (const char* p) { return tree.hasProperty (p); }))
        for (auto* p : doSom)
            if (apvts.state.hasProperty (p))
                tree.setProperty (p, apvts.state.getProperty (p), nullptr);
    // O amp nativo e a coluna nativa acabaram (v0.60): o que um preset antigo trazia deles não entra.
    for (auto* p : propriedadesAntigas)
        tree.removeProperty (p, nullptr);
    apvts.replaceState (tree);
    current = name;
    if (onLoaded)
        onLoaded();
    return true;
}

bool PresetManager::remove (const juce::String& name)
{
    if (current == name)
        current = {};
    return fileFor (name).deleteFile();
}

bool PresetManager::rename (const juce::String& antigo, const juce::String& novo)
{
    const auto de = fileFor (antigo), para = fileFor (novo);
    if (novo.trim().isEmpty() || ! de.existsAsFile() || para.exists() || ! de.moveFileTo (para))
        return false;
    if (current == antigo)
        current = novo.trim();
    return true;
}

juce::StringArray PresetManager::retiraFabrica()
{
    const auto marker = presetFolder.getChildFile (".fabrica");
    const auto ficheiroMarcas = presetFolder.getChildFile (".fabrica-marcas");
    juce::StringPairArray marcas;
    {
        juce::StringArray linhas;
        linhas.addLines (ficheiroMarcas.loadFileAsString());
        for (const auto& linha : linhas)
            if (linha.containsChar ('\t'))
                marcas.set (linha.fromFirstOccurrenceOf ("\t", false, false),
                            linha.upToFirstOccurrenceOf ("\t", false, false));
    }
    juce::StringArray retirados;
    const juce::ValueTree base = baseDeFabrica (apvts);
    for (const auto& preset : factoryList())
    {
        const auto ficheiro = fileFor (preset.name);
        if (! ficheiro.existsAsFile())
            continue;
        const auto doFicheiro = leArvore (ficheiro);
        if (! doFicheiro.hasType (apvts.state.getType()))
            continue;   // ilegível: não se toca
        auto tree = base.createCopy();
        aplicaValores (tree, preset.values);
        const auto marcaAtual = marcaDeArvore (doFicheiro);
        // Intacto: com a marca de quando foi escrito, ou com os valores desta versão ou de uma antiga.
        bool intacto = marcaAtual == marcaDeArvore (tree);
        if (const auto marcaGuardada = marcas[preset.name]; marcaGuardada.isNotEmpty())
            intacto = intacto || marcaAtual == marcaGuardada;
        else
        {
            intacto = intacto || mesmosValores (doFicheiro, tree);
            for (const auto& antiga : versoesAntigas())
                if (juce::String (preset.name) == antiga.name)
                {
                    auto referencia = tree.createCopy();
                    aplicaValores (referencia, antiga.values);
                    intacto = intacto || mesmosValores (doFicheiro, referencia);
                }
        }
        if (intacto && ficheiro.deleteFile())
            retirados.add (preset.name);
    }
    for (auto* nome : fabricaRetirados)
    {
        const auto ficheiro = fileFor (nome);
        if (const auto marcaGuardada = marcas[nome]; marcaGuardada.isNotEmpty() && ficheiro.existsAsFile()
                                                         && marcaDe (ficheiro) == marcaGuardada && ficheiro.deleteFile())
            retirados.add (nome);
    }
    marker.deleteFile();
    ficheiroMarcas.deleteFile();
    return retirados;
}

juce::StringArray PresetManager::factoryNames()
{
    // v0.96: não há presets de fábrica (os que ficaram na pasta, mudados pelo utilizador, são dele).
    return {};
}

juce::StringArray PresetManager::nomesFabricaAntiga()
{
    juce::StringArray names;
    for (const auto& f : factoryList())
        names.add (f.name);
    return names;
}

const std::vector<PresetManager::Factory>& PresetManager::factoryList()
{
    // Presets de fábrica. Não trazem modelos NAM nem IR: ao carregar um, ficam os dos canais.
    // Os níveis (master) foram acertados com o amp interno (que saiu) para todos soarem ao mesmo
    // volume; com modelos NAM, o volume depende do modelo de cada canal.
    static const std::vector<Factory> factory = {
        { "Clean Brilhante", { { "amp", 0 }, { "gain", 3.0f }, { "treble", 6.5f },
                               { "reverb_on", 1 }, { "reverb_mix", 25.0f } } },
        { "Crunch Classico", { { "amp", 1 }, { "gain", 5.5f }, { "mid", 6.0f } } },
        { "Lead com Delay",  { { "amp", 2 }, { "gain", 7.0f }, { "boost_on", 1 }, { "gate_on", 1 },
                               { "delay_on", 1 }, { "delay_mix", 25.0f }, { "reverb_on", 1 },
                               { "master", -0.5f } } },   // v0.34: -0,5 dB, para ficar dentro dos ±2 dB
        // v0.12: mostram o que foi aparecendo depois.
        { "Sintetizador Quadrada", { { "amp", 0 }, { "gain", 3.0f }, { "synth_on", 1 }, { "synth_wave", 0 },
                                     { "synth_pos", 1 }, { "synth_mix", 50.0f }, { "synth_filter", 5.0f },
                                     { "synth_env", 6.0f }, { "reverb_on", 1 }, { "reverb_mix", 20.0f }, { "master", -3.0f } } },
        { "Pad Ambiente", { { "amp", 0 }, { "gain", 2.0f }, { "synth_on", 1 }, { "synth_wave", 3 },
                            { "synth_pos", 1 }, { "synth_mix", 60.0f }, { "synth_attack", 6.0f }, { "synth_filter", 5.0f },
                            { "reverb_on", 1 }, { "reverb_size", 66.4f }, { "reverb_mix", 35.0f },
                            { "delay_on", 1 }, { "delay_mix", 25.0f }, { "delay_fb", 45.0f }, { "master", 3.8f } } },
        { "Oitava em Acordes", { { "amp", 1 }, { "gain", 4.0f }, { "oct_on", 1 }, { "oct_mode", 1 },
                                 { "oct_level", 60.0f }, { "oct_dry", 80.0f }, { "master", -0.7f } } },
        { "Fuzz com Oitava", { { "amp", 0 }, { "gain", 3.0f }, { "fuzz_on", 1 }, { "fuzz_drive", 7.0f },
                               { "oct_on", 1 }, { "oct_mode", 1 }, { "oct_level", 70.0f }, { "oct_dry", 70.0f },
                               { "master", -2.4f } } },
        { "Arpejo Sobe e Desce", { { "amp", 0 }, { "gain", 3.0f }, { "arp_on", 1 }, { "arp_pattern", 2 },
                                   { "reverb_on", 1 }, { "reverb_size", 6.6f }, { "reverb_mix", 25.0f }, { "delay_on", 1 }, { "delay_mix", 20.0f },
                                   { "master", -0.7f } } },
        // v0.34: mostram o que apareceu até à v0.33 (gate automático, os dois Octaver, shimmer,
        // vozes do delay com ducking, EQ em POST, Boost Cozy e compressor em paralelo). Os master
        // acertam-se com a guitarra sintética dos testes, sem modelos (ver o teste dos volumes).
        { "Lead com Gate Auto", { { "amp", 2 }, { "gain", 8.0f }, { "gate_on", 1 }, { "gate_auto", 1 },
                                  { "gate_range", -70.0f }, { "gate_hold", 40.0f }, { "master", 0.0f } } },
        { "Baixo uma Oitava Abaixo", { { "amp", 0 }, { "gain", 2.5f }, { "oct_on", 1 }, { "oct_mode", 1 },
                                       { "oct_level", 90.0f }, { "oct_dry", 15.0f },
                                       { "comp_on", 1 }, { "comp_sustain", 6.0f }, { "master", 1.0f } } },
        { "Oitava Classica Suja", { { "amp", 1 }, { "gain", 5.0f }, { "oct_on", 1 }, { "oct_mode", 0 },
                                    { "oct_level", 70.0f }, { "oct_dry", 70.0f }, { "fuzz_on", 1 }, { "fuzz_drive", 6.0f },
                                    { "master", -1.0f } } },
        { "Pad Hall para o Hold", { { "amp", 0 }, { "gain", 2.5f }, { "reverb_on", 1 },
                                       { "reverb_size", 85.0f }, { "reverb_mix", 40.0f },
                                       { "reverb_predelay", 30.0f }, { "master", 0.0f } } },
        { "Delay Escuro com Ducking", { { "amp", 1 }, { "gain", 5.0f }, { "delay_on", 1 }, { "delay_highcut", 1500.0f },
                                        { "delay_mix", 35.0f }, { "delay_fb", 45.0f }, { "delay_duck", 60.0f },
                                        { "master", 0.0f } } },
        { "Clean com EQ no Fim", { { "amp", 0 }, { "gain", 3.0f }, { "geq_on", 1 }, { "geq_pos", 2 },
                                   { "geq_bands", 2 }, { "geq7_100", -3.0f }, { "geq7_400", -1.0f }, { "geq7_800", -2.0f },
                                   { "geq7_1600", 1.0f }, { "geq7_3200", 2.0f }, { "geq7_6400", 4.0f },
                                   { "reverb_on", 1 }, { "reverb_size", 19.7f }, { "reverb_mix", 25.0f }, { "master", 0.0f } } },
        { "Boost e Delay Escuro", { { "amp", 1 }, { "gain", 6.0f }, { "boost_on", 1 },
                                    { "boost_level", 8.0f }, { "delay_on", 1 }, { "delay_highcut", 1000.0f },
                                            { "delay_mix", 30.0f }, { "delay_duck", 40.0f }, { "master", -1.0f } } },
        { "Compressor em Paralelo", { { "amp", 0 }, { "gain", 3.0f }, { "comp_on", 1 }, { "comp_sustain", 8.0f },
                                      { "comp_attack", 15.0f }, { "comp_mix", 50.0f }, { "master", 0.0f } } },
    };
    return factory;
}

juce::String PresetManager::marcaDe (const juce::File& preset)
{
    const auto tree = leArvore (preset);
    return tree.isValid() ? marcaDeArvore (tree) : juce::String();
}

juce::StringArray PresetManager::escreveFabricaAntiga()
{
    // Cria os presets de fábrica que ainda não foram criados nesta pasta (os novos aparecem
    // quando o programa é atualizado) e atualiza os que continuam como a fábrica os deixou.
    // Um preset que o utilizador mudou fica como está, e um que apagou não volta.
    //   .fabrica: os nomes dos já criados, um por linha (as versões antigas também o leem).
    //   .fabrica-marcas: a marca de cada um quando foi escrito, para saber se alguém lhe mexeu.
    const auto marker = presetFolder.getChildFile (".fabrica");
    const auto ficheiroMarcas = presetFolder.getChildFile (".fabrica-marcas");
    juce::StringPairArray marcas;
    {
        juce::StringArray linhas;
        linhas.addLines (ficheiroMarcas.loadFileAsString());
        for (const auto& linha : linhas)
            if (linha.containsChar ('\t'))
                marcas.set (linha.fromFirstOccurrenceOf ("\t", false, false),
                            linha.upToFirstOccurrenceOf ("\t", false, false));
    }

    juce::StringArray created;
    created.addLines (marker.loadFileAsString());
    created.removeEmptyStrings();
    const auto existing = getNames();
    if (created.isEmpty())
        for (const auto& name : factoryNames())   // pasta de uma versão antiga: o que lá está conta como criado
            if (existing.contains (name))
                created.add (name);

    const auto& factory = factoryList();

    juce::ValueTree base = baseDeFabrica (apvts);
    base.removeProperty (BactoneProcessor::marcaComp108, nullptr);   // (são de antes: o volume do compressor acerta-se ao carregar)

    juce::StringArray atualizados;
    for (const auto& preset : factory)
    {
        auto tree = base.createCopy();
        aplicaValores (tree, preset.values);
        const auto marcaNova = marcaDeArvore (tree);
        const auto ficheiro = fileFor (preset.name);

        if (! ficheiro.existsAsFile())
        {
            // Preset novo nesta pasta. Se já tinha sido criado, foi o utilizador que o apagou.
            if (! created.contains (preset.name) && writeTree (tree, preset.name))
            {
                created.add (preset.name);
                marcas.set (preset.name, marcaNova);
            }
            continue;
        }
        created.addIfNotAlreadyThere (preset.name);

        const auto doFicheiro = leArvore (ficheiro);
        if (! doFicheiro.hasType (apvts.state.getType()))
            continue;   // ilegível: não se toca
        const auto marcaAtual = marcaDeArvore (doFicheiro);
        if (marcaAtual == marcaNova)
        {
            marcas.set (preset.name, marcaNova);
            continue;
        }

        // Está diferente do preset desta versão. Só se substitui se ninguém lhe mexeu.
        bool intacto = false;
        if (const auto marcaGuardada = marcas[preset.name]; marcaGuardada.isNotEmpty())
            intacto = marcaAtual == marcaGuardada;
        else
        {
            // Sem marca (pastas até à v0.19): intacto se tem os valores desta versão ou os de uma
            // versão antiga. Os ficheiros das versões mais antigas não têm os parâmetros que
            // apareceram depois; reescritos, ficam com eles e com a marca.
            intacto = mesmosValores (doFicheiro, tree);
            for (const auto& antiga : versoesAntigas())
                if (juce::String (preset.name) == antiga.name)
                {
                    auto referencia = tree.createCopy();
                    aplicaValores (referencia, antiga.values);
                    intacto = intacto || mesmosValores (doFicheiro, referencia);
                }
        }

        if (intacto && writeTree (tree, preset.name))
        {
            marcas.set (preset.name, marcaNova);
            atualizados.add (preset.name);
        }
    }

    // Os que deixaram de existir: o ficheiro sai se continua como a fábrica o deixou (a marca de
    // quando foi escrito); um que o utilizador mudou fica (abre sem o amp nativo).
    for (auto* nome : fabricaRetirados)
    {
        const auto ficheiro = fileFor (nome);
        if (const auto marcaGuardada = marcas[nome]; marcaGuardada.isNotEmpty() && ficheiro.existsAsFile()
                                                         && marcaDe (ficheiro) == marcaGuardada)
            ficheiro.deleteFile();
        marcas.remove (nome);
    }

    if (presetFolder.isDirectory())
    {
        marker.replaceWithText (created.joinIntoString ("\n"));
        juce::StringArray linhas;
        for (const auto& nome : marcas.getAllKeys())
            linhas.add (marcas[nome] + "\t" + nome);
        ficheiroMarcas.replaceWithText (linhas.joinIntoString ("\n"));
    }
    return atualizados;
}

