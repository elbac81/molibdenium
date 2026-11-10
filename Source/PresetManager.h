#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Presets em ficheiros XML (.bactone) em Documentos\Guitar for Idiots\Presets.
// Um preset guarda todos os parâmetros e o caminho da IR da cabine.
class PresetManager
{
public:
    // afterLoad: depois de carregar um preset. beforeSave: antes de guardar (para pôr no estado
    // o que ainda lá não está, como os botões do canal atual).
    PresetManager (juce::AudioProcessorValueTreeState& state, std::function<void()> afterLoad,
                   std::function<void()> beforeSave = {});

    void setFolder (const juce::File& folder) { presetFolder = folder; }
    juce::File getFolder() const { return presetFolder; }

    juce::StringArray getNames() const;
    juce::String getCurrent() const { return current; }

    bool save (const juce::String& name);
    bool load (const juce::String& name);
    bool remove (const juce::String& name);

    // Cria os presets de fábrica se a pasta ainda não tiver nenhum.
    void createFactoryPresetsIfEmpty();

    // Limpa um estado antes de o carregar: valores que não são números (NaN, infinito) voltam
    // à predefinição e os que estão fora da gama ficam no limite.
    static void sanitise (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree);

private:
    juce::File fileFor (const juce::String& name) const;
    bool writeTree (const juce::ValueTree& tree, const juce::String& name) const;

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void()> onLoaded, onSaving;
    juce::File presetFolder;
    juce::String current;
};
