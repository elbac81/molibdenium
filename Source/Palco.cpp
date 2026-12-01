#include "Palco.h"
#include "PastaUtilizador.h"
#include "Logotipo.h"
#include "Lingua.h"
#include "Ajuda.h"

namespace stage
{
using namespace colours;
using lingua::T;

namespace
{
    // Os números com vírgula em português e com ponto em inglês ("1,5 Hz", "1.5 Hz").
    juce::String decimal (double valor, int casas)
    {
        const juce::String texto (valor, casas);
        return lingua::atual() == lingua::Lingua::pt ? texto.replaceCharacter ('.', ',') : texto;
    }
}

juce::Font display (float height)
{
   #if JUCE_LINUX
    // Linux (só para compilar e correr os testes): não há Impact. Para capturas parecidas com as
    // do Windows, TONEDRAW_LETRAS="Titulos|Mono" escolhe outras letras instaladas (por exemplo
    // "Anton|JetBrains Mono").
    static const auto escolhida = juce::SystemStats::getEnvironmentVariable ("TONEDRAW_LETRAS", {}).upToFirstOccurrenceOf ("|", false, false).trim();
    if (escolhida.isNotEmpty())
        return juce::Font (juce::FontOptions (escolhida, height, juce::Font::plain));
    return juce::Font (juce::FontOptions ("DejaVu Sans", height, juce::Font::bold));
   #else
    return juce::Font (juce::FontOptions ("Impact", height, juce::Font::plain));
   #endif
}

juce::Font mono (float height)
{
   #if JUCE_MAC
    return juce::Font (juce::FontOptions ("Menlo", height, juce::Font::bold));
   #elif JUCE_LINUX
    static const auto escolhida = juce::SystemStats::getEnvironmentVariable ("TONEDRAW_LETRAS", {}).fromFirstOccurrenceOf ("|", false, false).trim();
    if (escolhida.isNotEmpty())
        return juce::Font (juce::FontOptions (escolhida, height, juce::Font::bold));
    return juce::Font (juce::FontOptions ("DejaVu Sans Mono", height, juce::Font::bold));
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
// v0.33 (pedido do utilizador: «quero escolher enquanto toco»): cada tema tem as cores de dentro
// dos cartões e dos painéis (bg, surface, fg...) e as do ambiente: o fundo da janela, o fundo das
// zonas, o texto escrito por cima deles, a sombra e o brilho dos cartões, e alguns enfeites (a
// textura do fundo, o tolex do amp, as zonas afundadas, um pedal de cada cor). Os nomes estão em
// disposicao::temas(), pela mesma ordem.

namespace tema
{
namespace
{
    constexpr juce::uint32 transparente = 0x00000000;

    Paleta faz (const char* id, std::array<juce::uint32, 8> c, std::array<juce::uint32, 5> a,
                float sombra = 0.0f, float brilho = 0.0f, float tinta = 0.0f)
    {
        Paleta p;
        p.id = id;
        p.bg = c[0]; p.surface = c[1]; p.surface2 = c[2]; p.line = c[3];
        p.fg = c[4]; p.muted = c[5]; p.meter = c[6]; p.ledOff = c[7];
        p.fundo = a[0]; p.zona = a[1]; p.zonaLinha = a[2]; p.texFundo = a[3]; p.mutFundo = a[4];
        p.sombra = sombra; p.brilho = brilho; p.tinta = tinta;
        return p;
    }

    std::vector<Paleta> criaTodas()
    {
        std::vector<Paleta> v;
        // Os três de sempre (o fundo da janela é o bg; as zonas sem fundo).
        v.push_back (faz ("escuro", { 0xff090b0e, 0xff12161b, 0xff1a2027, 0xff28313a, 0xffece8e0, 0xff9d988e, 0xffdcd7cc, 0xff3f1518 },
                          { 0xff090b0e, transparente, transparente, 0xffece8e0, 0xff9d988e }));
        v.push_back (faz ("claro", { 0xffe4e9ef, 0xfffbfcfd, 0xffdde3ea, 0xffbcc6d1, 0xff121820, 0xff56626f, 0xff27313c, 0xffe5c4c8 },
                          { 0xffe4e9ef, transparente, transparente, 0xff121820, 0xff56626f }));
        v.push_back (faz ("contraste", { 0xff000000, 0xff0b0b0b, 0xff222222, 0xff9a9a9a, 0xffffffff, 0xffdedede, 0xffffffff, 0xff551119 },
                          { 0xff000000, transparente, 0xffffd23f, 0xffffffff, 0xffdedede }));
        // Escuro quente: fundo quase preto, zonas um pouco mais claras, cartões cinzento-quente.
        v.push_back (faz ("quente", { 0xff0d0e10, 0xff3a3631, 0xff2c2925, 0xff5f574d, 0xfff5f1ea, 0xffd0c8bb, 0xffe8e2d6, 0xff4a1b1e },
                          { 0xff050607, 0xff121315, 0xff1d1f22, 0xffece8e0, 0xffa49e93 }, 0.6f, 0.07f));
        // Bege, como o site: fundo claro, zonas um tom acima e cartões escuros.
        v.push_back (faz ("bege", { 0xff0e0f12, 0xff202227, 0xff2a2d33, 0xff3b3f46, 0xfff2eee6, 0xffbab4a9, 0xffe3ded3, 0xff45181b },
                          { 0xffe6ddcb, 0xfff3eee4, 0xffd3c7b0, 0xff1c1a16, 0xff5b5447 }, 0.28f));
        // Azul-noite: cartões em grafite com contorno claro e brilho; zonas com a tinta do cabo.
        v.push_back (faz ("noite", { 0xff070b13, 0xff22272f, 0xff2b313a, 0xff5a6472, 0xffeef2f7, 0xffaab3bf, 0xffdfe6ee, 0xff3f1518 },
                          { 0xff0a1120, 0xff0f1a2e, 0xff1d2b45, 0xffe6ecf4, 0xff94a3b8 }, 0.55f, 0.1f, 0.07f));
        // Pedaleira a sério: velcro no fundo, cada pedal com a sua cor, o amp em tolex.
        {
            auto p = faz ("pedaleira", { 0xff0c0d0f, 0xff26282c, 0xff30333a, 0xff474b53, 0xfff0ebe0, 0xffbbb4a7, 0xffe8e2d6, 0xff3c1416 },
                          { 0xff151617, 0xff1d1e20, 0xff2c2d30, 0xffece7dc, 0xffa8a297 }, 0.65f, 0.06f);
            p.textura = Textura::velcro;
            p.tolex = true;
            p.pedaisComCor = true;
            v.push_back (p);
        }
        // Estúdio claro: fundo cinzento-claro, zonas e cartões brancos com sombra suave e cantos grandes.
        {
            auto p = faz ("estudio", { 0xffeef0f3, 0xffffffff, 0xfff1f3f6, 0xffdde1e7, 0xff14181f, 0xff58606d, 0xff2a313b, 0xffefcfd3 },
                          { 0xffdcdee3, 0xfff9fafb, 0xffffffff, 0xff15181d, 0xff555c68 }, 0.24f);
            p.raio = 18.0f;
            v.push_back (p);
        }
        // Rack: fundo grafite médio, zonas afundadas (mais escuras, sombra por dentro) e cartões quase
        // pretos com um contorno fino e luminoso.
        {
            auto p = faz ("rack", { 0xff050607, 0xff0e0f11, 0xff181a1e, 0xff3a4048, 0xffeef1f4, 0xffa9b2bc, 0xffdde3ea, 0xff3a1215 },
                          { 0xff31353b, 0xff1c1f23, 0xff14161a, 0xfff2f4f6, 0xffc5cbd2 }, 0.0f, 0.0f);
            p.contorno = 0xff6f93b8;
            p.zonasFundas = true;
            v.push_back (p);
        }
        // Creme e madeira: fundo castanho escuro (veios), cartões creme como pedais vintage.
        {
            auto p = faz ("madeira", { 0xffdcceb2, 0xfff0e7d3, 0xffe3d7be, 0xffb7a584, 0xff2a1d12, 0xff6a5540, 0xff3a2a1c, 0xffa08f86 },
                          { 0xff23160e, 0xff33231a, 0xff4a3426, 0xfff1e6d3, 0xffcdb79c }, 0.55f);
            p.textura = Textura::madeira;
            v.push_back (p);
        }
        // Neon sóbrio: quase preto arroxeado, contornos ciano e zonas com um fio magenta.
        {
            auto p = faz ("neon", { 0xff08060d, 0xff17121f, 0xff221a2e, 0xff3b2d52, 0xfff4effc, 0xffb9acd3, 0xffe8e2f6, 0xff3b1033 },
                          { 0xff0b0811, 0xff120d1b, 0xff8a2f86, 0xfff4effc, 0xffb6a2d8 }, 0.5f, 0.04f);
            p.contorno = 0xff2fb8cf;
            v.push_back (p);
        }
        // Verde militar: oliva baço, o amp em tolex.
        {
            auto p = faz ("militar", { 0xff15170f, 0xff3a3f2c, 0xff444a34, 0xff5d6447, 0xfff1edda, 0xffcac5a9, 0xffe6e1c8, 0xff3e1b14 },
                          { 0xff1b1e14, 0xff24281b, 0xff353a28, 0xffede8d0, 0xffb5b094 }, 0.55f, 0.05f);
            p.tolex = true;
            v.push_back (p);
        }
        // Azul surf: o azul dos amplificadores antigos, em cartões; fundo azul-marinho.
        v.push_back (faz ("surf", { 0xff13283d, 0xff2d5a82, 0xff38668f, 0xff6290b8, 0xfff5f8fb, 0xffd6e3ee, 0xffe9f0f7, 0xff3d1a22 },
                          { 0xff0e1a28, 0xff152637, 0xff243f5a, 0xffeef3f8, 0xffa2b8cd }, 0.5f, 0.08f));
        // Ardósia nórdica: cinzentos-azulados calmos; os cartões mais escuros do que as zonas.
        v.push_back (faz ("ardosia", { 0xff232832, 0xff2e3440, 0xff3b4252, 0xff4f596d, 0xffeceff4, 0xffbac3d1, 0xffe5e9f0, 0xff4a2a30 },
                          { 0xff3b4252, 0xff454e61, 0xff56617a, 0xffeceff4, 0xffd0d6df }, 0.4f, 0.03f));
        // Laranja 70s: castanho, cartões cor de laranja queimado com texto escuro.
        v.push_back (faz ("setenta", { 0xfff1dcbd, 0xffd27434, 0xffc56a2c, 0xff8c4718, 0xff1c0e05, 0xff3b1f0c, 0xff2a160c, 0xff7a3410 },
                          { 0xff2a170d, 0xff3a2113, 0xff5c3518, 0xfff6e4ca, 0xffdcac7c }, 0.5f, 0.06f));
        return v;
    }
}

const std::vector<Paleta>& todas()
{
    static const std::vector<Paleta> lista = criaTodas();
    return lista;
}

const Paleta& de (const juce::String& id)
{
    for (const auto& p : todas())
        if (id == p.id)
            return p;
    return todas().front();
}

const Paleta& atual()
{
    return de (colours::temaAtual);
}

double contraste (juce::Colour a, juce::Colour b)
{
    // A razão de contraste da WCAG 2 (1 a 21), entre as luminâncias relativas das duas cores.
    auto lum = [] (juce::Colour c)
    {
        auto canal = [] (juce::uint8 v)
        {
            const double s = v / 255.0;
            return s <= 0.04045 ? s / 12.92 : std::pow ((s + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * canal (c.getRed()) + 0.7152 * canal (c.getGreen()) + 0.0722 * canal (c.getBlue());
    };
    const double l1 = lum (a), l2 = lum (b);
    return (juce::jmax (l1, l2) + 0.05) / (juce::jmin (l1, l2) + 0.05);
}

juce::Colour tintaPara (juce::Colour fundo)
{
    // Creme ou quase preto, o que se ler melhor.
    const juce::Colour creme (0xfff4eddc), preto (0xff141210);
    return contraste (creme, fundo) >= contraste (preto, fundo) ? creme : preto;
}

juce::Colour legivel (juce::Colour cor, juce::Colour fundo)
{
    // Para texto de aviso (âmbar, vermelho) por cima de um fundo que pode ser claro.
    const bool escurece = fundo.getPerceivedBrightness() > 0.5f;
    for (int i = 0; i < 12 && contraste (cor, fundo) < 4.5; ++i)
        cor = escurece ? cor.darker (0.25f) : cor.brighter (0.25f);
    return cor;
}

juce::Colour corDoPedal (const juce::String& id)
{
    // As caixas de alumínio pintadas dos pedais (tons sóbrios), só no tema "pedaleira".
    if (! atual().pedaisComCor)
        return {};
    static const std::pair<const char*, juce::uint32> cores[] = {
        { "COMPRESSOR", 0xff2e5c8a }, { "FUZZ", 0xff7a2626 }, { "OVERDRIVE", 0xff3f6b3a }, { "BOOST", 0xffa8862c },
        { "OCTAVER", 0xff5b4f7d }, { "UNIVIBE", 0xff8a5a2b }, { "CHORUS", 0xff5f8fae }, { "DELAY", 0xff8e9399 },
        { "REVERB", 0xff4a3566 }, { "TREMOLO", 0xff2f6f6a }, { "PHASER", 0xff9a5126 }, { "PARAM EQ", 0xff5a626d },
        { "FLANGER", 0xff4f6e8c }, { "AUTO-WAH", 0xff7c6a24 }, { "PITCH", 0xff3e5a7a }, { "SLICER", 0xff6b3f3f },
        { "SYNTH", 0xff6a3d5c }, { "SINTETIZADOR", 0xff6a3d5c }, { "ARPEJO", 0xff3a5f7a }, { "ARPEGGIATOR", 0xff3a5f7a }, { "LOOPER", 0xff3d4148 }, { "GATE", 0xff59604a },
    };
    for (const auto& [nome, cor] : cores)
        if (id == nome)
            return juce::Colour (cor);
    return {};
}
}

void aplicaTema (const juce::String& id)
{
    const auto& p = tema::de (id);
    colours::bg = juce::Colour (p.bg);
    colours::surface = juce::Colour (p.surface);
    colours::surface2 = juce::Colour (p.surface2);
    colours::line = juce::Colour (p.line);
    colours::fg = juce::Colour (p.fg);
    colours::muted = juce::Colour (p.muted);
    colours::meter = juce::Colour (p.meter);
    colours::ledOff = juce::Colour (p.ledOff);
    colours::fundo = juce::Colour (p.fundo);
    colours::zona = juce::Colour (p.zona);
    colours::zonaLinha = juce::Colour (p.zonaLinha);
    colours::texFundo = juce::Colour (p.texFundo);
    colours::mutFundo = juce::Colour (p.mutFundo);
    colours::contorno = juce::Colour (p.contorno);
    colours::sombraCartoes = p.sombra;
    colours::brilhoCartoes = p.brilho;
    colours::tintaZonas = p.tinta;
    colours::raioCartao = p.raio;
    colours::temaAtual = p.id;
}

bool temaClaro()
{
    return colours::fundo.getPerceivedBrightness() > 0.5f;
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
    // Arrastar um pedal para outro lugar da cadeia: só depois de andar 12 px (um toque tremido
    // continua a ser um toque), e nunca no modo concerto nem a aprender MIDI.
    if (onArrasta == nullptr || locked || learning || rightClick || longPressed || onAdjustLabel)
        return;
    auto* pai = getParentComponent();
    if (pai == nullptr)
        return;
    const auto noPai = e.getEventRelativeTo (pai).getPosition();
    if (! arrastando && pressed && e.getDistanceFromDragStart() > 12)
    {
        arrastando = true;
        pressed = false;   // já não é um toque: largar não liga nem desliga
        onArrasta (noPai, 0);
    }
    if (arrastando)
        onArrasta (noPai, 1);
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
    if (arrastando)
    {
        arrastando = false;
        if (auto* pai = getParentComponent(); pai != nullptr && onArrasta != nullptr)
            onArrasta (e.getEventRelativeTo (pai).getPosition(), 2);
        pressed = rightClick = longPressed = onAdjustLabel = false;
        repaint();
        return;
    }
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
        g.drawText (lingua::tenta (keyHint), r.reduced (10.0f, 7.0f), juce::Justification::bottomRight);   // "ESPAÇO"
    }
    if (onAdjust != nullptr && ! learning && ! locked)
    {
        // "AJUSTAR" no canto de cima: abre o painel do efeito (o mesmo que um toque longo).
        const auto label = juce::Rectangle<float> (78.0f, 20.0f).withPosition (r.getX() + 9.0f, r.getY() + 9.0f);
        g.setColour (juce::Colours::black.withAlpha (onAdjustLabel ? 0.45f : 0.25f));
        g.fillRoundedRectangle (label, 6.0f);
        g.setColour (fg.withAlpha (0.8f));
        g.setFont (mono (10.5f));
        g.drawText (T ("AJUSTAR ›"), label, juce::Justification::centred);
    }
    if (aviso.isNotEmpty() && ! learning)
    {
        // A etiqueta do sítio (v0.34), discreta, por baixo do "AJUSTAR" (ou no lugar dele).
        const float y = r.getY() + (onAdjust != nullptr && ! locked ? 33.0f : 9.0f) + (r.getWidth() < 200.0f ? 8.0f : 0.0f);
        const auto letra = mono (9.5f);
        const auto texto = T (aviso);
        const float largura = juce::jmin (juce::GlyphArrangement::getStringWidth (letra, texto) + 12.0f, juce::jmax (0.0f, r.getWidth() - (r.getWidth() < 200.0f ? 18.0f : 48.0f)));   // estreito: por baixo da luz
        const auto area = juce::Rectangle<float> (r.getX() + 9.0f, y, largura, 15.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));   // numa pastilha escura: lê-se com o pedal aceso ou apagado
        g.fillRoundedRectangle (area, 5.0f);
        g.setColour (warn);
        g.setFont (letra);
        g.drawFittedText (texto, area.reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
    if (learning)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
        g.drawRoundedRectangle (r.reduced (1.0f), 14.0f, 3.0f);
        g.setFont (mono (11.0f));
        g.drawText (T ("MIDI LEARN: MEXE NO CONTROLADOR"), r.reduced (12.0f, 8.0f), juce::Justification::topLeft);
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

    // A cor de cada posição do EQ gráfico (no interruptor e na etiqueta do amp): azul em frente e
    // laranja no loop (as cores dos cabos), verde em POST.
    juce::Colour corDaPosicaoDoEq (int pos)
    {
        return pos == 1 ? colours::clean : pos == 2 ? colours::on : colours::crunch;
    }

    void drawCard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour border, bool dashed = false)
    {
        // Os cantos, o brilho em cima e o contorno são os do tema.
        const float raio = colours::raioCartao;
        if (border == colours::line && ! colours::contorno.isTransparent())
            border = colours::contorno;
        g.setColour (fill);
        g.fillRoundedRectangle (r, raio);
        if (colours::brilhoCartoes > 0.0f && ! dashed)
        {
            // Um brilho ténue na borda de cima: o cartão em relevo.
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (colours::brilhoCartoes), 0.0f, r.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), 0.0f, r.getY() + juce::jmin (48.0f, r.getHeight() * 0.4f), false));
            g.fillRoundedRectangle (r, raio);
        }
        g.setColour (border);
        if (! dashed)
        {
            g.drawRoundedRectangle (r, raio, 1.5f);
            return;
        }
        juce::Path outline, dashedOutline;
        outline.addRoundedRectangle (r, raio);
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashedOutline, outline, dashes, 2);
        g.fillPath (dashedOutline);
    }
}

namespace
{
    // O tolex do amp (temas com tolex): uma trama fina em diagonal, por cima do cartão.
    void desenhaTolex (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.saveState();
        juce::Path forma;
        forma.addRoundedRectangle (r.reduced (1.0f), colours::raioCartao);
        g.reduceClipRegion (forma);
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 4.0f)
            g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        for (float x = r.getX(); x < r.getRight() + r.getHeight(); x += 4.0f)
            g.drawLine (x, r.getBottom(), x - r.getHeight(), r.getY(), 1.0f);
        g.restoreState();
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
    const auto caixa = tema::corDoPedal (title);
    if (! caixa.isTransparent() && accent.isTransparent())
    {
        // Tema "pedaleira a sério": a caixa pintada do pedal, mais escura quando desligado; ligado,
        // um contorno verde e a luz acesa. O nome a creme ou a preto, o que se ler melhor.
        auto fill = on ? caixa : caixa.darker (0.55f);
        if (pressed)
            fill = fill.brighter (0.12f);
        drawCard (g, r, fill, on ? colours::on : fill.brighter (0.25f));
        if (on)
            g.drawRoundedRectangle (r.reduced (1.0f), colours::raioCartao, 2.0f);
        drawLed (g, r, on);
        const auto tinta = tema::tintaPara (fill);
        auto text = r.reduced (16.0f, 10.0f);
        text.removeFromBottom ((float) bottomReserve());
        juce::Rectangle<float> detailArea;
        if (detail.isNotEmpty())
            detailArea = text.removeFromBottom (juce::jmin (18.0f, text.getHeight() * 0.22f));
        g.setColour (tinta);
        const float h = nameHeight > 0.0f ? juce::jmin (nameHeight, text.getHeight()) : juce::jmin (64.0f, r.getHeight() * 0.42f);
        const float cy = nameHeight > 0.0f ? juce::jlimit (text.getY() + h * 0.5f, juce::jmax (text.getY() + h * 0.5f, text.getBottom() - h * 0.5f),
                                                           r.getY() + r.getHeight() * nameCentre)
                                           : text.getCentreY();
        drawFitted (g, T (title), text.withTrimmedRight (text.getWidth() * 0.04f).withHeight (h).withCentre ({ text.getCentreX() - text.getWidth() * 0.02f, cy }), h);
        if (detail.isNotEmpty())
        {
            g.setColour (tinta.withAlpha (0.9f));
            g.setFont (mono (juce::jmin (13.0f, detailArea.getHeight())));
            g.drawFittedText (upper (detail), detailArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        return;
    }
    const auto cor = accentOr (colours::on);
    auto fill = on ? cor : surface;
    if (pressed)
        fill = fill.brighter (0.12f);
    drawCard (g, r, fill, on ? cor : (accent.isTransparent() ? line : accent.withAlpha (0.55f)));
    drawLed (g, r, on);

    auto text = r.reduced (16.0f, 10.0f);
    text.removeFromBottom ((float) bottomReserve());
    juce::Rectangle<float> detailArea;
    if (detail.isNotEmpty())
        detailArea = text.removeFromBottom (juce::jmin (18.0f, text.getHeight() * 0.22f));
    g.setColour (on ? inkFor (cor) : muted);
    if (nameHeight > 0.0f)
    {
        // Numa fila de pedais: todos os nomes do mesmo tamanho e à mesma altura (ver setNameHeight).
        const float h = juce::jmin (nameHeight, text.getHeight());
        const float cy = juce::jlimit (text.getY() + h * 0.5f, juce::jmax (text.getY() + h * 0.5f, text.getBottom() - h * 0.5f),
                                       r.getY() + r.getHeight() * nameCentre);
        drawFitted (g, T (title), text.withTrimmedRight (text.getWidth() * 0.04f).withHeight (h).withCentre ({ text.getCentreX() - text.getWidth() * 0.02f, cy }), h);
    }
    else
        drawFitted (g, T (title), text.withTrimmedRight (text.getWidth() * 0.04f), juce::jmin (64.0f, r.getHeight() * 0.42f));
    if (detail.isNotEmpty())
    {
        g.setColour ((on ? inkFor (cor) : muted).withAlpha (0.85f));
        g.setFont (mono (juce::jmin (13.0f, detailArea.getHeight())));
        g.drawFittedText (upper (detail), detailArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
}

float PedalTile::fittedNameHeight() const
{
    // O tamanho que o nome teria sozinho (o mesmo encolher do drawFitted).
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float largura = (r.getWidth() - 32.0f) * 0.96f;
    float h = juce::jmin (64.0f, r.getHeight() * 0.42f);
    if (largura < 4.0f || h < 4.0f)
        return 0.0f;
    const auto texto = T (title);
    while (h > 9.0f && juce::GlyphArrangement::getStringWidth (display (h), texto) > largura)
        h *= 0.93f;
    return h;
}

void PedalTile::setNameHeight (float height)
{
    if (std::abs (height - nameHeight) < 0.01f)
        return;
    nameHeight = height;
    repaint();
}

// --- O mosaico do Octaver, com as três teclas ---

juce::Rectangle<int> OctaverTile::keyArea (int key) const
{
    if (getWidth() < 66 || getHeight() < 110)
        return {};
    const int margem = juce::jmin (12, getWidth() / 10), gap = getWidth() < 100 ? 4 : 6;
    auto row = getLocalBounds().reduced (margem, 0).withTrimmedBottom (24);   // por baixo, a tecla de atalho
    const int h = juce::jmin (34, getHeight() / 5);
    row = row.removeFromBottom (h);
    const int w = (row.getWidth() - 2 * gap) / 3;
    return { row.getX() + key * (w + gap), row.getY(), w, h };
}

int OctaverTile::bottomReserve() const
{
    const auto area = keyArea (down);
    return area.isEmpty() ? 0 : getHeight() - area.getY() - 4;
}

int OctaverTile::keyAt (juce::Point<int> p) const
{
    for (int k = 0; k < 3; ++k)
        if (keyArea (k).contains (p))
            return k;
    return -1;
}

void OctaverTile::setKeys (bool downOn, bool cutOn, bool upOn)
{
    const std::array<bool, 3> now { downOn, cutOn, upOn };
    if (now != lit)
    {
        lit = now;
        repaint();
    }
}

void OctaverTile::paint (juce::Graphics& g)
{
    PedalTile::paint (g);
    if (keyArea (down).isEmpty())
        return;
    const auto cor = accentOr (colours::on);
    for (int k = 0; k < 3; ++k)
    {
        const auto r = keyArea (k).toFloat();
        const bool aceso = lit[(size_t) k];
        auto fundo = aceso ? (isOn() ? inkFor (cor) : cor) : (isOn() ? cor.darker (0.3f) : surface2);
        if (held == k)
            fundo = fundo.brighter (0.15f);
        g.setColour (fundo);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (isOn() ? inkFor (cor).withAlpha (0.35f) : line);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

        // O desenho de cada tecla: um triângulo para baixo, um traço (o som direto cortado) e um
        // triângulo para cima.
        g.setColour (aceso ? (isOn() ? cor : inkFor (cor)) : (isOn() ? inkFor (cor).withAlpha (0.8f) : muted));
        const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.32f;
        const auto c = r.getCentre();
        if (k == cut)
        {
            g.fillRoundedRectangle (juce::Rectangle<float> (s * 1.6f, juce::jmax (2.0f, s * 0.32f)).withCentre (c), 1.5f);
        }
        else
        {
            const float dir = k == up ? -1.0f : 1.0f;
            juce::Path seta;
            seta.addTriangle (c.x - s, c.y - dir * s * 0.55f, c.x + s, c.y - dir * s * 0.55f, c.x, c.y + dir * s * 0.65f);
            g.fillPath (seta);
        }
    }
}

void OctaverTile::mouseDown (const juce::MouseEvent& e)
{
    const int k = keyAt (e.getPosition());
    if (k < 0)
    {
        PedalTile::mouseDown (e);
        return;
    }
    if (e.mods.isPopupMenu())
    {
        if (! locked && onKeyRightClick != nullptr)
            onKeyRightClick (k, this);
        return;
    }
    held = k;
    if (onKey != nullptr)
        onKey (k, true);
    repaint();
}

void OctaverTile::mouseDrag (const juce::MouseEvent& e)
{
    if (held < 0)
        PedalTile::mouseDrag (e);
}

void OctaverTile::mouseUp (const juce::MouseEvent& e)
{
    if (held < 0)
    {
        PedalTile::mouseUp (e);
        return;
    }
    const int k = std::exchange (held, -1);
    if (onKey != nullptr)
        onKey (k, false);
    repaint();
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

void ChipButton::setDetails (const juce::String& newHeader, const juce::String& newInfo, bool newDimmed)
{
    if (newHeader == header && newInfo == info && newDimmed == dimmed)
        return;
    header = newHeader;
    info = newInfo;
    dimmed = newDimmed;
    repaint();
}

juce::Rectangle<float> ChipButton::prevArea() const
{
    if (! hasSteps())
        return {};
    const auto r = getLocalBounds().toFloat();
    return r.withWidth (juce::jlimit (26.0f, 40.0f, r.getHeight() * 0.9f));
}

juce::Rectangle<float> ChipButton::nextArea() const
{
    if (! hasSteps())
        return {};
    const auto r = getLocalBounds().toFloat();
    const float w = juce::jlimit (26.0f, 40.0f, r.getHeight() * 0.9f);
    return r.withTrimmedLeft (r.getWidth() - w);
}

void ChipButton::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    // As setas ‹ e ›, nas pontas do visor; o resto (nome, ▾) fica entre elas.
    auto setas = [&] (juce::Colour cor, juce::Rectangle<float> ecra)
    {
        if (! hasSteps())
            return ecra;
        for (const int dir : { -1, 1 })
        {
            const auto a = dir < 0 ? prevArea() : nextArea();
            if (pressedStep == dir)
            {
                g.setColour (juce::Colours::white.withAlpha (0.12f));
                g.fillRoundedRectangle (a.reduced (3.0f), 5.0f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.fillRect (dir < 0 ? a.getRight() - 1.0f : a.getX(), r.getY() + 6.0f, 1.0f, r.getHeight() - 12.0f);
            const auto c = a.getCentre();
            const float t = juce::jlimit (3.5f, 6.0f, a.getHeight() * 0.13f);
            juce::Path p;
            p.startNewSubPath (c.x + t * 0.6f * (float) -dir, c.y - t);
            p.lineTo (c.x - t * 0.6f * (float) -dir, c.y);
            p.lineTo (c.x + t * 0.6f * (float) -dir, c.y + t);
            g.setColour (cor);
            g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        return ecra.withLeft (prevArea().getRight()).withRight (nextArea().getX());
    };
    if (oled)
    {
        // Um visor escuro numa moldura: em cima o que é ("MODELO NAM DO CLEAN") e a etiqueta, se
        // houver alguma coisa a dizer; o nome a âmbar (a cinzento quando não soa); por baixo, o
        // que o ficheiro diz da captura. À direita, a seta que abre a lista.
        const auto ecra = emVisor ? r : r.reduced (3.0f);
        if (emVisor)
        {
            // Dentro do visor do amp (as propostas): o amp desenha o ecrã; aqui só o toque.
            if (pressed)
            {
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                g.fillRoundedRectangle (ecra, 5.0f);
            }
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff16181d), 0.0f, r.getY(), juce::Colour (0xff24272f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawLine (r.getX() + 8.0f, r.getBottom() - 0.5f, r.getRight() - 8.0f, r.getBottom() - 0.5f, 1.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (pressed ? 0xff1d2330 : 0xff151921), ecra.getCentreX(), ecra.getY() + ecra.getHeight() * 0.3f,
                                                     juce::Colour (0xff090b0e), ecra.getRight(), ecra.getBottom(), true));
            g.fillRoundedRectangle (ecra, 5.0f);
            g.setColour (juce::Colour (0xff050608));
            g.drawRoundedRectangle (ecra, 5.0f, 1.0f);
        }

        const juce::Colour ambar (0xffffb020), cinza (0xff8b949e);
        auto dentro = hasSteps() ? setas (ambar, ecra).reduced (8.0f, 5.0f) : ecra.reduced (12.0f, 5.0f);
        if (! locked)
        {
            auto seta = dentro.removeFromRight (24.0f);
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.fillRect (seta.getX(), ecra.getY() + 6.0f, 1.0f, ecra.getHeight() - 12.0f);
            const auto c = seta.getCentre().translated (4.0f, 0.0f);
            juce::Path p;
            p.startNewSubPath (c.x - 5.0f, c.y - 2.5f);
            p.lineTo (c.x, c.y + 2.5f);
            p.lineTo (c.x + 5.0f, c.y - 2.5f);
            g.setColour (ambar);
            g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            dentro.removeFromRight (6.0f);
        }

        // Num visor baixo de mais fica só o nome (a linha de cima e a de baixo não cabem).
        const float h = dentro.getHeight();
        const bool tresLinhas = info.isNotEmpty() && h >= 40.0f;
        const bool duasLinhas = h >= 24.0f;
        const bool nomeGrande = emVisor && letraMax > 20.0f;   // (proposta C) o nome em letra de título
        auto linhaCima = duasLinhas ? dentro.removeFromTop (juce::jmin (h * (tresLinhas ? (nomeGrande ? 0.2f : 0.28f) : (nomeGrande ? 0.3f : 0.4f)), nomeGrande ? 16.0f : 1000.0f))
                                    : juce::Rectangle<float>();
        auto linhaInfo = tresLinhas ? dentro.removeFromBottom (juce::jmin (h * (nomeGrande ? 0.2f : 0.28f), nomeGrande ? 16.0f : 1000.0f)) : juce::Rectangle<float>();
        const auto letraCima = mono (juce::jlimit (8.0f, emVisor ? 11.0f : 10.0f, linhaCima.getHeight() * 0.8f));
        if (header.isNotEmpty() && duasLinhas)
        {
            g.setColour (cinza);
            g.setFont (letraCima);
            const auto texto = upper (header);
            const float w = juce::jmin (linhaCima.getWidth(), juce::GlyphArrangement::getStringWidth (letraCima, texto) + 2.0f);
            g.drawText (texto, linhaCima.removeFromLeft (w), juce::Justification::centredLeft, true);
            linhaCima.removeFromLeft (8.0f);
        }
        if (tag.isNotEmpty() && duasLinhas && linhaCima.getWidth() > 30.0f)
        {
            const auto texto = upper (tag);
            const auto letra = letraCima.boldened();
            const float w = juce::jmin (linhaCima.getWidth(), juce::GlyphArrangement::getStringWidth (letra, texto) + 10.0f);
            const auto pill = linhaCima.withWidth (w).withSizeKeepingCentre (w, juce::jmin (linhaCima.getHeight(), letra.getHeight() + 3.0f));
            g.setColour (tagColour.withAlpha (0.18f));
            g.fillRoundedRectangle (pill, 3.0f);
            g.setColour (tagColour);
            g.setFont (letra);
            g.drawFittedText (texto, pill.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }

        const auto nome = upper (text);
        const auto letraNome = (emVisor && letraMax > 20.0f ? display (juce::jlimit (9.0f, letraMax, dentro.getHeight() * 0.9f))
                                                            : mono (juce::jlimit (9.0f, letraMax, dentro.getHeight() * 0.72f)).boldened());
        g.setFont (letraNome);
        if (! dimmed)
        {
            g.setColour (ambar.withAlpha (0.22f));   // o brilho do visor
            g.drawText (nome, dentro.translated (0.0f, 0.5f).expanded (0.5f, 0.0f), juce::Justification::centredLeft, true);
        }
        g.setColour (dimmed ? cinza : ambar);
        g.drawText (nome, dentro, juce::Justification::centredLeft, true);

        if (tresLinhas)
        {
            g.setColour (cinza);
            g.setFont (mono (juce::jlimit (8.0f, 10.5f, linhaInfo.getHeight() * 0.8f)));
            g.drawText (info, linhaInfo, juce::Justification::centredLeft, true);
        }
        return;
    }

    g.setColour (juce::Colours::black.withAlpha (pressed ? 0.5f : 0.3f));
    g.fillRoundedRectangle (r, 8.0f);

    auto inner = hasSteps() ? setas ((active ? juce::Colours::white : fg).withAlpha (0.9f), r).reduced (6.0f, 4.0f) : r.reduced (10.0f, 4.0f);
    auto top = inner.removeFromTop (tag.isNotEmpty() ? inner.getHeight() * 0.52f : inner.getHeight());
    g.setColour ((active ? juce::Colours::white : fg).withAlpha (locked ? 0.6f : 0.95f));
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

void ChipButton::mouseDown (const juce::MouseEvent& e)
{
    pressedStep = prevArea().contains (e.position) ? -1 : nextArea().contains (e.position) ? 1 : 0;
    pressed = ! locked && pressedStep == 0;
    repaint();
}

void ChipButton::mouseUp (const juce::MouseEvent& e)
{
    const int passo = pressedStep;
    const bool click = pressed && getLocalBounds().contains (e.getPosition());
    pressed = false;
    pressedStep = 0;
    repaint();
    if (passo != 0)
    {
        if ((passo < 0 ? prevArea() : nextArea()).contains (e.position) && onStep != nullptr)
            onStep (passo);
        return;
    }
    if (click && onClick != nullptr)
        onClick();
}

void ChipButton::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! hasSteps())
    {
        juce::Component::mouseWheelMove (e, w);
        return;
    }
    // Um "dente" da roda = um modelo; os trackpads mandam bocadinhos, que se somam.
    wheelSum += w.deltaY;
    while (std::abs (wheelSum) >= 0.12f)
    {
        const int dir = wheelSum > 0.0f ? -1 : 1;   // para cima: o anterior
        wheelSum += dir * 0.12f;
        if (onStep != nullptr)
            onStep (dir);
    }
}

// --- A barra de navegação dos modelos NAM ---

void NamNav::set (bool temModelos, bool temPastas, bool favorito, bool temFavoritos, bool temAnterior)
{
    if (temModelos == modelos && temPastas == pastas && favorito == fav && temFavoritos == favs && temAnterior == antes)
        return;
    modelos = temModelos;
    pastas = temPastas;
    fav = favorito;
    favs = temFavoritos;
    antes = temAnterior;
    repaint();
}

std::vector<int> NamNav::visiveis() const
{
    // Cabem tantos quantos a largura der (40 px cada, no mínimo); os primeiros a ficar são o
    // anterior e o seguinte, depois as pastas, o marcar, o favorito seguinte e o A/B.
    static constexpr int prioridade[numAcoes] { anterior, seguinte, pastaAnterior, pastaSeguinte, marcar, favoritoSeguinte, trocar };
    if (semSetas)
    {
        // (propostas do amp) o anterior e o seguinte estão no visor: aqui só o resto, 34 px cada.
        static constexpr int resto[] { pastaAnterior, pastaSeguinte, marcar, favoritoSeguinte, trocar };
        const int m = juce::jlimit (0, 5, getWidth() / 34);
        std::vector<int> v;
        for (int a = 0; a < numAcoes; ++a)
            if (std::find (resto, resto + m, a) != resto + m)
                v.push_back (a);
        return v;
    }
    const int n = juce::jlimit (0, (int) numAcoes, getWidth() / 40);
    std::vector<int> v;
    for (int a = 0; a < numAcoes; ++a)   // pela ordem do desenho
        if (std::find (prioridade, prioridade + n, a) != prioridade + n)
            v.push_back (a);
    return v;
}

juce::Rectangle<float> NamNav::areaDe (int acao) const
{
    const auto v = visiveis();
    const auto it = std::find (v.begin(), v.end(), acao);
    if (it == v.end())
        return {};
    const float w = (float) getWidth() / (float) v.size();
    return juce::Rectangle<float> (w * (float) (it - v.begin()), 0.0f, w, (float) getHeight()).reduced (2.0f, 0.0f);
}

bool NamNav::ativa (int acao) const
{
    switch (acao)
    {
        case pastaAnterior:
        case pastaSeguinte:    return pastas;
        case marcar:           return modelos;
        case favoritoSeguinte: return favs;
        case trocar:           return antes;
        default:               return modelos;
    }
}

int NamNav::acaoEm (juce::Point<float> p) const
{
    for (const int a : visiveis())
        if (areaDe (a).contains (p))
            return a;
    return -1;
}

void NamNav::paint (juce::Graphics& g)
{
    const juce::Colour ambar (0xffffb020), cinza (0xff8b949e);
    static const char* const nomes[numAcoes] { "PASTA", "ANT.", "SEG.", "PASTA", "MARCAR", "FAV.", "A/B" };
    static const char* const nomesLongos[numAcoes] { "PASTA ANTERIOR", "ANTERIOR", "SEGUINTE", "PASTA SEGUINTE", "FAVORITO",
                                                     "FAV. SEGUINTE", "A/B COM O ANTERIOR" };
    for (const int a : visiveis())
    {
        const auto r = areaDe (a);
        const bool on = ativa (a);
        g.setGradientFill (juce::ColourGradient (juce::Colour (a == carregada ? 0xff262d3b : 0xff1a1e27), 0.0f, r.getY(),
                                                 juce::Colour (0xff0d0f13), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);

        const bool comNome = r.getHeight() >= 34.0f;
        auto icone = r.reduced (4.0f, 3.0f);
        const float letra = semSetas ? juce::jlimit (10.5f, 12.0f, r.getHeight() * 0.22f) : juce::jlimit (8.5f, 11.0f, r.getHeight() * 0.2f);
        const auto nome = comNome ? icone.removeFromBottom (letra + 3.0f) : juce::Rectangle<float>();
        const auto c = icone.getCentre();
        const float t = juce::jlimit (4.0f, 11.0f, icone.getHeight() * 0.28f);
        const auto cor = (a == marcar && fav ? ambar : (a == marcar ? cinza.brighter (0.3f) : ambar)).withAlpha (on ? 1.0f : 0.28f);
        g.setColour (cor);
        const juce::PathStrokeType traco (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        auto seta = [&] (float x, int dir)   // um "‹" ou "›" centrado em x
        {
            juce::Path p;
            p.startNewSubPath (x - 0.5f * t * (float) dir, c.y - t);
            p.lineTo (x + 0.5f * t * (float) dir, c.y);
            p.lineTo (x - 0.5f * t * (float) dir, c.y + t);
            g.strokePath (p, traco);
        };
        auto estrela = [&] (float x, bool cheia)
        {
            juce::Path p;
            p.addStar ({ x, c.y }, 5, t * 0.55f, t * 1.25f, 0.0f);
            if (cheia)
                g.fillPath (p);
            else
                g.strokePath (p, juce::PathStrokeType (1.6f));
        };
        switch (a)
        {
            case pastaAnterior:    seta (c.x - t * 0.55f, -1); seta (c.x + t * 0.55f, -1); break;
            case anterior:         seta (c.x, -1); break;
            case seguinte:         seta (c.x, 1); break;
            case pastaSeguinte:    seta (c.x - t * 0.55f, 1); seta (c.x + t * 0.55f, 1); break;
            case marcar:           estrela (c.x, fav); break;
            case favoritoSeguinte: estrela (c.x - t * 0.8f, true); seta (c.x + t * 1.1f, 1); break;
            case trocar:
            {
                // Duas setas, uma para cada lado: troca com o de antes.
                for (const int dir : { 1, -1 })
                {
                    const float y = c.y - 0.45f * t * (float) dir;
                    juce::Path p;
                    p.startNewSubPath (c.x - t * (float) dir, y);
                    p.lineTo (c.x + t * (float) dir, y);
                    p.startNewSubPath (c.x + t * 0.45f * (float) dir, y - t * 0.5f);
                    p.lineTo (c.x + t * (float) dir, y);
                    p.lineTo (c.x + t * 0.45f * (float) dir, y + t * 0.5f);
                    g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                break;
            }
            default: break;
        }
        if (comNome)
        {
            g.setColour (cinza.withAlpha (on ? 0.95f : 0.4f));
            g.setFont (mono (letra));
            g.drawFittedText (T (r.getWidth() >= 104.0f ? nomesLongos[a] : nomes[a]), nome.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }
}

void NamNav::mouseDown (const juce::MouseEvent& e)
{
    const int a = acaoEm (e.position);
    if (e.mods.isPopupMenu())
    {
        carregada = -1;
        if (a >= 0 && onRightClick != nullptr)
            onRightClick (a, this);
        return;
    }
    carregada = a >= 0 && ativa (a) ? a : -1;
    repaint();
}

void NamNav::mouseUp (const juce::MouseEvent& e)
{
    const int a = carregada;
    carregada = -1;
    repaint();
    if (a >= 0 && acaoEm (e.position) == a && onAction != nullptr)
        onAction (a);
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
    g.drawText (T (text), r, juce::Justification::centred, false);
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

namespace
{
    // (propostas do amp) a altura do nome e do valor por baixo de um botão, e a de um botão de
    // diâmetro d com as marcas e o texto.
    constexpr float textoDoBotao = 36.0f;
    float alturaDoBotao (float d) { return d * 1.24f + textoDoBotao; }
}

void AmpKnob::refresh()
{
    const float v = param.getValue();
    if (v != shown)
    {
        shown = v;
        repaint();
    }
}

float AmpKnob::diametro() const
{
    const auto b = getLocalBounds().toFloat();
    return juce::jmax (8.0f, juce::jmin (b.getWidth() * 0.78f, (b.getHeight() - textoDoBotao) / 1.24f, 110.0f));
}

void AmpKnob::paint (juce::Graphics& g)
{
    // Um botão estriado preto (roda todo com o valor), com o tampo e o risco branco; por baixo, o
    // nome e o valor.
    const auto b = getLocalBounds().toFloat();
    // O botão o maior que couber (até 110 px), com as marcas à volta, o nome e o valor por baixo
    // (12 px ou mais); tudo centrado na altura.
    const float d = diametro();
    const float labelH = juce::jlimit (15.0f, 18.0f, d * 0.24f), valueH = 16.0f;
    const float y0 = b.getCentreY() - alturaDoBotao (d) * 0.5f;
    const auto knob = juce::Rectangle<float> (d, d).withCentre ({ b.getCentreX(), y0 + d * 0.12f + d * 0.5f });
    const auto centro = knob.getCentre();
    const float angulo = juce::degreesToRadians (-135.0f + 270.0f * juce::jlimit (0.0f, 1.0f, param.getValue()));

    // As marcas à volta (11, das 7 às 5 horas).
    for (int i = 0; i <= 10; ++i)
    {
        const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
        const bool marcaGrande = i == 0 || i == 5 || i == 10;
        const float r0 = d * 0.55f, r1 = r0 + d * (marcaGrande ? 0.08f : 0.05f);
        g.setColour (marcaGrande ? muted : line.brighter (0.3f));
        g.drawLine (centro.x + r0 * std::sin (a), centro.y - r0 * std::cos (a), centro.x + r1 * std::sin (a), centro.y - r1 * std::cos (a), marcaGrande ? 1.6f : 1.1f);
    }

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (knob.translated (d * 0.06f, d * 0.12f));
    // As estrias: 24 fatias alternadas, que rodam com o botão.
    for (int i = 0; i < 24; ++i)
    {
        juce::Path fatia;
        const float a0 = angulo + juce::MathConstants<float>::twoPi * (float) i / 24.0f;
        fatia.addPieSegment (knob, a0, a0 + juce::MathConstants<float>::twoPi / 24.0f, 0.0f);
        g.setColour (juce::Colour (i % 2 == 0 ? 0xff2d3036 : 0xff141518));
        g.fillPath (fatia);
    }
    g.setColour (juce::Colour (0xff0d0e10));
    g.drawEllipse (knob, juce::jmax (1.0f, d * 0.03f));
    const auto tampo = knob.reduced (d * 0.15f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff474b54), tampo.getX() + tampo.getWidth() * 0.32f, tampo.getY() + tampo.getHeight() * 0.28f,
                                             juce::Colour (0xff151619), tampo.getRight(), tampo.getBottom(), true));
    g.fillEllipse (tampo);
    juce::Path risco;
    risco.addRoundedRectangle (-d * 0.026f, -d * 0.34f, d * 0.052f, d * 0.27f, d * 0.02f);
    g.setColour (juce::Colour (0xfff8fafc));
    g.fillPath (risco, juce::AffineTransform::rotation (angulo).translated (centro));

    if (learning)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
        g.drawEllipse (knob.expanded (4.0f), 2.5f);
    }
    else if (learned)
    {
        g.setColour (clean.brighter (0.3f));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (knob.getTopRight().translated (-1.0f, 1.0f)));
    }

    auto texto = b.withTop (knob.getBottom() + d * 0.12f + 4.0f);
    g.setColour (apagado ? muted : fg);
    g.setFont (mono (labelH * 0.82f).boldened());
    g.drawFittedText (name, texto.removeFromTop (labelH).toNearestInt(), juce::Justification::centredTop, 1, 0.8f);
    g.setColour (muted);
    g.setFont (mono (12.5f));
    g.drawFittedText (apagado ? T ("DESL.") : param.getCurrentValueAsText(), texto.removeFromTop (valueH).toNearestInt(),
                      juce::Justification::centredTop, 1, 0.9f);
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
    {
        param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / 160.0f));
        if (onChange != nullptr)
            onChange();
    }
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
    if (onChange != nullptr)
        onChange();
}

void AmpKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (locked || w.deltaY == 0.0f)
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, param.getValue() + (w.deltaY > 0.0f ? 0.025f : -0.025f)));
    param.endChangeGesture();
    if (onChange != nullptr)
        onChange();
}

namespace
{
    // Texto com espaço entre as letras (a marca e as etiquetas).
    void textoEspacado (juce::Graphics& g, const juce::String& texto, juce::Font letra, float espaco,
                        juce::Rectangle<float> zona, juce::Justification just)
    {
        letra.setExtraKerningFactor (espaco);
        g.setFont (letra);
        g.drawText (texto, zona, just, false);
    }

    float larguraEspacada (const juce::String& texto, juce::Font letra, float espaco)
    {
        letra.setExtraKerningFactor (espaco);
        return juce::GlyphArrangement::getStringWidth (letra, texto);
    }
}

// --- O amp, desenhado ---
// v0.33 ("painel limpo", pedido do utilizador: botões grandes, nada de espaço vazio): um cartão
// como os pedais e o EQ. Em cima, na faixa do AJUSTAR, os canais em pílulas com o seletor
// rotativo pequeno (um toque: o canal seguinte); com o loop por cima, ficam numa linha por dentro.
// Depois o visor a toda a largura, com o modelo NAM (‹ › e a lista), a IR do canal e a barra das
// pastas, dos favoritos e do A/B; por baixo, os seis botões numa fila (GATE e DRIVE entram no
// modelo; o tom e o volume vêm depois, com um traço entre os dois grupos). As fichas ficam na
// faixa de baixo (ou, com o loop por cima, o SEND e o RETURN na de cima).

namespace
{
    const juce::Colour corDoCanal[3] { juce::Colour (0xff3b82f6), juce::Colour (0xfff59e0b), juce::Colour (0xffef4444) };
    const char* const nomeDoCanal[3] { "CLEAN", "CRUNCH", "LEAD" };

    // O seletor rotativo, à escala k (66 px de diâmetro com k = 1).
    void desenhaAlavanca (juce::Graphics& g, juce::Point<float> pivot, float k, float angulo)
    {
        const auto base = juce::Rectangle<float> (66.0f * k, 66.0f * k).withCentre (pivot);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a525c), base.getX() + base.getWidth() * 0.35f, base.getY() + base.getHeight() * 0.3f,
                                                 juce::Colour (0xff0d1014), base.getRight(), base.getBottom(), true));
        g.fillEllipse (base);
        g.setColour (line.brighter (0.2f));
        g.drawEllipse (base, 1.0f);
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (angulo), pivot.x, pivot.y));
        const auto ponteiro = juce::Rectangle<float> (14.0f * k, 46.0f * k).withCentre (pivot);
        g.setColour (juce::Colour (0xff1b1f25));
        g.fillRoundedRectangle (ponteiro, 5.0f * k);
        g.setColour (juce::Colour (0xff5a6472));
        g.drawRoundedRectangle (ponteiro, 5.0f * k, 1.0f);
        g.setColour (juce::Colour (0xfff59e0b));
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmax (2.0f, 3.0f * k), 11.0f * k).withCentre ({ pivot.x, ponteiro.getY() + 9.5f * k }), k);
        g.restoreState();
    }

    float larguraDoCanal (const juce::String& nome, float letra)
    {
        return juce::GlyphArrangement::getStringWidth (mono (letra).boldened(), nome);
    }
}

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
    // O gate: o limiar, antes do modelo (no mínimo fica desligado; ver o StageView).
    gateKnob = std::make_unique<AmpKnob> (*dynamic_cast<juce::RangedAudioParameter*> (p.params.getParameter ("gate_thresh")), "GATE");
    addAndMakeVisible (*gateKnob);
    // O visor é desenhado pelo amp: os dois "chips" ficam por cima dele, sem moldura própria.
    modelChip.oled = irChip.oled = true;
    modelChip.emVisor = irChip.emVisor = true;
    modelChip.letraMax = 19.0f;
    irChip.letraMax = 15.0f;
    namNav.semSetas = true;   // o anterior e o seguinte já estão no visor (‹ ›)
    addAndMakeVisible (modelChip);
    addAndMakeVisible (irChip);
    addChildComponent (namNav);
}

juce::Rectangle<float> AmpCombo::comboArea() const
{
    // O amp enche o mosaico todo (sem pega nem pés), como um cartão.
    return getLocalBounds().toFloat().reduced (1.0f);
}

bool AmpCombo::cabe() const
{
    // Num mosaico pequeno de mais, só o cartão e as fichas.
    const auto c = comboArea();
    return c.getHeight() >= 150.0f && c.getWidth() >= 320.0f;
}

void AmpCombo::setGrelhaExtra (float extra)
{
    extra = juce::jlimit (0.0f, 2000.0f, extra);
    if (std::abs (extra - grelhaExtra) < 0.5f)
        return;
    grelhaExtra = extra;
    resized();
    repaint();
}

void AmpCombo::setLoopEmCima (bool emCima)
{
    if (emCima == loopEmCima)
        return;
    loopEmCima = emCima;
    resized();
    repaint();
}

float AmpCombo::diametroDosBotoes() const
{
    return gateKnob->isVisible() ? gateKnob->diametro() : 0.0f;
}

juce::Point<float> AmpCombo::jack (Ficha f) const
{
    // INPUT, SEND e RETURN na faixa de baixo. Com o loop por cima, o SEND e o RETURN ficam na faixa
    // de cima, à direita (o RETURN à esquerda do SEND, para os dois cabos não se cruzarem).
    const auto c = comboArea();
    if (fichaEmCima ((int) f))
        return { c.getX() + c.getWidth() * (f == Ficha::send ? 0.84f : 0.64f), c.getY() + faixaTopo * 0.5f };
    const float x = f == Ficha::input ? 0.26f : f == Ficha::send ? 0.45f : 0.64f;
    return { c.getX() + c.getWidth() * x, c.getBottom() - faixaFundo * 0.5f };
}

AmpCombo::Seletor AmpCombo::seletor() const
{
    return { disp.seletor.getCentre(), disp.seletor.getWidth() / 66.0f };
}

int AmpCombo::channelAt (juce::Point<float> p) const
{
    if (! cabe())
        return -1;
    for (int c = 0; c < 3; ++c)
        if (disp.canais[(size_t) c].contains (p))
            return c;
    const auto sel = seletor();
    return p.getDistanceFrom (sel.pivot) < juce::jmax (14.0f, 36.0f * sel.k) ? 3 : -1;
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

    // O seletor roda até ao canal em poucos passos (isto corre ~20 vezes por segundo).
    const float alvo = leverAngles[active];
    if (leverAngle != alvo)
    {
        leverAngle = std::abs (alvo - leverAngle) < 1.0f ? alvo : leverAngle + (alvo - leverAngle) * 0.6f;
        repaint (disp.seletor.expanded (8.0f).toNearestInt());
    }
    for (auto& k : knobs)
        k->refresh();
    gateKnob->refresh();
}

void AmpCombo::arrumaNav()
{
    // A barra tem o seu lugar no visor (resized): aqui só se mostra ou esconde.
    namNav.setVisible (cabe() && ! namNav.locked && namNav.getWidth() >= 60 && namNav.getHeight() >= 18);
}

void AmpCombo::poeVisor (juce::Rectangle<float> ecra)
{
    // O visor: o modelo, a IR do canal e a barra das pastas, dos favoritos e do A/B. Baixo: tudo
    // numa linha; médio: o modelo em cima e a IR com a barra por baixo; alto: três linhas, a barra
    // com os nomes.
    disp.ecra = ecra;
    auto dentro = ecra.reduced (6.0f, 5.0f);
    juce::Rectangle<float> modelo, ir, nav;
    const float h = dentro.getHeight();
    if (h < 64.0f)
    {
        modelo = dentro.removeFromLeft (dentro.getWidth() * 0.52f);
        dentro.removeFromLeft (8.0f);
        nav = dentro.getWidth() >= 300.0f ? dentro.removeFromRight (juce::jmin (170.0f, dentro.getWidth() * 0.4f)) : juce::Rectangle<float>();
        if (! nav.isEmpty())
            dentro.removeFromRight (6.0f);
        ir = dentro;
    }
    else if (h < 112.0f)
    {
        modelo = dentro.removeFromTop (juce::jmin (h * 0.56f, h - 30.0f));
        dentro.removeFromTop (4.0f);
        nav = dentro.removeFromRight (juce::jmin (5.0f * 40.0f, dentro.getWidth() * 0.42f));
        dentro.removeFromRight (8.0f);
        ir = dentro;
    }
    else
    {
        modelo = dentro.removeFromTop (h * 0.44f);
        dentro.removeFromTop (4.0f);
        ir = dentro.removeFromTop (juce::jmin (44.0f, dentro.getHeight() * 0.45f));
        dentro.removeFromTop (6.0f);
        nav = dentro.withSizeKeepingCentre (dentro.getWidth(), juce::jmin (dentro.getHeight(), 52.0f));
    }
    modelChip.setBounds (modelo.toNearestInt());
    irChip.setBounds (ir.toNearestInt());
    namNav.setBounds (nav.toNearestInt());
}

void AmpCombo::resized()
{
    const auto c = comboArea();
    disp = {};

    // Por dentro: ficam a faixa de cima (o AJUSTAR) e a de baixo (as fichas); dos lados, 16 px.
    auto I = juce::Rectangle<float>::leftTopRightBottom (c.getX() + 16.0f, c.getY() + faixaTopo, c.getRight() - 16.0f, c.getBottom() - faixaFundo);
    constexpr float entre = 10.0f;

    // Os canais lado a lado (pílulas), com o seletor pequeno à esquerda: na faixa de cima, à
    // direita do AJUSTAR, ou numa linha por dentro.
    auto pilulas = [&] (juce::Rectangle<float> linha, bool aDireita)
    {
        float letra = 13.0f;
        auto larguras = [&] { float t = 0; for (auto* n : nomeDoCanal) t += larguraDoCanal (n, letra) + 34.0f; return t; };
        const float dSel = juce::jmin (linha.getHeight(), 26.0f);
        while (letra > 10.5f && larguras() + 2.0f * 6.0f + dSel + 10.0f > linha.getWidth())
            letra -= 0.5f;
        const float total = larguras() + 2.0f * 6.0f + dSel + 10.0f;
        float x = aDireita ? linha.getRight() - total : linha.getX();
        disp.seletor = { x, linha.getCentreY() - dSel * 0.5f, dSel, dSel };
        x += dSel + 10.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float w = larguraDoCanal (nomeDoCanal[k], letra) + 34.0f;
            disp.canais[(size_t) k] = { x, linha.getY(), w, linha.getHeight() };
            x += w + 6.0f;
        }
    };
    if (loopEmCima)
    {
        pilulas (I.removeFromTop (28.0f), false);
        I.removeFromTop (entre);
    }
    else
        pilulas (juce::Rectangle<float>::leftTopRightBottom (c.getX() + 100.0f, c.getY() + 7.0f, c.getRight() - 12.0f, c.getY() + 31.0f), true);

    // O visor por cima da fila de botões: os botões até 70 px (se a largura deixar), o visor com
    // o resto (pelo menos 40 px; com pouco, os botões encolhem) e até 200 px.
    const float d = juce::jmin (70.0f, I.getWidth() / 6.0f * 0.78f);
    float botoes = alturaDoBotao (d);
    float ecra = juce::jlimit (40.0f, 200.0f, I.getHeight() - entre - botoes);
    poeVisor (I.removeFromTop (ecra));
    I.removeFromTop (entre);

    const float w = I.getWidth() / 6.0f;
    float x = I.getX();
    for (auto* k : { gateKnob.get(), knobs[0].get(), knobs[1].get(), knobs[2].get(), knobs[3].get(), knobs[4].get() })
    {
        k->setBounds (juce::Rectangle<float> (x, I.getY(), w, I.getHeight()).toNearestInt());
        x += w;
    }
    disp.separador = { I.getX() + 2.0f * w, I.getY() + 8.0f, 1.0f, I.getHeight() - 16.0f };

    const bool mostra = cabe();
    modelChip.setVisible (mostra);
    irChip.setVisible (mostra);
    for (auto& k : knobs)
        k->setVisible (mostra);
    gateKnob->setVisible (mostra);
    arrumaNav();
}

void AmpCombo::mouseDown (const juce::MouseEvent& e)
{
    Tile::mouseDown (e);
    downOn = rightClick ? -1 : channelAt (e.position);
}

void AmpCombo::mouseUp (const juce::MouseEvent& e)
{
    // Um clique (carregar e largar no mesmo sítio) num canal ou no seletor; o resto (o AJUSTAR, o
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
    // As cores são as do tema do Palco (mudam com ele); o contorno da caixa é o do mosaico (a cor
    // do modo Editar muda-o). Só o visor e as luzes dos canais têm cor.
    const auto caixa = comboArea();
    drawCard (g, caixa, surface, accentOr (line));
    if (tema::atual().tolex)
        desenhaTolex (g, caixa);

    // As fichas, nas faixas de cima e de baixo da caixa, com um bocado de cabo até à borda do
    // mosaico (o resto desenha-o o Palco). A etiqueta "EQ" ao lado da ficha onde o EQ gráfico
    // entra: INPUT (em frente), SEND (no loop, logo a seguir ao modelo) ou RETURN (POST: no fim).
    for (auto [qual, nome] : { std::pair { Ficha::input, "INPUT" }, std::pair { Ficha::send, "SEND" }, std::pair { Ficha::ret, "RETURN" } })
    {
        const auto p = jack (qual);
        const float raio = 7.0f;
        const bool emCima = fichaEmCima ((int) qual);
        {
            // O cabo sai da caixa pelo lado mais perto (em baixo, ou em cima com o loop por cima).
            const float de = emCima ? 0.0f : p.y, ate = emCima ? p.y : (float) getHeight();
            g.setColour (juce::Colour (0xff04060a));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (p.x - 3.0f, de, p.x + 3.0f, ate));
            g.setColour (corDoCabo (qual == Ficha::input ? 0 : 1));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (p.x - 1.5f, de, p.x + 1.5f, ate));
        }
        const auto porca = juce::Rectangle<float> (raio * 2.0f, raio * 2.0f).withCentre (p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe5e7eb), porca.getX(), porca.getY(), juce::Colour (0xff4b5563), porca.getRight(), porca.getBottom(), false));
        g.fillEllipse (porca);
        g.setColour (juce::Colour (0xff111827));
        g.fillEllipse (porca.reduced (raio * 0.5f));
        const auto letra = mono (10.0f);
        const bool comEq = (int) qual == (eqPos == 1 ? 0 : eqPos == 2 ? 2 : 1);
        juce::String texto (nome);
        if (comEq)
        {
            const auto longo = eqPos == 2 ? texto + juce::String::fromUTF8 (" › EQ") : juce::String::fromUTF8 ("EQ › ") + texto;
            float lugar = comboArea().getRight() - 8.0f - (p.x + raio + 4.0f);   // até à ficha seguinte ou à borda
            for (auto outra : { Ficha::input, Ficha::send, Ficha::ret })
                if (fichaEmCima ((int) outra) == emCima && jack (outra).x > p.x)
                    lugar = juce::jmin (lugar, jack (outra).x - raio - 6.0f - (p.x + raio + 4.0f));
            if (juce::GlyphArrangement::getStringWidth (letra, longo) + 10.0f <= lugar)
                texto = longo;
        }
        const float largura = juce::GlyphArrangement::getStringWidth (letra, texto) + 10.0f;
        const juce::Rectangle<float> etiqueta (p.x + raio + 4.0f, p.y - 8.0f, largura, 16.0f);
        const auto corEq = corDaPosicaoDoEq (eqPos);
        g.setColour (comEq ? bg.overlaidWith (corEq.withAlpha (0.25f)) : bg);
        g.fillRoundedRectangle (etiqueta, 3.0f);
        g.setColour (comEq ? corEq : line);
        g.drawRoundedRectangle (etiqueta, 3.0f, 1.0f);
        g.setColour (comEq ? fg : fg.withAlpha (0.85f));
        g.setFont (letra);
        g.drawText (texto, etiqueta, juce::Justification::centred, false);
    }

    if (! cabe())
        return;

    // O visor: um ecrã escuro numa moldura, com um traço entre as linhas.
    {
        const auto r = disp.ecra;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff16181d), 0.0f, r.getY(), juce::Colour (0xff262a32), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        const auto ecra = r.reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141820), ecra.getCentreX(), ecra.getY() + ecra.getHeight() * 0.3f,
                                                 juce::Colour (0xff080a0d), ecra.getRight(), ecra.getBottom(), true));
        g.fillRoundedRectangle (ecra, 6.0f);
        g.setColour (juce::Colour (0xff050608));
        g.drawRoundedRectangle (ecra, 6.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        const auto m = modelChip.getBounds().toFloat(), ir = irChip.getBounds().toFloat();
        if (ir.getY() >= m.getBottom())
            g.fillRect (ecra.getX() + 10.0f, (m.getBottom() + ir.getY()) * 0.5f, ecra.getWidth() - 20.0f, 1.0f);
        else
            g.fillRect ((m.getRight() + ir.getX()) * 0.5f, ecra.getY() + 8.0f, 1.0f, ecra.getHeight() - 16.0f);
        if (namNav.isVisible())
        {
            const auto n = namNav.getBounds().toFloat();
            if (n.getY() >= ir.getBottom())
                g.fillRect (ecra.getX() + 10.0f, (ir.getBottom() + n.getY()) * 0.5f, ecra.getWidth() - 20.0f, 1.0f);
            else
                g.fillRect ((ir.getRight() + n.getX()) * 0.5f, ir.getY() + 4.0f, 1.0f, ir.getHeight() - 8.0f);
        }
    }

    // Os canais: pílulas com a luz e o nome; a escolhida com a cor do canal.
    for (int k = 0; k < 3; ++k)
    {
        const auto r = disp.canais[(size_t) k];
        const bool escolhido = k == active;
        const auto cor = corDoCanal[k];
        const float raio = r.getHeight() * 0.5f;
        g.setColour (escolhido ? surface2.overlaidWith (cor.withAlpha (0.22f)) : surface2);
        g.fillRoundedRectangle (r, raio);
        g.setColour (escolhido ? cor.withAlpha (0.9f) : line);
        g.drawRoundedRectangle (r.reduced (0.5f), raio, escolhido ? 1.5f : 1.0f);
        const float letra = juce::jlimit (10.5f, 13.0f, (r.getWidth() - 34.0f) / juce::jmax (1.0f, larguraDoCanal (nomeDoCanal[k], 1.0f)));
        const auto luz = juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ r.getX() + 15.0f, r.getCentreY() });
        if (escolhido)
        {
            g.setColour (cor.withAlpha (0.4f));
            g.fillEllipse (luz.expanded (4.0f));
            g.setColour (cor);
        }
        else
            g.setColour (line.brighter (0.15f));
        g.fillEllipse (luz);
        g.setColour (escolhido ? fg : muted);
        g.setFont (mono (letra).boldened());
        g.drawText (nomeDoCanal[k], r.withTrimmedLeft (26.0f).withTrimmedRight (6.0f), juce::Justification::centredLeft, false);
    }

    // O seletor rotativo pequeno (um toque: o canal seguinte).
    const auto sel = seletor();
    desenhaAlavanca (g, sel.pivot, sel.k, leverAngle);

    // O traço entre o que entra no modelo (GATE, DRIVE) e o que vem depois (tom e volume).
    juce::ColourGradient traco (line.withAlpha (0.0f), 0.0f, disp.separador.getY(), line.withAlpha (0.0f), 0.0f, disp.separador.getBottom(), false);
    traco.addColour (0.5, line.brighter (0.35f));
    g.setGradientFill (traco);
    g.fillRect (disp.separador);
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

void TunerTile::set (bool silenciado, const tuner::Reading& r)
{
    on = silenciado;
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
    g.drawText (T ("AFINADOR"), inner.removeFromTop (16.0f), juce::Justification::centred);

    auto bar = inner.removeFromBottom (juce::jmin (12.0f, inner.getHeight() * 0.15f));
    inner.removeFromBottom (6.0f);
    const float c = shownCents, a = std::abs (c);
    const auto noteColour = a <= 3.0f ? colours::on : (a <= 15.0f ? warn : lead);
    // Em baixo, pequeno: se a saída está em silêncio (um toque muda).
    auto estado = inner.removeFromBottom (juce::jmin (14.0f, inner.getHeight() * 0.22f));
    g.setColour (on ? colours::on : muted.withAlpha (0.7f));
    g.setFont (mono (juce::jmin (11.0f, estado.getHeight())));
    g.drawText (on ? T ("SAÍDA EM SILÊNCIO") : T ("CARREGA PARA SILENCIAR"), estado, juce::Justification::centred);

    if (reading.valid)
    {
        g.setColour (noteColour);
        juce::String name = arp::noteName (reading.midiNote, false);
        if (reading.string > 0)
            name << " " << reading.string;
        drawFitted (g, name, inner, inner.getHeight());
    }
    else
    {
        g.setColour (muted.withAlpha (0.8f));
        g.setFont (mono (juce::jmin (14.0f, inner.getHeight() * 0.4f)));
        g.drawText (T ("TOCA UMA CORDA"), inner, juce::Justification::centred);
    }

    // Barra de -50 a +50 cents, com a zona certa a verde no meio.
    g.setColour (surface2);
    g.fillRoundedRectangle (bar, bar.getHeight() * 0.5f);
    g.setColour (juce::Colour (0xff1f7a4d));
    g.fillRect (juce::Rectangle<float> (bar.getWidth() * 0.08f, bar.getHeight()).withCentre (bar.getCentre()));
    if (reading.valid)
    {
        const float x = bar.getX() + bar.getWidth() * (juce::jlimit (-50.0f, 50.0f, c) + 50.0f) / 100.0f;
        g.setColour (noteColour);
        g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, bar.getHeight() + 8.0f).withCentre ({ x, bar.getCentreY() }), 2.0f);
    }
}

// --- Afinador de palco (ecrã inteiro) ---

void TunerOverlay::set (const tuner::Reading& r, int tuningIndex, const juce::String& refText, bool strobeMode, bool silenciado)
{
    // Só se repinta o que mudou: o estroboscópio anda sozinho (timerCallback, só a sua área).
    const auto antes = std::make_tuple (reading.valid, reading.midiNote, reading.string, juce::roundToInt (cents * 10.0f), tuning, ref, strobe, mudo);
    mudo = silenciado;
    tuning = tuningIndex;
    ref = refText;
    if (strobe != strobeMode)
    {
        strobe = strobeMode;
        resized();
        ligaTemporizador();
    }
    if (r.valid)
    {
        cents = (reading.valid && reading.midiNote == r.midiNote) ? cents + 0.5f * (r.cents - cents) : r.cents;
        reading = r;
        held = 0;
    }
    else if (++held > 10)   // a nota fica meio segundo depois de acabar
        reading = {};
    const auto depois = std::make_tuple (reading.valid, reading.midiNote, reading.string, juce::roundToInt (cents * 10.0f), tuning, ref, strobe, mudo);
    if (antes != depois)
        repaint();
}

void TunerOverlay::setFps (int imagens)
{
    if (imagens == fps)
        return;
    fps = imagens;
    stopTimer();
    ligaTemporizador();
}

void TunerOverlay::ligaTemporizador()
{
    // O estroboscópio mexe-se suavemente (60 imagens por segundo; 30 na poupança de CPU); com a
    // agulha não é preciso.
    if (isVisible() && strobe)
    {
        lastTime = juce::Time::getMillisecondCounterHiRes();
        if (! isTimerRunning())
            startTimerHz (fps);
    }
    else
        stopTimer();
}

void TunerOverlay::visibilityChanged()
{
    ligaTemporizador();
}

void TunerOverlay::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.0, 0.1, (now - lastTime) * 0.001);
    lastTime = now;
    if (strobe && reading.valid)
    {
        // Velocidade proporcional ao desvio: 1 cent = 0,6 riscas por segundo na faixa de cima;
        // afinado, parado. A fase cresce em múltiplos de 4 (as faixas andam a 1, 2 e 4 vezes).
        phase += dt * 0.6f * juce::jlimit (-50.0f, 50.0f, cents);
        phase -= 4.0f * std::floor (phase * 0.25f);
        repaint (meterArea);
    }
}

void TunerOverlay::resized()
{
    auto r = getLocalBounds().reduced (16);
    auto top = r.removeFromTop (70);
    const int largura = juce::jlimit (130, 240, (top.getWidth() - 300) / 4);
    offButton = top.removeFromRight (largura);
    top.removeFromRight (12);
    muteButton = top.removeFromRight (largura);
    top.removeFromRight (12);
    optionsButton = top.removeFromRight (largura);
    top.removeFromRight (12);
    modeButton = top.removeFromRight (largura);

    // A afinação e o Lá, cada um com ‹ ›.
    r.removeFromTop (10);
    auto linha = r.removeFromTop (juce::jlimit (40, 56, r.getHeight() / 9));
    const int seta = linha.getHeight() + 8;
    refArea = linha.removeFromRight (juce::jmin (330, linha.getWidth() / 3));
    refPrev = refArea.removeFromLeft (seta);
    refNext = refArea.removeFromRight (seta);
    linha.removeFromRight (16);
    tuningArea = linha.removeFromLeft (juce::jmin (560, linha.getWidth()));
    tuningPrev = tuningArea.removeFromLeft (seta);
    tuningNext = tuningArea.removeFromRight (seta);

    meterArea = r.removeFromBottom (juce::jmax (strobe ? 130 : 90, r.getHeight() / (strobe ? 4 : 5))).reduced (0, 6);
    stringsArea = r.removeFromBottom (juce::jlimit (34, 60, r.getHeight() / 7));
}

void TunerOverlay::mouseUp (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    auto passo = [] (const std::function<void (int)>& f, int d) { if (f != nullptr) f (d); };
    if (offButton.contains (p) && onTurnOff != nullptr)
        onTurnOff();
    else if (muteButton.contains (p) && onMute != nullptr)
        onMute();
    else if (optionsButton.contains (p) && onOptions != nullptr)
        onOptions();
    else if (modeButton.contains (p) && onStrobeChanged != nullptr)
        onStrobeChanged (p.x >= modeButton.getCentreX());   // AGULHA à esquerda, STROBE à direita
    else if (tuningPrev.contains (p)) passo (onTuningStep, -1);
    else if (tuningNext.contains (p) || tuningArea.contains (p)) passo (onTuningStep, 1);
    else if (refPrev.contains (p)) passo (onRefStep, -1);
    else if (refNext.contains (p)) passo (onRefStep, 1);
}

void TunerOverlay::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto r = getLocalBounds().reduced (16).toFloat();

    // Cabeçalho: título e os botões.
    auto top = r.removeFromTop (70.0f);
    g.setColour (fg);
    drawFitted (g, T ("AFINADOR"), top.removeFromLeft (230.0f), 56.0f, juce::Justification::centredLeft);
    auto botao = [&] (juce::Rectangle<float> b, const juce::String& text, bool lit)
    {
        g.setColour (lit ? colours::on : surface2);
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (lit ? onInk : fg);
        drawFitted (g, text, b.reduced (14.0f, 12.0f), b.getHeight() * 0.5f);
    };
    {
        // AGULHA | STROBE: as duas metades, a escolhida acesa.
        auto m = modeButton.toFloat();
        botao (m.removeFromLeft (m.getWidth() * 0.5f - 2.0f), T ("AGULHA"), ! strobe);
        m.removeFromLeft (4.0f);
        botao (m, T ("STROBE"), strobe);
    }
    botao (optionsButton.toFloat(), T ("OPÇÕES"), false);
    botao (muteButton.toFloat(), mudo ? T ("EM SILÊNCIO") : T ("SILENCIAR"), mudo);
    botao (offButton.toFloat(), T ("FECHAR"), false);

    // A afinação e o Lá (a calibração), com as setas.
    r.removeFromTop (10.0f);
    const auto nomes = tuner::tuningNames();
    for (auto [area, prev, next, rotulo, texto] : { std::tuple { tuningArea, tuningPrev, tuningNext, T ("AFINAÇÃO"),
                                                                 T (nomes[juce::jlimit (0, nomes.size() - 1, tuning)]) },
                                                    std::tuple { refArea, refPrev, refNext, T ("CALIBRAÇÃO"), ref } })
    {
        const auto inteira = area.getUnion (prev).getUnion (next).toFloat();
        g.setColour (surface);
        g.fillRoundedRectangle (inteira, 10.0f);
        for (auto [s, t] : { std::pair { prev, juce::String::fromUTF8 ("‹") }, std::pair { next, juce::String::fromUTF8 ("›") } })
        {
            g.setColour (surface2);
            g.fillRoundedRectangle (s.toFloat().reduced (4.0f), 8.0f);
            g.setColour (fg);
            drawFitted (g, t, s.toFloat().reduced (6.0f), s.getHeight() * 0.7f);
        }
        auto a = area.toFloat().reduced (10.0f, 4.0f);
        g.setColour (muted);
        g.setFont (mono (juce::jmin (13.0f, a.getHeight() * 0.32f)));
        g.drawText (rotulo, a.removeFromTop (a.getHeight() * 0.36f), juce::Justification::centred, false);
        g.setColour (fg);
        drawFitted (g, upper (texto), a, a.getHeight() * 0.9f);
    }

    const float c = cents, a = std::abs (c);
    const auto colour = ! reading.valid ? muted : a <= 3.0f ? colours::on : a <= 15.0f ? warn : lead;
    const auto meter = meterArea.toFloat();
    const auto cordasArea = stringsArea.toFloat();
    auto middle = r.withTop ((float) tuningArea.getBottom() + 8.0f).withBottom (cordasArea.getY() - 6.0f);

    // As cordas da afinação (da mais grave à 1.ª), a mais próxima acesa.
    const auto cordas = tuner::tuningStrings (tuning);
    if (! cordas.empty())
    {
        const float w = cordasArea.getWidth() / (float) cordas.size();
        for (size_t i = 0; i < cordas.size(); ++i)
        {
            const auto cel = juce::Rectangle<float> (cordasArea.getX() + w * (float) i, cordasArea.getY(), w, cordasArea.getHeight()).reduced (4.0f, 2.0f);
            const bool esta = reading.valid && reading.string == (int) (cordas.size() - i);
            g.setColour (esta ? colour.withAlpha (0.9f) : surface);
            g.fillRoundedRectangle (cel, 8.0f);
            g.setColour (esta ? onInk : muted);
            drawFitted (g, juce::String ((int) (cordas.size() - i)) + "  " + arp::noteName (cordas[i], true), cel.reduced (8.0f, 6.0f), cel.getHeight() * 0.6f);
        }
    }

    if (! reading.valid)
    {
        g.setColour (muted);
        drawFitted (g, T ("TOCA UMA CORDA"), middle.reduced (middle.getWidth() * 0.2f, middle.getHeight() * 0.3f), 90.0f);
    }
    else
    {
        // A nota, enorme; ao lado, a corda e a nota alvo, os cents e os Hz.
        auto info = middle.removeFromRight (middle.getWidth() * 0.34f);
        g.setColour (colour);
        drawFitted (g, arp::noteName (reading.midiNote, false), middle, middle.getHeight() * 0.95f);
        juce::String cText;
        // Perto da nota, com uma casa decimal (o estroboscópio é para os últimos cents).
        cText << (c >= 0.0f ? "+" : "") << (a < 10.0f ? decimal (c, 1) : juce::String (juce::roundToInt (c))) << " CENTS";
        const float h = juce::jmin (52.0f, info.getHeight() / 4.6f);
        auto line = [&] (const juce::String& text, float altura, juce::Colour col)
        {
            g.setColour (col);
            drawFitted (g, text, info.removeFromTop (altura), altura, juce::Justification::centredLeft);
        };
        info.removeFromTop (info.getHeight() * 0.08f);
        if (reading.string > 0)
            line (T ("{n}.ª CORDA").replace ("{n}", juce::String (reading.string)), h, fg);
        line (a <= 3.0f ? T ("AFINADO") : cText, h, colour);
        if (a <= 3.0f)
            line (cText, h * 0.6f, colour);
        line (T ("ALVO {nota} · {hz} HZ").replace ("{nota}", arp::noteName (reading.midiNote, true))
                                          .replace ("{hz}", decimal (reading.targetHz, 2)), h * 0.62f, muted);
        line (decimal (reading.hz, 2) + " HZ", h * 0.62f, muted);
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
        // Três faixas: a de cima a 1x (riscas largas), a do meio a 2x, a de baixo a 4x (riscas
        // estreitas): como as oitavas de um strobe, a de baixo mostra os últimos décimos de cent.
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (inner.toNearestInt());
        const float faixa = (inner.getHeight() - 8.0f) / 3.0f;
        const float largura = juce::jmax (24.0f, inner.getWidth() / 12.0f);
        for (int f = 0; f < 3; ++f)
        {
            const float mult = (float) (1 << f);           // 1, 2, 4
            const float risca = largura / mult;             // mais estreitas embaixo
            const auto band = juce::Rectangle<float> (inner.getX(), inner.getY() + (float) f * (faixa + 4.0f), inner.getWidth(), faixa);
            const float fase = phase * mult;                // em riscas
            const float offset = (fase - std::floor (fase)) * risca * 2.0f;
            g.setColour (reading.valid ? colour.withAlpha (0.85f - 0.15f * (float) f) : surface2);
            for (float x = band.getX() - risca * 2.0f + offset; x < band.getRight(); x += risca * 2.0f)
                g.fillRect (juce::Rectangle<float> (risca, band.getHeight()).withPosition (x, band.getY()));
        }
    }
    else
    {
        g.setColour (surface2);
        for (int k = -50; k <= 50; k += 10)
        {
            const float x = inner.getX() + inner.getWidth() * (float) (k + 50) / 100.0f;
            const float hh = k == 0 ? inner.getHeight() : inner.getHeight() * 0.45f;
            g.fillRect (juce::Rectangle<float> (k == 0 ? 4.0f : 2.0f, hh).withCentre ({ x, inner.getCentreY() }));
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

void EqTile::setBands (std::vector<juce::RangedAudioParameter*> p, juce::StringArray bandLabels, bool ten)
{
    if (active >= 0)
        params[(size_t) active]->endChangeGesture();
    active = -1;
    params = std::move (p);
    labels = std::move (bandLabels);
    values.assign (params.size(), 0.5f);
    tenBands = ten;
    repaint();
}

juce::Rectangle<float> EqTile::bandsButton() const
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float d = juce::jlimit (14.0f, 24.0f, r.getWidth() * 0.075f);
    if (r.getWidth() >= 210.0f)   // à esquerda da luz (ver drawLed), na linha do "AJUSTAR"
        return juce::Rectangle<float> (62.0f, 20.0f).withPosition (r.getRight() - d - 12.0f - 12.0f - 62.0f, r.getY() + 9.0f);
    // Num mosaico estreito não cabe ao lado do "AJUSTAR": fica na linha do título, à direita.
    auto top = getLocalBounds().toFloat().reduced (1.0f).reduced (16.0f, 10.0f);
    top.removeFromTop (18.0f);
    const auto linha = top.removeFromTop (juce::jmin (30.0f, top.getHeight() * 0.26f));
    return juce::Rectangle<float> (juce::jmin (46.0f, linha.getWidth() * 0.5f), 18.0f)
               .withPosition (linha.getRight() - juce::jmin (46.0f, linha.getWidth() * 0.5f), linha.getCentreY() - 9.0f);
}

void EqTile::setPos (int pos)
{
    pos = juce::jlimit (0, 2, pos);
    if (pos == eqPos)
        return;
    eqPos = pos;
    repaint();
}

juce::Rectangle<float> EqTile::posButton() const
{
    // Em baixo, a toda a largura menos o canto da tecla de atalho (na linha das fichas do amp ao
    // lado). Num mosaico baixo demais não há.
    if (onSetPos == nullptr || getHeight() < 150 || getWidth() < 130)
        return {};
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float w = juce::jmin (270.0f, r.getWidth() - (keyHint.isNotEmpty() ? 56.0f : 24.0f));
    return juce::Rectangle<float> (w, 22.0f).withPosition (r.getX() + 12.0f, r.getBottom() - 30.0f);
}

juce::Rectangle<float> EqTile::posSegment (int pos) const
{
    // Pela ordem do som: FRENTE (1), LOOP (0), POST (2).
    const auto b = posButton();
    const int lugar = pos == 1 ? 0 : pos == 0 ? 1 : 2;
    const float w = b.getWidth() / 3.0f;
    return { b.getX() + w * (float) lugar, b.getY(), w, b.getHeight() };
}

juce::Rectangle<float> EqTile::trackFor (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    r.removeFromTop (18.0f);   // o "AJUSTAR" do canto
    r.removeFromTop (juce::jmin (30.0f, r.getHeight() * 0.26f));
    if (! posButton().isEmpty())
        r.removeFromBottom (42.0f);   // as frequências e, por baixo delas, o interruptor (com a tecla ao lado)
    else
        r.removeFromBottom (keyHint.isNotEmpty() ? 26.0f : 14.0f);   // as frequências e, por baixo delas, a tecla
    const float w = r.getWidth() / (float) juce::jmax ((size_t) 1, params.size());
    return juce::Rectangle<float> (juce::jmin (12.0f, w * 0.45f), r.getHeight()).withCentre ({ r.getX() + w * ((float) i + 0.5f), r.getCentreY() });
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
    {
        auto linha = top.removeFromTop (juce::jmin (30.0f, top.getHeight() * 0.26f));
        if (onToggleBands != nullptr && ! locked && ! learning && bandsButton().getY() > linha.getY() - 4.0f)
            linha.removeFromRight (getLocalBounds().toFloat().getRight() - bandsButton().getX() - 12.0f);   // o botão 5 | 10 está nesta linha
        drawFitted (g, "EQ", linha, 30.0f);
    }

    // As frequências por baixo dos faders: cada uma só ocupa o espaço até aos vizinhos. Num
    // mosaico estreito, a letra encolhe (até 7 pontos) e "2,2K" passa a "2K2"; se nem assim
    // cabem, fica uma sim, uma não.
    const float passo = params.size() > 1 ? trackFor (1).getCentreX() - trackFor (0).getCentreX() : 60.0f;
    const bool curtas = passo < 26.0f;
    const float letra = juce::jlimit (7.0f, 9.5f, (passo - 2.0f) / (curtas ? 1.8f : 2.4f));
    auto etiqueta = [&] (int i)
    {
        const auto& l = labels[i];
        if (! curtas || ! l.containsChar (','))
            return lingua::atual() == lingua::Lingua::pt ? l : l.replaceCharacter (',', '.');   // "2,2K" em inglês é "2.2K"
        return l.upToFirstOccurrenceOf (",", false, false) + "K" + l.fromFirstOccurrenceOf (",", false, false).removeCharacters ("Kk");
    };

    for (int i = 0; i < (int) params.size(); ++i)
    {
        const auto t = trackFor (i);
        g.setColour (surface2);
        g.fillRoundedRectangle (t, 6.0f);
        g.setColour (muted);
        g.fillRect (juce::Rectangle<float> (juce::jmin (t.getWidth() + 10.0f, passo), 2.0f).withCentre (t.getCentre()));   // o meio: 0 dB
        const float y = t.getBottom() - t.getHeight() * juce::jlimit (0.0f, 1.0f, values[(size_t) i]);
        g.setColour (i == active ? fg : (on ? meter : meter.withAlpha (0.55f)));
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (t.getWidth() + 6.0f, passo - 2.0f), 11.0f).withCentre ({ t.getCentreX(), y }), 2.0f);
        if (passo < 15.0f && i % 2 == 1)
            continue;
        g.setColour (muted);
        g.setFont (mono (letra));
        g.drawFittedText (etiqueta (i), juce::Rectangle<float> (passo < 15.0f ? passo * 2.0f : passo, 12.0f)
                                           .withCentre ({ t.getCentreX(), t.getBottom() + 9.0f }).toNearestInt(),
                          juce::Justification::centred, 1, 0.8f);
    }

    if (onToggleBands != nullptr && ! locked && ! learning)
    {
        // "5 | 10": o número de bandas; o lado aceso é o de agora.
        const auto b = bandsButton();
        g.setColour (juce::Colours::black.withAlpha (onBandsButton ? 0.45f : 0.25f));
        g.fillRoundedRectangle (b, 6.0f);
        auto esq = b.withWidth (b.getWidth() * 0.42f), dir = b.withTrimmedLeft (b.getWidth() * 0.42f);
        g.setColour (fg.withAlpha (0.16f));
        g.fillRoundedRectangle ((tenBands ? dir : esq).reduced (2.0f), 4.0f);
        g.setFont (mono (10.5f));
        g.setColour (tenBands ? muted : fg);
        g.drawText ("5", esq, juce::Justification::centred);
        g.setColour (tenBands ? fg : muted);
        g.drawText ("10", dir, juce::Justification::centred);
    }

    if (const auto b = posButton(); ! b.isEmpty())
    {
        // "FRENTE | LOOP | POST": onde o EQ entra no som; a parte acesa é a de agora (com a cor da
        // etiqueta "EQ" na ficha do amp). No modo concerto e a aprender MIDI vê-se, mas não se mexe.
        g.setColour (juce::Colours::black.withAlpha (onPosButton ? 0.45f : 0.25f));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (corDaPosicaoDoEq (eqPos).withAlpha (0.55f));
        g.fillRoundedRectangle (posSegment (eqPos).reduced (2.0f), 4.0f);
        const float letra = juce::jlimit (8.5f, 10.5f, b.getWidth() / 3.0f / 6.2f);
        g.setFont (mono (letra));
        for (int pos : { 1, 0, 2 })
        {
            g.setColour (pos == eqPos ? fg : muted);
            g.drawFittedText (pos == 1 ? T ("FRENTE") : pos == 0 ? juce::String ("LOOP") : T ("POST"),
                              posSegment (pos).reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        }
    }
}

void EqTile::mouseDown (const juce::MouseEvent& e)
{
    if (locked)
        return;   // modo concerto: o volume e o EQ não se mexem sem querer
    onBandsButton = onToggleBands != nullptr && ! e.mods.isPopupMenu() && bandsButton().contains (e.position);
    onPosButton = ! onBandsButton && ! e.mods.isPopupMenu() && ! learning && posButton().contains (e.position);
    if (onBandsButton || onPosButton)
    {
        repaint();
        return;
    }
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
    if (onBandsButton)
    {
        onBandsButton = false;
        repaint();
        if (bandsButton().contains (e.position) && onToggleBands != nullptr)
            onToggleBands();
        return;
    }
    if (onPosButton)
    {
        onPosButton = false;
        repaint();
        if (onSetPos != nullptr)
            for (int pos = 0; pos < 3; ++pos)
                if (posSegment (pos).contains (e.position))
                    onSetPos (pos);
        return;
    }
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
    if (locked || bandsButton().contains (e.position) || posButton().contains (e.position))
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
    g.drawText (feito ? getButtonText() : T (getButtonText()), r, juce::Justification::centred);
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
    drawFitted (g, upper (T (title)), l.title, l.title.getHeight());

    if (isBool)
    {
        const bool on = param.getValue() > 0.5f;
        const auto pill = l.body.withSizeKeepingCentre (l.body.getWidth(), juce::jmin (l.body.getHeight(), 96.0f));
        g.setColour (on ? colours::on : (pressed ? surface2.brighter (0.1f) : surface2));
        g.fillRoundedRectangle (pill, 12.0f);
        g.setColour (on ? onInk : muted);
        drawFitted (g, on ? T ("LIGADO") : T ("DESLIGADO"), pill.reduced (12.0f, 8.0f), pill.getHeight() * 0.55f);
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
            drawFitted (g, upper (T (choice->choices[i])), a.reduced (12.0f, 4.0f), juce::jmin (30.0f, a.getHeight() * 0.62f));
        }
        return;
    }

    // Número: o valor em grande e um fader.
    g.setColour (fg);
    // As listas compridas (o destino do pedal) mostram-se como um número: o nome da opção traduz-se.
    auto text = dynamic_cast<juce::AudioParameterChoice*> (&param) != nullptr ? lingua::tenta (param.getCurrentValueAsText())
                                                                             : param.getCurrentValueAsText();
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
    drawFitted (g, feito ? text : T (text), r.reduced (18.0f, 10.0f), r.getHeight() * 0.5f);
}

// --- Painel de um efeito ---

EffectPanel::EffectPanel (BactoneProcessor& proc, juce::String t, juce::Colour c, const char* onParamId,
                          std::vector<Item> items, std::function<void (const juce::String&, juce::Component*)> midiMenu)
    : title (std::move (t)), accent (c)
{
    // Pinta o ecrã todo (fillAll): opaco, o Palco por baixo não se volta a pintar a cada
    // repintura do painel (passar o rato, rolar a lista, os medidores do Palco).
    setOpaque (true);
    back.onClick = [this] { if (onClose != nullptr) onClose(); };
    addAndMakeVisible (back);

    auto makeCard = [&] (const char* id, const char* name)
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (id));
        jassert (p != nullptr);
        auto card = std::make_unique<ParamCard> (*p, juce::String::fromUTF8 (name));
        const juce::String paramId (id);
        card->setTooltip (ajuda::parametro (paramId));
        card->onRightClick = [midiMenu, paramId] (juce::Component* comp) { midiMenu (paramId, comp); };
        addAndMakeVisible (*card);
        return card;
    };
    if (onParamId != nullptr)
        onCard = makeCard (onParamId, "Ligar / desligar");
    for (const auto& item : items)
        cards.push_back (makeCard (item.paramId, item.name));
}

void EffectPanel::setExtra (std::unique_ptr<juce::Component> c, std::function<void()> refreshExtra)
{
    extra = std::move (c);
    extraRefresh = std::move (refreshExtra);
    if (extra != nullptr)
        addAndMakeVisible (*extra);
    resized();
}

namespace
{
    // A curva do EQ paramétrico (o painel do PARAM EQ): a resposta de 20 Hz a 20 kHz, ±18 dB,
    // com linhas a 100 Hz, 1 kHz e 10 kHz e a 0 dB. Só se repinta quando um botão muda.
    class CurvaEq : public juce::Component
    {
    public:
        explicit CurvaEq (BactoneProcessor& p) : proc (p) {}

        void refresh()
        {
            const auto s = leitura();
            if (std::memcmp (&s, &atual, sizeof (s)) != 0 || ligadoAgora() != ligado)
            {
                atual = s;
                ligado = ligadoAgora();
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (colours::surface);
            g.fillRoundedRectangle (r, 10.0f);
            g.setColour (colours::line);
            g.drawRoundedRectangle (r, 10.0f, 1.0f);
            auto area = r.reduced (14.0f, 16.0f);
            g.setColour (colours::muted);
            g.setFont (display (17.0f));
            g.drawText (T ("CURVA"), area.removeFromTop (20.0f), juce::Justification::centred, false);
            area.removeFromTop (6.0f);
            constexpr double fMin = 20.0, fMax = 20000.0, dbMax = 18.0;
            auto xDe = [&] (double hz) { return area.getX() + (float) (std::log (hz / fMin) / std::log (fMax / fMin)) * area.getWidth(); };
            auto yDe = [&] (double db) { return area.getCentreY() - (float) (juce::jlimit (-dbMax, dbMax, db) / dbMax) * area.getHeight() * 0.5f; };
            g.setColour (colours::line);
            for (const double hz : { 100.0, 1000.0, 10000.0 })
                g.drawVerticalLine (juce::roundToInt (xDe (hz)), area.getY(), area.getBottom());
            g.drawHorizontalLine (juce::roundToInt (yDe (0.0)), area.getX(), area.getRight());
            juce::Path curva;
            const int pontos = juce::jmax (2, (int) area.getWidth());
            const double taxa = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
            for (int i = 0; i < pontos; ++i)
            {
                const double hz = fMin * std::pow (fMax / fMin, (double) i / (pontos - 1));
                const auto pt = juce::Point<float> (xDe (hz), yDe (fx::ParametricEq::responseDb (taxa, atual, hz)));
                if (i == 0)
                    curva.startNewSubPath (pt);
                else
                    curva.lineTo (pt);
            }
            g.setColour (ligado ? colours::on : colours::muted);
            g.strokePath (curva, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

    private:
        fx::ParametricEq::Settings leitura() const
        {
            auto v = [this] (const char* id) { return proc.params.getRawParameterValue (id)->load(); };
            fx::ParametricEq::Settings s;
            s.hpHz = v ("peq_hp"); s.lowHz = v ("peq_low_freq"); s.lowDb = v ("peq_low_gain");
            s.midHz = v ("peq_mid_freq"); s.midDb = v ("peq_mid_gain"); s.midQ = v ("peq_mid_q");
            s.highHz = v ("peq_high_freq"); s.highDb = v ("peq_high_gain"); s.lpHz = v ("peq_lp");
            return s;
        }
        bool ligadoAgora() const { return proc.params.getRawParameterValue ("peq_on")->load() > 0.5f; }

        BactoneProcessor& proc;
        fx::ParametricEq::Settings atual;
        bool ligado = false;
    };
}

void EffectPanel::setActions (std::vector<Action> newActions)
{
    actions = std::move (newActions);
    actionTiles.clear();
    for (size_t i = 0; i < actions.size(); ++i)
    {
        auto tile = std::make_unique<ActionTile> (actions[i].label());
        tile->feito = true;   // o texto de cada ação já vem na língua em uso
        tile->onClick = [this, i] { if (actions[i].run != nullptr) actions[i].run(); };
        addAndMakeVisible (*tile);
        actionTiles.push_back (std::move (tile));
    }
    resized();
}

void EffectPanel::refresh (const juce::String& learningId, const juce::StringArray& learnedIds)
{
    if (extraRefresh != nullptr)
        extraRefresh();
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
    drawFitted (g, T (title), titleArea.toFloat(), (float) titleArea.getHeight(), juce::Justification::centredLeft);
    if (! ajudaArea.isEmpty())
    {
        // O «?» da ajuda: um círculo discreto, com a cor do texto apagado.
        const auto c = ajudaArea.toFloat().reduced (2.0f);
        g.setColour (surface2);
        g.fillEllipse (c);
        g.setColour (muted);
        g.drawEllipse (c, 1.5f);
        g.setFont (display (c.getHeight() * 0.62f));
        g.drawText ("?", c, juce::Justification::centred, false);
    }
}

void EffectPanel::mouseUp (const juce::MouseEvent& e)
{
    if (! ajudaArea.isEmpty() && ajudaArea.expanded (8).contains (e.getPosition()))
        abreAjuda();
}

namespace
{
    // Letra para texto corrido (a ajuda): sem serifa, legível em tamanho pequeno.
    juce::Font letraCorrida (float h, bool negrito)
    {
       #if JUCE_LINUX
        const char* nome = "DejaVu Sans";
       #elif JUCE_MAC
        const char* nome = "Helvetica Neue";
       #else
        const char* nome = "Segoe UI";
       #endif
        return juce::Font (juce::FontOptions (nome, h, negrito ? juce::Font::bold : juce::Font::plain));
    }

    // A caixa da ajuda (v0.34): por cima do painel, com o texto do efeito e, por baixo, o que faz
    // cada botão. A letra encolhe até caber. Um toque em qualquer sítio fecha-a.
    class CaixaAjuda : public juce::Component
    {
    public:
        CaixaAjuda (juce::String t, juce::String texto, std::vector<std::pair<juce::String, juce::String>> botoes, juce::Colour c)
            : titulo (std::move (t)), corpo (std::move (texto)), linhas (std::move (botoes)), acento (c)
        {
            setWantsKeyboardFocus (false);
        }
        std::function<void()> onClose;

        void paint (juce::Graphics& g) override
        {
            g.fillAll (bg.withAlpha (0.82f));
            auto caixa = areaCaixa();
            constexpr float margemX = 24.0f, margemY = 18.0f, cabeca = 42.0f, rodape = 24.0f;
            const float largura = caixa.getWidth() - 2.0f * margemX;
            const float alturaMax = caixa.getHeight() - 2.0f * margemY - cabeca - rodape;

            // A maior letra (de 20 a 11 px) com que o texto todo cabe; a caixa fica só com a altura
            // do que leva. Um TextLayout por parágrafo (um «\n» dentro do texto baralha as cores).
            std::vector<juce::TextLayout> paragrafos;
            float alturaTodos = 0.0f;
            for (float h = 20.0f; h >= 11.0f; h -= 0.5f)
            {
                paragrafos.clear();
                alturaTodos = 0.0f;
                for (int k = -1; k < (int) linhas.size(); ++k)
                {
                    paragrafos.emplace_back();
                    paragrafos.back().createLayout (texto (h, k), largura);
                    alturaTodos += paragrafos.back().getHeight() + (k == -1 ? h * 0.7f : h * 0.12f);
                }
                if (alturaTodos <= alturaMax)
                    break;
            }
            const float alturaTexto = juce::jmin (alturaMax, alturaTodos);
            caixa = caixa.withSizeKeepingCentre (caixa.getWidth(), alturaTexto + 2.0f * margemY + cabeca + rodape);

            g.setColour (surface);
            g.fillRoundedRectangle (caixa, 14.0f);
            g.setColour (acento.withAlpha (0.8f));
            g.drawRoundedRectangle (caixa, 14.0f, 2.0f);
            auto dentro = caixa.reduced (margemX, margemY);
            g.setColour (acento);
            drawFitted (g, titulo, dentro.removeFromTop (34.0f), 30.0f, juce::Justification::centredLeft);
            dentro.removeFromTop (cabeca - 34.0f);
            auto fundo = dentro.removeFromBottom (rodape);
            g.setColour (muted);
            g.setFont (mono (13.0f));
            g.drawText (T ("TOCA PARA FECHAR"), fundo, juce::Justification::bottomRight, false);
            dentro = dentro.withHeight (alturaTexto);
            for (size_t k = 0; k < paragrafos.size(); ++k)
            {
                const float hp = paragrafos[k].getHeight();
                paragrafos[k].draw (g, dentro.removeFromTop (hp));
                dentro.removeFromTop (k == 0 ? 14.0f : 2.0f);
            }
        }

        void mouseUp (const juce::MouseEvent&) override
        {
            if (onClose != nullptr)
                onClose();
        }

    private:
        juce::Rectangle<float> areaCaixa() const
        {
            auto r = getLocalBounds().toFloat().reduced (24.0f, 20.0f);
            return r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 980.0f), r.getHeight());
        }

        // O parágrafo k: -1 é o texto do painel; os outros, «Nome  o que faz».
        juce::AttributedString texto (float h, int k) const
        {
            juce::AttributedString a;
            a.setWordWrap (juce::AttributedString::byWord);
            if (k < 0)
                a.append (corpo, letraCorrida (h * 1.08f, false), fg);
            else
            {
                a.append (linhas[(size_t) k].first, letraCorrida (h, true), acento);
                a.append ("  " + linhas[(size_t) k].second, letraCorrida (h, false), fg.withAlpha (0.88f));
            }
            return a;
        }

        juce::String titulo, corpo;
        std::vector<std::pair<juce::String, juce::String>> linhas;
        juce::Colour acento;
    };
}

void EffectPanel::setAjuda (const juce::String& chave)
{
    ajudaChave = ajuda::painel (chave).isNotEmpty() ? chave : juce::String();
    resized();
    repaint();
}

juce::StringArray EffectPanel::getParamIds() const
{
    juce::StringArray ids;
    if (onCard != nullptr)
        ids.add (onCard->learnId);
    for (auto& c : cards)
        ids.add (c->learnId);
    return ids;
}

void EffectPanel::abreAjuda()
{
    if (ajudaChave.isEmpty())
        return;
    std::vector<std::pair<juce::String, juce::String>> linhas;
    auto junta = [&] (const ParamCard* c)
    {
        const auto d = ajuda::parametro (c->learnId);
        if (d.isNotEmpty())
            linhas.push_back ({ T (c->getTitle()), d });
    };
    if (onCard != nullptr)
        junta (onCard.get());
    for (auto& c : cards)
        junta (c.get());
    auto caixa = std::make_unique<CaixaAjuda> (T (title), ajuda::painel (ajudaChave), std::move (linhas), accent);
    caixa->onClose = [this]
    {
        // Fecha depois de o clique acabar (a caixa é que o recebe).
        juce::Component::SafePointer<EffectPanel> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->fechaAjuda(); });
    };
    caixaAjuda = std::move (caixa);
    addAndMakeVisible (*caixaAjuda);
    caixaAjuda->setBounds (getLocalBounds());
    caixaAjuda->toFront (false);
}

void EffectPanel::fechaAjuda()
{
    caixaAjuda.reset();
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
    ajudaArea = {};
    if (ajudaChave.isNotEmpty())
    {
        const int lado = juce::jlimit (30, 46, top.getHeight() / 2);
        ajudaArea = top.removeFromRight (lado).withSizeKeepingCentre (lado, lado);
        top.removeFromRight (14);
    }
    titleArea = top;
    if (caixaAjuda != nullptr)
        caixaAjuda->setBounds (getLocalBounds());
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
    const int n = (int) cards.size() + (extra != nullptr ? 1 : 0);   // o quadro a mais conta como um parâmetro (o último)
    const int rowsNeeded = n > 6 ? 2 : 1;
    const int perRow = (n + rowsNeeded - 1) / rowsNeeded;
    const int rowHeight = (r.getHeight() - gap * (rowsNeeded - 1)) / rowsNeeded;
    const int colWidth = (r.getWidth() - gap * (perRow - 1)) / juce::jmax (1, perRow);
    for (int i = 0; i < n; ++i)
    {
        const int row = i / perRow, col = i % perRow;
        const juce::Rectangle<int> lugar (r.getX() + col * (colWidth + gap), r.getY() + row * (rowHeight + gap), colWidth, rowHeight);
        if (i < (int) cards.size())
            cards[(size_t) i]->setBounds (lugar);
        else if (extra != nullptr)
            extra->setBounds (lugar);
    }
}

// --- Painel da setlist ---

SetlistPanel::SetlistPanel (BactoneProcessor& p) : proc (p)
{
    // Pinta o ecrã todo (fillAll): opaco, o Palco por baixo não se volta a pintar a cada
    // repintura do painel (passar o rato, rolar a lista, os medidores do Palco).
    setOpaque (true);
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
    text << upper (lingua::nomeDePreset (names[row]));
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
    g.drawText (T ("PRESETS (UM CLIQUE JUNTA AO FIM)"), leftTitle, juce::Justification::centredLeft);
    g.drawText (T ("SETLIST (DUPLO CLIQUE: TOCAR)"), rightTitle, juce::Justification::centredLeft);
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
    combo->modelChip.onClick = [this] { openNamPanel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load())); };
    // As setas ‹ › do visor (e a roda do rato por cima dele): o modelo anterior ou o seguinte.
    combo->modelChip.onStep = [this] (int dir) { stepNamModel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()), dir); };
    combo->namNav.onAction = [this] (int acao) { namNavAction (acao); };
    // Clique direito no anterior ou no seguinte: MIDI learn (um botão da pedaleira muda de modelo).
    combo->namNav.onRightClick = [this] (int acao, juce::Component* c)
    {
        if (acao == NamNav::anterior || acao == NamNav::seguinte)
            midiMenu (acao == NamNav::seguinte ? "nam_next" : "nam_prev", c);
    };
    combo->irChip.onClick = [this] { showCabMenu(); };
    for (auto& k : combo->knobs)
        k->onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
    // O gate é um botão do amp: no mínimo fica desligado; rodado, liga-se.
    combo->gateKnob->onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
    combo->gateKnob->onChange = [this] { setParam ("gate_on", proc.params.getRawParameterValue ("gate_thresh")->load() > -79.5f ? 1.0f : 0.0f); };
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

    // O gate já não é um mosaico (é o botão GATE do amp); o mosaico fica, escondido, para o painel
    // e o MIDI aprendido.
    gateTile = &addPedal ("GATE", "gate_on");
    gateTile->keyHint = "Z";
    gateTile->setVisible (false);
    // Os pedais da v0.21 (depois do Gate, para não mudar as teclas dos outros).
    overdriveTile = &addPedal ("OVERDRIVE", "od_on");
    tremoloTile = &addPedal ("TREMOLO", "trem_on");
    phaserTile = &addPedal ("PHASER", "phaser_on");   // v0.23
    univibeTile = &addPedal ("UNIVIBE", "univibe_on");   // v0.25
    paramEqTile = &addPedal ("PARAM EQ", "peq_on");      // v0.25
    autoWahTile = &addPedal ("AUTO-WAH", "awah_on");     // v0.34
    pitchTile = &addPedal ("PITCH", "pitch_on");
    flangerTile = &addPedal ("FLANGER", "flanger_on");
    slicerTile = &addPedal ("SLICER", "slicer_on");
    tap.keyHint = juce::String::fromUTF8 ("ESPAÇO");
    tunerTile.keyHint = "X";

    tap.onClick = [this] { proc.tapTempo(); };
    tap.onAdjust = [this] { openPanel ("TAP"); };
    tunerTile.onAdjust = [this] { tunerAberto = true; };   // o ecrã inteiro (o painel está nas OPÇÕES)
    tunerTile.onClick = [this] { toggle ("tuner_on"); };
    tunerTile.learnId = "tuner_on";
    tunerTile.onRightClick = [this] (juce::Component* c) { midiMenu ("tuner_on", c); };
    tunerOverlay.onTurnOff = [this] { tunerAberto = false; };
    tunerOverlay.onMute = [this] { toggle ("tuner_on"); };
    tunerOverlay.onOptions = [this] { tunerAberto = false; openPanel ("AFINADOR"); };
    tunerOverlay.onStrobeChanged = [this] (bool s) { proc.params.state.setProperty ("afinadorEstrobo", s, nullptr); };
    // A afinação (dá a volta) e o Lá (430 a 450 Hz), com as setas do ecrã inteiro (v0.34).
    tunerOverlay.onTuningStep = [this] (int d)
    {
        const int n = tuner::tuningNames().size();
        const int agora = (int) proc.params.getRawParameterValue ("tuner_tuning")->load();
        setParam ("tuner_tuning", (float) (((agora + d) % n + n) % n));
    };
    tunerOverlay.onRefStep = [this] (int d)
    {
        const int agora = (int) proc.params.getRawParameterValue ("tuner_ref")->load();
        setParam ("tuner_ref", (float) juce::jlimit (0, 20, agora + d));
    };
    addChildComponent (tunerOverlay);
    output = std::make_unique<OutputTile> (*dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter ("master")));
    output->learnId = "master";
    output->onRightClick = [this] (juce::Component* c) { midiMenu ("master", c); };
    // EQ: as bandas do EQ gráfico, 5 ou 10 (os botões de tom do amp estão no painel de cada canal).
    eq = std::make_unique<EqTile> (std::vector<juce::RangedAudioParameter*> {}, juce::StringArray {});
    eqTen = ! eqTenBands();   // obriga o primeiro update a pôr as bandas
    eq->onToggleBands = [this]
    {
        auto* p = proc.params.getParameter ("geq_bands");
        p->beginChangeGesture();
        p->setValueNotifyingHost (eqTenBands() ? 0.0f : 1.0f);
        p->endChangeGesture();
        syncEqBands();
    };
    syncEqBands();
    eq->onSetPos = [this] (int pos) { setParam ("geq_pos", (float) pos); };
    eq->longPress = false;   // segurar um fader não abre o painel (só o "AJUSTAR")
    eq->onAdjust = [this] { openPanel ("EQ"); };
    eq->learnId = "geq_on";
    eq->onRightClick = [this] (juce::Component* c) { midiMenu ("geq_on", c); };
    for (auto* c : std::initializer_list<juce::Component*> { &tap, &tunerTile, output.get(), eq.get() })
        addAndMakeVisible (c);

    // As teclas de atalho (ver teclaDe e handleKey), escritas no canto de cada mosaico.
    for (const auto& z : disposicao::zonas())
        for (auto* id : z.mosaicos)
            if (const auto tecla = teclaDe (id); tecla != 0)
                if (auto* tile = tileFor (id))
                    tile->keyHint = juce::String::charToString (tecla);
    if (octaverTile != nullptr)
        octaverTile->keyHint << juce::String::fromUTF8 (" · 4 5 6");   // as três teclas, a segurar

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
    styleButton.onClick = [this] { showStyleMenu(); };
    styleTopButton.onClick = [this] { showMenu (styleMenu(), &styleTopButton); };
    addAndMakeVisible (styleTopButton);
    // As setas dos temas, dos dois lados do Estilo: o anterior e o seguinte num clique (v0.33).
    temaAntes.onClick = [this] { stepTheme (-1); };
    temaDepois.onClick = [this] { stepTheme (1); };
    temaAntes.setTooltip (T ("Tema anterior"));
    temaDepois.setTooltip (T ("Tema seguinte"));
    addAndMakeVisible (temaAntes);
    addAndMakeVisible (temaDepois);
    doneButton.onClick = [this] { setEditMode (false); };
    resetButton.onClick = [this]
    {
        juce::Component::SafePointer<StageView> safe (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOkCancel (
                                          juce::MessageBoxIconType::QuestionIcon, T ("Repor o Palco"),
                                          T ("Voltar à disposição, às cores e ao tema de origem?"),
                                          T ("Repor"), T ("Cancelar"), this),
                                      [safe] (int escolha) { if (safe != nullptr && escolha == 1) safe->resetLayout(); });
    };
    addAndMakeVisible (editButton);
    updateButton.onClick = [this] { abreAtualizacao(); };
    addChildComponent (updateButton);
    audioButton.onClick = [this] { if (audioSettingsAction != nullptr) audioSettingsAction(); };
    addChildComponent (audioButton);   // só aparece com a ação (no programa)
    guiaButton.onClick = [this] { openChecklist(); };
    addChildComponent (guiaButton);    // só no programa (ver estadoDaPlaca)
    for (auto* b : { &hiddenButton, &themeButton, &styleButton, &resetButton, &doneButton })
        addChildComponent (b);

    // As filas de pedais: o "+ PEDAL" no fim de cada uma e o × em cada pedal. Criados depois dos
    // mosaicos, ficam por cima deles (e por baixo dos painéis, que se abrem depois).
    for (int c = 0; c < 2; ++c)
    {
        addPedalButtons[(size_t) c] = std::make_unique<SmallButton> ("+ PEDAL", false);
        addPedalButtons[(size_t) c]->onClick = [this, c] { showAddPedalMenu (c); };
        addChildComponent (*addPedalButtons[(size_t) c]);
    }
    for (const char* id : { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "BOOST", "PHASER", "UNIVIBE", "AUTO-WAH", "PITCH", "PARAM EQ", "CHORUS",
                            "TREMOLO", "FLANGER", "SLICER", "DELAY", "REVERB" })   // o EQ não: está na linha do amp
    {
        auto botao = std::make_unique<SmallButton> (juce::String::fromUTF8 ("×"), true);
        const juce::String pedal (id);
        botao->onClick = [this, pedal] { removePedal (pedal); };
        addChildComponent (*botao);
        removePedalButtons.push_back ({ pedal, std::move (botao) });
    }

    // Arrastar um pedal da cadeia muda-o de lugar (e a ordem do som).
    for (const char* id : { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "BOOST", "PHASER", "UNIVIBE", "AUTO-WAH", "PITCH", "PARAM EQ", "CHORUS",
                            "TREMOLO", "FLANGER", "SLICER", "DELAY", "REVERB" })
        if (auto* t = tileFor (id))
        {
            const juce::String pedal (id);
            t->onArrasta = [this, pedal] (juce::Point<int> ponto, int fase) { arrastaPedal (pedal, ponto, fase); };
        }

    layout = disposicao::Disposicao::le (layoutFile);
    layout.estilo = "pedaleira";   // abre sempre na Pedaleira (pedido do utilizador, v0.30); muda-se no Estilo
    trazOrdemDoSom();   // a ordem do som (o estado, o preset) manda nos mosaicos
    applyLayout (false);
}

PedalTile& StageView::addPedal (const char* name, const char* paramId, const char* title)
{
    const auto texto = juce::String::fromUTF8 (title != nullptr ? title : name);
    std::unique_ptr<PedalTile> tile;
    if (juce::String (name) == "OCTAVER")
    {
        // O Octaver tem as três teclas: a oitava abaixo, o corte do som direto e a oitava acima.
        auto oct = std::make_unique<OctaverTile> (texto);
        octaverTile = oct.get();
        oct->onKey = [this] (int key, bool pressedNow) { octaverKey (key, pressedNow); };
        oct->onKeyRightClick = [this] (int key, juce::Component* c)
        {
            midiMenu (key == OctaverTile::down ? "oct_on" : key == OctaverTile::cut ? "oct_cut_on" : "oct_up_on", c);
        };
        tile = std::move (oct);
    }
    else
        tile = std::make_unique<PedalTile> (texto);
    const juce::String id (paramId);
    if (id.isNotEmpty())
    {
        tile->onClick = [this, id] { toggle (id.toRawUTF8()); };
        tile->learnId = id;
        tile->onRightClick = [this, id] (juce::Component* c) { midiMenu (id, c); };
    }
    const juce::String key = juce::String::fromUTF8 (name);
    chavesDosPedais.add (key);
    tile->onAdjust = [this, key] { openPanel (key); };
    addAndMakeVisible (*tile);
    pedals.push_back (std::move (tile));
    return *pedals.back();
}

void StageView::octaverKey (int key, bool pressedNow)
{
    if (key < 0 || key > 2)
        return;
    static const char* const ids[] = { "oct_on", "oct_cut_on", "oct_up_on" };
    const char* id = ids[key];
    auto ligado = [this] (const char* p) { return proc.params.getRawParameterValue (p)->load() > 0.5f; };
    // O corte só soa enquanto se segura; as oitavas, conforme a escolha no painel (0: Segurar).
    const bool segurar = key == OctaverTile::cut
                         || proc.params.getRawParameterValue (key == OctaverTile::down ? "oct_down_key" : "oct_up_key")->load() < 0.5f;
    if (segurar)
    {
        if (pressedNow)
        {
            octaverBefore[(size_t) key] = ligado (id);
            setParam (id, 1.0f);
        }
        else
            setParam (id, octaverBefore[(size_t) key] ? 1.0f : 0.0f);
    }
    else if (pressedNow)
        toggle (id);
    if (octaverTile != nullptr)
        octaverTile->setKeys (ligado ("oct_on"), ligado ("oct_cut_on"), ligado ("oct_up_on"));
}

void StageView::checkHeldKeys (const std::function<bool (int keyCode)>& isDown)
{
    for (int k = 0; k < 3; ++k)
        if (octaverKeyHeld[(size_t) k] && ! isDown ('4' + k))
        {
            octaverKeyHeld[(size_t) k] = false;
            octaverKey (k, false);
        }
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
    menu.addItem (saveCurrent, current.isEmpty() ? T ("Guardar") : T ("Guardar «{nome}»").replace ("{nome}", lingua::nomeDePreset (current)),
                  current.isNotEmpty() && proc.isPresetModified());
    menu.addItem (saveAs, T ("Guardar como…"));
    menu.addItem (midiOut, T ("MIDI para fora…"));
    menu.addSeparator();
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, juce::String (i + 1) + ". " + lingua::nomeDePreset (names[i]), true, names[i] == current);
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

    primeiraVezFora.reset();
    // A lista "Ligar a guitarra" (só no programa): abre-se sozinha quando faz falta.
    if (estadoDaPlaca != nullptr)
        verificaPrimeiraVez ((double) (juce::Time::getMillisecondCounter() - arranque) * 0.001);

    // Um preset (ou a DAW) com outra ordem de pedais: os mosaicos passam a essa ordem.
    if (! editing && arrastoId.isEmpty() && trazOrdemDoSom())
        applyLayout (true);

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
            arpDetail << T ("à escuta") << " " << arpStatus.attacks << "/" << arpStatus.attacksNeeded;
    }
    const auto loopState = proc.looper.getState();
    using LoopState = loop::Looper::State;
    const juce::String loopTexts[] = { T ("vazio"), T ("a gravar"), T ("a tocar"), T ("a sobrepor"), T ("parado") };

    const std::vector<std::pair<const char*, juce::String>> details = {
        { "comp_on",   compressorMeter() },   // a redução de ganho (v0.25)
        { "oct_on",    T (choiceName ("oct_mode")) },
        { "fuzz_on",   {} },
        { "boost_on",  T (choiceName ("boost_type")) },   // o tipo: Limpo, Médios, Agudos, Gordo ou Quente
        { "delay_on",  (choiceName ("delay_voice") == "Digital" ? juce::String() : T (choiceName ("delay_voice")) + juce::String::fromUTF8 (" · "))
                         + (choiceName ("delay_sync").startsWith ("Livre") ? juce::String() : T (choiceName ("delay_sync")) + juce::String::fromUTF8 (" · ")) + juce::String (juce::roundToInt (proc.getDelayMs())) + " ms"
                         + (choiceName ("delay_mode") == "Ping-pong" ? juce::String::fromUTF8 (" · ping-pong") : juce::String()) },
        { "reverb_on", T (choiceName ("reverb_type"))
                         + (proc.params.getRawParameterValue ("reverb_hold")->load() > 0.5f ? juce::String::fromUTF8 (" · ") + T ("HOLD") : juce::String()) },
        { "chorus_on", {} },
        { "synth_on",  T (choiceName ("synth_wave")) },
        { "arp_on",    arpDetail },
    };
    for (size_t i = 0; i < details.size(); ++i)
        pedals[i]->set (isOn (details[i].first), details[i].second);
    if (octaverTile != nullptr)
        octaverTile->setKeys (isOn ("oct_on"), isOn ("oct_cut_on"), isOn ("oct_up_on"));
    looperTile->set (loopState == LoopState::recording || loopState == LoopState::playing || loopState == LoopState::overdubbing,
                     loopTexts[(int) loopState] + (proc.looper.getLengthSeconds() > 0.0
                         ? " · " + juce::String (proc.looper.getLengthSeconds(), 1) + " s" : juce::String()));
    gateTile->set (isOn ("gate_on"), {});
    {
        // A voz: Suave, Médios, Transparente, Clássico ou Corte duro (no mosaico só «Duro», que cabe).
        const auto voz = choiceName ("od_voice");
        overdriveTile->set (isOn ("od_on"), T (voz == "Corte duro" ? juce::String ("Duro") : voz));
    }
    // Livre: a Velocidade em Hz; a tempo: a figura. A onda só aparece se não for a suave.
    phaserTile->set (isOn ("phaser_on"), decimal (value ("phaser_rate"), 1) + " Hz");
    univibeTile->set (isOn ("univibe_on"), T (choiceName ("univibe_mode")) + juce::String::fromUTF8 (" · ") + decimal (value ("univibe_rate"), 1) + " Hz");
    // v0.34: o Auto-wah diz o sentido e a frequência base (e PB no passa-baixo); o Pitch o intervalo; o Flanger a velocidade (ou a
    // figura) e o Slicer a divisão e o padrão.
    autoWahTile->set (isOn ("awah_on"), T (choiceName ("awah_dir")) + juce::String::fromUTF8 (" · ") + juce::String (juce::roundToInt (value ("awah_freq"))) + " Hz"
                                        + (value ("awah_type") > 0.5f ? juce::String::fromUTF8 (" · ") + T ("PB") : juce::String()));
    {
        const int st = (int) std::round (value ("pitch_semi"));
        const float ct = value ("pitch_cents");
        juce::String texto = (st > 0 ? "+" : "") + juce::String (st) + " st";
        if (std::abs (ct) >= 0.5f)
            texto << " " << (ct > 0.0f ? "+" : "") << juce::String (juce::roundToInt (ct)) << " ct";
        pitchTile->set (isOn ("pitch_on"), texto);
    }
    flangerTile->set (isOn ("flanger_on"), value ("flanger_sync") < 0.5f ? decimal (value ("flanger_rate"), 2) + " Hz"
                                                                              : T (choiceName ("flanger_sync")));
    slicerTile->set (isOn ("slicer_on"), T (choiceName ("slicer_div")) + juce::String::fromUTF8 (" · ") + T (choiceName ("slicer_pattern")));
    {
        // O EQ paramétrico: os três ganhos (graves / médios / agudos), ou "plano".
        const float g[] = { value ("peq_low_gain"), value ("peq_mid_gain"), value ("peq_high_gain") };
        const bool plano = std::abs (g[0]) < 0.05f && std::abs (g[1]) < 0.05f && std::abs (g[2]) < 0.05f
                           && value ("peq_hp") <= fx::ParametricEq::hpOff + 0.5f && value ("peq_lp") >= fx::ParametricEq::lpOff - 1.0f;
        juce::String texto;
        if (plano)
            texto = T ("plano");
        else
            for (int b = 0; b < 3; ++b)
                texto << (b > 0 ? " / " : "") << (g[b] > 0.05f ? "+" : "") << decimal (g[b], 1);
        paramEqTile->set (isOn ("peq_on"), plano ? texto : texto + " dB");
    }
    tremoloTile->set (isOn ("trem_on"), (choiceName ("trem_sync").startsWith ("Livre")
                                             ? decimal (value ("trem_rate"), 1) + " Hz"
                                             : T (choiceName ("trem_sync")))
                                         + (choiceName ("trem_wave") == "Suave" ? juce::String() : juce::String::fromUTF8 (" · ") + T (choiceName ("trem_wave")).toLowerCase()));
    if (const bool apagado = ! isOn ("gate_on"); apagado != combo->gateKnob->apagado)
    {
        combo->gateKnob->apagado = apagado;
        combo->gateKnob->repaint();
    }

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
    const bool showTuner = tunerAberto && ! isPanelOpen() && ! editing;
    if (showTuner != tunerOverlay.isVisible())
    {
        tunerOverlay.setVisible (showTuner);
        if (showTuner)
            tunerOverlay.toFront (false);
    }
    tunerOverlay.setFps (layout.poupanca ? 30 : 60);
    if (showTuner)
        tunerOverlay.set (tunerReading, (int) proc.params.getRawParameterValue ("tuner_tuning")->load(), lingua::tenta (choiceName ("tuner_ref")),
                          (bool) proc.params.state.getProperty ("afinadorEstrobo", false), isOn ("tuner_on"));
    output->set (value ("master"));
    output->setMeter (juce::Decibels::gainToDecibels (proc.takeOutputPeak(), -100.0f), proc.takeLimiterHits() > 0);

    // Os gatilhos do MIDI (um botão da pedaleira aprendido): o modelo seguinte ou o anterior.
    for (const auto& [id, dir] : { std::pair<const char*, int> { "nam_next", 1 }, { "nam_prev", -1 } })
        if (proc.params.getRawParameterValue (id)->load() > 0.5f)
        {
            setParam (id, 0.0f);
            if (proc.getMidiLearnTarget() != id)   // a aprender, o primeiro toque só fica aprendido
                stepNamModel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()), dir);
        }

    // A linha do áudio, duas vezes por segundo.
    if (++audioStatsTick % 10 == 1)
    {
        mostraVersaoNova (verificaVersao.haNova() && ! editing && ! concert);
        const auto c = proc.getCarga();
        const auto ponto = juce::String::fromUTF8 (" · ");
        juce::String t;
        if (c.taxa > 0.0 && c.bloco > 0)
        {
            const int pico = juce::roundToInt (juce::jmax (c.media, c.pico) * 100.0f);
            if (cpuArea.isEmpty())   // com o medidor à vista, o CPU já lá está
            {
                t << "CPU " << pico << " %" << ponto;
                if (layout.poupanca)
                    t << T ("poupança") << ponto;
            }
            notaCarga (juce::jmax (c.media, c.pico));
            t << juce::String (c.taxa / 1000.0, c.taxa == std::floor (c.taxa / 1000.0) * 1000.0 ? 0 : 1) << " kHz"
              << ponto << c.bloco;
            if (deviceLatency != nullptr)
            {
                const double ms = 1000.0 * (deviceLatency() + proc.getLatencySamples()) / c.taxa;
                if (ms > 0.0)
                    t << ponto << decimal (ms, 1) << " ms";
            }
            if (c.estouros != audioEstouros)   // falhas novas: fica o aviso uns 10 s (e no registo)
            {
                audioAlertaAte = audioStatsTick + 200;
                registo::escreve ("Falhas de audio: " + juce::String (c.estouros) + " (CPU " + juce::String (pico) + " %, "
                                  + juce::String (c.taxa, 0) + " Hz, bloco " + juce::String (c.bloco) + ")");
            }
            audioEstouros = c.estouros;
            if (c.estouros > 0)
                t << ponto << c.estouros << " " << (c.estouros == 1 ? T ("FALHA") : T ("FALHAS"));
            const bool alerta = pico >= 80 || audioStatsTick < audioAlertaAte;
            const float carga = juce::jmax (c.media, c.pico);
            if (t != audioStats || alerta != audioStatsAlert || std::abs (carga - cpuPico) > 0.004f || c.estouros != cpuFalhas)
            {
                audioStats = t;
                audioStatsAlert = alerta;
                cpuPico = carga;
                cpuFalhas = c.estouros;
                repaint (statsArea);
                repaint (cpuArea);
            }
        }
    }

    // Medidor de entrada: cai devagar e sobe logo, como o de saída; o aviso fica ~1,5 s.
    {
        const float db = juce::jmax (juce::Decibels::gainToDecibels (proc.takeInputPeak(), -100.0f), inputDb - 1.2f);
        const int clipFrames = proc.takeInputClips() > 0 ? 30 : juce::jmax (0, inputClipFrames - 1);
        if (std::abs (db - inputDb) > 0.05f || (clipFrames > 0) != (inputClipFrames > 0))
            repaint (inputArea);
        inputDb = db;
        inputClipFrames = clipFrames;
    }
    syncEqBands();
    if (const auto ruido = proc.takeLearnedNoise())
    {
        // Acabou de medir o ruído: o limiar fica acima do pico dele, o gate liga-se e, se há
        // zumbido da corrente, liga-se o filtro certo (sem zumbido, o filtro fica como estava).
        gateLearnedDb = ruido->ruidoDb;
        gateLearnedHum = ruido->zumbidoHz;
        setParam ("gate_thresh", juce::jlimit (-80.0f, -20.0f, fx::NoiseGate::suggestedThreshold (ruido->ruidoDb,
                      proc.params.getRawParameterValue ("gate_range")->load(), proc.params.getRawParameterValue ("gate_ratio")->load())));
        setParam ("gate_on", 1.0f);
        if (ruido->zumbidoHz != 0)
            setParam ("hum", ruido->zumbidoHz == 50 ? 1.0f : 2.0f);
    }
    std::vector<float> bands;
    if (eqTen)
        for (auto* id : BactoneProcessor::graphicEq10Ids)
            bands.push_back (proc.params.getParameter (id)->getValue());
    else
        for (auto* id : BactoneProcessor::graphicEqIds)
            bands.push_back (proc.params.getParameter (id)->getValue());
    eq->set (bands, isOn ("geq_on"));
    {
        const int eqPos = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("geq_pos")->load());
        eq->setPos (eqPos);
        if (combo != nullptr)
            combo->setEqPos (eqPos);
    }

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

    for (auto* k : { combo->knobs[0].get(), combo->knobs[1].get(), combo->knobs[2].get(), combo->knobs[3].get(),
                     combo->knobs[4].get(), combo->gateKnob.get() })   // e nos botões do amp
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
    if (namPanel != nullptr)
        namPanel->refresh();

    abButton.setButtonText (proc.getABSlot() == 0 ? "Som A" : "Som B");   // em português: traduz-se ao pintar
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
        status << (preset.isEmpty() ? T ("SEM PRESET") : upper (lingua::nomeDePreset (preset)));
        const int next = index < 0 ? 0 : index + 1;
        status << "   " << (next < list.size() ? T ("SEGUINTE:") + " " + upper (lingua::nomeDePreset (list[next])) : T ("(FIM)"));
    }
    else
        status = preset.isEmpty() ? T ("SEM PRESET") : "PRESET: " + upper (lingua::nomeDePreset (preset));
    if (proc.isPresetModified())
        status << "   " << T ("*MODIFICADO*");
    if (recordText.isNotEmpty())
        status << "   " << recordText;
    if (editing)
        status = T ("ARRASTA PARA MOVER · BORDAS: TAMANHO · ×: ESCONDER · ●: COR");
    if (status != statusText)
    {
        statusText = status;
        repaint (statusArea);
    }
}

juce::String versaoDoPrograma()
{
   #ifndef TONEDRAW_COMMIT
    #define TONEDRAW_COMMIT ""
   #endif
    // __DATE__ é "Nov 28 2026" (em inglês): passa a 28/11/2026. Nos dias 1 a 9 vem com dois
    // espaços ("Dec  1 2026"): os vazios saem da lista.
    const juce::String data (__DATE__);
    const juce::StringArray meses { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    auto partes = juce::StringArray::fromTokens (data, " ", "");
    partes.removeEmptyStrings();
    juce::String quando = data;
    if (partes.size() == 3)
        quando = juce::String (partes[1].getIntValue()).paddedLeft ('0', 2) + "/"
                 + juce::String (meses.indexOf (partes[0]) + 1).paddedLeft ('0', 2) + "/" + partes[2];
    juce::String texto (JucePlugin_VersionString);
    if (texto.endsWith (".0"))
        texto = texto.dropLastCharacters (2);
    texto << juce::String::fromUTF8 (" · ") << quando;
    if (juce::String (TONEDRAW_COMMIT).isNotEmpty())
        texto << juce::String::fromUTF8 (" · ") << TONEDRAW_COMMIT;
    return texto;
}

namespace
{
    // O ladrilho do fundo: velcro (laçadas miúdas, ao acaso) ou veios de madeira (linhas compridas
    // e onduladas). Subtil: só uns pontos acima e abaixo da cor do fundo.
    juce::Image fazTextura (tema::Textura qual, juce::Colour base)
    {
        juce::Random acaso (qual == tema::Textura::velcro ? 7 : 11);
        if (qual == tema::Textura::velcro)
        {
            juce::Image img (juce::Image::RGB, 96, 96, false, juce::SoftwareImageType());
            juce::Graphics g (img);
            g.fillAll (base);
            for (int i = 0; i < 900; ++i)
            {
                const float x = acaso.nextFloat() * 96.0f, y = acaso.nextFloat() * 96.0f;
                const bool claro = acaso.nextBool();
                g.setColour (claro ? juce::Colours::white.withAlpha (0.035f + 0.03f * acaso.nextFloat())
                                   : juce::Colours::black.withAlpha (0.18f + 0.15f * acaso.nextFloat()));
                const float a = acaso.nextFloat() * juce::MathConstants<float>::pi;
                const float l = 1.5f + 2.5f * acaso.nextFloat();
                g.drawLine (x, y, x + l * std::cos (a), y + l * std::sin (a), 1.0f);
            }
            return img;
        }
        juce::Image img (juce::Image::RGB, 480, 120, false, juce::SoftwareImageType());
        juce::Graphics g (img);
        g.fillAll (base);
        for (int i = 0; i < 70; ++i)
        {
            const float y0 = acaso.nextFloat() * 120.0f, amp = 1.0f + 3.0f * acaso.nextFloat(), fase = acaso.nextFloat() * 6.28f;
            juce::Path veio;
            veio.startNewSubPath (0.0f, y0);
            for (float x = 8.0f; x <= 480.0f; x += 8.0f)   // um ciclo inteiro na largura: o ladrilho emenda
                veio.lineTo (x, y0 + amp * std::sin (fase + x / 480.0f * juce::MathConstants<float>::twoPi));
            const bool claro = acaso.nextFloat() < 0.4f;
            g.setColour (claro ? juce::Colour (0xffc08a5a).withAlpha (0.05f + 0.05f * acaso.nextFloat())
                               : juce::Colours::black.withAlpha (0.12f + 0.12f * acaso.nextFloat()));
            g.strokePath (veio, juce::PathStrokeType (0.8f + 1.6f * acaso.nextFloat()));
            g.strokePath (veio, juce::PathStrokeType (0.8f), juce::AffineTransform::translation (0.0f, y0 > 60.0f ? -120.0f : 120.0f));
        }
        return img;
    }
}

void StageView::paint (juce::Graphics& g)
{
    // Os mosaicos pintam-se a seguir, nesta mesma passagem: ficam também com o tema desta janela.
    garanteTema();
    g.fillAll (fundo);

    // O desenho do fundo (velcro, veios de madeira), num ladrilho guardado.
    if (const auto textura = tema::atual().textura; textura != tema::Textura::nenhuma)
    {
        if (texturaDe != colours::temaAtual)
        {
            texturaFundo = fazTextura (textura, fundo);
            texturaDe = colours::temaAtual;
        }
        g.setTiledImageFill (texturaFundo, 0, 0, 1.0f);
        g.fillAll();
    }

    // O fundo de cada zona e a sombra dos cartões, por baixo de tudo.
    if (! zona.isTransparent())
    {
        for (size_t k = 0; k < zoneTitles.size() && k < zoneIds.size(); ++k)
        {
            const auto& id = zoneIds[k];
            auto area = zoneTitles[k].first;
            for (size_t i = 0; i < layout.filas.size(); ++i)
                if (layout.filas[i].zona == id)
                {
                    if (cadeiaDe (id) >= 0 && i < geometry.size() && ! emPedaleira)
                        area = area.getUnion (geometry[i].area);
                    for (const auto& m : layout.filas[i].mosaicos)
                        if (auto* t = tileFor (m.id); t != nullptr && t->isVisible())
                            area = area.getUnion (t->getBounds());
                }
            if (cadeiaDe (id) >= 0)
            {
                const auto& cad = cadeias[(size_t) cadeiaDe (id)];
                if (! cad.fonte.isEmpty()) area = area.getUnion (cad.fonte);
                for (const auto& lugar : lugaresLivres)
                    if (lugar.getY() < area.getBottom() && lugar.getBottom() > area.getY() && lugar.getX() >= area.getX() - 4)
                        area = area.getUnion (lugar);
            }
            const auto r = area.toFloat().expanded (6.0f, 5.0f);
            g.setColour (zona);
            g.fillRoundedRectangle (r, 12.0f);
            if (tema::atual().zonasFundas)
            {
                // Afundada: uma sombra por dentro, mais forte em cima e à esquerda, e uma luz em baixo.
                g.saveState();
                juce::Path forma;
                forma.addRoundedRectangle (r, 12.0f);
                g.reduceClipRegion (forma);
                for (int i = 0; i < 6; ++i)
                {
                    g.setColour (juce::Colours::black.withAlpha (0.13f));
                    g.drawRoundedRectangle (r.translated (2.0f, 3.0f).expanded ((float) (5 - i)), 12.0f + (float) (5 - i), 2.0f);
                }
                g.restoreState();
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                g.drawLine (r.getX() + 12.0f, r.getBottom() + 0.5f, r.getRight() - 12.0f, r.getBottom() + 0.5f, 1.0f);
            }
            if (tintaZonas > 0.0f && cadeiaDe (id) >= 0)
            {
                g.setColour (corDoCabo (cadeiaDe (id)).withAlpha (tintaZonas));
                g.fillRoundedRectangle (r, 12.0f);
                g.setColour (corDoCabo (cadeiaDe (id)).withAlpha (tintaZonas * 5.0f));
            }
            else
                g.setColour (zonaLinha);
            g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
        }
    }
    if (sombraCartoes > 0.0f)
        for (auto* filho : getChildren())
            if (auto* t = dynamic_cast<Tile*> (filho); t != nullptr && t->isVisible())
            {
                const auto r = t->getBounds().toFloat().reduced (1.0f);
                for (int i = 1; i <= 4; ++i)
                {
                    g.setColour (juce::Colours::black.withAlpha (sombraCartoes * 0.22f));
                    g.fillRoundedRectangle (r.translated (0.0f, (float) i * 1.2f).expanded ((float) i * 0.8f), raioCartao + (float) i);
                }
            }

    g.setOpacity (1.0f);   // o drawImage do logótipo usa a opacidade da última cor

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
        // A versão, pequena, à direita do logótipo, rente à linha de baixo das letras.
        g.setColour (mutFundo.withAlpha (0.8f));
        g.setFont (mono (10.5f));
        g.drawText (versaoDoPrograma(), header.withLeft (area.getRight() + 12).withTrimmedBottom (header.getHeight() / 5),
                    juce::Justification::bottomLeft, true);
    }
    else
    {
        // O desenho do logótipo não foi lido: pelo menos o nome.
        g.setColour (texFundo);
        g.setFont (display (17.0f));
        g.drawText ("TONEDRAW", header, juce::Justification::centredLeft);
    }
    g.setColour (mutFundo);
    g.setFont (mono (11.0f));
    if (concert)
        g.drawText (T ("MODO CONCERTO"), modeLabel, juce::Justification::centredRight);
    if (editing)
    {
        g.setColour (temaClaro() ? warn.darker (1.2f) : warn);
        g.drawText (T ("MODO EDITAR"), modeLabel, juce::Justification::centredRight);
    }

    // O áudio: CPU, taxa de amostragem, bloco e latência; a vermelho com o CPU alto ou falhas.
    if (! statsArea.isEmpty() && audioStats.isNotEmpty())
    {
        g.setColour (audioStatsAlert ? lead : mutFundo.withAlpha (0.85f));
        g.setFont (mono (10.5f));
        g.drawText (audioStats, statsArea, juce::Justification::centredRight, true);
    }

    // Medidor do CPU (pedido do utilizador, 29/11/2026): quanto do tempo de cada bloco o som gasta
    // (o pior do último meio segundo). Verde até 60 %, âmbar até 80 %, vermelho daí para cima ou
    // com falhas recentes (blocos que passaram do tempo: estalidos).
    if (! cpuArea.isEmpty())
    {
        auto a = cpuArea.toFloat();
        const int pct = juce::roundToInt (cpuPico * 100.0f);
        const bool alerta = audioStatsAlert;
        const auto cor = alerta || pct >= 80 ? lead : pct >= 60 ? warn : colours::on;
        g.setFont (mono (11.0f));
        g.setColour (alerta ? lead : mutFundo);
        if (cpuPorBaixo)
            g.setFont (mono (10.0f));
        // Com a poupança ligada: «CPU 23% · POUPANÇA» (a barra encolhe para caber).
        const auto texto = "CPU " + juce::String (pct) + "%" + (layout.poupanca ? juce::String::fromUTF8 (" · ") + T ("POUPANÇA") : juce::String());
        const float largura = layout.poupanca ? juce::jmin (a.getWidth() - 22.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), texto) + 2.0f)
                                              : (cpuPorBaixo ? 100.0f : a.getWidth() >= 140.0f ? 64.0f : 54.0f);
        g.drawFittedText (texto, a.removeFromLeft (largura).toNearestInt(), juce::Justification::centredRight, 1, 0.8f);
        a.removeFromLeft (8.0f);
        const auto barra = a.withSizeKeepingCentre (a.getWidth(), cpuPorBaixo ? 6.0f : 8.0f);
        g.setColour (surface2);
        g.fillRoundedRectangle (barra, 3.0f);
        g.setColour (cor);
        g.fillRoundedRectangle (barra.withWidth (barra.getWidth() * juce::jlimit (0.0f, 1.0f, cpuPico)), 3.0f);
        if (alerta)
        {
            g.setColour (lead);
            g.drawRoundedRectangle (barra.expanded (1.5f), 3.0f, 1.0f);
        }
    }

    // Medidor de entrada: a guitarra tal como chega da placa de som, de -60 a 0 dBFS. Perto de
    // 0 dBFS a placa pode saturar: fica vermelho e diz "ENTRADA ALTA" (baixar o ganho na placa).
    {
        auto a = inputArea.toFloat();
        const bool alta = inputClipFrames > 0;
        g.setColour (alta ? lead : mutFundo);
        if (cpuPorBaixo)
            g.setFont (mono (10.0f));
        g.drawText (alta ? T ("ENTRADA ALTA") : T ("ENTRADA"), a.removeFromLeft (100.0f), juce::Justification::centredRight);
        a.removeFromLeft (8.0f);
        const auto barra = a.withSizeKeepingCentre (a.getWidth(), cpuPorBaixo ? 6.0f : 8.0f);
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

    // Lado a lado: cada zona de pedais num fundo da cor do seu cabo, para se ver logo quais
    // ficam entre a guitarra e o amp e quais ficam no loop do amp.
    for (int c = 0; c < 2; ++c)
        if (! fundoCadeia[(size_t) c].isEmpty())
        {
            const auto fundo = fundoCadeia[(size_t) c].toFloat().expanded (6.0f, 6.0f);
            if (zona.isTransparent())   // (nas propostas de ambiente, a zona já tem o seu fundo)
            {
                g.setColour (corDoCabo (c).withAlpha (0.07f));
                g.fillRoundedRectangle (fundo, 10.0f);
            }
            g.setColour (corDoCabo (c).withAlpha (0.45f));
            g.drawRoundedRectangle (fundo.reduced (0.5f), 10.0f, 1.0f);
        }

    // Os lugares livres das cadeias: um contorno tracejado.
    for (const auto& lugar : lugaresLivres)
    {
        juce::Path contorno, tracejado;
        contorno.addRoundedRectangle (lugar.toFloat().reduced (1.0f), 12.0f);
        const float tracos[] = { 6.0f, 5.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (tracejado, contorno, tracos, 2);
        g.setColour (line.brighter (0.25f));
        g.fillPath (tracejado);
    }

    // Os títulos das zonas: o nome e uma linha até ao fim.
    for (const auto& [area, nome] : zoneTitles)
    {
        const auto letra = mono (10.5f);
        const int largura = juce::GlyphArrangement::getStringWidthInt (letra, nome);
        g.setColour (mutFundo);
        g.setFont (letra);
        g.drawText (nome, area.withWidth (largura + 4).withTrimmedLeft (2), juce::Justification::centredLeft);
        g.setColour (zona.isTransparent() ? line : zonaLinha);
        g.fillRect (juce::Rectangle<int> (area.getX() + largura + 14, area.getCentreY(), juce::jmax (0, area.getWidth() - largura - 14), 1));
    }

    paintCables (g);

    // Barra de baixo: o estado.
    auto s = statusArea.toFloat();
    g.setColour (colours::on);
    g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ s.getX() + 5.0f, s.getCentreY() }));
    g.setColour (mutFundo);
    g.setFont (mono (11.5f));
    g.drawText (statusText, s.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
}

void StageView::resized()
{
    if (panel != nullptr)
        panel->setBounds (getLocalBounds());
    tunerOverlay.setBounds (getLocalBounds());
    if (janelaAtualizar != nullptr)
        janelaAtualizar->setBounds (getLocalBounds());
    if (primeiraVez != nullptr)
        primeiraVez->setBounds (getLocalBounds());
    if (setlistPanel != nullptr)
        setlistPanel->setBounds (getLocalBounds());
    if (namPanel != nullptr)
        namPanel->setBounds (getLocalBounds());
    auto r = getLocalBounds().reduced (12);
    header = r.removeFromTop (30);
    const bool comPlaca = audioSettingsAction != nullptr;
    modeLabel = header.removeFromRight (comPlaca ? (estadoDaPlaca != nullptr ? 534 : 384) : 254);
    // O medidor do CPU, sempre que cabe entre o logótipo (com a versão) e o de entrada; antes só havia
    // a linha de texto, que numa janela estreita não aparecia. Se faltar pouco, o de entrada encolhe.
    const int fimDoLogo = juce::roundToInt ((float) header.getHeight() * 4.3f) + 12 + 200;
    int entrada = 250;
    if (const int sobra = header.getWidth() - entrada - fimDoLogo; sobra < 170)
        entrada = juce::jmax (190, entrada - (170 - sobra));
    inputArea = header.removeFromRight (entrada).withTrimmedRight (16);
    const int larguraCpu = juce::jmin (170, header.getWidth() - fimDoLogo);
    cpuPorBaixo = larguraCpu < 116;
    if (! cpuPorBaixo)
        cpuArea = header.removeFromRight (larguraCpu).withTrimmedRight (16);
    else
    {
        // Sem lugar ao lado: os dois medidores um por cima do outro, metade da altura cada um.
        auto coluna = inputArea;
        inputArea = coluna.removeFromTop (coluna.getHeight() / 2);
        cpuArea = coluna;
    }
    // A linha do áudio (taxa, bloco, latência, falhas), se ainda couber ao lado do logótipo e da versão.
    statsArea = header.getWidth() >= 640 ? header.removeFromRight (290) : juce::Rectangle<int>();
    {
        // "Versão nova": à direita do logótipo e da versão, se sobrar lugar.
        const int x = header.getX() + juce::roundToInt ((float) header.getHeight() * 4.3f) + 12 + 200;
        updateButton.setBounds (x + 124 <= header.getRight() ? juce::Rectangle<int> (x, header.getCentreY() - 11, 124, 22) : juce::Rectangle<int>());
    }
    r.removeFromTop (10);

    auto botoesTopo = modeLabel.withSizeKeepingCentre (modeLabel.getWidth(), 22);
    editButton.setBounds (botoesTopo.removeFromRight (84));
    botoesTopo.removeFromRight (8);
    audioButton.setBounds (botoesTopo.removeFromRight (comPlaca ? 130 : 0));
    if (comPlaca)
        botoesTopo.removeFromRight (8);
    // "Ligar a guitarra": a lista da primeira vez, para a voltar a abrir (só no programa).
    const bool comGuia = comPlaca && estadoDaPlaca != nullptr;
    guiaButton.setVisible (comGuia && ! editing && ! concert);
    guiaButton.setBounds (botoesTopo.removeFromRight (comGuia ? 140 : 0));
    if (comGuia)
        botoesTopo.removeFromRight (8);
    // O estilo da disposição, à mão (pedido do utilizador: ao lado da Placa de som).
    temaDepois.setBounds (botoesTopo.removeFromRight (22));
    botoesTopo.removeFromRight (3);
    styleTopButton.setBounds (botoesTopo.removeFromRight (76));
    botoesTopo.removeFromRight (3);
    temaAntes.setBounds (botoesTopo.removeFromRight (22));

    // Barra de baixo: os botões à direita, o estado à esquerda. No modo Editar, os do modo Editar.
    auto bar = r.removeFromBottom (30);
    r.removeFromBottom (10);
    if (editing)
    {
        for (auto* b : { &doneButton, &resetButton, &themeButton, &styleButton, &hiddenButton })
        {
            b->setBounds (bar.removeFromRight (b == &doneButton ? 118 : b == &resetButton ? 92 : b == &styleButton ? 250 : 190));
            bar.removeFromRight (8);
        }
    }
    else
    {
        for (auto* b : { &recordButton, &undoButton, &abButton, &presetsButton, &nextButton, &setlistButton, &previousButton, &concertButton })
        {
            const int w = juce::jmax (84, juce::GlyphArrangement::getStringWidthInt (mono (12.0f), T ("Parar gravação")) + 20);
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
    zoneIds.clear();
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
    const int numFilas = (int) itens.size();
    auto comecaZona = [&] (int i) { return i == 0 || itens[(size_t) i].zona != itens[(size_t) i - 1].zona; };
    auto acabaZona = [&] (int i) { return i == numFilas - 1 || itens[(size_t) i].zona != itens[(size_t) i + 1].zona; };

    // O título de cada zona, numa faixa fina por cima da primeira fila dela (nas zonas de pedais,
    // depois da margem por onde passam os cabos). As duas zonas de pedais dizem por onde passa o som.
    auto tituloDe = [] (const juce::String& zona)
    {
        if (zona == "frente") return T ("PEDAIS EM FRENTE · GUITARRA → INPUT DO AMP");
        if (zona == "loop")   return T ("PEDAIS NO LOOP · SEND → RETURN DO AMP");
        return T (disposicao::nomeDaZona (zona));
    };

    // Empilha as filas 'indices' (pela ordem) na área, com os títulos das zonas, e as alturas
    // relativas de cada uma; a última fica com o que sobra.
    std::vector<juce::Rectangle<int>> linhas ((size_t) numFilas);
    auto empilha = [&] (juce::Rectangle<int> area, const std::vector<int>& indices, int entre)
    {
        if (indices.empty())
            return;
        float soma = 0.0f;
        int zonasAqui = 0;
        for (size_t k = 0; k < indices.size(); ++k)
        {
            soma += itens[(size_t) indices[k]].altura;
            zonasAqui += (k == 0 || itens[(size_t) indices[k]].zona != itens[(size_t) indices[k - 1]].zona) ? 1 : 0;
        }
        const int util = area.getHeight() - gap * ((int) indices.size() - zonasAqui) - entre * (zonasAqui - 1) - zoneTitleHeight * zonasAqui;
        int y = area.getY();
        for (size_t k = 0; k < indices.size(); ++k)
        {
            const auto& item = itens[(size_t) indices[k]];
            if (k == 0 || item.zona != itens[(size_t) indices[k - 1]].zona)
            {
                if (k > 0)
                    y += entre - gap;   // entre duas zonas, mais espaço do que entre filas
                const int margem = cadeiaDe (item.zona) >= 0 ? caboMargem : 0;
                zoneTitles.push_back ({ { area.getX() + margem, y, area.getWidth() - margem, zoneTitleHeight }, tituloDe (item.zona) });
                zoneIds.push_back (item.zona);
                y += zoneTitleHeight;
            }
            const int h = k == indices.size() - 1 ? area.getBottom() - y
                                                  : juce::roundToInt ((float) util * item.altura / juce::jmax (0.01f, soma));
            linhas[(size_t) indices[k]] = { area.getX(), y, area.getWidth(), juce::jmax (0, h) };
            y += h + gap;
        }
    };

    // Num ecrã largo: o amp à esquerda e, à direita dele, os pedais em frente e os do loop; por
    // baixo, uma faixa para os cabos e, a toda a largura, o resto. Senão, tudo empilhado.
    std::vector<int> doAmp, dosPedais, doResto;
    for (int i = 0; i < numFilas; ++i)
    {
        const auto& zona = itens[(size_t) i].zona;
        (zona == "amp" ? doAmp : cadeiaDe (zona) >= 0 ? dosPedais : doResto).push_back (i);
    }
    // Lado a lado, os pedais do loop ficam por cima dos pedais em frente (e o SEND e o RETURN no
    // topo do amp).
    std::stable_sort (dosPedais.begin(), dosPedais.end(), [&] (int a, int b)
                      { return cadeiaDe (itens[(size_t) a].zona) > cadeiaDe (itens[(size_t) b].zona); });
    // No modo Editar fica tudo empilhado: é assim que se mudam as alturas das filas.
    // Os estilos (ver disposicao::estilos()) só fora do modo Editar e num ecrã largo; senão, o
    // clássico, que num ecrã estreito empilha tudo.
    const bool largo = ! editing && ! doAmp.empty() && ! dosPedais.empty();
    emCadeia = largo && layout.estilo == "cadeia" && r.getWidth() >= 1100;
    emPedaleira = largo && layout.estilo == "pedaleira" && r.getWidth() >= 1000;
    ladoALado = largo && ! emCadeia && ! emPedaleira && r.getWidth() >= 900;
    faixaCabos = colunaPedais = {};
    fundoCadeia = {};
    areaCabos = r;
    auto somaAlturas = [&] (const std::vector<int>& v) { float s = 0.0f; for (int i : v) s += itens[(size_t) i].altura; return s; };
    auto contaZonas = [&] (const std::vector<int>& v)
    {
        int n = 0;
        for (size_t k = 0; k < v.size(); ++k)
            n += (k == 0 || itens[(size_t) v[k]].zona != itens[(size_t) v[k - 1]].zona) ? 1 : 0;
        return n;
    };
    // O fundo de cada zona de pedais (o título e as filas dela), da cor do seu cabo.
    auto marcaFundos = [&]
    {
        for (int i : dosPedais)
        {
            auto& fundo = fundoCadeia[(size_t) cadeiaDe (itens[(size_t) i].zona)];
            const auto comTitulo = linhas[(size_t) i].withTop (linhas[(size_t) i].getY() - (comecaZona (i) ? zoneTitleHeight : 0));
            fundo = fundo.isEmpty() ? comTitulo : fundo.getUnion (comTitulo);
        }
    };
    // A coluna do amp com a grelha da coluna ajustada à altura (entre nenhuma e a de sempre): o
    // amp enche o mosaico sem a coluna vazia ficar enorme.
    auto ajustaGrelha = [&] (juce::Rectangle<int> mosaico)
    {
        if (combo != nullptr && ! mosaico.isEmpty())
            combo->setGrelhaExtra (juce::jlimit (0.0f, AmpCombo::grelhaPorOmissao,
                                                 1034.0f * (float) (mosaico.getHeight() - 8) / (float) juce::jmax (1, mosaico.getWidth() - 8) - 440.0f));
    };
    // O EQ ao lado do amp (fora do modo Editar): fica com uma largura fixa e o amp com o resto.
    // Nos estilos em que o amp divide a largura com os pedais, o EQ é mais estreito.
    bool eqAoLado = false;
    for (int i : doAmp)
        if (const int f = itens[(size_t) i].fila; f >= 0 && ! editing)
        {
            const auto& ms = layout.filas[(size_t) f].mosaicos;
            eqAoLado = eqAoLado || (ms.size() == 2 && (ms[0].id == "EQ") != (ms[1].id == "EQ"));
        }
    auto larguraDoEq = [&] (int total, bool apertado)
    {
        return ! eqAoLado ? 0 : apertado ? juce::jlimit (150, 220, juce::roundToInt ((float) total * 0.13f))
                                         : juce::jlimit (200, 330, juce::roundToInt ((float) total * 0.24f));
    };
    int eqLargura = 0;
    auto semEq = [&] (juce::Rectangle<int> fila) { return eqLargura > 0 ? fila.withTrimmedRight (eqLargura + gap) : fila; };
    std::vector<int> paraLateral;   // pedaleira: as filas que vão para a coluna da direita
    if (emCadeia)
    {
        // Numa só faixa, pela ordem do som: pedais em frente | amp | pedais no loop. Os cabos passam
        // numa faixa por baixo e o resto (synth, looper, ferramentas) fica por baixo dela.
        std::vector<int> frente, loop;
        for (int i : dosPedais)
            (cadeiaDe (itens[(size_t) i].zona) == 0 ? frente : loop).push_back (i);
        std::sort (frente.begin(), frente.end());
        std::sort (loop.begin(), loop.end());
        constexpr int alturaFaixa = 30;
        const int fixoResto = doResto.empty() ? 0 : zoneTitleHeight * contaZonas (doResto) + gap * ((int) doResto.size() - 1);
        const int minimoResto = fixoResto + 60 * (int) doResto.size();
        // A faixa: no máximo 62% da altura, e os pedais no máximo 2,4 vezes mais altos do que largos
        // (com o amp a 26% da largura); depois o amp fica com a largura que a altura lhe dá (sem a
        // coluna vazia), entre 22% e 36%. O resto fica com a altura que sobra.
        eqLargura = larguraDoEq (r.getWidth(), true);
        const int doEq = eqLargura > 0 ? eqLargura + gap : 0;
        const auto larguraPedal = [&] (int larguraAmp)
        {
            const int zona = (r.getWidth() - larguraAmp - doEq - 2 * gap - 12) / 2 - 12;
            return (zona - gap * (lugaresPorCadeia - 1)) / lugaresPorCadeia;
        };
        int alturaTopo = juce::jmin (juce::roundToInt ((float) (r.getHeight() - alturaFaixa) * 0.62f),
                                     juce::roundToInt ((float) larguraPedal (juce::roundToInt ((float) r.getWidth() * 0.26f)) * 2.4f) + zoneTitleHeight);
        // v0.33: pelo menos 262 px, para os botões do amp chegarem aos ~56 px (se o resto couber).
        alturaTopo = juce::jmax (alturaTopo, juce::jmin (262, juce::roundToInt ((float) (r.getHeight() - alturaFaixa) * 0.62f)));
        if (! doResto.empty())
            alturaTopo = juce::jmin (alturaTopo, r.getHeight() - alturaFaixa - minimoResto);
        else
            alturaTopo = r.getHeight() - alturaFaixa;
        auto topo = r.withHeight (alturaTopo);
        faixaCabos = juce::Rectangle<int> (r.getX(), topo.getBottom(), r.getWidth(), alturaFaixa);
        const int larguraAmp = juce::jlimit (juce::roundToInt ((float) r.getWidth() * 0.22f), juce::roundToInt ((float) r.getWidth() * 0.36f),
                                             juce::roundToInt ((float) (alturaTopo - zoneTitleHeight - 8) * 1034.0f / 440.0f) + 8) + doEq;
        const int larguraZona = (topo.getWidth() - larguraAmp - 2 * gap - 12) / 2;   // 12: o fundo das zonas
        auto colFrente = topo.removeFromLeft (larguraZona);
        topo.removeFromLeft (gap + 6);
        auto colLoop = topo.removeFromRight (larguraZona);
        topo.removeFromRight (gap + 6);
        empilha (colFrente.reduced (6, 0), frente, gap);
        empilha (topo, doAmp, gap);
        empilha (colLoop.reduced (6, 0), loop, gap);
        empilha (r.withTop (faixaCabos.getBottom()), doResto, gap);
        marcaFundos();
        if (! doAmp.empty())
            ajustaGrelha (semEq (linhas[(size_t) doAmp.front()]));
    }
    else if (emPedaleira)
    {
        // O amp em cima e, por baixo dele, os pedais em frente e os do loop (como uma pedaleira à
        // frente do amp); o resto numa coluna à direita, um mosaico por linha.
        auto lateral = r.removeFromRight (juce::jlimit (240, 340, juce::roundToInt ((float) r.getWidth() * 0.22f)));
        r.removeFromRight (gap + 4);
        areaCabos = r;
        colunaPedais = lateral;   // aqui: a coluna da direita
        std::vector<int> principal;
        for (int i = 0; i < numFilas; ++i)
            if (itens[(size_t) i].zona == "amp" || cadeiaDe (itens[(size_t) i].zona) >= 0)
                principal.push_back (i);
        // O amp com cerca de 40% da altura da coluna (sem a coluna vazia); numa janela baixa um pouco
        // mais (v0.33: os botões do amp ficam com ~56 px a 1100 x 700).
        const float pedais = somaAlturas (dosPedais);
        const float parteDoAmp = r.getHeight() < 640 ? 0.86f : 0.7f;
        for (int i : doAmp)
            itens[(size_t) i].altura = pedais * parteDoAmp / (float) doAmp.size();
        eqLargura = larguraDoEq (r.getWidth(), false);
        empilha (r, principal, gap);
        paraLateral = doResto;
        if (! doAmp.empty())
            ajustaGrelha (semEq (linhas[(size_t) doAmp.front()]));
    }
    else if (ladoALado)
    {
        auto soma = [&] (const std::vector<int>& v) { float s = 0.0f; for (int i : v) s += itens[(size_t) i].altura; return s; };
        int zonasResto = 0;
        for (size_t k = 0; k < doResto.size(); ++k)
            zonasResto += (k == 0 || itens[(size_t) doResto[k]].zona != itens[(size_t) doResto[k - 1]].zona) ? 1 : 0;
        constexpr int alturaFaixa = 30;
        const float pesoTopo = juce::jmax (soma (doAmp), soma (dosPedais)), pesoResto = soma (doResto);
        const int fixoTopo = 2 * zoneTitleHeight + gap;
        const int fixoResto = doResto.empty() ? 0 : zoneTitleHeight * zonasResto + gap * ((int) doResto.size() - 1);
        const int util = r.getHeight() - alturaFaixa - fixoTopo - fixoResto;
        // O amp não passa de 47% da largura: se a altura o fizesse mais largo, a faixa de cima
        // fica mais baixa e o resto ganha essa altura.
        eqLargura = larguraDoEq (r.getWidth(), true);
        const int doEq = eqLargura > 0 ? eqLargura + gap : 0;
        const int larguraMaxima = juce::roundToInt ((float) r.getWidth() * (eqLargura > 0 ? 0.42f : 0.47f));
        const float forma = AmpCombo::formaCom (AmpCombo::grelhaPorOmissao);
        const int alturaBase = juce::jmin (doResto.empty() ? r.getHeight() - alturaFaixa
                                                           : fixoTopo + juce::roundToInt ((float) util * pesoTopo / juce::jmax (0.01f, pesoTopo + pesoResto)),
                                           juce::roundToInt ((float) (larguraMaxima - 8) / forma) + zoneTitleHeight);
        const int larguraAmp = juce::jmin (juce::roundToInt ((float) (alturaBase - zoneTitleHeight) * forma) + 8, larguraMaxima);
        // A faixa de cima (o amp, o loop e os pedais em frente) fica 20% mais alta; o amp não fica
        // mais largo, a altura a mais vai para a coluna. O resto fica sempre com pelo menos 60 px
        // por fila.
        const int minimoResto = fixoResto + 60 * (int) doResto.size();
        const int alturaTopo = juce::jmax (alturaBase, juce::jmin (juce::roundToInt ((float) alturaBase * 1.2f),
                                                                  r.getHeight() - alturaFaixa - minimoResto));
        if (combo != nullptr)
            combo->setGrelhaExtra (1034.0f * (float) (alturaTopo - zoneTitleHeight - 8) / (float) juce::jmax (1, larguraAmp - 8) - 440.0f);
        auto topo = r.withHeight (alturaTopo);
        faixaCabos = juce::Rectangle<int> (r.getX(), topo.getBottom(), r.getWidth(), alturaFaixa);
        const auto colunaAmp = topo.removeFromLeft (larguraAmp + doEq);
        topo.removeFromLeft (gap);
        colunaPedais = topo;
        empilha (colunaAmp, doAmp, gap);
        empilha (colunaPedais, dosPedais, 30);   // entre o loop e os pedais em frente, mais espaço
        empilha (r.withTop (faixaCabos.getBottom()), doResto, gap);
        // O fundo de cada zona de pedais: o título e as filas dela.
        for (int i : dosPedais)
        {
            auto& fundo = fundoCadeia[(size_t) cadeiaDe (itens[(size_t) i].zona)];
            const auto comTitulo = linhas[(size_t) i].withTop (linhas[(size_t) i].getY() - (comecaZona (i) ? zoneTitleHeight : 0));
            fundo = fundo.isEmpty() ? comTitulo : fundo.getUnion (comTitulo);
        }
    }
    else
    {
        std::vector<int> todas ((size_t) numFilas);
        for (int i = 0; i < numFilas; ++i)
            todas[(size_t) i] = i;
        eqLargura = larguraDoEq (r.getWidth(), false);
        empilha (r, todas, gap);
        if (combo != nullptr)
            combo->setGrelhaExtra (AmpCombo::grelhaPorOmissao);
    }
    if (combo != nullptr)
        combo->setLoopEmCima (ladoALado);

    for (auto& b : addPedalButtons)
        b->setVisible (false);
    lugaresLivres.clear();
    for (int i = 0; i < numFilas; ++i)
    {
        const auto& item = itens[(size_t) i];
        const auto linhaArea = linhas[(size_t) i];
        const int y = linhaArea.getY(), h = linhaArea.getHeight();
        auto area = linhaArea;

        // Numa fila de pedais: margens para os cabos que descem pelos lados, a origem no início da
        // primeira fila ("GUITARRA" ou "DO SEND") e o "+ PEDAL" no fim da última.
        if (const int c = cadeiaDe (item.zona); c >= 0)
        {
            auto& cadeia = cadeias[(size_t) c];
            // Na cadeia numa linha os cabos chegam pelos lados da zona: sem margens nem a caixa da
            // origem (o título diz por onde passa o som).
            if (! emCadeia)
                area = area.reduced (caboMargem, 0);
            if (comecaZona (i))
            {
                cadeia.primeiraFila = linhaArea;
                if (! emCadeia)
                {
                    cadeia.fonte = area.removeFromLeft (fonteLargura).withSizeKeepingCentre (fonteLargura, juce::jmin (26, h));
                    area.removeFromLeft (gap);
                }
            }
            const auto zona = item.zona;
            const bool faltaAlgum = std::any_of (layout.escondidos.begin(), layout.escondidos.end(),
                                                 [&] (const juce::String& id) { return disposicao::zonaPermitida (id, zona); });
            // Fora do modo Editar, uma fila com menos de 4 pedais guarda os lugares livres (o "+ PEDAL"
            // vai para o primeiro, ver mais abaixo); no modo Editar, o "+ PEDAL" fica no fim.
            const bool comLugares = ! editing && item.fila >= 0
                                    && (int) layout.filas[(size_t) item.fila].mosaicos.size() < lugaresPorCadeia;
            if (acabaZona (i) && faltaAlgum && ! comLugares && pedaisNaZona (zona) < lugaresPorCadeia)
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
            // Numa fila de pedais (fora do modo Editar), os lugares livres até 4 contam como mosaicos
            // de largura 1.
            const int c = cadeiaDe (item.zona);
            const int livres = c >= 0 && ! editing ? juce::jmax (0, lugaresPorCadeia - n) : 0;
            somaLarguras += (float) livres;
            const int larguraUtil = area.getWidth() - gap * juce::jmax (0, n + livres - 1);
            int x = area.getX();
            for (int j = 0; j < n + livres; ++j)
            {
                if (j >= n)
                {
                    const int w = j == n + livres - 1 ? area.getRight() - x
                                                      : juce::roundToInt ((float) larguraUtil / juce::jmax (0.01f, somaLarguras));
                    const juce::Rectangle<int> lugar (x, y, juce::jmax (0, w), juce::jmax (0, h));
                    lugaresLivres.push_back (lugar);
                    // O "+ PEDAL" no primeiro lugar livre da última fila da zona, se falta algum.
                    const bool faltaAlgum = std::any_of (layout.escondidos.begin(), layout.escondidos.end(),
                                                         [&] (const juce::String& id) { return disposicao::zonaPermitida (id, item.zona); });
                    if (j == n && acabaZona (i) && faltaAlgum && pedaisNaZona (item.zona) < lugaresPorCadeia)
                    {
                        auto& botao = *addPedalButtons[(size_t) c];
                        botao.setBounds (lugar.withSizeKeepingCentre (juce::jmin (lugar.getWidth() - 8, addLargura), juce::jmin (lugar.getHeight() - 8, 32)));
                        botao.setVisible (! concert);
                    }
                    x += w + gap;
                    continue;
                }
                const auto& m = fila.mosaicos[(size_t) j];
                int w = j == n + livres - 1 ? area.getRight() - x
                                            : juce::roundToInt ((float) larguraUtil * m.largura / juce::jmax (0.01f, somaLarguras));
                if (eqLargura > 0 && item.zona == "amp" && n == 2)
                {
                    // O EQ ao lado do amp (v0.29): os dois enchem a linha, com a mesma altura; o EQ
                    // com 30 % da largura, o amp com o resto.
                    const int doEq = juce::roundToInt ((float) area.getWidth() * 0.30f);
                    w = m.id == "EQ" ? doEq : area.getWidth() - gap - doEq;
                }
                const juce::Rectangle<int> tile (x, y, juce::jmax (0, w), juce::jmax (0, h));
                if (auto* t = tileFor (m.id))
                    t->setBounds (tile);
                linha.tiles.push_back ({ m.id, tile });
                x += w + gap;
            }
            geometry.push_back (linha);
        }
    }

    // Pedaleira: a coluna da direita, zona a zona (com o título), um mosaico por linha, todos da
    // mesma altura.
    if (emPedaleira && ! paraLateral.empty())
    {
        int n = 0;
        for (int i : paraLateral)
            if (itens[(size_t) i].fila >= 0)
                n += (int) layout.filas[(size_t) itens[(size_t) i].fila].mosaicos.size();
        const int zonasLaterais = contaZonas (paraLateral);
        const auto col = colunaPedais;
        const int alturaMosaico = juce::jmax (30, (col.getHeight() - zonasLaterais * zoneTitleHeight - gap * juce::jmax (0, n - 1)
                                                   - gap * (zonasLaterais - 1)) / juce::jmax (1, n));
        int y = col.getY();
        for (size_t k = 0; k < paraLateral.size(); ++k)
        {
            const auto& item = itens[(size_t) paraLateral[k]];
            if (k == 0 || item.zona != itens[(size_t) paraLateral[k - 1]].zona)
            {
                if (k > 0)
                    y += gap;
                zoneTitles.push_back ({ { col.getX(), y, col.getWidth(), zoneTitleHeight }, tituloDe (item.zona) });
                zoneIds.push_back (item.zona);
                y += zoneTitleHeight;
            }
            if (item.fila < 0)
                continue;
            for (const auto& m : layout.filas[(size_t) item.fila].mosaicos)
            {
                const juce::Rectangle<int> lugar (col.getX(), y, col.getWidth(), alturaMosaico);
                if (auto* t = tileFor (m.id))
                    t->setBounds (lugar);
                for (auto& linha : geometry)   // a geometria também (getTileBounds lê-a)
                    for (auto& [id, area] : linha.tiles)
                        if (id == m.id)
                            area = lugar;
                y += alturaMosaico + gap;
            }
        }
        colunaPedais = {};
    }

    // O × de cada pedal numa fila, no canto de cima à direita (fora do modo Editar, que tem o seu,
    // e do modo concerto).
    for (auto& [id, botao] : removePedalButtons)
    {
        const auto tile = getTileBounds (id);
        botao->setVisible (! tile.isEmpty() && ! editing && ! concert && tile.getWidth() >= 60);
        botao->setBounds (juce::Rectangle<int> (22, 22).withCentre ({ tile.getRight() - 4, tile.getY() + 4 }));
    }
    // Os nomes dos pedais das duas filas: todos do tamanho do que menos cabe e à mesma altura
    // (pedido do utilizador, 29/11/2026: "mais homogéneos, à mesma altura"). Fora das filas (e no
    // modo Editar, com larguras à escolha), cada mosaico fica com o seu.
    {
        std::vector<PedalTile*> daFila;
        for (const auto& f : layout.filas)
            if (cadeiaDe (f.zona) >= 0)
                for (const auto& m : f.mosaicos)
                    if (auto* p = dynamic_cast<PedalTile*> (tileFor (m.id)))
                        daFila.push_back (p);
        float comum = 0.0f;
        for (auto* p : daFila)
            if (const float h = p->fittedNameHeight(); h > 0.0f)
                comum = comum > 0.0f ? juce::jmin (comum, h) : h;
        for (auto& t : pedals)
            t->setNameHeight (! editing && std::find (daFila.begin(), daFila.end(), t.get()) != daFila.end() ? comum : 0.0f);
    }
    if (layoutEditor != nullptr)
        layoutEditor->setBounds (gridArea);
}

bool StageView::eqTenBands() const
{
    return proc.params.getRawParameterValue ("geq_bands")->load() > 0.5f;
}

void StageView::syncEqBands()
{
    // O mosaico do EQ com os faders do modo de agora (5 ou 10 bandas); se o painel do EQ estiver
    // aberto, refaz-se com as bandas novas.
    const bool dez = eqTenBands();
    if (dez == eqTen)
        return;
    eqTen = dez;
    std::vector<juce::RangedAudioParameter*> ps;
    juce::StringArray labels;
    if (dez)
    {
        for (auto* id : BactoneProcessor::graphicEq10Ids)
            ps.push_back (dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (id)));
        labels = { "100", "160", "250", "400", "630", "1K", "1,6K", "2,5K", "4K", "6,3K" };
    }
    else
    {
        for (auto* id : BactoneProcessor::graphicEqIds)
            ps.push_back (dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (id)));
        labels = { "80", "240", "750", "2,2K", "6,6K" };
    }
    eq->setBands (std::move (ps), labels, dez);
    if (panel != nullptr && panelKey == "EQ")
    {
        juce::Component::SafePointer<StageView> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr && safe->panelKey == "EQ") safe->openPanel ("EQ"); });
    }
}

void StageView::openPanel (const juce::String& key)
{
    if (key == "NAM")   // a lista dos modelos do canal que está a tocar
    {
        openNamPanel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()));
        return;
    }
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
    else if (key == "COMPRESSOR")   spec = { colours::on, "comp_on", { { "comp_sustain", "Sustain" }, { "comp_level", "Nível" },
                                                                       { "comp_attack", "Ataque" }, { "comp_release", "Libertação" },
                                                                       { "comp_mix", "Mistura (em paralelo)" } } };
    else if (key == "OCTAVER")      spec = { colours::on, "oct_on", { { "oct_mode", "Modo" }, { "oct_level", "Oitava abaixo" }, { "oct_down2", "Duas abaixo" }, { "oct_tone", "Tom da oitava" }, { "oct_color", "Cor" }, { "oct_up_level", "Oitava acima" },
                                                                      { "oct_dry", "Direto" }, { "oct_down_key", "Tecla abaixo" }, { "oct_up_key", "Tecla acima" } } };
    else if (key == "FUZZ")         spec = { colours::on, "fuzz_on", { { "fuzz_drive", "Drive" }, { "fuzz_tone", "Tom" }, { "fuzz_level", "Nível" },
                                                                       { "fuzz_quality", "Qualidade" } } };
    else if (key == "BOOST")        spec = { colours::on, "boost_on", { { "boost_type", "Tipo" }, { "boost_level", "Nível" }, { "boost_focus", "Foco (no Quente: brilho)" } } };
    else if (key == "OVERDRIVE")    spec = { colours::on, "od_on", { { "od_voice", "Voz" }, { "od_diode", "Díodos" },
                                                                     { "od_drive", "Drive" }, { "od_tone", "Tom" }, { "od_level", "Nível" },
                                                                     { "od_bass", "Graves" }, { "od_tight", "Aperto" },
                                                                     { "od_mid", "Médios" }, { "od_mid_freq", "Médios: frequência" },
                                                                     { "od_mix", "Mistura" }, { "od_quality", "Qualidade" } } };
    else if (key == "PHASER")       spec = { colours::on, "phaser_on", { { "phaser_rate", "Velocidade" }, { "phaser_depth", "Profundidade" },
                                                                         { "phaser_fb", "Ressonância" } } };
    else if (key == "UNIVIBE")      spec = { colours::on, "univibe_on", { { "univibe_mode", "Modo" }, { "univibe_rate", "Velocidade" },
                                                                          { "univibe_depth", "Intensidade" }, { "univibe_level", "Volume" } } };
    else if (key == "AUTO-WAH")     spec = { colours::on, "awah_on", { { "awah_type", "Tipo" }, { "awah_dir", "Sentido" },
                                                                       { "awah_sens", "Sensibilidade" }, { "awah_freq", "Frequência base" },
                                                                       { "awah_range", "Alcance (oitavas)" }, { "awah_q", "Q (ressonância)" },
                                                                       { "awah_attack", "Ataque" }, { "awah_release", "Libertação" },
                                                                       { "awah_level", "Volume" } } };
    else if (key == "PITCH")        spec = { colours::on, "pitch_on", { { "pitch_semi", "Semitons" }, { "pitch_cents", "Afinação fina (cents)" },
                                                                        { "pitch_mix", "Mistura" } } };
    else if (key == "FLANGER")      spec = { colours::on, "flanger_on", { { "flanger_sync", "Sincronia (lento: jato)" }, { "flanger_rate", "Velocidade (livre)" },
                                                                          { "flanger_depth", "Profundidade" }, { "flanger_fb", "Realimentação" },
                                                                          { "flanger_delay", "Atraso" }, { "flanger_mix", "Mistura" } } };
    else if (key == "SLICER")       spec = { colours::on, "slicer_on", { { "slicer_div", "Divisão" }, { "slicer_pattern", "Padrão" },
                                                                         { "slicer_depth", "Profundidade" }, { "slicer_smooth", "Suavidade" } } };
    else if (key == "PARAM EQ")
    {
        title = juce::String::fromUTF8 ("EQ PARAMÉTRICO");
        spec = { colours::on, "peq_on", { { "peq_hp", "Passa-alto (no mínimo: desligado)" }, { "peq_low_freq", "Graves: frequência" },
                                          { "peq_low_gain", "Graves" }, { "peq_mid_freq", "Médios: frequência" }, { "peq_mid_gain", "Médios" },
                                          { "peq_mid_q", "Médios: Q (largura)" }, { "peq_high_freq", "Agudos: frequência" },
                                          { "peq_high_gain", "Agudos" }, { "peq_lp", "Passa-baixo (no máximo: desligado)" } } };
    }
    else if (key == "TREMOLO")      spec = { colours::on, "trem_on", { { "trem_wave", "Onda" }, { "trem_sync", "Sincronia" },
                                                                       { "trem_rate", "Velocidade (livre)" }, { "trem_depth", "Profundidade" } } };
    else if (key == "DELAY")        spec = { colours::on, "delay_on", { { "delay_voice", "Voz" }, { "delay_mode", "Modo" }, { "delay_sync", "Sincronia" },
                                                                        { "delay_time", "Tempo (livre)" }, { "delay_fb", "Repetições" }, { "delay_mix", "Mistura" },
                                                                        { "delay_lowcut", "Corte de graves" }, { "delay_highcut", "Corte de agudos" },
                                                                        { "delay_duck", "Ducking" }, { "delay_age", "Idade da fita/BBD" } } };
    else if (key == "REVERB")       spec = { colours::on, "reverb_on", { { "reverb_type", "Tipo" }, { "reverb_hold", "Hold (congelar a cauda)" },
                                                                         { "reverb_size", "Tamanho (na Mola: decaimento)" }, { "reverb_mix", "Mistura" },
                                                                         { "reverb_predelay", "Pré-atraso extra" }, { "reverb_damp", "Amortecimento" },
                                                                         { "reverb_shimmer", "Shimmer" }, { "reverb_shimmer_int", "Intervalo do shimmer" } } };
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
        actions = { { [] { return T ("GRAVAR / TOCAR"); },  [&looper] { looper.press(); } },
                    { [] { return T ("PARAR"); },           [&looper] { looper.stop(); } },
                    { [] { return T ("DESFAZER CAMADA"); }, [&looper] { looper.undo(); } },
                    { [] { return T ("APAGAR LOOP"); },     [&looper] { looper.clear(); } } };
    }
    else if (key == "GATE")
    {
        title = juce::String::fromUTF8 ("RUÍDO: GATE E FILTROS");
        spec = { colours::on, "gate_on", { { "gate_thresh", "Limiar do gate" }, { "gate_auto", "Limiar automático (segue o ruído)" },
                                           { "gate_release", "Fecho do gate" },
                                           { "gate_range", "Atenuação (range)" }, { "gate_ratio", "Razão" },
                                           { "gate_hold", "Retenção (hold)" },
                                           { "gate_nr", "Redução de chiado (com a nota a soar)" }, { "hum", "Filtro de zumbido da corrente" } } };
        // Medir o ruído: uns segundos sem tocar; o refresh põe o limiar acima do que ouviu.
        auto* p = &proc;
        actions = { { [p, this]
                      {
                          if (p->isLearningNoise())
                              return T ("A MEDIR… NÃO TOQUES (ABAFA AS CORDAS)");
                          // v0.31: com o Auto, o piso que o gate aprendeu e o limiar com que abre.
                          if (p->params.getRawParameterValue ("gate_auto")->load() > 0.5f)
                          {
                              const float piso = p->gateNoiseFloorDb();
                              if (! std::isfinite (piso))
                                  return T ("AUTO: A OUVIR O RUÍDO (1 S SEM TOCAR) · MEDIR O RUÍDO");
                              return T ("AUTO: RUÍDO {r} dB · ABRE A {l} dB · MEDIR DE NOVO")
                                         .replace ("{r}", juce::String (juce::roundToInt (piso)))
                                         .replace ("{l}", juce::String (juce::roundToInt (p->gateEffectiveThresholdDb())));
                          }
                          if (std::isfinite (gateLearnedDb))
                              return (gateLearnedHum != 0 ? T ("RUÍDO A {r} dB: LIMIAR A {l} dB · ZUMBIDO DE {z} Hz: FILTRO LIGADO · MEDIR DE NOVO")
                                                          : T ("RUÍDO A {r} dB: LIMIAR A {l} dB · SEM ZUMBIDO · MEDIR DE NOVO"))
                                         .replace ("{r}", juce::String (juce::roundToInt (gateLearnedDb)))
                                         .replace ("{l}", juce::String (juce::roundToInt (proc.params.getRawParameterValue ("gate_thresh")->load())))
                                         .replace ("{z}", juce::String (gateLearnedHum));
                          return T ("MEDIR O RUÍDO (2 S SEM TOCAR, CORDAS ABAFADAS)");
                      },
                      [p] { p->learnNoise (2.0); } } };
    }
    else if (key == "MIDI")
    {
        title = "MIDI PARA FORA";
        spec = { colours::on, nullptr, { { "midi_clock", "Relógio MIDI" }, { "pc_out", "Program Change deste preset (0 = nenhum)" },
                                         { "pc_channel", "Canal do Program Change" } } };
    }
    else if (key == "EQ")
    {
        title = juce::String::fromUTF8 ("EQ GRÁFICO");
        spec = { colours::on, "geq_on", { { "geq_bands", "Bandas" } } };
        const bool dez = eqTenBands();
        for (size_t b = 0; b < (dez ? 10u : 5u); ++b)
            spec.items.push_back ({ dez ? BactoneProcessor::graphicEq10Ids[b] : BactoneProcessor::graphicEqIds[b],
                                    dez ? BactoneProcessor::graphicEq10Names[b] : BactoneProcessor::graphicEqNames[b] });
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
                                 return n.isEmpty() ? T ("IMPORTAR MODELO NAM") : "NAM: " + n; },
                      [this, amp] { chooseNamFiles (amp); } },
                    { [] { return T ("SEM MODELO (SOM DIRETO)"); }, [p, amp] { p->clearNamModel (amp); } },
                    { [p, amp] { const auto n = p->getImpulseResponseName (amp);
                                 return n.isEmpty() ? T ("IMPORTAR IR DE CABINE") : "IR: " + n; },
                      [this, amp] { chooseIrFiles (amp); } },
                    { [] { return T ("SEM IR"); }, [p, amp] { p->clearImpulseResponse (amp); } } };
    }

    panel = std::make_unique<EffectPanel> (proc, title, spec.accent, spec.onId, spec.items, midiMenu);
    panel->setAjuda (key);
    panelKey = key;
    if (! actions.empty())
        panel->setActions (std::move (actions));
    if (key == "PARAM EQ")
    {
        auto curva = std::make_unique<CurvaEq> (proc);
        auto* c = curva.get();
        panel->setExtra (std::move (curva), [c] { c->refresh(); });
        c->refresh();
    }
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

juce::StringArray StageView::getPanelKeys() const
{
    juce::StringArray k { "CLEAN", "CRUNCH", "LEAD" };
    k.addArray (chavesDosPedais);
    k.addArray ({ "EQ", "TAP", "AFINADOR", "MIDI" });
    return k;
}

void StageView::openNamPanel (int amp)
{
    if (concert || amp < 0 || amp > 2)
        return;
    esqueceBiblioteca();
    closePanel();
    namPanel = std::make_unique<NamPanel> (proc, namFolder, amp);
    namPanel->onClose = [this]
    {
        juce::Component::SafePointer<StageView> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePanel(); });
    };
    namPanel->onMoreOptions = [this, amp] (juce::Component* alvo) { showMenu (ampMenu (amp), alvo); };
    addAndMakeVisible (*namPanel);
    namPanel->setBounds (getLocalBounds());
    namPanel->toFront (true);
}

void StageView::closePanel()
{
    if (namPanel != nullptr)
        navSujo = true;   // os favoritos podem ter mudado na lista
    namPanel.reset();
    panel.reset();
    panelKey.clear();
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
        else if (tunerAberto)
            tunerAberto = false;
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
    // Cima e baixo: o modelo NAM anterior e o seguinte, no canal que está a tocar.
    if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
    {
        stepNamModel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()), key == juce::KeyPress::upKey ? -1 : 1);
        return true;
    }

    const auto c = juce::CharacterFunctions::toUpperCase (key.getTextCharacter());
    if (c >= '1' && c <= '3')
    {
        setParam ("amp", (float) (c - '1'));
        return true;
    }
    if (c >= '4' && c <= '6')
    {
        // As teclas do Octaver: enquanto se seguram (o checkHeldKeys vê o largar). A repetição
        // automática do teclado, com a tecla em baixo, não conta.
        const int k = c - '4';
        if (! octaverKeyHeld[(size_t) k])
        {
            octaverKeyHeld[(size_t) k] = true;
            octaverKey (k, true);
        }
        return true;
    }
    if (c == 'X') { toggle ("tuner_on"); return true; }
    if (c == 'M')
    {
        // O tema seguinte (com Shift, o anterior): para escolher enquanto se toca.
        stepTheme (key.getModifiers().isShiftDown() ? -1 : 1);
        return true;
    }
    if (c == 'Z')
    {
        // O gate: desliga-o, ou liga-o (com o limiar de sempre, se o botão estava no mínimo).
        if (proc.params.getRawParameterValue ("gate_on")->load() < 0.5f && proc.params.getRawParameterValue ("gate_thresh")->load() <= -79.5f)
            setParam ("gate_thresh", -60.0f);
        toggle ("gate_on");
        return true;
    }
    for (const auto& z : disposicao::zonas())
        for (auto* id : z.mosaicos)
            if (teclaDe (id) == c)
            {
                if (juce::String (id) == "EQ")   // o mosaico do EQ são os faders: a tecla liga e desliga
                {
                    toggle ("geq_on");
                    return true;
                }
                if (auto* tile = tileFor (id); tile != nullptr && tile->onClick != nullptr)
                {
                    tile->onClick();
                    return true;
                }
            }
    return false;
}

juce::String StageView::compressorMeter()
{
    // A maior redução do último bloco (o processador guarda-a) com retenção: sobe logo, desce a
    // 15 dB por segundo, para se ler. Abaixo de 0,5 dB não escreve nada.
    const double agora = juce::Time::getMillisecondCounterHiRes();
    const double dt = compMeterT > 0.0 ? juce::jlimit (0.0, 1.0, (agora - compMeterT) * 0.001) : 0.0;
    compMeterT = agora;
    const float reducao = proc.params.getRawParameterValue ("comp_on")->load() > 0.5f ? -proc.getCompressorReductionDb() : 0.0f;
    compMeterDb = juce::jmax (reducao, compMeterDb - 15.0f * (float) dt);
    if (compMeterDb < 0.5f)
        return {};
    return T ("redução {n} dB").replace ("{n}", decimal (compMeterDb, 1));
}

juce::juce_wchar StageView::teclaDe (const juce::String& id)
{
    // Pela ordem do som, zona a zona: a fila de cima do teclado para os pedais em frente, a do meio
    // para os do loop e C V B para o synth e o looper. Cada pedal fica com a sua tecla mesmo
    // escondido ou tirado da fila. Fora daqui: 1 a 3 (canais), Z (gate), X (afinador), espaço (tap).
    // O Univibe (v0.25) é o último em frente: U. O EQ paramétrico (v0.25) é o primeiro do loop, mas
    // fica com o H, para os outros não mudarem de tecla (não conta na contagem da fila). Os da v0.34
    // seguem as filas do teclado sem mexer nos outros: I e O em frente, J e K no loop.
    static const std::pair<const char*, const char*> filas[] = { { "frente", "QWERTYU" }, { "loop", "SDFG" }, { "synth", "CVB" } };
    static const std::pair<const char*, char> aParte[] = { { "EQ", 'A' },   // a tecla de quando era o primeiro pedal do loop
                                                            { "PARAM EQ", 'H' }, { "AUTO-WAH", 'I' }, { "PITCH", 'O' },
                                                            { "FLANGER", 'J' }, { "SLICER", 'K' } };
    for (const auto& [mosaico, tecla] : aParte)
        if (id == mosaico)
            return (juce::juce_wchar) tecla;
    for (const auto& z : disposicao::zonas())
        for (const auto& [zona, teclas] : filas)
            if (juce::String (z.id) == zona)
            {
                size_t k = 0;
                for (size_t i = 0; i < z.mosaicos.size() && teclas[k] != 0; ++i)
                {
                    if (std::any_of (std::begin (aParte), std::end (aParte), [&] (const auto& p) { return juce::String (z.mosaicos[i]) == p.first; }))
                        continue;
                    if (id == z.mosaicos[i])
                        return (juce::juce_wchar) teclas[k];
                    ++k;
                }
            }
    return 0;
}

void StageView::setConcertMode (bool on)
{
    if (on)
        setEditMode (false);
    concert = on;
    closePanel();
    editButton.setVisible (! on);
    styleTopButton.setVisible (! on);
    temaAntes.setVisible (! on);
    temaDepois.setVisible (! on);
    audioButton.setVisible (! on && audioSettingsAction != nullptr);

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
    combo->namNav.locked = on;
    combo->arrumaNav();
    for (auto& k : combo->knobs)   // e os botões do amp não rodam sem querer
        k->locked = on;
    combo->gateKnob->locked = on;

    // A barra: só o botão de sair (com duplo clique).
    for (auto* b : { &presetsButton, &abButton, &undoButton, &recordButton, &previousButton, &setlistButton, &nextButton })
        b->setVisible (! on);
    concertButton.setButtonText (on ? juce::String::fromUTF8 ("Sair: duplo clique") : juce::String ("Live mode"));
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

        // A ordem em que a lista os mostra (as pastas primeiro, depois os ficheiros desta pasta):
        // a das setas ‹ › do visor.
        void ordem (std::vector<int>& lista) const
        {
            for (const auto& [nome, sub] : pastas)
                sub->ordem (lista);
            lista.insert (lista.end(), itens.begin(), itens.end());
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
            case biblioteca::Cabine::incluida: return T ("já tem cabine");
            case biblioteca::Cabine::precisa:  return T ("precisa de cabine");
            case biblioteca::Cabine::pedal:    return T ("só pedal: precisa de amp e cabine");
            case biblioteca::Cabine::desconhecida:
            default:                           return T ("não diz se tem cabine");
        }
    }

    // Os modelos da biblioteca pela ordem da lista do amp (as pastas primeiro, depois os soltos).
    std::vector<biblioteca::Modelo> modelosOrdenados (const juce::File& pasta)
    {
        const auto modelos = biblioteca::modelosNam (pasta);
        Arvore arvore;
        for (size_t k = 0; k < modelos.size(); ++k)
            arvore.junta (modelos[k].pastas, (int) k);
        std::vector<int> ordem;
        arvore.ordem (ordem);
        std::vector<biblioteca::Modelo> lista;
        for (const int k : ordem)
            lista.push_back (modelos[(size_t) k]);
        return lista;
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
        const auto [pos, total] = namPosition (active);
        shownNamPos[(size_t) active] = pos > 0 ? juce::String (pos) + "/" + juce::String (total) : juce::String();
        navSujo = true;
    }
    // A barra de navegação: o que há para onde ir (só se refaz quando alguma coisa muda).
    if (const auto antes = proc.getPreviousNamModelFile (active); navSujo || navCanal != active || antes != navAnterior)
    {
        navSujo = false;
        navCanal = active;
        navAnterior = antes;
        const auto lista = modelosOrdenados (namFolder);
        bool variasPastas = false;
        for (const auto& m : lista)
            variasPastas = variasPastas || m.pastas != lista.front().pastas;
        const auto favoritos = biblioteca::leLista (namFolder, ".favoritos");
        combo->namNav.set (! lista.empty(), variasPastas, favoritos.contains (ficheiro), ! favoritos.isEmpty(), antes != juce::File());
    }
    const auto ir = proc.getImpulseResponseFile (active);
    const bool temNam = ficheiro != juce::File();
    const auto cabNam = proc.getNamCabinet (active);

    // Avisos só quando há um problema: com o modelo e a cabine bem escolhidos, o amp não diz nada.
    // Cada problema aparece uma vez: o do modelo na placa do modelo, o da cabine na grelha.
    const bool temIr = ir != juce::File();
    const bool irIgnorada = temNam && proc.cabinetSkipped (active);   // o modelo já traz a coluna
    juce::String texto (T ("SEM MODELO")), tag;
    juce::Colour cor = muted;
    if (! temNam)
    {
        tag = T ("som direto");
        cor = warn;
    }
    else
    {
        texto = shownNamName[(size_t) active];
        if (cabNam == Cabine::pedal)
        {
            tag = T ("só pedal: precisa de amp e cabine");
            cor = warn;
        }
        else if (cabNam == Cabine::desconhecida)
        {
            tag = T ("tem cabine? diz na lista");   // não é um erro: só o utilizador sabe
            cor = juce::Colour (0xffd5dde6);
        }
    }
    combo->modelChip.set (texto, tag, cor, true);
    combo->modelChip.setDetails (T ("modelo NAM do {canal}").replace ("{canal}", canal)
                                     + (shownNamPos[(size_t) active].isNotEmpty() ? juce::String::fromUTF8 ("  ·  ") + shownNamPos[(size_t) active] : juce::String()),
                                 temNam ? shownNamDetail[(size_t) active] : T ("a guitarra passa direta: escolhe um modelo"), ! temNam);

    // A IR do canal, na grelha, com o que lhe acontece quando não se aplica.
    const juce::String nomeIr = ! cabOn ? T ("cabine desligada")
                              : ! temNam ? T ("sem modelo: não se aplica")
                              : irIgnorada ? T ("o modelo já tem cabine")
                              : temIr ? ir.getFileNameWithoutExtension()
                                      : T ("nenhuma");
    // O aviso da cabine, em grande na grelha: só quando o modelo precisa de cabine e não a tem.
    juce::String aviso;
    juce::Colour corAviso = warn;
    if (temNam && cabNam == Cabine::precisa)
    {
        if (! cabOn)
        {
            aviso = T ("O {canal} precisa de cabine: liga-a").replace ("{canal}", canal);
            corAviso = ledOn;
        }
        else if (! temIr)
            aviso = T ("O {canal} precisa de cabine: escolhe uma IR").replace ("{canal}", canal);
    }

    // (Nas propostas do amp não há grelha: o aviso vai como etiqueta na linha da IR.)
    combo->irChip.set (nomeIr, aviso, corAviso, true);   // o aviso da cabine, como etiqueta na linha da IR
    combo->irChip.setDetails (T ("IR do {canal}").replace ("{canal}", canal), {}, ! (cabOn && temNam && ! irIgnorada && temIr));   // a cinzento quando não soa
    combo->set (active, aviso, corAviso, ! cabOn || ! temNam || irIgnorada);   // a grelha escurece quando não soa
}

// --- A lista dos modelos NAM (ecrã inteiro) ---

NamPanel::NamPanel (BactoneProcessor& p, juce::File pastaNam, int canal)
    : proc (p), pasta (std::move (pastaNam)), amp (juce::jlimit (0, 2, canal))
{
    // Pinta o ecrã todo (fillAll): opaco, o Palco por baixo não se volta a pintar a cada
    // repintura do painel (passar o rato, rolar a lista, os medidores do Palco).
    setOpaque (true);
    inicial = proc.getNamModelFile (amp);
    const auto lista = biblioteca::modelosNam (pasta);
    Arvore arvore;
    for (size_t k = 0; k < lista.size(); ++k)
        arvore.junta (lista[k].pastas, (int) k);
    std::vector<int> ordem;
    arvore.ordem (ordem);
    for (const int k : ordem)
    {
        modelos.push_back (lista[(size_t) k]);
        // Cada pasta (e as de cima dela) uma vez, pela ordem em que aparecem.
        const auto& ps = lista[(size_t) k].pastas;
        for (int d = 1; d <= ps.size(); ++d)
        {
            juce::StringArray prefixo;
            for (int j = 0; j < d; ++j)
                prefixo.add (ps[j]);
            if (std::find (pastas.begin(), pastas.end(), prefixo) == pastas.end())
                pastas.push_back (prefixo);
        }
    }
    favoritos = biblioteca::leLista (pasta, ".favoritos");
    recentes = biblioteca::leLista (pasta, ".recentes");

    back.onClick = [this] { fecha(); };
    mais.onClick = [this] { if (onMoreOptions != nullptr) onMoreOptions (&mais); };
    semModelo.onClick = [this] { proc.clearNamModel (amp); repaint(); modelosList.repaint(); };
    procura.setFont (juce::FontOptions (22.0f));
    procura.setTextToShowWhenEmpty (T ("Procurar: nome, marca, pasta (ex.: crunch, lead)"), muted);
    procura.setColour (juce::TextEditor::backgroundColourId, surface);
    procura.setColour (juce::TextEditor::textColourId, fg);
    procura.setColour (juce::TextEditor::outlineColourId, line);
    procura.setColour (juce::TextEditor::focusedOutlineColourId, colours::on);
    procura.setIndents (14, 10);
    procura.onTextChange = [this] { filtra(); };
    procura.onReturnKey = [this] { fecha(); };
    procura.onEscapeKey = [this] { fecha(); };
    procura.addKeyListener (this);
    addAndMakeVisible (procura);
    pastasList.setRowHeight (40);
    modelosList.setRowHeight (58);
    for (auto* l : { &pastasList, &modelosList })
    {
        l->setColour (juce::ListBox::backgroundColourId, surface);
        l->setColour (juce::ListBox::outlineColourId, line);
        l->setOutlineThickness (1);
        l->addKeyListener (this);
        addAndMakeVisible (*l);
    }
    for (auto* b : { &back, &mais, &semModelo })
        addAndMakeVisible (b);

    // Abre em "Todos", com o modelo de agora à vista (filtra seleciona-o).
    modelosList.addMouseListener (&toqueLongo, true);
    filtra();
    pastasList.selectRow (pastaEscolhida, false, true);
}

void NamPanel::visibilityChanged()
{
    if (isShowing())
        procura.grabKeyboardFocus();   // escrever logo filtra
}

namespace
{
    // As linhas fixas da esquerda da lista dos modelos: Todos, Favoritos, Últimos usados, as três
    // categorias e "Pastas"; as pastas vêm a seguir.
    constexpr int linhasFixas = 7, linhaPastas = 6;

    biblioteca::Categoria categoriaDaLinha (int linha)
    {
        return linha == 3 ? biblioteca::Categoria::limpo : linha == 4 ? biblioteca::Categoria::crunch
             : linha == 5 ? biblioteca::Categoria::distorcido : biblioteca::Categoria::automatica;
    }

    // A cor de cada categoria (discreta, das do tema): limpo azulado, crunch âmbar, distorcido vermelho.
    juce::Colour corDaCategoria (biblioteca::Categoria c)
    {
        return c == biblioteca::Categoria::limpo ? colours::clean.brighter (0.35f)
             : c == biblioteca::Categoria::distorcido ? colours::lead.brighter (0.2f)
             : colours::crunch.brighter (0.25f);
    }
}

juce::StringArray NamPanel::folderNames() const
{
    juce::StringArray n { "Todos", juce::String::fromUTF8 ("★ Favoritos"), juce::String::fromUTF8 ("Últimos usados"),
                          "Limpo", "Crunch", "Distorcido", "Pastas" };
    for (const auto& ps : pastas)
        n.add (ps.joinIntoString (" / "));
    return n;
}

void NamPanel::selectFolder (int index)
{
    index = juce::jlimit (0, linhasFixas - 1 + (int) pastas.size(), index);
    if (index == linhaPastas)
    {
        // "Pastas" abre e fecha a lista das pastas; fechada com uma pasta escolhida, volta a "Todos".
        pastasAbertas = ! pastasAbertas;
        if (! pastasAbertas && pastaEscolhida >= linhasFixas)
            pastaEscolhida = 0;
        pastasList.updateContent();
    }
    else
    {
        pastaEscolhida = index;
        if (index >= linhasFixas && ! pastasAbertas)
        {
            pastasAbertas = true;
            pastasList.updateContent();
        }
    }
    filtra();
}

int NamPanel::categoryCount (biblioteca::Categoria c) const
{
    return (int) std::count_if (modelos.begin(), modelos.end(), [c] (const biblioteca::Modelo& m) { return m.categoria == c; });
}

biblioteca::Categoria NamPanel::rowCategory (int row) const
{
    return row >= 0 && row < (int) visiveis.size() ? modelos[(size_t) visiveis[(size_t) row]].categoria
                                                   : biblioteca::Categoria::automatica;
}

void NamPanel::setRowCategory (int row, biblioteca::Categoria c)
{
    if (row < 0 || row >= (int) visiveis.size())
        return;
    auto& m = modelos[(size_t) visiveis[(size_t) row]];
    if (! biblioteca::escolheCategoria (pasta, m.ficheiro, c))
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Tonedraw",
                                                T ("Não deu para guardar a categoria em {pasta}").replace ("{pasta}", pasta.getFullPathName()));
        return;
    }
    m.categoriaEscolhida = c != biblioteca::Categoria::automatica;
    m.categoria = m.categoriaEscolhida ? c : biblioteca::categoriaAutomatica (m);
    filtra();   // numa categoria, o modelo pode sair dela
    pastasList.repaint();
}

void NamPanel::categoryMenu (int row)
{
    if (row < 0 || row >= (int) visiveis.size())
        return;
    using biblioteca::Categoria;
    const auto& m = modelos[(size_t) visiveis[(size_t) row]];
    juce::PopupMenu menu;
    menu.addSectionHeader (m.nome);
    for (const auto c : { Categoria::limpo, Categoria::crunch, Categoria::distorcido })
        menu.addItem ((int) c + 1, biblioteca::nomeCategoria (c), true, m.categoriaEscolhida && m.categoria == c);
    menu.addSeparator();
    menu.addItem (1, T ("Automático ({categoria})").replace ("{categoria}", biblioteca::nomeCategoria (biblioteca::categoriaAutomatica (m))),
                  true, ! m.categoriaEscolhida);
    const auto ficheiro = m.ficheiro;
    juce::Component::SafePointer<NamPanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, ficheiro] (int escolha)
    {
        if (safe == nullptr || escolha <= 0)
            return;
        for (int r = 0; r < safe->numRows(); ++r)
            if (safe->rowFile (r) == ficheiro)   // a linha pode ter mudado enquanto o menu esteve aberto
                safe->setRowCategory (r, (biblioteca::Categoria) (escolha - 1));
    });
}

void NamPanel::ToqueLongo::mouseDown (const juce::MouseEvent& e)
{
    onde = e.getEventRelativeTo (&panel.modelosList).getPosition();
    if (e.source.isTouch() || e.source.isPen())
        startTimer (550);
}

void NamPanel::ToqueLongo::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 8)
        stopTimer();   // está a rolar a lista
}

void NamPanel::ToqueLongo::timerCallback()
{
    stopTimer();
    panel.categoryMenu (panel.modelosList.getRowContainingPosition (onde.x, onde.y));
}

void NamPanel::setSearch (const juce::String& texto)
{
    procura.setText (texto, false);
    filtra();
}

void NamPanel::filtra()
{
    const auto texto = procura.getText().trim();
    visiveis.clear();
    auto naLista = [] (const juce::Array<juce::File>& l, const juce::File& f) { return l.contains (f); };
    std::vector<int> ordemLista;   // favoritos e últimos: pela ordem dessas listas
    if (pastaEscolhida == 1 || pastaEscolhida == 2)
    {
        const auto& l = pastaEscolhida == 1 ? favoritos : recentes;
        for (const auto& f : l)
            for (size_t k = 0; k < modelos.size(); ++k)
                if (modelos[k].ficheiro == f)
                    ordemLista.push_back ((int) k);
    }
    else
        for (size_t k = 0; k < modelos.size(); ++k)
        {
            const auto& m = modelos[k];
            if (const auto c = categoriaDaLinha (pastaEscolhida); c != biblioteca::Categoria::automatica && m.categoria != c)
                continue;
            if (pastaEscolhida >= linhasFixas)
            {
                const auto& ps = pastas[(size_t) (pastaEscolhida - linhasFixas)];
                if (m.pastas.size() < ps.size())
                    continue;
                bool dentro = true;
                for (int j = 0; j < ps.size() && dentro; ++j)
                    dentro = m.pastas[j] == ps[j];
                if (! dentro)
                    continue;
            }
            ordemLista.push_back ((int) k);
        }
    juce::ignoreUnused (naLista);
    for (const int k : ordemLista)
        if (texto.isEmpty() || biblioteca::procura (modelos[(size_t) k], texto))
            visiveis.push_back (k);
    modelosList.updateContent();
    modelosList.repaint();
    pastasList.repaint();
    const auto atual = proc.getNamModelFile (amp);
    for (size_t r = 0; r < visiveis.size(); ++r)
        if (modelos[(size_t) visiveis[r]].ficheiro == atual)
        {
            modelosList.selectRow ((int) r, false, true);
            modelosList.scrollToEnsureRowIsOnscreen ((int) r);
        }
    repaint (countArea);
}

juce::File NamPanel::rowFile (int row) const
{
    return row >= 0 && row < (int) visiveis.size() ? modelos[(size_t) visiveis[(size_t) row]].ficheiro : juce::File();
}

void NamPanel::chooseRow (int row, bool fechar)
{
    const auto f = rowFile (row);
    if (f == juce::File())
        return;
    if (proc.getNamModelFile (amp) != f)
    {
        juce::String erro;
        if (! proc.loadNamModel (amp, f, erro))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Tonedraw",
                                                    f.getFileNameWithoutExtension() + ": " + erro);
            return;
        }
    }
    modelosList.selectRow (row, false, true);
    modelosList.repaint();
    repaint();
    if (fechar)
        fecha();
}

void NamPanel::toggleFavourite (int row)
{
    const auto f = rowFile (row);
    if (f == juce::File())
        return;
    if (favoritos.contains (f))
        favoritos.removeFirstMatchingValue (f);
    else
        favoritos.add (f);
    biblioteca::gravaLista (pasta, ".favoritos", favoritos);
    if (pastaEscolhida == 1)
        filtra();
    modelosList.repaint();
}

void NamPanel::fecha()
{
    // O escolhido vai para os últimos usados (só esse: os que se ouviram de passagem não).
    const auto atual = proc.getNamModelFile (amp);
    if (atual != juce::File() && atual != inicial)
        biblioteca::juntaRecente (pasta, atual);
    if (onClose != nullptr)
        onClose();
}

bool NamPanel::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
    {
        const int n = numRows();
        if (n == 0)
            return true;
        const int sel = modelosList.getSelectedRow();
        const int novo = sel < 0 ? (key == juce::KeyPress::downKey ? 0 : n - 1)
                                 : juce::jlimit (0, n - 1, sel + (key == juce::KeyPress::downKey ? 1 : -1));
        chooseRow (novo, false);
        modelosList.scrollToEnsureRowIsOnscreen (novo);
        return true;
    }
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::escapeKey)
    {
        fecha();
        return true;
    }
    return false;
}

void NamPanel::refresh()
{
    const auto atual = proc.getNamModelFile (amp);
    if (atual != mostrado)
    {
        mostrado = atual;
        modelosList.repaint();
        repaint();
    }
}

int NamPanel::Pastas::getNumRows()
{
    // Só Todos, Favoritos, Últimos usados e as três categorias: as pastas saíram da vista
    // (pedido do utilizador, v0.30); a procura continua a encontrar pelo nome da pasta.
    return linhaPastas;
}

void NamPanel::Pastas::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    const auto nomes = panel.folderNames();
    if (row < 0 || row >= nomes.size())
        return;
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (5.0f, 2.0f);
    const bool escolhida = row == panel.pastaEscolhida;
    if (escolhida)
    {
        g.setColour (surface2.brighter (0.15f));
        g.fillRoundedRectangle (r, 7.0f);
    }
    // As de cima são do programa (traduzidas); as pastas: só o último nome, mais para dentro quanto mais funda.
    const bool fixa = row < linhasFixas;
    juce::String texto = fixa ? T (nomes[row]) : nomes[row];
    float dentro = 12.0f;
    if (! fixa)
    {
        const auto& ps = panel.pastas[(size_t) (row - linhasFixas)];
        texto = ps[ps.size() - 1];
        dentro += 14.0f + 16.0f * (float) (ps.size() - 1);
    }
    auto area = r.withTrimmedLeft (dentro).withTrimmedRight (10.0f);
    const auto categoria = categoriaDaLinha (row);
    if (categoria != biblioteca::Categoria::automatica)
    {
        // A pinta da cor da categoria e, à direita, quantos modelos tem.
        g.setColour (corDaCategoria (categoria));
        g.fillEllipse (area.getX(), area.getCentreY() - 4.5f, 9.0f, 9.0f);
        area.removeFromLeft (18.0f);
        g.setColour (muted);
        g.setFont (mono (12.0f));
        g.drawText (juce::String (panel.categoryCount (categoria)), area.removeFromRight (40.0f), juce::Justification::centredRight);
    }
    else if (row == linhaPastas)
    {
        g.setColour (muted);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (panel.pastasAbertas ? juce::String::fromUTF8 ("▾") : juce::String::fromUTF8 ("▸"),
                    area.removeFromRight (24.0f), juce::Justification::centredRight);
        if (! panel.pastasAbertas)
            texto << "  (" << (int) panel.pastas.size() << ")";
    }
    g.setColour (escolhida ? fg : row == linhaPastas ? muted : (fixa ? fg.withAlpha (0.85f) : muted));
    g.setFont (juce::FontOptions (fixa ? 17.0f : 16.0f, (fixa && row != linhaPastas) || escolhida ? juce::Font::bold : juce::Font::plain));
    g.drawFittedText (texto, area.reduced (0.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    if (row == 2 || row == 5)   // um traço depois das listas do programa e depois das categorias
    {
        g.setColour (line);
        g.fillRect (r.getX(), (float) height - 1.0f, r.getWidth(), 1.0f);
    }
}

void NamPanel::Modelos::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= panel.numRows())
        return;
    const auto& m = panel.modelos[(size_t) panel.visiveis[(size_t) row]];
    const bool tocar = m.ficheiro == panel.proc.getNamModelFile (panel.amp);
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (6.0f, 3.0f);
    g.setColour (tocar ? colours::on : selected ? surface2.brighter (0.15f) : surface2);
    g.fillRoundedRectangle (r, 8.0f);
    // A estrela, à direita: tocar nela junta ou tira dos favoritos.
    auto estrela = r.removeFromRight (r.getHeight());
    const bool fav = panel.favoritos.contains (m.ficheiro);
    g.setColour (fav ? juce::Colour (0xffffb020) : (tocar ? onInk.withAlpha (0.35f) : muted.withAlpha (0.5f)));
    g.setFont (juce::FontOptions (26.0f));
    g.drawText (fav ? juce::String::fromUTF8 ("★") : juce::String::fromUTF8 ("☆"), estrela, juce::Justification::centred);

    // A etiqueta da categoria, pequena, à esquerda da estrela.
    {
        const auto nomeCat = upper (biblioteca::nomeCategoria (m.categoria));
        const auto corCat = corDaCategoria (m.categoria);
        const auto fonte = mono (11.0f);
        const float largura = juce::GlyphArrangement::getStringWidth (fonte, nomeCat) + 16.0f;
        auto etiqueta = r.removeFromRight (largura + 6.0f).withTrimmedRight (6.0f)
                            .withSizeKeepingCentre (largura, 20.0f);
        g.setColour (tocar ? onInk.withAlpha (0.18f) : corCat.withAlpha (0.16f));
        g.fillRoundedRectangle (etiqueta, 5.0f);
        g.setColour (tocar ? onInk.withAlpha (0.55f) : corCat.withAlpha (0.55f));
        g.drawRoundedRectangle (etiqueta.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (tocar ? onInk : corCat);
        g.setFont (fonte);
        g.drawText (nomeCat, etiqueta, juce::Justification::centred);
    }

    auto texto = r.reduced (14.0f, 6.0f);
    const auto linhaNome = texto.removeFromTop (texto.getHeight() * 0.58f);
    g.setColour (tocar ? onInk : fg);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawFittedText (m.nome, linhaNome.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    juce::String info = m.pastas.joinIntoString (" / ");
    if (m.detalhe.isNotEmpty() && ! m.pastas.contains (m.detalhe))   // "ENGL · ENGL" não
        info << (info.isEmpty() ? "" : "  ·  ") << m.detalhe;
    g.setColour (tocar ? onInk.withAlpha (0.75f) : muted);
    g.setFont (mono (12.0f));
    g.drawFittedText (info, texto.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void NamPanel::Modelos::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    // A estrela (a parte da direita, um quadrado da altura da linha) muda o favorito; o resto carrega.
    if (e.mods.isPopupMenu())   // clique direito: a categoria
    {
        panel.categoryMenu (row);
        return;
    }
    const int h = panel.modelosList.getRowHeight();
    if (e.x > panel.modelosList.getVisibleRowWidth() - h)
        panel.toggleFavourite (row);
    else
        panel.chooseRow (row, false);
}

void NamPanel::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (colours::on);
    drawFitted (g, T ("MODELOS NAM DO {canal}").replace ("{canal}", amp == 0 ? "CLEAN" : amp == 1 ? "CRUNCH" : "LEAD"),
                titleArea.toFloat(), (float) titleArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (mono (12.0f));
    juce::String c;
    c << T ("{n} de {total} modelos").replace ("{n}", juce::String (numRows())).replace ("{total}", juce::String ((int) modelos.size()))
      << juce::String::fromUTF8 ("  ·  ") << T ("toque: ouvir  ·  duplo toque ou Enter: ficar  ·  ↑ ↓ andar  ·  ☆ favorito")
      << juce::String::fromUTF8 ("  ·  ") << T ("botão direito ou toque longo: categoria");
    if (modelos.empty())
        c = T ("Ainda não há modelos: em MAIS OPÇÕES, importa ficheiros .nam ou descarrega modelos gratuitos");
    g.drawText (c, countArea, juce::Justification::centredLeft, true);
}

void NamPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (juce::jmin (80, juce::jmax (56, r.getHeight() / 9)));
    back.setBounds (top.removeFromLeft (160));
    top.removeFromLeft (16);
    mais.setBounds (top.removeFromRight (juce::jmin (220, top.getWidth() / 4)));
    top.removeFromRight (10);
    semModelo.setBounds (top.removeFromRight (juce::jmin (200, top.getWidth() / 4)));
    top.removeFromRight (16);
    titleArea = top;
    r.removeFromTop (10);
    procura.setBounds (r.removeFromTop (48));
    r.removeFromTop (6);
    countArea = r.removeFromTop (20);
    r.removeFromTop (6);
    const int esquerda = getWidth() < 700 ? 0 : juce::jlimit (180, 320, r.getWidth() / 4);
    pastasList.setVisible (esquerda > 0);
    if (esquerda > 0)
    {
        pastasList.setBounds (r.removeFromLeft (esquerda));
        r.removeFromLeft (10);
    }
    modelosList.setBounds (r);
}

bool StageView::stepNamFolder (int amp, int dir)
{
    if (amp < 0 || amp > 2 || dir == 0)
        return false;
    const auto lista = modelosOrdenados (namFolder);
    const int n = (int) lista.size();
    if (n == 0)
        return false;
    const auto atual = proc.getNamModelFile (amp);
    int i = -1;
    for (int k = 0; k < n; ++k)
        if (lista[(size_t) k].ficheiro == atual)
            i = k;
    int alvo = -1;
    if (i < 0)
        alvo = dir > 0 ? 0 : n - 1;
    else
    {
        // O primeiro modelo, a andar nesse sentido, que está noutra pasta.
        const auto& daqui = lista[(size_t) i].pastas;
        for (int passo = 1; passo < n && alvo < 0; ++passo)
        {
            const int k = ((i + passo * (dir > 0 ? 1 : -1)) % n + n) % n;
            if (lista[(size_t) k].pastas != daqui)
                alvo = k;
        }
        if (alvo < 0)
            return false;   // só há uma pasta
    }
    if (dir < 0)   // para trás chega-se ao último da pasta: recua até ao primeiro dela
        while (alvo > 0 && lista[(size_t) (alvo - 1)].pastas == lista[(size_t) alvo].pastas)
            --alvo;
    juce::String erro;
    if (! proc.loadNamModel (amp, lista[(size_t) alvo].ficheiro, erro))
        showErrors (juce::StringArray (lista[(size_t) alvo].nome + ": " + erro));
    return true;
}

bool StageView::stepNamFavourite (int amp, int dir)
{
    if (amp < 0 || amp > 2 || dir == 0)
        return false;
    const auto favoritos = biblioteca::leLista (namFolder, ".favoritos");
    const int n = favoritos.size();
    if (n == 0)
        return false;
    const int i = favoritos.indexOf (proc.getNamModelFile (amp));
    const int alvo = i < 0 ? (dir > 0 ? 0 : n - 1) : ((i + (dir > 0 ? 1 : -1)) % n + n) % n;
    juce::String erro;
    if (! proc.loadNamModel (amp, favoritos[alvo], erro))
        showErrors (juce::StringArray (favoritos[alvo].getFileNameWithoutExtension() + ": " + erro));
    return true;
}

void StageView::toggleNamFavourite (int amp)
{
    const auto atual = proc.getNamModelFile (juce::jlimit (0, 2, amp));
    if (atual == juce::File())
        return;
    auto favoritos = biblioteca::leLista (namFolder, ".favoritos");
    if (favoritos.contains (atual))
        favoritos.removeFirstMatchingValue (atual);
    else
        favoritos.add (atual);
    biblioteca::gravaLista (namFolder, ".favoritos", favoritos);
    navSujo = true;
}

bool StageView::swapNamPrevious (int amp)
{
    const auto antes = proc.getPreviousNamModelFile (amp);
    if (antes == juce::File() || ! antes.existsAsFile())
        return false;
    juce::String erro;
    if (! proc.loadNamModel (amp, antes, erro))
        showErrors (juce::StringArray (antes.getFileNameWithoutExtension() + ": " + erro));
    return true;
}

void StageView::namNavAction (int acao)
{
    const int amp = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    switch (acao)
    {
        case NamNav::pastaAnterior:    stepNamFolder (amp, -1); break;
        case NamNav::anterior:         stepNamModel (amp, -1); break;
        case NamNav::seguinte:         stepNamModel (amp, 1); break;
        case NamNav::pastaSeguinte:    stepNamFolder (amp, 1); break;
        case NamNav::marcar:           toggleNamFavourite (amp); break;
        case NamNav::favoritoSeguinte: stepNamFavourite (amp, 1); break;
        case NamNav::trocar:           swapNamPrevious (amp); break;
        default: break;
    }
    navSujo = true;
}


const std::vector<biblioteca::Modelo>& StageView::modelosDaBiblioteca() const
{
    // Lê-se o disco de 10 em 10 segundos, no máximo (ou quando esqueceBiblioteca() o pede).
    const auto agora = juce::jmax ((juce::uint32) 1, juce::Time::getMillisecondCounter());
    if (bibliotecaLida == 0 || agora - bibliotecaLida > 10000)
    {
        bibliotecaGuardada = modelosOrdenados (namFolder);
        bibliotecaLida = agora;
    }
    return bibliotecaGuardada;
}

std::pair<int, int> StageView::namPosition (int amp) const
{
    std::vector<juce::File> lista;
    for (const auto& m : modelosDaBiblioteca())
        lista.push_back (m.ficheiro);
    const auto atual = proc.getNamModelFile (juce::jlimit (0, 2, amp));
    const auto it = std::find (lista.begin(), lista.end(), atual);
    return { it == lista.end() ? 0 : (int) (it - lista.begin()) + 1, (int) lista.size() };
}

bool StageView::stepNamModel (int amp, int dir)
{
    if (amp < 0 || amp > 2 || dir == 0)
        return false;
    std::vector<juce::File> lista;
    for (const auto& m : modelosDaBiblioteca())
        lista.push_back (m.ficheiro);
    const int n = (int) lista.size();
    if (n == 0)
        return false;
    const auto atual = proc.getNamModelFile (amp);
    const auto it = std::find (lista.begin(), lista.end(), atual);
    int i = it == lista.end() ? (dir > 0 ? -1 : n) : (int) (it - lista.begin());
    juce::StringArray erros;
    // Um ficheiro estragado não pára as setas: salta-se para o seguinte (e diz-se no fim).
    for (int tentativas = 0; tentativas < juce::jmin (n, 8); ++tentativas)
    {
        i = ((i + (dir > 0 ? 1 : -1)) % n + n) % n;
        juce::String erro;
        if (proc.loadNamModel (amp, lista[(size_t) i], erro))
        {
            if (! erros.isEmpty())
                showErrors (erros);
            return true;
        }
        erros.add (lista[(size_t) i].getFileNameWithoutExtension() + ": " + erro);
    }
    showErrors (erros);
    return true;
}

StageView::Menu StageView::ampMenu (int amp)
{
    esqueceBiblioteca();   // a lista abre-se sempre com o que está no disco
    using biblioteca::Cabine;
    Menu resultado;
    if (amp < 0 || amp > 2)
        return resultado;
    const auto modelos = biblioteca::modelosNam (namFolder);
    const auto atual = proc.getNamModelFile (amp);

    juce::PopupMenu menu;
    menu.addSectionHeader (T ("AMP DO {canal}").replace ("{canal}", canalNome[amp]));
    menu.addItem (1, T ("Sem modelo (som direto)"), true, atual == juce::File());

    // No topo, os favoritos e os últimos usados; depois a pesquisa. Com uma biblioteca grande,
    // escolher pela árvore das pastas cansa.
    auto nomeDe = [&] (const juce::File& f)
    {
        for (const auto& m : modelos)
            if (m.ficheiro == f)
                return m.nome + (m.pastas.isEmpty() ? juce::String() : "   (" + m.pastas.joinIntoString (" / ") + ")");
        return f.getFileNameWithoutExtension();
    };
    const auto favoritos = biblioteca::leLista (namFolder, ".favoritos");
    const auto recentes = biblioteca::leLista (namFolder, ".recentes");
    if (! favoritos.isEmpty())
    {
        menu.addSectionHeader (T ("FAVORITOS"));
        for (int i = 0; i < favoritos.size(); ++i)
            menu.addItem (5000 + i, nomeDe (favoritos[i]), true, favoritos[i] == atual);
    }
    if (! recentes.isEmpty())
    {
        menu.addSectionHeader (T ("ÚLTIMOS USADOS"));
        for (int i = 0; i < recentes.size(); ++i)
            menu.addItem (6000 + i, nomeDe (recentes[i]), true, recentes[i] == atual);
    }
    menu.addSeparator();
    menu.addItem (12, T ("Procurar um modelo..."), ! modelos.empty());
    if (atual != juce::File())
        menu.addItem (13, (favoritos.contains (atual) ? T ("Tirar dos favoritos: {nome}") : T ("Juntar aos favoritos: {nome}")).replace ("{nome}", nomeDe (atual)));
    menu.addSeparator();
    menu.addSectionHeader (T ("MODELOS NAM"));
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
        menu.addItem (2, atual.getFileNameWithoutExtension() + "   " + T ("(noutra pasta)"), true, true);
    if (modelos.empty())
        menu.addItem (3, T ("Ainda não há modelos: importa ficheiros .nam ou arrasta-os para a janela"), false, false);
    menu.addSeparator();
    menu.addItem (10, T ("Importar modelos NAM..."));
    menu.addItem (14, T ("Descarregar modelos gratuitos (tone3000.com)..."));
    if (atual != juce::File())
    {
        biblioteca::Modelo m;
        juce::String erro;
        biblioteca::leNam (atual, m, erro);
        juce::PopupMenu cabine;
        cabine.addItem (20, T ("Já tem cabine (a IR do canal não se aplica)"), true,
                        m.escolhida && m.cabine == Cabine::incluida);
        cabine.addItem (21, T ("Precisa de cabine"), true, m.escolhida && m.cabine == Cabine::precisa);
        cabine.addItem (22, T ("O que o ficheiro diz: {isto}").replace ("{isto}", etiquetaCabine (biblioteca::cabineDoTipo (m.tipo))), true, ! m.escolhida);
        menu.addSubMenu (T ("Este modelo tem cabine?"), cabine);
    }
    {
        // Calibração da entrada: vale para todos os canais (é da placa de som, não do canal).
        auto db = [] (double v, int casas)
        {
            return (v < 0.0 ? "-" : "+") + decimal (std::abs (v), casas);
        };
        const bool ligada = proc.isInputCalibrationOn();
        const double placa = proc.getInterfaceDbu();
        juce::PopupMenu cal;
        cal.addSectionHeader (T ("O NÍVEL DA TUA PLACA DE SOM A 0 dBFS (VEM NA FICHA TÉCNICA)"));
        cal.addItem (30, T ("Sem calibração: só o Drive"), true, ! ligada);
        for (int n = 0; n <= 26; ++n)
            cal.addItem (40 + n, db (n, 0) + " dBu", true, ligada && std::lround (placa) == n);
        if (atual != juce::File())
        {
            cal.addSeparator();
            const double nivel = proc.getNamInputLevel (amp);
            if (! std::isfinite (nivel))
                cal.addItem (31, T ("Este modelo não diz com que nível foi captado: não se calibra"), false, false);
            else if (ligada)
                cal.addItem (31, T ("Este modelo foi captado com a placa a {nivel} dBu: a entrada fica {db} dB")
                                     .replace ("{nivel}", db (nivel, 1)).replace ("{db}", db (proc.getNamCalibrationDb (amp), 1)), false, false);
            else
                cal.addItem (31, T ("Este modelo foi captado com a placa a {nivel} dBu").replace ("{nivel}", db (nivel, 1)), false, false);
        }
        menu.addSubMenu (ligada ? T ("Calibrar a entrada (todos os canais): placa a {nivel} dBu").replace ("{nivel}", db (placa, 0))
                                : T ("Calibrar a entrada (todos os canais): desligada"), cal);
    }
    menu.addItem (11, T ("Abrir a pasta dos modelos"));

    resultado.menu = menu;
    resultado.escolhe = [this, amp, modelos, atual, favoritos, recentes] (int escolha)
    {
        auto& p = proc;
        juce::String erro;
        // Carregar um modelo da lista põe-no no topo dos últimos usados.
        auto carrega = [&] (const juce::File& f, const juce::String& nome)
        {
            if (p.loadNamModel (amp, f, erro))
                biblioteca::juntaRecente (namFolder, f);
            else
                showErrors (juce::StringArray (nome + ": " + erro));
        };
        if (escolha == 1)
            p.clearNamModel (amp);
        else if (escolha >= 100 && escolha - 100 < (int) modelos.size())
        {
            const auto& m = modelos[(size_t) (escolha - 100)];
            carrega (m.ficheiro, m.nome);
        }
        else if (escolha >= 5000 && escolha - 5000 < favoritos.size())
            carrega (favoritos[escolha - 5000], favoritos[escolha - 5000].getFileNameWithoutExtension());
        else if (escolha >= 6000 && escolha - 6000 < recentes.size())
            carrega (recentes[escolha - 6000], recentes[escolha - 6000].getFileNameWithoutExtension());
        else if (escolha == 12)
        {
            showSearch (amp);
            return;
        }
        else if (escolha == 13 && atual != juce::File())
        {
            auto lista = favoritos;
            if (lista.contains (atual))
                lista.removeFirstMatchingValue (atual);
            else
                lista.add (atual);
            if (! biblioteca::gravaLista (namFolder, ".favoritos", lista))
                showErrors (juce::StringArray (T ("Não deu para guardar os favoritos em {pasta}").replace ("{pasta}", namFolder.getFullPathName())));
        }
        else if (escolha == 14)
        {
            // Num PC sem biblioteca: os modelos gratuitos descarregam-se do site e arrastam-se para a janela.
            juce::URL ("https://www.tone3000.com").launchInDefaultBrowser();
            return;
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
                showErrors (juce::StringArray (T ("Não deu para guardar se o modelo tem cabine em {pasta}")
                                                   .replace ("{pasta}", modelo.getParentDirectory().getFullPathName())));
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

StageView::Menu StageView::searchMenu (int amp, const juce::String& texto)
{
    Menu resultado;
    if (amp < 0 || amp > 2)
        return resultado;
    const auto modelos = biblioteca::modelosNam (namFolder);
    const auto atual = proc.getNamModelFile (amp);
    std::vector<int> achados;
    for (size_t k = 0; k < modelos.size(); ++k)
        if (biblioteca::procura (modelos[k], texto))
            achados.push_back ((int) k);

    juce::PopupMenu menu;
    menu.addSectionHeader (T ("AMP DO {canal}: MODELOS COM \"{texto}\"").replace ("{canal}", canalNome[amp]).replace ("{texto}", texto.trim()));
    constexpr int maximo = 60;
    for (size_t i = 0; i < achados.size() && i < (size_t) maximo; ++i)
    {
        const auto& m = modelos[(size_t) achados[i]];
        menu.addItem (100 + achados[i], m.nome + (m.pastas.isEmpty() ? juce::String() : "   (" + m.pastas.joinIntoString (" / ") + ")"),
                      true, m.ficheiro == atual);
    }
    if (achados.empty())
        menu.addItem (1, T ("Nenhum modelo tem estas palavras"), false, false);
    else if ((int) achados.size() > maximo)
        menu.addItem (2, T ("... e mais {n}: junta mais palavras").replace ("{n}", juce::String ((int) achados.size() - maximo)), false, false);
    menu.addSeparator();
    menu.addItem (3, T ("Procurar outra vez..."));

    resultado.menu = menu;
    resultado.escolhe = [this, amp, modelos] (int escolha)
    {
        if (escolha == 3)
        {
            showSearch (amp);
            return;
        }
        if (escolha >= 100 && escolha - 100 < (int) modelos.size())
        {
            const auto& m = modelos[(size_t) (escolha - 100)];
            juce::String erro;
            if (proc.loadNamModel (amp, m.ficheiro, erro))
                biblioteca::juntaRecente (namFolder, m.ficheiro);
            else
                showErrors (juce::StringArray (m.nome + ": " + erro));
        }
        updateAmpAndCab();
    };
    return resultado;
}

void StageView::showSearch (int amp)
{
    // Uma caixa para escrever (o nome, a marca, a pasta...) e, ao carregar em Procurar, a lista
    // dos modelos que têm todas as palavras.
    auto* janela = new juce::AlertWindow (T ("Procurar um modelo"),
                                          T ("Palavras do nome, da marca ou da pasta (por exemplo \"crunch\" ou \"clean brilhante\"):"),
                                          juce::MessageBoxIconType::NoIcon, this);
    janela->addTextEditor ("texto", ultimaProcura);
    janela->addButton (T ("Procurar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    janela->addButton (T ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<StageView> seguro (this);
    janela->enterModalState (true, juce::ModalCallbackFunction::create ([seguro, janela, amp] (int resposta)
    {
        if (resposta != 1 || seguro == nullptr)
            return;
        const auto texto = janela->getTextEditorContents ("texto").trim();
        if (texto.isEmpty())
            return;
        seguro->ultimaProcura = texto;
        seguro->showMenu (seguro->searchMenu (amp, texto), &seguro->combo->modelChip);
    }), true);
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
        menu.addSectionHeader (T ("O {canal} não tem modelo: a guitarra passa direta, sem IR").replace ("{canal}", canalNome[active]));
    else if (proc.cabinetSkipped (active))
        menu.addSectionHeader (T ("O modelo do {canal} já tem cabine: a IR não se aplica").replace ("{canal}", canalNome[active]));
    menu.addItem (1, T ("Cabine desligada (nos três canais)"), true, ! cabOn);
    menu.addItem (2, T ("Sem IR no {canal}").replace ("{canal}", canalNome[active]), true, cabOn && ir == juce::File());
    menu.addSeparator();
    menu.addSectionHeader (T ("IR DO {canal}").replace ("{canal}", canalNome[active]));
    Arvore arvore;
    for (size_t k = 0; k < lista.size(); ++k)
        arvore.junta (biblioteca::subpastas (lista[k], irFolder), (int) k);
    const bool irNaLista = std::any_of (lista.begin(), lista.end(), [&] (const juce::File& f) { return f == ir; });
    arvore.enche (menu, 100, [&] (int k) { return lista[(size_t) k].getFileNameWithoutExtension(); },
                  [&] (int k) { return cabOn && lista[(size_t) k] == ir; });
    if (ir != juce::File() && ! irNaLista)
        menu.addItem (5, ir.getFileNameWithoutExtension() + "   " + T ("(noutra pasta)"), true, cabOn);
    if (lista.empty())
        menu.addItem (6, T ("Ainda não há IR: importa ficheiros .wav ou arrasta-os para a janela"), false, false);
    menu.addSeparator();
    menu.addItem (10, T ("Importar IR de cabine..."));
    menu.addItem (11, T ("Abrir a pasta das IR"));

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
                showErrors (juce::StringArray (f.getFileName() + ": " + T ("não deu para ler a IR")));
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
    chooser = std::make_unique<juce::FileChooser> (T ("Importar modelos NAM (podes escolher vários)"),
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
    chooser = std::make_unique<juce::FileChooser> (T ("Importar IR de cabine (podes escolher várias)"),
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
    esqueceBiblioteca();   // vêm modelos novos
    navSujo = true;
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
            erros.add (f.getFileName() + ": " + T ("tem {n} ficheiros (mais de {max}); importa-os em grupos mais pequenos.")
                                                   .replace ("{n}", juce::String (dentro.size())).replace ("{max}", juce::String (maximoPorPasta)));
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
            erros.add (primeiraIr.getFileName() + ": " + T ("não deu para ler a IR"));
    }
    updateAmpAndCab();
    return erros;
}

void StageView::mostraVersaoNova (bool ha)
{
    if (ha == updateButton.isVisible())
        return;
    updateButton.setVisible (ha);
    resized();
}

void StageView::abreAtualizacao()
{
    const auto pub = verificaVersao.ultima();
    if (instalaAtualizacao == nullptr || ! atualizacao::podeAtualizarAqui (pub, true))
    {
        // O plugin, o Mac, ou uma versão publicada sem o sha256: o site, como antes da 0.28.
        if (abreSite != nullptr)
            abreSite();
        return;
    }
    const auto trabalho = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Tonedraw-atualizar");
    janelaAtualizar = std::make_unique<atualizacao::Janela> (pub, trabalho);
    juce::Component::SafePointer<StageView> eu (this);
    janelaAtualizar->onFechar = [eu]
    {
        // Depois do clique (o botão que chama isto é da janela).
        juce::MessageManager::callAsync ([eu] { if (eu != nullptr) eu->fechaAtualizacao(); });
    };
    janelaAtualizar->onSite = [eu] { if (eu != nullptr && eu->abreSite != nullptr) eu->abreSite(); };
    janelaAtualizar->onInstalar = [eu, pub] (const juce::File& pasta)
    {
        if (eu == nullptr || eu->instalaAtualizacao == nullptr)
            return juce::Result::fail ("sem instalaAtualizacao");
        return eu->instalaAtualizacao (pub, pasta);
    };
    addAndMakeVisible (*janelaAtualizar);
    janelaAtualizar->setBounds (getLocalBounds());
    janelaAtualizar->grabKeyboardFocus();
}

void StageView::fechaAtualizacao()
{
    janelaAtualizar.reset();
}

void StageView::mostraResultadoDaAtualizacao (const juce::File& ficheiro)
{
    const auto r = atualizacao::leResultado (ficheiro);
    if (! r.existe)
        return;
    registo::escreve (juce::String::fromUTF8 ("Atualizar: resultado da instalação: estado=") + r.estado + ", vst3=" + r.vst3 + ", versao=" + r.versao);
    ficheiro.deleteFile();
    const auto aviso = atualizacao::avisoDoResultado (r);
    if (aviso.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, T ("Atualização"), aviso, "OK", this);
}

void StageView::showErrors (const juce::StringArray& errors)
{
    if (errors.isEmpty())
        return;
    registo::escreve ("Erro mostrado: " + errors.joinIntoString (" | "));
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                            errors.size() == 1 ? T ("Não deu para importar") : T ("Alguns ficheiros não entraram"),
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
    if (arrastoId.isNotEmpty())
    {
        // A arrastar um pedal: o mosaico fica marcado, uma barra mostra onde fica e o nome segue o dedo.
        if (auto* t = tileFor (arrastoId))
        {
            g.setColour (bg.withAlpha (0.55f));
            g.fillRoundedRectangle (t->getBounds().toFloat().reduced (1.0f), 12.0f);
        }
        if (! arrastoBarra.isEmpty())
        {
            g.setColour (warn);
            g.fillRoundedRectangle (arrastoBarra.toFloat(), 3.0f);
        }
        const auto letra = mono (13.0f).boldened();
        // Por cima da outra fila, cheia (v0.34): diz porque não cai lá.
        const auto nome = arrastoCheia ? T ("FILA CHEIA: TIRA UM PEDAL (×)") : T (arrastoId);
        const float w = juce::GlyphArrangement::getStringWidth (letra, nome) + 28.0f;
        const auto etiqueta = juce::Rectangle<float> (w, 32.0f).withCentre (arrastoPonto.toFloat().translated (0.0f, -30.0f));
        g.setColour (surface2.withAlpha (0.95f));
        g.fillRoundedRectangle (etiqueta, 8.0f);
        g.setColour (warn);
        g.drawRoundedRectangle (etiqueta, 8.0f, 2.0f);
        g.setColour (fg);
        g.setFont (letra);
        g.drawText (nome, etiqueta, juce::Justification::centred);
    }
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
    drawFitted (g, T ("LARGA PARA IMPORTAR"), caixa.removeFromTop (60.0f).reduced (16.0f, 8.0f), 44.0f);
    const int active = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    const juce::String destino (canalNome[active]);
    g.setColour (muted);
    g.setFont (mono (13.0f));
    g.drawFittedText (upper (T ("o modelo NAM e a IR ficam no {canal} (o canal escolhido)").replace ("{canal}", destino)),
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
                const bool outraZona = acao == Acao::mover && arrastou && ! disposicao::zonaPermitida (id, view.layout.zonaAtual (mosaico));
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
                                   ? T ("Larga aqui para uma fila nova em {zona}").replace ("{zona}", T (disposicao::nomeDaZona (view.layout.zonaAtual (id).isNotEmpty() ? view.layout.zonaAtual (id) : disposicao::zonaDe (id))))
                                   : T ("Larga aqui um mosaico para uma fila nova na zona dele");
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
        for (size_t f = 0; f < view.geometry.size() && f < view.layout.filas.size(); ++f)
        {
            if (! disposicao::zonaPermitida (id, view.layout.filas[f].zona))   // v0.34: os pedais, nas duas filas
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
                                            "SINTETIZADOR", "ARPEJO", "LOOPER", "GATE", "OVERDRIVE", "TREMOLO", "PHASER",
                                            "UNIVIBE", "PARAM EQ", "AUTO-WAH", "PITCH", "FLANGER", "SLICER" };   // a ordem de addPedal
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
    proc.setPoupanca (layout.poupanca);
    if (layout.tema != appliedTheme)
    {
        aplicaTema (layout.tema);
        appliedTheme = layout.tema;
        menuLook.setColour (juce::PopupMenu::backgroundColourId, surface);
        menuLook.setColour (juce::PopupMenu::textColourId, fg);
        menuLook.setColour (juce::PopupMenu::headerTextColourId, muted);
        menuLook.setColour (juce::PopupMenu::highlightedBackgroundColourId, surface.overlaidWith (fg.withAlpha (0.16f)));
        menuLook.setColour (juce::PopupMenu::highlightedTextColourId, fg);
        // As janelas do JUCE que o Palco não desenha (perguntas, guardar o preset): as cores do tema.
        auto& aspeto = getLookAndFeel();
        aspeto.setColour (juce::AlertWindow::backgroundColourId, surface);
        aspeto.setColour (juce::AlertWindow::textColourId, fg);
        aspeto.setColour (juce::AlertWindow::outlineColourId, line);
        aspeto.setColour (juce::TextEditor::backgroundColourId, bg);
        aspeto.setColour (juce::TextEditor::textColourId, fg);
        aspeto.setColour (juce::TextEditor::outlineColourId, line);
        aspeto.setColour (juce::TextButton::buttonColourId, surface2);
        aspeto.setColour (juce::TextButton::textColourOffId, fg);
        aspeto.setColour (juce::Label::textColourId, fg);
        aspeto.setColour (juce::ComboBox::backgroundColourId, surface2);
        aspeto.setColour (juce::ComboBox::textColourId, fg);
        aspeto.setColour (juce::PopupMenu::backgroundColourId, surface);
        aspeto.setColour (juce::PopupMenu::textColourId, fg);
        aspeto.setColour (juce::PopupMenu::highlightedBackgroundColourId, surface.overlaidWith (fg.withAlpha (0.16f)));
        aspeto.setColour (juce::PopupMenu::highlightedTextColourId, fg);
        // O logótipo é creme: num tema claro passa à cor do texto.
        logo = logotipo::cria();
        if (logo != nullptr && temaClaro())
            logo->replaceColour (juce::Colour (0xffece8e0), colours::texFundo);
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
    // Estes três têm uma parte que muda: o texto vai já na língua em uso (ver BarButton::feito).
    hiddenButton.feito = themeButton.feito = styleButton.feito = true;
    hiddenButton.setButtonText (T ("Escondidos ({n})").replace ("{n}", juce::String (layout.escondidos.size())));
    for (const auto& t : disposicao::temas())
        if (layout.tema == t.id)
            themeButton.setButtonText (T ("Tema: {nome}").replace ("{nome}", T (t.nome)));
    for (const auto& e : disposicao::estilos())
        if (layout.estilo == e.id)
            styleButton.setButtonText (T ("Estilo: {nome}").replace ("{nome}", T (e.nome)));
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
    for (auto* b : { &hiddenButton, &themeButton, &styleButton, &resetButton, &doneButton })
        b->setVisible (on);
    editButton.setVisible (! on);
    styleTopButton.setVisible (! on && ! concert);
    temaAntes.setVisible (! on && ! concert);
    temaDepois.setVisible (! on && ! concert);
    audioButton.setVisible (! on && ! concert && audioSettingsAction != nullptr);
    resized();
    repaint();
}

void StageView::setAudioSettingsAction (std::function<void()> action)
{
    audioSettingsAction = std::move (action);
    audioButton.setVisible (audioSettingsAction != nullptr && ! editing && ! concert);
    resized();
}

void StageView::setLayoutFile (const juce::File& f)
{
    layoutFile = f;
    layout = disposicao::Disposicao::le (f);
    applyLayout (false);
}

bool StageView::moveTile (const juce::String& id, int row, int position, const juce::String& zona)
{
    if (! layout.move (id, row, position, zona))
        return false;
    arrumaLoop();
    enviaOrdemAoSom();   // a ordem dos mosaicos é a do som
    applyLayout (true);
    return true;
}

// --- Ligar a guitarra (a lista da primeira vez) ---

void StageView::openChecklist()
{
    if (estadoDaPlaca == nullptr || primeiraVez != nullptr)
        return;
    closePanel();
    PrimeiraVez::Fontes f;
    f.placa = estadoDaPlaca;
    f.entradaDb = [this] { return inputDb; };
    f.entradaClip = [this] { return inputClipFrames > 0; };
    f.temModelo = [this]
    {
        for (int a = 0; a < 3; ++a)
            if (proc.getNamModelFile (a) != juce::File())
                return true;
        return false;
    };
    f.modelosNaBiblioteca = [this] { return (int) biblioteca::modelosNam (namFolder).size(); };
    f.irsNaBiblioteca = [this] { return (int) biblioteca::irs (irFolder).size(); };
    f.abrePlaca = [this] { if (audioSettingsAction != nullptr) audioSettingsAction(); };
    f.tocaTeste = [this] { proc.tocaSomDeTeste(); };
    f.medeRuido = [this] { proc.learnNoise (2.0); };
    f.estadoDoRuido = [this] { return proc.isLearningNoise() ? 1 : std::isnan (gateLearnedDb) ? 0 : 2; };
    f.ruidoDb = [this] { return gateLearnedDb; };
    juce::Component::SafePointer<StageView> eu (this);
    f.abreLista = [eu]
    {
        // A lista dos modelos fica por cima; a de "Ligar a guitarra" volta quando ela fechar.
        if (eu == nullptr)
            return;
        eu->closeChecklist (false);
        eu->openNamPanel (juce::jlimit (0, 2, (int) eu->proc.params.getRawParameterValue ("amp")->load()));
    };
    f.abreTone3000 = [] { juce::URL ("https://www.tone3000.com").launchInDefaultBrowser(); };   // o mesmo da lista do amp
    primeiraVez = std::make_unique<PrimeiraVez> (std::move (f));
    primeiraVez->onFeito = [eu] { if (eu != nullptr) eu->closeChecklist (false); };
    primeiraVez->onNaoMostrar = [eu] { if (eu != nullptr) eu->closeChecklist (true); };
    addAndMakeVisible (*primeiraVez);
    primeiraVez->setBounds (getLocalBounds());
    if (isShowing())
        primeiraVez->grabKeyboardFocus();
    primeiraVezVista = true;
}

void StageView::closeChecklist (bool naoMostrarMais)
{
    if (primeiraVez == nullptr)
        return;
    // Fica escrito que já se viu (ou que não se quer ver): não volta a abrir sozinha na primeira vez.
    const auto f = ficheiroPrimeiraVez != juce::File() ? ficheiroPrimeiraVez : pastaUtilizador().getChildFile ("PrimeiraVez.txt");
    if (naoMostrarMais || f.loadFileAsString().trim() != "nao-mostrar")
        f.getParentDirectory().createDirectory() && f.replaceWithText (naoMostrarMais ? "nao-mostrar" : "feito");
    // Não se apaga já: isto pode vir de um clique num botão dela (apaga-se no próximo refresh).
    removeChildComponent (primeiraVez.get());
    primeiraVezFora = std::move (primeiraVez);
    repaint();
}

void StageView::verificaPrimeiraVez (double segundos)
{
    if (estadoDaPlaca == nullptr || primeiraVez != nullptr || primeiraVezVista || panel != nullptr || namPanel != nullptr
        || janelaAtualizar != nullptr || editing || concert)
        return;
    const auto f = ficheiroPrimeiraVez != juce::File() ? ficheiroPrimeiraVez : pastaUtilizador().getChildFile ("PrimeiraVez.txt");
    const auto marca = f.loadFileAsString().trim();
    if (marca == "nao-mostrar")
        return;
    const auto placa = estadoDaPlaca();
    // A primeira vez, sem placa escolhida, ou com a entrada calada 20 s seguidos depois de abrir.
    bool abrir = marca.isEmpty() || ! placa.escolhida;
    if (inputDb > -80.0f)
        silencioDesde = -1.0;
    else if (silencioDesde < 0.0)
        silencioDesde = segundos;
    abrir = abrir || (silencioDesde >= 0.0 && segundos - silencioDesde >= 20.0 && segundos < 120.0);
    if (abrir)
        openChecklist();
}

// --- A ordem do som dos pedais ---

namespace
{
    // Os pedais cuja ordem é a do som (os mesmos do processador): os da frente e os do loop que se
    // movem. v0.34: qualquer deles pode estar em qualquer das duas filas.
    const juce::StringArray& pedaisQueMovem()
    {
        static const juce::StringArray todos = []
        {
            juce::StringArray lista;
            for (auto* id : BactoneProcessor::pedaisFrente)
                lista.add (id);
            for (auto* id : BactoneProcessor::pedaisLoop)
                lista.add (id);
            return lista;
        }();
        return todos;
    }

    const char* zonaDaCadeia (int cadeia) { return cadeia == 0 ? "frente" : "loop"; }
}

juce::StringArray StageView::ordemNoPalco (int cadeia) const
{
    juce::StringArray ids;
    const juce::String zona = zonaDaCadeia (cadeia);
    for (const auto& f : layout.filas)
        if (f.zona == zona)
            for (const auto& m : f.mosaicos)
                if (pedaisQueMovem().contains (m.id))
                    ids.add (m.id);
    return ids;
}

juce::String StageView::zonaDoSom (const juce::String& id) const
{
    // Onde o pedal soa (o processador manda); os que não mudam de fila, a zona de sempre.
    if (const int c = proc.getPedalChain (id); c >= 0)
        return zonaDaCadeia (c);
    return disposicao::zonaDe (id);
}

void StageView::enviaOrdemAoSom()
{
    // Os à vista, pela ordem dos mosaicos e na cadeia da fila onde estão; os escondidos ficam na
    // cadeia onde estavam, a seguir, pela ordem que tinham.
    juce::StringArray ordem[2];
    for (int c = 0; c < 2; ++c)
        ordem[c] = ordemNoPalco (c);
    for (int c = 0; c < 2; ++c)
        for (const auto& id : proc.getPedalOrder (c))
            if (! ordem[0].contains (id) && ! ordem[1].contains (id))
                ordem[c].add (id);
    if (ordem[0] != proc.getPedalOrder (0) || ordem[1] != proc.getPedalOrder (1))
        proc.setPedalOrders (ordem[0], ordem[1]);
    atualizaAvisosDosPedais();
}

bool StageView::trazOrdemDoSom()
{
    bool mudou = false;
    // v0.34: primeiro, cada mosaico à vista vai para a fila da cadeia onde soa (um preset com o
    // pedal na outra cadeia muda-o de fila), no fim dela.
    for (const auto& id : pedaisQueMovem())
    {
        const auto agora = layout.zonaAtual (id), quer = zonaDoSom (id);
        if (agora.isEmpty() || agora == quer)
            continue;
        mudou = layout.move (id, layout.ultimaFila (quer), 1000, quer) || mudou;
    }

    // Os mosaicos à vista de cada cadeia passam à ordem do som, nos mesmos lugares (cada lugar
    // fica com a sua largura; o mosaico leva a sua cor).
    for (int c = 0; c < 2; ++c)
    {
        const auto noPalco = ordemNoPalco (c);
        juce::StringArray doSom;
        for (const auto& id : proc.getPedalOrder (c))
            if (noPalco.contains (id))
                doSom.add (id);
        if (doSom == noPalco)
            continue;
        mudou = true;
        const juce::String zona = zonaDaCadeia (c);
        std::vector<disposicao::Mosaico*> lugares;
        std::vector<disposicao::Mosaico> mosaicos;
        for (auto& f : layout.filas)
            if (f.zona == zona)
                for (auto& m : f.mosaicos)
                    if (pedaisQueMovem().contains (m.id))
                    {
                        lugares.push_back (&m);
                        mosaicos.push_back (m);
                    }
        for (size_t k = 0; k < lugares.size(); ++k)
            for (const auto& m : mosaicos)
                if (m.id == doSom[(int) k])
                {
                    lugares[k]->id = m.id;
                    lugares[k]->cor = m.cor;
                }
    }
    arrumaLoop();
    atualizaAvisosDosPedais();
    return mudou;
}

juce::String StageView::avisoDoPedal (const juce::String& id)
{
    auto* t = tileFor (id);
    return t != nullptr ? t->aviso : juce::String();
}

void StageView::atualizaAvisosDosPedais()
{
    // Uma etiqueta discreta (v0.34) onde o sítio é estranho, sem o proibir: o octaver, o pitch e o
    // auto-wah no loop (ouvem as notas e a dinâmica da guitarra; depois do amp, com distorção e
    // compressão, enganam-se), um pedal mono no loop depois do chorus ou do flanger (o estéreo fica
    // mono) e o chorus ou o flanger em frente (o amp é mono: eles também).
    const auto loop = proc.getPedalOrder (1);
    int estereo = loop.size();   // o primeiro que faz o estéreo no loop
    for (const char* faz : { "CHORUS", "FLANGER" })
        if (const int k = loop.indexOf (faz); k >= 0)
            estereo = juce::jmin (estereo, k);
    for (const auto& id : pedaisQueMovem())
    {
        auto* t = tileFor (id);
        if (t == nullptr)
            continue;
        juce::String aviso;
        const int noLoop = loop.indexOf (id);
        const bool daFrente = BactoneProcessor::defaultPedalChain (id) == 0;
        if ((id == "OCTAVER" || id == "PITCH" || id == "AUTO-WAH") && noLoop >= 0)
            aviso = "MELHOR EM FRENTE";
        else if (daFrente && noLoop > estereo)
            aviso = "SOMA EM MONO";
        else if ((id == "CHORUS" || id == "FLANGER") && noLoop < 0)
            aviso = "FICA MONO";
        if (t->aviso != aviso)
        {
            t->aviso = aviso;
            t->repaint();
        }
    }
}

void StageView::arrumaLoop()
{
    // No loop, o delay e o reverb (estéreo) ficam sempre no fim, por esta ordem: é a ordem do som.
    std::vector<disposicao::Mosaico*> lugares;
    for (auto& f : layout.filas)
        if (f.zona == "loop")
            for (auto& m : f.mosaicos)
                lugares.push_back (&m);
    std::vector<disposicao::Mosaico> ordem;
    for (auto* m : lugares)
        ordem.push_back (*m);
    auto peso = [] (const disposicao::Mosaico& m) { return m.id == "REVERB" ? 2 : m.id == "DELAY" ? 1 : 0; };
    std::stable_sort (ordem.begin(), ordem.end(), [&] (const auto& a, const auto& b) { return peso (a) < peso (b); });
    for (size_t k = 0; k < lugares.size(); ++k)
    {
        lugares[k]->id = ordem[k].id;
        lugares[k]->cor = ordem[k].cor;
    }
}

void StageView::arrastaPedal (const juce::String& id, juce::Point<int> p, int fase)
{
    if (editing || concert)
        return;
    if (fase == 0)
        arrastoId = id;
    if (arrastoId != id)
        return;
    arrastoPonto = p;
    // O lugar: na fila onde está o rato (ou a mais próxima) entre as que o pedal pode ocupar (v0.34:
    // os pedais das duas cadeias passam de uma fila para a outra), antes do primeiro mosaico cujo
    // centro fica à direita. Uma cadeia sem pedais à vista conta com o espaço vazio dela.
    const auto zonaAgora = layout.zonaAtual (id);
    arrastoFila = -1;
    arrastoPos = 0;
    arrastoZona = {};
    arrastoCheia = false;
    int melhor = std::numeric_limits<int>::max();
    auto distancia = [&p] (juce::Rectangle<int> a)
    {
        return p.y < a.getY() ? a.getY() - p.y : p.y > a.getBottom() ? p.y - a.getBottom() : 0;
    };
    for (size_t f = 0; f < geometry.size() && f < layout.filas.size(); ++f)
    {
        if (! disposicao::zonaPermitida (id, layout.filas[f].zona) || geometry[f].area.isEmpty())
            continue;
        if (const int dist = distancia (geometry[f].area); dist < melhor)
        {
            melhor = dist;
            arrastoFila = (int) f;
            arrastoZona = layout.filas[f].zona;
        }
    }
    juce::Rectangle<int> vazio;
    for (int c = 0; c < 2; ++c)
    {
        const juce::String zona = c == 0 ? "frente" : "loop";
        if (cadeias[(size_t) c].vazio.isEmpty() || layout.ultimaFila (zona) < (int) layout.filas.size()
            || ! disposicao::zonaPermitida (id, zona))
            continue;
        if (const int dist = distancia (cadeias[(size_t) c].vazio); dist < melhor)
        {
            melhor = dist;
            arrastoFila = (int) layout.filas.size();   // uma fila nova nessa zona
            arrastoZona = zona;
            vazio = cadeias[(size_t) c].vazio;
        }
    }
    // Para a outra fila só se houver lugar (4 em cada; o × tira um para pôr outro).
    if (arrastoFila >= 0 && arrastoZona != zonaAgora && zonaAgora.isNotEmpty() && pedaisNaZona (arrastoZona) >= lugaresPorCadeia)
    {
        arrastoCheia = true;
        arrastoFila = -1;
    }
    arrastoBarra = {};
    if (arrastoFila >= 0 && arrastoFila == (int) layout.filas.size())
        arrastoBarra = { vazio.getX() + 4, vazio.getY(), 6, vazio.getHeight() };
    else if (arrastoFila >= 0)
    {
        const auto& linha = geometry[(size_t) arrastoFila];
        int x = linha.tiles.empty() ? linha.area.getX() : linha.tiles.front().second.getX() - gap / 2;
        for (const auto& [mosaico, area] : linha.tiles)
            if (area.getCentreX() < p.x)
            {
                ++arrastoPos;
                x = area.getRight() + gap / 2;
            }
        const auto ref = linha.tiles.empty() ? linha.area : linha.tiles.front().second;
        arrastoBarra = { x - 3, ref.getY(), 6, ref.getHeight() };
    }
    if (fase == 2)
    {
        const auto fila = arrastoFila, pos = arrastoPos;
        const auto zona = arrastoZona;
        arrastoId = {};
        arrastoBarra = {};
        arrastoCheia = false;
        if (fila >= 0)
        {
            // Largar à direita de si próprio, na mesma fila, conta o lugar que ele deixa.
            int posicao = pos;
            if (fila < (int) layout.filas.size())
            {
                const auto& ms = layout.filas[(size_t) fila].mosaicos;
                for (int k = 0; k < (int) ms.size() && k < pos; ++k)
                    if (ms[(size_t) k].id == id)
                        --posicao;
            }
            moveTile (id, fila, juce::jmax (0, posicao), zona);
        }
        repaint();
        return;
    }
    repaint();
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
    // Só as cores: o som não sabe nada disto, e os painéis abertos ficam (repintam-se).
    layout.tema = theme;
    applyLayout (true);
    if (panel != nullptr)
        panel->repaint();
}

void StageView::setPoupanca (bool on)
{
    // Uma preferência do programa (Palco.json), não do preset: não mexe no estado do som.
    layout.poupanca = on;
    proc.setPoupanca (on);
    layout.grava (layoutFile);
    repaint (cpuArea);
    repaint (statsArea);
}

bool StageView::notaCarga (float carga)
{
    cargaAltaSeguida = carga >= 0.8f ? cargaAltaSeguida + 1 : 0;
    if (cargaAltaSeguida < 40 || layout.poupanca || layout.poupancaSugerida)
        return false;
    layout.poupancaSugerida = true;   // uma vez só
    layout.grava (layoutFile);
    if (onSugerePoupanca != nullptr)
    {
        onSugerePoupanca();
        return true;
    }
    juce::Component::SafePointer<StageView> safe (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, T ("CPU alto"),
                                        T ("O processador está acima de 80 % há algum tempo e o som pode estalar. Ligar a poupança de CPU? "
                                           "(A Qualidade das distorções fica em Normal, a Mola usa um tanque só e o ecrã repinta menos vezes. "
                                           "Muda-se no menu Estilo.)"),
                                        T ("Ligar"), T ("Agora não"), this,
                                        juce::ModalCallbackFunction::create ([safe] (int r)
                                        {
                                            if (r == 1 && safe != nullptr)
                                                safe->setPoupanca (true);
                                        }));
    return true;
}

void StageView::stepTheme (int passo)
{
    // O tema anterior ou o seguinte da lista, às voltas.
    const auto& lista = disposicao::temas();
    int k = 0;
    for (int i = 0; i < (int) lista.size(); ++i)
        if (layout.tema == lista[(size_t) i].id)
            k = i;
    const int n = (int) lista.size();
    setTheme (lista[(size_t) (((k + passo) % n + n) % n)].id);
}

void StageView::setLanguage (lingua::Lingua l)
{
    // Os textos estão guardados em português e traduzem-se ao pintar: basta fechar o que estiver
    // aberto (os painéis nascem com a língua do momento) e voltar a arrumar e a pintar tudo.
    lingua::escolhe (l);
    closePanel();
    applyLayout (false);
    for (auto* c = getParentComponent(); c != nullptr; c = c->getParentComponent())
        c->repaint();
}

void StageView::setStyle (const juce::String& estilo)
{
    layout.estilo = estilo;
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
            { "COMPRESSOR", "comp_on" }, { "OCTAVER", "oct_on" }, { "FUZZ", "fuzz_on" }, { "OVERDRIVE", "od_on" }, { "BOOST", "boost_on" }, { "PHASER", "phaser_on" }, { "UNIVIBE", "univibe_on" }, { "PARAM EQ", "peq_on" },
            { "AUTO-WAH", "awah_on" }, { "PITCH", "pitch_on" }, { "FLANGER", "flanger_on" }, { "SLICER", "slicer_on" },
            { "EQ", "geq_on" }, { "CHORUS", "chorus_on" }, { "TREMOLO", "trem_on" }, { "DELAY", "delay_on" }, { "REVERB", "reverb_on" } };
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

float StageView::alturaDoNome (const juce::String& pedal)
{
    auto* t = dynamic_cast<PedalTile*> (tileFor (pedal));
    return t != nullptr ? t->getNameHeight() : 0.0f;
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

int StageView::pedaisNaZona (const juce::String& zona) const
{
    int n = 0;
    for (const auto& f : layout.filas)
        if (f.zona == zona)
            n += (int) f.mosaicos.size();
    return n;
}

StageView::Menu StageView::addPedalMenu (int cadeia)
{
    Menu resultado;
    const juce::String zona (cadeia == 0 ? "frente" : "loop");
    // Os escondidos que soam nesta cadeia, pela ordem de sempre; depois (v0.34) os da outra, que
    // passam para esta.
    juce::StringArray faltam, ordem;
    for (int outra = 0; outra < 2; ++outra)
        for (const auto& id : pedaisDaZona (outra == 0 ? zona : juce::String (cadeia == 0 ? "loop" : "frente")))
            if (layout.escondidos.contains (id) && disposicao::zonaPermitida (id, zona) && (zonaDoSom (id) == zona) == (outra == 0))
                faltam.add (id);
    ordem = pedaisDaZona (zona);

    // Cada lado tem 4 lugares: com eles cheios, tira-se um pedal (o ×) para pôr outro.
    const bool cheia = pedaisNaZona (zona) >= lugaresPorCadeia;
    juce::PopupMenu menu;
    menu.addSectionHeader (cadeia == 0 ? T ("JUNTAR EM FRENTE (ANTES DO AMP)") : T ("JUNTAR NO LOOP (DEPOIS DO AMP)"));
    if (cheia)
        menu.addItem (1001, T ("Os 4 lugares estão ocupados: tira um pedal (o ×) para pôr outro"), false, false);
    for (int k = 0; k < faltam.size(); ++k)
        menu.addItem (1 + k, T (faltam[k]), ! cheia);   // o id do mosaico é o nome dele em português
    if (faltam.isEmpty())
        menu.addItem (1000, T ("Já estão todos"), false, false);
    resultado.menu = menu;
    resultado.escolhe = [this, zona, ordem, faltam] (int escolha)
    {
        if (escolha < 1 || escolha > faltam.size() || pedaisNaZona (zona) >= lugaresPorCadeia)
            return;
        // Entra na última fila da zona, no lugar que lhe cabe pela ordem de sempre (um da outra
        // cadeia, no fim).
        const auto id = faltam[escolha - 1];
        const int fila = layout.ultimaFila (zona);
        const int meu = ordem.contains (id) ? ordem.indexOf (id) : std::numeric_limits<int>::max();
        int posicao = 0;
        if (fila < (int) layout.filas.size())
            for (const auto& m : layout.filas[(size_t) fila].mosaicos)
                if (ordem.indexOf (m.id) < meu && ordem.contains (m.id))
                    ++posicao;
        moveTile (id, fila, posicao, zona);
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
    const auto r = areaCabos.toFloat();

    std::vector<std::pair<juce::Path, int>> cabos;   // o cabo e a cadeia (0 em frente, 1 loop)
    if (emCadeia)
    {
        // Cadeia numa linha: os pedais em frente à esquerda do amp e os do loop à direita. A guitarra
        // entra pela esquerda da fila em frente, sai pela direita, desce à faixa por baixo e vai ao
        // INPUT; o SEND desce à faixa, vai à esquerda da fila do loop, atravessa-a e volta por
        // baixo ao RETURN.
        const auto faixa = faixaCabos.toFloat();
        const float yGuitarra = faixa.getY() + faixa.getHeight() * 0.3f, ySend = faixa.getY() + faixa.getHeight() * 0.55f,
                    yRet = faixa.getY() + faixa.getHeight() * 0.82f;
        {
            const auto fila = cadeias[0].primeiraFila.toFloat();
            const float xDepois = fila.getRight() + (float) gap * 0.5f + 6.0f;
            juce::Path p;
            p.startNewSubPath (fila.getX() - 6.0f, fila.getCentreY());
            p.lineTo (xDepois, fila.getCentreY());
            p.lineTo (xDepois, yGuitarra);
            p.lineTo (input.x, yGuitarra);
            p.lineTo (input.x, baixoDoAmp);
            cabos.push_back ({ p, 0 });
        }
        if (! cadeias[1].primeiraFila.isEmpty())
        {
            const auto fila = cadeias[1].primeiraFila.toFloat();
            const float xAntes = fila.getX() - (float) gap * 0.5f - 6.0f, xDepois = fila.getRight() + 6.0f;
            juce::Path p;
            p.startNewSubPath (send.x, baixoDoAmp);
            p.lineTo (send.x, ySend);
            p.lineTo (xAntes, ySend);
            p.lineTo (xAntes, fila.getCentreY());
            p.lineTo (xDepois, fila.getCentreY());
            p.lineTo (xDepois, yRet);
            p.lineTo (ret.x, yRet);
            p.lineTo (ret.x, baixoDoAmp);
            cabos.push_back ({ p, 1 });
        }
    }
    else if (ladoALado)
    {
        // Os pedais estão à direita do amp: os cabos descem das fichas para a faixa por baixo e
        // seguem por ela (o RETURN por cima, o SEND a meio e o da guitarra por baixo).
        const auto faixa = faixaCabos.toFloat();
        const auto col = colunaPedais.toFloat();
        const float yRet = faixa.getY() + faixa.getHeight() * 0.25f, ySend = faixa.getY() + faixa.getHeight() * 0.5f,
                    yGuitarra = faixa.getY() + faixa.getHeight() * 0.78f;
        {
            const auto& frente = cadeias[0];
            const float yFila = (float) frente.primeiraFila.getCentreY(), xFim = col.getRight() - (float) caboMargem + 7.0f;
            juce::Path p;
            p.startNewSubPath ((float) frente.fonte.getRight(), yFila);
            p.lineTo (xFim, yFila);
            p.lineTo (xFim, yGuitarra);
            p.lineTo (input.x, yGuitarra);
            p.lineTo (input.x, baixoDoAmp);
            cabos.push_back ({ p, 0 });
        }
        if (! cadeias[1].primeiraFila.isEmpty() && combo->fichaEmCima (1))
        {
            // O loop está por cima: os cabos saem do topo do amp e passam por cima dos títulos (no
            // intervalo que fica por baixo do cabeçalho), o RETURN mais acima.
            const float yLoop = (float) cadeias[1].primeiraFila.getCentreY();
            const float xEsquerda = col.getX() + 7.0f, xDireita = col.getRight() - 7.0f;
            const float topo = (float) colunaPedais.getY();
            const float ySendTopo = topo - 1.0f, yRetTopo = topo - 7.0f;
            juce::Path p;
            p.startNewSubPath (send.x, send.y);
            p.lineTo (send.x, ySendTopo);
            p.lineTo (xEsquerda, ySendTopo);
            p.lineTo (xEsquerda, yLoop);
            p.lineTo (xDireita, yLoop);
            p.lineTo (xDireita, yRetTopo);
            p.lineTo (ret.x, yRetTopo);
            p.lineTo (ret.x, ret.y);
            cabos.push_back ({ p, 1 });
        }
        else if (! cadeias[1].primeiraFila.isEmpty())
        {
            const float yLoop = (float) cadeias[1].primeiraFila.getCentreY();
            const float xEsquerda = col.getX() + 7.0f, xDireita = col.getRight() - 7.0f;
            juce::Path p;
            p.startNewSubPath (send.x, baixoDoAmp);
            p.lineTo (send.x, ySend);
            p.lineTo (xEsquerda, ySend);
            p.lineTo (xEsquerda, yLoop);
            p.lineTo (xDireita, yLoop);
            p.lineTo (xDireita, yRet);
            p.lineTo (ret.x, yRet);
            p.lineTo (ret.x, baixoDoAmp);
            cabos.push_back ({ p, 1 });
        }
    }
    else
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
        cabos.push_back ({ p, 0 });
    }
    if (! ladoALado && ! emCadeia && ! cadeias[1].primeiraFila.isEmpty())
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
        cabos.push_back ({ p, 1 });
    }
    for (const auto& [p, c] : cabos)
    {
        const juce::PathStrokeType contorno (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colour (0xff04060a));
        g.strokePath (p, contorno);
        g.setColour (corDoCabo (c));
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
            g.setColour (corDoCabo (c));
            g.drawRoundedRectangle (caixa.reduced (0.5f), 5.0f, 1.0f);
            g.setColour (fg.withAlpha (0.85f));
            g.setFont (mono (11.0f));
            g.drawText (c == 0 ? T ("GUITARRA") : T ("DO SEND"), caixa, juce::Justification::centred, false);
        }
        if (! cadeia.vazio.isEmpty())
        {
            const juce::String aviso = c == 0 ? T ("Sem pedais: a guitarra vai direta ao amp") : T ("Loop vazio: o amp vai direto à cabine");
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
        menu.addItem (1, T ("Não há mosaicos escondidos"), false, false);
    else
    {
        menu.addSectionHeader (T ("MOSTRAR (VAI PARA A ÚLTIMA FILA)"));
        for (int i = 0; i < escondidos.size(); ++i)
            menu.addItem (100 + i, T (escondidos[i]));
        menu.addSeparator();
        menu.addItem (2, T ("Mostrar todos"));
    }
    resultado.menu = menu;
    resultado.escolhe = [this, escondidos] (int escolha)
    {
        // Cada um volta para o fim da última fila da sua zona (ou para uma fila nova dela).
        auto mostra = [this] (const juce::String& id) { const auto z = zonaDoSom (id); moveTile (id, layout.ultimaFila (z), 1000, z); };
        if (escolha == 2)
            for (const auto& id : escondidos)
                mostra (id);
        else if (escolha >= 100 && escolha - 100 < escondidos.size())
            mostra (escondidos[escolha - 100]);
    };
    return resultado;
}

std::unique_ptr<juce::Drawable> StageView::amostraDoTema (const tema::Paleta& p)
{
    // Uma tira de quatro cores: o fundo da janela, a zona, o cartão e o texto do cartão.
    juce::Image img (juce::Image::ARGB, 44, 16, true);
    {
        juce::Graphics g (img);
        const juce::Colour cores[] { juce::Colour (p.fundo), juce::Colour (p.zona).isTransparent() ? juce::Colour (p.fundo) : juce::Colour (p.zona),
                                     juce::Colour (p.surface), juce::Colour (p.fg) };
        juce::Path forma;
        forma.addRoundedRectangle (0.5f, 0.5f, 43.0f, 15.0f, 3.0f);
        g.reduceClipRegion (forma);
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (cores[i]);
            g.fillRect (i * 11, 0, 11, 16);
        }
        g.setColour (juce::Colour (0x80808080));
        g.strokePath (forma, juce::PathStrokeType (1.0f));
    }
    auto d = std::make_unique<juce::DrawableImage>();
    d->setImage (img);
    return d;
}

StageView::Menu StageView::themeMenu()
{
    Menu resultado;
    juce::PopupMenu menu;
    const auto& lista = disposicao::temas();
    for (size_t k = 0; k < lista.size(); ++k)
    {
        juce::PopupMenu::Item item (T (lista[k].nome));
        item.itemID = 1 + (int) k;
        item.isTicked = layout.tema == lista[k].id;
        item.image = amostraDoTema (tema::de (lista[k].id));
        menu.addItem (std::move (item));
    }
    resultado.menu = menu;
    resultado.escolhe = [this] (int escolha)
    {
        const auto& temas = disposicao::temas();
        if (escolha >= 1 && escolha <= (int) temas.size())
            setTheme (temas[(size_t) (escolha - 1)].id);
    };
    return resultado;
}

StageView::Menu StageView::styleMenu()
{
    // Os estilos só se veem fora do modo Editar (aqui fica tudo empilhado, para mudar as filas).
    Menu resultado;
    juce::PopupMenu menu;
    menu.addSectionHeader (editing ? T ("ESTILO (VÊ-SE AO CONCLUIR)") : T ("ESTILO DO PALCO"));
    const auto& lista = disposicao::estilos();
    for (size_t k = 0; k < lista.size(); ++k)
        menu.addItem (1 + (int) k, T (lista[k].nome), true, layout.estilo == lista[k].id);
    // A língua do programa: os nomes ficam cada um na sua língua, para se acharem sempre.
    // Os temas, cada um com uma amostra das suas cores (o fundo, a zona, o cartão e o texto).
    menu.addSectionHeader (T ("TEMA (M: O SEGUINTE)"));
    {
        const auto& temas = disposicao::temas();
        for (size_t k = 0; k < temas.size(); ++k)
        {
            juce::PopupMenu::Item item (T (temas[k].nome));
            item.itemID = idDoTema + (int) k;
            item.isTicked = layout.tema == temas[k].id;
            item.image = amostraDoTema (tema::de (temas[k].id));
            menu.addItem (std::move (item));
        }
    }
    menu.addSectionHeader (T ("DESEMPENHO"));
    menu.addItem (idDaPoupanca, T ("Poupança de CPU (portáteis)"), true, layout.poupanca);
    menu.addSectionHeader (juce::String::fromUTF8 ("LÍNGUA / LANGUAGE"));
    for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
        menu.addItem (idDaLingua + (int) l, lingua::nome (l), true, lingua::atual() == l);
    resultado.menu = menu;
    resultado.escolhe = [this] (int escolha)
    {
        const auto& estilos = disposicao::estilos();
        if (escolha >= 1 && escolha <= (int) estilos.size())
            setStyle (estilos[(size_t) (escolha - 1)].id);
        else if (escolha >= idDoTema && escolha < idDoTema + (int) disposicao::temas().size())
            setTheme (disposicao::temas()[(size_t) (escolha - idDoTema)].id);
        else if (escolha == idDaLingua + (int) lingua::Lingua::pt || escolha == idDaLingua + (int) lingua::Lingua::en)
            setLanguage (escolha == idDaLingua ? lingua::Lingua::pt : lingua::Lingua::en);
        else if (escolha == idDaPoupanca)
            setPoupanca (! layout.poupanca);
    };
    return resultado;
}

StageView::Menu StageView::colourMenu (const juce::String& id)
{
    Menu resultado;
    const auto* m = layout.procura (id);
    const auto atual = m != nullptr ? m->cor : juce::String();
    juce::PopupMenu menu;
    menu.addSectionHeader (T ("COR DE {mosaico}").replace ("{mosaico}", upper (T (id))));
    menu.addItem (1, T ("A de sempre"), true, atual.isEmpty());
    const auto& cores = disposicao::paleta();
    for (size_t k = 0; k < cores.size(); ++k)
        menu.addColouredItem (100 + (int) k, T (cores[k].nome), juce::Colour (cores[k].argb), true, atual == cores[k].id);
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

void StageView::showStyleMenu()
{
    showMenu (styleMenu(), &styleButton);
}

void StageView::showColourMenu (const juce::String& id, juce::Component*)
{
    showMenu (colourMenu (id), nullptr);
}
}
