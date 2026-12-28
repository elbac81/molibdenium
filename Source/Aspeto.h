#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Aspeto das janelas do JUCE que o Palco não desenha (os avisos e a de guardar o preset): cores,
// botões, listas e interruptores. Tudo desenhado com o JUCE, sem imagens.
namespace look
{
    namespace colours
    {
        const juce::Colour fundo  { 0xff17150f };
        const juce::Colour painel { 0xff26221c };
        const juce::Colour brasa  { 0xffe0662a };
        const juce::Colour texto  { 0xffe8e0d4 };
        const juce::Colour apagado { 0xff6c645a };
        const juce::Colour verde  { 0xff4cd964 };
        const juce::Colour ambar  { 0xffffb020 };
        const juce::Colour vermelho { 0xffe03a3a };
    }

    class GuitarLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        GuitarLookAndFeel();

        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                               float startAngle, float endAngle, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                               float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& background,
                                   bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int width, int height, bool down, int buttonX, int buttonY,
                           int buttonW, int buttonH, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
        // (v1.16, queixa do utilizador: «estes tooltips estão difíceis de ler») As dicas: fundo opaco com contorno, letra normal (não
        // negrito) maior, alinhada à esquerda, com margem e espaço entre linhas, e por baixo do rato (por cima se não couber).
        juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
        void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
        static juce::TextLayout textoDaDica (const juce::String& text);
        static constexpr int dicaLargura = 340, dicaMargemX = 13, dicaMargemY = 10;
    };
}
