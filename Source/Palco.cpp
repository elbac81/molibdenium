#include "Palco.h"
#include "Logotipo.h"

namespace stage
{
using namespace colours;

juce::Font display (float height)
{
    return juce::Font (juce::FontOptions ("Impact", height, juce::Font::plain));
}

juce::Font mono (float height)
{
   #if JUCE_MAC
    return juce::Font (juce::FontOptions ("Menlo", height, juce::Font::bold));
   #else
    return juce::Font (juce::FontOptions ("Consolas", height, juce::Font::bold));
   #endif
}

juce::String upper (const juce::String& text)
{
    // Maiúsculas também nas letras com acento (o toUpperCase do JUCE deixa-as como estão).
    static const char* lower[] = { "á", "à", "â", "ã", "ç", "é", "ê", "í", "ó", "ô", "õ", "ú" };
    static const char* upperCase[] = { "Á", "À", "Â", "Ã", "Ç", "É", "Ê", "Í", "Ó", "Ô", "Õ", "Ú" };
    auto result = text.toUpperCase();
    for (size_t i = 0; i < std::size (lower); ++i)
        result = result.replace (juce::String::fromUTF8 (lower[i]), juce::String::fromUTF8 (upperCase[i]));
    return result;
}

void drawFitted (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, float maxHeight,
                 juce::Justification justification)
{
    float h = juce::jmin (maxHeight, area.getHeight());
    auto font = display (h);
    while (h > 9.0f && juce::GlyphArrangement::getStringWidth (font, text) > area.getWidth())
    {
        h *= 0.93f;
        font = display (h);
    }
    g.setFont (font);
    g.drawText (text, area, justification, false);
}

// --- Tile ---

void Tile::mouseDown (const juce::MouseEvent& e)
{
    rightClick = e.mods.isPopupMenu();
    if (locked && rightClick)
    {
        rightClick = false;
        return;   // modo concerto: sem menu do MIDI learn
    }
    if (rightClick)
    {
        if (onRightClick != nullptr && learnId.isNotEmpty())
            onRightClick (this);
        return;
    }
    pressed = true;
    longPressed = false;
    onAdjustLabel = ! locked && onAdjust != nullptr && adjustArea().contains (e.getPosition());
    if (onAdjust != nullptr && ! onAdjustLabel && longPress && ! locked)
        startTimer (500);   // toque longo
    repaint();
}

void Tile::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 10)
        stopTimer();   // a arrastar não é um toque longo
}

void Tile::timerCallback()
{
    stopTimer();
    if (pressed && onAdjust != nullptr)
    {
        longPressed = true;
        pressed = false;
        repaint();
        onAdjust();
    }
}

void Tile::mouseUp (const juce::MouseEvent& e)
{
    stopTimer();
    if (! rightClick && ! longPressed && pressed && getLocalBounds().contains (e.getPosition()))
    {
        if (onAdjustLabel && adjustArea().contains (e.getPosition()))
            onAdjust();
        else if (onClick != nullptr)
            onClick();
    }
    pressed = rightClick = longPressed = onAdjustLabel = false;
    repaint();
}

void Tile::paintOverChildren (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    if (keyHint.isNotEmpty())
    {
        // A tecla de atalho, discreta, no canto de baixo à direita.
        g.setColour (muted.withAlpha (0.55f));
        g.setFont (mono (10.5f));
        g.drawText (keyHint, r.reduced (10.0f, 7.0f), juce::Justification::bottomRight);
    }
    if (onAdjust != nullptr && ! learning && ! locked)
    {
        // "AJUSTAR" no canto de cima: abre o painel do efeito (o mesmo que um toque longo).
        const auto label = juce::Rectangle<float> (78.0f, 20.0f).withPosition (r.getX() + 9.0f, r.getY() + 9.0f);
        g.setColour (juce::Colours::black.withAlpha (onAdjustLabel ? 0.45f : 0.25f));
        g.fillRoundedRectangle (label, 6.0f);
        g.setColour (fg.withAlpha (0.8f));
        g.setFont (mono (10.5f));
        g.drawText (juce::String::fromUTF8 ("AJUSTAR ›"), label, juce::Justification::centred);
    }
    if (learning)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
        g.drawRoundedRectangle (r.reduced (1.0f), 14.0f, 3.0f);
        g.setFont (mono (11.0f));
        g.drawText ("MIDI LEARN: MEXE NO CONTROLADOR", r.reduced (12.0f, 8.0f), juce::Justification::topLeft);
    }
    else if (learned)
    {
        g.setColour (clean.brighter (0.3f));
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withPosition (r.getX() + 12.0f, r.getBottom() - 20.0f));
    }
}

namespace
{
    void drawLed (juce::Graphics& g, juce::Rectangle<float> r, bool lit)
    {
        const float d = juce::jlimit (14.0f, 24.0f, r.getWidth() * 0.075f);
        const auto led = juce::Rectangle<float> (d, d).withPosition (r.getRight() - d - 12.0f, r.getY() + 12.0f);
        if (lit)
        {
            g.setColour (ledOn.withAlpha (0.3f));
            g.fillEllipse (led.expanded (4.0f));
        }
        g.setColour (lit ? ledOn : ledOff);
        g.fillEllipse (led);
    }

    void drawCard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour border, bool dashed = false)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (border);
        if (! dashed)
        {
            g.drawRoundedRectangle (r, 12.0f, 1.5f);
            return;
        }
        juce::Path outline, dashedOutline;
        outline.addRoundedRectangle (r, 12.0f);
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashedOutline, outline, dashes, 2);
        g.fillPath (dashedOutline);
    }
}

// --- Pedal ---

void PedalTile::set (bool isOn, const juce::String& detailText)
{
    if (isOn == on && detailText == detail)
        return;
    on = isOn;
    detail = detailText;
    repaint();
}

void PedalTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    auto fill = on ? colours::on : surface;
    if (pressed)
        fill = fill.brighter (0.12f);
    drawCard (g, r, fill, on ? colours::on : line);
    drawLed (g, r, on);

    auto text = r.reduced (16.0f, 10.0f);
    juce::Rectangle<float> detailArea;
    if (detail.isNotEmpty())
        detailArea = text.removeFromBottom (juce::jmin (18.0f, text.getHeight() * 0.22f));
    g.setColour (on ? onInk : muted);
    drawFitted (g, title, text.withTrimmedRight (text.getWidth() * 0.04f), juce::jmin (64.0f, r.getHeight() * 0.42f));
    if (detail.isNotEmpty())
    {
        g.setColour ((on ? onInk : muted).withAlpha (0.85f));
        g.setFont (mono (juce::jmin (13.0f, detailArea.getHeight())));
        g.drawFittedText (upper (detail), detailArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
}

// --- Canal ---

void AmpTile::set (bool isActive, const juce::String& detailText)
{
    if (isActive == active && detailText == detail)
        return;
    active = isActive;
    detail = detailText;
    repaint();
}

void AmpTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (2.0f);
    if (active)
    {
        // Ativo: a cor cheia, letras brancas e um contorno a brilhar.
        g.setColour (colour.withAlpha (0.35f));
        g.fillRoundedRectangle (r.expanded (1.5f), 13.0f);
        g.setColour (pressed ? colour.brighter (0.1f) : colour);
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (colour.brighter (0.6f));
        g.drawRoundedRectangle (r.reduced (1.0f), 12.0f, 2.0f);
    }
    else
    {
        g.setColour (surface.interpolatedWith (colour, pressed ? 0.32f : 0.22f));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (colour.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
    }

    auto text = r.reduced (r.getWidth() * 0.08f, r.getHeight() * 0.12f);
    juce::Rectangle<float> detailArea;
    if (detail.isNotEmpty())
        detailArea = text.removeFromBottom (18.0f);
    g.setColour (active ? juce::Colours::white : colour.interpolatedWith (muted, 0.25f));
    drawFitted (g, title, text, r.getHeight() * 0.62f);
    if (detail.isNotEmpty())
    {
        g.setColour ((active ? juce::Colours::white : muted).withAlpha (0.8f));
        g.setFont (mono (12.0f));
        g.drawFittedText (upper (detail), detailArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
}

// --- Tap ---

void TapTile::set (float bpmNow, bool beat)
{
    if (juce::approximatelyEqual (bpmNow, bpm) && beat == flash)
        return;
    bpm = bpmNow;
    flash = beat;
    repaint();
}

void TapTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, pressed ? surface2 : surface, line, true);
    drawLed (g, r, flash);
    auto text = r.reduced (16.0f, r.getHeight() * 0.16f);
    auto bpmArea = text.removeFromBottom (text.getHeight() * 0.32f);
    g.setColour (fg);
    drawFitted (g, "TAP", text, r.getHeight() * 0.38f);
    g.setColour (muted);
    g.setFont (mono (juce::jmin (16.0f, bpmArea.getHeight())));
    g.drawText (bpm > 0.0f ? juce::String (juce::roundToInt (bpm)) + " BPM" : juce::String::fromUTF8 ("— BPM"),
                bpmArea, juce::Justification::centred);
}

// --- Afinador ---

void TunerTile::set (bool isOn, const tuner::Reading& r)
{
    on = isOn;
    if (r.valid)
    {
        shownCents = (reading.valid && reading.midiNote == r.midiNote) ? shownCents + 0.5f * (r.cents - shownCents) : r.cents;
        reading = r;
        held = 0;
    }
    else if (++held > 8)
        reading = {};
    repaint();
}

void TunerTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, pressed ? surface2 : surface, on ? colours::on.withAlpha (0.7f) : line);
    drawLed (g, r, on);

    auto inner = r.reduced (16.0f, 10.0f);
    g.setColour (muted);
    g.setFont (mono (12.0f));
    inner.removeFromTop (22.0f);   // o "AJUSTAR" do canto
    g.drawText ("AFINADOR", inner.removeFromTop (16.0f), juce::Justification::centred);

    auto bar = inner.removeFromBottom (juce::jmin (12.0f, inner.getHeight() * 0.15f));
    inner.removeFromBottom (6.0f);
    const float c = shownCents, a = std::abs (c);
    const auto noteColour = a <= 3.0f ? colours::on : (a <= 15.0f ? warn : lead);
    if (on && reading.valid)
    {
        g.setColour (noteColour);
        juce::String name = arp::noteName (reading.midiNote, false);
        if (reading.string > 0)
            name << " " << reading.string;
        drawFitted (g, name, inner, inner.getHeight());
    }
    else
    {
        g.setColour (muted.withAlpha (on ? 0.9f : 0.5f));
        g.setFont (mono (juce::jmin (14.0f, inner.getHeight() * 0.4f)));
        g.drawText (on ? "TOCA UMA CORDA" : "CARREGA PARA AFINAR", inner, juce::Justification::centred);
    }

    // Barra de -50 a +50 cents, com a zona certa a verde no meio.
    g.setColour (surface2);
    g.fillRoundedRectangle (bar, bar.getHeight() * 0.5f);
    g.setColour (juce::Colour (0xff1f7a4d));
    g.fillRect (juce::Rectangle<float> (bar.getWidth() * 0.08f, bar.getHeight()).withCentre (bar.getCentre()));
    if (on && reading.valid)
    {
        const float x = bar.getX() + bar.getWidth() * (juce::jlimit (-50.0f, 50.0f, c) + 50.0f) / 100.0f;
        g.setColour (noteColour);
        g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, bar.getHeight() + 8.0f).withCentre ({ x, bar.getCentreY() }), 2.0f);
    }
}

// --- Afinador de palco (ecrã inteiro) ---

void TunerOverlay::set (const tuner::Reading& r, const juce::String& tuningText, bool strobeMode)
{
    tuning = tuningText;
    strobe = strobeMode;
    if (r.valid)
    {
        cents = (reading.valid && reading.midiNote == r.midiNote) ? cents + 0.5f * (r.cents - cents) : r.cents;
        reading = r;
        held = 0;
    }
    else if (++held > 10)   // a nota fica meio segundo depois de acabar
        reading = {};
    repaint();
}

void TunerOverlay::visibilityChanged()
{
    if (isVisible())
    {
        lastTime = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (60);   // o estroboscópio mexe-se suavemente
    }
    else
        stopTimer();
}

void TunerOverlay::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.0, 0.1, (now - lastTime) * 0.001);
    lastTime = now;
    if (strobe && reading.valid)
    {
        // Velocidade proporcional ao desvio: 1 cent = 0,6 riscas por segundo; afinado, parado.
        phase += dt * 0.6f * juce::jlimit (-50.0f, 50.0f, cents);
        phase -= std::floor (phase);
        repaint (meterArea);
    }
}

void TunerOverlay::resized()
{
    auto r = getLocalBounds().reduced (16);
    auto top = r.removeFromTop (70);
    offButton = top.removeFromRight (260);
    top.removeFromRight (12);
    modeButton = top.removeFromRight (260);
    meterArea = r.removeFromBottom (juce::jmax (90, r.getHeight() / 5)).reduced (0, 6);
}

void TunerOverlay::mouseUp (const juce::MouseEvent& e)
{
    if (offButton.contains (e.getPosition()) && onTurnOff != nullptr)
        onTurnOff();
    else if (modeButton.contains (e.getPosition()) && onStrobeChanged != nullptr)
        onStrobeChanged (! strobe);
}

void TunerOverlay::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto r = getLocalBounds().reduced (16).toFloat();

    // Cabeçalho: título, afinação e os dois botões.
    auto top = r.removeFromTop (70.0f);
    g.setColour (fg);
    drawFitted (g, "AFINADOR", top.removeFromLeft (230.0f), 56.0f, juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (mono (16.0f));
    g.drawText (upper (tuning), top.withTrimmedRight (540.0f), juce::Justification::centredLeft);
    for (auto [area, text, lit] : { std::tuple { modeButton, juce::String (strobe ? "AGULHA" : juce::String::fromUTF8 ("ESTROBOSCÓPIO")), false },
                                    std::tuple { offButton, juce::String ("DESLIGAR"), true } })
    {
        const auto b = area.toFloat();
        g.setColour (lit ? colours::on : surface2);
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (lit ? onInk : fg);
        drawFitted (g, text, b.reduced (16.0f, 12.0f), b.getHeight() * 0.5f);
    }

    const float c = cents, a = std::abs (c);
    const auto colour = ! reading.valid ? muted : a <= 3.0f ? colours::on : a <= 15.0f ? warn : lead;
    const auto meter = meterArea.toFloat();
    auto middle = r.withBottom (meter.getY() - 8.0f);

    if (! reading.valid)
    {
        g.setColour (muted);
        drawFitted (g, "TOCA UMA CORDA", middle.reduced (middle.getWidth() * 0.2f, middle.getHeight() * 0.3f), 90.0f);
    }
    else
    {
        // A nota, enorme; ao lado, a corda, os cents e os Hz.
        auto info = middle.removeFromRight (middle.getWidth() * 0.3f);
        g.setColour (colour);
        drawFitted (g, arp::noteName (reading.midiNote, false), middle, middle.getHeight() * 0.95f);
        juce::String cText;
        cText << (c >= 0.0f ? "+" : "") << juce::roundToInt (c) << " CENTS";
        auto line = [&] (const juce::String& text, float h, juce::Colour col)
        {
            g.setColour (col);
            drawFitted (g, text, info.removeFromTop (h), h, juce::Justification::centredLeft);
        };
        info.removeFromTop (info.getHeight() * 0.18f);
        if (reading.string > 0)
            line (juce::String (reading.string) + juce::String::fromUTF8 (".ª CORDA"), 56.0f, fg);
        line (a <= 3.0f ? juce::String ("AFINADO") : cText, 56.0f, colour);
        line (juce::String (reading.hz, 1) + " HZ", 34.0f, muted);
        if (a <= 3.0f)
        {
            g.setColour (colours::on.withAlpha (0.8f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (4.0f), 16.0f, 6.0f);
        }
    }

    // Em baixo: o estroboscópio ou a agulha, de -50 a +50 cents.
    g.setColour (surface);
    g.fillRoundedRectangle (meter, 14.0f);
    auto inner = meter.reduced (14.0f, 12.0f);
    if (strobe)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (inner.toNearestInt());
        const float stripe = inner.getHeight() * 0.9f;
        const float offset = phase * stripe * 2.0f;
        g.setColour (reading.valid ? colour.withAlpha (0.85f) : surface2);
        for (float x = inner.getX() - stripe * 2.0f + offset; x < inner.getRight(); x += stripe * 2.0f)
            g.fillRect (juce::Rectangle<float> (stripe, inner.getHeight()).withPosition (x, inner.getY()));
    }
    else
    {
        g.setColour (surface2);
        for (int k = -50; k <= 50; k += 10)
        {
            const float x = inner.getX() + inner.getWidth() * (float) (k + 50) / 100.0f;
            const float h = k == 0 ? inner.getHeight() : inner.getHeight() * 0.45f;
            g.fillRect (juce::Rectangle<float> (k == 0 ? 4.0f : 2.0f, h).withCentre ({ x, inner.getCentreY() }));
        }
        g.setColour (colours::on.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float> (inner.getWidth() * 0.06f, inner.getHeight()).withCentre (inner.getCentre()));
        if (reading.valid)
        {
            const float x = inner.getX() + inner.getWidth() * (juce::jlimit (-50.0f, 50.0f, c) + 50.0f) / 100.0f;
            g.setColour (colour);
            g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, inner.getHeight() + 10.0f).withCentre ({ x, inner.getCentreY() }), 5.0f);
        }
    }
}

// --- Output ---

void OutputTile::set (float dB)
{
    if (juce::approximatelyEqual (dB, value))
        return;
    value = dB;
    repaint();
}

void OutputTile::setMeter (float peakDb, bool limited)
{
    // Cai devagar (~24 dB por segundo a 20 atualizações por segundo), sobe logo.
    const float shown = juce::jmax (peakDb, meterDb - 1.2f);
    if (limited)
        clipFrames = 20;
    else if (clipFrames > 0)
        --clipFrames;
    if (std::abs (shown - meterDb) > 0.05f || limited || clipFrames == 0)
    {
        meterDb = shown;
        repaint();
    }
}

void OutputTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, dragging ? surface2 : surface, clipFrames > 0 ? lead : line);
    drawLed (g, r, clipFrames > 0);   // vermelho: o limitador está a cortar picos
    auto inner = r.reduced (16.0f, 10.0f);
    auto bar = inner.removeFromBottom (juce::jmin (10.0f, inner.getHeight() * 0.12f));
    inner.removeFromBottom (5.0f);

    // Medidor do que sai: de -60 a 0 dBFS, verde, amarelo a partir de -12, vermelho a partir de -3.
    auto level = inner.removeFromBottom (juce::jmin (8.0f, inner.getHeight() * 0.1f));
    inner.removeFromBottom (5.0f);
    g.setColour (surface2);
    g.fillRoundedRectangle (level, 3.0f);
    const auto xDb = [&] (float db) { return level.getX() + level.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
    const float x = xDb (meterDb);
    for (auto [from, to, colour] : { std::tuple { -60.0f, -12.0f, colours::on }, std::tuple { -12.0f, -3.0f, warn }, std::tuple { -3.0f, 0.0f, lead } })
    {
        const float a = xDb (from), b = juce::jmin (x, xDb (to));
        if (b > a)
        {
            g.setColour (colour);
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a, level.getY(), b, level.getBottom()));
        }
    }
    auto title = inner.removeFromTop (inner.getHeight() * 0.5f);
    g.setColour (muted);
    drawFitted (g, "OUTPUT", title, title.getHeight());
    g.setColour (fg);
    drawFitted (g, (value > 0.05f ? "+" : "") + juce::String (value, 1) + " dB", inner, inner.getHeight());

    const auto range = param.getNormalisableRange();
    auto xOf = [&] (float v) { return bar.getX() + bar.getWidth() * range.convertTo0to1 (juce::jlimit (range.start, range.end, v)); };
    g.setColour (surface2);
    g.fillRoundedRectangle (bar, bar.getHeight() * 0.5f);
    const float zero = xOf (0.0f), now = xOf (value);
    g.setColour (meter);
    g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (zero, now), bar.getY(), juce::jmax (zero, now), bar.getBottom()), 2.0f);
    g.setColour (muted);
    g.fillRect (juce::Rectangle<float> (2.0f, bar.getHeight() + 8.0f).withCentre ({ zero, bar.getCentreY() }));
}

void OutputTile::mouseDown (const juce::MouseEvent& e)
{
    if (locked)
        return;   // modo concerto: o volume e o EQ não se mexem sem querer
    Tile::mouseDown (e);
    if (rightClick)
        return;
    dragging = true;
    dragStart = param.getValue();
    param.beginChangeGesture();
}

void OutputTile::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart + (float) e.getDistanceFromDragStartX() / (float) getWidth()));
}

void OutputTile::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        param.endChangeGesture();
    dragging = pressed = rightClick = false;
    repaint();
}

void OutputTile::mouseDoubleClick (const juce::MouseEvent&)
{
    if (locked)
        return;   // modo concerto: o volume e o EQ não se mexem sem querer
    param.setValueNotifyingHost (param.convertTo0to1 (0.0f));   // duplo clique: 0 dB
}

// --- EQ (mosaico do Palco: um fader por banda do EQ gráfico) ---

void EqTile::set (const std::vector<float>& normalised, bool isOn)
{
    if (normalised == values && isOn == on)
        return;
    values = normalised;
    on = isOn;
    repaint();
}

juce::Rectangle<float> EqTile::trackFor (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    r.removeFromTop (18.0f);   // o "AJUSTAR" do canto
    r.removeFromTop (juce::jmin (30.0f, r.getHeight() * 0.26f));
    r.removeFromBottom (14.0f);
    const float w = r.getWidth() / (float) juce::jmax ((size_t) 1, params.size());
    return juce::Rectangle<float> (12.0f, r.getHeight()).withCentre ({ r.getX() + w * ((float) i + 0.5f), r.getCentreY() });
}

int EqTile::faderAt (juce::Point<float> p) const
{
    const auto inner = getLocalBounds().toFloat().reduced (16.0f, 0.0f);
    const float w = inner.getWidth() / (float) juce::jmax ((size_t) 1, params.size());
    return juce::jlimit (0, (int) params.size() - 1, (int) ((p.x - inner.getX()) / w));
}

void EqTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, surface, on ? colours::on.withAlpha (0.7f) : line);
    drawLed (g, r, on);
    auto top = r.reduced (16.0f, 10.0f);
    g.setColour (on ? colours::on : muted);
    top.removeFromTop (18.0f);
    drawFitted (g, "EQ", top.removeFromTop (juce::jmin (30.0f, top.getHeight() * 0.26f)), 30.0f);

    for (int i = 0; i < (int) params.size(); ++i)
    {
        const auto t = trackFor (i);
        g.setColour (surface2);
        g.fillRoundedRectangle (t, 6.0f);
        g.setColour (muted);
        g.fillRect (juce::Rectangle<float> (t.getWidth() + 10.0f, 2.0f).withCentre (t.getCentre()));   // o meio: 0 dB
        const float y = t.getBottom() - t.getHeight() * juce::jlimit (0.0f, 1.0f, values[(size_t) i]);
        g.setColour (i == active ? fg : (on ? meter : meter.withAlpha (0.55f)));
        g.fillRoundedRectangle (juce::Rectangle<float> (t.getWidth() + 6.0f, 11.0f).withCentre ({ t.getCentreX(), y }), 2.0f);
        g.setColour (muted);
        g.setFont (mono (9.5f));
        g.drawText (labels[i], juce::Rectangle<float> (60.0f, 12.0f).withCentre ({ t.getCentreX(), t.getBottom() + 9.0f }),
                    juce::Justification::centred);
    }
}

void EqTile::mouseDown (const juce::MouseEvent& e)
{
    if (locked)
        return;   // modo concerto: o volume e o EQ não se mexem sem querer
    Tile::mouseDown (e);
    if (rightClick || onAdjustLabel)
        return;
    active = faderAt (e.position);
    dragStartValue = params[(size_t) active]->getValue();
    params[(size_t) active]->beginChangeGesture();
    repaint();
}

void EqTile::mouseDrag (const juce::MouseEvent& e)
{
    if (active < 0)
        return;
    const float h = juce::jmax (1.0f, trackFor (active).getHeight());
    params[(size_t) active]->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStartValue - (float) e.getDistanceFromDragStartY() / h));
}

void EqTile::mouseUp (const juce::MouseEvent& e)
{
    if (onAdjustLabel)
    {
        Tile::mouseUp (e);   // o "AJUSTAR": abre o painel
        return;
    }
    if (active >= 0)
        params[(size_t) active]->endChangeGesture();
    active = -1;
    pressed = rightClick = false;
    repaint();
}

void EqTile::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (locked)
        return;   // modo concerto: o volume e o EQ não se mexem sem querer
    auto* p = params[(size_t) faderAt (e.position)];
    p->setValueNotifyingHost (p->getDefaultValue());   // duplo clique: 0 dB
}

// --- Barra de baixo ---

void BarButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? surface2.brighter (0.1f) : highlighted ? surface2 : surface);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (red ? juce::Colour (0xff7a1d1d) : line);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    g.setColour (red ? juce::Colour (0xffff6b6b) : (isEnabled() ? muted : muted.withAlpha (0.4f)));
    g.setFont (mono (12.0f));
    g.drawText (getButtonText(), r, juce::Justification::centred);
}

// --- Cartão de um parâmetro (painel do efeito) ---

namespace
{
    // Divide um cartão: título em cima, o valor (nos números) e o resto.
    struct CardLayout { juce::Rectangle<float> title, value, body; };

    CardLayout layoutCard (juce::Rectangle<float> r, bool withValue)
    {
        CardLayout l;
        auto inner = r.reduced (1.0f).reduced (14.0f, 12.0f);
        l.title = inner.removeFromTop (juce::jmin (32.0f, juce::jmax (18.0f, inner.getHeight() * 0.13f)));
        inner.removeFromTop (6.0f);
        if (withValue)
        {
            l.value = inner.removeFromTop (juce::jmin (52.0f, inner.getHeight() * 0.2f));
            inner.removeFromTop (8.0f);
        }
        l.body = inner;
        return l;
    }
}

ParamCard::ParamCard (juce::RangedAudioParameter& p, juce::String name)
    : param (p), title (std::move (name))
{
    choice = dynamic_cast<juce::AudioParameterChoice*> (&p);
    if (choice != nullptr && choice->choices.size() > 6)
        choice = nullptr;   // muitas opções (por exemplo o Lá do afinador): fica como um fader
    isBool = dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr;
    learnId = p.getParameterID();
}

void ParamCard::refresh()
{
    const float v = param.getValue();
    if (! juce::approximatelyEqual (v, shown))
    {
        shown = v;
        repaint();
    }
}

juce::Rectangle<float> ParamCard::trackArea() const
{
    const auto body = layoutCard (getLocalBounds().toFloat(), true).body;
    const float w = juce::jlimit (28.0f, 56.0f, body.getWidth() * 0.24f);
    return body.withSizeKeepingCentre (w, body.getHeight() - 12.0f);
}

juce::Rectangle<float> ParamCard::optionArea (int index) const
{
    const auto body = layoutCard (getLocalBounds().toFloat(), false).body;
    const int n = choice->choices.size();
    const float gap = 8.0f;
    const float h = juce::jmin (64.0f, (body.getHeight() - gap * (float) (n - 1)) / (float) n);
    const float top = body.getY() + (body.getHeight() - (h * (float) n + gap * (float) (n - 1))) * 0.5f;
    return { body.getX(), top + (float) index * (h + gap), body.getWidth(), h };
}

void ParamCard::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, dragging ? surface2 : surface, line);
    const bool numeric = ! isBool && choice == nullptr;
    const auto l = layoutCard (getLocalBounds().toFloat(), numeric);
    g.setColour (muted);
    drawFitted (g, upper (title), l.title, l.title.getHeight());

    if (isBool)
    {
        const bool on = param.getValue() > 0.5f;
        const auto pill = l.body.withSizeKeepingCentre (l.body.getWidth(), juce::jmin (l.body.getHeight(), 96.0f));
        g.setColour (on ? colours::on : (pressed ? surface2.brighter (0.1f) : surface2));
        g.fillRoundedRectangle (pill, 12.0f);
        g.setColour (on ? onInk : muted);
        drawFitted (g, on ? "LIGADO" : "DESLIGADO", pill.reduced (12.0f, 8.0f), pill.getHeight() * 0.55f);
        return;
    }
    if (choice != nullptr)
    {
        for (int i = 0; i < choice->choices.size(); ++i)
        {
            const auto a = optionArea (i);
            const bool selected = choice->getIndex() == i;
            g.setColour (selected ? fg : surface2);
            g.fillRoundedRectangle (a, 10.0f);
            g.setColour (selected ? bg : muted);
            drawFitted (g, upper (choice->choices[i]), a.reduced (12.0f, 4.0f), juce::jmin (30.0f, a.getHeight() * 0.62f));
        }
        return;
    }

    // Número: o valor em grande e um fader.
    g.setColour (fg);
    auto text = param.getCurrentValueAsText();
    if (param.getLabel().isNotEmpty())
        text << " " << param.getLabel();
    drawFitted (g, text, l.value, l.value.getHeight());

    const auto t = trackArea();
    const float v = juce::jlimit (0.0f, 1.0f, param.getValue());
    g.setColour (surface2);
    g.fillRoundedRectangle (t, t.getWidth() * 0.3f);
    const float y = t.getBottom() - t.getHeight() * v;
    // Com valores negativos e positivos (dB do EQ, Master...), o preenchimento parte do zero.
    const auto range = param.getNormalisableRange();
    const bool bipolar = range.start < 0.0f && range.end > 0.0f;
    const float zeroY = bipolar ? t.getBottom() - t.getHeight() * range.convertTo0to1 (0.0f) : t.getBottom();
    g.setColour (meter.withAlpha (0.35f));
    g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (t.getX(), juce::jmin (y, zeroY), t.getRight(),
                                                                         juce::jmax (y, zeroY)), 4.0f);
    if (bipolar)
    {
        g.setColour (muted);
        g.fillRect (juce::Rectangle<float> (t.getWidth() + 16.0f, 2.0f).withCentre ({ t.getCentreX(), zeroY }));
    }
    g.setColour (dragging ? fg : meter);
    g.fillRoundedRectangle (juce::Rectangle<float> (t.getWidth() + 24.0f, 14.0f).withCentre ({ t.getCentreX(), y }), 4.0f);
}

void ParamCard::mouseDown (const juce::MouseEvent& e)
{
    Tile::mouseDown (e);
    if (rightClick || isBool || choice != nullptr)
        return;
    dragging = true;
    dragStart = param.getValue();
    param.beginChangeGesture();
    repaint();
}

void ParamCard::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    const float h = juce::jmax (40.0f, trackArea().getHeight());
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / h));
}

void ParamCard::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
        param.endChangeGesture();
    else if (! rightClick && pressed && getLocalBounds().contains (e.getPosition()))
    {
        param.beginChangeGesture();
        if (isBool)
            param.setValueNotifyingHost (param.getValue() > 0.5f ? 0.0f : 1.0f);
        else if (choice != nullptr)
            for (int i = 0; i < choice->choices.size(); ++i)
                if (optionArea (i).contains (e.position))
                    param.setValueNotifyingHost (param.convertTo0to1 ((float) i));
        param.endChangeGesture();
    }
    dragging = pressed = rightClick = false;
    repaint();
}

void ParamCard::mouseDoubleClick (const juce::MouseEvent&)
{
    if (isBool || choice != nullptr)
        return;
    param.setValueNotifyingHost (param.getDefaultValue());   // duplo clique: o valor por omissão
}

void ActionTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, pressed ? surface2.brighter (0.12f) : surface2, line);
    g.setColour (fg);
    drawFitted (g, text, r.reduced (18.0f, 10.0f), r.getHeight() * 0.5f);
}

// --- Painel de um efeito ---

EffectPanel::EffectPanel (BactoneProcessor& proc, juce::String t, juce::Colour c, const char* onParamId,
                          std::vector<Item> items, std::function<void (const juce::String&, juce::Component*)> midiMenu)
    : title (std::move (t)), accent (c)
{
    back.onClick = [this] { if (onClose != nullptr) onClose(); };
    addAndMakeVisible (back);

    auto makeCard = [&] (const char* id, const char* name)
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (id));
        jassert (p != nullptr);
        auto card = std::make_unique<ParamCard> (*p, juce::String::fromUTF8 (name));
        const juce::String paramId (id);
        card->onRightClick = [midiMenu, paramId] (juce::Component* comp) { midiMenu (paramId, comp); };
        addAndMakeVisible (*card);
        return card;
    };
    if (onParamId != nullptr)
        onCard = makeCard (onParamId, "Ligar / desligar");
    for (const auto& item : items)
        cards.push_back (makeCard (item.paramId, item.name));
}

void EffectPanel::setActions (std::vector<Action> newActions)
{
    actions = std::move (newActions);
    actionTiles.clear();
    for (size_t i = 0; i < actions.size(); ++i)
    {
        auto tile = std::make_unique<ActionTile> (actions[i].label());
        tile->onClick = [this, i] { if (actions[i].run != nullptr) actions[i].run(); };
        addAndMakeVisible (*tile);
        actionTiles.push_back (std::move (tile));
    }
    resized();
}

void EffectPanel::refresh (const juce::String& learningId, const juce::StringArray& learnedIds)
{
    for (size_t i = 0; i < actions.size(); ++i)
        actionTiles[i]->setText (actions[i].label());

    std::vector<ParamCard*> all;
    if (onCard != nullptr)
        all.push_back (onCard.get());
    for (auto& c : cards)
        all.push_back (c.get());
    for (auto* c : all)
    {
        c->refresh();
        const bool learningNow = c->learnId == learningId, learnedNow = learnedIds.contains (c->learnId);
        if (learningNow != c->learning || learnedNow != c->learned || learningNow)
        {
            c->learning = learningNow;
            c->learned = learnedNow;
            c->repaint();
        }
    }
}

void EffectPanel::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (accent);
    drawFitted (g, title, titleArea.toFloat(), (float) titleArea.getHeight(), juce::Justification::centredLeft);
}

void EffectPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (juce::jmin (100, r.getHeight() / 6));
    back.setBounds (top.removeFromLeft (190));
    top.removeFromLeft (20);
    if (onCard != nullptr)
    {
        onCard->setBounds (top.removeFromRight (300).withTrimmedTop (-6).withTrimmedBottom (-6));
        top.removeFromRight (20);
    }
    titleArea = top;
    r.removeFromTop (12);

    constexpr int gap = 12;
    // As ações: uma fila em baixo, todas da mesma largura.
    if (! actionTiles.empty())
    {
        auto strip = r.removeFromBottom (juce::jmin (90, r.getHeight() / 6));
        r.removeFromBottom (gap);
        const int count = (int) actionTiles.size();
        const int w = (strip.getWidth() - gap * (count - 1)) / count;
        for (int i = 0; i < count; ++i)
            actionTiles[(size_t) i]->setBounds (strip.getX() + i * (w + gap), strip.getY(), w, strip.getHeight());
    }

    // Os parâmetros: numa fila até 6; mais do que isso, em duas filas.
    const int n = (int) cards.size();
    const int rowsNeeded = n > 6 ? 2 : 1;
    const int perRow = (n + rowsNeeded - 1) / rowsNeeded;
    const int rowHeight = (r.getHeight() - gap * (rowsNeeded - 1)) / rowsNeeded;
    const int colWidth = (r.getWidth() - gap * (perRow - 1)) / juce::jmax (1, perRow);
    for (int i = 0; i < n; ++i)
    {
        const int row = i / perRow, col = i % perRow;
        cards[(size_t) i]->setBounds (r.getX() + col * (colWidth + gap), r.getY() + row * (rowHeight + gap), colWidth, rowHeight);
    }
}

// --- Painel da setlist ---

SetlistPanel::SetlistPanel (BactoneProcessor& p) : proc (p)
{
    back.onClick = [this] { if (onClose != nullptr) onClose(); };
    upButton.onClick = [this] { move (-1); };
    downButton.onClick = [this] { move (1); };
    removeButton.onClick = [this]
    {
        const int row = setlistList.getSelectedRow();
        if (row < 0 || row >= setlist.size())
            return;
        auto s = setlist;
        s.remove (row);
        change (s, juce::jmin (row, s.size() - 1));
    };
    playButton.onClick = [this] { proc.setlistGo (setlistList.getSelectedRow()); refresh(); };
    for (auto* list : { &presetList, &setlistList })
    {
        list->setRowHeight (46);
        list->setColour (juce::ListBox::backgroundColourId, surface);
        list->setColour (juce::ListBox::outlineColourId, line);
        list->setOutlineThickness (1);
        addAndMakeVisible (*list);
    }
    for (auto* b : { &back, &upButton, &downButton, &removeButton, &playButton })
        addAndMakeVisible (b);
    refresh();
}

void SetlistPanel::refresh()
{
    const auto names = proc.presets.getNames();
    const auto list = proc.getSetlist();
    const int index = proc.getSetlistIndex();
    if (names != presetNames)
    {
        presetNames = names;
        presetList.updateContent();
        presetList.repaint();
    }
    if (list != setlist || index != current)
    {
        setlist = list;
        current = index;
        setlistList.updateContent();
        setlistList.repaint();
    }
}

void SetlistPanel::change (const juce::StringArray& newSetlist, int select)
{
    proc.setSetlist (newSetlist);
    refresh();
    if (select >= 0)
        setlistList.selectRow (select);
}

void SetlistPanel::move (int delta)
{
    const int row = setlistList.getSelectedRow();
    const int to = row + delta;
    if (row < 0 || to < 0 || to >= setlist.size())
        return;
    auto s = setlist;
    s.move (row, to);
    change (s, to);
}

int SetlistPanel::Model::getNumRows()
{
    return setlistSide ? panel.setlist.size() : panel.presetNames.size();
}

void SetlistPanel::Model::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& names = setlistSide ? panel.setlist : panel.presetNames;
    if (row < 0 || row >= names.size())
        return;
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (6.0f, 3.0f);
    const bool playing = setlistSide && row == panel.current;
    g.setColour (playing ? colours::on : selected ? surface2.brighter (0.15f) : surface2);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (playing ? onInk : selected ? fg : muted);
    juce::String text;
    if (setlistSide)
        text << (row + 1) << ".  ";
    text << upper (names[row]);
    drawFitted (g, text, r.reduced (14.0f, 6.0f), r.getHeight() * 0.62f, juce::Justification::centredLeft);
}

void SetlistPanel::Model::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (! setlistSide && row >= 0 && row < panel.presetNames.size())
    {
        // Lado esquerdo: um clique junta o preset ao fim da setlist.
        auto s = panel.setlist;
        s.add (panel.presetNames[row]);
        panel.change (s, s.size() - 1);
    }
}

void SetlistPanel::Model::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (setlistSide)
    {
        panel.proc.setlistGo (row);
        panel.refresh();
    }
}

void SetlistPanel::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (colours::on);
    drawFitted (g, "SETLIST", titleArea.toFloat(), (float) titleArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (mono (13.0f));
    g.drawText ("PRESETS (UM CLIQUE JUNTA AO FIM)", leftTitle, juce::Justification::centredLeft);
    g.drawText ("SETLIST (DUPLO CLIQUE: TOCAR)", rightTitle, juce::Justification::centredLeft);
}

void SetlistPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (juce::jmin (90, r.getHeight() / 7));
    back.setBounds (top.removeFromLeft (190));
    top.removeFromLeft (20);
    titleArea = top;
    r.removeFromTop (12);

    auto buttons = r.removeFromBottom (64);
    r.removeFromBottom (12);
    auto left = r.removeFromLeft (r.getWidth() / 2 - 6);
    r.removeFromLeft (12);
    leftTitle = left.removeFromTop (22);
    rightTitle = r.removeFromTop (22);
    presetList.setBounds (left);
    setlistList.setBounds (r);

    buttons.removeFromLeft (left.getWidth() + 12);
    const int w = (buttons.getWidth() - 3 * 10) / 4;
    for (auto* b : { &upButton, &downButton, &removeButton, &playButton })
    {
        b->setBounds (buttons.removeFromLeft (w));
        buttons.removeFromLeft (10);
    }
}

// --- Palco ---

StageView::StageView (BactoneProcessor& p, std::function<void (const juce::String&, juce::Component*)> menu)
    : proc (p), midiMenu (std::move (menu)), logo (logotipo::cria())
{
    const char* names[] = { "CLEAN", "CRUNCH", "LEAD" };
    const juce::Colour ampColours[] = { clean, crunch, lead };
    for (int i = 0; i < 3; ++i)
    {
        amps[(size_t) i] = std::make_unique<AmpTile> (names[i], ampColours[i]);
        amps[(size_t) i]->onClick = [this, i] { setParam ("amp", (float) i); };
        amps[(size_t) i]->learnId = "amp";
        amps[(size_t) i]->onRightClick = [this] (juce::Component* c) { midiMenu ("amp", c); };
        amps[(size_t) i]->onAdjust = [this, i] { openPanel (juce::String (i == 0 ? "CLEAN" : i == 1 ? "CRUNCH" : "LEAD")); };
        addAndMakeVisible (*amps[(size_t) i]);
    }

    // Filas 1 e 2 (pedais e efeitos); o Gate abre a fila 3.
    addPedal ("COMPRESSOR", "comp_on");
    addPedal ("OCTAVER", "oct_on");
    addPedal ("FUZZ", "fuzz_on");
    addPedal ("BOOST", "boost_on");
    addPedal ("DELAY", "delay_on");
    addPedal ("REVERB", "reverb_on");
    addPedal ("CHORUS", "chorus_on");
    addPedal ("SINTETIZADOR", "synth_on");
    addPedal ("ARPEJO", "arp_on");
    auto& looper = addPedal ("LOOPER", "");
    looper.onClick = [this] { proc.looper.press(); };
    looperTile = &looper;

    // As teclas de atalho (ver handleKey), escritas em cada mosaico.
    const char* pedalKeys = "QWERTASDFG";
    for (size_t i = 0; i < pedals.size() && i < 10; ++i)
        pedals[i]->keyHint = juce::String::charToString ((juce::juce_wchar) pedalKeys[i]);
    for (int i = 0; i < 3; ++i)
        amps[(size_t) i]->keyHint = juce::String (i + 1);
    gateTile = &addPedal ("GATE", "gate_on");
    gateTile->keyHint = "Z";
    tap.keyHint = juce::String::fromUTF8 ("ESPAÇO");
    tunerTile.keyHint = "X";

    tap.onClick = [this] { proc.tapTempo(); };
    tap.onAdjust = [this] { openPanel ("TAP"); };
    tunerTile.onAdjust = [this] { openPanel ("AFINADOR"); };
    tunerTile.onClick = [this] { toggle ("tuner_on"); };
    tunerTile.learnId = "tuner_on";
    tunerTile.onRightClick = [this] (juce::Component* c) { midiMenu ("tuner_on", c); };
    tunerOverlay.onTurnOff = [this] { setParam ("tuner_on", 0.0f); };
    tunerOverlay.onStrobeChanged = [this] (bool s) { proc.params.state.setProperty ("afinadorEstrobo", s, nullptr); };
    addChildComponent (tunerOverlay);
    output = std::make_unique<OutputTile> (*dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter ("master")));
    output->learnId = "master";
    output->onRightClick = [this] (juce::Component* c) { midiMenu ("master", c); };
    // EQ: as 5 bandas do EQ gráfico (os botões de tom do amp estão no painel de cada canal).
    std::vector<juce::RangedAudioParameter*> eqParams;
    for (auto* id : BactoneProcessor::graphicEqIds)
        eqParams.push_back (dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (id)));
    eq = std::make_unique<EqTile> (eqParams, juce::StringArray { "80", "240", "750", "2,2K", "6,6K" });
    eq->longPress = false;   // segurar um fader não abre o painel (só o "AJUSTAR")
    eq->onAdjust = [this] { openPanel ("EQ"); };
    eq->learnId = "geq_on";
    eq->onRightClick = [this] (juce::Component* c) { midiMenu ("geq_on", c); };
    for (auto* c : std::initializer_list<juce::Component*> { &tap, &tunerTile, output.get(), eq.get() })
        addAndMakeVisible (c);

    presetsButton.onClick = [this] { showPresetMenu(); };
    abButton.onClick = [this] { proc.switchAB(); };
    undoButton.onClick = [this] { proc.undoManager.undo(); };
    recordButton.onClick = [this] { if (onRecord != nullptr) onRecord(); };
    previousButton.onClick = [this] { proc.setlistStep (-1); };
    nextButton.onClick = [this] { proc.setlistStep (1); };
    setlistButton.onClick = [this] { openPanel ("SETLIST"); };
    concertButton.onClick = [this]
    {
        if (! concert)
        {
            setConcertMode (true);
            return;
        }
        // Sair pede um duplo clique (dois cliques em menos de 0,7 s): não sai por engano.
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (now - lastExitClick < 700.0)
            setConcertMode (false);
        lastExitClick = now;
    };
    for (auto* b : { &presetsButton, &abButton, &undoButton, &recordButton, &previousButton, &setlistButton, &nextButton, &concertButton })
        addAndMakeVisible (b);
}

PedalTile& StageView::addPedal (const char* name, const char* paramId)
{
    auto tile = std::make_unique<PedalTile> (juce::String::fromUTF8 (name));
    const juce::String id (paramId);
    if (id.isNotEmpty())
    {
        tile->onClick = [this, id] { toggle (id.toRawUTF8()); };
        tile->learnId = id;
        tile->onRightClick = [this, id] (juce::Component* c) { midiMenu (id, c); };
    }
    const juce::String key = juce::String::fromUTF8 (name);
    tile->onAdjust = [this, key] { openPanel (key); };
    addAndMakeVisible (*tile);
    pedals.push_back (std::move (tile));
    return *pedals.back();
}

void StageView::toggle (const char* id)
{
    if (auto* p = proc.params.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

void StageView::setParam (const char* id, float realValue)
{
    if (auto* p = proc.params.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

void StageView::showPresetMenu()
{
    // Em cima, guardar; em baixo, a lista numerada (os números do Program Change).
    juce::PopupMenu menu;
    const auto names = proc.presets.getNames();
    const auto current = proc.presets.getCurrent();
    constexpr int saveCurrent = 10000, saveAs = 10001, midiOut = 10002;
    menu.addItem (saveCurrent, current.isEmpty() ? juce::String ("Guardar") : juce::String::fromUTF8 ("Guardar «") + current + juce::String::fromUTF8 ("»"),
                  current.isNotEmpty() && proc.isPresetModified());
    menu.addItem (saveAs, juce::String::fromUTF8 ("Guardar como…"));
    menu.addItem (midiOut, juce::String::fromUTF8 ("MIDI para fora…"));
    menu.addSeparator();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, juce::String (i + 1) + ". " + names[i], true, names[i] == current);
    juce::Component::SafePointer<StageView> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetsButton),
                        [safe, names, current] (int result)
                        {
                            if (safe == nullptr || result <= 0)
                                return;
                            if (result == saveCurrent)
                                safe->proc.savePreset (current);
                            else if (result == midiOut)
                                safe->openPanel ("MIDI");
                            else if (result == saveAs)
                            {
                                if (safe->onSaveAs != nullptr)
                                    safe->onSaveAs();
                            }
                            else
                                safe->proc.presets.load (names[result - 1]);
                        });
}

void StageView::refresh (const tuner::Reading& tunerReading, const juce::String& learningId,
                         const juce::StringArray& learnedIds, const juce::String& recordText)
{
    auto value = [this] (const char* id) { return proc.params.getRawParameterValue (id)->load(); };
    auto isOn = [&] (const char* id) { return value (id) > 0.5f; };
    auto choiceName = [this] (const char* id)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (id)))
            return c->getCurrentChoiceName();
        return juce::String();
    };

    const int amp = juce::jlimit (0, 2, (int) value ("amp"));
    for (int i = 0; i < 3; ++i)
    {
        const auto nam = proc.getNamModelName (i);
        amps[(size_t) i]->set (i == amp, nam.isNotEmpty() ? "NAM: " + nam : juce::String());
    }

    // Detalhes: o que muda o som de cada pedal, em letra pequena.
    const auto arpStatus = proc.getArpStatus();
    juce::String arpDetail;
    if (isOn ("arp_on"))
    {
        using State = arp::Arpeggiator::State;
        if (arpStatus.state == State::playing)
            arpDetail << (arpStatus.chord.isValid() ? arpStatus.chord.getName() : juce::String ("?")) << " · "
                      << juce::roundToInt (arpStatus.bpm) << " BPM";
        else
            arpDetail << juce::String::fromUTF8 ("à escuta ") << arpStatus.attacks << "/" << arpStatus.attacksNeeded;
    }
    const auto loopState = proc.looper.getState();
    using LoopState = loop::Looper::State;
    const juce::String loopTexts[] = { "vazio", "a gravar", "a tocar", "a sobrepor", "parado" };

    const std::vector<std::pair<const char*, juce::String>> details = {
        { "comp_on",   {} },
        { "oct_on",    choiceName ("oct_mode") },
        { "fuzz_on",   {} },
        { "boost_on",  {} },
        { "delay_on",  (choiceName ("delay_sync").startsWith ("Livre") ? juce::String() : choiceName ("delay_sync") + juce::String::fromUTF8 (" · ")) + juce::String (juce::roundToInt (proc.getDelayMs())) + " ms"
                         + (choiceName ("delay_mode") == "Ping-pong" ? juce::String::fromUTF8 (" · ping-pong") : juce::String()) },
        { "reverb_on", choiceName ("reverb_type") },
        { "chorus_on", {} },
        { "synth_on",  choiceName ("synth_wave") },
        { "arp_on",    arpDetail },
    };
    for (size_t i = 0; i < details.size(); ++i)
        pedals[i]->set (isOn (details[i].first), details[i].second);
    looperTile->set (loopState == LoopState::recording || loopState == LoopState::playing || loopState == LoopState::overdubbing,
                     loopTexts[(int) loopState] + (proc.looper.getLengthSeconds() > 0.0
                         ? " · " + juce::String (proc.looper.getLengthSeconds(), 1) + " s" : juce::String()));
    gateTile->set (isOn ("gate_on"), {});

    // Tap: o andamento do arpejador (ou do metrónomo, se estiver ligado), com o LED a marcar o tempo.
    float bpm = arpStatus.bpm;
    if (bpm <= 0.0f && isOn ("met_on"))
        bpm = value ("met_bpm");
    bool beat = false;
    if (bpm > 0.0f)
    {
        const double beatMs = 60000.0 / bpm;
        beat = std::fmod (juce::Time::getMillisecondCounterHiRes(), beatMs) < 110.0;
    }
    tap.set (bpm, beat);

    tunerTile.set (isOn ("tuner_on"), tunerReading);

    // Afinador ligado: o ecrã inteiro (menos quando há um painel aberto, por exemplo o do afinador).
    const bool showTuner = isOn ("tuner_on") && ! isPanelOpen();
    if (showTuner != tunerOverlay.isVisible())
    {
        tunerOverlay.setVisible (showTuner);
        if (showTuner)
            tunerOverlay.toFront (false);
    }
    if (showTuner)
        tunerOverlay.set (tunerReading, choiceName ("tuner_tuning") + juce::String::fromUTF8 ("  ·  ") + choiceName ("tuner_ref"),
                          (bool) proc.params.state.getProperty ("afinadorEstrobo", false));
    output->set (value ("master"));
    output->setMeter (juce::Decibels::gainToDecibels (proc.takeOutputPeak(), -100.0f), proc.takeLimiterHits() > 0);

    // Medidor de entrada: cai devagar e sobe logo, como o de saída; o aviso fica ~1,5 s.
    {
        const float db = juce::jmax (juce::Decibels::gainToDecibels (proc.takeInputPeak(), -100.0f), inputDb - 1.2f);
        const int clipFrames = proc.takeInputClips() > 0 ? 30 : juce::jmax (0, inputClipFrames - 1);
        if (std::abs (db - inputDb) > 0.05f || (clipFrames > 0) != (inputClipFrames > 0))
            repaint (inputArea);
        inputDb = db;
        inputClipFrames = clipFrames;
    }
    std::vector<float> bands;
    for (auto* id : BactoneProcessor::graphicEqIds)
        bands.push_back (proc.params.getParameter (id)->getValue());
    eq->set (bands, isOn ("geq_on"));

    // MIDI learn: contorno no mosaico à espera, ponto azul nos que têm MIDI aprendido.
    std::vector<Tile*> tiles;
    for (auto& a : amps) tiles.push_back (a.get());
    for (auto& t : pedals) tiles.push_back (t.get());
    tiles.push_back (&tunerTile);
    tiles.push_back (output.get());
    tiles.push_back (eq.get());
    for (auto* t : tiles)
    {
        const bool learningNow = t->learnId.isNotEmpty() && t->learnId == learningId;
        const bool learnedNow = t->learnId.isNotEmpty() && learnedIds.contains (t->learnId);
        if (learningNow != t->learning || learnedNow != t->learned || learningNow)
        {
            t->learning = learningNow;
            t->learned = learnedNow;
            t->repaint();
        }
    }

    if (panel != nullptr)
        panel->refresh (learningId, learnedIds);
    if (setlistPanel != nullptr)
        setlistPanel->refresh();

    abButton.setButtonText (proc.getABSlot() == 0 ? "Som A" : "Som B");
    undoButton.setEnabled (proc.undoManager.canUndo());
    recordButton.setButtonText (proc.recorder.isRecording() ? juce::String::fromUTF8 ("Parar gravação") : juce::String ("Gravar DI"));
    const auto preset = proc.presets.getCurrent();
    juce::String status;
    const auto list = proc.getSetlist();
    const int index = list.indexOf (preset);
    if (! list.isEmpty())
    {
        // Setlist: em que música vai e qual é a seguinte.
        status << "SETLIST " << (index >= 0 ? juce::String (index + 1) : juce::String ("-")) << "/" << list.size() << "   ";
        status << (preset.isEmpty() ? juce::String ("SEM PRESET") : upper (preset));
        const int next = index < 0 ? 0 : index + 1;
        status << (next < list.size() ? "   SEGUINTE: " + upper (list[next]) : juce::String ("   (FIM)"));
    }
    else
        status = preset.isEmpty() ? juce::String ("SEM PRESET") : "PRESET: " + upper (preset);
    if (proc.isPresetModified())
        status << "   *MODIFICADO*";
    if (recordText.isNotEmpty())
        status << "   " << recordText;
    if (status != statusText)
    {
        statusText = status;
        repaint (statusArea);
    }
}

void StageView::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    // Cabeçalho: o logótipo e, no modo concerto, o aviso.
    if (logo != nullptr)
    {
        const auto tamanho = logo->getDrawableBounds();
        const auto area = header.withWidth (juce::roundToInt ((float) header.getHeight() * tamanho.getWidth() / tamanho.getHeight()));
        const auto escala = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int largura = juce::roundToInt ((float) area.getWidth() * escala);
        const int altura = juce::roundToInt ((float) area.getHeight() * escala);
        if (logoImage.getWidth() != largura || logoImage.getHeight() != altura)
            logoImage = logotipo::rasteriza (*logo, largura, altura);
        g.drawImage (logoImage, area.toFloat());
    }
    else
    {
        // O desenho do logótipo não foi lido: pelo menos o nome.
        g.setColour (fg);
        g.setFont (display (17.0f));
        g.drawText ("MOLIBDENIUM", header, juce::Justification::centredLeft);
    }
    g.setColour (muted);
    g.setFont (mono (11.0f));
    if (concert)
        g.drawText ("MODO CONCERTO", modeLabel, juce::Justification::centredRight);

    // Medidor de entrada: a guitarra tal como chega da placa de som, de -60 a 0 dBFS. Perto de
    // 0 dBFS a placa pode saturar: fica vermelho e diz "ENTRADA ALTA" (baixar o ganho na placa).
    {
        auto a = inputArea.toFloat();
        const bool alta = inputClipFrames > 0;
        g.setColour (alta ? lead : muted);
        g.drawText (alta ? "ENTRADA ALTA" : "ENTRADA", a.removeFromLeft (100.0f), juce::Justification::centredRight);
        a.removeFromLeft (8.0f);
        const auto barra = a.withSizeKeepingCentre (a.getWidth(), 8.0f);
        g.setColour (surface2);
        g.fillRoundedRectangle (barra, 3.0f);
        const auto xDb = [&] (float db) { return barra.getX() + barra.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
        const float x = xDb (inputDb);
        for (auto [from, to, colour] : { std::tuple { -60.0f, -12.0f, colours::on }, std::tuple { -12.0f, -3.0f, warn }, std::tuple { -3.0f, 0.0f, lead } })
        {
            const float esquerda = xDb (from), direita = juce::jmin (x, xDb (to));
            if (direita > esquerda)
            {
                g.setColour (colour);
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom (esquerda, barra.getY(), direita, barra.getBottom()));
            }
        }
        if (alta)
        {
            g.setColour (lead);
            g.drawRoundedRectangle (barra.expanded (1.5f), 3.0f, 1.0f);
        }
    }

    // Barra de baixo: o estado.
    auto s = statusArea.toFloat();
    g.setColour (colours::on);
    g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ s.getX() + 5.0f, s.getCentreY() }));
    g.setColour (muted);
    g.setFont (mono (11.5f));
    g.drawText (statusText, s.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
}

void StageView::resized()
{
    if (panel != nullptr)
        panel->setBounds (getLocalBounds());
    tunerOverlay.setBounds (getLocalBounds());
    if (setlistPanel != nullptr)
        setlistPanel->setBounds (getLocalBounds());
    auto r = getLocalBounds().reduced (12);
    header = r.removeFromTop (20);
    modeLabel = header.removeFromRight (120);
    inputArea = header.removeFromRight (250).withTrimmedRight (16);
    r.removeFromTop (10);

    // Barra de baixo: os botões à direita, o estado à esquerda.
    auto bar = r.removeFromBottom (30);
    r.removeFromBottom (10);
    for (auto* b : { &recordButton, &undoButton, &abButton, &presetsButton, &nextButton, &setlistButton, &previousButton, &concertButton })
    {
        const int w = juce::jmax (84, juce::GlyphArrangement::getStringWidthInt (mono (12.0f), "Parar gravação") + 20);
        b->setBounds (bar.removeFromRight (b == &recordButton || b == &concertButton ? w : (b == &nextButton || b == &previousButton) ? 40 : 92));
        bar.removeFromRight (8);
    }
    statusArea = bar;

    // Canais (mais altos) e três filas de cinco mosaicos.
    constexpr int gap = 10;
    const int available = r.getHeight() - 3 * gap;
    const int ampHeight = juce::roundToInt ((float) available * 1.45f / 4.45f);
    auto ampRow = r.removeFromTop (ampHeight);
    r.removeFromTop (gap);
    const int ampWidth = (ampRow.getWidth() - 2 * gap) / 3;
    for (auto& a : amps)
    {
        a->setBounds (ampRow.removeFromLeft (ampWidth));
        ampRow.removeFromLeft (gap);
    }

    std::vector<juce::Component*> grid;
    for (auto& t : pedals)
        if (t.get() != gateTile)
            grid.push_back (t.get());
    for (auto* c : std::initializer_list<juce::Component*> { gateTile, &tap, &tunerTile, output.get(), eq.get() })
        grid.push_back (c);

    const int rowHeight = (r.getHeight() - 2 * gap) / 3;
    const int colWidth = (r.getWidth() - 4 * gap) / 5;
    for (size_t i = 0; i < grid.size(); ++i)
    {
        const int row = (int) i / 5, col = (int) i % 5;
        grid[i]->setBounds (r.getX() + col * (colWidth + gap), r.getY() + row * (rowHeight + gap), colWidth, rowHeight);
    }
}

void StageView::openPanel (const juce::String& key)
{
    if (key == "SETLIST")
    {
        setlistPanel = std::make_unique<SetlistPanel> (proc);
        setlistPanel->onClose = [this]
        {
            juce::Component::SafePointer<StageView> safe (this);
            juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePanel(); });
        };
        addAndMakeVisible (*setlistPanel);
        setlistPanel->setBounds (getLocalBounds());
        setlistPanel->toFront (false);
        return;
    }
    using Item = EffectPanel::Item;
    struct Spec { juce::Colour accent; const char* onId; std::vector<Item> items; };
    const std::vector<Item> ampItems = { { "gain", "Gain" }, { "bass", "Graves" }, { "mid", "Médios" }, { "treble", "Agudos" },
                                         { "presence", "Presença" }, { "depth", "Profundidade" }, { "master", "Master" },
                                         { "input", "Entrada" }, { "bright", "Bright" }, { "per_channel", "Botões por canal" },
                                         { "cab", "Cabine ligada" }, { "cab_type", "Cabine" } };
    std::vector<EffectPanel::Action> actions;
    int ampForActions = -1;
    Spec spec;
    juce::String title = key;
    if (key == "CLEAN" || key == "CRUNCH" || key == "LEAD")
    {
        // Os botões do amp são os do canal ativo: abrir o painel de um canal escolhe esse canal.
        const int amp = key == "CLEAN" ? 0 : key == "CRUNCH" ? 1 : 2;
        setParam ("amp", (float) amp);
        proc.syncChannelKnobs();
        spec = { amp == 0 ? clean : amp == 1 ? crunch : lead, nullptr, ampItems };
        ampForActions = amp;
    }
    else if (key == "COMPRESSOR")   spec = { colours::on, "comp_on", { { "comp_sustain", "Sustain" }, { "comp_level", "Nível" } } };
    else if (key == "OCTAVER")      spec = { colours::on, "oct_on", { { "oct_mode", "Modo" }, { "oct_level", "Oitava" }, { "oct_dry", "Direto" } } };
    else if (key == "FUZZ")         spec = { colours::on, "fuzz_on", { { "fuzz_drive", "Drive" }, { "fuzz_tone", "Tom" }, { "fuzz_level", "Nível" } } };
    else if (key == "BOOST")        spec = { colours::on, "boost_on", { { "boost_level", "Nível" } } };
    else if (key == "DELAY")        spec = { colours::on, "delay_on", { { "delay_mode", "Modo" }, { "delay_sync", "Sincronia" }, { "delay_time", "Tempo (livre)" },
                                                                        { "delay_fb", "Repetições" }, { "delay_mix", "Mistura" } } };
    else if (key == "REVERB")       spec = { colours::on, "reverb_on", { { "reverb_type", "Tipo" }, { "reverb_size", "Tamanho" },
                                                                         { "reverb_mix", "Mistura" } } };
    else if (key == "CHORUS")       spec = { colours::on, "chorus_on", { { "chorus_rate", "Velocidade" }, { "chorus_depth", "Profundidade" },
                                                                         { "chorus_mix", "Mistura" } } };
    else if (key == "SINTETIZADOR") spec = { colours::on, "synth_on", { { "synth_wave", "Onda" }, { "synth_pos", "Posição" },
                                                                        { "synth_mix", "Mistura" }, { "synth_filter", "Filtro" },
                                                                        { "synth_reso", "Ressonância" }, { "synth_env", "Envelope" },
                                                                        { "synth_attack", "Ataque" } } };
    else if (key == "ARPEJO")       spec = { colours::on, "arp_on", { { "arp_pattern", "Padrão" }, { "arp_division", "Divisão" },
                                                                      { "arp_attacks", "Ataques" }, { "arp_sync", "Tempo da DAW" },
                                                                      { "arp_swing", "Swing" }, { "arp_gate", "Duração" },
                                                                      { "arp_wave", "Som" }, { "arp_tone", "Tom" }, { "arp_level", "Nível" } } };
    else if (key == "LOOPER")
    {
        spec = { colours::on, nullptr, { { "loop_level", "Nível do loop" }, { "loop_half", "Meia velocidade" },
                                         { "met_on", "Metrónomo" }, { "met_bpm", "BPM" },
                                         { "met_level", "Nível do metrónomo" } } };
        auto& looper = proc.looper;
        actions = { { [] { return juce::String::fromUTF8 ("GRAVAR / TOCAR"); }, [&looper] { looper.press(); } },
                    { [] { return juce::String ("PARAR"); },                    [&looper] { looper.stop(); } },
                    { [] { return juce::String ("DESFAZER CAMADA"); },          [&looper] { looper.undo(); } },
                    { [] { return juce::String ("APAGAR LOOP"); },              [&looper] { looper.clear(); } } };
    }
    else if (key == "GATE")         spec = { colours::on, "gate_on", { { "gate_thresh", "Limiar" } } };
    else if (key == "MIDI")
    {
        title = "MIDI PARA FORA";
        spec = { colours::on, nullptr, { { "midi_clock", "Relógio MIDI" }, { "pc_out", "Program Change deste preset (0 = nenhum)" },
                                         { "pc_channel", "Canal do Program Change" } } };
    }
    else if (key == "EQ")
    {
        title = juce::String::fromUTF8 ("EQ GRÁFICO");
        spec = { colours::on, "geq_on", { { "geq_80", "80 Hz" }, { "geq_240", "240 Hz" }, { "geq_750", "750 Hz" },
                                          { "geq_2200", "2,2 kHz" }, { "geq_6600", "6,6 kHz" } } };
    }
    else if (key == "TAP")
    {
        title = "TEMPO";
        spec = { colours::on, "met_on", { { "met_bpm", "BPM do metrónomo" }, { "met_level", "Nível do metrónomo" },
                                          { "arp_sync", "Tempo da DAW" } } };
    }
    else if (key == "AFINADOR")     spec = { colours::on, "tuner_on", { { "tuner_tuning", "Afinação" }, { "tuner_ref", "Lá" },
                                                                        { "expr_mode", "Pedal de expressão" }, { "expr_target", "Destino do pedal" },
                                                                        { "expr_min", "Pedal mínimo" }, { "expr_max", "Pedal máximo" },
                                                                        { "expr_invert", "Inverter pedal" } } };
    else
        return;

    if (ampForActions >= 0)
    {
        // O modelo NAM é deste canal; a IR de cabine é a mesma para os três.
        auto* p = &proc;
        const int amp = ampForActions;
        actions = { { [p, amp] { const auto n = p->getNamModelName (amp);
                                 return n.isEmpty() ? juce::String ("CARREGAR MODELO NAM") : "NAM: " + n; },
                      [this] { if (onLoadNam != nullptr) onLoadNam(); } },
                    { [] { return juce::String ("AMP INTERNO"); }, [p, amp] { p->clearNamModel (amp); } },
                    { [p] { const auto n = p->getImpulseResponseName();
                            return n.isEmpty() ? juce::String ("CARREGAR IR DE CABINE") : "IR: " + n; },
                      [this] { if (onLoadIr != nullptr) onLoadIr(); } },
                    { [] { return juce::String ("CABINE SIMULADA"); }, [p] { p->clearImpulseResponse(); } } };
    }

    panel = std::make_unique<EffectPanel> (proc, title, spec.accent, spec.onId, spec.items, midiMenu);
    if (! actions.empty())
        panel->setActions (std::move (actions));
    panel->onClose = [this]
    {
        // Fecha depois de o clique acabar (o botão VOLTAR pertence ao painel que se apaga).
        juce::Component::SafePointer<StageView> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePanel(); });
    };
    addAndMakeVisible (*panel);
    panel->setBounds (getLocalBounds());
    panel->toFront (false);
}

void StageView::closePanel()
{
    panel.reset();
    setlistPanel.reset();
}

bool StageView::handleKey (const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
        return false;   // Ctrl+Z e afins ficam para a janela

    if (key == juce::KeyPress::escapeKey)
    {
        if (isPanelOpen())
            closePanel();
        else if (proc.params.getRawParameterValue ("tuner_on")->load() > 0.5f)
            setParam ("tuner_on", 0.0f);
        else
            return false;
        return true;
    }
    if (isPanelOpen())
        return false;   // com um painel aberto, as letras não mexem nos pedais por baixo

    if (key == juce::KeyPress::spaceKey)        { proc.tapTempo(); return true; }
    if (key == juce::KeyPress::leftKey)         { proc.setlistStep (-1); return true; }
    if (key == juce::KeyPress::rightKey)        { proc.setlistStep (1); return true; }

    const auto c = juce::CharacterFunctions::toUpperCase (key.getTextCharacter());
    if (c >= '1' && c <= '3')
    {
        setParam ("amp", (float) (c - '1'));
        return true;
    }
    if (c == 'X') { toggle ("tuner_on"); return true; }
    if (c == 'Z') { gateTile->onClick(); return true; }
    const juce::String pedalKeys ("QWERTASDFG");
    if (const int i = pedalKeys.indexOfChar (c); i >= 0 && i < (int) pedals.size() && pedals[(size_t) i]->onClick != nullptr)
    {
        pedals[(size_t) i]->onClick();
        return true;
    }
    return false;
}

void StageView::setConcertMode (bool on)
{
    concert = on;
    closePanel();

    // Os mosaicos: só o clique simples (ligar/desligar, mudar de canal, Tap...).
    std::vector<Tile*> tiles;
    for (auto& a : amps) tiles.push_back (a.get());
    for (auto& t : pedals) tiles.push_back (t.get());
    for (auto* t : std::initializer_list<Tile*> { &tap, &tunerTile, output.get(), eq.get() })
        tiles.push_back (t);
    for (auto* t : tiles)
    {
        t->locked = on;
        t->repaint();
    }

    // A barra: só o botão de sair (com duplo clique).
    for (auto* b : { &presetsButton, &abButton, &undoButton, &recordButton, &previousButton, &setlistButton, &nextButton })
        b->setVisible (! on);
    concertButton.setButtonText (on ? juce::String::fromUTF8 ("Sair: duplo clique") : juce::String ("Concerto"));
    concertButton.red = on;

    // Na aplicação (não no plugin), ecrã inteiro.
    if (juce::JUCEApplicationBase::isStandaloneApp())
        if (auto* top = getTopLevelComponent(); top != nullptr && top != this)
            juce::Desktop::getInstance().setKioskModeComponent (on ? top : nullptr, false);
    repaint();
}
}
