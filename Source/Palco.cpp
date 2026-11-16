#include "Palco.h"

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
    if (rightClick)
    {
        if (onRightClick != nullptr && learnId.isNotEmpty())
            onRightClick (this);
        return;
    }
    pressed = true;
    repaint();
}

void Tile::mouseUp (const juce::MouseEvent& e)
{
    if (! rightClick && pressed && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
        onClick();
    pressed = rightClick = false;
    repaint();
}

void Tile::paintOverChildren (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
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
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withPosition (r.getX() + 10.0f, r.getY() + 10.0f));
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
        g.drawFittedText (detail.toUpperCase(), detailArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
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
        g.drawFittedText (detail.toUpperCase(), detailArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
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

// --- Output ---

void OutputTile::set (float dB)
{
    if (juce::approximatelyEqual (dB, value))
        return;
    value = dB;
    repaint();
}

void OutputTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, dragging ? surface2 : surface, line);
    auto inner = r.reduced (16.0f, 10.0f);
    auto bar = inner.removeFromBottom (juce::jmin (10.0f, inner.getHeight() * 0.12f));
    inner.removeFromBottom (6.0f);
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
    param.setValueNotifyingHost (param.convertTo0to1 (0.0f));   // duplo clique: 0 dB
}

// --- EQ ---

void EqTile::set (std::array<float, 4> values)
{
    if (values == knob)
        return;
    knob = values;
    repaint();
}

juce::Rectangle<float> EqTile::trackFor (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    r.removeFromTop (juce::jmin (36.0f, r.getHeight() * 0.32f));
    r.removeFromBottom (14.0f);
    const float w = r.getWidth() / 4.0f;
    return juce::Rectangle<float> (14.0f, r.getHeight()).withCentre ({ r.getX() + w * ((float) i + 0.5f), r.getCentreY() });
}

int EqTile::faderAt (juce::Point<float> p) const
{
    const float w = (float) getWidth() / 4.0f;
    return juce::jlimit (0, 3, (int) (p.x / w));
}

void EqTile::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawCard (g, r, surface, line);
    auto top = r.reduced (16.0f, 10.0f);
    g.setColour (muted);
    drawFitted (g, "EQ", top.removeFromTop (juce::jmin (36.0f, top.getHeight() * 0.32f)), 36.0f);

    const char* labels[] = { "GRAV", "MED", "AGU", "PRES" };
    for (int i = 0; i < 4; ++i)
    {
        const auto t = trackFor (i);
        g.setColour (surface2);
        g.fillRoundedRectangle (t, 7.0f);
        g.setColour (muted);
        g.fillRect (juce::Rectangle<float> (t.getWidth() + 10.0f, 2.0f).withCentre (t.getCentre()));   // o meio: 0 dB
        const float y = t.getBottom() - t.getHeight() * juce::jlimit (0.0f, 1.0f, knob[(size_t) i] / 10.0f);
        g.setColour (i == active ? fg : meter);
        g.fillRoundedRectangle (juce::Rectangle<float> (t.getWidth() + 6.0f, 12.0f).withCentre ({ t.getCentreX(), y }), 2.0f);
        g.setColour (muted);
        g.setFont (mono (10.0f));
        g.drawText (labels[i], juce::Rectangle<float> (60.0f, 12.0f).withCentre ({ t.getCentreX(), t.getBottom() + 9.0f }),
                    juce::Justification::centred);
    }
}

void EqTile::mouseDown (const juce::MouseEvent& e)
{
    Tile::mouseDown (e);
    if (rightClick)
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

void EqTile::mouseUp (const juce::MouseEvent&)
{
    if (active >= 0)
        params[(size_t) active]->endChangeGesture();
    active = -1;
    pressed = rightClick = false;
    repaint();
}

void EqTile::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto* p = params[(size_t) faderAt (e.position)];
    p->setValueNotifyingHost (p->convertTo0to1 (5.0f));   // duplo clique: ao meio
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

// --- Palco ---

StageView::StageView (BactoneProcessor& p, std::function<void (const juce::String&, juce::Component*)> menu)
    : proc (p), midiMenu (std::move (menu))
{
    const char* names[] = { "CLEAN", "CRUNCH", "LEAD" };
    const juce::Colour ampColours[] = { clean, crunch, lead };
    for (int i = 0; i < 3; ++i)
    {
        amps[(size_t) i] = std::make_unique<AmpTile> (names[i], ampColours[i]);
        amps[(size_t) i]->onClick = [this, i] { setParam ("amp", (float) i); };
        amps[(size_t) i]->learnId = "amp";
        amps[(size_t) i]->onRightClick = [this] (juce::Component* c) { midiMenu ("amp", c); };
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
    gateTile = &addPedal ("GATE", "gate_on");

    tap.onClick = [this] { proc.tapTempo(); };
    tunerTile.onClick = [this] { toggle ("tuner_on"); };
    tunerTile.learnId = "tuner_on";
    tunerTile.onRightClick = [this] (juce::Component* c) { midiMenu ("tuner_on", c); };
    output = std::make_unique<OutputTile> (*dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter ("master")));
    output->learnId = "master";
    output->onRightClick = [this] (juce::Component* c) { midiMenu ("master", c); };
    std::array<juce::RangedAudioParameter*, 4> eqParams;
    const char* eqIds[] = { "bass", "mid", "treble", "presence" };
    for (size_t i = 0; i < 4; ++i)
        eqParams[i] = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (eqIds[i]));
    eq = std::make_unique<EqTile> (eqParams);
    for (auto* c : std::initializer_list<juce::Component*> { &tap, &tunerTile, output.get(), eq.get() })
        addAndMakeVisible (c);

    presetsButton.onClick = [this] { showPresetMenu(); };
    abButton.onClick = [this] { proc.switchAB(); };
    undoButton.onClick = [this] { proc.undoManager.undo(); };
    recordButton.onClick = [this] { if (onRecord != nullptr) onRecord(); };
    controlsButton.onClick = [this] { if (onOpenControls != nullptr) onOpenControls(); };
    for (auto* b : { &presetsButton, &abButton, &undoButton, &recordButton, &controlsButton })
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
    juce::PopupMenu menu;
    const auto names = proc.presets.getNames();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, juce::String (i + 1) + ". " + names[i], true, names[i] == proc.presets.getCurrent());
    juce::Component::SafePointer<StageView> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetsButton),
                        [safe, names] (int result)
                        {
                            if (safe != nullptr && result > 0)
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
        { "delay_on",  juce::String (juce::roundToInt (value ("delay_time"))) + " ms"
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
    output->set (value ("master"));
    eq->set ({ value ("bass"), value ("mid"), value ("treble"), value ("presence") });

    // MIDI learn: contorno no mosaico à espera, ponto azul nos que têm MIDI aprendido.
    std::vector<Tile*> tiles;
    for (auto& a : amps) tiles.push_back (a.get());
    for (auto& t : pedals) tiles.push_back (t.get());
    tiles.push_back (&tunerTile);
    tiles.push_back (output.get());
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

    abButton.setButtonText (proc.getABSlot() == 0 ? "Som A" : "Som B");
    undoButton.setEnabled (proc.undoManager.canUndo());
    recordButton.setButtonText (proc.recorder.isRecording() ? "Parar gravação" : "Gravar DI");
    const auto preset = proc.presets.getCurrent();
    auto status = (preset.isEmpty() ? juce::String ("SEM PRESET") : "PRESET: " + preset.toUpperCase());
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

    // Cabeçalho: o logótipo (três barras, como no RigPilot) e "CONTROLOS ›".
    auto h = header.toFloat();
    const juce::Colour barColours[] = { clean, crunch, lead };
    for (int i = 0; i < 3; ++i)
    {
        const float bh = 6.0f + 3.0f * (float) i;
        g.setColour (barColours[i]);
        g.fillRect (juce::Rectangle<float> (h.getX() + (float) i * 5.0f, h.getCentreY() + 7.0f - bh, 3.0f, bh));
    }
    g.setColour (fg);
    g.setFont (display (17.0f));
    g.drawText ("GUITAR FOR IDIOTS", h.withTrimmedLeft (22.0f), juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (mono (11.0f));
    g.drawText (juce::String::fromUTF8 ("CONTROLOS ›"), controlsLink, juce::Justification::centredRight);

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
    auto r = getLocalBounds().reduced (12);
    header = r.removeFromTop (22);
    controlsLink = header.removeFromRight (120);
    r.removeFromTop (10);

    // Barra de baixo: os botões à direita, o estado à esquerda.
    auto bar = r.removeFromBottom (30);
    r.removeFromBottom (10);
    for (auto* b : { &controlsButton, &recordButton, &undoButton, &abButton, &presetsButton })
    {
        const int w = juce::jmax (84, juce::GlyphArrangement::getStringWidthInt (mono (12.0f), "Parar gravação") + 20);
        b->setBounds (bar.removeFromRight (b == &recordButton ? w : 92));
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

void StageView::mouseUp (const juce::MouseEvent& e)
{
    if (controlsLink.contains (e.getPosition()) && onOpenControls != nullptr)
        onOpenControls();
}
}
