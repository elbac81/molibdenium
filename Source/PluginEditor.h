#pragma once

#include "PluginProcessor.h"

class BactoneEditor : public juce::AudioProcessorEditor
{
public:
    explicit BactoneEditor (BactoneProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    // Um botão rotativo com etiqueta, ou um interruptor. As ligações ao parâmetro
    // são declaradas no fim para serem destruídas antes dos componentes.
    struct Control
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::ToggleButton> button;
        std::unique_ptr<SliderAttachment> sliderAttachment;
        std::unique_ptr<ButtonAttachment> buttonAttachment;
    };

    struct Row
    {
        juce::String title;
        std::vector<std::unique_ptr<Control>> controls;
        juce::Rectangle<int> area;
    };

    // Cada entrada: id do parâmetro e etiqueta (nullptr = só interruptor, usa o nome do parâmetro).
    void addRow (const char* title, std::initializer_list<std::pair<const char*, const char*>> items);

    BactoneProcessor& proc;
    std::vector<Row> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BactoneEditor)
};
