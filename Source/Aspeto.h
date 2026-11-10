#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Afinador.h"

// Aspeto da janela: cores, botões rotativos de amplificador, interruptores com LED e o mostrador
// do afinador. Tudo desenhado com o JUCE, sem imagens.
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
    };

    // Mostrador do afinador: nota, frequência e uma agulha de -50 a +50 cents.
    class TunerDisplay : public juce::Component
    {
    public:
        void setReading (const tuner::Reading& reading, bool enabled);
        void paint (juce::Graphics&) override;

    private:
        tuner::Reading shown;
        bool on = false;
        float smoothCents = 0.0f;
        int heldFrames = 0;
    };
}
