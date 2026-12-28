#pragma once

#include "PluginProcessor.h"
#include "Aspeto.h"
#include "Palco.h"
#include "GuardaPalco.h"

// A janela do programa e do plugin: só o Palco (ver Palco.h), que a ocupa toda. O editor trata do
// que é da janela: o menu do MIDI learn, o Gravar DI, o Ctrl+S (gravar o patch), o Ctrl+Z / Ctrl+Y e o
// relógio que atualiza o Palco. (A janela antiga de controlos saiu na v0.21.)
class BactoneEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit BactoneEditor (BactoneProcessor&);
    ~BactoneEditor() override;

    void resized() override;
    stage::StageView* getStageView() { return stageView.get(); }
    juce::String dicaDe (juce::Component& c) { return tooltipWindow.getTipFor (c); }   // a dica que se mostrava agora (para os testes)

private:
    void timerCallback() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;   // largar as teclas 4, 5 e 6 (as do Octaver)
    void checkHeldKeys();

    void showMidiMenu (const juce::String& paramId, juce::Component* target);
    void toggleRecording();

    look::GuitarLookAndFeel lookAndFeel;   // as janelas de aviso e a de guardar o preset
    // (v1.16) As dicas podem desligar-se nas Opções: desligadas, nenhum componente tem dica para mostrar.
    struct Dicas : juce::TooltipWindow
    {
        using juce::TooltipWindow::TooltipWindow;
        std::function<bool()> ligadas;
        juce::String getTipFor (juce::Component& c) override
        {
            return ligadas != nullptr && ! ligadas() ? juce::String() : juce::TooltipWindow::getTipFor (c);
        }
    };
    Dicas tooltipWindow { this, 700 };
    // (v1.05, só no programa) A placa que desaparece e volta, os controladores MIDI e o estado guardado a tocar.
    std::unique_ptr<guarda::Placa> guardaPlaca;
    guarda::Estado guardaEstado;
    double proximaGuarda = 0.0;
    void preparaGuarda();
    void tiqueDaGuarda();
    bool opcoesDoTituloEscondidas = false;   // o «Options» da barra do título do programa (v0.80)
    int ritmo = 20;   // as voltas do temporizador por segundo (10 com a poupança de CPU, v0.34)
    BactoneProcessor& proc;
    std::unique_ptr<stage::StageView> stageView;
    juce::String lastRecording;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneEditor)
};
