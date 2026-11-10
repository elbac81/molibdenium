#include "Aspeto.h"
#include "Arpejador.h"

namespace look
{
using namespace colours;

GuitarLookAndFeel::GuitarLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, painel.brighter (0.12f));
    setColour (juce::ComboBox::textColourId, texto);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::black.withAlpha (0.4f));
    setColour (juce::ComboBox::arrowColourId, brasa);
    setColour (juce::PopupMenu::backgroundColourId, painel.brighter (0.05f));
    setColour (juce::PopupMenu::textColourId, texto);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, brasa.withAlpha (0.8f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::TextButton::buttonColourId, painel.brighter (0.15f));
    setColour (juce::TextButton::textColourOffId, texto);
    setColour (juce::Label::textColourId, texto);
    setColour (juce::Slider::textBoxTextColourId, texto.withAlpha (0.85f));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, brasa);
    setColour (juce::AlertWindow::backgroundColourId, painel);
    setColour (juce::AlertWindow::textColourId, texto);
    setColour (juce::TextEditor::backgroundColourId, fundo);
    setColour (juce::TextEditor::textColourId, texto);
    setColour (juce::ResizableWindow::backgroundColourId, fundo);
}

void GuitarLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                          float startAngle, float endAngle, juce::Slider& slider)
{
    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float size = (float) juce::jmin (width, height) - 6.0f;
    const auto centre = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).getCentre();
    const float radius = size * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    // Arco de fundo e arco do valor, por fora do botão.
    const float arcRadius = radius - 2.0f, arcWidth = juce::jmax (2.5f, radius * 0.1f);
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.strokePath (track, juce::PathStrokeType (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // O botão: preto com reflexo, como os de um amplificador, e um anel de metal.
    const float knobRadius = radius * 0.72f;
    const auto knob = juce::Rectangle<float> (knobRadius * 2.0f, knobRadius * 2.0f).withCentre (centre);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (knob.translated (0.0f, 2.0f));
    juce::ColourGradient body (juce::Colour (0xff4a443c), centre.x, knob.getY(),
                               juce::Colour (0xff141210), centre.x, knob.getBottom(), false);
    g.setGradientFill (body);
    g.fillEllipse (knob);
    g.setColour (juce::Colour (0xffb8a888).withAlpha (0.55f));
    g.drawEllipse (knob.reduced (1.0f), 1.5f);

    // Ponteiro
    juce::Path pointer;
    const float pw = juce::jmax (2.0f, knobRadius * 0.12f);
    pointer.addRoundedRectangle (-pw * 0.5f, -knobRadius + 3.0f, pw, knobRadius * 0.55f, pw * 0.5f);
    g.setColour (slider.isEnabled() ? texto : apagado);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void GuitarLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                          float, float, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearHorizontal)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, pos, 0.0f, 0.0f, style, slider);
        return;
    }
    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float cy = (float) y + (float) height * 0.5f;
    const auto trackArea = juce::Rectangle<float> ((float) x, cy - 4.0f, (float) width, 8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (trackArea, 4.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (trackArea.withRight (pos), 4.0f);
    g.setColour (texto);
    g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ pos, cy }));
}

void GuitarLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    // Como um interruptor de pedal: um LED que acende e o nome ao lado.
    auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);

    g.setColour (painel.brighter (highlighted ? 0.22f : 0.14f));
    g.fillRoundedRectangle (area, 6.0f);
    g.setColour (on ? accent.withAlpha (0.8f) : juce::Colours::black.withAlpha (0.4f));
    g.drawRoundedRectangle (area, 6.0f, 1.2f);

    const float led = juce::jmin (12.0f, area.getHeight() - 8.0f);
    const auto ledArea = juce::Rectangle<float> (led, led).withCentre ({ area.getX() + 6.0f + led * 0.5f, area.getCentreY() });
    if (on)
    {
        g.setColour (accent.withAlpha (0.35f));
        g.fillEllipse (ledArea.expanded (3.0f));
    }
    g.setColour (on ? accent : juce::Colour (0xff3a342c));
    g.fillEllipse (ledArea);

    g.setColour (on ? texto : texto.withAlpha (0.65f));
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawFittedText (b.getButtonText(), area.withTrimmedLeft (led + 12.0f).toNearestInt().reduced (2, 0),
                      juce::Justification::centredLeft, 2, 0.8f);
}

void GuitarLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& background,
                                              bool highlighted, bool down)
{
    auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    auto c = background;
    if (! b.isEnabled()) c = c.withMultipliedAlpha (0.5f);
    else if (down)       c = brasa.withAlpha (0.8f);
    else if (highlighted) c = c.brighter (0.1f);
    g.setColour (c);
    g.fillRoundedRectangle (area, 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.drawRoundedRectangle (area, 6.0f, 1.0f);
}

void GuitarLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto area = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (1.0f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (area, 6.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (area, 6.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) width - 18.0f, ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 5.0f, ay - 3.0f, ax + 5.0f, ay - 3.0f, ax, ay + 4.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

juce::Font GuitarLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::FontOptions (14.0f);
}

juce::Font GuitarLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return juce::FontOptions (13.0f, juce::Font::bold);
}

// --- Afinador ---

void TunerDisplay::setReading (const tuner::Reading& r, bool enabled)
{
    on = enabled;
    if (r.valid)
    {
        // A agulha mexe-se suavemente; a mesma nota não salta.
        smoothCents = (shown.valid && shown.midiNote == r.midiNote) ? smoothCents + 0.5f * (r.cents - smoothCents) : r.cents;
        shown = r;
        heldFrames = 0;
    }
    else if (++heldFrames > 8)   // a nota fica no ecrã ~0,4 s depois de acabar
        shown = {};
    repaint();
}

void TunerDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (area, 6.0f);

    if (! on)
    {
        g.setColour (texto.withAlpha (0.6f));
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (juce::String::fromUTF8 ("Liga para afinar (a saída fica em silêncio)."),
                    area.reduced (10.0f, 0.0f), juce::Justification::centredLeft);
        return;
    }
    if (! shown.valid)
    {
        g.setColour (texto.withAlpha (0.6f));
        g.setFont (juce::FontOptions (14.0f));
        g.drawText ("Toca uma corda solta...", area.reduced (10.0f, 0.0f), juce::Justification::centredLeft);
        return;
    }

    const float c = smoothCents, a = std::abs (c);
    const auto colour = a <= 3.0f ? verde : (a <= 15.0f ? ambar : vermelho);

    // Nota e frequência, à esquerda.
    auto noteArea = area.removeFromLeft (shown.string > 0 ? 190.0f : 150.0f);
    g.setColour (colour);
    g.setFont (juce::FontOptions (juce::jmin (28.0f, area.getHeight()), juce::Font::bold));
    g.drawText (arp::noteName (shown.midiNote, true), noteArea.removeFromLeft (80.0f), juce::Justification::centred);
    g.setColour (texto.withAlpha (0.7f));
    g.setFont (juce::FontOptions (12.0f));
    juce::String detail;
    if (shown.string > 0)
        detail << shown.string << juce::String::fromUTF8 (".ª corda  ");
    detail << (c >= 0 ? "+" : "") << juce::roundToInt (c) << " cents\n" << juce::String (shown.hz, 1) << " Hz";
    g.drawFittedText (detail, noteArea.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);

    // Escala de -50 a +50 cents e a agulha.
    auto scale = area.reduced (14.0f, 8.0f);
    const float cy = scale.getCentreY();
    g.setColour (texto.withAlpha (0.25f));
    for (int k = -50; k <= 50; k += 10)
    {
        const float px = scale.getX() + scale.getWidth() * (float) (k + 50) / 100.0f;
        const float h = k == 0 ? scale.getHeight() * 0.5f : scale.getHeight() * 0.22f;
        g.drawLine (px, cy - h, px, cy + h, k == 0 ? 2.0f : 1.0f);
    }
    g.setColour (verde.withAlpha (0.18f));
    g.fillRect (juce::Rectangle<float> (scale.getWidth() * 0.06f, scale.getHeight()).withCentre ({ scale.getCentreX(), cy }));

    const float nx = scale.getX() + scale.getWidth() * (juce::jlimit (-50.0f, 50.0f, c) + 50.0f) / 100.0f;
    g.setColour (colour);
    g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, scale.getHeight()).withCentre ({ nx, cy }), 2.5f);
}
}
