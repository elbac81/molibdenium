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
    if (area.getWidth() < 4.0f || area.getHeight() < 4.0f)
        return;   // um mosaico encolhido até quase nada: não há onde escrever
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

// --- Temas ---

void aplicaTema (const juce::String& tema)
{
    // Só as cores neutras mudam; as dos canais, a verde dos pedais e a dos avisos ficam.
    struct Cores { juce::uint32 bg, surface, surface2, line, fg, muted, meter, ledOff; };
    Cores c { 0xff090b0e, 0xff12161b, 0xff1a2027, 0xff28313a, 0xfff1f4f7, 0xff8e9aa7, 0xffd5dde6, 0xff3f1518 };
    if (tema == "claro")
        c = { 0xffe4e9ef, 0xfffbfcfd, 0xffdde3ea, 0xffbcc6d1, 0xff121820, 0xff56626f, 0xff27313c, 0xffe5c4c8 };
    else if (tema == "contraste")
        c = { 0xff000000, 0xff0b0b0b, 0xff222222, 0xff9a9a9a, 0xffffffff, 0xffdedede, 0xffffffff, 0xff551119 };
    colours::bg = juce::Colour (c.bg);
    colours::surface = juce::Colour (c.surface);
    colours::surface2 = juce::Colour (c.surface2);
    colours::line = juce::Colour (c.line);
    colours::fg = juce::Colour (c.fg);
    colours::muted = juce::Colour (c.muted);
    colours::meter = juce::Colour (c.meter);
    colours::ledOff = juce::Colour (c.ledOff);
    colours::temaAtual = tema;
}

bool temaClaro()
{
    return colours::bg.getPerceivedBrightness() > 0.5f;
}

juce::Colour inkFor (juce::Colour fill)
{
    return fill.getPerceivedBrightness() > 0.6f ? juce::Colour (0xff0b0f14) : juce::Colours::white;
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
    const auto cor = accentOr (colours::on);
    auto fill = on ? cor : surface;
    if (pressed)
        fill = fill.brighter (0.12f);
    drawCard (g, r, fill, on ? cor : (accent.isTransparent() ? line : accent.withAlpha (0.55f)));
    drawLed (g, r, on);

    auto text = r.reduced (16.0f, 10.0f);
    juce::Rectangle<float> detailArea;
    if (detail.isNotEmpty())
        detailArea = text.removeFromBottom (juce::jmin (18.0f, text.getHeight() * 0.22f));
    g.setColour (on ? inkFor (cor) : muted);
    drawFitted (g, title, text.withTrimmedRight (text.getWidth() * 0.04f), juce::jmin (64.0f, r.getHeight() * 0.42f));
    if (detail.isNotEmpty())
    {
        g.setColour ((on ? inkFor (cor) : muted).withAlpha (0.85f));
        g.setFont (mono (juce::jmin (13.0f, detailArea.getHeight())));
        g.drawFittedText (upper (detail), detailArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
}

// --- Botão com lista (o amp de cada canal) ---

void ChipButton::set (const juce::String& newText, const juce::String& newTag, juce::Colour newTagColour, bool onActiveTile)
{
    if (newText == text && newTag == tag && newTagColour == tagColour && onActiveTile == active)
        return;
    text = newText;
    tag = newTag;
    tagColour = newTagColour;
    active = onActiveTile;
    repaint();
}

void ChipButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (solid)
    {
        g.setColour (juce::Colour (pressed ? 0xff2a2a2a : 0xff171717));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.5f);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (pressed ? 0.5f : 0.3f));
        g.fillRoundedRectangle (r, 8.0f);
    }

    auto inner = r.reduced (10.0f, 4.0f);
    auto top = inner.removeFromTop (tag.isNotEmpty() ? inner.getHeight() * 0.52f : inner.getHeight());
    g.setColour ((active || solid ? juce::Colours::white : fg).withAlpha (locked ? 0.6f : 0.95f));
    g.setFont (mono (juce::jmin (13.5f, top.getHeight())));
    auto seta = top.removeFromRight (locked ? 0.0f : 14.0f);
    g.drawFittedText (upper (text), top.toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
    if (! locked)
    {
        // Seta para baixo: abre a lista.
        juce::Path p;
        const auto c = seta.getCentre();
        p.addTriangle (c.x - 5.0f, c.y - 2.5f, c.x + 5.0f, c.y - 2.5f, c.x, c.y + 3.5f);
        g.fillPath (p);
    }

    if (tag.isNotEmpty())
    {
        // A etiqueta: texto escuro num fundo da cor, para se ler em qualquer canal.
        const auto font = mono (10.5f);
        const float w = juce::jmin (inner.getWidth(), juce::GlyphArrangement::getStringWidth (font, upper (tag)) + 14.0f);
        const auto pill = juce::Rectangle<float> (inner.getX(), inner.getCentreY() - 8.0f, w, 16.0f);
        g.setColour (tagColour);
        g.fillRoundedRectangle (pill, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.85f));
        g.setFont (font);
        g.drawFittedText (upper (tag), pill.toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
}

void ChipButton::mouseDown (const juce::MouseEvent&)
{
    pressed = ! locked;
    repaint();
}

void ChipButton::mouseUp (const juce::MouseEvent& e)
{
    const bool click = pressed && getLocalBounds().contains (e.getPosition());
    pressed = false;
    repaint();
    if (click && onClick != nullptr)
        onClick();
}

// --- Botão pequeno (o "+ PEDAL" e o × das filas de pedais) ---

void SmallButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    if (round)
    {
        g.setColour (hover || pressed ? lead : juce::Colour (0xff2a3240));
        g.fillEllipse (r);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawEllipse (r, 1.0f);
        g.setColour (juce::Colours::white);
        g.setFont (mono (r.getHeight() * 0.7f));
        g.drawText (text, r.translated (0.0f, -0.5f), juce::Justification::centred, false);
        return;
    }
    g.setColour (pressed ? surface2 : surface);
    g.fillRoundedRectangle (r, 10.0f);
    juce::Path contorno, tracejado;
    contorno.addRoundedRectangle (r, 10.0f);
    const float tracos[] = { 5.0f, 4.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (tracejado, contorno, tracos, 2);
    g.setColour (hover ? warn : muted.withAlpha (0.7f));
    g.fillPath (tracejado);
    g.setFont (mono (12.0f));
    g.drawText (text, r, juce::Justification::centred, false);
}

void SmallButton::mouseUp (const juce::MouseEvent& e)
{
    const bool clique = pressed && getLocalBounds().contains (e.getPosition());
    pressed = false;
    repaint();
    if (clique && onClick != nullptr)
        onClick();
}

// --- Botão rotativo do amp desenhado ---

void AmpKnob::refresh()
{
    const float v = param.getValue();
    if (v != shown)
    {
        shown = v;
        repaint();
    }
}

void AmpKnob::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float labelH = juce::jlimit (8.0f, 15.0f, b.getHeight() * 0.24f);
    const float d = juce::jmax (8.0f, juce::jmin (b.getWidth() * 0.62f, b.getHeight() - labelH - 6.0f));
    const auto knob = juce::Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getY() + 2.0f + d * 0.5f });

    // Sombra, corpo preto com brilho em cima à esquerda, aro e o risco creme que marca o valor.
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (knob.translated (0.0f, d * 0.06f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4d4d4d), knob.getX() + d * 0.38f, knob.getY() + d * 0.32f,
                                             juce::Colour (0xff0e0e0e), knob.getRight(), knob.getBottom(), true));
    g.fillEllipse (knob);
    g.setColour (juce::Colours::black);
    g.drawEllipse (knob.reduced (0.5f), juce::jmax (1.0f, d * 0.05f));
    const float angulo = juce::degreesToRadians (-135.0f + 270.0f * juce::jlimit (0.0f, 1.0f, param.getValue()));
    juce::Path risco;
    risco.addRoundedRectangle (-d * 0.04f, -d * 0.43f, d * 0.08f, d * 0.36f, d * 0.03f);
    g.setColour (juce::Colour (0xfff3efe6));
    g.fillPath (risco, juce::AffineTransform::rotation (angulo).translated (knob.getCentre()));

    if (learning)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
        g.drawEllipse (knob.expanded (3.0f), 2.5f);
    }
    else if (learned)
    {
        g.setColour (clean.brighter (0.3f));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (knob.getTopRight().translated (-1.0f, 1.0f)));
    }

    g.setColour (juce::Colour (0xff2a241a));
    g.setFont (mono (labelH * 0.85f));
    g.drawText (name, b.withTop (knob.getBottom() + 3.0f).withHeight (labelH), juce::Justification::centredTop, false);
}

void AmpKnob::mouseDown (const juce::MouseEvent& e)
{
    if (locked)
        return;   // modo concerto: o som não se mexe sem querer
    if (e.mods.isPopupMenu())
    {
        if (onRightClick != nullptr)
            onRightClick (getParamId(), this);
        return;
    }
    dragging = true;
    dragStart = param.getValue();
    param.beginChangeGesture();
}

void AmpKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / 160.0f));
}

void AmpKnob::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        param.endChangeGesture();
    dragging = false;
}

void AmpKnob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (locked)
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.getDefaultValue());
    param.endChangeGesture();
}

void AmpKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (locked || w.deltaY == 0.0f)
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, param.getValue() + (w.deltaY > 0.0f ? 0.025f : -0.025f)));
    param.endChangeGesture();
}

// --- O amp e a coluna, desenhados ---

AmpCombo::AmpCombo (BactoneProcessor& p)
{
    const char* ids[] = { "gain", "bass", "mid", "treble", "master" };
    // DRIVE e não GAIN: o botão não é o gain do amp captado (esse ficou fixo no modelo), é o
    // nível que entra no modelo, como tocar com mais força ou pôr um boost à frente.
    const char* nomes[] = { "DRIVE", "BASS", "MID", "TREBLE", "MASTER" };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        knobs[i] = std::make_unique<AmpKnob> (*dynamic_cast<juce::RangedAudioParameter*> (p.params.getParameter (ids[i])), nomes[i]);
        addAndMakeVisible (*knobs[i]);
    }
    modelChip.solid = irChip.solid = true;
    addAndMakeVisible (modelChip);
    addAndMakeVisible (irChip);
}

juce::Rectangle<float> AmpCombo::comboArea() const
{
    // O amp tem sempre a mesma forma (2,35 por 1), centrado no mosaico.
    auto r = getLocalBounds().toFloat().reduced (4.0f);
    constexpr float forma = 2.35f;
    if (r.getWidth() > r.getHeight() * forma)
        return r.withSizeKeepingCentre (r.getHeight() * forma, r.getHeight());
    return r.withSizeKeepingCentre (r.getWidth(), r.getWidth() / forma);
}

juce::Rectangle<float> AmpCombo::panelArea() const
{
    const auto c = comboArea();
    return { c.getX() + c.getWidth() * 0.036f, c.getY() + c.getHeight() * 0.17f, c.getWidth() * 0.928f, c.getHeight() * 0.51f };
}

juce::Rectangle<float> AmpCombo::grillArea() const
{
    const auto c = comboArea();
    return { c.getX() + c.getWidth() * 0.036f, c.getY() + c.getHeight() * 0.70f, c.getWidth() * 0.928f, c.getHeight() * 0.20f };
}

juce::Rectangle<float> AmpCombo::switchArea() const
{
    // À esquerda do painel, à altura toda dele (menos as margens); o desenho é 2 por 1.
    const auto c = comboArea();
    auto p = panelArea();
    p = p.withTrimmedTop (c.getHeight() * 0.03f).withTrimmedBottom (c.getHeight() * 0.03f).withTrimmedLeft (c.getWidth() * 0.012f);
    return p.withWidth (juce::jmin (p.getHeight() * 2.0f, p.getWidth() * 0.42f));
}

AmpCombo::Seletor AmpCombo::seletor() const
{
    // O desenho do seletor tem 320 x 160 unidades, com a anilha centrada em (160, 116).
    const auto s = switchArea();
    const float k = juce::jmin (s.getHeight() / 160.0f, s.getWidth() / 320.0f);
    return { { s.getX() + 160.0f * k, s.getY() + 116.0f * k }, k };
}

juce::Point<float> AmpCombo::ponto (const Seletor& sel, float raio, float graus) const
{
    const float a = juce::degreesToRadians (graus);
    return sel.pivot + juce::Point<float> (raio * sel.k * std::sin (a), -raio * sel.k * std::cos (a));
}

juce::Rectangle<float> AmpCombo::zonaDoCanal (const Seletor& sel, int canal) const
{
    // A luz do canal à volta da anilha e o nome: por cima (CRUNCH) ou ao lado da luz (CLEAN, LEAD).
    const float a = leverAngles[canal], k = sel.k;
    const auto luz = ponto (sel, 75.0f, a);
    const float tx = a < 0.0f ? luz.x - 12.0f * k : a > 0.0f ? luz.x + 12.0f * k : luz.x;
    const float ty = a == 0.0f ? luz.y - 20.0f * k : luz.y;
    const float x0 = a < 0.0f ? tx - 62.0f * k : a > 0.0f ? luz.x - 10.0f * k : tx - 45.0f * k;
    const float x1 = a < 0.0f ? luz.x + 10.0f * k : a > 0.0f ? tx + 62.0f * k : tx + 45.0f * k;
    const float y0 = juce::jmin (ty, luz.y) - 15.0f * k, y1 = juce::jmax (ty, luz.y) + 12.0f * k;
    return { x0, y0, x1 - x0, y1 - y0 };
}

juce::Point<float> AmpCombo::jack (Ficha f) const
{
    // Por baixo da caixa, entre os pés: SEND, INPUT e RETURN.
    const auto c = comboArea();
    const float x = f == Ficha::send ? 0.24f : f == Ficha::input ? 0.48f : 0.72f;
    return { c.getX() + c.getWidth() * x, c.getY() + c.getHeight() * 0.975f };
}

int AmpCombo::channelAt (juce::Point<float> p) const
{
    const auto sel = seletor();
    for (int c = 0; c < 3; ++c)
        if (zonaDoCanal (sel, c).contains (p))
            return c;
    return p.getDistanceFrom (sel.pivot) < 66.0f * sel.k ? 3 : -1;
}

void AmpCombo::set (int activeChannel, const juce::String& stampText, juce::Colour newStampColour, bool cabinetOff)
{
    activeChannel = juce::jlimit (0, 2, activeChannel);
    if (activeChannel != active || stampText != stamp || newStampColour != stampColour || cabinetOff != cabOff)
    {
        active = activeChannel;
        stamp = stampText;
        stampColour = newStampColour;
        cabOff = cabinetOff;
        repaint();
    }

    // A alavanca vai até ao canal em poucos passos (isto corre ~20 vezes por segundo).
    const float alvo = leverAngles[active];
    if (leverAngle != alvo)
    {
        leverAngle = std::abs (alvo - leverAngle) < 1.0f ? alvo : leverAngle + (alvo - leverAngle) * 0.6f;
        repaint (switchArea().expanded (8.0f).toNearestInt());
    }
    for (auto& k : knobs)
        k->refresh();
}

void AmpCombo::setCaptureInfo (const juce::String& info)
{
    if (info != captureInfo)
    {
        captureInfo = info;
        repaint();
    }
}

void AmpCombo::resized()
{
    const auto c = comboArea();
    const bool cabe = c.getHeight() >= 110.0f;   // num mosaico pequeno de mais, só o desenho
    const auto sw = switchArea();
    auto direita = panelArea().withLeft (sw.getRight() + c.getWidth() * 0.02f)
                              .withTrimmedRight (c.getWidth() * 0.02f)
                              .withTrimmedTop (c.getHeight() * 0.035f).withTrimmedBottom (c.getHeight() * 0.03f);
    auto topo = direita.removeFromTop (direita.getHeight() * 0.38f);
    direita.removeFromTop (c.getHeight() * 0.015f);
    direita.removeFromBottom (c.getHeight() * 0.065f);   // a legenda: ANTES / DEPOIS DO MODELO

    modelChip.setBounds (topo.removeFromRight (juce::jmin (topo.getWidth() * 0.6f, 330.0f)).toNearestInt());
    const float colunas = direita.getWidth() / (float) knobs.size();
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (direita.withX (direita.getX() + colunas * (float) i).withWidth (colunas).toNearestInt());

    const auto grelha = grillArea();
    const float w = juce::jmin (grelha.getWidth() * 0.42f, 360.0f), h = juce::jmin (grelha.getHeight() * 0.5f, 40.0f);
    irChip.setBounds (juce::Rectangle<float> (grelha.getRight() - w - grelha.getWidth() * 0.02f,
                                              grelha.getBottom() - h - grelha.getHeight() * 0.14f, w, h).toNearestInt());

    modelChip.setVisible (cabe);
    irChip.setVisible (cabe);
    for (auto& k : knobs)
        k->setVisible (cabe);
}

void AmpCombo::mouseDown (const juce::MouseEvent& e)
{
    Tile::mouseDown (e);
    downOn = rightClick ? -1 : channelAt (e.position);
}

void AmpCombo::mouseUp (const juce::MouseEvent& e)
{
    // Um clique (carregar e largar no mesmo sítio) num canal ou na anilha; o resto (o AJUSTAR, o
    // toque longo, o clique direito) é o de qualquer mosaico.
    const int escolha = pressed && ! rightClick && ! longPressed && ! onAdjustLabel && downOn >= 0
                        && channelAt (e.position) == downOn ? downOn : -1;
    downOn = -1;
    Tile::mouseUp (e);
    if (escolha >= 0 && onChannel != nullptr)
        onChannel (escolha == 3 ? -1 : escolha);   // -1: o seguinte
}

void AmpCombo::paint (juce::Graphics& g)
{
    const auto c = comboArea();
    const float W = c.getWidth(), H = c.getHeight();
    const juce::Colour preto (0xff0d0d0d);
    const float traco = juce::jmax (1.5f, H * 0.008f);

    // Pés, pega e caixa.
    for (float x : { c.getX() + W * 0.07f, c.getRight() - W * 0.15f })
    {
        const juce::Rectangle<float> pe (x, c.getBottom() - H * 0.07f, W * 0.08f, H * 0.07f);
        g.setColour (juce::Colour (0xff1d1d1d));
        g.fillRoundedRectangle (pe, H * 0.016f);
        g.setColour (preto);
        g.drawRoundedRectangle (pe, H * 0.016f, traco * 0.75f);
    }
    {
        const juce::Rectangle<float> pega (c.getX() + W * 0.39f, c.getY() + H * 0.02f, W * 0.22f, H * 0.2f);
        juce::Path arco;
        arco.addRoundedRectangle (pega.getX(), pega.getY(), pega.getWidth(), pega.getHeight(), H * 0.08f, H * 0.08f, true, true, false, false);
        g.setColour (preto);
        g.strokePath (arco, juce::PathStrokeType (H * 0.045f));
        g.setColour (juce::Colour (0xff2d2d2d));
        g.strokePath (arco, juce::PathStrokeType (H * 0.028f));
        for (float x : { pega.getX() - W * 0.03f, pega.getRight() - W * 0.004f })
        {
            const juce::Rectangle<float> ferragem (x, c.getY() + H * 0.075f, W * 0.034f, H * 0.045f);
            g.setColour (juce::Colour (0xffa3a3a3));
            g.fillRoundedRectangle (ferragem, H * 0.012f);
            g.setColour (preto);
            g.drawRoundedRectangle (ferragem, H * 0.012f, traco * 0.75f);
        }
    }
    const auto caixa = juce::Rectangle<float> (c.getX() + W * 0.006f, c.getY() + H * 0.11f, W * 0.988f, H * 0.845f);
    const auto vermelho = accentOr (juce::Colour (0xffd83a20));   // a cor do modo Editar muda a da caixa
    g.setGradientFill (juce::ColourGradient (vermelho.brighter (0.25f), caixa.getX(), caixa.getY(),
                                             vermelho.darker (0.25f), caixa.getX(), caixa.getBottom(), false));
    g.fillRoundedRectangle (caixa, H * 0.05f);
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.fillRoundedRectangle (caixa.withHeight (H * 0.02f).translated (0.0f, H * 0.012f).reduced (W * 0.02f, 0.0f), H * 0.01f);
    g.setColour (preto);
    g.drawRoundedRectangle (caixa, H * 0.05f, traco);

    // As fichas, por baixo da caixa: o cabo desce até ao fundo do mosaico (o resto desenha-o o Palco).
    for (auto [qual, nome] : { std::pair { Ficha::send, "SEND" }, std::pair { Ficha::input, "INPUT" }, std::pair { Ficha::ret, "RETURN" } })
    {
        const auto p = jack (qual);
        const float raio = juce::jmax (5.0f, H * 0.03f);
        g.setColour (juce::Colour (0xff04060a));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (p.x - 3.0f, p.y, p.x + 3.0f, (float) getHeight()));
        g.setColour (juce::Colour (0xff8f9aab));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (p.x - 1.5f, p.y, p.x + 1.5f, (float) getHeight()));
        const auto ficha = juce::Rectangle<float> (raio * 2.0f, raio * 2.0f).withCentre (p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9ced6), p.x, p.y, juce::Colour (0xff1a1d22), p.x + raio, p.y + raio, true));
        g.fillEllipse (ficha);
        g.setColour (juce::Colour (0xff050608));
        g.fillEllipse (ficha.reduced (raio * 0.62f));
        g.drawEllipse (ficha, 1.0f);
        const auto letra = mono (juce::jlimit (8.0f, 11.0f, H * 0.04f));
        const float largura = juce::GlyphArrangement::getStringWidth (letra, nome) + 8.0f;
        const juce::Rectangle<float> etiqueta (p.x + raio + 3.0f, p.y - 7.0f, largura, 14.0f);
        g.setColour (bg);
        g.fillRoundedRectangle (etiqueta, 3.0f);
        g.setColour (fg.withAlpha (0.9f));
        g.setFont (letra);
        g.drawText (nome, etiqueta, juce::Justification::centred, false);
    }

    // O painel creme.
    const auto painel = panelArea();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7e6c8), 0.0f, painel.getY(),
                                             juce::Colour (0xffe8cfa6), 0.0f, painel.getBottom(), false));
    g.fillRoundedRectangle (painel, H * 0.026f);
    g.setColour (juce::Colour (0xffdcc093));
    g.drawRoundedRectangle (painel.reduced (H * 0.012f), H * 0.02f, H * 0.008f);
    g.setColour (preto);
    g.drawRoundedRectangle (painel, H * 0.026f, traco);

    // Ao lado da placa do modelo: o que o ficheiro diz da captura (o equipamento, o som, quem a
    // fez) ou, se não diz nada, a marca. A marca também está na grelha.
    {
        const auto sw = switchArea();
        auto marca = juce::Rectangle<float> (sw.getRight() + W * 0.02f, painel.getY() + H * 0.035f,
                                             (float) modelChip.getX() - sw.getRight() - W * 0.03f, painel.getHeight() * 0.3f);
        g.setColour (juce::Colour (0xff3a2414));
        if (captureInfo.isNotEmpty() && modelChip.isVisible())
        {
            g.setFont (juce::Font (juce::FontOptions (juce::jlimit (8.0f, 12.0f, marca.getHeight() * 0.34f))).italicised());
            g.drawFittedText (captureInfo, marca.toNearestInt(), juce::Justification::centredLeft, 3, 0.75f);
        }
        else
        {
            g.setFont (juce::Font (juce::FontOptions (juce::jmin (marca.getHeight() * 0.7f, W * 0.024f))).boldened().italicised());
            g.drawText ("molibdenium", marca, juce::Justification::centredLeft, true);
        }
    }

    // Por baixo dos botões, o que cada um faz: o DRIVE mexe no que entra no modelo; os outros
    // mexem no que sai dele (o modelo em si não tem botões).
    if (knobs[0]->isVisible())
    {
        const float y = (float) knobs[0]->getBottom(), h = H * 0.065f;
        const auto letra = mono (juce::jlimit (7.0f, 10.5f, h * 0.7f));
        const juce::Colour castanho (0xff6b5238);
        const auto legenda = [&] (float x0, float x1, const juce::String& texto)
        {
            const juce::Rectangle<float> zona (x0, y, x1 - x0, h);
            const float meio = zona.getCentreY(), metade = juce::GlyphArrangement::getStringWidth (letra, texto) * 0.5f + 5.0f;
            const float a = x0 + 6.0f, b = x1 - 6.0f, t0 = zona.getCentreX() - metade, t1 = zona.getCentreX() + metade;
            g.setColour (castanho.withAlpha (0.7f));
            if (t0 > a + 4.0f)
            {
                g.drawLine (a, meio, t0, meio, 1.0f);
                g.drawLine (a, meio - 4.0f, a, meio, 1.0f);
            }
            if (t1 < b - 4.0f)
            {
                g.drawLine (t1, meio, b, meio, 1.0f);
                g.drawLine (b, meio - 4.0f, b, meio, 1.0f);
            }
            g.setColour (castanho);
            g.setFont (letra);
            g.drawText (texto, zona, juce::Justification::centred, false);
        };
        legenda ((float) knobs[0]->getX(), (float) knobs[0]->getRight(), "ANTES");
        legenda ((float) knobs[1]->getX(), (float) knobs[4]->getRight(), "DEPOIS DO MODELO");
    }

    // A grelha do altifalante (mais escura com a cabine desligada ou quando a IR não se aplica).
    {
        const auto grelha = grillArea();
        g.setColour (juce::Colour (0xff4b3a2f));
        g.fillRoundedRectangle (grelha, H * 0.026f);
        g.saveState();
        g.reduceClipRegion (grelha.reduced (traco).toNearestInt());
        g.setColour (juce::Colours::black.withAlpha (0.38f));
        for (float y = grelha.getY(); y < grelha.getBottom(); y += H * 0.015f)
            g.fillRect (grelha.getX(), y, grelha.getWidth(), H * 0.0055f);
        g.setColour (juce::Colour (0xffffe8cd).withAlpha (0.11f));
        for (float x = grelha.getX(); x < grelha.getRight(); x += W * 0.011f)
            g.fillRect (x, grelha.getY(), W * 0.0055f, grelha.getHeight());
        if (cabOff || stampColour == colours::on)
        {
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRect (grelha);
        }
        g.restoreState();
        g.setColour (preto);
        g.drawRoundedRectangle (grelha, H * 0.026f, traco);

        const auto chapa = juce::Rectangle<float> (grelha.getX() + W * 0.025f, grelha.getY() + grelha.getHeight() * 0.2f,
                                                   W * 0.11f, juce::jmin (grelha.getHeight() * 0.32f, 26.0f));
        g.setColour (juce::Colour (0xff1a120e));
        g.fillRoundedRectangle (chapa, H * 0.012f);
        g.setColour (preto);
        g.drawRoundedRectangle (chapa, H * 0.012f, traco * 0.6f);
        g.setColour (juce::Colour (0xfff5e3c4));
        g.setFont (juce::Font (juce::FontOptions (chapa.getHeight() * 0.62f)).boldened().italicised());
        g.drawFittedText ("molibdenium", chapa.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);

        if (stamp.isNotEmpty())
        {
            // O aviso da cabine, como um carimbo por cima da grelha.
            const auto carimbo = juce::Rectangle<float> (grelha.getX() + grelha.getWidth() * 0.19f, grelha.getY() + grelha.getHeight() * 0.12f,
                                                         grelha.getWidth() * 0.36f, grelha.getHeight() * 0.76f);
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (-2.5f), carimbo.getCentreX(), carimbo.getCentreY()));
            g.setColour (juce::Colours::black.withAlpha (0.88f));
            g.fillRoundedRectangle (carimbo, H * 0.016f);
            g.setColour (stampColour);
            g.drawRoundedRectangle (carimbo, H * 0.016f, juce::jmax (1.5f, H * 0.006f));
            g.setFont (mono (juce::jlimit (9.0f, 15.0f, carimbo.getHeight() * 0.3f)));
            g.drawFittedText (upper (stamp), carimbo.reduced (8.0f, 3.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f);
            g.restoreState();
        }
    }

    // O seletor de 3 posições.
    const auto sel = seletor();
    const float k = sel.k;
    const juce::Colour cores[] = { colours::clean, colours::crunch, colours::lead };
    const char* nomes[] = { "CLEAN", "CRUNCH", "LEAD" };
    {
        const auto anilha = juce::Rectangle<float> (88.0f * k, 88.0f * k).withCentre (sel.pivot);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbf1dc), anilha.getX() + anilha.getWidth() * 0.4f, anilha.getY() + anilha.getHeight() * 0.35f,
                                                 juce::Colour (0xffd8bd8d), anilha.getRight(), anilha.getBottom(), true));
        g.fillEllipse (anilha);
        g.setColour (preto);
        g.drawEllipse (anilha, 3.0f * k);
        g.setColour (juce::Colour (0xffc3ab80));
        g.drawEllipse (juce::Rectangle<float> (64.0f * k, 64.0f * k).withCentre (sel.pivot), 1.5f * k);
    }
    for (int canal = 0; canal < 3; ++canal)
    {
        const float a = leverAngles[canal];
        const bool escolhido = canal == active;
        g.setColour (juce::Colour (0xff3a2414));
        g.drawLine (juce::Line<float> (ponto (sel, 35.0f, a), ponto (sel, 44.0f, a)), 2.5f * k);

        const auto luz = juce::Rectangle<float> (13.0f * k, 13.0f * k).withCentre (ponto (sel, 75.0f, a));
        if (escolhido)
        {
            g.setColour (cores[canal].withAlpha (0.35f));
            g.fillEllipse (luz.expanded (5.0f * k));
        }
        g.setColour (escolhido ? cores[canal] : cores[canal].interpolatedWith (juce::Colour (0xff3a3328), 0.7f));
        g.fillEllipse (luz);
        g.setColour (preto);
        g.drawEllipse (luz, 2.0f * k);

        const float altura = (escolhido ? 23.0f : 19.0f) * k;
        const auto zona = zonaDoCanal (sel, canal);
        const auto centroLuz = luz.getCentre();
        juce::Rectangle<float> texto;
        juce::Justification just = juce::Justification::centred;
        if (a < 0.0f)      { texto = { zona.getX(), centroLuz.y - altura, centroLuz.x - 12.0f * k - zona.getX(), altura * 2.0f }; just = juce::Justification::centredRight; }
        else if (a > 0.0f) { texto = { centroLuz.x + 12.0f * k, centroLuz.y - altura, zona.getRight() - centroLuz.x - 12.0f * k, altura * 2.0f }; just = juce::Justification::centredLeft; }
        else               texto = { zona.getX() - 20.0f * k, centroLuz.y - 20.0f * k - altura, zona.getWidth() + 40.0f * k, altura * 2.0f };
        g.setColour (escolhido ? cores[canal].darker (0.3f) : juce::Colour (0xff8b7556));
        g.setFont (display (altura));
        g.drawText (nomes[canal], texto, just, false);
    }
    {
        // A alavanca cromada com a ponta creme, a rodar à volta do centro da anilha; por cima, a porca.
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (leverAngle), sel.pivot.x, sel.pivot.y));
        const auto origem = sel.pivot - juce::Point<float> (115.0f * k, 116.0f * k);   // (0, 0) do desenho original
        const juce::Rectangle<float> haste (origem.x + 110.0f * k, origem.y + 66.0f * k, 10.0f * k, 52.0f * k);
        juce::ColourGradient cromado (juce::Colour (0xff6e6e6e), haste.getX(), 0.0f, juce::Colour (0xff7d7d7d), haste.getRight(), 0.0f, false);
        cromado.addColour (0.45, juce::Colour (0xfff4f4f4));
        g.setGradientFill (cromado);
        g.fillRoundedRectangle (haste, 5.0f * k);
        g.setColour (preto);
        g.drawRoundedRectangle (haste, 5.0f * k, 2.0f * k);
        const juce::Rectangle<float> ponta (origem.x + 104.0f * k, origem.y + 48.0f * k, 22.0f * k, 27.0f * k);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffffaf0), ponta.getX() + ponta.getWidth() * 0.35f, ponta.getY() + ponta.getHeight() * 0.3f,
                                                 juce::Colour (0xffb59c6c), ponta.getRight(), ponta.getBottom(), true));
        g.fillRoundedRectangle (ponta, 9.0f * k);
        g.setColour (preto);
        g.drawRoundedRectangle (ponta, 9.0f * k, 2.5f * k);
        g.restoreState();

        const auto porca = juce::Rectangle<float> (26.0f * k, 26.0f * k).withCentre (sel.pivot);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, porca.getX() + porca.getWidth() * 0.35f, porca.getY() + porca.getHeight() * 0.3f,
                                                 juce::Colour (0xff4f4f4f), porca.getRight(), porca.getBottom(), true));
        g.fillEllipse (porca);
        g.setColour (preto);
        g.drawEllipse (porca, 2.0f * k);
        g.setColour (juce::Colour (0xff1a1a1a));
        g.fillEllipse (juce::Rectangle<float> (9.0f * k, 9.0f * k).withCentre (sel.pivot));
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
    drawCard (g, r, pressed ? surface2 : surface, accentOr (line), true);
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
    drawCard (g, r, pressed ? surface2 : surface, on ? accentOr (colours::on).withAlpha (0.7f) : accentOr (line));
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
    drawCard (g, r, dragging ? surface2 : surface, clipFrames > 0 ? lead : accentOr (line));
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
    drawCard (g, r, surface, on ? accentOr (colours::on).withAlpha (0.7f) : accentOr (line));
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
    // O amp e a coluna, desenhados: o seletor muda de canal, a placa abre a lista do amp do canal
    // escolhido, a IR na grelha a da cabine, e o AJUSTAR (ou um toque longo) o painel do canal.
    combo = std::make_unique<AmpCombo> (proc);
    combo->onChannel = [this] (int canal)
    {
        // -1 (a anilha ou a alavanca): o canal a seguir ao que está a tocar (Lead -> Clean).
        if (canal < 0)
            canal = (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()) + 1) % 3;
        setParam ("amp", (float) canal);
    };
    combo->learnId = "amp";
    combo->onRightClick = [this] (juce::Component* c) { midiMenu ("amp", c); };
    combo->onAdjust = [this]
    {
        const int canal = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
        openPanel (juce::String (canal == 0 ? "CLEAN" : canal == 1 ? "CRUNCH" : "LEAD"));
    };
    combo->modelChip.onClick = [this] { showAmpMenu (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load())); };
    combo->irChip.onClick = [this] { showCabMenu(); };
    for (auto& k : combo->knobs)
        k->onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
    addAndMakeVisible (*combo);

    // Filas 1 e 2 (pedais e efeitos); o Gate abre a fila 3.
    addPedal ("COMPRESSOR", "comp_on");
    addPedal ("OCTAVER", "oct_on");
    addPedal ("FUZZ", "fuzz_on");
    addPedal ("BOOST", "boost_on");
    addPedal ("DELAY", "delay_on");
    addPedal ("REVERB", "reverb_on");
    addPedal ("CHORUS", "chorus_on");
    addPedal ("SINTETIZADOR", "synth_on", "SYNTH");
    addPedal ("ARPEJO", "arp_on", "ARPEGGIATOR");
    auto& looper = addPedal ("LOOPER", "");
    looper.onClick = [this] { proc.looper.press(); };
    looperTile = &looper;

    // As teclas de atalho (ver handleKey), escritas em cada mosaico.
    const char* pedalKeys = "QWERTASDFG";
    for (size_t i = 0; i < pedals.size() && i < 10; ++i)
        pedals[i]->keyHint = juce::String::charToString ((juce::juce_wchar) pedalKeys[i]);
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

    // Modo Editar: o botão no cabeçalho e, enquanto se edita, os botões da barra de baixo.
    editButton.onClick = [this] { setEditMode (true); };
    hiddenButton.onClick = [this] { showHiddenMenu(); };
    themeButton.onClick = [this] { showThemeMenu(); };
    doneButton.onClick = [this] { setEditMode (false); };
    resetButton.onClick = [this]
    {
        juce::Component::SafePointer<StageView> safe (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOkCancel (
                                          juce::MessageBoxIconType::QuestionIcon, juce::String::fromUTF8 ("Repor o Palco"),
                                          juce::String::fromUTF8 ("Voltar à disposição, às cores e ao tema de origem?"),
                                          "Repor", "Cancelar", this),
                                      [safe] (int escolha) { if (safe != nullptr && escolha == 1) safe->resetLayout(); });
    };
    addAndMakeVisible (editButton);
    for (auto* b : { &hiddenButton, &themeButton, &resetButton, &doneButton })
        addChildComponent (b);

    // As filas de pedais: o "+ PEDAL" no fim de cada uma e o × em cada pedal. Criados depois dos
    // mosaicos, ficam por cima deles (e por baixo dos painéis, que se abrem depois).
    for (int c = 0; c < 2; ++c)
    {
        addPedalButtons[(size_t) c] = std::make_unique<SmallButton> ("+ PEDAL", false);
        addPedalButtons[(size_t) c]->onClick = [this, c] { showAddPedalMenu (c); };
        addChildComponent (*addPedalButtons[(size_t) c]);
    }
    for (const char* id : { "COMPRESSOR", "OCTAVER", "FUZZ", "BOOST", "EQ", "CHORUS", "DELAY", "REVERB" })
    {
        auto botao = std::make_unique<SmallButton> (juce::String::fromUTF8 ("×"), true);
        const juce::String pedal (id);
        botao->onClick = [this, pedal] { removePedal (pedal); };
        addChildComponent (*botao);
        removePedalButtons.push_back ({ pedal, std::move (botao) });
    }

    layout = disposicao::Disposicao::le (layoutFile);
    applyLayout (false);
}

PedalTile& StageView::addPedal (const char* name, const char* paramId, const char* title)
{
    auto tile = std::make_unique<PedalTile> (juce::String::fromUTF8 (title != nullptr ? title : name));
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
    menu.setLookAndFeel (&menuLook);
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

    updateAmpAndCab();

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
    const bool showTuner = isOn ("tuner_on") && ! isPanelOpen() && ! editing;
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
    tiles.push_back (combo.get());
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

    for (auto& k : combo->knobs)   // e nos botões do amp
    {
        const bool learningNow = k->getParamId() == learningId, learnedNow = learnedIds.contains (k->getParamId());
        if (learningNow != k->learning || learnedNow != k->learned || learningNow)
        {
            k->learning = learningNow;
            k->learned = learnedNow;
            k->repaint();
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
    if (editing)
        status = juce::String::fromUTF8 ("ARRASTA PARA MOVER · BORDAS: TAMANHO · ×: ESCONDER · ●: COR");
    if (status != statusText)
    {
        statusText = status;
        repaint (statusArea);
    }
}

void StageView::paint (juce::Graphics& g)
{
    // Os mosaicos pintam-se a seguir, nesta mesma passagem: ficam também com o tema desta janela.
    garanteTema();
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
    if (editing)
    {
        g.setColour (temaClaro() ? warn.darker (1.2f) : warn);
        g.drawText ("MODO EDITAR", modeLabel, juce::Justification::centredRight);
    }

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

    // Os títulos das zonas: o nome e uma linha até ao fim.
    for (const auto& [area, nome] : zoneTitles)
    {
        const auto letra = mono (10.5f);
        const int largura = juce::GlyphArrangement::getStringWidthInt (letra, nome);
        g.setColour (muted);
        g.setFont (letra);
        g.drawText (nome, area.withWidth (largura + 4).withTrimmedLeft (2), juce::Justification::centredLeft);
        g.setColour (line);
        g.fillRect (juce::Rectangle<int> (area.getX() + largura + 14, area.getCentreY(), juce::jmax (0, area.getWidth() - largura - 14), 1));
    }

    paintCables (g);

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

    editButton.setBounds (modeLabel.withSizeKeepingCentre (modeLabel.getWidth(), 22).removeFromRight (84));

    // Barra de baixo: os botões à direita, o estado à esquerda. No modo Editar, os do modo Editar.
    auto bar = r.removeFromBottom (30);
    r.removeFromBottom (10);
    if (editing)
    {
        for (auto* b : { &doneButton, &resetButton, &themeButton, &hiddenButton })
        {
            b->setBounds (bar.removeFromRight (b == &doneButton ? 118 : b == &resetButton ? 92 : 190));
            bar.removeFromRight (8);
        }
    }
    else
    {
        for (auto* b : { &recordButton, &undoButton, &abButton, &presetsButton, &nextButton, &setlistButton, &previousButton, &concertButton })
        {
            const int w = juce::jmax (84, juce::GlyphArrangement::getStringWidthInt (mono (12.0f), "Parar gravação") + 20);
            b->setBounds (bar.removeFromRight (b == &recordButton || b == &concertButton ? w : (b == &nextButton || b == &previousButton) ? 40 : 92));
            bar.removeFromRight (8);
        }
    }
    statusArea = bar;

    // Os mosaicos, fila a fila, como diz a disposição (ver Disposicao.h). No modo Editar fica uma
    // faixa em baixo para largar um mosaico numa fila nova.
    gridArea = r;
    newRowArea = {};
    if (editing)
    {
        newRowArea = r.removeFromBottom (44);
        r.removeFromBottom (gap);
    }
    geometry.clear();
    zoneTitles.clear();
    cadeias = {};

    // As filas a mostrar: as da disposição e, numa zona de pedais que ficou sem nenhum, uma fila
    // vazia (com o aviso e o "+ PEDAL"), para se poder voltar a juntar pedais. A geometria guarda
    // só as da disposição (o modo Editar conta com elas pela mesma ordem).
    struct Item { int fila; juce::String zona; float altura; };
    std::vector<Item> itens;
    for (const auto& z : disposicao::zonas())
    {
        bool tem = false;
        for (int i = 0; i < (int) layout.filas.size(); ++i)
            if (layout.filas[(size_t) i].zona == z.id)
            {
                itens.push_back ({ i, z.id, layout.filas[(size_t) i].altura });
                tem = true;
            }
        if (! tem && cadeiaDe (z.id) >= 0)
            itens.push_back ({ -1, z.id, z.altura });
    }
    float somaAlturas = 0.0f;
    for (const auto& item : itens)
        somaAlturas += item.altura;
    const int numFilas = (int) itens.size();
    auto comecaZona = [&] (int i) { return i == 0 || itens[(size_t) i].zona != itens[(size_t) i - 1].zona; };
    auto acabaZona = [&] (int i) { return i == numFilas - 1 || itens[(size_t) i].zona != itens[(size_t) i + 1].zona; };
    int numZonas = 0;
    for (int i = 0; i < numFilas; ++i)
        numZonas += comecaZona (i) ? 1 : 0;
    const int alturaUtil = r.getHeight() - gap * juce::jmax (0, numFilas - 1) - zoneTitleHeight * numZonas;
    for (auto& b : addPedalButtons)
        b->setVisible (false);
    int y = r.getY();
    for (int i = 0; i < numFilas; ++i)
    {
        const auto& item = itens[(size_t) i];
        if (comecaZona (i))
        {
            // O título da zona, numa faixa fina por cima da primeira fila dela.
            // Nas zonas de pedais, depois da margem por onde desce o cabo do loop.
            const int margem = cadeiaDe (item.zona) >= 0 ? caboMargem : 0;
            zoneTitles.push_back ({ { r.getX() + margem, y, r.getWidth() - margem, zoneTitleHeight }, disposicao::nomeDaZona (item.zona) });
            y += zoneTitleHeight;
        }
        const int h = i == numFilas - 1 ? r.getBottom() - y
                                        : juce::roundToInt ((float) alturaUtil * item.altura / juce::jmax (0.01f, somaAlturas));
        const juce::Rectangle<int> linhaArea (r.getX(), y, r.getWidth(), juce::jmax (0, h));
        auto area = linhaArea;

        // Numa fila de pedais: margens para os cabos que descem pelos lados, a origem no início da
        // primeira fila ("GUITARRA" ou "DO SEND") e o "+ PEDAL" no fim da última.
        if (const int c = cadeiaDe (item.zona); c >= 0)
        {
            auto& cadeia = cadeias[(size_t) c];
            area = area.reduced (caboMargem, 0);
            if (comecaZona (i))
            {
                cadeia.primeiraFila = linhaArea;
                cadeia.fonte = area.removeFromLeft (fonteLargura).withSizeKeepingCentre (fonteLargura, juce::jmin (26, h));
                area.removeFromLeft (gap);
            }
            const auto zona = item.zona;
            const bool faltaAlgum = std::any_of (layout.escondidos.begin(), layout.escondidos.end(),
                                                 [&] (const juce::String& id) { return disposicao::zonaDe (id) == zona; });
            if (acabaZona (i) && faltaAlgum)
            {
                auto& botao = *addPedalButtons[(size_t) c];
                botao.setBounds (area.removeFromRight (addLargura));
                botao.setVisible (! editing && ! concert);
                area.removeFromRight (gap);
            }
            if (item.fila < 0)
                cadeia.vazio = area;
        }

        if (item.fila >= 0)
        {
            const auto& fila = layout.filas[(size_t) item.fila];
            RowGeometry linha { linhaArea, {} };
            float somaLarguras = 0.0f;
            for (const auto& m : fila.mosaicos)
                somaLarguras += m.largura;
            const int n = (int) fila.mosaicos.size();
            const int larguraUtil = area.getWidth() - gap * juce::jmax (0, n - 1);
            int x = area.getX();
            for (int j = 0; j < n; ++j)
            {
                const auto& m = fila.mosaicos[(size_t) j];
                const int w = j == n - 1 ? area.getRight() - x
                                         : juce::roundToInt ((float) larguraUtil * m.largura / juce::jmax (0.01f, somaLarguras));
                const juce::Rectangle<int> tile (x, y, juce::jmax (0, w), juce::jmax (0, h));
                if (auto* t = tileFor (m.id))
                    t->setBounds (tile);
                linha.tiles.push_back ({ m.id, tile });
                x += w + gap;
            }
            geometry.push_back (linha);
        }
        y += h + gap;
    }

    // O × de cada pedal numa fila, no canto de cima à direita (fora do modo Editar, que tem o seu,
    // e do modo concerto).
    for (auto& [id, botao] : removePedalButtons)
    {
        const auto tile = getTileBounds (id);
        botao->setVisible (! tile.isEmpty() && ! editing && ! concert && tile.getWidth() >= 60);
        botao->setBounds (juce::Rectangle<int> (22, 22).withCentre ({ tile.getRight() - 4, tile.getY() + 4 }));
    }
    if (layoutEditor != nullptr)
        layoutEditor->setBounds (gridArea);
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
    const std::vector<Item> ampItems = { { "gain", "Drive" }, { "bass", "Graves" }, { "mid", "Médios" }, { "treble", "Agudos" },
                                         { "master", "Master" }, { "input", "Entrada" }, { "per_channel", "Botões por canal" },
                                         { "cab", "Cabine ligada" } };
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
        // O modelo NAM e a IR de cabine são deste canal.
        auto* p = &proc;
        const int amp = ampForActions;
        actions = { { [p, amp] { const auto n = p->getNamModelName (amp);
                                 return n.isEmpty() ? juce::String ("IMPORTAR MODELO NAM") : "NAM: " + n; },
                      [this, amp] { chooseNamFiles (amp); } },
                    { [] { return juce::String ("SEM MODELO (SOM DIRETO)"); }, [p, amp] { p->clearNamModel (amp); } },
                    { [p, amp] { const auto n = p->getImpulseResponseName (amp);
                                 return n.isEmpty() ? juce::String ("IMPORTAR IR DE CABINE") : "IR: " + n; },
                      [this, amp] { chooseIrFiles (amp); } },
                    { [] { return juce::String ("SEM IR"); }, [p, amp] { p->clearImpulseResponse (amp); } } };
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

    if (editing)
    {
        // No modo Editar as teclas não mexem nos pedais; Esc sai.
        if (key == juce::KeyPress::escapeKey)
            setEditMode (false);
        return true;
    }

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
    if (on)
        setEditMode (false);
    concert = on;
    closePanel();
    editButton.setVisible (! on);

    // Os mosaicos: só o clique simples (ligar/desligar, mudar de canal, Tap...).
    std::vector<Tile*> tiles;
    tiles.push_back (combo.get());
    for (auto& t : pedals) tiles.push_back (t.get());
    for (auto* t : std::initializer_list<Tile*> { &tap, &tunerTile, output.get(), eq.get() })
        tiles.push_back (t);
    for (auto* t : tiles)
    {
        t->locked = on;
        t->repaint();
    }
    for (auto* chip : { &combo->modelChip, &combo->irChip })   // as listas do amp e da cabine também ficam fechadas
    {
        chip->locked = on;
        chip->repaint();
    }
    for (auto& k : combo->knobs)   // e os botões do amp não rodam sem querer
        k->locked = on;

    // A barra: só o botão de sair (com duplo clique).
    for (auto* b : { &presetsButton, &abButton, &undoButton, &recordButton, &previousButton, &setlistButton, &nextButton })
        b->setVisible (! on);
    concertButton.setButtonText (on ? juce::String::fromUTF8 ("Sair: duplo clique") : juce::String ("Concerto"));
    concertButton.red = on;

    // Na aplicação (não no plugin), ecrã inteiro.
    if (juce::JUCEApplicationBase::isStandaloneApp())
        if (auto* top = getTopLevelComponent(); top != nullptr && top != this)
            juce::Desktop::getInstance().setKioskModeComponent (on ? top : nullptr, false);
    resized();   // o × e o "+ PEDAL" das filas de pedais escondem-se (ou voltam)
    repaint();
}

// --- Modelos NAM e IR: as listas, a importação e o arrastar de ficheiros ---

namespace
{
    const char* const canalNome[] = { "CLEAN", "CRUNCH", "LEAD" };

    juce::String u (const char* texto) { return juce::String::fromUTF8 (texto); }

    // As pastas da biblioteca (marca › amp › canal...) em submenus. Cada item é um índice da
    // lista, que já vem pela ordem das pastas: os submenus ficam pela mesma ordem (natural).
    struct Arvore
    {
        std::vector<std::pair<juce::String, std::unique_ptr<Arvore>>> pastas;
        std::vector<int> itens;

        void junta (const juce::StringArray& caminho, int item)
        {
            auto* no = this;
            for (const auto& nome : caminho)
            {
                auto it = std::find_if (no->pastas.begin(), no->pastas.end(), [&] (const auto& p) { return p.first == nome; });
                if (it == no->pastas.end())
                {
                    no->pastas.emplace_back (nome, std::make_unique<Arvore>());
                    it = std::prev (no->pastas.end());
                }
                no = it->second.get();
            }
            no->itens.push_back (item);
        }

        // Primeiro as pastas, depois os ficheiros desta pasta. O item atual fica com visto, e
        // também os submenus por onde se chega a ele. Devolve true se o atual está aqui dentro.
        bool enche (juce::PopupMenu& menu, int primeiroId, const std::function<juce::String (int)>& texto,
                    const std::function<bool (int)>& atual) const
        {
            bool tem = false;
            for (const auto& [nome, sub] : pastas)
            {
                juce::PopupMenu submenu;
                const bool dentro = sub->enche (submenu, primeiroId, texto, atual);
                menu.addSubMenu (nome, submenu, true, nullptr, dentro);
                tem = tem || dentro;
            }
            for (const int k : itens)
            {
                const bool este = atual (k);
                menu.addItem (primeiroId + k, texto (k), true, este);
                tem = tem || este;
            }
            return tem;
        }
    };

    juce::String etiquetaCabine (biblioteca::Cabine c)
    {
        switch (c)
        {
            case biblioteca::Cabine::incluida: return u ("já tem cabine");
            case biblioteca::Cabine::precisa:  return u ("precisa de cabine");
            case biblioteca::Cabine::pedal:    return u ("só pedal: precisa de amp e cabine");
            case biblioteca::Cabine::desconhecida:
            default:                           return u ("não diz se tem cabine");
        }
    }
}

void StageView::updateAmpAndCab()
{
    using biblioteca::Cabine;
    garanteTema();   // as cores das etiquetas ficam guardadas nos mosaicos
    const int active = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    const bool cabOn = proc.params.getRawParameterValue ("cab")->load() > 0.5f;
    const juce::String canal (canalNome[active]);

    // O modelo do canal escolhido, na placa do amp, com o que diz da cabine.
    const auto ficheiro = proc.getNamModelFile (active);
    if (ficheiro != shownNam[(size_t) active])
    {
        // Os metadados leem-se uma vez por modelo (isto corre 20 vezes por segundo).
        shownNam[(size_t) active] = ficheiro;
        biblioteca::Modelo m;
        juce::String erro;
        const bool leu = ficheiro != juce::File() && biblioteca::leNam (ficheiro, m, erro);
        shownNamName[(size_t) active] = ficheiro == juce::File() ? juce::String() : leu ? m.nome : ficheiro.getFileNameWithoutExtension();
        shownNamDetail[(size_t) active] = leu ? m.detalhe : juce::String();
    }
    const auto ir = proc.getImpulseResponseFile (active);
    const bool temNam = ficheiro != juce::File();
    const auto cabNam = proc.getNamCabinet (active);

    juce::String texto ("SEM MODELO"), tag;
    juce::Colour cor = muted;
    if (! temNam)
    {
        tag = u ("som direto: escolhe um modelo");
        cor = warn;
    }
    else
    {
        texto = shownNamName[(size_t) active];
        switch (cabNam)
        {
            case Cabine::incluida:     tag = u ("já tem cabine");                                   cor = colours::on; break;
            case Cabine::precisa:      tag = u ("precisa de cabine");                               cor = juce::Colour (0xfff2c84b); break;
            case Cabine::pedal:        tag = u ("só pedal: precisa de amp e cabine");               cor = warn; break;
            case Cabine::desconhecida:
            default:                   tag = u ("tem cabine? diz na lista");                        cor = juce::Colour (0xffd5dde6); break;
        }
    }
    combo->modelChip.set (texto, tag, cor, true);
    combo->setCaptureInfo (temNam ? shownNamDetail[(size_t) active] : juce::String());

    // A IR do canal, na grelha. Sem modelo, a IR não se aplica (o som é a guitarra direta), e diz-se
    // aqui: o "sem modelo" já está na placa do modelo, não se repete na grelha.
    const juce::String nomeIr = ! cabOn ? u ("cabine desligada")
                              : ! temNam ? u ("sem modelo: a IR não se aplica")
                              : ir != juce::File() ? u ("IR do ") + canal + ": " + ir.getFileNameWithoutExtension()
                                                   : u ("IR do ") + canal + u (": nenhuma");
    combo->irChip.set (nomeIr, {}, {}, true);

    // O aviso da cabine, em grande na grelha: só quando há alguma coisa a dizer.
    juce::String aviso;
    juce::Colour corAviso = warn;
    if (! temNam)
    {
        // nada: o aviso está na placa do modelo
    }
    else if (cabNam == Cabine::incluida)
    {
        aviso = cabOn ? u ("Não se aplica no ") + canal + u (": o modelo já tem cabine")
                      : u ("O modelo do ") + canal + u (" já tem cabine");
        corAviso = colours::on;
    }
    else if (cabNam == Cabine::pedal)
        aviso = u ("O modelo do ") + canal + u (" é só um pedal: falta o amp");
    else if (! cabOn)
    {
        aviso = u ("O ") + canal + u (" precisa de cabine: liga-a");
        corAviso = ledOn;
    }
    else if (ir == juce::File())
        aviso = u ("O ") + canal + u (" não tem IR: escolhe uma");
    else if (cabNam == Cabine::desconhecida)
        aviso = u ("O modelo do ") + canal + u (" não diz se tem cabine");
    combo->set (active, aviso, corAviso, ! cabOn || ! temNam);   // a grelha escurece quando não soa
}

StageView::Menu StageView::ampMenu (int amp)
{
    using biblioteca::Cabine;
    Menu resultado;
    if (amp < 0 || amp > 2)
        return resultado;
    const auto modelos = biblioteca::modelosNam (namFolder);
    const auto atual = proc.getNamModelFile (amp);

    juce::PopupMenu menu;
    menu.addSectionHeader ("AMP DO " + juce::String (canalNome[amp]));
    menu.addItem (1, u ("Sem modelo (som direto)"), true, atual == juce::File());
    menu.addSeparator();
    menu.addSectionHeader ("MODELOS NAM");
    Arvore arvore;
    for (size_t k = 0; k < modelos.size(); ++k)
        arvore.junta (modelos[k].pastas, (int) k);
    const bool atualNaLista = arvore.enche (menu, 100,
        [&] (int k)
        {
            const auto& m = modelos[(size_t) k];
            return m.nome + "   -   " + etiquetaCabine (m.cabine) + (m.detalhe.isNotEmpty() ? "   (" + m.detalhe + ")" : juce::String());
        },
        [&] (int k) { return modelos[(size_t) k].ficheiro == atual; });
    if (atual != juce::File() && ! atualNaLista)
        menu.addItem (2, atual.getFileNameWithoutExtension() + u ("   (noutra pasta)"), true, true);
    if (modelos.empty())
        menu.addItem (3, u ("Ainda não há modelos: importa ficheiros .nam ou arrasta-os para a janela"), false, false);
    menu.addSeparator();
    menu.addItem (10, u ("Importar modelos NAM..."));
    if (atual != juce::File())
    {
        biblioteca::Modelo m;
        juce::String erro;
        biblioteca::leNam (atual, m, erro);
        juce::PopupMenu cabine;
        cabine.addItem (20, u ("Já tem cabine (a IR do canal não se aplica)"), true,
                        m.escolhida && m.cabine == Cabine::incluida);
        cabine.addItem (21, u ("Precisa de cabine"), true, m.escolhida && m.cabine == Cabine::precisa);
        cabine.addItem (22, u ("O que o ficheiro diz: ") + etiquetaCabine (biblioteca::cabineDoTipo (m.tipo)), true, ! m.escolhida);
        menu.addSubMenu (u ("Este modelo tem cabine?"), cabine);
    }
    {
        // Calibração da entrada: vale para todos os canais (é da placa de som, não do canal).
        auto db = [] (double v, int casas)
        {
            return (v < 0.0 ? "-" : "+") + juce::String (std::abs (v), casas).replace (".", ",");
        };
        const bool ligada = proc.isInputCalibrationOn();
        const double placa = proc.getInterfaceDbu();
        juce::PopupMenu cal;
        cal.addSectionHeader (u ("O NÍVEL DA TUA PLACA DE SOM A 0 dBFS (VEM NA FICHA TÉCNICA)"));
        cal.addItem (30, u ("Sem calibração: só o Drive"), true, ! ligada);
        for (int n = 0; n <= 26; ++n)
            cal.addItem (40 + n, db (n, 0) + " dBu", true, ligada && std::lround (placa) == n);
        if (atual != juce::File())
        {
            cal.addSeparator();
            const double nivel = proc.getNamInputLevel (amp);
            if (! std::isfinite (nivel))
                cal.addItem (31, u ("Este modelo não diz com que nível foi captado: não se calibra"), false, false);
            else if (ligada)
                cal.addItem (31, u ("Este modelo foi captado com a placa a ") + db (nivel, 1) + u (" dBu: a entrada fica ")
                                     + db (proc.getNamCalibrationDb (amp), 1) + " dB", false, false);
            else
                cal.addItem (31, u ("Este modelo foi captado com a placa a ") + db (nivel, 1) + " dBu", false, false);
        }
        menu.addSubMenu (u ("Calibrar a entrada (todos os canais): ") + (ligada ? u ("placa a ") + db (placa, 0) + " dBu" : u ("desligada")), cal);
    }
    menu.addItem (11, u ("Abrir a pasta dos modelos"));

    resultado.menu = menu;
    resultado.escolhe = [this, amp, modelos, atual] (int escolha)
    {
        auto& p = proc;
        juce::String erro;
        if (escolha == 1)
            p.clearNamModel (amp);
        else if (escolha >= 100 && escolha - 100 < (int) modelos.size())
        {
            const auto& m = modelos[(size_t) (escolha - 100)];
            if (! p.loadNamModel (amp, m.ficheiro, erro))
                showErrors (juce::StringArray (m.nome + ": " + erro));
        }
        else if (escolha == 10)
        {
            chooseNamFiles (amp);
            return;
        }
        else if (escolha >= 20 && escolha <= 22)
        {
            // A escolha guarda-se na biblioteca (no ".cabines" da pasta do modelo, que pode ser uma
            // subpasta), não na pasta de onde o modelo veio (a de um preset antigo, as
            // Transferências): um modelo de fora entra primeiro na biblioteca e o canal passa a usar
            // a cópia. Voltar ao que o ficheiro diz não precisa de copiar nada.
            auto modelo = atual;
            if (escolha != 22 && ! modelo.isAChildOf (namFolder))
            {
                const auto copia = biblioteca::importa (modelo, namFolder, erro);
                if (copia == juce::File() || ! p.loadNamModel (amp, copia, erro))
                {
                    showErrors (juce::StringArray (modelo.getFileNameWithoutExtension() + ": " + erro));
                    updateAmpAndCab();
                    return;
                }
                modelo = copia;
            }
            if (! biblioteca::escolheCabine (modelo, escolha == 20 ? Cabine::incluida : escolha == 21 ? Cabine::precisa : Cabine::desconhecida))
                showErrors (juce::StringArray (u ("Não deu para guardar se o modelo tem cabine em ")
                                               + modelo.getParentDirectory().getFullPathName()));
            p.refreshNamCabinets();
        }
        else if (escolha == 30)
            p.setInputCalibration (false, p.getInterfaceDbu());
        else if (escolha >= 40 && escolha <= 66)
            p.setInputCalibration (true, (double) (escolha - 40));
        else if (escolha == 11)
        {
            namFolder.createDirectory();
            namFolder.startAsProcess();
        }
        updateAmpAndCab();
    };
    return resultado;
}

StageView::Menu StageView::cabMenu()
{
    Menu resultado;
    const int active = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    const bool cabOn = proc.params.getRawParameterValue ("cab")->load() > 0.5f;
    const auto ir = proc.getImpulseResponseFile (active);
    const auto lista = biblioteca::irs (irFolder);

    juce::PopupMenu menu;
    if (proc.getNamModelFile (active) == juce::File())
        menu.addSectionHeader (u ("O ") + canalNome[active] + u (" não tem modelo: a guitarra passa direta, sem IR"));
    else if (proc.cabinetSkipped (active))
        menu.addSectionHeader (u ("O modelo do ") + canalNome[active] + u (" já tem cabine: a IR não se aplica"));
    menu.addItem (1, u ("Cabine desligada (nos três canais)"), true, ! cabOn);
    menu.addItem (2, u ("Sem IR no ") + canalNome[active], true, cabOn && ir == juce::File());
    menu.addSeparator();
    menu.addSectionHeader (u ("IR DO ") + canalNome[active]);
    Arvore arvore;
    for (size_t k = 0; k < lista.size(); ++k)
        arvore.junta (biblioteca::subpastas (lista[k], irFolder), (int) k);
    const bool irNaLista = std::any_of (lista.begin(), lista.end(), [&] (const juce::File& f) { return f == ir; });
    arvore.enche (menu, 100, [&] (int k) { return lista[(size_t) k].getFileNameWithoutExtension(); },
                  [&] (int k) { return cabOn && lista[(size_t) k] == ir; });
    if (ir != juce::File() && ! irNaLista)
        menu.addItem (5, ir.getFileNameWithoutExtension() + u ("   (noutra pasta)"), true, cabOn);
    if (lista.empty())
        menu.addItem (6, u ("Ainda não há IR: importa ficheiros .wav ou arrasta-os para a janela"), false, false);
    menu.addSeparator();
    menu.addItem (10, u ("Importar IR de cabine..."));
    menu.addItem (11, u ("Abrir a pasta das IR"));

    resultado.menu = menu;
    resultado.escolhe = [this, lista, active] (int escolha)
    {
        auto& p = proc;
        if (escolha == 1)
            setParam ("cab", 0.0f);
        else if (escolha == 2)
        {
            p.clearImpulseResponse (active);
            setParam ("cab", 1.0f);
        }
        else if (escolha == 5)
            setParam ("cab", 1.0f);
        else if (escolha >= 100 && escolha - 100 < (int) lista.size())
        {
            const auto& f = lista[(size_t) (escolha - 100)];
            if (p.loadImpulseResponse (active, f))
                setParam ("cab", 1.0f);
            else
                showErrors (juce::StringArray (f.getFileName() + u (": não deu para ler a IR")));
        }
        else if (escolha == 10)
        {
            chooseIrFiles (active);
            return;
        }
        else if (escolha == 11)
        {
            irFolder.createDirectory();
            irFolder.startAsProcess();
        }
        updateAmpAndCab();
    };
    return resultado;
}

void StageView::chooseNamFiles (int amp)
{
    chooser = std::make_unique<juce::FileChooser> (u ("Importar modelos NAM (podes escolher vários)"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.nam");
    juce::Component::SafePointer<StageView> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe, amp] (const juce::FileChooser& fc)
                          {
                              juce::StringArray caminhos;
                              for (const auto& f : fc.getResults())
                                  caminhos.add (f.getFullPathName());
                              if (safe != nullptr && ! caminhos.isEmpty())
                                  safe->showErrors (safe->importFiles (caminhos, amp));
                          });
}

void StageView::chooseIrFiles (int amp)
{
    chooser = std::make_unique<juce::FileChooser> (u ("Importar IR de cabine (podes escolher várias)"),
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac");
    juce::Component::SafePointer<StageView> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe, amp] (const juce::FileChooser& fc)
                          {
                              juce::StringArray caminhos;
                              for (const auto& f : fc.getResults())
                                  caminhos.add (f.getFullPathName());
                              if (safe != nullptr && ! caminhos.isEmpty())
                                  safe->showErrors (safe->importFiles (caminhos, amp));
                          });
}

juce::StringArray StageView::importFiles (const juce::StringArray& paths, int amp)
{
    if (amp < 0 || amp > 2)
        amp = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());

    // Uma pasta conta com o que tiver dentro (também nas subpastas), até um limite: largar sem
    // querer uma pasta grande (Transferências, Documentos) não pode copiar centenas de ficheiros.
    constexpr int maximoPorPasta = 50;
    struct Entrada { juce::File ficheiro; bool dePasta; };
    std::vector<Entrada> ficheiros;
    juce::StringArray erros;
    for (const auto& caminho : paths)
    {
        const juce::File f (caminho);
        if (! f.isDirectory())
        {
            ficheiros.push_back ({ f, false });
            continue;
        }
        const auto dentro = f.findChildFiles (juce::File::findFiles, true, "*.nam;*.wav;*.aif;*.aiff;*.flac");
        if (dentro.size() > maximoPorPasta)
        {
            erros.add (f.getFileName() + ": " + u ("tem ") + juce::String (dentro.size())
                       + u (" ficheiros (mais de ") + juce::String (maximoPorPasta) + u ("); importa-os em grupos mais pequenos."));
            continue;
        }
        for (const auto& g : dentro)
            ficheiros.push_back ({ g, true });
    }

    juce::File primeiroNam, primeiraIr;
    for (const auto& [f, dePasta] : ficheiros)
    {
        juce::String erro;
        const bool nam = biblioteca::eModeloNam (f);
        const auto destino = biblioteca::importa (f, nam ? namFolder : irFolder, erro);
        if (destino == juce::File())
        {
            erros.add (f.getFileName() + ": " + erro);
            continue;
        }
        if (nam && primeiroNam == juce::File())
            primeiroNam = destino;
        // Uma IR que vem numa pasta (um pack de modelos) entra na biblioteca mas não troca a cabine.
        if (! nam && ! dePasta && primeiraIr == juce::File())
            primeiraIr = destino;
    }

    // O primeiro modelo e a primeira IR (escolhida à mão) ficam no canal.
    if (primeiroNam != juce::File())
    {
        juce::String erro;
        if (! proc.loadNamModel (amp, primeiroNam, erro))
            erros.add (primeiroNam.getFileName() + ": " + erro);
    }
    if (primeiraIr != juce::File())
    {
        if (proc.loadImpulseResponse (amp, primeiraIr))
            setParam ("cab", 1.0f);
        else
            erros.add (primeiraIr.getFileName() + u (": não deu para ler a IR"));
    }
    updateAmpAndCab();
    return erros;
}

void StageView::showErrors (const juce::StringArray& errors)
{
    if (errors.isEmpty())
        return;
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                            errors.size() == 1 ? u ("Não deu para importar") : u ("Alguns ficheiros não entraram"),
                                            errors.joinIntoString ("\n"), "OK", this);
}

int StageView::ampAt (juce::Point<int> p) const
{
    // Em cima do amp: o canal escolhido no seletor.
    if (combo->isVisible() && combo->getBounds().contains (p))
        return juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    return -1;
}

bool StageView::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (concert || editing)
        return false;
    for (const auto& caminho : files)
    {
        const juce::File f (caminho);
        if (f.isDirectory() || biblioteca::eModeloNam (f) || biblioteca::eIr (f))
            return true;
    }
    return false;
}

void StageView::fileDragEnter (const juce::StringArray&, int x, int y)
{
    fileDragging = true;
    dragAmp = ampAt ({ x, y });
    repaint();
}

void StageView::fileDragMove (const juce::StringArray&, int x, int y)
{
    const int a = ampAt ({ x, y });
    if (a != dragAmp)
    {
        dragAmp = a;
        repaint();
    }
}

void StageView::fileDragExit (const juce::StringArray&)
{
    fileDragging = false;
    dragAmp = -1;
    repaint();
}

void StageView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const int a = ampAt ({ x, y });
    fileDragging = false;
    dragAmp = -1;
    repaint();
    showErrors (importFiles (files, a));
}

void StageView::paintOverChildren (juce::Graphics& g)
{
    if (! fileDragging)
        return;

    // A arrastar ficheiros: a janela escurece, o canal debaixo do rato fica marcado e uma caixa
    // diz para onde vai cada coisa.
    g.fillAll (juce::Colours::black.withAlpha (0.5f));
    if (dragAmp >= 0)
    {
        g.setColour (warn);
        g.drawRoundedRectangle (combo->getBounds().toFloat().reduced (1.0f), 12.0f, 4.0f);
    }
    auto caixa = getLocalBounds().toFloat().withSizeKeepingCentre (juce::jmin (680.0f, (float) getWidth() - 40.0f), 110.0f);
    g.setColour (surface2);
    g.fillRoundedRectangle (caixa, 12.0f);
    g.setColour (warn);
    g.drawRoundedRectangle (caixa, 12.0f, 2.0f);
    g.setColour (fg);
    drawFitted (g, "LARGA PARA IMPORTAR", caixa.removeFromTop (60.0f).reduced (16.0f, 8.0f), 44.0f);
    const int active = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    const juce::String destino (canalNome[active]);
    g.setColour (muted);
    g.setFont (mono (13.0f));
    g.drawFittedText (upper (u ("o modelo NAM e a IR ficam no ") + destino + u (" (o canal escolhido)")),
                      caixa.reduced (16.0f, 4.0f).toNearestInt(), juce::Justification::centred, 2);
}

// --- Modo Editar ---

// Fica por cima dos mosaicos no modo Editar: desenha os puxadores e trata do rato. Os mosaicos
// por baixo não recebem cliques (não ligam pedais nem mudam de canal enquanto se edita).
class LayoutEditor : public juce::Component
{
public:
    explicit LayoutEditor (StageView& v) : view (v) {}

    void paint (juce::Graphics& g) override
    {
        const auto origem = getPosition();
        for (const auto& linha : view.geometry)
        {
            for (const auto& [mosaico, area] : linha.tiles)
            {
                const auto r = (area - origem).toFloat();
                const bool aMover = acao == Acao::mover && arrastou && mosaico == id;
                // A arrastar, as outras zonas ficam mais escuras: o mosaico não pode ir para lá.
                const bool outraZona = acao == Acao::mover && arrastou && disposicao::zonaDe (mosaico) != disposicao::zonaDe (id);
                g.setColour (juce::Colours::black.withAlpha (aMover || outraZona ? 0.62f : 0.25f));
                g.fillRoundedRectangle (r.reduced (1.0f), 12.0f);
                juce::Path contorno, tracejado;
                contorno.addRoundedRectangle (r.reduced (1.5f), 12.0f);
                const float tracos[] = { 6.0f, 5.0f };
                juce::PathStrokeType (2.0f).createDashedStroke (tracejado, contorno, tracos, 2);
                g.setColour (warn.withAlpha (0.85f));
                g.fillPath (tracejado);

                // Esconder: ×
                const auto x = (botaoFechar (area) - origem).toFloat();
                g.setColour (surface2);
                g.fillEllipse (x);
                g.setColour (fg);
                g.drawEllipse (x, 1.5f);
                const auto c = x.getCentre();
                g.drawLine (c.x - 5.0f, c.y - 5.0f, c.x + 5.0f, c.y + 5.0f, 2.0f);
                g.drawLine (c.x - 5.0f, c.y + 5.0f, c.x + 5.0f, c.y - 5.0f, 2.0f);

                // Cor: a escolhida, ou as quatro cores de sempre se não houver. Num mosaico pequeno
                // de mais não cabe ao lado do ×.
                if (cabeCor (area))
                {
                    const auto bc = (botaoCor (area) - origem).toFloat();
                    const auto* m = view.layout.procura (mosaico);
                    const auto cor = m != nullptr ? disposicao::corDe (m->cor) : juce::Colours::transparentBlack;
                    g.setColour (surface2);
                    g.fillEllipse (bc);
                    if (cor.isTransparent())
                    {
                        const juce::Colour quatro[] = { clean, crunch, lead, colours::on };
                        for (int q = 0; q < 4; ++q)
                        {
                            juce::Path fatia;
                            fatia.addPieSegment (bc.reduced (4.0f), juce::MathConstants<float>::halfPi * (float) q,
                                                 juce::MathConstants<float>::halfPi * (float) (q + 1), 0.0f);
                            g.setColour (quatro[q]);
                            g.fillPath (fatia);
                        }
                    }
                    else
                    {
                        g.setColour (cor);
                        g.fillEllipse (bc.reduced (4.0f));
                    }
                    g.setColour (fg);
                    g.drawEllipse (bc, 1.5f);
                }

                // Largura: puxador na borda direita.
                if (linha.tiles.size() > 1)
                {
                    g.setColour (warn);
                    g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, juce::jmin (40.0f, r.getHeight() * 0.4f))
                                                .withCentre ({ r.getRight() - 1.0f, r.getCentreY() }), 2.5f);
                }
            }
            // Altura: puxador na borda de baixo da fila.
            if (view.geometry.size() > 1)
            {
                const auto a = (linha.area - origem).toFloat();
                g.setColour (warn);
                g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (56.0f, a.getWidth() * 0.3f), 5.0f)
                                            .withCentre ({ a.getCentreX(), a.getBottom() + 1.0f }), 2.5f);
            }
        }

        // A faixa para uma fila nova.
        if (! view.newRowArea.isEmpty())
        {
            const auto r = (view.newRowArea - origem).toFloat();
            const bool alvo = acao == Acao::mover && arrastou && destinoFila == (int) view.layout.filas.size();
            g.setColour (alvo ? warn.withAlpha (0.25f) : surface.withAlpha (0.7f));
            g.fillRoundedRectangle (r, 10.0f);
            g.setColour (alvo ? warn : muted);
            g.drawRoundedRectangle (r.reduced (1.0f), 10.0f, 1.5f);
            g.setFont (mono (12.0f));
            const auto texto = acao == Acao::mover && arrastou
                                   ? juce::String::fromUTF8 ("Larga aqui para uma fila nova em ") + disposicao::nomeDaZona (disposicao::zonaDe (id))
                                   : juce::String::fromUTF8 ("Larga aqui um mosaico para uma fila nova na zona dele");
            g.drawText (upper (texto), r, juce::Justification::centred);
        }

        // A arrastar: onde vai ficar (uma barra entre os mosaicos) e o mosaico atrás do rato.
        if (acao == Acao::mover && arrastou)
        {
            if (destinoFila >= 0 && destinoFila < (int) view.geometry.size())
            {
                const auto& linha = view.geometry[(size_t) destinoFila];
                int xBarra = linha.area.getX();
                if (! linha.tiles.empty())
                {
                    if (destinoPosicao <= 0)
                        xBarra = linha.tiles.front().second.getX() - StageView::gap / 2;
                    else if (destinoPosicao >= (int) linha.tiles.size())
                        xBarra = linha.tiles.back().second.getRight() + StageView::gap / 2;
                    else
                        xBarra = linha.tiles[(size_t) destinoPosicao].second.getX() - StageView::gap / 2;
                }
                g.setColour (warn);
                g.fillRoundedRectangle ((float) (xBarra - origem.x) - 3.0f, (float) (linha.area.getY() - origem.y),
                                        6.0f, (float) linha.area.getHeight(), 3.0f);
            }
            const auto fantasma = tamanhoArrastado.withCentre (posicao - origem).toFloat();
            g.setColour (warn.withAlpha (0.2f));
            g.fillRoundedRectangle (fantasma, 12.0f);
            g.setColour (warn);
            g.drawRoundedRectangle (fantasma, 12.0f, 2.0f);
            g.setColour (fg);
            drawFitted (g, id, fantasma.reduced (12.0f), 44.0f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto alvo = acerta (e.getPosition() + getPosition());
        setMouseCursor (alvo.acao == Acao::largura ? juce::MouseCursor::LeftRightResizeCursor
                        : alvo.acao == Acao::altura ? juce::MouseCursor::UpDownResizeCursor
                        : alvo.acao == Acao::mover ? juce::MouseCursor::DraggingHandCursor
                        : alvo.acao != Acao::nada ? juce::MouseCursor::PointingHandCursor
                                                  : juce::MouseCursor::NormalCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // O clique direito não faz nada no modo Editar (fora dele é o do MIDI learn: por hábito,
        // não pode esconder nem arrastar mosaicos).
        if (e.mods.isPopupMenu())
        {
            acao = Acao::nada;
            return;
        }
        posicao = e.getPosition() + getPosition();
        const auto alvo = acerta (posicao);
        acao = alvo.acao;
        id = alvo.id;
        arrastou = false;
        destinoFila = -1;
        if (acao == Acao::esconder)
        {
            acao = Acao::nada;
            view.hideTile (id);
            return;
        }
        if (acao == Acao::cor)
        {
            acao = Acao::nada;
            view.showColourMenu (id, this);
            return;
        }

        // Para alargar e para mudar a altura: o tamanho no início e quanto pesam os outros.
        fila = alvo.fila;
        tamanhoArrastado = alvo.area;
        if (acao == Acao::largura)
        {
            const auto& f = view.layout.filas[(size_t) fila];
            outros = 0.0f;
            for (const auto& m : f.mosaicos)
                if (m.id != id)
                    outros += m.largura;
            inicial = (float) alvo.area.getWidth();
            // O espaço que os mosaicos repartem: a soma das larguras deles (numa fila de pedais, a
            // fila tem também as margens dos cabos, a origem e o "+ PEDAL").
            util = 0.0f;
            for (const auto& [mosaico, area] : view.geometry[(size_t) fila].tiles)
                util += (float) area.getWidth();
        }
        else if (acao == Acao::altura)
        {
            outros = 0.0f;
            for (size_t k = 0; k < view.layout.filas.size(); ++k)
                if ((int) k != fila)
                    outros += view.layout.filas[k].altura;
            inicial = (float) view.geometry[(size_t) fila].area.getHeight();
            float total = 0.0f;
            for (const auto& linha : view.geometry)
                total += (float) linha.area.getHeight();
            util = total;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        posicao = e.getPosition() + getPosition();
        if (acao == Acao::mover)
        {
            arrastou = arrastou || e.getDistanceFromDragStart() > 6;
            if (arrastou)
                calculaDestino();
            repaint();
            return;
        }
        if (acao != Acao::largura && acao != Acao::altura)
            return;

        // O novo peso que dá ao mosaico (ou à fila) o tamanho que o rato pede, com os outros iguais.
        const float delta = (float) (acao == Acao::largura ? e.getDistanceFromDragStartX() : e.getDistanceFromDragStartY());
        const float fracao = juce::jlimit (0.04f, 0.9f, (inicial + delta) / juce::jmax (1.0f, util));
        const float peso = outros * fracao / (1.0f - fracao);
        if (acao == Acao::largura)
        {
            if (auto* m = view.layout.procura (id))
                m->largura = juce::jlimit (disposicao::larguraMinima, disposicao::larguraMaxima, peso);
        }
        else if (fila >= 0 && fila < (int) view.layout.filas.size())
            view.layout.filas[(size_t) fila].altura = juce::jlimit (disposicao::alturaMinima, disposicao::alturaMaxima, peso);
        view.applyLayout (false);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        const auto feito = acao;
        acao = Acao::nada;
        if (feito == Acao::mover && arrastou && destinoFila >= 0)
            view.moveTile (id, destinoFila, destinoPosicao);
        else if (feito == Acao::largura || feito == Acao::altura)
            view.applyLayout (true);   // grava só no fim do arrasto
        arrastou = false;
        destinoFila = -1;
        repaint();
    }

private:
    enum class Acao { nada, mover, largura, altura, esconder, cor };
    struct Alvo { Acao acao = Acao::nada; juce::String id; int fila = -1; juce::Rectangle<int> area; };

    // As zonas de cada mosaico e de cada fila (nas coordenadas do Palco).
    static juce::Rectangle<int> botaoFechar (juce::Rectangle<int> t) { return { t.getRight() - 36, t.getY() + 8, 28, 28 }; }
    static juce::Rectangle<int> botaoCor (juce::Rectangle<int> t)    { return { t.getRight() - 70, t.getY() + 8, 28, 28 }; }
    static bool cabeCor (juce::Rectangle<int> t) { return t.getWidth() >= 110 && t.getHeight() >= 60; }
    static juce::Rectangle<int> pegaLargura (juce::Rectangle<int> t)
    {
        return { t.getRight() - 9, t.getY() + 42, 9 + StageView::gap / 2 + 1, juce::jmax (12, t.getHeight() - 64) };
    }
    static juce::Rectangle<int> pegaAltura (juce::Rectangle<int> fila)
    {
        return { fila.getX(), fila.getBottom() - 7, fila.getWidth(), 7 + StageView::gap / 2 + 1 };
    }

    Alvo acerta (juce::Point<int> p) const
    {
        const auto& geo = view.geometry;
        for (size_t f = 0; f < geo.size(); ++f)
            for (const auto& [mosaico, area] : geo[f].tiles)
            {
                if (botaoFechar (area).contains (p))
                    return { Acao::esconder, mosaico, (int) f, area };
                if (cabeCor (area) && botaoCor (area).contains (p))
                    return { Acao::cor, mosaico, (int) f, area };
            }
        for (size_t f = 0; f < geo.size(); ++f)
            if (geo[f].tiles.size() > 1)
                for (const auto& [mosaico, area] : geo[f].tiles)
                    if (pegaLargura (area).contains (p))
                        return { Acao::largura, mosaico, (int) f, area };
        if (geo.size() > 1)
            for (size_t f = 0; f < geo.size(); ++f)
                if (pegaAltura (geo[f].area).contains (p))
                    return { Acao::altura, {}, (int) f, geo[f].area };
        for (size_t f = 0; f < geo.size(); ++f)
            for (const auto& [mosaico, area] : geo[f].tiles)
                if (area.contains (p))
                    return { Acao::mover, mosaico, (int) f, area };
        return {};
    }

    void calculaDestino()
    {
        // Só nas filas da zona do mosaico. Numa fila: antes do primeiro mosaico cujo centro fica
        // à direita do rato. Na faixa de baixo: uma fila nova da zona. Por cima de outra zona:
        // em lado nenhum (largar não muda nada).
        destinoFila = -1;
        destinoPosicao = 0;
        if (! view.newRowArea.isEmpty() && posicao.y >= view.newRowArea.getY() - StageView::gap / 2)
        {
            destinoFila = (int) view.layout.filas.size();
            return;
        }
        const auto zona = disposicao::zonaDe (id);
        for (size_t f = 0; f < view.geometry.size() && f < view.layout.filas.size(); ++f)
        {
            if (view.layout.filas[f].zona != zona)
                continue;
            const auto& linha = view.geometry[f];
            // A fila e metade do espaço à volta dela (o título da zona conta como espaço).
            const auto zonaDaFila = linha.area.expanded (0, StageView::gap / 2).withTop (linha.area.getY() - StageView::zoneTitleHeight - StageView::gap / 2);
            if (zonaDaFila.contains (posicao) || (posicao.y >= zonaDaFila.getY() && posicao.y < zonaDaFila.getBottom()))
            {
                destinoFila = (int) f;
                for (const auto& t : linha.tiles)
                    if (t.second.getCentreX() < posicao.x)
                        ++destinoPosicao;
                return;
            }
        }
    }

    StageView& view;
    Acao acao = Acao::nada;
    juce::String id;
    int fila = -1, destinoFila = -1, destinoPosicao = 0;
    float inicial = 0.0f, outros = 0.0f, util = 1.0f;
    juce::Point<int> posicao;
    juce::Rectangle<int> tamanhoArrastado;
    bool arrastou = false;
};

Tile* StageView::tileFor (const juce::String& id) const
{
    static const juce::StringArray pedais { "COMPRESSOR", "OCTAVER", "FUZZ", "BOOST", "DELAY", "REVERB", "CHORUS",
                                            "SINTETIZADOR", "ARPEJO", "LOOPER", "GATE" };   // a ordem de addPedal
    auto* self = const_cast<StageView*> (this);
    if (id == "AMP")
        return self->combo.get();
    if (const int p = pedais.indexOf (id); p >= 0 && p < (int) pedals.size())
        return self->pedals[(size_t) p].get();
    if (id == "TAP")      return &self->tap;
    if (id == "AFINADOR") return &self->tunerTile;
    if (id == "OUTPUT")   return self->output.get();
    if (id == "EQ")       return self->eq.get();
    return nullptr;
}

void StageView::garanteTema()
{
    if (colours::temaAtual != appliedTheme)
        aplicaTema (appliedTheme);
}

void StageView::applyLayout (bool save)
{
    layout.arruma();
    if (layout.tema != appliedTheme)
    {
        aplicaTema (layout.tema);
        appliedTheme = layout.tema;
        menuLook.setColour (juce::PopupMenu::backgroundColourId, surface);
        menuLook.setColour (juce::PopupMenu::textColourId, fg);
        menuLook.setColour (juce::PopupMenu::headerTextColourId, muted);
        menuLook.setColour (juce::PopupMenu::highlightedBackgroundColourId, surface.overlaidWith (fg.withAlpha (0.16f)));
        menuLook.setColour (juce::PopupMenu::highlightedTextColourId, fg);
        // O logótipo é creme: num tema claro passa à cor do texto.
        logo = logotipo::cria();
        if (logo != nullptr && temaClaro())
            logo->replaceColour (juce::Colour (0xffece8e0), colours::fg);
        logoImage = {};
    }
    for (const auto& id : disposicao::Disposicao::ids())
        if (auto* t = tileFor (id))
        {
            t->setVisible (layout.visivel (id));
            const auto* m = layout.procura (id);
            const auto cor = m != nullptr ? disposicao::corDe (m->cor) : juce::Colours::transparentBlack;
            if (cor != t->accent)
            {
                t->accent = cor;
                t->repaint();
            }
        }
    hiddenButton.setButtonText ("Escondidos (" + juce::String (layout.escondidos.size()) + ")");
    for (const auto& t : disposicao::temas())
        if (layout.tema == t.id)
            themeButton.setButtonText ("Tema: " + juce::String::fromUTF8 (t.nome));
    resized();
    repaint();
    if (save)
        layout.grava (layoutFile);
}

void StageView::setEditMode (bool on)
{
    if (on == editing || (on && concert))
        return;
    editing = on;
    closePanel();
    if (on)
    {
        layoutEditor = std::make_unique<LayoutEditor> (*this);
        addAndMakeVisible (*layoutEditor);
    }
    else
        layoutEditor.reset();
    for (auto* b : { &presetsButton, &abButton, &undoButton, &recordButton, &previousButton, &setlistButton, &nextButton, &concertButton })
        b->setVisible (! on);
    for (auto* b : { &hiddenButton, &themeButton, &resetButton, &doneButton })
        b->setVisible (on);
    editButton.setVisible (! on);
    resized();
    repaint();
}

void StageView::setLayoutFile (const juce::File& f)
{
    layoutFile = f;
    layout = disposicao::Disposicao::le (f);
    applyLayout (false);
}

bool StageView::moveTile (const juce::String& id, int row, int position)
{
    if (! layout.move (id, row, position))
        return false;
    applyLayout (true);
    return true;
}

bool StageView::hideTile (const juce::String& id)
{
    if (! layout.esconde (id))
        return false;
    applyLayout (true);
    return true;
}

void StageView::setTileWidth (const juce::String& id, float width)
{
    if (auto* m = layout.procura (id))
    {
        m->largura = width;
        applyLayout (true);
    }
}

void StageView::setRowHeight (int row, float height)
{
    if (row >= 0 && row < (int) layout.filas.size())
    {
        layout.filas[(size_t) row].altura = height;
        applyLayout (true);
    }
}

void StageView::setTileColour (const juce::String& id, const juce::String& colourId)
{
    if (auto* m = layout.procura (id))
    {
        m->cor = colourId;
        applyLayout (true);
    }
}

void StageView::setTheme (const juce::String& theme)
{
    layout.tema = theme;
    applyLayout (true);
}

void StageView::resetLayout()
{
    layout = disposicao::Disposicao::porOmissao();
    applyLayout (true);
}

juce::Rectangle<int> StageView::getTileBounds (const juce::String& id) const
{
    for (const auto& linha : geometry)
        for (const auto& [mosaico, area] : linha.tiles)
            if (mosaico == id)
                return area;
    return {};
}

// --- Filas de pedais e cabos ---

namespace
{
    // O parâmetro que liga cada pedal das filas.
    const char* paramDoPedal (const juce::String& id)
    {
        static const std::pair<const char*, const char*> lista[] = {
            { "COMPRESSOR", "comp_on" }, { "OCTAVER", "oct_on" }, { "FUZZ", "fuzz_on" }, { "BOOST", "boost_on" },
            { "EQ", "geq_on" }, { "CHORUS", "chorus_on" }, { "DELAY", "delay_on" }, { "REVERB", "reverb_on" } };
        for (const auto& [mosaico, param] : lista)
            if (id == mosaico)
                return param;
        return nullptr;
    }

    // Os pedais de uma zona pela ordem de sempre (a de disposicao::zonas()).
    juce::StringArray pedaisDaZona (const juce::String& zona)
    {
        juce::StringArray lista;
        for (const auto& z : disposicao::zonas())
            if (zona == z.id)
                for (auto* m : z.mosaicos)
                    lista.add (m);
        return lista;
    }
}

SmallButton* StageView::getRemovePedalButton (const juce::String& id)
{
    for (auto& [pedal, botao] : removePedalButtons)
        if (pedal == id)
            return botao.get();
    return nullptr;
}

void StageView::removePedal (const juce::String& id)
{
    // Tirar um pedal da fila também o desliga: fora da fila, não se ouve.
    if (auto* param = paramDoPedal (id))
        setParam (param, 0.0f);
    hideTile (id);
}

StageView::Menu StageView::addPedalMenu (int cadeia)
{
    Menu resultado;
    const juce::String zona (cadeia == 0 ? "frente" : "loop");
    const auto ordem = pedaisDaZona (zona);
    juce::StringArray faltam;
    for (const auto& id : ordem)
        if (layout.escondidos.contains (id))
            faltam.add (id);

    juce::PopupMenu menu;
    menu.addSectionHeader (cadeia == 0 ? u ("JUNTAR EM FRENTE (ANTES DO AMP)") : u ("JUNTAR NO LOOP (DEPOIS DO AMP)"));
    for (int k = 0; k < faltam.size(); ++k)
        menu.addItem (1 + k, faltam[k]);
    if (faltam.isEmpty())
        menu.addItem (1000, u ("Já estão todos"), false, false);
    resultado.menu = menu;
    resultado.escolhe = [this, zona, ordem, faltam] (int escolha)
    {
        if (escolha < 1 || escolha > faltam.size())
            return;
        // Entra na última fila da zona, no lugar que lhe cabe pela ordem de sempre.
        const auto id = faltam[escolha - 1];
        const int fila = layout.ultimaFila (zona);
        int posicao = 0;
        if (fila < (int) layout.filas.size())
            for (const auto& m : layout.filas[(size_t) fila].mosaicos)
                if (ordem.indexOf (m.id) < ordem.indexOf (id))
                    ++posicao;
        moveTile (id, fila, posicao);
    };
    return resultado;
}

void StageView::showAddPedalMenu (int cadeia)
{
    showMenu (addPedalMenu (cadeia), addPedalButtons[(size_t) juce::jlimit (0, 1, cadeia)].get());
}

void StageView::paintCables (juce::Graphics& g)
{
    // Os cabos, por baixo dos mosaicos (que se pintam por cima e só os deixam ver nos intervalos):
    //   guitarra -> pedais em frente -> INPUT do amp;
    //   SEND do amp -> desce pela esquerda -> pedais no loop -> sobe pela direita -> RETURN.
    // As voltas por cima dos pedais em frente fazem-se no intervalo entre o amp e essa zona.
    if (combo == nullptr || ! combo->isVisible() || cadeias[0].primeiraFila.isEmpty())
        return;
    const auto noPalco = [this] (AmpCombo::Ficha f) { return combo->getPosition().toFloat() + combo->jack (f); };
    const auto input = noPalco (AmpCombo::Ficha::input), send = noPalco (AmpCombo::Ficha::send), ret = noPalco (AmpCombo::Ficha::ret);
    const float baixoDoAmp = (float) combo->getBottom(), topoDosPedais = (float) cadeias[0].primeiraFila.getY();
    const auto intervalo = [&] (float f) { return baixoDoAmp + (topoDosPedais - baixoDoAmp) * f; };
    const auto r = gridArea.toFloat();

    std::vector<juce::Path> cabos;
    {
        // Da guitarra até ao fim da primeira fila em frente, sobe pela direita e vai ao INPUT.
        const auto& frente = cadeias[0];
        const float yFila = (float) frente.primeiraFila.getCentreY(), xFim = r.getRight() - (float) caboMargem + 7.0f;
        juce::Path p;
        p.startNewSubPath ((float) frente.fonte.getRight(), yFila);
        p.lineTo (xFim, yFila);
        p.lineTo (xFim, intervalo (0.72f));
        p.lineTo (input.x, intervalo (0.72f));
        p.lineTo (input.x, baixoDoAmp);
        cabos.push_back (p);
    }
    if (! cadeias[1].primeiraFila.isEmpty())
    {
        const float yLoop = (float) cadeias[1].primeiraFila.getCentreY();
        const float xEsquerda = r.getX() + 7.0f, xDireita = r.getRight() - 7.0f;
        juce::Path p;
        p.startNewSubPath (send.x, baixoDoAmp);
        p.lineTo (send.x, intervalo (0.35f));
        p.lineTo (xEsquerda, intervalo (0.35f));
        p.lineTo (xEsquerda, yLoop);
        p.lineTo (xDireita, yLoop);
        p.lineTo (xDireita, intervalo (0.15f));
        p.lineTo (ret.x, intervalo (0.15f));
        p.lineTo (ret.x, baixoDoAmp);
        cabos.push_back (p);
    }
    for (const auto& p : cabos)
    {
        const juce::PathStrokeType contorno (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colour (0xff04060a));
        g.strokePath (p, contorno);
        g.setColour (juce::Colour (0xff8f9aab));
        g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // A origem de cada fila e, numa fila sem pedais, o aviso (por cima do cabo).
    for (int c = 0; c < 2; ++c)
    {
        const auto& cadeia = cadeias[(size_t) c];
        if (! cadeia.fonte.isEmpty())
        {
            const auto caixa = cadeia.fonte.toFloat();
            g.setColour (bg);
            g.fillRoundedRectangle (caixa, 5.0f);
            g.setColour (line.brighter (0.2f));
            g.drawRoundedRectangle (caixa.reduced (0.5f), 5.0f, 1.0f);
            g.setColour (fg.withAlpha (0.85f));
            g.setFont (mono (11.0f));
            g.drawText (c == 0 ? "GUITARRA" : "DO SEND", caixa, juce::Justification::centred, false);
        }
        if (! cadeia.vazio.isEmpty())
        {
            const juce::String aviso = c == 0 ? u ("Sem pedais: a guitarra vai direta ao amp") : u ("Loop vazio: o amp vai direto à cabine");
            const auto letra = mono (12.0f);
            const auto caixa = cadeia.vazio.toFloat().withSizeKeepingCentre (juce::GlyphArrangement::getStringWidth (letra, aviso) + 20.0f, 24.0f);
            g.setColour (bg);
            g.fillRoundedRectangle (caixa, 5.0f);
            g.setColour (muted);
            g.setFont (letra);
            g.drawText (aviso, caixa, juce::Justification::centred, false);
        }
    }
}

StageView::Menu StageView::hiddenMenu()
{
    Menu resultado;
    juce::PopupMenu menu;
    const auto escondidos = layout.escondidos;
    if (escondidos.isEmpty())
        menu.addItem (1, u ("Não há mosaicos escondidos"), false, false);
    else
    {
        menu.addSectionHeader (u ("MOSTRAR (VAI PARA A ÚLTIMA FILA)"));
        for (int i = 0; i < escondidos.size(); ++i)
            menu.addItem (100 + i, escondidos[i]);
        menu.addSeparator();
        menu.addItem (2, "Mostrar todos");
    }
    resultado.menu = menu;
    resultado.escolhe = [this, escondidos] (int escolha)
    {
        // Cada um volta para o fim da última fila da sua zona (ou para uma fila nova dela).
        auto mostra = [this] (const juce::String& id) { moveTile (id, layout.ultimaFila (disposicao::zonaDe (id)), 1000); };
        if (escolha == 2)
            for (const auto& id : escondidos)
                mostra (id);
        else if (escolha >= 100 && escolha - 100 < escondidos.size())
            mostra (escondidos[escolha - 100]);
    };
    return resultado;
}

StageView::Menu StageView::themeMenu()
{
    Menu resultado;
    juce::PopupMenu menu;
    const auto& lista = disposicao::temas();
    for (size_t k = 0; k < lista.size(); ++k)
        menu.addItem (1 + (int) k, juce::String::fromUTF8 (lista[k].nome), true, layout.tema == lista[k].id);
    resultado.menu = menu;
    resultado.escolhe = [this] (int escolha)
    {
        const auto& temas = disposicao::temas();
        if (escolha >= 1 && escolha <= (int) temas.size())
            setTheme (temas[(size_t) (escolha - 1)].id);
    };
    return resultado;
}

StageView::Menu StageView::colourMenu (const juce::String& id)
{
    Menu resultado;
    const auto* m = layout.procura (id);
    const auto atual = m != nullptr ? m->cor : juce::String();
    juce::PopupMenu menu;
    menu.addSectionHeader ("COR DE " + upper (id));
    menu.addItem (1, u ("A de sempre"), true, atual.isEmpty());
    const auto& cores = disposicao::paleta();
    for (size_t k = 0; k < cores.size(); ++k)
        menu.addColouredItem (100 + (int) k, juce::String::fromUTF8 (cores[k].nome), juce::Colour (cores[k].argb), true, atual == cores[k].id);
    resultado.menu = menu;
    resultado.escolhe = [this, id] (int escolha)
    {
        const auto& paleta = disposicao::paleta();
        if (escolha == 1)
            setTileColour (id, {});
        else if (escolha >= 100 && escolha - 100 < (int) paleta.size())
            setTileColour (id, paleta[(size_t) (escolha - 100)].id);
    };
    return resultado;
}
StageView::~StageView()
{
    // Uma lista aberta usa as cores de menuLook, que vai deixar de existir.
    juce::PopupMenu::dismissAllActiveMenus();
}

void StageView::showMenu (Menu m, juce::Component* target)
{
    // As listas com as cores do tema desta janela (as do JUCE são sempre escuras; ver applyLayout).
    m.menu.setLookAndFeel (&menuLook);
    // A escolha corre depois de o menu fechar: só se a janela ainda existir.
    juce::Component::SafePointer<StageView> safe (this);
    const auto opcoes = target != nullptr ? juce::PopupMenu::Options().withTargetComponent (target)
                                          : juce::PopupMenu::Options().withMousePosition();
    m.menu.showMenuAsync (opcoes, [safe, escolhe = std::move (m.escolhe)] (int escolha)
    {
        if (safe != nullptr && escolha != 0 && escolhe != nullptr)
            escolhe (escolha);
    });
}

void StageView::showAmpMenu (int amp)
{
    if (! concert && amp >= 0 && amp <= 2)
        showMenu (ampMenu (amp), &combo->modelChip);
}

void StageView::showCabMenu()
{
    if (! concert)
        showMenu (cabMenu(), &combo->irChip);
}

void StageView::showHiddenMenu()
{
    showMenu (hiddenMenu(), &hiddenButton);
}

void StageView::showThemeMenu()
{
    showMenu (themeMenu(), &themeButton);
}

void StageView::showColourMenu (const juce::String& id, juce::Component*)
{
    showMenu (colourMenu (id), nullptr);
}
}
