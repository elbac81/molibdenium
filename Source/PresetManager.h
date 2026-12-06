#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Presets em ficheiros XML (.bactone) em Documentos\Tonedraw\Presets.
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
    // Muda o nome de um preset (o ficheiro); falha se o novo já existe. O atual passa ao nome novo.
    bool rename (const juce::String& antigo, const juce::String& novo);

    // Cria os presets de fábrica em falta e atualiza os que ninguém alterou (ver o .cpp).
    // Devolve os nomes dos que foram atualizados.
    juce::StringArray createFactoryPresetsIfEmpty();

    // A marca de um ficheiro de preset: muda com qualquer valor, IR, modelo NAM ou botões guardados.
    static juce::String marcaDe (const juce::File& preset);

    struct FactoryValue { const char* id; float value; };
    // nativo: o canal (0 a 2) que o preset põe com o amp nativo (v0.42), ou -1 (fica como está).
    // coluna: o tipo da coluna nativa (colunanativa::Tipo) que esse canal leva (v0.43), ou -1 (a IR).
    struct Factory { const char* name; std::vector<FactoryValue> values; int nativo = -1; int coluna = -1; };
    static const std::vector<Factory>& factoryList();
    static juce::StringArray factoryNames();

    // Setlist: a lista ordenada de presets de um concerto, em Setlist.txt (um nome por linha),
    // ao lado da pasta dos presets.
    juce::File setlistFile() const { return presetFolder.getParentDirectory().getChildFile ("Setlist.txt"); }
    juce::StringArray loadSetlist() const;
    bool saveSetlist (const juce::StringArray& names) const;

    // Limpa um estado antes de o carregar: valores que não são números (NaN, infinito) voltam
    // à predefinição e os que estão fora da gama ficam no limite.
    static void sanitise (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree);
    // v0.50: os comandos que saíram dos pedais (ver o .cpp) e as contas da passagem.
    static void tiraComandosDaV050 (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree);
    static const std::vector<const char*>& comandosTirados();
    static float tamanhoDoHall (float t60);
    // O Corte de agudos do Digital para as repetições da Fita e do Analógico (medido com a guitarra
    // sintética dos testes). O corte do Digital está no laço: a primeira repetição sai inteira e só
    // as seguintes escurecem. A Fita fica perto (-3 dB acima dos 2 kHz); o Analógico, que cortava
    // também à entrada e à saída, fica mais brilhante mesmo com o corte no mínimo.
    static float corteDaFita (float) { return 1500.0f; }
    static constexpr float corteDoAnalogico = 1000.0f;
    static constexpr float misturaDaMola = 0.44f;   // -7 dB

private:
    juce::File fileFor (const juce::String& name) const;
    bool writeTree (const juce::ValueTree& tree, const juce::String& name) const;

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void()> onLoaded, onSaving;
    juce::File presetFolder;
    juce::String current;
};
