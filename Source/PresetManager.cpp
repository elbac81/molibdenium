#include "PresetManager.h"
#include "PluginProcessor.h"
#include "PastaUtilizador.h"
#include "ColunaNativa.h"

namespace
{
    const juce::String extension = ".bactone";

    // O que um preset pode guardar além dos parâmetros, e que os de fábrica não têm.
    const char* const propriedadesDoUtilizador[] = { "irPath", "irPath0", "irPath1", "irPath2", "nam0", "nam1", "nam2",
                                                     "knobs0", "knobs1", "knobs2", "nativo0", "nativo1", "nativo2",
                                                     "nativoVar0", "nativoVar1", "nativoVar2", "coluna0", "coluna1", "coluna2" };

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

    // Num preset de fábrica com o amp nativo (v0.42), o canal que o liga. Não é o "nativoN" do
    // utilizador: esse, sozinho, faria o preset ficar sem os modelos e as IR dos canais (ver load).
    const juce::Identifier nativoDeFabrica ("nativoFabrica");
    // E a coluna nativa que esse canal leva (a de um texto de colunanativa::paraTexto), se levar.
    const juce::Identifier colunaDeFabrica ("colunaFabrica");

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

void PresetManager::sanitise (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree)
{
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
    // Parâmetros novos que, num estado de antes, ficam com outro valor que não o de origem (para
    // o som não mudar): o limiar automático do gate (v0.31) vem desligado.
    if (tree.getChildWithProperty ("id", "gate_on").isValid() && ! tree.getChildWithProperty ("id", "gate_auto").isValid())
    {
        juce::ValueTree novo ("PARAM");
        novo.setProperty ("id", "gate_auto", nullptr);
        novo.setProperty ("value", 0.0f, nullptr);
        tree.appendChild (novo, nullptr);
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
//   - Delay: só o Digital. A Fita e o Analógico eram mais escuros nas repetições: passam a Digital
//     com o Corte de agudos mais abaixo (se ainda não estava; ver corteDaFita).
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
    const int voz = juce::roundToInt (le ("delay_voice", 0.0f));
    if (voz != 0)
    {
        const float idade = juce::jlimit (0.0f, 1.0f, le ("delay_age", 30.0f) * 0.01f);
        const float corte = voz == 1 ? corteDaFita (idade) : corteDoAnalogico;
        filho ("delay_highcut").setProperty ("value", juce::jmin (le ("delay_highcut", fx::DelayVoz::agudoOrigem), corte), nullptr);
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
        "delay_voice", "delay_age",
        "reverb_type", "reverb_damp", "reverb_shimmer", "reverb_shimmer_int" };
    // v0.53: os do Overdrive (graves, médios, aperto, mistura, alimentação e qualidade) voltaram.
    return ids;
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

    // Um preset sem modelos NAM nem IR guardados (os de fábrica, ou um guardado antes de haver
    // modelos) fica com os que estão nos canais: sem amp interno, um canal sem modelo passa a
    // guitarra direta, e o preset deixava os três canais sem som de amp.
    // O amp nativo de cada canal (v0.41) conta como o modelo: um preset com modelos e sem "nativoN"
    // fica com o NAM (ou o som direto) nesse canal, como foi gravado.
    static const char* const doSom[] = { "nam0", "nam1", "nam2", "irPath", "irPath0", "irPath1", "irPath2",
                                         "nativo0", "nativo1", "nativo2", "nativoVar0", "nativoVar1", "nativoVar2",
                                         "coluna0", "coluna1", "coluna2" };
    if (std::none_of (std::begin (doSom), std::end (doSom), [&] (const char* p) { return tree.hasProperty (p); }))
        for (auto* p : doSom)
            if (apvts.state.hasProperty (p))
                tree.setProperty (p, apvts.state.getProperty (p), nullptr);
    // Os de fábrica com o amp nativo ligam-no no canal deles e deixam o resto (modelos e IR dos
    // canais) como estava, como os outros.
    if (tree.hasProperty (nativoDeFabrica))
    {
        const int canal = (int) tree.getProperty (nativoDeFabrica);
        if (canal >= 0 && canal <= 2)
        {
            tree.setProperty ("nativo" + juce::String (canal), true, nullptr);
            if (tree.hasProperty (colunaDeFabrica))
                tree.setProperty ("coluna" + juce::String (canal), tree.getProperty (colunaDeFabrica), nullptr);
        }
        tree.removeProperty (nativoDeFabrica, nullptr);
        tree.removeProperty (colunaDeFabrica, nullptr);
    }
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

juce::StringArray PresetManager::factoryNames()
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
        // v0.42: o amp nativo, sem modelos NAM nem IR. Depois do nome, o canal que fica com o nativo
        // e (v0.43) a coluna nativa que esse canal leva (colunanativa::Tipo). Os master põem-nos ao
        // volume do amp nativo com o Drive a 4 (o de um NAM), não ao da guitarra direta dos outros
        // (v0.43: Blues -2,3 → -3,0 e Alto Ganho -1,5 → -0,5, com a coluna nativa).
        { "Amp Nativo Limpo", { { "amp", 0 }, { "gain", 3.5f }, { "treble", 6.0f }, { "amp_presence", 5.5f },
                                { "reverb_on", 1 }, { "reverb_size", 6.6f }, { "reverb_mix", 20.0f }, { "master", 1.0f } }, 0, 1 },
        { "Amp Nativo Blues", { { "amp", 1 }, { "gain", 4.5f }, { "mid", 6.0f }, { "amp_power", 6.0f },
                                { "master", -3.0f } }, 1, 0 },
        { "Amp Nativo Rock", { { "amp", 1 }, { "gain", 7.5f }, { "bass", 5.5f }, { "treble", 6.0f },
                               { "amp_presence", 6.0f }, { "master", -3.4f } }, 1, 3 },
        { "Amp Nativo Alto Ganho", { { "amp", 2 }, { "gain", 7.0f }, { "mid", 4.0f }, { "amp_depth", 6.5f },
                                     { "gate_on", 1 }, { "gate_auto", 1 }, { "master", -0.5f } }, 2, 3 },
    };
    return factory;
}

juce::String PresetManager::marcaDe (const juce::File& preset)
{
    const auto tree = leArvore (preset);
    return tree.isValid() ? marcaDeArvore (tree) : juce::String();
}

juce::StringArray PresetManager::createFactoryPresetsIfEmpty()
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

    // Parte do estado por omissão de cada parâmetro e muda só o que o preset define.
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
    // Sem a ordem dos pedais nem as filas de quem os cria: um preset de fábrica soa com a ordem de
    // sempre (a de até à v0.35, que o processador põe ao carregá-lo; ver BactoneProcessor::leOrdemDoEstado)
    // e mostra os pedais de origem e os que liga.
    for (auto* property : { "ordemFrente", "ordemLoop", "ordemV", "naFila" })
        base.removeProperty (property, nullptr);

    juce::StringArray atualizados;
    for (const auto& preset : factory)
    {
        auto tree = base.createCopy();
        aplicaValores (tree, preset.values);
        if (preset.nativo >= 0)
            tree.setProperty (nativoDeFabrica, preset.nativo, nullptr);
        if (preset.nativo >= 0 && preset.coluna >= 0)
        {
            auto aj = colunanativa::deOrigem (preset.coluna);
            aj.ligada = true;
            tree.setProperty (colunaDeFabrica, colunanativa::paraTexto (aj), nullptr);
        }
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

juce::StringArray PresetManager::loadSetlist() const
{
    juce::StringArray names;
    names.addLines (setlistFile().loadFileAsString());
    names.trim();
    names.removeEmptyStrings();
    return names;
}

bool PresetManager::saveSetlist (const juce::StringArray& names) const
{
    const auto file = setlistFile();
    return file.getParentDirectory().createDirectory() && file.replaceWithText (names.joinIntoString ("\n"));
}
