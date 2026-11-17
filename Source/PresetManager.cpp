#include "PresetManager.h"

namespace
{
    const juce::String extension = ".bactone";
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, std::function<void()> afterLoad,
                              std::function<void()> beforeSave)
    : apvts (state), onLoaded (std::move (afterLoad)), onSaving (std::move (beforeSave)),
      presetFolder (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                        .getChildFile ("Guitar for Idiots").getChildFile ("Presets"))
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
}

bool PresetManager::load (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (fileFor (name));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);
    sanitise (apvts, tree);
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

juce::StringArray PresetManager::factoryNames()
{
    juce::StringArray names;
    for (const auto& f : factoryList())
        names.add (f.name);
    return names;
}

const std::vector<PresetManager::Factory>& PresetManager::factoryList()
{
    // Presets de fábrica. Os níveis (master) estão acertados para todos soarem ao mesmo volume
    // (teste "volumes" com a guitarra sintética).
    static const std::vector<Factory> factory = {
        { "Clean Brilhante", { { "amp", 0 }, { "gain", 3.0f }, { "treble", 6.5f },
                               { "reverb_on", 1 }, { "reverb_mix", 25.0f } } },
        { "Crunch Classico", { { "amp", 1 }, { "gain", 5.5f }, { "mid", 6.0f } } },
        { "Lead com Delay",  { { "amp", 2 }, { "gain", 7.0f }, { "boost_on", 1 }, { "gate_on", 1 },
                               { "delay_on", 1 }, { "delay_mix", 25.0f }, { "reverb_on", 1 } } },
        // v0.12: mostram o que foi aparecendo depois.
        { "Sintetizador Quadrada", { { "amp", 0 }, { "gain", 3.0f }, { "synth_on", 1 }, { "synth_wave", 0 },
                                     { "synth_pos", 1 }, { "synth_mix", 50.0f }, { "synth_filter", 5.0f },
                                     { "synth_env", 6.0f }, { "reverb_on", 1 }, { "reverb_mix", 20.0f } } },
        { "Pad Ambiente", { { "amp", 0 }, { "gain", 2.0f }, { "synth_on", 1 }, { "synth_wave", 3 },
                            { "synth_pos", 1 }, { "synth_mix", 60.0f }, { "synth_attack", 6.0f }, { "synth_filter", 5.0f },
                            { "reverb_on", 1 }, { "reverb_size", 85.0f }, { "reverb_mix", 35.0f },
                            { "delay_on", 1 }, { "delay_mix", 25.0f }, { "delay_fb", 45.0f }, { "master", 4.5f } } },
        { "Oitava em Acordes", { { "amp", 1 }, { "gain", 4.0f }, { "oct_on", 1 }, { "oct_mode", 2 },
                                 { "oct_level", 60.0f }, { "oct_dry", 80.0f }, { "master", -1.0f } } },
        { "Fuzz com Oitava", { { "amp", 0 }, { "gain", 3.0f }, { "fuzz_on", 1 }, { "fuzz_drive", 7.0f },
                               { "oct_on", 1 }, { "oct_mode", 1 }, { "oct_level", 70.0f }, { "oct_dry", 70.0f },
                               { "master", -12.0f } } },
        { "Arpejo Sobe e Desce", { { "amp", 0 }, { "gain", 3.0f }, { "arp_on", 1 }, { "arp_pattern", 2 },
                                   { "reverb_on", 1 }, { "reverb_mix", 25.0f }, { "delay_on", 1 }, { "delay_mix", 20.0f },
                                   { "master", -2.0f } } },
    };
    return factory;
}

void PresetManager::createFactoryPresetsIfEmpty()
{
    // Cria os presets de fábrica que ainda não foram criados nesta pasta (os novos aparecem
    // quando o programa é atualizado). Um preset de fábrica que o utilizador apagou ou mudou
    // não volta: a lista dos já criados fica no ficheiro ".fabrica".
    const auto marker = presetFolder.getChildFile (".fabrica");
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
                child.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
    for (auto* property : { "irPath", "nam0", "nam1", "nam2", "knobs0", "knobs1", "knobs2" })
        base.removeProperty (property, nullptr);

    for (const auto& preset : factory)
    {
        if (created.contains (preset.name))
            continue;
        auto tree = base.createCopy();
        for (const auto& v : preset.values)
            if (auto child = tree.getChildWithProperty ("id", juce::String (v.id)); child.isValid())
                child.setProperty ("value", v.value, nullptr);
        if (writeTree (tree, preset.name))
            created.add (preset.name);
    }
    if (presetFolder.isDirectory())
        marker.replaceWithText (created.joinIntoString ("\n"));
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
