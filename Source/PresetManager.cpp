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

void PresetManager::createFactoryPresetsIfEmpty()
{
    if (! getNames().isEmpty())
        return;

    struct Value { const char* id; float value; };
    struct Factory { const char* name; std::vector<Value> values; };

    const Factory factory[] = {
        { "Clean Brilhante", { { "amp", 0 }, { "gain", 3.0f }, { "treble", 6.5f },
                               { "reverb_on", 1 }, { "reverb_mix", 25.0f } } },
        { "Crunch Classico", { { "amp", 1 }, { "gain", 5.5f }, { "mid", 6.0f } } },
        { "Lead com Delay",  { { "amp", 2 }, { "gain", 7.0f }, { "boost_on", 1 }, { "gate_on", 1 },
                               { "delay_on", 1 }, { "delay_mix", 25.0f }, { "reverb_on", 1 } } },
    };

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
        auto tree = base.createCopy();
        for (const auto& v : preset.values)
            if (auto child = tree.getChildWithProperty ("id", juce::String (v.id)); child.isValid())
                child.setProperty ("value", v.value, nullptr);
        writeTree (tree, preset.name);
    }
}
