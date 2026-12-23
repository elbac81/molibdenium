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
    void esquece() { current.clear(); }   // v1.07: o som passou a ser o de um patch, e não o do preset

    bool save (const juce::String& name);
    bool load (const juce::String& name);
    bool remove (const juce::String& name);
    // Muda o nome de um preset (o ficheiro); falha se o novo já existe. O atual passa ao nome novo.
    bool rename (const juce::String& antigo, const juce::String& novo);

    // v0.96: não há presets de fábrica (pedido do utilizador: sem modelo NAM não têm interesse; só os
    // patches dele). retiraFabrica apaga da pasta os que as versões até à v0.95 lá deixaram e que
    // continuam como a fábrica os deixou (um que o utilizador mudou fica, como dele). Devolve os
    // nomes dos apagados. Corre ao abrir o programa.
    juce::StringArray retiraFabrica();
    // Escreve os presets de fábrica como as versões até à v0.95 (criar os que faltam, atualizar os
    // intactos). Só para os testes e as capturas: simula a pasta de uma versão antiga.
    juce::StringArray escreveFabricaAntiga();

    // A marca de um ficheiro de preset: muda com qualquer valor, IR, modelo NAM ou botões guardados.
    static juce::String marcaDe (const juce::File& preset);

    struct FactoryValue { const char* id; float value; };
    struct Factory { const char* name; std::vector<FactoryValue> values; };
    static const std::vector<Factory>& factoryList();   // os de fábrica das versões até à v0.95
    static juce::StringArray factoryNames();         // v0.96: vazio (não há presets de fábrica)
    static juce::StringArray nomesFabricaAntiga();   // os nomes dos de factoryList()


    // Limpa um estado antes de o carregar: valores que não são números (NaN, infinito) voltam
    // à predefinição e os que estão fora da gama ficam no limite.
    static void sanitise (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree);
    // v1.05: o Output é o volume da sala, não do som: um preset ou um patch não lhe mexe.
    // v1.06: a captura NAM era um modo do Overdrive e passou a ser um pedal. Um estado, preset ou patch de antes que a usasse
    // fica com o pedal NAM ligado, no mesmo sítio e com o mesmo som, e o Overdrive desligado.
    static void pedalNamDeAntes (juce::ValueTree& tree);
    static void mantemSaida (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree);
    // v0.61: o gate de um estado ou preset de antes passa ao de origem de agora (só no programa).
    static void gateDaV061 (juce::ValueTree& tree, bool noPrograma);
    // v0.62: o delay de um estado de antes (com vozes) passa ao de agora (ver o .cpp).
    static void delayDaV062 (juce::ValueTree& tree, bool noPrograma);
    // v1.08: o compressor compensa o volume todo; o Nível de um estado de antes acerta-se para soar com o mesmo volume.
    static void compressorDaV108 (juce::ValueTree& tree);
    // v0.50: os comandos que saíram dos pedais (ver o .cpp) e as contas da passagem.
    static void tiraComandosDaV050 (juce::AudioProcessorValueTreeState& state, juce::ValueTree& tree);
    static const std::vector<const char*>& comandosTirados();
    static float tamanhoDoHall (float t60);
    static constexpr float misturaDaMola = 0.44f;   // -7 dB

private:
    juce::File fileFor (const juce::String& name) const;
    bool writeTree (const juce::ValueTree& tree, const juce::String& name) const;

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void()> onLoaded, onSaving;
    juce::File presetFolder;
    juce::String current;
};
