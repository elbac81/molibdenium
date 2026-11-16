#pragma once

#include "PluginProcessor.h"
#include "Aspeto.h"
#include "Palco.h"

// Um controlo (botão rotativo, interruptor, lista) em que o clique direito abre o menu do
// MIDI learn em vez de mexer no valor.
template <typename Base>
struct Learnable : Base
{
    using Base::Base;
    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        rightClick = e.mods.isPopupMenu();
        if (! rightClick)
            Base::mouseDown (e);
        else if (onRightClick)
            onRightClick();
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! rightClick) Base::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! rightClick)
            Base::mouseUp (e);
        rightClick = false;
    }

private:
    bool rightClick = false;
};

class BactoneEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit BactoneEditor (BactoneProcessor&);
    ~BactoneEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    // Um controlo de uma fila: botão rotativo com etiqueta, interruptor, lista,
    // ou um componente do próprio editor. As ligações aos parâmetros são declaradas
    // no fim para serem destruídas antes dos componentes.
    struct Control
    {
        std::unique_ptr<juce::Component> owned;
        juce::Component* comp = nullptr;
        bool fill = false;   // nas filas compactas, ocupa o espaço que sobra
        juce::String paramId;   // vazio nos componentes do próprio editor
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<SliderAttachment> sliderAttachment;
        std::unique_ptr<ButtonAttachment> buttonAttachment;
        std::unique_ptr<ComboBoxAttachment> comboAttachment;
    };

    struct Row
    {
        juce::String title;
        std::vector<std::unique_ptr<Control>> controls;
        juce::Rectangle<int> area;
        bool compact = false;
    };

    // Cada entrada: id do parâmetro e etiqueta (do botão rotativo, ou o texto do interruptor;
    // nullptr usa o nome do parâmetro).
    void addRow (const char* title, std::initializer_list<std::pair<const char*, const char*>> items, bool compact = false);
    void addParamControls (std::initializer_list<std::pair<const char*, const char*>> items);   // na última fila
    void addCustomControls (std::initializer_list<juce::Component*> components, juce::Component* fill = nullptr);

    void timerCallback() override;
    void refreshPresetList();
    void savePresetDialog();
    void chooseImpulseResponse();
    void chooseNamModel();
    int currentAmp() const;
    void colourAmpKnobs (juce::Colour colour);

    // MIDI learn
    void showMidiMenu (const juce::String& paramId, juce::Component* target);
    juce::String shownLearn, learnedSummary { "-" };
    juce::StringArray learnedIds;   // parâmetros com MIDI aprendido (levam uma marca)
    juce::TooltipWindow tooltipWindow { this, 700 };

    look::GuitarLookAndFeel lookAndFeel;
    BactoneProcessor& proc;
    std::vector<Row> rows;

    juce::ComboBox presetBox;
    juce::TextButton saveButton { "Guardar" }, deleteButton { "Apagar" };
    juce::TextButton abButton { "Som A" }, undoButton { "Desfazer" }, redoButton { "Refazer" }, stageButton { "Palco" };

    // Modo Palco (ver Palco.h): o ecrã inicial. "Controlos" mostra esta janela completa.
    std::unique_ptr<stage::StageView> stageView;
    bool stageMode = true;

public:
    void setStageMode (bool palco);
    bool isStageMode() const { return stageMode; }
    stage::StageView* getStageView() { return stageView.get(); }

private:
    bool keyPressed (const juce::KeyPress&) override;

    juce::TextButton loadIrButton { "Carregar IR..." }, clearIrButton { "Sem IR" };
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::TextButton loadNamButton { "Carregar .nam..." }, clearNamButton { "Sem modelo" };
    juce::Label namLabel, arpLabel;
    juce::TextButton tapButton { "Tap" };
    juce::String shownArp { "-" };
    juce::String arpStatusText() const;

    look::TunerDisplay tunerDisplay;

    juce::TextButton loopButton { "Gravar loop" }, loopStopButton { "Parar" }, loopClearButton { "Apagar loop" }, loopUndoButton { "Desfazer camada" },
                     recordButton { "Gravar DI" };
    juce::Label loopLabel;
    juce::String shownLoop { "-" }, lastRecording;
    void toggleRecording();
    juce::String loopStatusText();

    juce::Slider exprSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<SliderAttachment> exprAttachment;

    int shownAmp = -1;
    juce::String shownIr { "-" }, shownNam { "-" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneEditor)
};
