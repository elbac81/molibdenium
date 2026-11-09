#include "PluginEditor.h"

namespace
{
    const juce::Colour fundo  { 0xff1c1a18 };
    const juce::Colour painel { 0xff2a2622 };
    const juce::Colour brasa  { 0xffe0662a };
    const juce::Colour texto  { 0xffe8e0d4 };

    constexpr int headerHeight = 56;
    constexpr int rowTitleHeight = 24;
    constexpr int margin = 12;
}

BactoneEditor::BactoneEditor (BactoneProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    addRow ("PEDAIS", { { "gate_on", nullptr }, { "gate_thresh", "Limiar" },
                        { "boost_on", nullptr }, { "boost_level", "Nível" } });

    addRow ("AMP", { { "input", "Entrada" }, { "gain", "Gain" }, { "bass", "Graves" },
                     { "mid", "Médios" }, { "treble", "Agudos" }, { "master", "Master" },
                     { "cab", nullptr } });

    addRow ("EFEITOS", { { "delay_on", nullptr }, { "delay_time", "Tempo" }, { "delay_fb", "Repetições" },
                         { "delay_mix", "Mistura" }, { "reverb_on", nullptr }, { "reverb_size", "Sala" },
                         { "reverb_mix", "Mistura" } });

    setSize (820, 540);
}

void BactoneEditor::addRow (const char* title, std::initializer_list<std::pair<const char*, const char*>> items)
{
    Row row;
    row.title = title;

    for (const auto& [id, labelText] : items)
    {
        auto c = std::make_unique<Control>();
        auto* param = proc.params.getParameter (id);
        jassert (param != nullptr);

        if (labelText == nullptr)
        {
            c->button = std::make_unique<juce::ToggleButton> (param->getName (30));
            c->button->setColour (juce::ToggleButton::textColourId, texto);
            c->button->setColour (juce::ToggleButton::tickColourId, brasa);
            addAndMakeVisible (*c->button);
            c->buttonAttachment = std::make_unique<ButtonAttachment> (proc.params, id, *c->button);
        }
        else
        {
            c->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
            c->slider->setColour (juce::Slider::rotarySliderFillColourId, brasa);
            c->slider->setColour (juce::Slider::thumbColourId, texto);
            c->slider->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            addAndMakeVisible (*c->slider);

            c->label = std::make_unique<juce::Label> (juce::String(), juce::String::fromUTF8 (labelText));
            c->label->setJustificationType (juce::Justification::centred);
            c->label->setColour (juce::Label::textColourId, texto);
            addAndMakeVisible (*c->label);

            c->sliderAttachment = std::make_unique<SliderAttachment> (proc.params, id, *c->slider);
        }

        row.controls.push_back (std::move (c));
    }

    rows.push_back (std::move (row));
}

void BactoneEditor::paint (juce::Graphics& g)
{
    g.fillAll (fundo);

    g.setColour (brasa);
    g.setFont (juce::FontOptions (28.0f, juce::Font::bold));
    g.drawText ("BACTONE", margin + 8, 8, 300, headerHeight - 16, juce::Justification::centredLeft);

    g.setColour (texto.withAlpha (0.5f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("v0.2", getWidth() - 80, 8, 60, headerHeight - 16, juce::Justification::centredRight);

    for (const auto& row : rows)
    {
        g.setColour (painel);
        g.fillRoundedRectangle (row.area.toFloat(), 8.0f);

        g.setColour (brasa.withAlpha (0.8f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (row.title, row.area.getX() + 12, row.area.getY() + 4, 200, rowTitleHeight - 4,
                    juce::Justification::centredLeft);
    }
}

void BactoneEditor::resized()
{
    auto area = getLocalBounds().reduced (margin).withTrimmedTop (headerHeight - margin);
    const int rowHeight = (area.getHeight() - margin * ((int) rows.size() - 1)) / (int) rows.size();

    for (auto& row : rows)
    {
        row.area = area.removeFromTop (rowHeight);
        area.removeFromTop (margin);

        auto inner = row.area.reduced (8).withTrimmedTop (rowTitleHeight - 4);
        const int w = inner.getWidth() / (int) row.controls.size();

        for (auto& c : row.controls)
        {
            auto col = inner.removeFromLeft (w);
            if (c->button != nullptr)
                c->button->setBounds (col.withSizeKeepingCentre (juce::jmin (w - 8, 100), 28));
            else
            {
                c->label->setBounds (col.removeFromTop (18));
                c->slider->setBounds (col.reduced (4, 0));
            }
        }
    }
}
