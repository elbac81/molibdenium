#include "Palco.h"
#include "BinaryData_pedais.h"
#include "Coluna.h"
#include "PastaUtilizador.h"
#include "Logotipo.h"
#include "Lingua.h"
#include "Ajuda.h"
#include "BinaryData.h"
#include "Icones.h"
#include "Novidades.h"

namespace stage
{
using namespace colours;
using lingua::T;
using lingua::N;   // os nomes dos pedais, dos parâmetros e das vozes (em inglês por omissão)

namespace
{
    // Os números com vírgula em português e com ponto em inglês ("1,5 Hz", "1.5 Hz").
    juce::String decimal (double valor, int casas)
    {
        const juce::String texto (valor, casas);
        return lingua::atual() == lingua::Lingua::pt ? texto.replaceCharacter ('.', ',') : texto;
    }

    // Só para comparar letras nas capturas: TONEDRAW_LETRA = pasta com 600.ttf, 700.ttf e 800.ttf.
    juce::Typeface::Ptr letraDeTeste (int peso)
    {
        static const auto pasta = juce::SystemStats::getEnvironmentVariable ("TONEDRAW_LETRA", {});
        if (pasta.isEmpty())
            return nullptr;
        static std::map<int, juce::Typeface::Ptr> lidas;
        const int w = peso >= 800 ? 800 : peso >= 700 ? 700 : 600;
        auto& t = lidas[w];
        if (t == nullptr)
        {
            juce::MemoryBlock bloco;
            if (juce::File (pasta).getChildFile (juce::String (w) + ".ttf").loadFileAsData (bloco))
                t = juce::Typeface::createSystemTypefaceFor (bloco.getData(), bloco.getSize());
        }
        return t;
    }

    juce::Typeface::Ptr tipo (int peso)
    {
        if (auto t = letraDeTeste (peso))
            return t;
        // A Rajdhani (v0.85, SIL OFL 1.1; ver distribuir/licenca-rajdhani.txt), lida uma vez de dentro
        // do programa: a SemiBold (600) e a Bold (700, também para o 800).
        static const juce::Typeface::Ptr semi = juce::Typeface::createSystemTypefaceFor (letras::RajdhaniSemiBold_ttf, (size_t) letras::RajdhaniSemiBold_ttfSize);
        static const juce::Typeface::Ptr bold = juce::Typeface::createSystemTypefaceFor (letras::RajdhaniBold_ttf, (size_t) letras::RajdhaniBold_ttfSize);
        return peso >= 700 ? bold : semi;
    }
}

juce::Font letra (float px, int peso)
{
    return juce::Font (juce::FontOptions (tipo (peso)).withPointHeight (juce::jmax (1.0f, px)));
}

juce::Font oswald (float height)
{
    // Os nomes dos pedais pequenos, dos canais e dos botões do amp: até à v0.84 em Oswald; desde a
    // v0.85 a mesma letra do resto (Rajdhani Bold). O nome da função ficou.
    return juce::Font (juce::FontOptions (tipo (700)).withHeight (juce::jmax (1.0f, height)));
}

juce::Font display (float height)
{
    return juce::Font (juce::FontOptions (tipo (800)).withHeight (juce::jmax (1.0f, height)));
}

juce::Font mono (float height)
{
    return juce::Font (juce::FontOptions (tipo (700)).withHeight (juce::jmax (1.0f, height)));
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

juce::String misto (const juce::String& texto)
{
    // v0.88 (Grafite): os nomes escrevem-se como numa frase («LOW CUT» → «Low cut»), como na maquete.
    // As siglas e as palavras com algarismos ficam como estão; um texto que já traz minúsculas não se mexe.
    if (texto.isEmpty() || texto != upper (texto))
        return texto;
    static const juce::StringArray siglas { "EQ", "IR", "NAM", "DI", "BPM", "LFO", "CPU", "MIDI", "HP", "LP", "Q", "FX", "VST3", "ASIO", "USB", "LR", "DSP", "DAW" };
    static const char* grandes[] = { "Á", "À", "Â", "Ã", "Ç", "É", "Ê", "Í", "Ó", "Ô", "Õ", "Ú" };
    static const char* pequenas[] = { "á", "à", "â", "ã", "ç", "é", "ê", "í", "ó", "ô", "õ", "ú" };
    juce::StringArray palavras;
    palavras.addTokens (texto, " ", "");
    bool primeira = true;
    for (auto& p : palavras)
    {
        if (p.isEmpty())
            continue;
        // As unidades escrevem-se como se escrevem (v0.89: «82,41 Hz», não «hz»).
        static const juce::StringArray unidades { "HZ", "KHZ", "MS", "DB" }, certas { "Hz", "kHz", "ms", "dB" };
        if (const int u = unidades.indexOf (p); u >= 0)
            p = certas[u];
        // (v1.27) Uma sigla com pontuação agarrada continua a ser sigla («MIDI:», «(DAW)»): saía «Midi: um botão» e «Tempo da daw».
        else if (! siglas.contains (p.trimCharactersAtStart ("(\"").trimCharactersAtEnd (":;,.!?)\"")) && ! p.containsAnyOf ("0123456789"))
        {
            auto baixa = p.toLowerCase();
            for (size_t i = 0; i < std::size (grandes); ++i)
                baixa = baixa.replace (juce::String::fromUTF8 (grandes[i]), juce::String::fromUTF8 (pequenas[i]));
            p = primeira ? upper (baixa.substring (0, 1)) + baixa.substring (1) : baixa;
        }
        // (a maiúscula vai para a primeira palavra com letras: «‹ LISTA» → «‹ Lista»)
        if (p.containsAnyOf ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"))
            primeira = false;
    }
    const auto frase = palavras.joinIntoString (" ");
    return frase == "NAM pedal" ? juce::String ("NAM Pedal") : frase;   // (é o nome do pedal)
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

// --- Grafite nos ecrãs inteiros (v0.89) ---

namespace grafite
{
void escreve (juce::Graphics& g, const juce::String& texto, juce::Rectangle<float> area, float maxPx, int peso,
              juce::Justification j)
{
    if (area.getWidth() < 4.0f || area.getHeight() < 4.0f)
        return;
    float px = juce::jmin (maxPx, area.getHeight() * 0.82f);
    auto f = letra (px, peso);
    while (px > 8.0f && juce::GlyphArrangement::getStringWidth (f, texto) > area.getWidth())
    {
        px *= 0.94f;
        f = letra (px, peso);
    }
    g.setFont (f);
    g.drawText (texto, area, j, true);
}

void titulo (juce::Graphics& g, const juce::String& texto, juce::Rectangle<float> area)
{
    g.setColour (colours::tx2);
    escreve (g, misto (texto), area, juce::jmin (34.0f, area.getHeight() * 0.62f), 600);
}

juce::Colour tintaNoDestaque()
{
    // O azul do destaque é claro nos dois esquemas: o texto por cima é escuro.
    return inkFor (colours::ac);
}

void botao (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, bool escolhido, bool carregado, bool apagado)
{
    r = r.reduced (0.5f);
    if (escolhido)
    {
        g.setColour (carregado ? colours::ac.darker (0.15f) : colours::ac);
        g.fillRoundedRectangle (r, 6.0f);
    }
    else
    {
        g.setColour (carregado ? colours::up2 : colours::up);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (colours::borda2);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
    g.setColour (escolhido ? tintaNoDestaque() : apagado ? colours::mut.withAlpha (0.6f) : colours::tx2);
    escreve (g, misto (texto), r.reduced (12.0f, 4.0f), juce::jmin (22.0f, r.getHeight() * 0.42f), 600,
             juce::Justification::centred);
}

void linhaEscolhida (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (colours::acf);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colours::ac);
    g.fillRoundedRectangle (r.withWidth (3.0f), 1.5f);
}
}

// --- Ambientes (v0.36): as cores da especificação (docs/ui/ecra-novo, secção 9) ---

namespace ambiente
{
const std::vector<Cores>& todos()
{
    //                 bg          sup         borda       borda2      fundo2      tx          tx2         mut
    //                 ac          ac2         ac3         acf         on          trk         sombra
    static const std::vector<Cores> lista {
        // v0.66 (o redesenho R1) trouxe quatro; a v0.69 deixou só o Carvão; a v0.83 (pedido do utilizador,
        // 14/12/2026) traz três, todos com o destaque azul («não gosto do amarelo para destaque»).
        // v0.88 (escolha do utilizador, 16/12/2026): o Grafite da maquete final (docs/ui/estudo-aspeto-2026-12),
        // com as cores próprias dos pedais. É o único que o programa usa; os outros ficam para as capturas.
        // v1.06 (pedido do utilizador, 23/12/2026: «o modo dark é muito escuro, clareia um bocado tudo»): cada tom subiu um degrau.
        // v1.14 (queixa do utilizador, 26/12/2026: «muito mono… aborrecido e às vezes difícil de ler»; escolheu a alternativa B de quatro):
        // o fundo um degrau abaixo e os painéis um acima (mais contraste entre os dois), as letras mais claras, e os pedais ligados
        // tingidos com a cor da família. Antes: 1c2024, 272c32, 3e454d, 4d555e, 1c2024, c3c9d0, f2f4f6, 9ea6af, …, 353b42, proprias.
        { "grafite",  0xff191d21, 0xff2a3037, 0xff454d56, 0xff56606a, 0xff191d21, 0xffe4e8ed, 0xffffffff, 0xffbcc4cd,
                      0xff5ab4ff, 0xff7cc6ff, 0xffaedcff, 0xff1c3a54, 0xff3ecf8e, 0xff3a414a, false, Cores::familia },
        // v0.89 (escolha do utilizador, 17/12/2026): o mesmo Grafite com o fundo claro, escolhido nas Opções.
        // O destaque azul escurece (para ler no claro); a tira dos pedais continua vermelha.
        // v1.05 (queixa do utilizador, 23/12/2026: «muito bright… nem se distingue o que é botão e o que é background»): três
        // níveis bem separados: o fundo cinzento, os painéis mais claros, e os botões e os pedais ligados ('up') quase brancos.
        { "claro",    0xff9ba4ae, 0xffc4cbd2, 0xff858f9a, 0xff5f6a75, 0xffadb5bd, 0xff161b21, 0xff05070a, 0xff272e36,
                      0xff0b3f7e, 0xff0a376f, 0xff062b59, 0xffa9c6e8, 0xff16915a, 0xff8e98a3, false, Cores::proprias },
        // v0.90 (escolha do utilizador, 17/12/2026): o Live mode da maquete D5 «Palco» (preto, alto contraste,
        // os pedais ligados em blocos da cor da categoria). Só se usa no Live mode: não se escolhe nas Opções.
        { "palco",    0xff000000, 0xff080808, 0xff2c2c2c, 0xff4a4a4a, 0xff000000, 0xffd6d6d6, 0xffffffff, 0xff9a9a9a,
                      0xffffffff, 0xffffffff, 0xffffffff, 0xff262626, 0xff46d68a, 0xff2c2c2c, false, Cores::blocos },
        { "carvao",   0xff08090a, 0xff151617, 0xff2a2b2e, 0xff37393d, 0xff0f1011, 0xffc9cbce, 0xffeef0f2, 0xff8f9399,
                      0xff4fb3ff, 0xff7cc6ff, 0xffaedcff, 0xff0f2133, 0xff34d07f, 0xff1d1e20, false, Cores::apagadas },
        { "aluminio", 0xff3a3d42, 0xff474b51, 0xff686d75, 0xff595e65, 0xff313439, 0xffdfe1e4, 0xfff6f6f4, 0xffc9cbcf,
                      0xff5cbcff, 0xff86cdff, 0xffb5e0ff, 0xff20364c, 0xff3ee08a, 0xff2c2f34, false, Cores::apagadas },
        { "oled",     0xff000000, 0xff070707, 0xff1e1e1e, 0xff2a2a2a, 0xff030303, 0xffd6d6d6, 0xffffffff, 0xff8c8c8c,
                      0xff4fb3ff, 0xff7cc6ff, 0xffaedcff, 0xff0a1a2a, 0xff34d07f, 0xff181818, false, Cores::apagadas },
    };
    return lista;
}

const Cores& de (const juce::String& id)
{
    for (const auto& c : todos())
        if (id == c.id)
            return c;
    return todos().front();
}

double contraste (juce::Colour a, juce::Colour b)
{
    auto lum = [] (juce::Colour c)
    {
        auto canal = [] (juce::uint8 v)
        {
            const double s = v / 255.0;
            return s <= 0.03928 ? s / 12.92 : std::pow ((s + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * canal (c.getRed()) + 0.7152 * canal (c.getGreen()) + 0.0722 * canal (c.getBlue());
    };
    const double l1 = lum (a), l2 = lum (b);
    return (juce::jmax (l1, l2) + 0.05) / (juce::jmin (l1, l2) + 0.05);
}
}

void aplicaAmbiente (const juce::String& id)
{
    const auto& c = ambiente::de (id);
    fundo = juce::Colour (c.bg);
    sup = juce::Colour (c.sup);
    borda = juce::Colour (c.borda);
    borda2 = juce::Colour (c.borda2);
    fundo2 = juce::Colour (c.fundo2);
    tx = juce::Colour (c.tx);
    tx2 = juce::Colour (c.tx2);
    mut = juce::Colour (c.mut);
    ac = juce::Colour (c.ac);
    ac2 = juce::Colour (c.ac2);
    ac3 = juce::Colour (c.ac3);
    acf = juce::Colour (c.acf);
    colours::on = juce::Colour (c.on);
    trk = juce::Colour (c.trk);
    sombra = c.sombra;
    colours::pedais = c.pedais;
    // Os dois tons acima da superfície: os da maquete no Grafite; nos outros, a superfície clareada.
    const bool grafite = juce::String (c.id) == "grafite";
    const bool claro = juce::String (c.id) == "claro";
    const bool palco = juce::String (c.id) == "palco";
    up = grafite ? juce::Colour (0xff31373e) : claro ? juce::Colour (0xfff3f5f7) : palco ? juce::Colour (0xff141414) : sup.interpolatedWith (tx2, 0.06f);
    up2 = grafite ? juce::Colour (0xff3b4249) : claro ? juce::Colour (0xffe4e8ec) : palco ? juce::Colour (0xff1f1f1f) : sup.interpolatedWith (tx2, 0.11f);
    // Os nomes de antes (os painéis de ecrã inteiro e as listas).
    bg = fundo;
    surface = sup;
    surface2 = trk;
    line = borda;
    fg = tx2;
    muted = mut;
    meter = tx;
    texFundo = tx2;
    mutFundo = mut;
    ambienteAtual = c.id;
}

juce::Colour legivel (juce::Colour cor, juce::Colour fundoAqui)
{
    // Escurecida (se é mais escura do que o fundo) ou clareada até ler (contraste >= 4,5, com folga).
    auto lum = [] (juce::Colour c) { return ambiente::contraste (c, juce::Colours::black); };
    const bool claro = lum (cor) <= lum (fundoAqui);
    for (int i = 0; i < 20 && ambiente::contraste (cor, fundoAqui) < 4.6; ++i)
        cor = claro ? cor.darker (0.12f) : cor.brighter (0.12f);
    return cor;
}

bool ambienteClaro()
{
    return fundo.getPerceivedBrightness() > 0.5f;
}

juce::Colour inkFor (juce::Colour fill)
{
    return fill.getPerceivedBrightness() > 0.6f ? juce::Colour (0xff0b0f14) : juce::Colours::white;
}

namespace
{
    // Um arco de -135° a +135° (o curso do botão), de 'de' a 'ate' (0 a 1), com a espessura dada.
    void arco (juce::Graphics& g, juce::Point<float> c, float raio, float de, float ate, float espessura, juce::Colour cor)
    {
        if (ate <= de)
            return;
        juce::Path p;
        const float a0 = juce::degreesToRadians (-135.0f + 270.0f * de), a1 = juce::degreesToRadians (-135.0f + 270.0f * ate);
        p.addCentredArc (c.x, c.y, raio, raio, 0.0f, a0, a1, true);
        g.setColour (cor);
        g.strokePath (p, juce::PathStrokeType (espessura, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // O ponteiro (um traço do centro para fora) num ângulo do curso.
    void ponteiro (juce::Graphics& g, juce::Point<float> c, float valor, float r0, float r1, float largura, juce::Colour cor)
    {
        const float a = juce::degreesToRadians (-135.0f + 270.0f * valor);
        const juce::Point<float> dir (std::sin (a), -std::cos (a));
        juce::Path p;
        p.startNewSubPath (c + dir * r0);
        p.lineTo (c + dir * r1);
        g.setColour (cor);
        g.strokePath (p, juce::PathStrokeType (largura, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // O número dentro do disco (arco de valor e neon).
    void numeroDentro (juce::Graphics& g, juce::Rectangle<float> disco, const juce::String& texto, juce::Colour cor)
    {
        if (texto.isEmpty())
            return;
        g.setColour (cor);
        g.setFont (letra (juce::jmax (8.0f, disco.getHeight() * 0.27f), 700));
        g.drawFittedText (texto, disco.reduced (disco.getWidth() * 0.12f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
}

void desenhaBotao (juce::Graphics& g, juce::Rectangle<float> d, float valor, bool apagado, int estilo, const juce::String& textoDentro)
{
    valor = juce::jlimit (0.0f, 1.0f, valor);
    const float s = d.getWidth() / 80.0f;   // 80 px: o do amp
    const auto c = d.getCentre();
    const float r = d.getWidth() * 0.5f;
    // A cor do valor (arcos, pontos): a de destaque do ambiente; desligado, a do texto fraco.
    const auto corValor = apagado ? mut : ac;
    switch (estilo)
    {
        case estiloAparelho:
        {
            // (v0.88, o de origem do Grafite) Botão de aparelho: a escala de 11 marcas à volta, o corpo
            // escuro com a luz em cima à esquerda, a tampa um pouco mais clara e o ponteiro branco. As
            // medidas da maquete (docs/ui/estudo-aspeto-2026-12/maquetes/base.py, estilo «hw»), à escala:
            // as marcas ficam dentro da caixa 'd'.
            const float m = juce::jlimit (4.5f, 10.0f, d.getWidth() * 0.105f);   // 7 px no de 66
            const float f = m / 7.0f;
            const float rc = r - m;
            g.setColour (juce::Colour (0xff6f7780).withAlpha (apagado ? 0.5f : 1.0f));
            for (int i = 0; i < 11; ++i)
            {
                const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
                const juce::Point<float> dir (std::sin (a), -std::cos (a));
                const bool grande = i % 5 == 0;
                g.drawLine ({ c + dir * (rc + 3.0f * f), c + dir * (rc + (grande ? 6.5f : 5.0f) * f) }, (grande ? 1.6f : 1.0f) * juce::jmax (1.0f, f));
            }
            // v0.89: no esquema claro, o mesmo botão em claro (corpo e tampa claros, o ponteiro escuro).
            const bool claro = ambienteClaro();
            g.setColour (juce::Colours::black.withAlpha (claro ? 0.16f : 0.45f));
            g.fillEllipse (juce::Rectangle<float> (2.0f * rc + 1.0f, 2.0f * rc + 1.0f).withCentre (c.translated (0.6f * f, 2.2f * f)));
            const auto corpo = juce::Rectangle<float> (2.0f * rc, 2.0f * rc).withCentre (c);
            {
                const juce::Point<float> luz (corpo.getX() + corpo.getWidth() * 0.36f, corpo.getY() + corpo.getHeight() * 0.28f);
                juce::ColourGradient gr (juce::Colour (claro ? 0xffffffff : 0xff59616a), luz.x, luz.y,
                                         juce::Colour (claro ? 0xffb9c0c8 : 0xff0c0e10), luz.x + corpo.getWidth() * 0.82f, luz.y, true);
                gr.addColour (0.55, juce::Colour (claro ? 0xffdde1e6 : 0xff262b31));
                g.setGradientFill (gr);
                g.fillEllipse (corpo);
            }
            const auto tampa = corpo.withSizeKeepingCentre (corpo.getWidth() * 0.72f, corpo.getHeight() * 0.72f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (claro ? 0xfffbfcfd : 0xff3c434b), 0.0f, tampa.getY(),
                                                     juce::Colour (claro ? 0xffe1e5e9 : 0xff1a1e22), 0.0f, tampa.getBottom(), false));
            g.fillEllipse (tampa);
            g.setColour (claro ? juce::Colours::black.withAlpha (0.12f) : juce::Colours::white.withAlpha (0.10f));
            g.drawEllipse (tampa, 0.8f);
            ponteiro (g, c, valor, rc * 0.18f, rc * 0.92f, juce::jmax (2.0f, 2.6f * f),
                      apagado ? juce::Colour (claro ? 0xffa3aab2 : 0xff6b7079) : juce::Colour (claro ? 0xff1b1f24 : 0xfff2f4f6));
            return;
        }
        case estiloArco:
        {
            // (v0.88) O anel com o número (o outro botão do Grafite, à escolha nas Opções): um arco fino à
            // volta, um ponto no fim do valor e o número dentro, sem disco. Dentro da caixa 'd'.
            const float esp = juce::jlimit (3.0f, 6.0f, d.getWidth() * 0.06f);   // 4 px no de 66
            const float ra = r - esp * 0.5f - 1.0f;
            arco (g, c, ra, 0.0f, 1.0f, esp, borda);
            if (valor > 0.005f)
                arco (g, c, ra, 0.0f, valor, esp, corValor);
            const float a = juce::degreesToRadians (-135.0f + 270.0f * valor);
            g.setColour (apagado ? mut : tx2);
            g.fillEllipse (juce::Rectangle<float> (esp * 1.6f, esp * 1.6f).withCentre (c + juce::Point<float> (std::sin (a), -std::cos (a)) * ra));
            numeroDentro (g, d.reduced (esp + 3.0f), textoDentro, apagado ? mut : tx2);
            return;
        }
        case estiloLed:
        {
            // Anel de LED: 13 pontos à volta, acesos até ao valor; o disco escuro sem traço.
            const float rp = r + 1.5f * s, dp = juce::jmax (3.0f, 6.0f * s);
            const int acesos = juce::roundToInt (valor * 12.0f);
            for (int i = 0; i < 13; ++i)
            {
                const float a = juce::degreesToRadians (-135.0f + 270.0f * (float) i / 12.0f);
                const auto ponto = juce::Rectangle<float> (dp, dp).withCentre (c + juce::Point<float> (std::sin (a), -std::cos (a)) * rp);
                // (os apagados: no ambiente claro a cor dos trilhos, para o aceso se distinguir bem)
                // (v1.14: das duas bordas, a que mais se distingue do ponto aceso — no Grafite novo a borda2 ficou clara de mais)
                g.setColour (i <= acesos && ! (i == 0 && valor <= 0.0f) ? corValor
                             : ambienteClaro() ? trk
                             : ambiente::contraste (corValor, borda2) >= ambiente::contraste (corValor, borda) ? borda2 : borda);
                g.fillEllipse (ponto);
            }
            const auto disco = d.reduced (10.0f * s);
            g.setGradientFill (juce::ColourGradient (juce::Colour (sup.getPerceivedBrightness() < 0.12f ? 0xff3a3f47 : 0xff1a1e23), disco.getX() + disco.getWidth() * 0.35f, disco.getY() + disco.getHeight() * 0.3f,
                                                     juce::Colour (0xff121519), disco.getRight(), disco.getBottom(), true));
            g.fillEllipse (disco);
            return;
        }
        case estiloPlano:
        {
            // Plano minimalista: um disco liso com um contorno fino e um ponto de cor.
            const auto disco = d.reduced (2.0f * s);
            const auto corDisco = sup.interpolatedWith (tx2, 0.12f);   // (v1.06: um tom fora do cartão, em qualquer esquema)
            g.setColour (corDisco);
            g.fillEllipse (disco);
            g.setColour (corDisco.interpolatedWith (tx2, 0.15f));
            g.drawEllipse (disco, juce::jmax (1.0f, 1.5f * s));
            const float a = juce::degreesToRadians (-135.0f + 270.0f * valor);
            const float dp = juce::jmax (4.0f, 9.0f * s);
            g.setColour (apagado ? juce::Colour (0xff6b7079) : legivel (ac, corDisco));   // (no Creme o cobre clareia)
            g.fillEllipse (juce::Rectangle<float> (dp, dp).withCentre (c + juce::Point<float> (std::sin (a), -std::cos (a)) * (disco.getWidth() * 0.5f - 11.0f * s)));
            return;
        }
        case estiloPonteiro:
        {
            // Arco e ponteiro: um arco fino por fora e o botão em relevo com o traço branco.
            arco (g, c, r + 2.0f * s, 0.0f, 1.0f, 3.0f * s, trk);
            arco (g, c, r + 2.0f * s, 0.0f, valor, 3.0f * s, corValor);
            const auto disco = d.reduced (5.0f * s);
            g.setColour (juce::Colour (0xff0e1115));
            g.fillEllipse (disco.expanded (1.5f * s));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff474c55), disco.getX() + disco.getWidth() * 0.3f, disco.getY() + disco.getHeight() * 0.2f,
                                                     juce::Colour (0xff15181d), disco.getRight() - disco.getWidth() * 0.2f, disco.getBottom(), false));
            g.fillEllipse (disco);
            ponteiro (g, c, valor, 0.0f, disco.getWidth() * 0.42f, juce::jmax (2.0f, 3.5f * s), apagado ? juce::Colour (0xff6b7079) : juce::Colour (0xfff2efe8));
            return;
        }
        case estiloNeon:
        {
            // Neon: o arco que brilha (camadas largas e transparentes por baixo), o disco escuro e
            // o número na mesma cor. A cor é fixa (ciano) em todos os ambientes.
            const auto neon = apagado ? juce::Colour (0xff5d6f70) : juce::Colour (0xff35e0d0);
            arco (g, c, r + 1.0f * s, 0.0f, 1.0f, 5.0f * s, juce::Colour (0xff15302e));
            if (! apagado)
                for (int i = 3; i >= 1; --i)
                    arco (g, c, r + 1.0f * s, 0.0f, valor, (5.0f + 4.0f * (float) i) * s, neon.withAlpha (0.10f));
            arco (g, c, r + 1.0f * s, 0.0f, valor, 5.0f * s, neon);
            const auto disco = d.reduced (8.0f * s);
            g.setColour (juce::Colour (0xff0b0f13));
            g.fillEllipse (disco);
            numeroDentro (g, disco, textoDentro, neon.brighter (0.25f));
            return;
        }
        case estiloMetal:
        {
            // Metal escovado: o arco de cor por baixo, o botão de alumínio (círculos finos a fazer o
            // escovado) e o traço escuro.
            arco (g, c, r + 1.0f * s, 0.0f, 1.0f, 4.5f * s, trk);
            arco (g, c, r + 1.0f * s, 0.0f, valor, 4.5f * s, corValor);
            const auto disco = d.reduced (6.0f * s);
            g.setColour (juce::Colour (0xff2a2d33));
            g.fillEllipse (disco.expanded (1.5f * s));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f7), disco.getX() + disco.getWidth() * 0.3f, disco.getY() + disco.getHeight() * 0.25f,
                                                     juce::Colour (0xff8d939c), disco.getRight(), disco.getBottom(), true));
            g.fillEllipse (disco);
            for (float f = 0.15f; f < 1.0f; f += 0.085f)
            {
                g.setColour ((juce::roundToInt (f * 100.0f) % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.07f));
                g.drawEllipse (disco.withSizeKeepingCentre (disco.getWidth() * f, disco.getHeight() * f), juce::jmax (0.7f, 1.0f * s));
            }
            // O brilho em diagonal.
            {
                juce::ColourGradient brilho (juce::Colours::white.withAlpha (0.0f), disco.getX(), disco.getBottom(),
                                             juce::Colours::white.withAlpha (0.0f), disco.getRight(), disco.getY(), false);
                brilho.addColour (0.5, juce::Colours::white.withAlpha (0.35f));
                g.setGradientFill (brilho);
                g.fillEllipse (disco);
            }
            ponteiro (g, c, valor, disco.getWidth() * 0.12f, disco.getWidth() * 0.46f, juce::jmax (2.0f, 3.5f * s),
                      apagado ? juce::Colour (0xff6b7079) : juce::Colour (0xff15181d));
            return;
        }
        default: break;
    }

    // O «clássico» da especificação: um anel escuro de 5 px à volta (fixo em todos os ambientes), o
    // contorno de 3 px, o disco com a luz em cima à esquerda e o traço claro do centro para fora.
    const float anel = 5.0f * s, contorno = 3.0f * s;
    g.setColour (juce::Colour (0xff10141a));
    g.fillEllipse (d.expanded (anel));
    g.setColour (juce::Colour (0xff22262d));
    g.fillEllipse (d);
    const auto disco = d.reduced (contorno);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3f47), disco.getX() + disco.getWidth() * 0.4f, disco.getY() + disco.getHeight() * 0.35f,
                                             juce::Colour (0xff15181d), disco.getX() + disco.getWidth() * 0.4f + disco.getWidth() * 0.7f,
                                             disco.getY() + disco.getHeight() * 0.35f, true));
    g.fillEllipse (disco);
    // O traço: 3 px de largura (no de 80), de 10 % do diâmetro ao centro.
    const float angulo = juce::degreesToRadians (-135.0f + 270.0f * valor);
    const float largura = juce::jmax (2.0f, 3.0f * s), raio = d.getWidth() * 0.5f;
    juce::Path traco;
    traco.addRoundedRectangle (-largura * 0.5f, -raio * 0.8f, largura, raio * 0.8f, largura * 0.5f);
    g.setColour (apagado ? juce::Colour (0xff6b7079) : juce::Colour (0xffece8e0));
    g.fillPath (traco, juce::AffineTransform::rotation (angulo).translated (d.getCentre()));
}

void desenhaCartao (juce::Graphics& g, juce::Rectangle<float> r, float raio)
{
    if (sombra)
    {
        // 0 2px 6px rgba(70,50,20,.18), feita com camadas.
        for (int i = 1; i <= 4; ++i)
        {
            g.setColour (juce::Colour (70, 50, 20).withAlpha (0.05f));
            g.fillRoundedRectangle (r.translated (0.0f, 2.0f).expanded ((float) i), raio + (float) i);
        }
    }
    g.setColour (sup);
    g.fillRoundedRectangle (r, raio);
    g.setColour (borda);
    g.drawRoundedRectangle (r.reduced (0.5f), raio, 1.0f);
}

juce::Rectangle<float> desenhaAjustar (juce::Graphics& g, juce::Point<float> canto, float k, bool carregado)
{
    // «AJUSTAR ›»: 11 px, 600, numa etiqueta do fundo dos visores (4 x 10 px de margem, cantos de 4).
    const auto f = letra (11.0f * k, 600);
    const auto texto = T ("AJUSTAR ›");
    const float w = juce::GlyphArrangement::getStringWidth (f, texto) + 20.0f * k;
    const auto r = juce::Rectangle<float> (w, 11.0f * k + 9.0f * k).withPosition (canto);
    g.setColour (carregado ? fundo2.overlaidWith (tx.withAlpha (0.15f)) : fundo2);
    g.fillRoundedRectangle (r, 4.0f * k);
    g.setColour (tx);
    g.setFont (f);
    g.drawText (texto, r, juce::Justification::centred, false);
    return r;
}

namespace longe
{
    juce::Colour fundo()   { return juce::Colour (0xff030405); }
    juce::Colour linha()   { return juce::Colour (0xff2a2f37); }
    juce::Colour texto()   { return juce::Colour (0xfff6f4ef); }
    juce::Colour texto2()  { return juce::Colour (0xffc3c7ce); }
    juce::Colour apagado() { return juce::Colour (0xff858b94); }

    juce::Colour acento()
    {
        // O destaque do ambiente avivado até se ler bem por cima da faixa (o azul do Alumínio clareia).
        auto c = legivel (ac2, fundo());
        for (int i = 0; i < 10 && ambiente::contraste (c, fundo()) < 7.0; ++i)
            c = c.brighter (0.12f);
        return c;
    }

    juce::Colour verde()
    {
        auto c = legivel (on, fundo());
        for (int i = 0; i < 10 && ambiente::contraste (c, fundo()) < 7.0; ++i)
            c = c.brighter (0.12f);
        return c;
    }

    juce::Font titulo (float altura)
    {
        return display (altura).withHorizontalScale (0.84f);
    }

    void botao (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& texto, juce::Font f, bool carregado)
    {
        const float raio = juce::jmin (8.0f, r.getHeight() * 0.3f);
        if (carregado)
        {
            g.setColour (texto2().withAlpha (0.18f));
            g.fillRoundedRectangle (r, raio);
        }
        g.setColour (juce::Colour (0xff59606b));
        g.drawRoundedRectangle (r.reduced (0.75f), raio, 1.5f);
        g.setColour (texto2());
        g.setFont (f);
        g.drawFittedText (texto, r.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void desenhaBotaoLonge (juce::Graphics& g, juce::Rectangle<float> d, float valor, bool apagado)
{
    // O arco de fundo escuro, o arco do valor (a cor de destaque) por cima, o disco escuro com um
    // pouco de luz em cima e o ponteiro branco. 's': 1 no de 112 px da proposta.
    valor = juce::jlimit (0.0f, 1.0f, valor);
    const float s = d.getWidth() / 112.0f;
    const auto c = d.getCentre();
    const float esp = juce::jmax (3.0f, 8.0f * s);
    const float r = d.getWidth() * 0.5f - esp * 0.5f;
    arco (g, c, r, 0.0f, 1.0f, esp, juce::Colour (0xff2a2f37));
    arco (g, c, r, 0.0f, juce::jmax (valor, 0.004f), esp, apagado ? longe::apagado() : longe::acento());
    const auto disco = d.reduced (esp + 7.0f * s);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c3139), disco.getCentreX(), disco.getY(),
                                             juce::Colour (0xff111317), disco.getCentreX(), disco.getBottom(), false));
    g.fillEllipse (disco);
    g.setColour (juce::Colour (0xff3a4049));
    g.drawEllipse (disco, juce::jmax (1.0f, 1.2f * s));
    ponteiro (g, c, valor, disco.getWidth() * 0.12f, disco.getWidth() * 0.44f, juce::jmax (2.5f, 5.0f * s),
              apagado ? longe::apagado() : longe::texto());
}

namespace
{
    // Os painéis de ecrã inteiro (de antes) desenham os seus cartões assim.
    void drawCard (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour border, bool = false)
    {
        // v0.89: os cantos e o fio do Grafite (6 px, 1 px).
        g.setColour (fill);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (border);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    // As etiquetas pequenas da especificação (.lbl): 11 px, 600, texto fraco, letras espaçadas.
    juce::Font lbl (float px = 11.0f)
    {
        return letra (px, 600).withExtraKerningFactor (0.6f / 11.0f);
    }
}

// --- Tile ---

void Tile::mouseDown (const juce::MouseEvent& e)
{
    rightClick = e.mods.isPopupMenu() && ! e.source.isTouch();   // no ecrã tátil não há menu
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
        startTimer (tempoLongo);   // toque longo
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
    if (onAdjust != nullptr && ! learning && ! locked && ! adjustArea().isEmpty())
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

// --- Pílula de pedal (ecrã novo) ---

void PedalPill::set (bool ligado, bool estaAberto)
{
    if (ligado == on && estaAberto == open)
        return;
    on = ligado;
    open = estaAberto;
    repaint();
}

juce::String PedalPill::nomeMostrado() const
{
    return misto (upper (nomeNaLingua ? T (title) : N (title)));   // v0.88: «Compressor», como na maquete
}

void PedalPill::setModelo (const juce::String& nome, bool semNenhum)
{
    if (nome == modelo && semNenhum == semModelo)
        return;
    modelo = nome;
    semModelo = semNenhum;
    repaint();
}

void PedalPill::pintaNomes (juce::Graphics& g, juce::Rectangle<float> emCima, juce::Rectangle<float> emBaixo, float pxCima, float pxBaixo,
                            juce::Colour cor, juce::Justification baixo)
{
    g.setColour (cor);
    g.setFont (letra (pxCima, 600));
    g.drawFittedText (nomeMostrado(), emCima.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    // O modelo: até duas linhas (os nomes dos modelos são compridos).
    g.setColour (semModelo ? cor.withMultipliedAlpha (0.65f) : cor);
    const auto f = letra (pxBaixo, on && ! semModelo ? 700 : 600);
    const bool umaChega = juce::GlyphArrangement::getStringWidth (f, modelo) <= emBaixo.getWidth() || emBaixo.getHeight() < 1.7f * pxBaixo;
    g.setFont (umaChega ? f : f.withHeight (f.getHeight() * 0.84f));
    g.drawFittedText (modelo, emBaixo.toNearestInt(), baixo, umaChega ? 1 : 2, 0.8f);
}

float PedalPill::larguraNatural (float px) const
{
    // A margem, a luz, o espaço e o nome (o «+» é só o sinal).
    const float k = px / 15.0f;
    if (mais)
        return 30.0f * k + juce::GlyphArrangement::getStringWidth (letra (px * 1.3f, 800), "+");
    return 13.0f * k * 2.0f + 15.0f * k + 10.0f * k
           + juce::GlyphArrangement::getStringWidth (letra (px, 800).withExtraKerningFactor (0.5f / 15.0f), upper (nomeMostrado()));
}

float PedalPill::progresso() const
{
    if (desde < 0.0)
        return 0.0f;
    return (float) juce::jlimit (0.0, 1.0, (juce::Time::getMillisecondCounterHiRes() - desde) / (double) tempoLongo);
}

juce::Colour PedalPill::corDe (const juce::String& id)
{
    // As cores dos mini pedais (as da proposta B; as dos pedais desenhados quando os há).
    static const std::map<juce::String, juce::uint32> cores {
        { "COMPRESSOR", 0xff4a90d9 }, { "OCTAVER", 0xffa46ad8 }, { "OVERDRIVE", 0xffd9763a }, { "PEDAL NAM", 0xffb58cf0 }, { "BOOST", 0xffe0c13a },
        { "EQ", 0xff8a9099 }, { "CHORUS", 0xff3ac4c4 }, { "TREMOLO", 0xffd95d8a }, { "DELAY", 0xff7c8794 },
        { "REVERB", 0xff5b7fe0 }, { "LOOPER", 0xffe04848 }, { "COLUNA", 0xffb8905a }, { "SINTETIZADOR", 0xff6ad8a4 }, { "ARPEJO", 0xff48c9a0 },
        { "FUZZ", 0xffd94a4a }, { "AUTO-WAH", 0xffc9d84a }, { "PITCH", 0xff8a6ad8 }, { "PARAM EQ", 0xff9aa3ad },
        { "PHASER", 0xffe08a3a }, { "UNIVIBE", 0xffb46ad8 }, { "FLANGER", 0xff4ab8d9 }, { "SLICER", 0xffd96a9a } };
    const auto it = cores.find (id);
    return juce::Colour (it != cores.end() ? it->second : 0xff8a9099);
}

juce::Colour PedalPill::corDaCategoria (const juce::String& id)
{
    // v0.90 (o Live mode D5): uma cor por família, viva, para ler a dois metros. Dinâmica e EQ amarelo,
    // altura roxo, drive laranja, modulação azul, delay verde, reverb turquesa.
    static const std::map<juce::String, juce::uint32> cores {
        { "COMPRESSOR", 0xfff5c83a }, { "EQ", 0xfff5c83a }, { "PARAM EQ", 0xfff5c83a }, { "BOOST", 0xffff8a3d },
        { "OCTAVER", 0xffb98cff }, { "PITCH", 0xffb98cff }, { "SINTETIZADOR", 0xffb98cff }, { "ARPEJO", 0xffb98cff },
        { "OVERDRIVE", 0xffff8a3d }, { "PEDAL NAM", 0xffff8a3d }, { "FUZZ", 0xffff8a3d }, { "AUTO-WAH", 0xffff8a3d },
        { "CHORUS", 0xff58b4ff }, { "TREMOLO", 0xff58b4ff }, { "PHASER", 0xff58b4ff }, { "UNIVIBE", 0xff58b4ff },
        { "FLANGER", 0xff58b4ff }, { "SLICER", 0xff58b4ff },
        { "DELAY", 0xff46d68a }, { "REVERB", 0xff3fd3cf }, { "LOOPER", 0xffff5252 }, { "COLUNA", 0xffd6d6d6 } };
    const auto it = cores.find (id);
    return juce::Colour (it != cores.end() ? it->second : 0xffd6d6d6);
}

juce::String PedalPill::marcaDe (const juce::String& id)
{
    // Os nomes dos pedais desenhados (os da arte em Source/Pedais/).
    static const std::map<juce::String, const char*> marcas {
        { "COMPRESSOR", "Smart Torque" }, { "OCTAVER", "Chunky Brother" }, { "OVERDRIVE", "Panic Attack" },
        { "BOOST", "Spark Plug" }, { "EQ", "Seven Sisters" }, { "TREMOLO", "Syncope" }, { "DELAY", "Promnesia" },
        { "REVERB", "Narcissist" } };
    const auto it = marcas.find (id);
    return it != marcas.end() ? juce::String (it->second) : juce::String();
}

void PedalPill::setBotoes (float a, float b)
{
    if (std::abs (a - botoes[0]) < 0.004f && std::abs (b - botoes[1]) < 0.004f)
        return;
    botoes = { a, b };
    repaint();
}

juce::Rectangle<float> PedalPill::caixa() const
{
    // (22/12/2026) O mini pedal e o «+» enchem o lugar (com a coluna em cima, as filas têm a largura toda).
    const auto r = getLocalBounds().toFloat().reduced (4.0f);
    return r.withSizeKeepingCentre (juce::jmax (20.0f, r.getWidth() - 4.0f), r.getHeight());
}

void desenhaMolduraMetal (juce::Graphics&, juce::Rectangle<float>, float grossura, float canto);

void PedalPill::paint (juce::Graphics& g)
{
    const auto r = caixa();
    const bool emLinha = r.getHeight() < 70.0f;
    const float kk = juce::jlimit (0.45f, 1.6f, r.getHeight() / 160.0f);
    // (v0.88) A escala do mosaico do Grafite: 1 no de 121 x 125 da maquete.
    const float e = juce::jlimit (0.55f, 1.5f, juce::jmin (r.getHeight() / 125.0f, r.getWidth() / 121.0f));
    const float raio = emLinha ? juce::jmin (12.0f * juce::jmax (0.7f, kk), r.getWidth() * 0.2f) : juce::jmin (8.0f * e, r.getWidth() * 0.2f);
    juce::Path forma;
    forma.addRoundedRectangle (r.reduced (0.5f), raio);
    if (mais)
    {
        // O «+»: tracejado, sem fundo.
        juce::Path tracejado;
        const float tracos[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (tracejado, forma, tracos, 2);
        g.setColour (pressed ? tx : borda2.brighter (0.15f));
        g.fillPath (tracejado);
        g.setColour (pressed ? tx2 : mut);
        g.setFont (letra (juce::jmin (letraPx * 1.3f, 22.0f), 500));
        g.drawText ("+", r, juce::Justification::centred, false);
        return;
    }
    const bool ligado = on;
    const bool claro = ambienteClaro();
    // A cor do pedal conforme o ambiente (v0.66): a dele; ou a do destaque (só nos ligados).
    // (v1.05, pedido do utilizador: «que os pedais se notassem mais, tanto desligados como ligados», com as cores de sempre) O
    // desligado é uma caixa cheia, acima do fundo, com contorno e o nome bem à vista; o ligado, bastante mais claro.
    const auto caixaDesligada = claro ? sup.interpolatedWith (juce::Colours::white, 0.22f) : up.interpolatedWith (tx2, 0.03f);
    const auto caixaLigada = claro ? up.interpolatedWith (juce::Colours::white, 0.6f) : up2.interpolatedWith (tx2, 0.12f);
    const auto contornoDesligado = claro ? borda2 : borda2.interpolatedWith (tx, 0.18f);
    const auto contornoLigado = claro ? tx : borda2.interpolatedWith (tx2, 0.42f);
    const auto textoDesligado = tx.interpolatedWith (tx2, 0.35f);
    const auto corPedal = legivel (colours::pedais == ambiente::Cores::soLigados ? ac : corDe (pedal), ligado ? caixaLigada : caixaDesligada);
    if (emLinha)
    {
        // Uma fila baixa: a caixa lisa, a tira da cor à esquerda e o nome na mesma linha.
        g.setColour (ligado ? caixaLigada : caixaDesligada);
        g.fillPath (forma);
        g.setColour (ligado ? contornoLigado : contornoDesligado);
        g.strokePath (forma, juce::PathStrokeType (1.0f));
        {
            juce::Graphics::ScopedSaveState guarda (g);
            g.reduceClipRegion (forma);
            g.setColour (ligado ? colours::tira : contornoDesligado);
            g.fillRect (r.withWidth (juce::jmax (4.0f, 5.0f * kk)));
        }
        const float pxNome = juce::jlimit (9.5f, 15.0f, juce::jmin (letraPx * 0.9f, 13.0f * juce::jmax (0.8f, kk)));
        const auto zona = r.reduced (10.0f, 0.0f).withTrimmedLeft (6.0f);
        if (modelo.isNotEmpty() && r.getHeight() >= 2.6f * pxNome)
        {
            const float meio = r.getCentreY(), px2 = juce::jmax (9.5f, pxNome * 0.85f);
            pintaNomes (g, { zona.getX(), meio - pxNome * 1.35f, zona.getWidth(), pxNome * 1.3f }, { zona.getX(), meio + 1.0f, zona.getWidth(), pxNome * 1.35f },
                        px2, pxNome, ligado ? tx2 : textoDesligado, juce::Justification::centredLeft);
        }
        else
        {
        g.setColour (ligado ? tx2 : textoDesligado);
        g.setFont (letra (pxNome, ligado ? 700 : 600));
        g.drawFittedText (nomeMostrado(), zona.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
    }
    else
    {
        // (v0.88, o Grafite escolhido pelo utilizador a 16/12/2026; maquete final do estudo do aspeto) Um
        // mosaico liso: o ícone do efeito em cima à esquerda, «ON» / «OFF» em cima à direita, o nome em
        // baixo e, ligado, a tira vermelha grossa encostada ao fundo. Ligado fica um tom acima da
        // superfície, com o ícone e o «ON» na cor do pedal.
        const bool blocos = colours::pedais == ambiente::Cores::blocos;
        if (blocos)
        {
            // v0.90 (o Live mode D5): ligado, um bloco cheio na cor da família com o texto preto. Desligado (v0.93,
            // pedido do utilizador: «não tão pretos», escolheu a proposta B com «o cinzento mais escuro»): um
            // cinzento-carvão igual para todos, contorno e texto também cinzentos (sem cor). Sem a tira.
            const auto corBloco = corDaCategoria (pedal);
            if (ligado)
            {
                g.setColour (corBloco);
                g.fillPath (forma);
            }
            else
            {
                // v0.93 (pedido do utilizador: «desligados não devem ter cor, fica cinza»): tudo cinzento.
                g.setColour (juce::Colour (0xff141519));
                g.fillPath (forma);
                g.setColour (juce::Colour (0xff3a3e46));
                g.strokePath (forma, juce::PathStrokeType (1.5f));
            }
            const auto tinta = ligado ? juce::Colour (0xff000000) : juce::Colour (0xff8b9099);
            const float margem = 12.0f * e;
            desenhaIcone (g, pedal, { r.getX() + margem, r.getY() + margem, 28.0f * e, 28.0f * e }, tinta);
            g.setColour (tinta);
            g.setFont (letra (juce::jmax (10.0f, 14.0f * e), 700).withExtraKerningFactor (0.08f));
            g.drawText (ligado ? "ON" : "OFF", juce::Rectangle<float> (r.getRight() - margem - 50.0f * e, r.getY() + 13.0f * e, 50.0f * e, 16.0f * e),
                        juce::Justification::centredRight, false);
            // v0.93 (pedido do utilizador: «letras maiores»): o nome passa de 18 a 24 px na escala 1; os
            // compridos (COMPRESSOR) encolhem até caber.
            const float pxNome = juce::jlimit (13.0f, 32.0f, 24.0f * e);
            const auto zonaNome = juce::Rectangle<float> (r.getX() + margem, r.getBottom() - 12.0f * e - pxNome * 1.2f, r.getWidth() - 2.0f * margem, pxNome * 1.2f);
            if (modelo.isNotEmpty())   // no palco o nome do pedal fica por baixo do ícone e o modelo em baixo, em letras grandes
            {
                const float px2 = juce::jmax (11.0f, 14.0f * e), x2 = r.getX() + margem + 34.0f * e;
                pintaNomes (g, { x2, r.getY() + margem, r.getRight() - margem - 42.0f * e - x2, 28.0f * e }, zonaNome.withTop (zonaNome.getY() - pxNome * 0.9f), px2, pxNome * 0.8f,
                            tinta, juce::Justification::bottomLeft);
            }
            else
            {
            g.setFont (letra (pxNome, 700));
            g.drawFittedText (upper (nomeMostrado()), zonaNome.toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
            }
            if (pressed)
            {
                g.setColour (juce::Colours::white.withAlpha (0.12f));
                g.fillPath (forma);
            }
        }
        else
        {
        // (v1.14) A cor da família: o mosaico ligado tingido com ela (escurecido até as letras brancas se lerem, contraste 4,5), o contorno
        // e a tira nessa cor; nos desligados, só um toque dela no ícone.
        const bool familia = colours::pedais == ambiente::Cores::familia;
        const auto corFam = corDaCategoria (pedal);
        auto caixa = ligado ? caixaLigada : caixaDesligada;
        if (familia && ligado)
        {
            caixa = caixaLigada.interpolatedWith (corFam, 0.30f);
            for (int k = 0; k < 12 && ambiente::contraste (tx2, caixa) < 4.5; ++k)
                caixa = caixa.darker (0.08f);
        }
        g.setColour (caixa);
        g.fillPath (forma);
        g.setColour (ligado ? (familia ? corFam.withAlpha (0.95f) : contornoLigado) : contornoDesligado);
        g.strokePath (forma, juce::PathStrokeType (ligado ? 1.5f : 1.0f));
        if (pressed)
        {
            g.setColour ((claro ? juce::Colours::black : juce::Colours::white).withAlpha (0.05f));
            g.fillPath (forma);
        }
        const float margem = 12.0f * e;
        const float lado = 30.0f * e;
        const auto corIcone = familia ? (ligado ? tx2 : corFam.interpolatedWith (textoDesligado, 0.55f)) : (ligado ? corPedal : textoDesligado);
        desenhaIcone (g, pedal, { r.getX() + margem, r.getY() + margem, lado, lado }, corIcone);
        g.setColour (familia && ligado ? tx2 : (ligado ? corPedal : textoDesligado));
        g.setFont (letra (juce::jmax (9.0f, 12.0f * e), 700).withExtraKerningFactor (0.08f));
        g.drawText (ligado ? "ON" : "OFF", juce::Rectangle<float> (r.getRight() - margem - 44.0f * e, r.getY() + 13.0f * e, 44.0f * e, 13.0f * e),
                    juce::Justification::centredRight, false);
        const float pxNome = juce::jlimit (11.0f, 24.0f, 18.0f * e);
        const auto zonaNome = juce::Rectangle<float> (r.getX() + margem, r.getBottom() - 13.0f * e - pxNome * 1.25f, r.getWidth() - 2.0f * margem, pxNome * 1.25f);
        g.setColour (ligado ? tx2 : textoDesligado);
        g.setFont (letra (pxNome, ligado ? 700 : 600));
        if (modelo.isNotEmpty())
        {
            const float x2 = r.getX() + margem + lado + 8.0f * e;
            pintaNomes (g, { x2, r.getY() + margem, r.getRight() - margem - 34.0f * e - x2, lado }, zonaNome.withTop (zonaNome.getY() - pxNome * 0.95f),
                        juce::jlimit (10.0f, 18.0f, 14.0f * e), pxNome, ligado ? tx2 : textoDesligado, juce::Justification::bottomLeft);
        }
        else
            g.drawFittedText (nomeMostrado(), zonaNome.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        if (ligado)
        {
            // A tira: 6 px de altura no mosaico da maquete, de margem a margem, com os cantos de cima redondos.
            const float alto = juce::jmax (5.0f, 8.0f * e);
            juce::Path tira;
            tira.addRoundedRectangle (r.getX() + margem, r.getBottom() - alto - 0.5f, r.getWidth() - 2.0f * margem, alto, 2.0f * e, 2.0f * e, true, true, false, false);
            g.setColour (familia ? corFam : colours::tira);
            g.fillPath (tira);
        }
        if (aviso.isNotEmpty())
        {
            g.setColour (warn.withAlpha (0.9f));
            g.setFont (letra (juce::jmax (8.0f, 9.5f * e), 700));
            g.drawFittedText (T (aviso), juce::Rectangle<float> (r.getX() + margem, zonaNome.getY() - 13.0f * e, r.getWidth() - 2.0f * margem, 12.0f * e).toNearestInt(),
                              juce::Justification::centredLeft, 1, 0.75f);
        }
        }
    }

    // O toque longo: uma barra fina enche-se da esquerda para a direita, em cima, dentro da caixa.
    if (const float t = progresso(); t > 0.0f)
    {
        const float alto = juce::jmax (3.0f, 4.0f * kk);
        const auto calha = r.reduced (juce::jmax (raio, 8.0f * kk), 0.0f).withY (r.getY() + alto * 0.5f).withHeight (alto);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (calha, alto * 0.5f);
        g.setColour (ac);
        g.fillRoundedRectangle (calha.withWidth (juce::jmax (alto, calha.getWidth() * t)), alto * 0.5f);
    }
    if (open)
    {
        // O pedal aberto na gaveta: um contorno claro de 2 px, afastado 2 px (como na maquete).
        g.setColour (tx2);
        g.drawRoundedRectangle (r.expanded (3.0f), raio + 3.0f, 2.0f);
    }
    if (arrastando)
    {
        g.setColour (fundo.withAlpha (0.55f));
        g.fillPath (forma);
    }
}

void PedalPill::paintOverChildren (juce::Graphics& g)
{
    const auto r = caixa();
    if (learning)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
        g.drawRoundedRectangle (r.reduced (1.0f), juce::jmin (12.0f, r.getWidth() * 0.3f), 3.0f);
    }
    else if (learned)
    {
        g.setColour (clean.brighter (0.3f));
        // (v0.88) por baixo do «ON» / «OFF», que ocupa o canto de cima
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withPosition (r.getRight() - 18.0f, r.getY() + juce::jmax (16.0f, r.getHeight() * 0.25f)));
    }
}

void PedalPill::Relogio::timerCallback()
{
    if (pill.progresso() >= 1.0f)
    {
        stopTimer();
        pill.desde = -1.0;
        pill.pressed = false;
        pill.longPressed = true;
        pill.repaint();
        if (pill.onAdjust != nullptr)
            pill.onAdjust();
        return;
    }
    pill.repaint();
}

void PedalPill::cancela()
{
    relogio.stopTimer();
    desde = -1.0;
    repaint();
}

void PedalPill::mouseDown (const juce::MouseEvent& e)
{
    // O clique direito do rato: o MIDI learn. Com o dedo não há clique direito nem menu.
    rightClick = e.mods.isPopupMenu() && ! e.source.isTouch();
    longPressed = false;
    if (rightClick)
    {
        if (! locked && onRightClick != nullptr && learnId.isNotEmpty())
            onRightClick (this);
        return;
    }
    pressed = true;
    if (onAdjust != nullptr && ! locked && ! toqueAbre && ! mais)
    {
        desde = juce::Time::getMillisecondCounterHiRes();
        relogio.startTimerHz (60);
    }
    repaint();
}

void PedalPill::mouseDrag (const juce::MouseEvent& e)
{
    if (rightClick || longPressed)
        return;
    if (e.getDistanceFromDragStart() > 12)
        cancela();   // a arrastar não é um toque longo
    if (onArrasta == nullptr || locked || learning || mais)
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

void PedalPill::mouseUp (const juce::MouseEvent& e)
{
    relogio.stopTimer();
    desde = -1.0;
    if (arrastando)
    {
        arrastando = false;
        if (auto* pai = getParentComponent(); pai != nullptr && onArrasta != nullptr)
            onArrasta (e.getEventRelativeTo (pai).getPosition(), 2);
    }
    else if (! rightClick && ! longPressed && pressed && getLocalBounds().contains (e.getPosition()))
    {
        // Largar antes do segundo conta como toque simples.
        if (toqueAbre && onAdjust != nullptr)
            onAdjust();
        else if (onClick != nullptr)
            onClick();
    }
    pressed = rightClick = longPressed = false;
    repaint();
}

// --- O visor do modelo (no amp) ---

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

namespace
{
    float escalaDoVisor (juce::Rectangle<float> r) { return juce::jlimit (0.4f, 1.6f, r.getHeight() / 70.0f); }
}

juce::Rectangle<float> ChipButton::prevArea() const
{
    if (! hasSteps())
        return {};
    // As setas ‹ › encostadas ao nome (como «‹   BRIT 59   ›»), com 44 px de toque, pelo menos.
    const auto r = getLocalBounds().toFloat();
    if (temCara())
    {
        // (v0.88, o Grafite) Dois botões quadrados à direita da caixa (34 px na de 112 de altura, 14 entre
        // eles e 22 até à borda), com 44 px de toque, pelo menos.
        const float sc = r.getHeight() / 112.0f, dd = 34.0f * sc, t = juce::jmax (44.0f, dd + 6.0f * sc);
        const float cx = r.getWidth() - 22.0f * sc - dd * 0.5f - juce::jmax (44.0f, 48.0f * sc);   // (o › nunca sai da caixa)
        return juce::Rectangle<float> (t, t).withCentre ({ cx, r.getCentreY() });
    }
    if (longe)
    {
        // «Ao longe»: encostadas às bordas, à altura do nome (44 px de toque, pelo menos).
        const float kl = juce::jlimit (0.4f, 1.6f, r.getHeight() / 64.0f);
        return { 0.0f, 0.0f, juce::jmax (44.0f, 42.0f * kl), juce::jmax (44.0f, r.getHeight() * 0.66f) };
    }
    const float k = escalaDoVisor (r);
    const float w = juce::GlyphArrangement::getStringWidth (letra (24.0f * k, 700), upper (text));
    const float meio = juce::jmin (w * 0.5f + 22.0f * k, r.getWidth() * 0.5f - 22.0f * k);
    return juce::Rectangle<float> (juce::jmax (44.0f, 40.0f * k), r.getHeight() * 0.62f)
               .withCentre ({ r.getCentreX() - meio - 12.0f * k, r.getY() + r.getHeight() * 0.62f });
}

juce::Rectangle<float> ChipButton::nextArea() const
{
    if (! hasSteps())
        return {};
    const auto a = prevArea();
    if (temCara())
        return a.translated (juce::jmax (44.0f, (float) getHeight() / 112.0f * 48.0f), 0.0f);
    if (longe)
        return a.withX ((float) getWidth() - a.getWidth());
    const auto c = getLocalBounds().toFloat().getCentreX();
    return a.withX (c + (c - a.getRight()));
}

float ChipButton::letraCaraNome() const
{
    const auto r = getLocalBounds().toFloat();
    float px = 54.0f * r.getHeight() / 112.0f;
    while (px > 10.0f && juce::GlyphArrangement::getStringWidth (letra (px, 700).withExtraKerningFactor (0.04f), caraNome) > r.getWidth() - 16.0f)
        px -= 0.5f;
    return px;
}

void ChipButton::paint (juce::Graphics& g)
{
    if (temCara())
    {
        // (v0.88, o Grafite) A caixa do modelo: em cima, pequeno, «AMP · MODELO NAM»; o nome do modelo grande
        // numa linha; por baixo o canal e o que há a dizer do modelo (a calibração, um aviso); à direita
        // dois botões quadrados ‹ ›. Medidas da maquete (a caixa com 112 px de altura).
        const auto r = getLocalBounds().toFloat();
        const float sc = r.getHeight() / 112.0f;
        const auto caixa = r.reduced (0.5f);
        g.setColour (pressed ? fundo.interpolatedWith (up, 0.5f) : fundo);
        g.fillRoundedRectangle (caixa, 6.0f * sc);
        g.setColour (borda);
        g.drawRoundedRectangle (caixa, 6.0f * sc, 1.0f);
        const float x0 = r.getX() + 22.0f * sc;
        const float xMax = hasSteps() ? prevArea().getCentreX() - 17.0f * sc - 14.0f * sc : r.getRight() - 22.0f * sc;
        const float pxCima = juce::jmax (8.5f, 11.5f * sc), pxNome = juce::jmax (11.0f, 26.0f * sc), pxSub = juce::jmax (9.0f, 12.5f * sc);
        // As três linhas, ao meio da caixa: 11 + 6 + 26 + 6 + 12 na maquete.
        const float hNome = pxNome * 1.15f;
        float y = r.getCentreY() - (pxCima * 1.2f + 5.0f * sc + hNome + 4.0f * sc + pxSub * 1.2f) * 0.5f;
        g.setColour (mut);
        g.setFont (letra (pxCima, 600).withExtraKerningFactor (0.06f));
        g.drawText (upper (T (rotulo)), juce::Rectangle<float> (x0, y, xMax - x0, pxCima * 1.2f), juce::Justification::centredLeft, false);
        y += pxCima * 1.2f + 5.0f * sc;
        auto nome = caraSub;
        const auto fNome = letra (pxNome, 600);
        if (juce::GlyphArrangement::getStringWidth (fNome, nome) > xMax - x0)
        {
            while (nome.length() > 1 && juce::GlyphArrangement::getStringWidth (fNome, nome.trimEnd() + juce::String::fromUTF8 ("…")) > xMax - x0)
                nome = nome.dropLastCharacters (1);
            nome = nome.trimEnd() + juce::String::fromUTF8 ("…");
        }
        g.setColour (dimmed ? mut : tx2);
        g.setFont (fNome);
        g.drawText (nome, juce::Rectangle<float> (x0, y, xMax - x0, hNome), juce::Justification::centredLeft, false);
        y += hNome + 4.0f * sc;
        // O canal e, se há, a etiqueta (na cor dela quando é um aviso).
        const auto canal = misto (caraNome);
        const auto fSub = letra (pxSub, 500);
        g.setFont (fSub);
        g.setColour (tx);
        g.drawText (canal, juce::Rectangle<float> (x0, y, xMax - x0, pxSub * 1.2f), juce::Justification::centredLeft, false);
        if (tag.isNotEmpty())
        {
            const float wCanal = juce::GlyphArrangement::getStringWidth (fSub, canal + juce::String::fromUTF8 (" · "));
            g.drawText (juce::String::fromUTF8 (" · "), juce::Rectangle<float> (x0 + juce::GlyphArrangement::getStringWidth (fSub, canal), y, 20.0f * sc, pxSub * 1.2f),
                        juce::Justification::centredLeft, false);
            g.setColour (tagColour == colours::tx || tagColour == muted ? tx : legivel (tagColour, fundo));
            g.drawFittedText (tag, juce::Rectangle<float> (x0 + wCanal, y, juce::jmax (10.0f, xMax - x0 - wCanal), pxSub * 1.2f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }
        if (hasSteps())
            for (const int dir : { -1, 1 })
            {
                const auto a = juce::Rectangle<float> (34.0f * sc, 34.0f * sc).withCentre ((dir < 0 ? prevArea() : nextArea()).getCentre());
                g.setColour (pressedStep == dir ? up2 : up);
                g.fillRoundedRectangle (a, 6.0f * sc);
                g.setColour (borda2);
                g.drawRoundedRectangle (a.reduced (0.5f), 6.0f * sc, 1.0f);
                g.setColour (tx);
                g.setFont (letra (juce::jmax (12.0f, 20.0f * sc), 500));
                g.drawText (dir < 0 ? juce::String::fromUTF8 ("‹") : juce::String::fromUTF8 ("›"), a.translated (0.0f, -1.5f * sc), juce::Justification::centred, false);
            }
        return;
    }
    if (longe)
    {
        // «Ao longe»: sem fundo; o nome do modelo em branco (o maior que couber, até 28 px na
        // proposta), entre ‹ e ›; por baixo, pequena, a etiqueta (o que falta: cabine, amp...).
        const auto r = getLocalBounds().toFloat();
        const float kl = juce::jlimit (0.4f, 1.6f, r.getHeight() / 64.0f);
        if (pressed)
        {
            g.setColour (longe::texto().withAlpha (0.08f));
            g.fillRoundedRectangle (r, 8.0f * kl);
        }
        const auto seta = prevArea().isEmpty() ? juce::Rectangle<float> (0.0f, 0.0f, 8.0f, r.getHeight() * 0.66f) : prevArea();
        const auto linhaNome = juce::Rectangle<float> (seta.getRight(), 0.0f, r.getWidth() - 2.0f * seta.getRight(), seta.getHeight());
        const auto nome = upper (text);
        float px = 28.0f * kl;
        while (px > 11.0f && juce::GlyphArrangement::getStringWidth (letra (px, 700), nome) > linhaNome.getWidth() - 4.0f)
            px -= 0.5f;
        g.setColour (dimmed ? longe::apagado() : longe::texto());
        g.setFont (letra (px, 700));
        g.drawFittedText (nome, linhaNome.toNearestInt(), juce::Justification::centred, 1, 0.75f);
        if (hasSteps())
            for (const int dir : { -1, 1 })
            {
                const auto a = dir < 0 ? prevArea() : nextArea();
                if (pressedStep == dir)
                {
                    g.setColour (longe::texto().withAlpha (0.1f));
                    g.fillRoundedRectangle (a.reduced (3.0f), 6.0f);
                }
                g.setColour (longe::texto2());
                g.setFont (letra (34.0f * kl, 700));
                g.drawText (dir < 0 ? juce::String::fromUTF8 ("‹") : juce::String::fromUTF8 ("›"), a, juce::Justification::centred, false);
            }
        if (tag.isNotEmpty())
        {
            g.setColour (legivel (tagColour, longe::fundo()));
            g.setFont (letra (juce::jmax (10.0f, 12.0f * kl), 700));
            g.drawFittedText (upper (tag), r.withTop (seta.getBottom()).reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centredTop, 1, 0.7f);
        }
        return;
    }
    // O visor (ecrã novo): o fundo dos visores, cantos de 10; em cima «MODELO NAM DO CRUNCH» (e a
    // etiqueta, se houver alguma coisa a dizer), por baixo «‹ NOME ›» grande, na cor de destaque.
    const auto r = getLocalBounds().toFloat();
    const float k = escalaDoVisor (r);
    g.setColour (pressed ? fundo2.overlaidWith (tx.withAlpha (0.06f)) : fundo2);
    g.fillRoundedRectangle (r, 10.0f * k);

    auto cima = r.withTrimmedTop (9.0f * k).withHeight (13.0f * k);
    const auto fCima = lbl (10.0f * k);
    juce::String linha = upper (header);
    g.setFont (fCima);
    const float wCabeca = juce::GlyphArrangement::getStringWidth (fCima, linha);
    float wTag = 0.0f;
    const auto fTag = letra (9.5f * k, 700);
    if (tag.isNotEmpty())
        wTag = juce::GlyphArrangement::getStringWidth (fTag, upper (tag)) + 12.0f * k;
    const float x0 = cima.getCentreX() - (wCabeca + (wTag > 0.0f ? wTag + 8.0f * k : 0.0f)) * 0.5f;
    g.setColour (mut);
    g.drawText (linha, juce::Rectangle<float> (x0, cima.getY(), wCabeca + 2.0f, cima.getHeight()), juce::Justification::centredLeft, false);
    if (wTag > 0.0f)
    {
        const auto pill = juce::Rectangle<float> (x0 + wCabeca + 8.0f * k, cima.getY() - 1.0f * k, wTag, cima.getHeight() + 2.0f * k);
        g.setColour (tagColour.withAlpha (0.18f));
        g.fillRoundedRectangle (pill, 3.0f * k);
        g.setColour (ambienteClaro() ? tagColour.darker (0.6f) : tagColour);
        g.setFont (fTag);
        g.drawText (upper (tag), pill, juce::Justification::centred, false);
    }

    const auto fNome = letra (24.0f * k, 700);
    const auto nome = upper (text);
    auto baixo = r.withTop (cima.getBottom()).withTrimmedBottom (4.0f * k);
    g.setColour (dimmed ? mut : ac2);
    g.setFont (fNome);
    const float w = juce::jmin (juce::GlyphArrangement::getStringWidth (fNome, nome), r.getWidth() - 110.0f * k);
    g.drawFittedText (nome, baixo.withSizeKeepingCentre (w + 4.0f, baixo.getHeight()).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    if (hasSteps())
        for (const int dir : { -1, 1 })
        {
            const auto a = dir < 0 ? prevArea() : nextArea();
            if (pressedStep == dir)
            {
                g.setColour (tx.withAlpha (0.1f));
                g.fillRoundedRectangle (a.reduced (4.0f), 6.0f);
            }
            g.setColour (dimmed ? mut : ac2);
            g.setFont (fNome);
            g.drawText (dir < 0 ? juce::String::fromUTF8 ("‹") : juce::String::fromUTF8 ("›"), a, juce::Justification::centred, false);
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


// --- Botão rotativo (o amp e as propriedades dos pedais) ---

AmpKnob::AmpKnob (juce::RangedAudioParameter& p, juce::String label)
    : param (p), name (std::move (label))
{
    interruptor = dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr;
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

float AmpKnob::folga() const
{
    // (v0.88) Os botões do Grafite já trazem a escala (ou o anel) dentro da caixa: o nome fica perto.
    const int estilo = doAmp ? estiloPotAmp : estiloPotPedais;
    return estilo == estiloAparelho || estilo == estiloArco ? juce::jmax (4.0f, diametroMax * 0.09f) : 14.0f * diametroMax / 80.0f;
}

AmpKnob::Nome AmpKnob::nomeArrumado() const
{
    // A letra que caiba na largura (até 9,5 px); um nome comprido que nem assim cabe parte-se em
    // duas linhas (no espaço do meio). (v0.88) O nome escreve-se como numa frase: «Low cut».
    const auto name = misto (this->name);
    Nome n;
    const float largura = (float) getWidth() - 6.0f;
    n.px = letraNome;
    while (n.px > 9.5f && juce::GlyphArrangement::getStringWidth (letra (n.px, 700), name) > largura)
        n.px -= 0.5f;
    n.linhas.add (name);
    if (juce::GlyphArrangement::getStringWidth (letra (n.px, 700), name) > largura && name.containsChar (' '))
    {
        int corte = -1, melhor = 1000;
        for (int i = 0; i < name.length(); ++i)
            if (name[i] == ' ' && std::abs (i - name.length() / 2) < melhor)
            {
                melhor = std::abs (i - name.length() / 2);
                corte = i;
            }
        n.linhas = { name.substring (0, corte), name.substring (corte + 1) };
        n.px = letraNome;
        while (n.px > 9.5f && (juce::GlyphArrangement::getStringWidth (letra (n.px, 700), n.linhas[0]) > largura
                               || juce::GlyphArrangement::getStringWidth (letra (n.px, 700), n.linhas[1]) > largura))
            n.px -= 0.5f;
    }
    return n;
}

bool AmpKnob::nomeCabe() const
{
    const auto n = nomeArrumado();
    for (const auto& l : n.linhas)
        if (juce::GlyphArrangement::getStringWidth (letra (n.px, 700), l) > (float) getWidth() - 6.0f)
            return false;
    return true;
}

float AmpKnob::diametro() const
{
    // O disco o maior que couber (até diametroMax), com o nome (uma ou duas linhas) e o valor por baixo.
    const auto b = getLocalBounds().toFloat();
    if (cara > 0)
    {
        // A cara: o nome por cima, o disco e o valor por baixo.
        const float kc = diametroMax / 52.0f;
        return juce::jmax (12.0f, juce::jmin (diametroMax, b.getWidth() - 8.0f, b.getHeight() - letraNome * 1.3f - letraValor * 1.25f - 14.0f * kc));
    }
    if (longe)
    {
        // «Ao longe»: o nome por cima (uma linha), o disco e o valor grande por baixo.
        const float kl = diametroMax / 112.0f;
        const float texto = letraNome * 1.3f + 16.0f * kl + letraValor * 1.15f;
        return juce::jmax (12.0f, juce::jmin (diametroMax, b.getWidth() - 14.0f, b.getHeight() - texto - 4.0f));
    }
    const auto n = nomeArrumado();
    const float texto = folga() + juce::jmax (letraNome * 1.25f, n.px * 1.2f * (float) n.linhas.size()) + letraValor * 1.3f;
    return juce::jmax (12.0f, juce::jmin (diametroMax, b.getWidth() - (aoFundo ? 4.0f : 12.0f), b.getHeight() - texto - (aoFundo ? 2.0f : 10.0f)));
}

juce::Rectangle<float> AmpKnob::disco() const
{
    const auto b = getLocalBounds().toFloat();
    const float d = diametro();
    if (cara > 0)
    {
        const float kc = diametroMax / 52.0f;
        const float total = letraNome * 1.3f + 7.0f * kc + d + 7.0f * kc + letraValor * 1.25f;
        return juce::Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getCentreY() - total * 0.5f + letraNome * 1.3f + 7.0f * kc + d * 0.5f });
    }
    if (longe)
    {
        const float kl = diametroMax / 112.0f;
        const float total = letraNome * 1.3f + 8.0f * kl + d + 8.0f * kl + letraValor * 1.15f;
        const float topo = b.getCentreY() - total * 0.5f;
        return juce::Rectangle<float> (d, d).withCentre ({ b.getCentreX(), topo + letraNome * 1.3f + 8.0f * kl + d * 0.5f });
    }
    const auto n = nomeArrumado();
    const float total = d + folga() + juce::jmax (letraNome * 1.25f, n.px * 1.2f * (float) n.linhas.size()) + letraValor * 1.3f;
    const float topo = aoFundo ? b.getBottom() - total : b.getCentreY() - total * 0.5f;
    return juce::Rectangle<float> (d, d).withCentre ({ b.getCentreX(), topo + d * 0.5f });
}

juce::Rectangle<float> AmpKnob::calha() const
{
    // (v0.85) O valor em cima, o nome em baixo e o curso no meio (meia tampa de margem).
    auto r = getLocalBounds().toFloat();
    const float k = juce::jlimit (0.7f, 1.6f, r.getHeight() / 220.0f);
    r.removeFromTop (22.0f * k);
    r.removeFromBottom (22.0f * k);
    return r.reduced (0.0f, 20.0f * k);
}

void AmpKnob::paint (juce::Graphics& g)
{
    if (fader)
    {
        // (v0.85, proposta A escolhida pelo utilizador) Fader de consola: calha fina, marcas a cada
        // quarto da escala, a linha do 0 e uma tampa larga e gorda com um risco azul.
        const auto r = getLocalBounds().toFloat();
        const auto c = calha();
        const float k = juce::jlimit (0.7f, 1.6f, r.getHeight() / 220.0f);
        const float v = param.getValue();
        const float y = c.getBottom() - v * c.getHeight();
        const float cx = r.getCentreX();
        g.setColour (juce::Colour (0xff2d3036));
        for (int q = 0; q <= 8; ++q)
        {
            const float ym = c.getY() + c.getHeight() * (float) q / 8.0f;
            const float w = q == 4 ? 0.36f : 0.22f;
            g.fillRect (juce::Rectangle<float> (r.getX() + r.getWidth() * 0.12f, ym - 0.5f, r.getWidth() * w, 1.0f));
            g.fillRect (juce::Rectangle<float> (r.getRight() - r.getWidth() * (0.12f + w), ym - 0.5f, r.getWidth() * w, 1.0f));
        }
        const float wc = 10.0f * k;
        const auto calhaR = juce::Rectangle<float> (cx - wc * 0.5f, c.getY() - 4.0f * k, wc, c.getHeight() + 8.0f * k);
        g.setColour (juce::Colour (0xff101114));
        g.fillRoundedRectangle (calhaR, wc * 0.5f);
        // A parte acesa, do meio (0) até à tampa.
        const float y0 = c.getCentreY();
        g.setColour ((apagado ? colours::ac.withSaturation (0.0f) : colours::ac).withAlpha (0.85f));
        g.fillRoundedRectangle (juce::Rectangle<float> (cx - wc * 0.5f, juce::jmin (y, y0), wc, std::abs (y - y0)), wc * 0.5f);
        // A tampa.
        const float tw = juce::jmin (r.getWidth() * 0.9f, 66.0f * k), th = 44.0f * k;
        const auto t = juce::Rectangle<float> (cx - tw * 0.5f, y - th * 0.5f, tw, th);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (t.translated (0.0f, 3.0f * k), 7.0f * k);
        juce::ColourGradient gr (juce::Colour (0xff4a4f57), 0.0f, t.getY(), juce::Colour (0xff33363c), 0.0f, t.getBottom(), false);
        gr.addColour (0.48, juce::Colour (0xff2a2d32));
        gr.addColour (0.52, juce::Colour (0xff1d1f23));
        g.setGradientFill (gr);
        g.fillRoundedRectangle (t, 7.0f * k);
        g.setColour (juce::Colours::white.withAlpha (dragging ? 0.35f : 0.18f));
        g.drawRoundedRectangle (t.reduced (0.5f), 7.0f * k, 1.0f);
        g.setColour (apagado ? tx2 : colours::ac);
        g.fillRoundedRectangle (t.reduced (tw * 0.1f, 0.0f).withSizeKeepingCentre (tw * 0.8f, 3.0f * k), 1.5f * k);
        // O valor em cima e o nome em baixo.
        g.setColour (learning ? colours::ac : tx);
        g.setFont (lbl (juce::jmax (11.0f, 14.0f * k)));
        g.drawText (apagado ? T ("DESL.") : lingua::tenta (param.getCurrentValueAsText()), r.withHeight (20.0f * k), juce::Justification::centred, false);
        g.setColour (tx2);
        g.setFont (lbl (juce::jmax (10.5f, 13.0f * k)));
        g.drawFittedText (misto (name), r.withTop (r.getBottom() - 20.0f * k).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        return;
    }
    const auto b = getLocalBounds().toFloat();
    const auto d = disco();
    const int estilo = doAmp ? estiloPotAmp : estiloPotPedais;
    const auto name = misto (this->name);
    // Um interruptor dizia «On»/«Off» (o texto do JUCE) também em português.
    auto valor = apagado ? T ("DESL.") : interruptor ? (param.getValue() > 0.5f ? T ("Ligado") : T ("Desligado"))
                                                     : lingua::tenta (param.getCurrentValueAsText());
    if (cara > 0)
    {
        // A cara: o botão do amp a sério e as letras na cor da placa.
        const float kc = diametroMax / 52.0f;
        desenhaBotaoCara (g, d, param.getValue(), cara, apagado);
        if (learning)
        {
            const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
            g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
            g.drawEllipse (d.expanded (5.0f), 2.5f);
        }
        const auto n = nomeArrumado();
        g.setColour (caraTexto.withAlpha (apagado ? 0.55f : 1.0f));
        g.setFont (letra (n.px, 600).withExtraKerningFactor (0.07f));
        g.drawFittedText (n.linhas.joinIntoString (" "), juce::Rectangle<float> (b.getX(), d.getY() - 7.0f * kc - letraNome * 1.3f, b.getWidth(), letraNome * 1.3f).toNearestInt(),
                          juce::Justification::centredBottom, 1, 0.8f);
        g.setFont (letra (letraValor, 600));
        if (cara >= 3)
            g.setColour (juce::Colour (0xffb9c1ca).withAlpha (apagado ? 0.55f : 1.0f));
        g.drawFittedText (valor, juce::Rectangle<float> (b.getX(), d.getBottom() + 7.0f * kc, b.getWidth(), letraValor * 1.25f).toNearestInt(),
                          juce::Justification::centredTop, 1, 0.7f);
        return;
    }
    if (longe)
    {
        // «Ao longe»: o estilo do menu Estilo, se não é o clássico (sem o número dentro: o valor
        // grande vai por baixo); com o clássico, o botão grande com arco da proposta.
        if (estilo == estiloClassico)
            desenhaBotaoLonge (g, d, param.getValue(), apagado);
        else
            desenhaBotao (g, d, param.getValue(), apagado, estilo, {});
    }
    else
        desenhaBotao (g, d, param.getValue(), apagado, estilo, valor);
    if (learning)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
        g.drawEllipse (d.expanded (7.0f), 2.5f);
    }
    else if (learned)
    {
        g.setColour (clean.brighter (0.3f));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (d.getTopRight().translated (2.0f, 0.0f)));
    }
    if (longe)
    {
        const float kl = diametroMax / 112.0f;
        const auto n = nomeArrumado();
        g.setColour (apagado ? longe::apagado() : longe::texto2());
        g.setFont (letra (n.px, 700).withExtraKerningFactor (0.06f));
        g.drawFittedText (n.linhas.joinIntoString (" "), juce::Rectangle<float> (b.getX(), d.getY() - 8.0f * kl - letraNome * 1.3f, b.getWidth(), letraNome * 1.3f).reduced (3.0f, 0.0f).toNearestInt(),
                          juce::Justification::centredBottom, 1, 0.8f);
        g.setColour (apagado ? longe::apagado() : longe::texto());
        g.setFont (letra (letraValor, 700));
        g.drawFittedText (valor, juce::Rectangle<float> (b.getX(), d.getBottom() + 8.0f * kl, b.getWidth(), letraValor * 1.15f).toNearestInt(),
                          juce::Justification::centredTop, 1, 0.6f);
        return;
    }
    // (v0.88, o Grafite) O nome e, por baixo, o valor. No amp, o Drive e o Master («principal») mais
    // fortes e os outros um tom abaixo; nos pedais, todos claros. Um valor no mínimo fica apagado.
    auto texto = b.withTop (d.getBottom() + folga());
    const bool forte = principal || ! doAmp;
    g.setColour (apagado ? mut : forte ? tx2 : tx);
    const auto n = nomeArrumado();
    g.setFont (letra (n.px, principal ? 600 : 500));
    const float hLinha = n.linhas.size() > 1 ? n.px * 1.2f : letraNome * 1.25f;
    for (const auto& l : n.linhas)
        g.drawFittedText (l, texto.removeFromTop (hLinha).reduced (1.0f, 0.0f).toNearestInt(), juce::Justification::centredTop, 1, 0.9f);
    // (o anel com número e o neon já o têm dentro do disco)
    if (! estiloComNumero (estilo))
    {
        g.setColour (apagado || param.getValue() <= 0.0005f ? mut : forte ? tx2 : tx);
        g.setFont (letra (letraValor, principal ? 700 : 500));
        g.drawFittedText (valor, texto.removeFromTop (letraValor * 1.3f).toNearestInt(), juce::Justification::centredTop, 1, 0.8f);
    }
}

void AmpKnob::mouseDown (const juce::MouseEvent& e)
{
    if (locked)
        return;   // modo concerto: o som não se mexe sem querer
    if (e.mods.isPopupMenu() && ! e.source.isTouch())
    {
        if (onRightClick != nullptr)
            onRightClick (getParamId(), this);
        return;
    }
    dragging = true;
    mexeu = false;
    dragStart = param.getValue();
    param.beginChangeGesture();
    if (onAdjust != nullptr)
        startTimer (1000);
}

void AmpKnob::timerCallback()
{
    stopTimer();
    if (dragging && ! mexeu && onAdjust != nullptr)
    {
        param.endChangeGesture();
        dragging = false;
        onAdjust();
    }
}

void AmpKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    if (e.getDistanceFromDragStart() > 3)
    {
        mexeu = true;
        stopTimer();
    }
    if (interruptor)
        return;
    // (v0.85) O fader é sensível: não salta para onde se toca, e arrastar a altura toda do curso muda
    // meia escala (15 dB no EQ); com Shift (ou Ctrl) quatro vezes menos.
    const float por = fader ? 0.5f / juce::jmax (40.0f, calha().getHeight()) : 1.0f / 160.0f;
    const float fino = (fader && (modoFino || e.mods.isShiftDown() || e.mods.isCtrlDown())) ? 0.25f : 1.0f;
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() * por * fino));
    if (fader)
        repaint();
    if (onChange != nullptr)
        onChange();
}

void AmpKnob::mouseUp (const juce::MouseEvent& e)
{
    stopTimer();
    if (! dragging)
        return;
    // Um sim/não: um toque troca.
    if (interruptor && ! mexeu && getLocalBounds().contains (e.getPosition()))
    {
        param.setValueNotifyingHost (param.getValue() > 0.5f ? 0.0f : 1.0f);
        if (onChange != nullptr)
            onChange();
    }
    param.endChangeGesture();
    dragging = false;
}

void AmpKnob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (locked || interruptor)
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
    // Numa lista, um "dente" da roda passa à opção seguinte.
    const int passos = param.getNumSteps();
    const float passo = passos > 1 && passos < 100 ? 1.0f / (float) (passos - 1) : 0.025f;
    param.beginChangeGesture();
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, param.getValue() + (w.deltaY > 0.0f ? passo : -passo)));
    param.endChangeGesture();
    if (onChange != nullptr)
        onChange();
}

// --- O cartão do amp ---

// --- A cara do amp (v0.53): uma cabeça de amplificador para cada canal ---

namespace
{
    // As cores de cada cara (as do mockup do canvas «Tonedraw — interface»). Físicas: as mesmas em
    // todos os ambientes.
    struct TemaCara
    {
        juce::uint32 tolex, grao, placa[4], texto, disp, dispFundo, canto[3], friso, joia[3];
        int botao;   // 1 cromado, 2 preto com ponteiro dourado
    };

    const TemaCara& temaCara (int tema)
    {
        static const TemaCara temas[3] {
            // Clean: tolex creme, placa prateada, visor azul.
            { 0xffcdbf9f, 0xff9e8f70, { 0xffeceef0, 0xffc9cdd2, 0xffb6bbc1, 0xffd9dde1 }, 0xff1c2229, 0xff8fd8ff, 0xff060b10,
              { 0xffe9e5db, 0xff9c9686, 0xff5f5a4f }, 0xff8f877a, { 0xffc9f0ff, 0xff2f8fc4, 0xff0a2a40 }, 1 },
            // Crunch: tolex escuro gasto, cantos de cobre, placa champanhe, visor laranja.
            { 0xff1e1815, 0xff5c4738, { 0xffe2cdb0, 0xffc3a786, 0xffb4977a, 0xffcdb497 }, 0xff2c1d12, 0xffff9b3d, 0xff0e0806,
              { 0xff8a5a34, 0xff3a2416, 0xff1b120c }, 0xffb79b7d, { 0xffffb26b, 0xffc4521a, 0xff3a1405 }, 1 },
            // Lead: tolex e placa pretos, letras douradas, visor vermelho.
            { 0xff121213, 0xff3d3d42, { 0xff2a2a2c, 0xff18181a, 0xff101012, 0xff232325 }, 0xffe3c06b, 0xffff4b3a, 0xff0b0404,
              { 0xff8d8d8f, 0xff3d3d40, 0xff18181a }, 0xff6d5b33, { 0xffff9a8a, 0xffc41a1a, 0xff3a0505 }, 2 } };
        return temas[juce::jlimit (0, 2, tema)];
    }

    // O grão do tolex: ruído fractal (três oitavas de uma grelha aleatória que dá a volta, para se poder
    // repetir sem costuras) na cor do grão, com a transparência do mockup (1,35 − 2,2 × ruído).
    juce::Image graoDoTolex (juce::Colour cor)
    {
        constexpr int lado = 192;
        juce::Image img (juce::Image::ARGB, lado, lado, true);
        juce::Random rnd (7);
        std::vector<float> soma ((size_t) (lado * lado), 0.0f);
        float peso = 0.5f, total = 0.0f;
        for (const int celula : { 24, 8, 3 })
        {
            const int n = lado / celula;
            std::vector<float> grelha ((size_t) (n * n));
            for (auto& v : grelha)
                v = rnd.nextFloat();
            for (int y = 0; y < lado; ++y)
                for (int x = 0; x < lado; ++x)
                {
                    const float fx = (float) x / (float) celula, fy = (float) y / (float) celula;
                    const int x0 = (int) fx % n, y0 = (int) fy % n, x1 = (x0 + 1) % n, y1 = (y0 + 1) % n;
                    const float tx = fx - std::floor (fx), ty = fy - std::floor (fy);
                    const float a = grelha[(size_t) (y0 * n + x0)] + (grelha[(size_t) (y0 * n + x1)] - grelha[(size_t) (y0 * n + x0)]) * tx;
                    const float b = grelha[(size_t) (y1 * n + x0)] + (grelha[(size_t) (y1 * n + x1)] - grelha[(size_t) (y1 * n + x0)]) * tx;
                    soma[(size_t) (y * lado + x)] += peso * (a + (b - a) * ty);
                }
            total += peso;
            peso *= 0.5f;
        }
        juce::Image::BitmapData px (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < lado; ++y)
            for (int x = 0; x < lado; ++x)
            {
                const float ruido = soma[(size_t) (y * lado + x)] / total;
                px.setPixelColour (x, y, cor.withAlpha (juce::jlimit (0.0f, 1.0f, 1.35f - 2.2f * ruido) * 0.8f));
            }
        return img;
    }
}

// Um botão de amp a sério: o aro serrilhado, a sombra por baixo, o corpo com o brilho em cima à
// esquerda e o ponteiro (de −135° a 135°). estilo 1: cromado; 2: preto com ponteiro dourado.
// Um interruptor de alavanca (v0.56, para escolher os outros canais na placa): a porca sextavada e a
// alavanca cromada, em baixo (desligado) ou em cima (a carregar).
void desenhaInterruptorCara (juce::Graphics& g, juce::Rectangle<float> d, bool cima, int estilo)
{
    const bool preto = estilo == 2;
    const float s = d.getWidth() / 52.0f;
    const auto c = d.getCentre();
    // A anilha e a porca (seis lados).
    const float rA = 15.0f * s, rP = 11.0f * s;
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (juce::Rectangle<float> (2.0f * rA, 2.0f * rA).withCentre (c.translated (0.0f, 2.0f * s)));
    {
        juce::ColourGradient an (juce::Colour (preto ? 0xff4a4a4a : 0xffe6e6e6), c.translated (-rA, -rA), juce::Colour (preto ? 0xff0e0e0e : 0xff5e5e5e), c.translated (rA, rA), false);
        g.setGradientFill (an);
        g.fillEllipse (juce::Rectangle<float> (2.0f * rA, 2.0f * rA).withCentre (c));
    }
    juce::Path porca;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::MathConstants<float>::pi / 3.0f * (float) i + juce::MathConstants<float>::pi / 6.0f;
        const juce::Point<float> q (c.x + std::cos (a) * rP, c.y + std::sin (a) * rP);
        if (i == 0) porca.startNewSubPath (q); else porca.lineTo (q);
    }
    porca.closeSubPath();
    {
        juce::ColourGradient pg (juce::Colour (preto ? 0xff6a6a6a : 0xffffffff), c.translated (-rP, -rP), juce::Colour (preto ? 0xff151515 : 0xff7a7a7a), c.translated (rP, rP), false);
        pg.addColour (0.5, juce::Colour (preto ? 0xff2e2e2e : 0xffbdbdbd));
        g.setGradientFill (pg);
        g.fillPath (porca);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (porca, juce::PathStrokeType (juce::jmax (0.8f, 1.0f * s)));
    }
    // A alavanca: mais estreita na ponta, com a bola no fim.
    const float dir = cima ? -1.0f : 1.0f;
    const float comp = 22.0f * s, l0 = 4.2f * s, l1 = 2.8f * s, rb = 4.6f * s;
    const juce::Point<float> ponta (c.x, c.y + dir * comp);
    juce::Path alav;
    alav.startNewSubPath (c.x - l0, c.y);
    alav.lineTo (c.x + l0, c.y);
    alav.lineTo (ponta.x + l1, ponta.y);
    alav.lineTo (ponta.x - l1, ponta.y);
    alav.closeSubPath();
    alav.addEllipse (juce::Rectangle<float> (2.0f * rb, 2.0f * rb).withCentre (ponta));
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillPath (alav, juce::AffineTransform::translation (1.5f * s, 2.5f * s));
    juce::ColourGradient cr (juce::Colour (0xff7d7d7d), c.x - l0 - rb, 0.0f, juce::Colour (0xff6a6a6a), c.x + l0 + rb, 0.0f, false);
    cr.addColour (0.30, juce::Colour (0xfff7f7f7));
    cr.addColour (0.55, juce::Colour (0xffb8b8b8));
    g.setGradientFill (cr);
    g.fillPath (alav);
    // O brilho na bola.
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.fillEllipse (juce::Rectangle<float> (2.4f * s, 2.4f * s).withCentre (ponta.translated (-1.5f * s, -1.5f * s)));
    // O centro da porca por cima da base da alavanca.
    g.setColour (juce::Colour (0xff2a2a2a));
    g.fillEllipse (juce::Rectangle<float> (5.0f * s, 5.0f * s).withCentre (c));
}

// A moldura «Metal 3» (v0.71): degradê de metal à volta, com uma sombra por dentro.
void desenhaMolduraMetal (juce::Graphics& g, juce::Rectangle<float> r, float grossura, float canto)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff34373c), 0.0f, r.getY(), juce::Colour (0xff202226), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, canto);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141517), 0.0f, r.getY() + grossura, juce::Colour (0xff2a2c30), 0.0f, r.getBottom(), false));
    g.drawRoundedRectangle (r.reduced (grossura * 0.5f), canto * 0.8f, juce::jmax (1.0f, grossura * 0.3f));
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (r.reduced (0.5f), canto, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (r.reduced (grossura - 0.5f), juce::jmax (1.0f, canto - grossura * 0.6f), 1.0f);
}

// (v0.84) As cores fixas da cara do amp e da fila dos patches foram escolhidas para o Carvão. Num esquema
// mais claro (Alumínio) sobem na mesma medida que o fundo do esquema, para não ficarem como buracos
// escuros; no Carvão e no OLED ficam como estão.
juce::Colour noTom (juce::Colour fixa)
{
    const juce::Colour carvao (0xff08090a);
    const float f = 0.85f;
    auto sobe = [f] (juce::uint8 c, juce::uint8 de, juce::uint8 para)
    {
        const int d = juce::jmax (0, (int) para - (int) de);
        return (juce::uint8) juce::jlimit (0, 255, (int) c + juce::roundToInt ((float) d * f));
    };
    return juce::Colour (sobe (fixa.getRed(), carvao.getRed(), bg.getRed()),
                         sobe (fixa.getGreen(), carvao.getGreen(), bg.getGreen()),
                         sobe (fixa.getBlue(), carvao.getBlue(), bg.getBlue()), fixa.getAlpha());
}

// Maqueta (C1): a cor de cada canal (Clean azul, Crunch âmbar, Lead vermelho).
juce::Colour corCaraC1 (int canal)
{
    static const juce::uint32 cores[3] { 0xff5cc8ff, 0xffffb020, 0xffff4d4d };
    return juce::Colour (cores[juce::jlimit (0, 2, canal)]);
}

void desenhaBotaoCara (juce::Graphics& g, juce::Rectangle<float> d, float valor, int estilo, bool apagado)
{
    if (estilo >= 3)
    {
        // Maqueta (C1): o anel de LED na cor do canal, a tampa escura e o ponteiro da mesma cor.
        // (v0.85, pedido do utilizador) Sempre o azul do destaque: só o separador do canal muda de cor.
        const auto cor = colours::ac.withMultipliedAlpha (apagado ? 0.45f : 1.0f);
        const float S = d.getWidth();
        const auto c = d.getCentre();
        const float ra = S * 0.44f, la = juce::jmax (1.5f, S * 0.05f);
        const float a0 = juce::degreesToRadians (-135.0f), a1 = juce::degreesToRadians (-135.0f + 270.0f * juce::jlimit (0.0f, 1.0f, valor));
        juce::Path trilho, arcoP;
        trilho.addCentredArc (c.x, c.y, ra, ra, 0.0f, a0, juce::degreesToRadians (135.0f), true);
        arcoP.addCentredArc (c.x, c.y, ra, ra, 0.0f, a0, a1, true);
        const juce::PathStrokeType tr (la, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colour (0xff2b3038));
        g.strokePath (trilho, tr);
        g.setColour (cor);
        g.strokePath (arcoP, tr);
        const auto tampa = d.reduced (S * 0.17f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (tampa.translated (0.0f, S * 0.05f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d424b), tampa.getX() + tampa.getWidth() * 0.4f, tampa.getY() + tampa.getHeight() * 0.3f,
                                                 juce::Colour (0xff14161a), tampa.getX() + tampa.getWidth() * 0.4f + tampa.getWidth() * 0.72f, tampa.getY() + tampa.getHeight() * 0.3f, true));
        g.fillEllipse (tampa);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawEllipse (tampa.reduced (0.5f), 1.0f);
        const float rt = tampa.getWidth() * 0.5f;
        juce::Path p;
        p.addRoundedRectangle (-S * 0.021f, -rt * 0.85f, S * 0.042f, rt * 0.68f, S * 0.02f);
        g.setColour (cor);
        g.fillPath (p, juce::AffineTransform::rotation (a1).translated (c.x, c.y));
        return;
    }
    const bool preto = estilo == 2;
    const float s = d.getWidth() / 52.0f;
    const auto c = d.getCentre();
    // A sombra.
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.fillEllipse (d.translated (0.0f, 3.0f * s).expanded ((float) i * 1.4f * s));
    }
    // O aro serrilhado: 90 dentes de 4°, dois tons.
    const juce::Colour dente[2] { juce::Colour (preto ? 0xff1a1a1a : 0xff6d6d6d), juce::Colour (preto ? 0xff3b3b3b : 0xffc9c9c9) };
    g.setColour (dente[0]);
    g.fillEllipse (d);
    g.setColour (dente[1]);
    {
        juce::Path dentes;
        const float r = d.getWidth() * 0.5f;
        for (int i = 0; i < 90; i += 2)
        {
            const float a0 = juce::degreesToRadians ((float) i * 4.0f), a1 = juce::degreesToRadians ((float) i * 4.0f + 4.0f);
            dentes.addPieSegment (d, a0, a1, 0.0f);
        }
        juce::ignoreUnused (r);
        g.fillPath (dentes);
    }
    // O corpo.
    const auto corpo = d.reduced (4.0f * s);
    {
        const juce::Point<float> luz (corpo.getX() + corpo.getWidth() * (preto ? 0.38f : 0.36f), corpo.getY() + corpo.getHeight() * (preto ? 0.30f : 0.28f));
        juce::ColourGradient gr (juce::Colour (preto ? 0xff5a5a5a : 0xffffffff), luz, juce::Colour (preto ? 0xff0d0d0d : 0xff2b2b2b),
                                 luz.translated (corpo.getWidth() * 0.82f, 0.0f), true);
        if (preto)
            gr.addColour (0.35, juce::Colour (0xff2a2a2a));
        else
        {
            gr.addColour (0.14, juce::Colour (0xffe4e4e4));
            gr.addColour (0.40, juce::Colour (0xffa9a9a9));
            gr.addColour (0.68, juce::Colour (0xff5c5c5c));
        }
        g.setGradientFill (gr);
        g.fillEllipse (corpo);
    }
    // O ponteiro.
    const float a = juce::degreesToRadians (-135.0f + 270.0f * juce::jlimit (0.0f, 1.0f, valor));
    const float comprido = d.getWidth() * 0.5f - 7.0f * s;
    g.setColour (juce::Colour (preto ? 0xffe8c36a : 0xff1d1d1d));
    g.drawLine (c.x, c.y, c.x + std::sin (a) * comprido, c.y - std::cos (a) * comprido, juce::jmax (1.5f, 3.0f * s));
    if (apagado)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (d);
    }
}

AmpCombo::AmpCombo (BactoneProcessor& proc)
{
    longPress = false;
    auto knob = [&] (const char* id, const char* nome)
    {
        auto k = std::make_unique<AmpKnob> (*dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (id)), juce::String (nome));
        k->doAmp = true;
        return k;
    };
    gateKnob = knob ("gate_thresh", "GATE");
    knobs[0] = knob ("gain", "DRIVE");
    knobs[1] = knob ("bass", "BASS");
    knobs[2] = knob ("mid", "MID");
    knobs[3] = knob ("treble", "TREBLE");
    knobs[4] = knob ("master", "MASTER");
    addAndMakeVisible (*gateKnob);
    for (auto& k : knobs)
        addAndMakeVisible (*k);
    addAndMakeVisible (modelChip);
}

float AmpCombo::escala() const
{
    return juce::jmax (0.35f, juce::jmin ((float) getWidth() / 900.0f, (float) getHeight() / 320.0f));
}

void AmpCombo::set (int activeChannel)
{
    activeChannel = juce::jlimit (0, 2, activeChannel);
    if (activeChannel != active)
    {
        active = activeChannel;
        if (cara >= 0)
            arrumaCara();
        else if (longe)
            arrumaLonge();   // os canais que não tocam mudam de lugar
        repaint();
    }
}

int AmpCombo::channelAt (juce::Point<float> p) const
{
    for (int c = 0; c < 3; ++c)
        if (canais[(size_t) c].expanded (0.0f, cara >= 0 ? 2.0f : 6.0f).contains (p))
            return c;
    // Maqueta: na cara, um toque no seletor passa ao canal seguinte.
    if (cara >= 0 && joia.contains (p))
        return (active + 1) % 3;
    return -1;
}

void AmpCombo::setLonge (bool l)
{
    if (l == longe && modelChip.longe == l)
        return;
    longe = l;
    modelChip.longe = l;
    // (v0.88) Com a cara do Grafite os botões têm sempre o nome e o valor por baixo.
    gateKnob->longe = l && cara < 0;
    for (auto& k : knobs)
        k->longe = l && cara < 0;
    resized();
    repaint();
    modelChip.repaint();
}

namespace
{
    // «Ao longe»: a escala da proposta (o cartão do amp com 1332 x 320 na janela de 1600 x 940).
    float escalaLonge (juce::Rectangle<int> b) { return juce::jmax (0.35f, juce::jmin ((float) b.getWidth() / 1332.0f, (float) b.getHeight() / 320.0f)); }
}

juce::Font AmpCombo::letraDosCanais() const
{
    return letra (juce::jmax (11.0f, 14.0f * escalaLonge (getLocalBounds())), 700).withExtraKerningFactor (0.05f);
}

juce::Rectangle<float> AmpCombo::ajustarLonge() const
{
    // «AJUSTAR ›» no canto de cima, à direita (por cima dos botões).
    const float k = escalaLonge (getLocalBounds());
    const auto f = letraDosCanais();
    const float w = juce::GlyphArrangement::getStringWidth (f, T ("AJUSTAR ›")) + 26.0f * juce::jmax (0.6f, k);
    const float h = juce::jmax (26.0f, 32.0f * k);
    return { (float) getWidth() - w - 16.0f * k, 14.0f * k, w, h };
}

float AmpCombo::letraDoCanal() const
{
    if (cara >= 0)
        return modelChip.letraCaraNome();
    // O nome do canal: até 100 px na proposta; encolhe até caber na zona da esquerda.
    static const char* const nomes[] { "CLEAN", "CRUNCH", "LEAD" };
    // (a altura da letra conta com o espaço por cima e por baixo das maiúsculas: 1,4 vezes a zona)
    const auto area = canais[(size_t) active];
    float h = area.getHeight() * 1.4f;
    while (h > 14.0f && juce::GlyphArrangement::getStringWidth (longe::titulo (h), nomes[active]) > area.getWidth())
        h *= 0.96f;
    return h;
}

void AmpCombo::arrumaLonge()
{
    const auto b = getLocalBounds().toFloat();
    const float k = escalaLonge (getLocalBounds());
    const float kx = b.getWidth() / 1332.0f;
    esquerda = juce::roundToInt (juce::jmax (200.0f, 360.0f * kx)) + 0.5f;
    // A zona da esquerda, de cima para baixo: os dois canais que não tocam, o nome do que toca e
    // o modelo; ao centro na altura.
    const float hChip = juce::jmax (28.0f, 36.0f * k), hNome = 100.0f * k, hModelo = juce::jmax (48.0f, 64.0f * k);
    const float total = hChip + 10.0f * k + hNome + 6.0f * k + hModelo;
    float y = juce::jmax (12.0f * k, (b.getHeight() - total) * 0.5f);
    const auto f = letraDosCanais();
    float x = 22.0f * k;
    static const char* const nomes[] { "CLEAN", "CRUNCH", "LEAD" };
    for (int c = 0; c < 3; ++c)
        if (c != active)
        {
            const float w = juce::GlyphArrangement::getStringWidth (f, nomes[c]) + 30.0f * juce::jmax (0.6f, k);
            canais[(size_t) c] = { x, y, w, hChip };
            x += w + 10.0f * k;
        }
    y += hChip + 10.0f * k;
    canais[(size_t) active] = { 22.0f * k, y, esquerda - 44.0f * k, hNome };
    y += hNome + 6.0f * k;
    visor = { 6.0f * k, y, esquerda - 12.0f * k, hModelo };
    modelChip.setBounds (visor.toNearestInt());
    // Os seis botões ao meio, por igual, por baixo do AJUSTAR.
    const auto aj = ajustarLonge();
    ajustar = {};   // v0.81 (pedido do utilizador): o amp já não tem o «AJUSTAR ›» (fica o lugar, para os botões)
    const float x0 = esquerda + 18.0f * k, x1 = b.getWidth() - 18.0f * k;
    const float topo = aj.getBottom() + 2.0f * k, fundoBotoes = b.getHeight() - 10.0f * k;
    const float passo = (x1 - x0) / 6.0f;
    std::array<AmpKnob*, 6> todos { gateKnob.get(), knobs[0].get(), knobs[1].get(), knobs[2].get(), knobs[3].get(), knobs[4].get() };
    for (int i = 0; i < 6; ++i)
    {
        auto* kn = todos[(size_t) i];
        kn->diametroMax = 112.0f * k;
        kn->letraNome = juce::jmax (11.0f, 17.0f * k);
        kn->letraValor = juce::jmax (14.0f, 30.0f * k);
        kn->setBounds (juce::Rectangle<float> (x0 + passo * (float) i, topo, passo, fundoBotoes - topo).toNearestInt());
    }
}

void AmpCombo::pintaLonge (juce::Graphics& g)
{
    const float k = escalaLonge (getLocalBounds());
    const auto r = getLocalBounds().toFloat();
    // A faixa: cantos redondos só à esquerda (a coluna continua-a à direita).
    {
        juce::Path faixa;
        faixa.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 12.0f, 12.0f, true, false, true, false);
        g.setColour (longe::fundo());
        g.fillPath (faixa);
        g.saveState();
        g.reduceClipRegion (getLocalBounds());
        g.setColour (longe::linha());
        g.drawRoundedRectangle (r.withWidth (r.getWidth() + 30.0f).reduced (0.5f), 12.0f, 1.0f);
        g.restoreState();
    }
    // O separador da zona da esquerda.
    g.setColour (longe::linha());
    g.fillRect (juce::Rectangle<float> (esquerda, 22.0f * k, 1.0f, r.getHeight() - 44.0f * k));
    ajustar = {};   // (v0.81: sem «AJUSTAR ›»)
    static const char* const nomes[] { "CLEAN", "CRUNCH", "LEAD" };
    for (int c = 0; c < 3; ++c)
        if (c != active)
            longe::botao (g, canais[(size_t) c], nomes[c], letraDosCanais(), downOn == c);
    // O canal que toca, enorme, na cor de destaque.
    const auto area = canais[(size_t) active];
    g.setColour (longe::acento());
    const float h = letraDoCanal();
    g.setFont (longe::titulo (h));
    g.drawText (nomes[active], area.withSizeKeepingCentre (area.getWidth(), juce::jmax (area.getHeight(), h)), juce::Justification::centredLeft, false);
}

juce::StringArray AmpCombo::cortados() const
{
    juce::StringArray falta;
    if (cara >= 0)
    {
        // A cara: tudo dentro da placa, os nomes e os valores dos botões a caber, o nome do canal
        // legível no visor.
        static const char* const nomesC[] { "CLEAN", "CRUNCH", "LEAD" };
        if (! getLocalBounds().toFloat().contains (placa))
            falta.add ("placa fora do cartão");
        if (! placa.contains (visor))
            falta.add ("visor fora da placa");
        // (v0.88) Os três canais são uma lista à esquerda da caixa do modelo.
        const auto f = letra (juce::jmax (11.0f, 14.0f * escalaC1), 600);
        for (int c = 0; c < 3; ++c)
        {
            if (! placa.contains (canais[(size_t) c]) || canais[(size_t) c].getRight() > visor.getX())
                falta.add (juce::String ("canal fora do sítio ") + nomesC[c]);
            if (juce::GlyphArrangement::getStringWidth (f, nomesC[c]) > canais[(size_t) c].getWidth() - 28.0f * escalaC1)
                falta.add (juce::String ("canal cortado ") + nomesC[c]);
        }
        if (visor.getWidth() < 160.0f)
            falta.add ("caixa do modelo estreita (" + juce::String (visor.getWidth(), 0) + " px)");
        if (! ajustar.isEmpty() && ! placa.contains (ajustar))
            falta.add ("AJUSTAR fora do sítio");
        std::array<const AmpKnob*, 6> todosC { gateKnob.get(), knobs[0].get(), knobs[1].get(), knobs[2].get(), knobs[3].get(), knobs[4].get() };
        for (auto* kn : todosC)
        {
            if (! placa.contains (kn->getBounds().toFloat()) || (float) kn->getX() < visor.getRight() || kn->getBounds().toFloat().intersects (ajustar))
                falta.add ("botão fora do sítio " + kn->getName());
            if (! kn->nomeCabe())
                falta.add ("nome do botão cortado " + kn->getName());
            auto& par = kn->getParam();
            for (const float v : { 0.0f, 0.5f, 1.0f })
                if (juce::GlyphArrangement::getStringWidth (letra (kn->letraValor, 700), lingua::tenta (par.getText (v, 64))) > (float) kn->getWidth() - 2.0f)
                    falta.add ("valor cortado " + kn->getName() + " " + par.getText (v, 64));
        }
        return falta;
    }
    if (! longe)
        return falta;
    static const char* const nomes[] { "CLEAN", "CRUNCH", "LEAD" };
    const auto b = getLocalBounds().toFloat();
    const auto f = letraDosCanais();
    for (int c = 0; c < 3; ++c)
    {
        const auto p = canais[(size_t) c];
        if (! b.contains (p) || (c != active && p.getRight() > esquerda - 4.0f))
            falta.add (juce::String ("canal fora do sítio ") + nomes[c]);
        if (c != active && juce::GlyphArrangement::getStringWidth (f, nomes[c]) > p.getWidth() - 8.0f)
            falta.add (juce::String ("canal cortado ") + nomes[c]);
        if (c != active && p.getHeight() < 26.0f)
            falta.add (juce::String ("canal pequeno ") + nomes[c]);
    }
    if (juce::GlyphArrangement::getStringWidth (longe::titulo (letraDoCanal()), nomes[active]) > canais[(size_t) active].getWidth() + 0.5f)
        falta.add ("nome do canal cortado");
    if (letraDoCanal() < 30.0f)
        falta.add ("nome do canal pequeno (" + juce::String (letraDoCanal(), 1) + " px)");
    if (! getLocalBounds().contains (modelChip.getBounds()) || (float) modelChip.getRight() > esquerda)
        falta.add ("modelo fora do sítio");
    std::array<const AmpKnob*, 6> todos { gateKnob.get(), knobs[0].get(), knobs[1].get(), knobs[2].get(), knobs[3].get(), knobs[4].get() };
    for (auto* kn : todos)
    {
        if (! getLocalBounds().contains (kn->getBounds()) || (float) kn->getX() < esquerda)
            falta.add ("botão fora do sítio " + kn->getName());
        if (! kn->nomeCabe())
            falta.add ("nome do botão cortado " + kn->getName());
        // O valor mais comprido que este botão pode mostrar (no mínimo, ao meio e no máximo).
        auto& par = kn->getParam();
        for (const float v : { 0.0f, 0.5f, 1.0f })
            if (juce::GlyphArrangement::getStringWidth (letra (kn->letraValor, 700), lingua::tenta (par.getText (v, 64))) > (float) kn->getWidth() - 4.0f)
                falta.add ("valor cortado " + kn->getName() + " " + par.getText (v, 64));
    }
    return falta;
}

void AmpCombo::resized()
{
    if (cara >= 0)
    {
        arrumaCara();
        return;
    }
    if (longe)
    {
        arrumaLonge();
        return;
    }
    // As medidas da especificação (900 x 320), na proporção do cartão.
    const float k = escala();
    const float kx = (float) getWidth() / 900.0f;
    const auto r = getLocalBounds().toFloat();
    // Os canais: pílulas ao centro, em cima (32 px de altura, 18 de margem, 10 entre elas).
    const auto f = letra (13.0f * k, 700);
    float total = 0.0f;
    std::array<float, 3> w {};
    static const char* const nomes[] { "CLEAN", "CRUNCH", "LEAD" };
    for (int c = 0; c < 3; ++c)
    {
        w[(size_t) c] = 18.0f * k * 2.0f + 16.0f * k + juce::GlyphArrangement::getStringWidth (f, nomes[c]);
        total += w[(size_t) c];
    }
    total += 20.0f * k;
    float x = r.getCentreX() - total * 0.5f;
    const float hCanal = juce::jmax (26.0f, 32.0f * k);
    for (int c = 0; c < 3; ++c)
    {
        canais[(size_t) c] = { x, 14.0f * k, w[(size_t) c], hCanal };
        x += w[(size_t) c] + 10.0f * k;
    }
    visor = { 140.0f * kx, 14.0f * k + hCanal + 12.0f * k, r.getWidth() - 280.0f * kx, 70.0f * k };
    modelChip.setBounds (visor.toNearestInt());
    // Os seis botões, espaçados por igual, de 28 px a 28 px das bordas.
    const float topo = visor.getBottom() + 20.0f * k;
    const float largura = juce::jmin (120.0f * kx, (r.getWidth() - 56.0f * kx) / 6.0f);
    const float passo = (r.getWidth() - 56.0f * kx - largura) / 5.0f;
    std::array<AmpKnob*, 6> todos { gateKnob.get(), knobs[0].get(), knobs[1].get(), knobs[2].get(), knobs[3].get(), knobs[4].get() };
    for (int i = 0; i < 6; ++i)
    {
        auto* kn = todos[(size_t) i];
        kn->diametroMax = 80.0f * k;
        kn->letraNome = 15.0f * k;
        kn->letraValor = 11.0f * k;
        kn->setBounds (juce::Rectangle<float> (28.0f * kx + passo * (float) i, topo, largura, r.getBottom() - topo - 8.0f * k).toNearestInt());
    }
}

void AmpCombo::paint (juce::Graphics& g)
{
    if (cara >= 0)
    {
        pintaCara (g);
        return;
    }
    if (longe)
    {
        pintaLonge (g);
        return;
    }
    const float k = escala();
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r, 12.0f);
    ajustar = {};   // (v0.81: sem «AJUSTAR ›»)
    g.setColour (mut);
    g.setFont (lbl (11.0f * k));
    g.drawText (N ("AMP"), r.withTrimmedRight (16.0f * k).withTrimmedTop (16.0f * k).withHeight (14.0f * k), juce::Justification::topRight, false);
    static const char* const nomes[] { "CLEAN", "CRUNCH", "LEAD" };
    for (int c = 0; c < 3; ++c)
    {
        const auto p = canais[(size_t) c];
        const bool escolhido = c == active;
        const float raio = p.getHeight() * 0.5f;
        g.setColour (escolhido ? acf : sup);
        g.fillRoundedRectangle (p, raio);
        g.setColour (escolhido ? ac : borda2);
        g.drawRoundedRectangle (p.reduced (escolhido ? 1.0f : 0.5f), raio, escolhido ? 2.0f : 1.0f);
        const float dot = 8.0f * k;
        g.setColour (escolhido ? ac2 : juce::Colour (ambienteClaro() ? 0xff332e25 : 0xff3a404a));
        g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre ({ p.getX() + 18.0f * k + dot * 0.5f, p.getCentreY() }));
        g.setColour (escolhido ? ac3 : tx);
        g.setFont (letra (13.0f * k, 700));
        g.drawText (nomes[c], p.withTrimmedLeft (18.0f * k + dot + 8.0f * k), juce::Justification::centredLeft, false);
    }
}

void AmpCombo::setCara (int tema, const juce::String& sub)
{
    tema = juce::jlimit (-1, 2, tema);
    if (tema == cara && sub == caraSub)
        return;
    static const char* const nomes[] { "CLEAN", "CRUNCH", "LEAD" };
    cara = tema;
    caraSub = sub;
    const bool com = cara >= 0;
    const auto& tc = temaCara (juce::jmax (0, cara));
    modelChip.caraCor = com ? colours::ac : juce::Colour (0x00000000);   // (v0.85) sempre azul   // maqueta (C1)
    modelChip.caraNome = com ? juce::String (nomes[cara]) : juce::String();
    modelChip.caraSub = sub;
    std::array<AmpKnob*, 6> todos { gateKnob.get(), knobs[0].get(), knobs[1].get(), knobs[2].get(), knobs[3].get(), knobs[4].get() };
    for (auto* kn : todos)
    {
        // (v0.88, o Grafite) Os botões do estilo escolhido (o de aparelho ou o anel com número), encostados
        // ao fundo; o Drive e o Master são os principais.
        kn->cara = 0;
        kn->longe = longe && ! com;
        kn->aoFundo = com;
        kn->principal = com && (kn == knobs[0].get() || kn == knobs[4].get());
        juce::ignoreUnused (tc);
        kn->repaint();
    }
    fundoCaraDe = -1;
    resized();
    if (! com)
    {
        // Volta o aspeto de antes (os botões e o visor voltam a ter as medidas dele).
        if (longe)
            arrumaLonge();
    }
    modelChip.repaint();
    repaint();
}

float AmpCombo::escalaCara() const
{
    // A escala do mockup (a cabeça com 1358 x 278).
    return juce::jmax (0.35f, juce::jmin ((float) getWidth() / 1358.0f, (float) getHeight() / 278.0f));
}

void AmpCombo::arrumaCara()
{
    // (v0.88, o Grafite; maquete final do estudo do aspeto) À esquerda a lista dos três canais, ao meio a
    // caixa do modelo e à direita os seis botões (o Drive e o Master maiores, o Gate mais pequeno),
    // encostados ao fundo uns pelos outros. 's': 1 no cartão de 156 px de altura da maquete; num cartão
    // estreito encolhe para caber tudo.
    const auto b = getLocalBounds().toFloat();
    placa = b;
    const float s = juce::jlimit (0.5f, 1.7f, juce::jmin (b.getHeight() / 156.0f, b.getWidth() / 1000.0f));
    escalaC1 = s;
    joia = {};      // (o seletor rotativo dos canais saiu: os canais são a lista)
    ajustar = {};   // o AJUSTAR deixa de existir
    const float margem = 26.0f * s, cy = b.getCentreY();
    // Os canais: três linhas de 34 px, 4 entre elas, 118 de largura.
    {
        const float h = juce::jmax (26.0f, 34.0f * s), entre = 4.0f * s, total = 3.0f * h + 2.0f * entre;
        for (int c = 0; c < 3; ++c)
            canais[(size_t) c] = { b.getX() + margem, cy - total * 0.5f + (float) c * (h + entre), 118.0f * s, h };
    }
    // Os botões, da direita para a esquerda: 16 px entre eles (metade de cada lado do lugar).
    std::array<AmpKnob*, 6> todos { gateKnob.get(), knobs[0].get(), knobs[1].get(), knobs[2].get(), knobs[3].get(), knobs[4].get() };
    static const float diametros[6] { 50.0f, 74.0f, 60.0f, 60.0f, 60.0f, 74.0f };
    const float entre = 16.0f * s;
    float alto = 0.0f;
    for (int i = 0; i < 6; ++i)
    {
        auto* kn = todos[(size_t) i];
        kn->diametroMax = juce::jmax (44.0f, diametros[i] * s);   // nunca abaixo dos 44 px de toque
        kn->letraNome = juce::jmax (10.5f, 13.5f * s);
        kn->letraValor = juce::jmax (10.0f, (kn->principal ? 13.5f : 12.5f) * s);
        alto = juce::jmax (alto, kn->diametroMax + juce::jmax (4.0f, kn->diametroMax * 0.09f) + kn->letraNome * 1.25f + kn->letraValor * 1.3f);
    }
    alto = juce::jmin (alto + 4.0f, b.getHeight() - 8.0f);
    const float fundoBotoes = juce::jmin (b.getBottom() - 4.0f, cy + alto * 0.5f);
    float x = b.getRight() - margem + entre * 0.5f;
    for (int i = 5; i >= 0; --i)
    {
        auto* kn = todos[(size_t) i];
        const float w = kn->diametroMax + entre;
        x -= w;
        kn->setBounds (juce::Rectangle<float> (x, fundoBotoes - alto, w, alto).toNearestInt());
    }
    // A caixa do modelo: entre os canais e os botões, com 112 px de altura.
    const float x0 = canais[0].getRight() + margem, x1 = x + entre * 0.5f - margem;
    const float hVisor = juce::jmin (112.0f * s, b.getHeight() - 16.0f);
    visor = { x0, cy - hVisor * 0.5f, juce::jmax (60.0f, x1 - x0), hVisor };
    modelChip.setBounds (visor.toNearestInt());
}

void AmpCombo::pintaCara (juce::Graphics& g)
{
    // (v0.88, o Grafite) O cartão liso; à esquerda os três canais numa lista: o que toca um tom acima da
    // superfície, com o ponto na cor de destaque.
    const auto r = getLocalBounds().toFloat();
    const float s = escalaC1;
    desenhaCartao (g, r, 8.0f);
    static const char* const nomes[] { "Clean", "Crunch", "Lead" };
    if (colours::pedais == ambiente::Cores::blocos)
    {
        // v0.90 (o Live mode D5): o canal que toca cheio na cor dele, em maiúsculas grandes; os outros só o nome.
        static const juce::Colour cores[] { juce::Colour (0xff58b4ff), juce::Colour (0xffff8a3d), juce::Colour (0xffff5252) };
        for (int c = 0; c < 3; ++c)
        {
            const auto p = canais[(size_t) c];
            const bool on = c == active;
            if (on)
            {
                g.setColour (cores[c]);
                g.fillRoundedRectangle (p, 4.0f * s);
            }
            else if (pressed && downOn == c)
            {
                g.setColour (up2);
                g.fillRoundedRectangle (p, 4.0f * s);
            }
            g.setColour (on ? juce::Colours::black : tx);
            g.setFont (letra (juce::jmax (12.0f, (on ? 22.0f : 16.0f) * s), 700));
            g.drawText (upper (nomes[c]), p.withTrimmedLeft (12.0f * s), juce::Justification::centredLeft, false);
        }
        return;
    }
    for (int c = 0; c < 3; ++c)
    {
        const auto p = canais[(size_t) c];
        const bool on = c == active;
        const float raio = 5.0f * s;
        if (on)
        {
            g.setColour (up2);
            g.fillRoundedRectangle (p, raio);
            g.setColour (borda2.brighter (0.12f));
            g.drawRoundedRectangle (p.reduced (0.5f), raio, 1.0f);
        }
        else if (pressed && downOn == c)
        {
            g.setColour (up);
            g.fillRoundedRectangle (p, raio);
        }
        const float dot = juce::jmax (5.0f, 7.0f * s);
        g.setColour (on ? ac : borda);
        g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre ({ p.getX() + 12.0f * s + dot * 0.5f, p.getCentreY() }));
        g.setColour (on ? tx2 : mut);
        g.setFont (letra (juce::jmax (11.0f, 14.0f * s), 600));
        g.drawText (nomes[c], p.withTrimmedLeft (12.0f * s + dot + 9.0f * s), juce::Justification::centredLeft, false);
    }
}

void AmpCombo::mouseDown (const juce::MouseEvent& e)
{
    downOn = channelAt (e.position);
    onAdjustLabel = ! locked && ajustar.contains (e.position);
    pressed = true;
    rightClick = e.mods.isPopupMenu() && ! e.source.isTouch();
    if (rightClick && ! locked && onRightClick != nullptr)
        onRightClick (this);
    repaint();
}

void AmpCombo::mouseUp (const juce::MouseEvent& e)
{
    if (! rightClick)
    {
        if (onAdjustLabel && ajustar.contains (e.position) && onAdjust != nullptr)
            onAdjust();
        else if (downOn >= 0 && channelAt (e.position) == downOn && onChannel != nullptr)
            onChannel (downOn);
    }
    downOn = -1;
    pressed = rightClick = onAdjustLabel = false;
    repaint();
}

// --- O cartão da coluna ---

// A coluna desenhada (v0.37; função à parte desde a v0.53, para o cartão e o painel da coluna).
void desenhaColunaFisica (juce::Graphics& g, juce::Rectangle<float> quadro, const coluna::Altifalantes& altifalantes, bool temIr, bool soa)
{
    // A coluna: a grelha em diagonal (riscas de 2 px), contorno escuro, e os altifalantes da IR (1, 2
    // ou 4, pelo nome da IR; v0.37) nas cores físicas, as mesmas em todos os ambientes. A caixa tem a
    // forma da coluna (a 2x12 é mais larga do que alta). Mais escura quando não soa; sem IR, vazia.
    const float s = quadro.getWidth() / 240.0f;
    const int nCones = coluna::desenhados (altifalantes);
    const auto d = nCones == 2 ? quadro.withSizeKeepingCentre (quadro.getWidth(), quadro.getHeight() * 0.62f)
                 : nCones == 1 ? quadro.withSizeKeepingCentre (quadro.getWidth() * 0.80f, quadro.getHeight() * 0.86f)
                               : quadro;
    {
        g.saveState();
        juce::Path caixa;
        caixa.addRoundedRectangle (d, 16.0f * s);
        g.reduceClipRegion (caixa);
        g.setColour (juce::Colour (0xff1b1e23));
        g.fillRect (d);
        g.setColour (juce::Colour (0xff262a31));
        const float passo = 4.0f * juce::MathConstants<float>::sqrt2 * 0.5f;
        for (float t = -d.getHeight(); t < d.getWidth(); t += passo * 1.414f)
        {
            juce::Path risca;
            risca.startNewSubPath (d.getX() + t, d.getBottom());
            risca.lineTo (d.getX() + t + d.getHeight(), d.getY());
            g.strokePath (risca, juce::PathStrokeType (1.4f));
        }
        g.restoreState();
        g.setColour (juce::Colour (0xff0b0c0e));
        g.drawRoundedRectangle (d.reduced (1.0f), 16.0f * s, 2.0f * juce::jmax (0.6f, s));
    }
    // O tamanho do cone: 92 px na 4x12 (no desenho de 240), maior com menos; os de 10" um pouco
    // mais pequenos, os de 15" maiores.
    const float tamanho = altifalantes.polegadas <= 8 ? 0.78f : altifalantes.polegadas == 10 ? 0.88f : altifalantes.polegadas >= 15 ? 1.08f : 1.0f;
    const float cone = (nCones == 1 ? 150.0f : nCones == 2 ? 104.0f : 92.0f) * s * (nCones == 4 ? juce::jmin (1.0f, tamanho) : tamanho);
    const auto dentro = d.reduced (14.0f * s);
    for (int i = 0; i < nCones; ++i)
    {
        float cx = dentro.getCentreX(), cy = dentro.getCentreY();
        if (nCones == 2)
            cx = dentro.getX() + dentro.getWidth() * (i == 0 ? 0.27f : 0.73f);
        else if (nCones == 4)
        {
            cx = dentro.getX() + dentro.getWidth() * (i % 2 == 0 ? 0.25f : 0.75f) + (i % 2 == 0 ? 2.0f : -2.0f) * s;
            cy = dentro.getY() + dentro.getHeight() * (i < 2 ? 0.25f : 0.75f) + (i < 2 ? 2.0f : -2.0f) * s;
        }
        const auto a = juce::Rectangle<float> (cone, cone).withCentre ({ cx, cy });
        if (! temIr)
        {
            // Sem IR: só o lugar do altifalante, apagado (o recorte e um aro fino).
            g.setColour (juce::Colour (0xff15171b));
            g.fillEllipse (a.reduced (cone * 0.03f));
            g.setColour (juce::Colour (0xff2f333a));
            g.drawEllipse (a.reduced (cone * 0.03f), juce::jmax (1.0f, 1.5f * s));
            continue;
        }
        // De fora para dentro, como o gradiente radial da especificação.
        const std::pair<float, juce::uint32> aneis[] { { 1.0f, 0xff0d0f12 }, { 0.63f, 0xff2f333a }, { 0.585f, 0xff15171b },
                                                       { 0.18f, 0xff3a3e45 }, { 0.145f, 0xff050607 } };
        for (const auto& [frac, cor] : aneis)
        {
            g.setColour (juce::Colour (cor));
            g.fillEllipse (a.withSizeKeepingCentre (cone * frac, cone * frac));
        }
    }
    if (! soa || ! temIr)
    {
        g.setColour (juce::Colours::black.withAlpha (temIr ? 0.35f : 0.45f));
        g.fillRoundedRectangle (d, 16.0f * s);
    }
}

CabCard::CabCard()
{
    longPress = false;
    ligar.comLed = true;
    ligar.peso = 800;
    ligar.onClick = [this] { if (onLigar != nullptr) onLigar(); };
    addAndMakeVisible (ligar);
    const char* const textos[] { "Escolher IR", "Importar IR", "Sem IR" };
    for (int i = 0; i < 3; ++i)
    {
        acoes[(size_t) i].texto = juce::String::fromUTF8 (textos[i]);
        acoes[(size_t) i].onClick = [this, i]
        {
            auto& f = i == 0 ? onEscolherIr : i == 1 ? onImportarIr : onSemIr;
            if (f != nullptr)
                f();
        };
        addAndMakeVisible (acoes[(size_t) i]);
    }
}

void CabCard::set (const std::array<juce::String, 3>& irs, int canalAgora, bool soaAgora, bool cabineLigada, const juce::String& avisoAgora)
{
    if (irs == nomes && canalAgora == canal && soaAgora == soa && cabineLigada == ligada && avisoAgora == aviso)
        return;
    const bool mexeNoTamanho = avisoAgora.isEmpty() != aviso.isEmpty() || cabineLigada != ligada;
    nomes = irs;
    canal = canalAgora;
    soa = soaAgora;
    ligada = cabineLigada;
    aviso = avisoAgora;
    ligar.texto = ligada ? juce::String ("LIGADO") : juce::String ("DESLIGADO");
    ligar.ligada = ligada;
    ligar.repaint();
    if (mexeNoTamanho)
        resized();
    repaint();
}

namespace
{
    float escalaDaColuna (juce::Rectangle<int> b) { return juce::jmax (0.35f, juce::jmin ((float) b.getWidth() / 572.0f, (float) b.getHeight() / 320.0f)); }
}

CabCard::Partes CabCard::partes() const
{
    Partes p;
    const auto b = getLocalBounds().toFloat();
    const bool comBotoes = ! locked;
    if (longe)
    {
        // De cima para baixo: «COLUNA» e o LIGADO, os altifalantes grandes (no espaço que sobra),
        // o nome da IR (até duas linhas), o aviso (se há) e os quatro botões, um por linha.
        const float k = juce::jmax (0.35f, juce::jmin (b.getWidth() / 220.0f, b.getHeight() / 320.0f));
        p.k = k;
        const float m = 14.0f * k, w = b.getWidth() - 2.0f * m;
        const float hTopo = juce::jmax (24.0f, 28.0f * k);
        p.etiqueta = { m, m, w, hTopo };
        const float wLigar = (float) ligar.larguraPara();
        p.ligar = { b.getRight() - m - wLigar, m, wLigar, hTopo };
        // Numa janela pequena «COLUNA» não cabe ao lado do LIGADO: fica só o LIGADO (o cartão está
        // ao lado do amp, e os botões dizem o que é).
        p.comEtiqueta = p.ligar.getX() >= m + juce::GlyphArrangement::getStringWidth (lbl (juce::jmax (11.0f, 13.0f * juce::jmin (1.0f, k))), N ("COLUNA")) + 6.0f;
        const float hBotao = juce::jmax (26.0f, 30.0f * k), gap = juce::jmax (4.0f, 5.0f * k);
        float y = b.getBottom() - m;
        if (comBotoes)
        {
            for (int i = 2; i >= 0; --i)
            {
                p.botoes[(size_t) i] = { m, y - hBotao, w, hBotao };
                y -= hBotao + gap;
            }
            y -= 4.0f * k;
        }
        if (aviso.isNotEmpty())
        {
            const float hAviso = 2.0f * juce::jmax (12.0f, 14.0f * k);
            p.aviso = { m * 0.5f, y - hAviso, b.getWidth() - m, hAviso };
            y -= hAviso + 4.0f * k;
        }
        const float hNome = 2.0f * juce::jmax (13.0f, 17.0f * k);
        p.nome = { m * 0.5f, y - hNome, b.getWidth() - m, hNome };
        y -= hNome + 2.0f * k;
        const float topo = p.etiqueta.getBottom() + 4.0f * k;
        p.grande = juce::Rectangle<float>::leftTopRightBottom (m, topo, b.getRight() - m, juce::jmax (topo, y));
        // A letra dos altifalantes: até à altura da faixa (no máximo 74 px na especificação), menos
        // se não couber na largura.
        p.letraGrande = juce::jmin (p.grande.getHeight(), 74.0f * k);
        while (p.letraGrande > 14.0f && juce::GlyphArrangement::getStringWidth (longe::titulo (p.letraGrande), formatoGrande()) > w)
            p.letraGrande *= 0.96f;
        // Sem lugar para os altifalantes em letras que se leiam (janela pequena), saem: o nome da IR
        // sobe para o lugar deles.
        if (p.letraGrande < 24.0f)
        {
            p.comGrande = false;
            p.nome = juce::Rectangle<float>::leftTopRightBottom (p.nome.getX(), topo, p.nome.getRight(), p.nome.getBottom());
            p.grande = {};
        }
        return p;
    }
    // O clássico: o desenho à esquerda; à direita os nomes e o texto, e os botões em 2 x 2 em baixo.
    const float k = escalaDaColuna (getLocalBounds());
    p.k = k;
    const float m = 16.0f * k;
    const float hTopo = juce::jmax (24.0f, 28.0f * k);
    const float wLigar = (float) ligar.larguraPara();
    p.ligar = { b.getRight() - m - wLigar, m * 0.75f, wLigar, hTopo };
    p.etiqueta = { m, m * 0.75f, b.getWidth() * 0.5f, hTopo };
    const float yCorpo = p.ligar.getBottom() + 10.0f * k;
    const float lado = juce::jmax (40.0f, juce::jmin (200.0f * k, b.getHeight() - yCorpo - 30.0f * k, b.getWidth() * 0.40f));
    p.desenho = { m + 6.0f * k, yCorpo, lado, lado };
    auto direita = juce::Rectangle<float>::leftTopRightBottom (p.desenho.getRight() + 22.0f * k, yCorpo - 4.0f * k, b.getRight() - m, b.getBottom() - m * 0.75f);
    if (comBotoes)
    {
        const float hBotao = juce::jmax (26.0f, 30.0f * k), gap = juce::jmax (4.0f, 6.0f * k);
        auto zona = direita.removeFromBottom (2.0f * hBotao + gap);
        direita.removeFromBottom (8.0f * k);
        const float wB = (zona.getWidth() - gap) * 0.5f;
        for (int i = 0; i < 3; ++i)
            p.botoes[(size_t) i] = { zona.getX() + (i % 2) * (wB + gap), zona.getY() + (i / 2) * (hBotao + gap), i == 2 ? zona.getWidth() : wB, hBotao };
    }
    if (aviso.isNotEmpty())
    {
        p.aviso = direita.removeFromBottom (juce::jmax (18.0f, 20.0f * k));
        direita.removeFromBottom (6.0f * k);
    }
    p.nome = direita.removeFromTop (juce::jmax (30.0f, 37.0f * k));
    p.texto = direita;
    return p;
}

juce::Rectangle<float> CabCard::desenhoArea() const
{
    return longe ? juce::Rectangle<float>() : partes().desenho;
}

juce::Rectangle<float> CabCard::nomesArea() const
{
    return partes().nome;
}

void CabCard::resized()
{
    const auto p = partes();
    ligar.px = juce::jmax (11.0f, 12.0f * juce::jmin (1.0f, p.k));
    // A largura do LIGADO depende da letra: as partes outra vez com ela já certa.
    const auto q = partes();
    ligar.setBounds (q.ligar.toNearestInt());
    for (int i = 0; i < 3; ++i)
    {
        auto& b = acoes[(size_t) i];
        b.px = juce::jmax (11.0f, 13.0f * juce::jmin (1.0f, q.k));
        b.setVisible (! locked);
        b.setBounds (q.botoes[(size_t) i].toNearestInt());
    }
}

void CabCard::setAltifalantes (const coluna::Altifalantes& a, bool comIr)
{
    if (a == altifalantes && comIr == temIr)
        return;
    altifalantes = a;
    temIr = comIr;
    repaint();
}

juce::String CabCard::etiquetaDaColuna() const
{
    // «4x12 · 4 altifalantes» (ou o que lhe acontece).
    if (! temIr)
        return T ("sem IR");
    if (! ligada)
        return T ("cabine desligada");
    if (! altifalantes.sabido)
        return T ("coluna genérica");
    return coluna::formato (altifalantes) + juce::String::fromUTF8 (" · ")
         + (altifalantes.n == 1 ? T ("1 altifalante") : T ("{n} altifalantes").replace ("{n}", juce::String (altifalantes.n)));
}

void CabCard::setLonge (bool l)
{
    if (l == longe)
        return;
    longe = l;
    resized();
    repaint();
}

juce::String CabCard::formatoGrande() const
{
    // «2×12»; sem pistas no nome nem nos metadados, só «IR»; sem IR, «—».
    if (! temIr)
        return juce::String::fromUTF8 ("—");
    if (! altifalantes.sabido)
        return "IR";
    return coluna::formato (altifalantes).replaceCharacter ('x', (juce::juce_wchar) 0x00d7);
}

juce::StringArray CabCard::cortados() const
{
    juce::StringArray falta;
    const auto p = partes();
    const auto b = getLocalBounds().toFloat();
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> zonas { { "etiqueta", p.etiqueta }, { "LIGADO", p.ligar }, { "nome da IR", p.nome } };
    if (longe && p.comGrande)
        zonas.push_back ({ "altifalantes", p.grande });
    else
        zonas.push_back ({ "desenho", p.desenho });
    if (! locked)
        for (int i = 0; i < 3; ++i)
            zonas.push_back ({ acoes[(size_t) i].mostrado(), p.botoes[(size_t) i] });
    for (const auto& [nome, r] : zonas)
        if (! b.contains (r))
            falta.add ("coluna: fora do cartão " + nome);
    // O LIGADO não pisa a etiqueta; os botões não pisam o nome nem o aviso.
    if (p.comEtiqueta && p.ligar.getX() < p.etiqueta.getX() + juce::GlyphArrangement::getStringWidth (lbl (juce::jmax (11.0f, 13.0f * juce::jmin (1.0f, p.k))), N ("COLUNA")) + 6.0f)
        falta.add ("coluna: LIGADO em cima da etiqueta");
    if (! locked)
    {
        if (p.botoes[0].getY() < p.nome.getBottom() - 0.5f || (! p.aviso.isEmpty() && p.botoes[0].getY() < p.aviso.getBottom() - 0.5f))
            falta.add ("coluna: botões em cima do nome ou do aviso");
        for (int i = 0; i < 3; ++i)
        {
            const auto& a = acoes[(size_t) i];
            if (juce::GlyphArrangement::getStringWidth (letra (a.px, a.peso), a.mostrado()) > p.botoes[(size_t) i].getWidth() - 20.0f * (a.px / 13.0f))
                falta.add ("coluna: cortado " + a.mostrado());
            if (p.botoes[(size_t) i].getHeight() < 26.0f)
                falta.add ("coluna: botão pequeno " + a.mostrado());
        }
    }
    if (longe)
    {
        if (p.comGrande && juce::GlyphArrangement::getStringWidth (longe::titulo (p.letraGrande), formatoGrande()) > p.grande.getWidth() + 0.5f)
            falta.add ("coluna: altifalantes cortados");
        // Só numa janela pequena saem os altifalantes e a etiqueta.
        if ((! p.comGrande || ! p.comEtiqueta) && getHeight() >= 240)
            falta.add ("coluna: sem altifalantes ou sem etiqueta num cartão de " + juce::String (getHeight()) + " px de altura");
        if (p.nome.getHeight() < 24.0f)
            falta.add ("coluna: nome da IR pequeno");
    }
    else if (p.desenho.getWidth() < 60.0f)
        falta.add ("coluna: desenho pequeno");
    return falta;
}

void CabCard::pintaLonge (juce::Graphics& g, const Partes& p)
{
    const auto r = getLocalBounds().toFloat();
    const float k = p.k;
    // A faixa continua (cantos redondos só à direita) e o separador à esquerda.
    {
        juce::Path faixa;
        faixa.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 12.0f, 12.0f, false, true, false, true);
        g.setColour (longe::fundo());
        g.fillPath (faixa);
        g.saveState();
        g.reduceClipRegion (getLocalBounds());
        g.setColour (longe::linha());
        g.drawRoundedRectangle (r.withX (r.getX() - 30.0f).withWidth (r.getWidth() + 30.0f).reduced (0.5f), 12.0f, 1.0f);
        g.restoreState();
        g.setColour (longe::linha());
        g.fillRect (juce::Rectangle<float> (0.0f, 22.0f * k, 1.0f, r.getHeight() - 44.0f * k));
    }
    if (p.comEtiqueta)
    {
        g.setColour (longe::texto2());
        g.setFont (lbl (juce::jmax (11.0f, 13.0f * juce::jmin (1.0f, k))));
        g.drawText (N ("COLUNA"), p.etiqueta, juce::Justification::centredLeft, false);
    }
    // Os altifalantes, grandes e verdes; apagados quando a coluna não soa.
    if (p.comGrande)
    {
        g.setColour (soa && temIr ? longe::verde() : longe::apagado());
        g.setFont (longe::titulo (p.letraGrande));
        g.drawText (formatoGrande(), p.grande, juce::Justification::centred, false);
    }
    // O nome da IR do canal que toca (ou o que lhe acontece), até duas linhas.
    g.setColour (soa ? longe::texto() : longe::texto2());
    g.setFont (letra (juce::jmin (p.nome.getHeight() * 0.5f, 2.0f * juce::jmax (13.0f, 17.0f * k)) / 1.2f, 700));
    g.drawFittedText (nomes[(size_t) canal], p.nome.toNearestInt(), juce::Justification::centred, 2, 0.75f);
    if (! p.aviso.isEmpty())
    {
        g.setColour (legivel (warn, longe::fundo()));
        g.setFont (letra (p.aviso.getHeight() * 0.5f / 1.2f, 700));
        g.drawFittedText (upper (aviso), p.aviso.toNearestInt(), juce::Justification::centred, 2, 0.7f);
    }
}

void CabCard::paint (juce::Graphics& g)
{
    const auto p = partes();
    if (longe)
    {
        pintaLonge (g, p);
        return;
    }
    const float k = p.k;
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r, 12.0f);
    g.setColour (mut);
    g.setFont (lbl (juce::jmax (11.0f, 13.0f * juce::jmin (1.0f, k))));
    g.drawText (N ("COLUNA"), p.etiqueta, juce::Justification::centredLeft, false);

    const auto quadro = p.desenho;
    desenhaColunaFisica (g, quadro, altifalantes, temIr, soa);
    g.setColour (mut);
    g.setFont (letra (11.0f * k, 700).withExtraKerningFactor (0.6f / 11.0f));
    g.drawFittedText (etiquetaDaColuna(), juce::Rectangle<float> (quadro.getX() - 10.0f * k, quadro.getBottom() + 4.0f * k, quadro.getWidth() + 20.0f * k, 16.0f * k).toNearestInt(),
                      juce::Justification::centred, 1, 0.75f);

    // À direita: a IR do canal que toca (na cor de destaque); por baixo as dos outros dois.
    static const char* const canaisNomes[] { "CLEAN", "CRUNCH", "LEAD" };
    {
        auto n = p.nome;
        g.setColour (mut);
        g.setFont (lbl (11.0f * k));
        g.drawText (T ("IR DO {canal}").replace ("{canal}", canaisNomes[canal]), n.removeFromTop (n.getHeight() * 0.4f), juce::Justification::centredLeft, false);
        g.setColour (soa ? ac2 : mut);
        g.setFont (letra (juce::jmax (12.0f, 17.0f * k), 700));
        g.drawFittedText (nomes[(size_t) canal], n.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
    auto t = p.texto;
    const float hLinha = juce::jmax (14.0f, 17.0f * k);
    auto linha = [&] (const juce::String& texto, juce::Colour cor, int peso)
    {
        if (t.getHeight() < hLinha - 0.5f)
            return;
        g.setColour (cor);
        g.setFont (letra (juce::jmax (11.0f, 13.0f * k), peso));
        g.drawFittedText (texto, t.removeFromTop (hLinha).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    };
    for (int c = 0; c < 3; ++c)
        if (c != canal)
            linha (juce::String (canaisNomes[c]) + juce::String::fromUTF8 (" · ") + nomes[(size_t) c], tx, 600);
    if (! p.aviso.isEmpty())
    {
        const auto f = letra (11.0f * k, 700);
        const float w = juce::jmin (p.aviso.getWidth(), juce::GlyphArrangement::getStringWidth (f, upper (aviso)) + 16.0f * k);
        const auto pill = p.aviso.withWidth (w);
        g.setColour (warn.withAlpha (0.16f));
        g.fillRoundedRectangle (pill, 4.0f * k);
        g.setColour (ambienteClaro() ? juce::Colour (0xff6b4e00) : warn);
        g.setFont (f);
        g.drawFittedText (upper (aviso), pill.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
}

void CaboSpeaker::paint (juce::Graphics& g)
{
    // O cabo da especificação (104 x 60): as duas fichas, a parte escura de cada uma e o cabo curvo.
    // Em cima a etiqueta (26 px), por baixo o desenho (60 px), na escala da largura.
    const auto b = getLocalBounds().toFloat();
    const float s = b.getWidth() / 104.0f;
    const float y0 = b.getY() + 26.0f * s;
    auto pt = [&] (float x, float y) { return juce::Point<float> (b.getX() + x * s, y0 + y * s); };
    auto rect = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (b.getX() + x * s, y0 + y * s, w * s, h * s); };
    g.setColour (mut);
    g.setFont (lbl (9.0f * s));
    g.drawText (T ("SPEAKER OUT"), rect (0, -26, 104, 12), juce::Justification::centred, false);
    g.setColour (juce::Colour (0xff9aa0aa));
    g.fillRoundedRectangle (rect (0, 22, 22, 16), 3.0f * s);
    g.fillRoundedRectangle (rect (82, 22, 22, 16), 3.0f * s);
    g.setColour (juce::Colour (0xff3a3e45));
    g.fillRoundedRectangle (rect (18, 25, 8, 10), 2.0f * s);
    g.fillRoundedRectangle (rect (78, 25, 8, 10), 2.0f * s);
    juce::Path cabo;
    cabo.startNewSubPath (pt (26, 30));
    cabo.cubicTo (pt (44, 52), pt (60, 52), pt (78, 30));
    g.setColour (ac);
    g.strokePath (cabo, juce::PathStrokeType (6.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// --- As ferramentas do cabeçalho ---

namespace
{
    // O cartão de uma ferramenta do cabeçalho (v0.88, o Grafite: liso, contorno fino, cantos de 8).
    void cartaoFerramenta (juce::Graphics& g, juce::Rectangle<float> r, bool tracejado, juce::Colour contorno)
    {
        g.setColour (sup);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (contorno);
        if (! tracejado)
        {
            g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
            return;
        }
        juce::Path forma, tracos;
        forma.addRoundedRectangle (r.reduced (0.5f), 8.0f);
        const float d[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (tracos, forma, d, 2);
        g.fillPath (tracos);
    }
}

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
    // (v0.88, o Grafite) «BPM», o número grande e o botão «TAP» (o mosaico todo marca o tempo).
    const auto r = getLocalBounds().toFloat();
    const float k = juce::jlimit (0.7f, 1.2f, r.getHeight() / 64.0f);
    cartaoFerramenta (g, r, false, flash ? ac : (pressed ? tx : borda));
    auto dentro = r.reduced (juce::jmin (16.0f * k, r.getWidth() * 0.1f), 0.0f);
    // O «TAP», à direita: um botão pequeno com contorno.
    const auto fTap = letra (11.5f * k, 600).withExtraKerningFactor (0.06f);
    const auto tapTexto = N ("TAP");
    const float wTap = juce::GlyphArrangement::getStringWidth (fTap, tapTexto) + 18.0f * k;
    const auto botao = juce::Rectangle<float> (wTap, 26.0f * k).withCentre ({ dentro.getRight() - wTap * 0.5f, r.getCentreY() });
    g.setColour (flash ? acf : pressed ? up2 : up);
    g.fillRoundedRectangle (botao, 5.0f * k);
    g.setColour (flash ? ac : borda2);
    g.drawRoundedRectangle (botao.reduced (0.5f), 5.0f * k, 1.0f);
    g.setColour (flash ? ac2 : tx);
    g.setFont (fTap);
    g.drawText (tapTexto, botao, juce::Justification::centred, false);
    dentro.setRight (botao.getX() - 8.0f * k);
    // «BPM» (se couber) e o número.
    const auto fNum = letra (22.0f * k, 700);
    const auto numero = bpm > 0.0f ? juce::String (juce::roundToInt (bpm)) : juce::String::fromUTF8 ("—");
    const auto fBpm = lbl (11.0f * k);
    const float wBpm = juce::GlyphArrangement::getStringWidth (fBpm, "BPM") + 10.0f * k;
    if (dentro.getWidth() >= wBpm + juce::GlyphArrangement::getStringWidth (fNum, "188") + 2.0f)
    {
        g.setColour (mut);
        g.setFont (fBpm);
        g.drawText ("BPM", dentro.removeFromLeft (wBpm), juce::Justification::centredLeft, false);
    }
    g.setColour (flash ? ac : tx2);
    g.setFont (fNum);
    g.drawFittedText (numero, dentro.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void TapTile::paintOverChildren (juce::Graphics& g)
{
    if (learning)
    {
        g.setColour (warn);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 10.0f, 2.0f);
    }
}

void TunerTile::set (bool silenciado, const tuner::Reading& r)
{
    const float alvo = r.valid ? r.cents : 0.0f;
    shownCents += 0.35f * (alvo - shownCents);
    if (r.valid)
        held = 0;
    else if (++held > 8)
        reading = {};
    if (r.valid)
        reading = r;
    on = silenciado;
    // Era 20 vezes por segundo, com ou sem nota: agora só quando o que se vê muda.
    if (const auto agora = visto(); ! jaPintado || agora != pintado)
    {
        pintado = agora;
        jaPintado = true;
        repaint();
    }
}

std::array<int, 6> TunerTile::visto() const
{
    const float a = std::abs (shownCents);
    const int cor = ! reading.valid ? 0 : a <= 3.0f ? 1 : a <= 10.0f ? 2 : 3;
    // O marcador anda na barra (a largura do cartão, menos as margens): ao píxel.
    const int px = reading.valid ? juce::roundToInt ((float) getWidth() * juce::jlimit (-50.0f, 50.0f, shownCents) / 100.0f) : 0;
    return { reading.valid ? reading.midiNote : -1, juce::roundToInt (shownCents), px, cor, on ? 1 : 0, pressed ? 1 : 0 };
}

namespace
{
    // As setas dos afinadores (v1.09, pedido do utilizador, no lugar de «aperta» e «alivia»): finas, a apontar para a nota certa. Uma quando falta
    // pouco, três quando falta muito; as de trás mais apagadas. xPonta: a ponta da que vai à frente; dir: 1 para a direita, -1 para a esquerda.
    int quantasSetas (float cents) { return cents <= 10.0f ? 1 : cents <= 25.0f ? 2 : 3; }
    float larguraDasSetas (int n, float altura) { return altura * (0.5f + 0.36f * (float) (n - 1)); }
    void desenhaSetas (juce::Graphics& g, float xPonta, float cy, float dir, int n, float altura, juce::Colour cor)
    {
        const float passo = altura < 20.0f ? 0.48f : 0.36f;   // pequenas, mais afastadas: juntas pareciam uma mancha
        const float grossura = juce::jmax (1.5f, altura * 0.08f);
        for (int i = 0; i < n; ++i)
        {
            const float x = xPonta - dir * (grossura * 0.5f + altura * passo * (float) i), w = altura * 0.5f - grossura * 0.5f, h = (altura - grossura) * 0.5f;
            juce::Path p;
            p.startNewSubPath (x - dir * w, cy - h);
            p.lineTo (x, cy);
            p.lineTo (x - dir * w, cy + h);
            g.setColour (cor.withMultipliedAlpha (i == 0 ? 1.0f : i == 1 ? 0.6f : 0.3f));
            g.strokePath (p, juce::PathStrokeType (grossura, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void TunerTile::paint (juce::Graphics& g)
{
    // (v0.88, o Grafite) Numa linha: «AFINADOR», a barra e a nota à direita. Com uma nota, por baixo da
    // barra vão os cents e, do lado em que se está, as setas para o meio (v1.09).
    const auto r = getLocalBounds().toFloat();
    const float k = juce::jlimit (0.7f, 1.2f, r.getHeight() / 64.0f);
    cartaoFerramenta (g, r, false, on ? ac : (pressed ? tx : borda));
    auto dentro = r.reduced (20.0f * k, 0.0f);
    const bool temNota = reading.valid;
    const float a = std::abs (shownCents);
    const auto corNota = ! temNota ? mut : a <= 3.0f ? colours::on : a <= 10.0f ? warn.darker (ambienteClaro() ? 0.5f : 0.0f) : lead;
    // A nota, à direita.
    g.setColour (corNota);
    g.setFont (letra (24.0f * k, 700));
    g.drawText (temNota ? arp::noteName (reading.midiNote, false) : juce::String::fromUTF8 ("–"),
                dentro.removeFromRight (34.0f * k), juce::Justification::centredRight, false);
    dentro.removeFromRight (10.0f * k);
    // A etiqueta, à esquerda (com «em silêncio» quando a saída está calada).
    const auto fEtiqueta = lbl (11.0f * k);
    juce::String etiqueta = N ("AFINADOR");
    if (on)
        etiqueta << juce::String::fromUTF8 (" · ") << T ("EM SILÊNCIO");
    const float wEtiqueta = juce::jmin (dentro.getWidth() * 0.4f, juce::GlyphArrangement::getStringWidth (fEtiqueta, etiqueta) + 2.0f);
    g.setColour (on ? ac2 : mut);
    g.setFont (fEtiqueta);
    g.drawFittedText (etiqueta, dentro.removeFromLeft (wEtiqueta).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    dentro.removeFromLeft (18.0f * k);
    // A barra com o marcador: o meio marcado, a zona afinada (±3 cents) e um marcador grosso e mais
    // alto do que a barra, na cor da nota.
    const auto barra = juce::Rectangle<float> (dentro.getX(), r.getCentreY() - 4.0f * k, dentro.getWidth(), 8.0f * k);
    auto xDe = [&] (float c) { return barra.getX() + barra.getWidth() * (0.5f + juce::jlimit (-50.0f, 50.0f, c) / 100.0f); };
    g.setColour (trk);
    g.fillRoundedRectangle (barra, 4.0f * k);
    g.setColour (temNota && a <= 3.0f ? colours::on.withAlpha (0.5f) : ac.withAlpha (0.28f));
    g.fillRoundedRectangle (juce::Rectangle<float> (xDe (-3.0f), barra.getY(), xDe (3.0f) - xDe (-3.0f), barra.getHeight()), 2.0f * k);
    g.setColour (tx);
    g.fillRect (juce::Rectangle<float> (2.0f, barra.getHeight() + 10.0f * k).withCentre ({ xDe (0.0f), barra.getCentreY() }));
    if (temNota)
    {
        g.setColour (corNota);
        g.fillRoundedRectangle (juce::Rectangle<float> (6.0f * k, barra.getHeight() + 12.0f * k).withCentre ({ xDe (shownCents), barra.getCentreY() }), 2.0f * k);
        // (v1.12, pedido do utilizador: «remove o cents, deixa só as setinhas») Afinado, diz-se; fora disso, só as setas, por baixo do meio,
        // do lado do marcador (baixo à esquerda, alto à direita) e a apontar para o meio.
        const auto linha = juce::Rectangle<float> (barra.getX(), barra.getBottom() + 8.0f * k, barra.getWidth(), 13.0f * k);
        if (a <= 3.0f)
        {
            // (v1.14, pedido do utilizador: «não ponhas in tune, põe uma bolinha verde. Só.»)
            g.setColour (colours::on);
            g.fillEllipse (juce::Rectangle<float> (10.0f * k, 10.0f * k).withCentre (linha.getCentre()));
        }
        else
        {
            const float dir = shownCents < 0.0f ? 1.0f : -1.0f;
            desenhaSetas (g, linha.getCentreX() - dir * 14.0f * k, linha.getCentreY(), dir, quantasSetas (a), 11.0f * k, corNota);
        }
    }
}

void TunerTile::paintOverChildren (juce::Graphics& g)
{
    if (learning)
    {
        g.setColour (warn);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 10.0f, 2.0f);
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
    // v0.89 (Grafite): título como numa frase; os botões escolhidos no azul do destaque.
    grafite::titulo (g, N ("AFINADOR"), top.removeFromLeft (230.0f));
    auto botao = [&] (juce::Rectangle<float> b, const juce::String& text, bool lit)
    {
        grafite::botao (g, b, text, lit);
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
    for (auto [area, prev, next, rotulo, texto] : { std::tuple { tuningArea, tuningPrev, tuningNext, N ("AFINAÇÃO"),
                                                                 N (nomes[juce::jlimit (0, nomes.size() - 1, tuning)]) },
                                                    std::tuple { refArea, refPrev, refNext, N ("CALIBRAÇÃO"), ref } })
    {
        const auto inteira = area.getUnion (prev).getUnion (next).toFloat();
        g.setColour (surface);
        g.fillRoundedRectangle (inteira, 6.0f);
        g.setColour (colours::borda);
        g.drawRoundedRectangle (inteira.reduced (0.5f), 6.0f, 1.0f);
        for (auto [s, t] : { std::pair { prev, juce::String::fromUTF8 ("‹") }, std::pair { next, juce::String::fromUTF8 ("›") } })
            grafite::botao (g, s.toFloat().reduced (4.0f), t, false);
        auto a = area.toFloat().reduced (10.0f, 4.0f);
        g.setColour (muted);
        g.setFont (lbl (juce::jmin (11.0f, a.getHeight() * 0.3f)));
        g.drawText (upper (rotulo), a.removeFromTop (a.getHeight() * 0.38f), juce::Justification::centred, false);
        g.setColour (colours::tx2);
        grafite::escreve (g, texto, a, a.getHeight() * 0.8f, 600, juce::Justification::centred);
    }

    const float c = cents, a = std::abs (c);
    // v0.89: afinado a verde (o «ligado»), perto no azul do destaque, longe a vermelho (a tira).
    const auto colour = ! reading.valid ? muted : a <= 3.0f ? colours::on : a <= 15.0f ? colours::ac : colours::tira;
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
            g.setColour (esta ? colour : surface);
            g.fillRoundedRectangle (cel, 6.0f);
            g.setColour (esta ? inkFor (colour) : muted);
            grafite::escreve (g, juce::String ((int) (cordas.size() - i)) + "  " + arp::noteName (cordas[i], true), cel.reduced (8.0f, 4.0f),
                              cel.getHeight() * 0.5f, 600, juce::Justification::centred);
        }
    }

    if (! reading.valid)
    {
        g.setColour (muted);
        grafite::escreve (g, misto (T ("TOCA UMA CORDA")), middle.reduced (middle.getWidth() * 0.2f, middle.getHeight() * 0.3f), 72.0f,
                          600, juce::Justification::centred);
    }
    else
    {
        // A nota, enorme; ao lado, a corda e a nota alvo, os cents e os Hz.
        auto info = middle.removeFromRight (middle.getWidth() * 0.34f);
        g.setColour (colour);
        grafite::escreve (g, arp::noteName (reading.midiNote, false), middle, middle.getHeight() * 1.1f, 600, juce::Justification::centred);
        // v0.49 (o utilizador: «não se percebe bem»): uma seta grande de cada lado da nota, a apontar
        // para ela; acende a do lado em que se está (baixo à esquerda, alto à direita), as duas a
        // verde quando está afinado. v1.09: finas, e mais do que uma quando falta muito.
        {
            const float t = juce::jmin (middle.getHeight() * 0.32f, middle.getWidth() * 0.16f);
            const float cy = middle.getCentreY();
            const bool afinado = a <= 3.0f;
            const int n = afinado ? 1 : quantasSetas (a);
            auto seta = [&] (float xPonta, float dir, bool acesa) { desenhaSetas (g, xPonta, cy, dir, acesa ? n : 1, t, acesa ? colour : surface2); };
            const float fora = middle.getWidth() * 0.05f + larguraDasSetas (3, t);   // a ponta fica sempre no mesmo sítio
            seta (middle.getX() + fora, 1.0f, afinado || c < 0.0f);
            seta (middle.getRight() - fora, -1.0f, afinado || c > 0.0f);
        }
        juce::String cText;
        // Perto da nota, com uma casa decimal (o estroboscópio é para os últimos cents).
        cText << (c >= 0.0f ? "+" : "") << (a < 10.0f ? decimal (c, 1) : juce::String (juce::roundToInt (c))) << " CENTS";
        const float h = juce::jmin (52.0f, info.getHeight() / 4.6f);
        auto line = [&] (const juce::String& text, float altura, juce::Colour col)
        {
            g.setColour (col);
            grafite::escreve (g, misto (text), info.removeFromTop (altura), altura * 0.8f, 600, juce::Justification::centredLeft);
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
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 8.0f, 3.0f);
        }
    }

    // Em baixo: o estroboscópio ou a agulha, de -50 a +50 cents.
    g.setColour (surface);
    g.fillRoundedRectangle (meter, 6.0f);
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
        // A escala com os números por baixo (−50 a +50 cents), a zona de ±15 a âmbar ténue e a de
        // ±3 (afinado) a verde, e a agulha grossa com um triângulo por cima.
        const float alturaNumeros = juce::jmin (22.0f, inner.getHeight() * 0.3f);
        auto numeros = inner.removeFromBottom (alturaNumeros);
        auto xDe = [&] (float cents) { return inner.getX() + inner.getWidth() * (juce::jlimit (-50.0f, 50.0f, cents) + 50.0f) / 100.0f; };
        g.setColour (colours::ac.withAlpha (0.10f));
        g.fillRect (juce::Rectangle<float> (xDe (-15.0f), inner.getY(), xDe (15.0f) - xDe (-15.0f), inner.getHeight()));
        g.setColour (colours::on.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (xDe (-3.0f), inner.getY(), xDe (3.0f) - xDe (-3.0f), inner.getHeight()));
        g.setFont (mono (alturaNumeros * 0.85f).boldened());
        for (int k = -50; k <= 50; k += 5)
        {
            const float x = xDe ((float) k);
            const bool grande = k % 25 == 0;
            const float hh = k == 0 ? inner.getHeight() : inner.getHeight() * (grande ? 0.6f : (k % 10 == 0 ? 0.4f : 0.22f));
            g.setColour (k == 0 ? fg : surface2.brighter (0.3f));
            g.fillRect (juce::Rectangle<float> (k == 0 ? 4.0f : 2.0f, hh).withCentre ({ x, inner.getCentreY() }));
            if (grande)
            {
                g.setColour (k == 0 ? fg : muted);
                g.drawText ((k > 0 ? "+" : "") + juce::String (k), juce::Rectangle<float> (60.0f, numeros.getHeight()).withCentre ({ x, numeros.getCentreY() }),
                            juce::Justification::centred, false);
            }
        }
        if (reading.valid)
        {
            const float x = xDe (c);
            g.setColour (colour);
            g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, inner.getHeight() + 6.0f).withCentre ({ x, inner.getCentreY() }), 5.0f);
            juce::Path tri;
            const float tt = juce::jmin (9.0f, inner.getHeight() * 0.2f);
            tri.addTriangle (x - tt, inner.getY() - 4.0f - tt, x + tt, inner.getY() - 4.0f - tt, x, inner.getY() - 2.0f);
            g.fillPath (tri);
        }
    }
}


// --- Output (no cabeçalho, sem caixa) ---

void OutputTile::set (float dB)
{
    if (juce::approximatelyEqual (dB, value))
        return;
    value = dB;
    repaint();
}

void OutputTile::setMeter (float esquerdaDb, float direitaDb, bool limited)
{
    // Cai devagar (~24 dB por segundo a 20 atualizações por segundo), sobe logo.
    const float picos[2] { esquerdaDb, direitaDb };
    for (int c = 0; c < 2; ++c)
        meterDb[(size_t) c] = juce::jmax (picos[c], meterDb[(size_t) c] - 1.2f);
    const bool tinhaClip = clipFrames > 0;
    if (limited)
        clipFrames = 20;
    else if (clipFrames > 0)
        --clipFrames;
    if (tinhaClip != (clipFrames > 0))
    {
        repaint();   // o aviso do limitador: o contorno das duas barras
        return;
    }
    // Só a barra que mudou de píxel (era o Output todo, com o botão, a cada 0,05 dB).
    for (int c = 0; c < 2; ++c)
        if (const int px = pixeisDoMedidor (c); px != meterPx[(size_t) c])
        {
            meterPx[(size_t) c] = px;
            repaint (barraDoMedidor (c).expanded (2.0f).getSmallestIntegerContainer());
        }
}

namespace
{
    // (v0.88, o Grafite) As medidas da saída: o botão de 46 px a 14 da borda, e à direita dele «OUTPUT»
    // com o valor e as duas barras de 5 px.
    struct MedidasSaida { juce::Rectangle<float> botao, linha; float k; };
    MedidasSaida medidasSaida (juce::Rectangle<float> r)
    {
        const float k = juce::jlimit (0.7f, 1.2f, r.getHeight() / 64.0f);
        const float d = 46.0f * k;
        const auto botao = juce::Rectangle<float> (d, d).withCentre ({ r.getX() + 14.0f * k + d * 0.5f, r.getCentreY() });
        const auto dir = r.withLeft (botao.getRight() + 12.0f * k).withTrimmedRight (14.0f * k);
        return { botao, juce::Rectangle<float> (dir.getX(), r.getCentreY() - 17.0f * k, dir.getWidth(), 15.0f * k), k };
    }
}

juce::Rectangle<float> OutputTile::barraDoMedidor (int canal) const
{
    // As mesmas contas do paint.
    const auto m = medidasSaida (getLocalBounds().toFloat());
    return { m.linha.getX(), m.linha.getBottom() + 6.0f * m.k + (float) canal * 10.0f * m.k, m.linha.getWidth(), 5.0f * m.k };
}

int OutputTile::pixeisDoMedidor (int canal) const
{
    const float frac = juce::jlimit (0.0f, 1.0f, (meterDb[(size_t) canal] + 60.0f) / 60.0f);
    return juce::roundToInt (barraDoMedidor (canal).getWidth() * frac * 2.0f);   // meio píxel (ecrãs com escala 2)
}

void OutputTile::paint (juce::Graphics& g)
{
    // (v0.88, o Grafite) Numa caixa: o botão, «OUTPUT» com o valor à direita e as duas barras verdes.
    const auto r = getLocalBounds().toFloat();
    cartaoFerramenta (g, r, false, borda);
    const auto m = medidasSaida (r);
    const float k = m.k;
    desenhaBotao (g, m.botao, param.convertTo0to1 (value), false, estiloPotAmp);
    g.setColour (mut);
    g.setFont (lbl (11.0f * k));
    g.drawText ("OUTPUT", m.linha, juce::Justification::centredLeft, false);
    g.setColour (tx2);
    g.setFont (letra (13.5f * k, 500));
    g.drawText ((value > 0.05f ? "+" : "") + decimal (value, 1) + " dB", m.linha, juce::Justification::centredRight, false);
    for (int c = 0; c < 2; ++c)
    {
        const auto barra = barraDoMedidor (c);
        g.setColour (trk);
        g.fillRoundedRectangle (barra, 2.5f * k);
        // De -60 a 0 dBFS, a verde.
        const float frac = juce::jlimit (0.0f, 1.0f, (meterDb[(size_t) c] + 60.0f) / 60.0f);
        if (frac > 0.0f)
        {
            g.setColour (colours::on);
            g.fillRoundedRectangle (barra.withWidth (juce::jmax (barra.getHeight(), barra.getWidth() * frac)), 2.5f * k);
        }
        if (clipFrames > 0)
        {
            g.setColour (lead);
            g.drawRoundedRectangle (barra.expanded (1.0f), 3.0f * k, 1.0f);
        }
    }
}

void OutputTile::paintOverChildren (juce::Graphics& g)
{
    if (learning)
    {
        g.setColour (warn);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f, 2.0f);
    }
}

void OutputTile::mouseDown (const juce::MouseEvent& e)
{
    Tile::mouseDown (e);
    if (rightClick || locked)
        return;
    dragging = true;
    dragStart = param.getValue();
    param.beginChangeGesture();
}

void OutputTile::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    // Para cima sobe, como os outros botões; para o lado também (era um fader na horizontal).
    const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart + d / 220.0f));
}

void OutputTile::mouseUp (const juce::MouseEvent& e)
{
    if (dragging)
        param.endChangeGesture();
    dragging = false;
    pressed = false;   // (um toque não faz nada: não é um pedal)
    Tile::mouseUp (e);
}

void OutputTile::mouseDoubleClick (const juce::MouseEvent&)
{
    if (locked)
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.getDefaultValue());
    param.endChangeGesture();
}

void OutputTile::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (locked || w.deltaY == 0.0f)
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, param.getValue() + (w.deltaY > 0.0f ? 0.02f : -0.02f)));
    param.endChangeGesture();
}

// --- Botões da barra e do cabeçalho ---

int BarButton::larguraPara (float px) const
{
    return juce::roundToInt (juce::GlyphArrangement::getStringWidth (letra (px, 600), misto (feito ? getButtonText() : T (getButtonText())))) + 32 + (red ? 16 : 0);
}

void BarButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    // (v0.88, o Grafite) .btn: 15 px, 500, o fundo dos cartões, contorno fino, cantos de 6. O de alerta
    // (gravar; o Live mode ligado) leva um ponto vermelho antes do texto; o de destaque, o contorno e o
    // texto na cor de destaque.
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float px = juce::jlimit (12.0f, pxMax, r.getHeight() * 15.0f / 34.0f);
    if (primario)
    {
        g.setColour (down ? ac.darker (0.15f) : highlighted ? ac.brighter (0.08f) : ac);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (inkFor (ac).withAlpha (isEnabled() ? 1.0f : 0.5f));
        g.setFont (letra (px, 600));
        g.drawFittedText (misto (feito ? getButtonText() : T (getButtonText())), r.toNearestInt().reduced (6, 0), juce::Justification::centred, 1, 0.8f);
        return;
    }
    g.setColour (down ? borda : highlighted ? up2 : up);   // (v1.05: um tom acima dos painéis)
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (destaque ? ac : borda2);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    const auto texto = misto (feito ? getButtonText() : T (getButtonText()));
    const auto f = letra (px, destaque ? 600 : 500);
    auto zona = r.reduced (6.0f, 0.0f);
    if (red)
    {
        const float ponto = 8.0f, w = juce::jmin (zona.getWidth() - ponto - 8.0f, juce::GlyphArrangement::getStringWidth (f, texto) + 2.0f);
        const float x = zona.getCentreX() - (ponto + 8.0f + w) * 0.5f;
        g.setColour (juce::Colour (ambienteClaro() ? 0xffc03030 : 0xffff6b6b));
        g.fillEllipse (juce::Rectangle<float> (ponto, ponto).withCentre ({ x + ponto * 0.5f, r.getCentreY() }));
        zona = { x + ponto + 8.0f, zona.getY(), w, zona.getHeight() };
    }
    g.setColour (destaque ? ac2 : (isEnabled() ? tx2 : tx2.withAlpha (0.4f)));
    g.setFont (f);
    g.drawFittedText (texto, zona.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

juce::String PilulaTexto::mostrado() const
{
    return traduzido ? texto : nome ? N (texto) : T (texto);
}

int PilulaTexto::larguraPara() const
{
    const float k = px / 13.0f;
    return juce::roundToInt (juce::GlyphArrangement::getStringWidth (letra (px, peso), mostrado()) + (comLed ? 18.0f * k : 0.0f) + 28.0f * k);
}

// --- O seletor (v0.72 rotativo; v0.82 interruptor segmentado, proposta A do utilizador) ---
// Todas as posições à vista numa barra escura, a escolhida acesa na cor de destaque. Com muitas
// posições ou pouca largura parte-se em filas (6 posições: 3 + 3).

juce::Font SeletorRotativo::fonte() const
{
    return letra (juce::jmax (10.0f, 13.5f * k), 500);   // v0.88: a mesma letra do resto, mais leve
}

int SeletorRotativo::filasCom (int cols) const
{
    cols = juce::jmax (1, cols);
    if (grupos.empty())
        return (nomes.size() + cols - 1) / cols;
    int filas = 0;
    for (const auto& gr : grupos)
        filas += ((int) gr.itens.size() + cols - 1) / cols;
    return juce::jmax (1, filas);
}

float SeletorRotativo::larguraTitulos() const
{
    if (grupos.empty())
        return 0.0f;
    const auto f = letra (juce::jmax (9.0f, 11.0f * k), 600);
    float maior = 0.0f;
    for (const auto& gr : grupos)
        maior = juce::jmax (maior, juce::GlyphArrangement::getStringWidth (f, lingua::N (gr.titulo).toUpperCase()));
    return maior + 12.0f * k;
}

int SeletorRotativo::colunas() const
{
    const int n = nomes.size();
    if (n <= 1)
        return 1;
    const auto f = fonte();
    float maior = 0.0f;
    for (const auto& s : nomes)
        maior = juce::jmax (maior, juce::GlyphArrangement::getStringWidth (f, lingua::N (s)));
    const float util = (float) getWidth() - 8.0f * k - larguraTitulos();
    if (! grupos.empty())
    {
        // Com grupos: o menor número de filas em que os nomes cabem, cada grupo na sua fila.
        const float padG = 4.0f * k, gapG = 4.0f * k;
        const int maxFilasG = juce::jmax (1, (int) (((float) getHeight() - 2.0f * padG + gapG) / (22.0f + gapG)));
        int maiorGrupo = 1;
        for (const auto& gr : grupos)
            maiorGrupo = juce::jmax (maiorGrupo, (int) gr.itens.size());
        for (int cols = maiorGrupo; cols >= 1; --cols)
            if (util / (float) cols >= maior + 16.0f * k || cols == 1)
            {
                // (a letra encolhe se faltar altura: fica com as colunas que couberem na altura)
                int c = cols;
                while (filasCom (c) > maxFilasG && c < maiorGrupo)
                    ++c;
                return c;
            }
        return 1;
    }
    const float precisa = maior + 16.0f * k;
    // (v0.84) Quantas filas de 22 px cabem na altura: com mais, parte-se em colunas (a letra encolhe).
    const float pad = 4.0f * k, gap = 4.0f * k;
    const int maxFilas = juce::jmax (1, (int) (((float) getHeight() - 2.0f * pad + gap) / (22.0f + gap)));
    // Uma fila se couber; senão o menor número de filas em que os nomes cabem, com filas iguais.
    for (int filas = 1; filas <= n; ++filas)
    {
        if (filas > maxFilas)
            return (n + maxFilas - 1) / maxFilas;
        const int cols = (n + filas - 1) / filas;
        if (util / (float) cols >= precisa || cols == 1)
            return cols;
    }
    return 1;
}

juce::Rectangle<float> SeletorRotativo::botaoArea() const
{
    // A barra toda, ao meio na vertical.
    const auto b = getLocalBounds().toFloat();
    const int cols = colunas();
    const int filas = filasCom (cols);
    const float pad = 4.0f * k, gap = 4.0f * k;
    const float hSeg = juce::jmax (22.0f, juce::jmin (40.0f * k, (b.getHeight() - 2.0f * pad - gap * (float) (filas - 1)) / (float) filas));
    const float h = hSeg * (float) filas + gap * (float) (filas - 1) + 2.0f * pad;
    return b.withSizeKeepingCentre (b.getWidth(), juce::jmin (b.getHeight(), h));
}

juce::Rectangle<float> SeletorRotativo::nomeArea (int i) const
{
    const int cols = colunas();
    const int filas = filasCom (cols);
    const float pad = 4.0f * k, gap = 4.0f * k;
    auto barra = botaoArea().reduced (pad);
    barra.removeFromLeft (larguraTitulos());
    const float wSeg = (barra.getWidth() - gap * (float) (cols - 1)) / (float) cols;
    const float hSeg = (barra.getHeight() - gap * (float) (filas - 1)) / (float) filas;
    if (! ordem.empty())
        i = (int) (std::find (ordem.begin(), ordem.end(), i) - ordem.begin());
    int fila = i / cols, col = i % cols;
    if (! grupos.empty())
    {
        // A fila do grupo de i e a posição dentro dele.
        int antes = 0;
        fila = -1;
        for (const auto& gr : grupos)
        {
            const auto it = std::find (gr.itens.begin(), gr.itens.end(), i);
            if (it != gr.itens.end())
            {
                const int j = (int) (it - gr.itens.begin());
                fila = antes + j / cols;
                col = j % cols;
                break;
            }
            antes += ((int) gr.itens.size() + cols - 1) / cols;
        }
        if (fila < 0)
            return {};
    }
    return { barra.getX() + (float) col * (wSeg + gap), barra.getY() + (float) fila * (hSeg + gap), wSeg, hSeg };
}

void SeletorRotativo::paint (juce::Graphics& g)
{
    if (! grupos.empty())
    {
        // (v0.91) Com grupos (o modo do Overdrive): um menu. O grupo em letra pequena e o nome escolhido
        // por baixo, com ▾; tocar abre a lista com os grupos separados.
        const auto b = getLocalBounds().toFloat().reduced (2.0f * k);
        const float hb = juce::jmin (b.getHeight(), 64.0f * k);
        const auto caixa = b.withSizeKeepingCentre (b.getWidth(), hb);
        g.setColour (fundo);
        g.fillRoundedRectangle (caixa, 7.0f * k);
        // (v1.06: o nome do menu em cima — Modo, Díodos —, o escolhido por baixo e o ▾ à direita)
        g.setColour (borda);
        g.drawRoundedRectangle (caixa.reduced (0.5f), 7.0f * k, 1.0f);
        juce::String grupo = rotulo;
        for (const auto& gr : grupos)
            if (rotulo.isEmpty() && std::find (gr.itens.begin(), gr.itens.end(), escolhido) != gr.itens.end())
                grupo = gr.titulo;
        auto r = caixa.reduced (13.0f * k, 6.0f * k);
        g.setColour (colours::ac);
        g.setFont (letra (juce::jmax (12.0f, 16.0f * k), 600));
        g.drawText (juce::String::fromUTF8 ("▾"), r.removeFromRight (18.0f * k), juce::Justification::centredRight, false);
        g.setColour (mut);
        g.setFont (letra (juce::jmax (9.0f, 11.0f * k), 600).withExtraKerningFactor (0.05f));
        g.drawText (lingua::N (grupo).toUpperCase(), r.removeFromTop (r.getHeight() * 0.40f), juce::Justification::centredLeft, false);
        g.setColour (tx2);
        g.setFont (letra (juce::jmax (12.0f, 16.0f * k), 600));
        g.drawFittedText (lingua::N (nomes[juce::jlimit (0, juce::jmax (0, nomes.size() - 1), escolhido)]),
                          r.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        return;
    }
    // (v0.88, o Grafite) A barra na cor do fundo, sem contorno; a posição escolhida cheia da cor de destaque.
    const auto barra = botaoArea();
    const float raio = 7.0f * k;
    g.setColour (fundo);
    g.fillRoundedRectangle (barra, raio);
    // A letra encolhe se o nome mais comprido não cabe na posição (ou a posição é baixa).
    // (v1.27) Se nem com a letra mínima cabe (o Phaser com os nomes em português, numa janela estreita, cortava «4 compassos»), os
    // compassos abreviam-se, como as pontuadas e as tercinas: «4 comp.».
    auto f = fonte();
    bool curtos = false;
    auto nomeDe = [this, &curtos] (int i)
    {
        const auto s = lingua::N (nomes[i]);
        return curtos ? s.replace ("compassos", "comp.").replace ("compasso", "comp.") : s;
    };
    if (! nomes.isEmpty())
    {
        const auto r0 = nomeArea (0);
        auto cabeAgora = [&]
        {
            float maior = 0.0f;
            for (int i = 0; i < nomes.size(); ++i)
                maior = juce::jmax (maior, juce::GlyphArrangement::getStringWidth (f, nomeDe (i)));
            return juce::jmin ((r0.getWidth() - 8.0f * k) / juce::jmax (1.0f, maior), r0.getHeight() * 0.72f / f.getHeight());
        };
        float cabe = cabeAgora();
        if (cabe * f.getHeight() < 10.0f * 0.8f)   // (o drawFittedText ainda aperta a letra até 80 %)
        {
            curtos = true;
            cabe = cabeAgora();
        }
        if (cabe < 1.0f)
            f = f.withHeight (juce::jmax (10.0f, f.getHeight() * cabe));
    }
    // Os títulos dos grupos, à esquerda da 1.ª fila de cada um.
    for (const auto& gr : grupos)
        if (! gr.itens.empty())
        {
            const auto r = nomeArea (gr.itens.front());
            g.setColour (tx.withAlpha (0.6f));
            g.setFont (letra (juce::jmax (9.0f, 11.0f * k), 600));
            g.drawText (lingua::N (gr.titulo).toUpperCase(), juce::Rectangle<float> (barra.getX() + 6.0f * k, r.getY(), larguraTitulos() - 6.0f * k, r.getHeight()),
                        juce::Justification::centredLeft, false);
        }
    for (int i = 0; i < nomes.size(); ++i)
    {
        const auto r = nomeArea (i);
        if (r.isEmpty())
            continue;
        const bool este = i == escolhido;
        if (este)
        {
            g.setColour (colours::ac);
            g.fillRoundedRectangle (r, juce::jmax (3.0f, 4.0f * k));
        }
        g.setColour (este ? inkFor (colours::ac) : tx);
        g.setFont (este ? f.boldened() : f);
        g.drawFittedText (nomeDe (i), r.reduced (4.0f * k, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
}

void SeletorRotativo::mouseUp (const juce::MouseEvent& e)
{
    if (! getLocalBounds().contains (e.getPosition()) || nomes.isEmpty() || onEscolhe == nullptr)
        return;
    if (! grupos.empty())
    {
        juce::PopupMenu m;
        for (const auto& gr : grupos)
        {
            m.addSectionHeader (lingua::N (gr.titulo));
            for (int i : gr.itens)
                m.addItem (i + 1, lingua::N (nomes[i]), true, i == escolhido);
        }
        juce::Component::SafePointer<SeletorRotativo> eu (this);
        m.setLookAndFeel (aspetoDosMenus (*this));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [eu] (int r)
        {
            if (eu != nullptr && r > 0 && eu->onEscolhe != nullptr)
                eu->onEscolhe (r - 1);
        });
        return;
    }
    for (int i = 0; i < nomes.size(); ++i)
        if (nomeArea (i).expanded (2.0f * k).contains (e.position))
        {
            onEscolhe (i);
            return;
        }
}

// --- (v0.76) O sequenciador do arpejador ---

PassosArpejo::PassosArpejo (BactoneProcessor& p) : proc (p)
{
    setTooltip (T ("Tocar num passo: nota, acento, ratchet x2, ratchet x3, talvez, ligada, pausa. Botão direito: nota."));
    vistos.fill (-1);
}

int PassosArpejo::tipo (int i) const
{
    if (auto* v = proc.params.getRawParameterValue ("arp_p" + juce::String (i + 1)))
        return juce::jlimit (0, arp::Arpeggiator::numTiposPasso - 1, (int) v->load());
    return 0;
}

int PassosArpejo::efetivo (int i) const
{
    // (v0.85) Como soa, com o ritmo euclidiano ligado.
    std::array<arp::Arpeggiator::Passo, 16> ps {};
    for (int j = 0; j < 16; ++j)
        ps[(size_t) j] = (arp::Arpeggiator::Passo) tipo (j);
    return (int) arp::Arpeggiator::passoEfetivo (ps, i, comprimento(), euHits(), euRodar());
}

int PassosArpejo::euHits() const
{
    if (auto* v = proc.params.getRawParameterValue ("arp_eu_hits"))
        return (int) v->load();
    return 0;
}

int PassosArpejo::euRodar() const
{
    if (auto* v = proc.params.getRawParameterValue ("arp_eu_rodar"))
        return (int) v->load();
    return 0;
}

int PassosArpejo::comprimento() const
{
    if (auto* v = proc.params.getRawParameterValue ("arp_passos"))
        return juce::jlimit (1, 16, 1 + (int) v->load());
    return 16;
}

void PassosArpejo::refresh()
{
    bool muda = false;
    for (int i = 0; i < 16; ++i)
        if (const int t = tipo (i); t != vistos[(size_t) i])
        {
            vistos[(size_t) i] = t;
            muda = true;
        }
    const int c = comprimento();
    if (const int eu = euHits() * 100 + euRodar(); eu != euVisto)
    {
        euVisto = eu;
        muda = true;
    }
    const bool aTocar = proc.getArpStatus().state == arp::Arpeggiator::State::playing && proc.params.getRawParameterValue ("arp_on")->load() > 0.5f;
    const int atual = aTocar ? proc.getArpPasso() : -1;
    if (muda || c != compVisto || atual != atualVisto)
    {
        compVisto = c;
        atualVisto = atual;
        repaint();
    }
}

juce::Rectangle<float> PassosArpejo::caixa (int i) const
{
    // 16 colunas iguais, com um espaço maior a cada 4 (os tempos).
    const auto r = getLocalBounds().toFloat();
    const float gap = 3.0f * k, gapTempo = 8.0f * k;
    const float w = (r.getWidth() - 12.0f * gap - 3.0f * gapTempo) / 16.0f;
    const float x = r.getX() + (float) i * w + (float) (i - i / 4) * gap + (float) (i / 4) * gapTempo;
    return { x, r.getY(), w, r.getHeight() };
}

int PassosArpejo::passoEm (juce::Point<float> p) const
{
    for (int i = 0; i < 16; ++i)
        if (caixa (i).expanded (2.0f * k, 0.0f).withBottom ((float) getHeight()).contains (p))
            return i;
    return -1;
}

void PassosArpejo::paint (juce::Graphics& g)
{
    const juce::Colour cor (0xff48c9a0);   // a cor do arpejador
    const int c = comprimento();
    const int atual = atualVisto;
    for (int i = 0; i < 16; ++i)
    {
        const auto r = caixa (i);
        const bool dentro = i < c;
        const int t = efetivo (i);
        // (v0.85) Com o euclidiano, os passos que ele cala ficam mais apagados.
        const bool calado = euHits() > 0 && t == 3 && tipo (i) != 3;
        const float alfa = dentro ? (calado ? 0.55f : 1.0f) : 0.25f;
        // O fundo da casa.
        g.setColour (trk.withMultipliedAlpha (alfa));
        g.fillRoundedRectangle (r, 3.0f * k);
        // A barra: média (nota), alta (acento), colada à de antes (ligada), um traço (pausa);
        // partida em 2 ou 3 (ratchet); tracejada com «?» (talvez).
        auto barra = r.reduced (3.0f * k);
        if (t == 3)
            barra = barra.removeFromBottom (3.0f * k);
        else
            barra = barra.removeFromBottom (barra.getHeight() * (t == 1 ? 0.75f : 0.45f));
        if (t == 2 && i > 0)
            barra = barra.withLeft (barra.getX() - 3.0f * k - (i % 4 == 0 ? 8.0f * k : 3.0f * k) - 3.0f * k);
        const auto corBarra = (t == 3 ? mut : t == 1 ? cor.brighter (0.3f) : cor.withMultipliedSaturation (0.8f)).withMultipliedAlpha (alfa);
        if (t == 4 || t == 5)
        {
            const int n = t == 4 ? 2 : 3;
            const float gp = 2.0f * k, w = (barra.getWidth() - gp * (float) (n - 1)) / (float) n;
            g.setColour (corBarra);
            for (int q = 0; q < n; ++q)
                g.fillRoundedRectangle (barra.withX (barra.getX() + (float) q * (w + gp)).withWidth (w), 1.5f * k);
        }
        else if (t == 6)
        {
            g.setColour (corBarra.withMultipliedAlpha (0.45f));
            g.fillRoundedRectangle (barra, 2.0f * k);
            g.setColour (tx.withMultipliedAlpha (alfa));
            g.setFont (lbl (9.0f * k));
            g.drawText ("?", barra.toNearestInt(), juce::Justification::centred, false);
        }
        else
        {
            g.setColour (corBarra);
            g.fillRoundedRectangle (barra, 2.0f * k);
        }
        if (i == atual)
        {
            g.setColour (tx2);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f * k, 1.8f * k);
        }
        // O número do início de cada tempo (1, 5, 9, 13), pequeno, no canto de cima.
        if (i % 4 == 0)
        {
            g.setColour (tx.withMultipliedAlpha (dentro ? 0.8f : 0.4f));
            g.setFont (lbl (8.5f * k));
            g.drawText (juce::String (i + 1), r.reduced (3.0f * k, 1.0f * k), juce::Justification::topLeft, false);
        }
    }
}

void PassosArpejo::poe (const juce::String& pid, int valor)
{
    if (auto* q = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (pid)))
    {
        q->beginChangeGesture();
        *q = juce::jlimit (0, q->choices.size() - 1, valor);
        q->endChangeGesture();
    }
}

void PassosArpejo::mouseUp (const juce::MouseEvent& e)
{
    if (locked || ! getLocalBounds().contains (e.getPosition()))
        return;
    const int i = passoEm (e.position);
    if (i < 0)
        return;
    if (i >= comprimento())
    {
        poe ("arp_passos", i);   // estica o comprimento até este passo
        refresh();
        return;
    }
    // (v0.85) A ordem ao tocar: nota, acento, ratchet x2, ratchet x3, talvez, ligada, pausa.
    static constexpr int ordem[] = { 0, 1, 4, 5, 6, 2, 3 };
    int pos = 0;
    for (int q = 0; q < 7; ++q)
        if (ordem[q] == tipo (i))
            pos = q;
    poe ("arp_p" + juce::String (i + 1), e.mods.isPopupMenu() ? 0 : ordem[(pos + 1) % 7]);
    refresh();
}

// --- O padrão do Slicer (v1.23) ---

PassosSlicer::PassosSlicer (BactoneProcessor& p) : proc (p)
{
    setTooltip (T ("Tocar num passo: cheio, meio, fraco, mudo. Botão direito: mudo."));
}

int PassosSlicer::volume (int i) const
{
    if (proc.params.getRawParameterValue ("slicer_meu")->load() > 0.5f)
        return juce::jlimit (0, 3, (int) proc.params.getRawParameterValue ("slicer_p" + juce::String (i + 1))->load());
    return fx::Slicer::padrao ((int) proc.params.getRawParameterValue ("slicer_pattern")->load())[i] == 'x' ? 0 : 3;
}

void PassosSlicer::refresh()
{
    int soma = 0;
    for (int i = 0; i < 16; ++i)
        soma = (int) ((juce::uint32) soma * 4u + (juce::uint32) volume (i));   // (2 bits por passo: cabe tudo)
    const int atual = proc.params.getRawParameterValue ("slicer_on")->load() > 0.5f ? proc.getSlicerPasso() : -1;
    if (soma != visto || atual != atualVisto)
    {
        visto = soma;
        atualVisto = atual;
        repaint();
    }
}

BarraWah::BarraWah (BactoneProcessor& p) : proc (p)
{
    setTooltip (T ("O filtro a mexer-se com a guitarra. Toca com força: se a marca não chega à zona clara, sobe a Sensibilidade; se fica sempre encostada ao fim, desce-a."));
}

void BarraWah::refresh()
{
    const float nova = proc.params.getRawParameterValue ("awah_on")->load() > 0.5f ? proc.getWahAbertura() : -1.0f;
    const auto t = juce::Time::getMillisecondCounter();
    float m = nova < 0.0f ? 0.0f : marca;
    if (nova >= m)
    {
        m = juce::jmax (0.0f, nova);
        marcaDesde = t;
    }
    else if (t - marcaDesde > 1200)   // a marca fica 1,2 s e depois desce
        m = juce::jmax (nova, m - 0.02f);
    if (std::abs (nova - agora) > 0.004f || std::abs (m - marca) > 0.004f)
    {
        agora = nova;
        marca = m;
        repaint();
    }
}

void BarraWah::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto f = letra (juce::jmax (10.0f, 12.0f * k), 500);
    const auto a = T ("Fechado"), b = T ("Aberto");
    g.setFont (f);
    g.setColour (mut);
    g.drawText (a, r.removeFromLeft (juce::GlyphArrangement::getStringWidth (f, a) + 10.0f * k), juce::Justification::centredLeft, false);
    g.drawText (b, r.removeFromRight (juce::GlyphArrangement::getStringWidth (f, b) + 10.0f * k), juce::Justification::centredRight, false);
    const auto calha = r.withSizeKeepingCentre (r.getWidth(), 8.0f * k);
    g.setColour (trk);
    g.fillRoundedRectangle (calha, 4.0f * k);
    // A zona boa para as palhetadas fortes: de 70 a 97 % do curso.
    g.setColour (colours::ac.withAlpha (0.28f));
    g.fillRect (calha.withX (calha.getX() + calha.getWidth() * 0.70f).withWidth (calha.getWidth() * 0.27f));
    if (agora < 0.0f)
        return;
    g.setColour (colours::ac);
    g.fillRoundedRectangle (calha.withWidth (juce::jmax (8.0f * k, calha.getWidth() * juce::jlimit (0.0f, 1.0f, agora))), 4.0f * k);
    g.setColour (tx2);
    g.fillRect (juce::Rectangle<float> (3.0f * k, 16.0f * k).withCentre ({ calha.getX() + calha.getWidth() * juce::jlimit (0.0f, 1.0f, marca), calha.getCentreY() }));
}

CurvaViva::CurvaViva (BactoneProcessor& p) : proc (p), som ((size_t) fx::EscutaEq::tamanho, 0.0f)
{
    visto.fill (-100.0f);
    atual = leitura();
    proc.escutaEq.querem = true;
    setTooltip (T ("Arrasta um ponto: para os lados muda a frequência, para cima e para baixo o ganho. A roda do rato muda a largura dos médios. Dois toques repõem o ponto. Por trás, o som que entra no EQ e o que sai."));
}

CurvaViva::~CurvaViva() { proc.escutaEq.querem = false; }

const std::array<CurvaViva::Ponto, 6>& CurvaViva::pontos()
{
    static const std::array<Ponto, 6> lista { { { "peq_hp", nullptr, nullptr }, { "peq_low_freq", "peq_low_gain", nullptr }, { "peq_mid_freq", "peq_mid_gain", "peq_mid_q" },
                                                { "peq_mid2_freq", "peq_mid2_gain", "peq_mid2_q" }, { "peq_high_freq", "peq_high_gain", nullptr }, { "peq_lp", nullptr, nullptr } } };
    return lista;
}

fx::ParametricEq::Settings CurvaViva::leitura() const
{
    auto v = [this] (const char* id) { return proc.params.getRawParameterValue (id)->load(); };
    fx::ParametricEq::Settings s;
    s.hpHz = v ("peq_hp"); s.lowHz = v ("peq_low_freq"); s.lowDb = v ("peq_low_gain");
    s.midHz = v ("peq_mid_freq"); s.midDb = v ("peq_mid_gain"); s.midQ = v ("peq_mid_q");
    s.mid2Hz = v ("peq_mid2_freq"); s.mid2Db = v ("peq_mid2_gain"); s.mid2Q = v ("peq_mid2_q");
    s.highHz = v ("peq_high_freq"); s.highDb = v ("peq_high_gain"); s.lpHz = v ("peq_lp");
    s.corte24 = v ("peq_24db") > 0.5f ? 1.0f : 0.0f; s.midDin = v ("peq_mid_din") * 0.01f; s.mid2Din = v ("peq_mid2_din") * 0.01f;
    s.inclinaDb = v ("peq_inclina"); s.nivelDb = v ("peq_level");
    return s;
}

juce::Rectangle<float> CurvaViva::area() const { return getLocalBounds().toFloat().reduced (1.0f); }
float CurvaViva::xDe (double hz) const { const auto a = area(); return a.getX() + a.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0)); }
double CurvaViva::hzDe (float x) const { const auto a = area(); return 20.0 * std::pow (1000.0, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth())); }
float CurvaViva::yDe (double db) const { const auto a = area(); return a.getCentreY() - (float) (juce::jlimit (-18.0, 18.0, db) / 18.0) * a.getHeight() * 0.5f; }

juce::Point<float> CurvaViva::pontoDe (int i) const
{
    const auto& p = pontos()[(size_t) i];
    const float folga = 9.0f * k;
    const double db = p.ganho != nullptr ? proc.params.getRawParameterValue (p.ganho)->load() : -13.0;   // (os dois cortes ficam em baixo: não tapam os outros)
    return { juce::jlimit (area().getX() + folga, area().getRight() - folga, xDe (proc.params.getRawParameterValue (p.freq)->load())), yDe (db) };
}

int CurvaViva::qualPonto (juce::Point<float> onde) const
{
    int melhor = -1;
    float perto = 26.0f * k;
    for (int i = 0; i < 6; ++i)
        if (const float d = pontoDe (i).getDistanceFrom (onde); d < perto)
        {
            perto = d;
            melhor = i;
        }
    return melhor;
}

void CurvaViva::escreve (const char* id, float valor)
{
    if (auto* q = proc.params.getParameter (id))
        q->setValueNotifyingHost (q->convertTo0to1 (valor));
}

void CurvaViva::mouseDown (const juce::MouseEvent& e)
{
    pegado = locked ? -1 : qualPonto (e.position);
    if (pegado < 0)
        return;
    for (const char* id : { pontos()[(size_t) pegado].freq, pontos()[(size_t) pegado].ganho })
        if (id != nullptr)
            proc.params.getParameter (id)->beginChangeGesture();
    repaint();
}

void CurvaViva::mouseDrag (const juce::MouseEvent& e)
{
    if (pegado < 0 || e.getDistanceFromDragStart() < 3)
        return;
    const auto& p = pontos()[(size_t) pegado];
    const auto faixa = proc.params.getParameterRange (p.freq);
    escreve (p.freq, juce::jlimit (faixa.start, faixa.end, (float) hzDe (e.position.x)));
    if (p.ganho != nullptr)
    {
        const float db = (area().getCentreY() - e.position.y) / (area().getHeight() * 0.5f) * 18.0f;
        escreve (p.ganho, std::abs (db) < 0.5f ? 0.0f : juce::jlimit (-15.0f, 15.0f, db));   // prende nos 0 dB
    }
}

void CurvaViva::mouseUp (const juce::MouseEvent&)
{
    if (pegado >= 0)
        for (const char* id : { pontos()[(size_t) pegado].freq, pontos()[(size_t) pegado].ganho })
            if (id != nullptr)
                proc.params.getParameter (id)->endChangeGesture();
    pegado = -1;
    repaint();
}

void CurvaViva::mouseMove (const juce::MouseEvent& e)
{
    if (const int i = locked ? -1 : qualPonto (e.position); i != porCima)
    {
        porCima = i;
        setMouseCursor (i >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void CurvaViva::mouseExit (const juce::MouseEvent&) { porCima = -1; repaint(); }

void CurvaViva::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = locked ? -1 : qualPonto (e.position); i >= 0)
    {
        const auto& p = pontos()[(size_t) i];
        auto* q = proc.params.getParameter (p.ganho != nullptr ? p.ganho : p.freq);
        q->beginChangeGesture();
        q->setValueNotifyingHost (q->getDefaultValue());
        q->endChangeGesture();
    }
}

void CurvaViva::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = locked ? -1 : qualPonto (e.position);
    if (i < 0 || pontos()[(size_t) i].q == nullptr)
        return;
    auto* q = proc.params.getParameter (pontos()[(size_t) i].q);
    q->beginChangeGesture();
    q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, q->getValue() + w.deltaY * 0.15f));
    q->endChangeGesture();
}

void CurvaViva::procuraAspereza()
{
    procura = ! procura;
    acha.comeca();
    recadoAte = 0;
    repaint();
}

void CurvaViva::refresh()
{
    const auto s = leitura();
    const bool on = proc.params.getRawParameterValue ("peq_on")->load() > 0.5f;
    bool mudou = std::memcmp (&s, &atual, sizeof (s)) != 0 || on != ligado;
    atual = s;
    ligado = on;
    for (int i = 0; i < 2; ++i)
    {
        const bool din = (i == 0 ? s.midDin : s.mid2Din) > 0.0f;
        const float a = din && on ? proc.getEqAtua (i) : 0.0f;
        mudou = mudou || std::abs (a - atua[(size_t) i]) > 0.01f;
        atua[(size_t) i] = a;
    }
    const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
    if (const auto p = proc.escutaEq.le (som.data()); p != lido)
    {
        // A janela da procura só conta com som quase todo novo (senão a mesma nota contava muitas vezes).
        const bool cheia = p - ultimaProcura >= (juce::uint32) fx::EscutaEq::tamanho * 9 / 10;
        lido = p;
        espectro.analisa (som.data(), sr, novo);
        for (size_t b = 0; b < visto.size(); ++b)
        {
            const float antes = visto[b];
            visto[b] = novo[b] > antes ? novo[b] : juce::jmax (novo[b], antes - 1.6f);   // sobe logo e desce devagar
            mudou = mudou || std::abs (visto[b] - antes) > 0.3f;
        }
        if (procura && cheia)
        {
            ultimaProcura = p;
            acha.junta (novo);
            if (acha.feito() >= 1.0f)
            {
                procura = false;
                const auto r = acha.resultado();
                if (r.ha)
                    proc.poeCorteDeAspereza (r);
                recado = r.ha ? T ("Corte posto a {n} Hz").replace ("{n}", juce::String (juce::roundToInt (r.hz / 10.0f) * 10)) : T ("Nada a tirar: os agudos estão lisos");
                recadoAte = juce::Time::getMillisecondCounter() + 5000;
            }
            mudou = true;
        }
    }
    if (recadoAte != 0 && juce::Time::getMillisecondCounter() > recadoAte)
    {
        recadoAte = 0;
        mudou = true;
    }
    if (mudou)
        repaint();
}

void CurvaViva::paint (juce::Graphics& g)
{
    const auto a = area();
    const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
    g.setColour (fundo2);
    g.fillRoundedRectangle (a, 6.0f * k);
    juce::Graphics::ScopedSaveState guarda (g);
    juce::Path molde;
    molde.addRoundedRectangle (a, 6.0f * k);
    g.reduceClipRegion (molde);
    // As linhas: 100 Hz, 1 e 10 kHz e os 0 dB.
    g.setColour (trk.withAlpha (0.8f));
    for (const double hz : { 100.0, 1000.0, 10000.0 })
        g.fillRect (juce::Rectangle<float> (xDe (hz), a.getY(), 1.0f, a.getHeight()));
    g.fillRect (juce::Rectangle<float> (a.getX(), yDe (0.0), a.getWidth(), 1.0f));

    g.setFont (letra (juce::jmax (8.5f, 9.5f * k), 500));
    g.setColour (mut.withAlpha (0.8f));
    for (const auto& [hz, nome] : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
        g.drawText (nome, juce::Rectangle<float> (xDe (hz) + 3.0f * k, a.getBottom() - 14.0f * k, 30.0f * k, 12.0f * k), juce::Justification::centredLeft, false);

    // Os sinos dinâmicos estão agora onde a guitarra os pôs.
    auto agora = atual;
    agora.midDb *= 1.0f - agora.midDin + agora.midDin * atua[0];
    agora.mid2Db *= 1.0f - agora.mid2Din + agora.mid2Din * atua[1];

    // O som: o que entra (apagado) e o que sai (na cor de destaque). De −84 a −12 dB, com 3 dB por oitava para uma guitarra ficar direita.
    auto yDoSom = [&] (double db, double hz) { return juce::jmap ((float) juce::jlimit (0.0, 1.0, (db + 3.0 * std::log2 (hz / 1000.0) + 84.0) / 72.0), a.getBottom(), a.getY()); };
    if (*std::max_element (visto.begin(), visto.end()) > -80.0f)
        for (const bool sai : { false, true })
        {
            if (sai && ! ligado)
                break;
            juce::Path p;
            p.startNewSubPath (a.getX(), a.getBottom());
            for (int b = 0; b < fx::EspectroEq::bandas; ++b)
            {
                const double hz = fx::EspectroEq::hzDe (b);
                p.lineTo (xDe (hz), yDoSom (visto[(size_t) b] + (sai ? fx::ParametricEq::responseDb (sr, agora, hz) : 0.0), hz));
            }
            p.lineTo (a.getRight(), a.getBottom());
            p.closeSubPath();
            g.setColour (sai ? colours::ac.withAlpha (0.26f) : mut.withAlpha (0.20f));
            g.fillPath (p);
        }

    // A curva: onde pode chegar (fina, só com sinos dinâmicos) e onde está agora.
    auto curva = [&] (const fx::ParametricEq::Settings& s)
    {
        juce::Path p;
        for (float x = a.getX(); x <= a.getRight(); x += 2.0f)
        {
            const float y = yDe (fx::ParametricEq::responseDb (sr, s, hzDe (x)));
            x == a.getX() ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        return p;
    };
    if (atual.midDin > 0.0f || atual.mid2Din > 0.0f)
    {
        g.setColour (mut.withAlpha (0.7f));
        g.strokePath (curva (atual), juce::PathStrokeType (1.0f * k));
    }
    g.setColour (ligado ? colours::ac : mut);
    g.strokePath (curva (agora), juce::PathStrokeType (2.0f * k, juce::PathStrokeType::curved));

    const auto f = letra (juce::jmax (9.5f, 11.0f * k), 600);
    g.setFont (f);
    for (int i = 0; i < 6; ++i)
    {
        const auto c = pontoDe (i);
        const bool vivo = i == pegado || i == porCima;
        const float d = (vivo ? 17.0f : 14.0f) * k;
        const auto r = juce::Rectangle<float> (d, d).withCentre (c);
        g.setColour (fundo2);
        g.fillEllipse (r);
        g.setColour (ligado ? (vivo ? tx2 : colours::ac) : mut);
        g.drawEllipse (r.reduced (0.75f * k), 1.5f * k);
        g.setFont (letra (juce::jmax (8.0f, 9.0f * k), 700));
        g.drawText (juce::String (i + 1), r, juce::Justification::centred, false);
    }
    // Em cima: o ponto em que se mexe, a procura, ou o recado.
    juce::String linha;
    if (procura)
        linha = T ("Toca durante uns segundos…") + " " + juce::String (juce::roundToInt (acha.feito() * 100.0f)) + " %";
    else if (recadoAte != 0)
        linha = recado;
    else if (const int i = pegado >= 0 ? pegado : porCima; i >= 0)
    {
        const auto& p = pontos()[(size_t) i];
        const float hz = proc.params.getRawParameterValue (p.freq)->load();
        linha = hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
        if (p.ganho != nullptr)
        {
            const float db = proc.params.getRawParameterValue (p.ganho)->load();
            linha << "   " << (db > 0.0f ? "+" : "") << juce::String (db, 1) << " dB";
        }
        if (p.q != nullptr)
            linha << "   Q " << juce::String (proc.params.getRawParameterValue (p.q)->load(), 1);
    }
    if (linha.isNotEmpty())
    {
        g.setFont (f);
        const float w = juce::GlyphArrangement::getStringWidth (f, linha) + 14.0f * k;
        const auto r = juce::Rectangle<float> (w, 18.0f * k).withCentre ({ a.getCentreX(), a.getY() + 12.0f * k });
        g.setColour (fundo2.withAlpha (0.9f));
        g.fillRoundedRectangle (r, 4.0f * k);
        g.setColour (tx2);
        g.drawText (linha, r, juce::Justification::centred, false);
    }
}

juce::Rectangle<float> PassosSlicer::caixa (int i) const
{
    // 16 colunas iguais, com um espaço maior a cada 4 (como no arpejador).
    const auto r = getLocalBounds().toFloat();
    const float gap = 3.0f * k, gapTempo = 8.0f * k, w = (r.getWidth() - 12.0f * gap - 3.0f * gapTempo) / 16.0f;
    return { r.getX() + (float) i * w + (float) (i - i / 4) * gap + (float) (i / 4) * gapTempo, r.getY(), w, r.getHeight() };
}

void PassosSlicer::paint (juce::Graphics& g)
{
    static constexpr float alturas[] { 1.0f, 0.55f, 0.28f, 0.0f };
    for (int i = 0; i < 16; ++i)
    {
        const auto r = caixa (i);
        g.setColour (trk);
        g.fillRoundedRectangle (r, 3.0f * k);
        const int v = volume (i);
        auto barra = r.reduced (3.0f * k);
        barra = barra.removeFromBottom (v == 3 ? 2.0f * k : barra.getHeight() * alturas[v]);
        g.setColour (v == 3 ? mut : colours::ac);
        g.fillRoundedRectangle (barra, 2.0f * k);
        if (i == atualVisto)
        {
            g.setColour (tx2);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f * k, 1.8f * k);
        }
    }
}

void PassosSlicer::mouseUp (const juce::MouseEvent& e)
{
    if (locked || ! getLocalBounds().contains (e.getPosition()))
        return;
    for (int i = 0; i < 16; ++i)
    {
        if (! caixa (i).expanded (2.0f * k, 0.0f).contains (e.position))
            continue;
        auto poe = [this] (const juce::String& pid, float v)
        {
            if (auto* q = proc.params.getParameter (pid))
            {
                q->beginChangeGesture();
                q->setValueNotifyingHost (q->convertTo0to1 (v));
                q->endChangeGesture();
            }
        };
        std::array<int, 16> agora {};
        for (int j = 0; j < 16; ++j)
            agora[(size_t) j] = volume (j);
        // De mudo passa a cheio, e daí vai descendo.
        agora[(size_t) i] = e.mods.isPopupMenu() ? 3 : (agora[(size_t) i] + 1) % 4;
        const bool era = proc.params.getRawParameterValue ("slicer_meu")->load() > 0.5f;
        for (int j = 0; j < 16; ++j)
            if (! era || j == i)
                poe ("slicer_p" + juce::String (j + 1), (float) agora[(size_t) j]);
        if (! era)
            poe ("slicer_meu", 1.0f);
        refresh();
        return;
    }
}

// --- Os medidores ao alto (21/12/2026) ---

void MedidorVertical::set (float agora, bool altoAgora)
{
    // Sobe logo e cai 1,2 dB por passo (como o Output); o pico fica 1,5 s e depois cai devagar.
    db = juce::jmax (agora, db - 1.2f);
    const auto t = juce::Time::getMillisecondCounter();
    if (db >= picoDb)
    {
        picoDb = db;
        picoEm = t;
    }
    else if (t - picoEm > 1500)
        picoDb = juce::jmax (db, picoDb - 0.6f);
    const auto texto = picoDb <= -60.0f ? juce::String::fromUTF8 ("—") : juce::String (picoDb, 1);
    // Só se repinta quando a barra, o risco do pico, o número ou o aviso mudam.
    const float h = (float) juce::jmax (1, getHeight());
    const int novoPx = juce::roundToInt (h * 2.0f * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f));
    const int novoPico = juce::roundToInt (h * juce::jlimit (0.0f, 1.0f, (picoDb + 60.0f) / 60.0f));
    if (novoPx != px || novoPico != pxPico || texto != textoPico || altoAgora != alto)
    {
        px = novoPx;
        pxPico = novoPico;
        textoPico = texto;
        alto = altoAgora;
        repaint();
    }
}

void MedidorVertical::paint (juce::Graphics& g)
{
    using namespace colours;
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r, 8.0f);
    const float w = r.getWidth();
    const float margem = juce::jlimit (6.0f, 9.0f, w * 0.15f);   // (v1.06) nada encostado à borda do cartão
    // O pico em cima, numa caixa escura.
    const auto caixa = juce::Rectangle<float> (margem, margem, w - 2.0f * margem, 24.0f);
    g.setColour (fundo);
    g.fillRoundedRectangle (caixa, 4.0f);
    // (v1.09) Verde quando o pico está na zona certa: é o que se procura ao acertar o ganho da placa e o Output.
    g.setColour (picoDb > -3.0f ? legivel (lead, fundo) : picoDb > zonaAte ? legivel (warn, fundo) : picoDb >= zonaDe ? legivel (on, fundo) : tx2);
    g.setFont (letra (13.0f, 700));
    g.drawFittedText (textoPico, caixa.toNearestInt(), juce::Justification::centred, 1, 0.6f);
    // O nome em baixo: IN / OUT (vermelho quando satura).
    const auto nomeArea = juce::Rectangle<float> (0.0f, r.getBottom() - margem - 17.0f, w, 17.0f);
    g.setColour (alto ? lead : mut);
    g.setFont (letra (12.0f, 700));
    g.drawFittedText (daEntrada ? "IN" : "OUT", nomeArea.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    // A barra (do lado de fora da janela) e a escala por dentro.
    const float topo = caixa.getBottom() + 14.0f, baixo = nomeArea.getY() - 11.0f;
    if (baixo - topo < 40.0f)
        return;
    const float wBarra = juce::jlimit (8.0f, 13.0f, w * 0.21f);
    const float xBarra = daEntrada ? margem : w - margem - wBarra;
    auto yDe = [&] (float d) { return baixo - (baixo - topo) * juce::jlimit (0.0f, 1.0f, (d + 60.0f) / 60.0f); };
    const auto trilho = juce::Rectangle<float> (xBarra, topo, wBarra, baixo - topo);
    g.setColour (trk);
    g.fillRoundedRectangle (trilho, 3.0f);
    // (v1.09, o utilizador: «onde devem bater os máximos?») A zona certa para os picos, marcada no trilho e com um traço do lado da escala.
    const auto zonaCerta = juce::Rectangle<float> (xBarra, yDe (zonaAte), wBarra, yDe (zonaDe) - yDe (zonaAte));
    g.setColour (on.withAlpha (ambienteClaro() ? 0.38f : 0.28f));
    g.fillRect (zonaCerta);
    // Verde até ao cimo da zona, amarelo até -3, vermelho por cima (cada bocado só até onde chega o nível).
    const float yNivel = yDe (db);
    for (const auto& [de, ate, cor] : { std::tuple<float, float, juce::Colour> { -60.0f, zonaAte, on }, { zonaAte, -3.0f, warn }, { -3.0f, 0.0f, lead } })
    {
        const float yA = juce::jmax (yDe (ate), yNivel), yB = yDe (de);
        if (yA < yB)
        {
            g.setColour (cor);
            g.fillRect (juce::Rectangle<float> (xBarra, yA, wBarra, yB - yA));
        }
    }
    if (picoDb > -60.0f)
    {
        g.setColour (tx2);
        g.fillRect (juce::Rectangle<float> (xBarra - 1.0f, yDe (picoDb) - 1.0f, wBarra + 2.0f, 2.0f));
    }
    {
        // O traço da zona, à frente da barra: vê-se também com o nível por cima dela.
        const float x = daEntrada ? xBarra + wBarra + 1.5f : xBarra - 3.5f;
        g.setColour (on);
        g.fillRoundedRectangle (juce::Rectangle<float> (x, zonaCerta.getY(), 2.0f, zonaCerta.getHeight()), 1.0f);
    }
    // A escala: primeiro os dois números da zona; dos outros, os que couberem sem se tocarem (pelo menos 13 px entre eles).
    g.setFont (letra (11.0f, 600));
    std::array<float, 9> postos {};
    size_t quantos = 0;
    for (const float d : { zonaAte, zonaDe, 0.0f, -3.0f, -18.0f, -24.0f, -36.0f, -48.0f, -60.0f })
    {
        const float y = yDe (d);
        if (std::any_of (postos.begin(), postos.begin() + (std::ptrdiff_t) quantos, [y] (float p) { return std::abs (p - y) < 13.0f; }))
            continue;
        postos[quantos++] = y;
        const bool daZona = d == zonaDe || d == zonaAte;
        if (! daZona)
        {
            g.setColour (mut.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (daEntrada ? xBarra + wBarra + 2.0f : xBarra - 5.0f, y - 0.5f, 3.0f, 1.0f));
        }
        g.setColour (daZona ? legivel (on, sup) : mut);
        const auto zona = daEntrada ? juce::Rectangle<float> (xBarra + wBarra + 6.0f, y - 7.0f, w - margem - (xBarra + wBarra + 6.0f), 14.0f)
                                    : juce::Rectangle<float> (margem, y - 7.0f, xBarra - 6.0f - margem, 14.0f);
        g.drawFittedText (juce::String ((int) d), zona.toNearestInt(), daEntrada ? juce::Justification::centredRight : juce::Justification::centredLeft, 1, 0.6f);
    }
}

void PilulaTexto::paint (juce::Graphics& g)
{
    if (soToque)
        return;
    // (v0.88, o Grafite) Lisa: contorno fino e cantos de 6; a escolhida com o contorno e o texto na cor de
    // destaque; o LIGADO / DESLIGADO é uma pílula redonda, verde quando ligado; um botão a sério (o HOLD)
    // tem o fundo um tom acima e o ponto aceso quando está ligado.
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float k = px / 13.0f;
    const float raio = comLed && ! botao ? r.getHeight() * 0.5f : juce::jmin (6.0f * juce::jmax (1.0f, k), r.getHeight() * 0.5f);
    const auto f = letra (px, juce::jmin (peso, 600));
    if (botao)
    {
        g.setColour (carregada ? up2 : up);
        g.fillRoundedRectangle (r, raio);
        g.setColour (escolhida ? ac : borda);
        g.drawRoundedRectangle (r, raio, 1.0f);
        auto dentro = r.reduced (12.0f * k, 0.0f);
        const auto led = dentro.removeFromLeft (8.0f * k).withSizeKeepingCentre (8.0f * k, 8.0f * k);
        g.setColour (escolhida ? ac : borda2);
        g.fillEllipse (led);
        dentro.removeFromLeft (8.0f * k);
        g.setColour (escolhida ? tx2 : tx);
        g.setFont (f);
        g.drawFittedText (misto (mostrado()), dentro.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        return;
    }
    if (ligada)
    {
        g.setColour (sup.interpolatedWith (colours::on, 0.14f));
        g.fillRoundedRectangle (r, raio);
    }
    else if (carregada || ! comLed)
    {
        // (v1.05) Um tom acima do painel, para se ver que é um botão.
        g.setColour (carregada ? up2 : up);
        g.fillRoundedRectangle (r, raio);
    }
    g.setColour (ligada ? colours::on.withAlpha (0.45f) : escolhida ? ac : borda2);
    g.drawRoundedRectangle (r, raio, 1.0f);
    auto dentro = r.reduced (12.0f * k, 0.0f);
    if (comLed)
    {
        const auto led = dentro.removeFromLeft (7.0f * k).withSizeKeepingCentre (7.0f * k, 7.0f * k);
        g.setColour (ligada ? colours::on : mut);
        g.fillEllipse (led);
        dentro.removeFromLeft (7.0f * k);
    }
    g.setColour (ligada ? legivel (colours::on, sup) : escolhida ? ac2 : fraca || comLed ? mut : tx2);
    g.setFont (f);
    g.drawFittedText (comLed ? mostrado() : misto (mostrado()), dentro.toNearestInt(), comLed ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.8f);
}

void PilulaTexto::mouseUp (const juce::MouseEvent& e)
{
    const bool clique = carregada && getLocalBounds().contains (e.getPosition());
    carregada = false;
    repaint();
    if (soToque && getParentComponent() != nullptr)
        getParentComponent()->repaint (getBounds());
    if (clique && onClick != nullptr)
        onClick();
}

// --- Os botões grandes do Looper ---

void BotaoLooper::set (Icone i, const juce::String& s, juce::Colour c, bool acesoAgora, bool ativoAgora)
{
    if (i == icone && s == sub && c == cor && acesoAgora == aceso && ativoAgora == ativo)
        return;
    icone = i;
    sub = s;
    cor = c;
    aceso = acesoAgora;
    ativo = ativoAgora;
    repaint();
}

void BotaoLooper::paint (juce::Graphics& g)
{
    // (v0.83, a L3.4) Um botão redondo grande com o ícone; por baixo o nome e o que faz agora.
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    const float hTexto = juce::jmin (r.getHeight() * 0.3f, 34.0f * k);
    const float d = juce::jmax (10.0f, juce::jmin (r.getWidth(), r.getHeight() - hTexto) - 4.0f);
    const auto disco = juce::Rectangle<float> (d, d).withCentre ({ r.getCentreX(), r.getY() + 2.0f + d * 0.5f });
    // A cor da ação, sempre legível por cima do cartão (no Alumínio escurece).
    const auto corLida = legivel (cor, sup);
    g.setColour (aceso ? cor : carregado ? cor.withAlpha (0.25f) : juce::Colour (0xff15171a).withAlpha (0.85f));
    g.fillEllipse (disco);
    if (! aceso && ativo)
    {
        g.setColour (cor.withAlpha (0.10f));
        g.fillEllipse (disco.reduced (2.0f * k));
    }
    g.setColour (! ativo ? borda2 : aceso ? cor.darker (0.25f) : corLida);
    g.drawEllipse (disco.reduced (1.0f), ativo ? 2.5f * k : 1.5f);
    if (learning)
    {
        const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
        g.setColour (warn.withAlpha (blink ? 0.95f : 0.35f));
        g.drawEllipse (disco.expanded (2.0f), 3.0f);
    }
    else if (learned)
    {
        g.setColour (clean.brighter (0.3f));
        g.fillEllipse (juce::Rectangle<float> (8.0f * k, 8.0f * k).withCentre ({ disco.getRight() - d * 0.12f, disco.getY() + d * 0.12f }));
    }
    const auto tinta = ! ativo ? mut : aceso ? inkFor (cor) : corLida;
    const auto zonaIcone = disco.withSizeKeepingCentre (d * 0.36f, d * 0.36f);
    auto dentro = juce::Rectangle<float> (r.getX(), disco.getBottom() + 4.0f * k, r.getWidth(), juce::jmax (0.0f, r.getBottom() - disco.getBottom() - 4.0f * k));
    g.setColour (tinta);
    {
        juce::Path p;
        const auto z = zonaIcone;
        switch (icone)
        {
            case Icone::gravar: g.fillEllipse (z.reduced (z.getWidth() * 0.15f)); break;
            case Icone::tocar:
                p.addTriangle (z.getX() + z.getWidth() * 0.18f, z.getY() + z.getHeight() * 0.08f, z.getX() + z.getWidth() * 0.18f, z.getBottom() - z.getHeight() * 0.08f,
                               z.getRight() - z.getWidth() * 0.06f, z.getCentreY());
                g.fillPath (p);
                break;
            case Icone::parar: g.fillRoundedRectangle (z.reduced (z.getWidth() * 0.14f), 3.0f * k); break;
            case Icone::desfazer:
            {
                // Uma seta curva para trás.
                const auto c = z.getCentre().translated (0.0f, z.getHeight() * 0.08f);
                const float ra = z.getWidth() * 0.34f;
                p.addCentredArc (c.x, c.y, ra, ra, 0.0f, juce::degreesToRadians (-80.0f), juce::degreesToRadians (110.0f), true);
                g.strokePath (p, juce::PathStrokeType (juce::jmax (2.0f, z.getWidth() * 0.12f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                const auto ponta = c + juce::Point<float> (std::sin (juce::degreesToRadians (-80.0f)), -std::cos (juce::degreesToRadians (-80.0f))) * ra;
                juce::Path seta;
                const float t = z.getWidth() * 0.26f;
                seta.addTriangle (ponta.x - t * 0.7f, ponta.y, ponta.x + t * 0.35f, ponta.y - t * 0.6f, ponta.x + t * 0.35f, ponta.y + t * 0.6f);
                g.fillPath (seta);
                break;
            }
            case Icone::apagar:
            {
                // Um caixote: a tampa e o corpo.
                const float w = z.getWidth();
                g.fillRoundedRectangle (juce::Rectangle<float> (z.getX() + w * 0.12f, z.getY() + w * 0.12f, w * 0.76f, w * 0.1f), w * 0.04f);
                g.fillRect (juce::Rectangle<float> (z.getCentreX() - w * 0.1f, z.getY() + w * 0.04f, w * 0.2f, w * 0.1f));
                juce::Path corpo;
                corpo.addRoundedRectangle (z.getX() + w * 0.2f, z.getY() + w * 0.28f, w * 0.6f, w * 0.66f, w * 0.06f);
                g.fillPath (corpo);
                break;
            }
        }
    }
    g.setColour (! ativo ? mut : corLida);
    g.setFont (letra (12.0f * k, 800));
    g.drawFittedText (upper (T (titulo)), dentro.removeFromTop (juce::jmin (dentro.getHeight(), 16.0f * k)).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    g.setFont (letra (10.5f * k, 600));
    g.setColour (! ativo ? mut : tx);
    g.drawFittedText (T (sub), dentro.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void BotaoLooper::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && ! e.source.isTouch())
    {
        if (onRightClick != nullptr)
            onRightClick (this);
        return;
    }
    if (! ativo)
        return;
    carregado = true;
    repaint();
    if (onCarrega != nullptr)
        onCarrega();   // logo ao carregar
}

void BotaoLooper::mouseUp (const juce::MouseEvent&)
{
    carregado = false;
    repaint();
}

// --- O botão do Looper no rodapé (v0.83) ---

void RodapeLooper::set (int e, float p, float d, const std::array<float, 24>& pk, bool ab)
{
    if (e == estado && std::abs (p - pos) < 0.25f && std::abs (d - dur) < 0.25f && pk == picos && ab == aberto)
        return;
    estado = e;
    pos = p;
    dur = d;
    picos = pk;
    aberto = ab;
    repaint();
}

void RodapeLooper::paint (juce::Graphics& g)
{
    // (v0.88, o Grafite) Uma caixa lisa como os botões da barra: o disco com o ícone, «Looper», a forma de
    // onda pequena e o tempo. Aberto na gaveta, o contorno na cor de destaque.
    using Estado = loop::Looper::State;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float k = juce::jlimit (0.7f, 1.3f, r.getHeight() / 40.0f);
    const auto azul = legivel (ac, sup);
    g.setColour (aberto ? up : sup);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (aberto ? azul : borda);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    auto a = r.reduced (10.0f * k, 4.0f * k);
    // O disco com o ícone.
    const float d = juce::jmin (a.getHeight(), 24.0f * k);
    auto disco = a.removeFromLeft (d).withSizeKeepingCentre (d, d);
    const bool grava = estado == (int) Estado::recording || estado == (int) Estado::overdubbing;
    const bool toca = estado == (int) Estado::playing;
    const auto corIcone = grava ? juce::Colour (0xffff6b6b) : toca ? azul : tx2;
    g.setColour (corIcone);
    g.drawEllipse (disco.reduced (1.0f), 1.3f);
    {
        const auto z = disco.withSizeKeepingCentre (d * 0.38f, d * 0.38f);
        if (grava)
            g.fillEllipse (z);
        else if (toca)
        {
            g.fillRect (z.withWidth (z.getWidth() * 0.35f));
            g.fillRect (z.withTrimmedLeft (z.getWidth() * 0.65f));
        }
        else
        {
            juce::Path p;
            p.addTriangle (z.getX() + z.getWidth() * 0.2f, z.getY(), z.getX() + z.getWidth() * 0.2f, z.getBottom(), z.getRight() + z.getWidth() * 0.05f, z.getCentreY());
            g.fillPath (p);
        }
    }
    a.removeFromLeft (10.0f * k);
    const auto f = letra (juce::jmax (12.0f, 15.0f * k), 500);
    const float wNome = juce::GlyphArrangement::getStringWidth (f, "Looper") + 4.0f;
    g.setColour (tx2);
    g.setFont (f);
    g.drawText ("Looper", a.removeFromLeft (wNome), juce::Justification::centredLeft, false);
    a.removeFromLeft (10.0f * k);
    // O tempo à direita.
    const int t = juce::roundToInt (std::floor (estado == (int) Estado::recording ? dur : pos));
    const auto tempo = juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
    g.setFont (letra (12.5f * k, 500));
    const float wTempo = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), "00:00") + 4.0f;
    g.setColour (mut);
    g.drawText (estado == (int) Estado::empty ? juce::String ("0:00") : tempo, a.removeFromRight (wTempo), juce::Justification::centredRight, false);
    a.removeFromRight (8.0f * k);
    // A forma de onda pequena (vazio: uma linha de pontos baixos).
    if (a.getWidth() > 20.0f)
    {
        const int n = (int) picos.size();
        const float passo = a.getWidth() / (float) n, wb = juce::jmax (1.5f, passo * 0.55f);
        const float frac = estado == (int) Estado::recording ? 1.0f : dur > 0.0f ? pos / dur : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float h = juce::jmax (2.0f, a.getHeight() * 0.8f * juce::jmin (1.0f, std::sqrt (picos[(size_t) i]) * 1.1f));
            const bool tocado = (toca || grava) && ((float) i + 0.5f) / (float) n <= frac;
            g.setColour (estado == (int) Estado::empty ? trk : tocado ? azul : mut.withAlpha (0.6f));
            g.fillRoundedRectangle (juce::Rectangle<float> (a.getX() + passo * (float) i, a.getCentreY() - h * 0.5f, wb, h), wb * 0.5f);
        }
    }
}

void RodapeLooper::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasDraggedSinceMouseDown() && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
        onClick();
}

// --- O misturador da backing track (v1.08) ---

static constexpr float velocidadesDaTrack[] { 100.0f, 75.0f, 50.0f };

FaixaTrack::Medidas FaixaTrack::medidas() const
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    Medidas m;
    m.k = juce::jlimit (0.7f, 1.3f, r.getHeight() / 40.0f);
    auto a = r.reduced (10.0f * m.k, 4.0f * m.k);
    const float d = juce::jmin (a.getHeight(), 24.0f * m.k);
    m.play = a.removeFromLeft (d).withSizeKeepingCentre (d, d);
    a.removeFromLeft (10.0f * m.k);
    // O A–B e a velocidade (v1.09) têm sempre lugar. As legendas e os valores têm a largura do que dizem; o nome fica com um terço do
    // resto, se os dois trilhos ficarem com espaço (numa janela pequena sai, e numa ainda mais pequena saem os valores), e os trilhos
    // dividem o que sobra a meias.
    const auto f = letra (juce::jmax (11.0f, 13.5f * m.k), 500);
    const auto larg = [&f] (const juce::String& t) { return juce::GlyphArrangement::getStringWidth (f, t); };
    const float wRepete = larg (juce::String::fromUTF8 ("A–B")) + 14.0f * m.k, wVel = larg ("100%") + 12.0f * m.k, hBotao = juce::jmin (a.getHeight(), 24.0f * m.k);
    const float botoes = wRepete + wVel + 14.0f * m.k;
    float wLegenda[2], wValor[2], fixo = 0.0f;
    const auto conta = [&] (bool comValores)
    {
        fixo = 0.0f;
        for (int i = 0; i < 2; ++i)
        {
            wLegenda[i] = larg (i == 0 ? "Guitar" : "Track") + 6.0f * m.k;
            wValor[i] = comValores ? larg (i == 0 ? "-40.0 dB" : "100%") + 2.0f * m.k : 0.0f;
            fixo += wLegenda[i] + wValor[i] + (comValores ? 16.0f : 10.0f) * m.k;
        }
    };
    conta (true);
    if ((a.getWidth() - botoes - fixo) * 0.5f < 36.0f)
        conta (false);
    const float livre = a.getWidth() - botoes - fixo, wNome = juce::jmin (livre / 2.6f, 170.0f * m.k);
    if ((livre - wNome) * 0.5f >= 50.0f * m.k && wNome >= 50.0f * m.k)
        m.nome = a.removeFromLeft (wNome);
    a.removeFromLeft (m.nome.isEmpty() ? 0.0f : 8.0f * m.k);
    m.repete = a.removeFromLeft (wRepete).withSizeKeepingCentre (wRepete, hBotao);
    a.removeFromLeft (6.0f * m.k);
    m.velocidade = a.removeFromLeft (wVel).withSizeKeepingCentre (wVel, hBotao);
    const float wTrilho = juce::jmax (0.0f, (a.getWidth() - fixo) * 0.5f);
    for (int i = 0; i < 2; ++i)
    {
        a.removeFromLeft (10.0f * m.k);
        m.legenda[i] = a.removeFromLeft (wLegenda[i]);
        m.trilho[i] = a.removeFromLeft (wTrilho);
        if (wValor[i] > 0.0f)
            a.removeFromLeft (6.0f * m.k);
        m.valor[i] = a.removeFromLeft (wValor[i]);
    }
    return m;
}

juce::Rectangle<float> FaixaTrack::areaRepete() const { return medidas().repete; }
juce::Rectangle<float> FaixaTrack::areaVelocidade() const { return medidas().velocidade; }

void FaixaTrack::setTempo (int r, double a, double b, double p, double dura, float v)
{
    // Em centésimos da track: chega para a linha por baixo do nome, e só se pinta quando ela anda.
    const auto parte = [dura] (double s) { return dura > 0.0 ? (float) (std::round (200.0 * juce::jlimit (0.0, 1.0, s / dura)) / 200.0) : 0.0f; };
    const float na = parte (a), nb = parte (b), np = parte (p);
    if (r == repete && na == dePos && nb == aPos && np == pos && v == velocidade)
        return;
    repete = r;
    dePos = na;
    aPos = nb;
    pos = np;
    velocidade = v;
    repaint();
}

juce::String FaixaTrack::idEm (juce::Point<float> p) const
{
    const auto m = medidas();
    if (m.repete.expanded (3.0f, getHeight() * 0.5f).contains (p))
        return "track_repete";
    if (m.velocidade.expanded (3.0f, getHeight() * 0.5f).contains (p))
        return "track_vel";
    const int qual = faderEm (p);
    return qual == 0 ? "saida" : qual == 1 ? "track_vol" : "track_toca";
}

juce::Rectangle<float> FaixaTrack::areaPlay() const { return medidas().play; }
juce::Rectangle<float> FaixaTrack::areaNome() const { return medidas().nome; }
juce::Rectangle<float> FaixaTrack::areaFader (int qual) const { return medidas().trilho[juce::jlimit (0, 1, qual)]; }

void FaixaTrack::set (bool h, bool t, const juce::String& nomeDaTrack)
{
    if (h == ha && t == toca && nomeDaTrack == titulo)
        return;
    ha = h;
    toca = t;
    titulo = nomeDaTrack;
    repaint();
}

void FaixaTrack::refresh()
{
    for (size_t i = 0; i < 2; ++i)
        if (const float v = faders[i]->getValue(); v != mostrado[i])
        {
            mostrado[i] = v;
            repaint();
        }
}

void FaixaTrack::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto m = medidas();
    g.setColour (sup);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (borda);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    // O play / pausa.
    g.setColour (toca ? legivel (ac, sup) : tx2);
    g.drawEllipse (m.play.reduced (1.0f), 1.3f);
    const auto z = m.play.withSizeKeepingCentre (m.play.getWidth() * 0.38f, m.play.getWidth() * 0.38f);
    if (toca)
    {
        g.fillRect (z.withWidth (z.getWidth() * 0.35f));
        g.fillRect (z.withTrimmedLeft (z.getWidth() * 0.65f));
    }
    else
    {
        juce::Path p;
        p.addTriangle (z.getX() + z.getWidth() * 0.2f, z.getY(), z.getX() + z.getWidth() * 0.2f, z.getBottom(), z.getRight() + z.getWidth() * 0.05f, z.getCentreY());
        g.fillPath (p);
    }
    if (! m.nome.isEmpty())
    {
        g.setColour (ha ? tx2 : mut);
        g.setFont (letra (juce::jmax (11.5f, 14.0f * m.k), 500));
        g.drawText (ha ? titulo : juce::String ("YouTube"), m.nome, juce::Justification::centredLeft, true);
        // Por baixo do nome, onde vai a track; e o bocado que se repete.
        if (ha)
        {
            const auto linha = juce::Rectangle<float> (m.nome.getX(), r.getBottom() - 6.0f * m.k, m.nome.getWidth(), 2.0f);
            const auto pedaco = [&] (float de, float ate) { return linha.withLeft (linha.getX() + linha.getWidth() * de).withRight (linha.getX() + linha.getWidth() * juce::jmax (de, ate)); };
            g.setColour (trk);
            g.fillRect (linha);
            if (repete == 2)
            {
                g.setColour (legivel (ac, sup).withAlpha (0.55f));
                g.fillRect (pedaco (dePos, juce::jmax (aPos, dePos + 0.02f)));
            }
            else
            {
                g.setColour (colours::on.withAlpha (0.7f));
                g.fillRect (pedaco (0.0f, pos));
            }
            const auto risco = [&] (float onde, juce::Colour c) { g.setColour (c); g.fillRect (juce::Rectangle<float> (2.0f, 6.0f * m.k).withCentre ({ linha.getX() + linha.getWidth() * onde, linha.getCentreY() })); };
            if (repete == 1)
                risco (dePos, warn);
            risco (pos, tx2);
        }
    }
    // O A–B: apagado; com o princípio marcado, o A a âmbar; a repetir, cheio. E a velocidade: acesa se não for a normal.
    {
        const auto tinta = legivel (ac, sup);
        const auto caixa = [&] (juce::Rectangle<float> b, bool cheia, juce::Colour contorno)
        {
            if (cheia)
            {
                g.setColour (tinta);
                g.fillRoundedRectangle (b, 4.0f);
            }
            g.setColour (contorno);
            g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
        };
        const auto fb = letra (juce::jmax (11.0f, 13.0f * m.k), 600);
        g.setFont (fb);
        caixa (m.repete, repete == 2, repete == 2 ? tinta : repete == 1 ? warn : borda2);
        if (repete == 1)
        {
            const juce::String resto = juce::String::fromUTF8 ("–B");
            const float w = juce::GlyphArrangement::getStringWidth (fb, "A" + resto), wA = juce::GlyphArrangement::getStringWidth (fb, "A");
            auto t = m.repete.withSizeKeepingCentre (w + 2.0f, m.repete.getHeight());
            g.setColour (legivel (warn, sup));
            g.drawText ("A", t.removeFromLeft (wA + 1.0f), juce::Justification::centredLeft, false);
            g.setColour (mut);
            g.drawText (resto, t, juce::Justification::centredLeft, false);
        }
        else
        {
            g.setColour (repete == 2 ? inkFor (tinta) : ha ? tx2 : mut);
            g.drawText (juce::String::fromUTF8 ("A–B"), m.repete, juce::Justification::centred, false);
        }
        const bool outra = std::abs (velocidade - 100.0f) >= 1.0f;
        caixa (m.velocidade, false, outra ? tinta : borda2);
        g.setColour (outra ? tinta : ha ? tx2 : mut);
        g.drawText (juce::String (juce::roundToInt (velocidade)) + "%", m.velocidade, juce::Justification::centred, false);
    }
    for (int i = 0; i < 2; ++i)
    {
        const float v = faders[(size_t) i]->getValue();
        const auto cor = i == 0 ? legivel (ac, sup) : colours::on;
        g.setFont (letra (juce::jmax (11.0f, 13.5f * m.k), 500));
        g.setColour (mut);
        g.drawText (i == 0 ? "Guitar" : "Track", m.legenda[i], juce::Justification::centredLeft, false);
        if (m.trilho[i].getWidth() > 12.0f)
        {
            const float raio = 6.0f * m.k;
            const auto t = m.trilho[i].withSizeKeepingCentre (m.trilho[i].getWidth(), 5.0f * m.k);
            const float x = t.getX() + raio + (t.getWidth() - 2.0f * raio) * v;
            g.setColour (trk);
            g.fillRoundedRectangle (t, 2.5f * m.k);
            g.setColour (cor);
            g.fillRoundedRectangle (t.withRight (x), 2.5f * m.k);
            g.setColour (tx2);
            g.fillEllipse (juce::Rectangle<float> (2.0f * raio, 2.0f * raio).withCentre ({ x, t.getCentreY() }));
        }
        const float valor = faders[(size_t) i]->convertFrom0to1 (v);
        g.setColour (tx2);
        if (m.valor[i].getWidth() > 0.0f)
            g.drawText (i == 0 ? (valor > 0.05f ? "+" : "") + decimal (valor, 1) + " dB" : juce::String (juce::roundToInt (valor)) + "%",
                        m.valor[i], juce::Justification::centredRight, false);
    }
    // O MIDI learn: um contorno no que está à espera de um controlador.
    if (aprende.isNotEmpty())
    {
        g.setColour (warn);
        const auto onde = aprende == "track_toca" ? m.play.expanded (3.0f) : aprende == "track_repete" ? m.repete.expanded (2.0f)
                        : aprende == "track_vel" ? m.velocidade.expanded (2.0f) : aprende == "saida" ? m.legenda[0].getUnion (m.valor[0]).expanded (4.0f, 0.0f)
                                                                                               : m.legenda[1].getUnion (m.valor[1]).expanded (4.0f, 0.0f);
        g.drawRoundedRectangle (onde, 5.0f, 1.5f);
    }
}

int FaixaTrack::faderEm (juce::Point<float> p) const
{
    const auto m = medidas();
    for (int i = 0; i < 2; ++i)
        if (m.legenda[i].getUnion (m.valor[i]).expanded (4.0f, getHeight() * 0.5f).contains (p))
            return i;
    return -1;
}

void FaixaTrack::poe (int qual, float x)
{
    const auto m = medidas();
    const float raio = 6.0f * m.k, largura = m.trilho[qual].getWidth() - 2.0f * raio;
    if (largura > 4.0f)
        faders[(size_t) qual]->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (x - m.trilho[qual].getX() - raio) / largura));
    refresh();
}

void FaixaTrack::mouseDown (const juce::MouseEvent& e)
{
    const int qual = faderEm (e.position);
    if (e.mods.isPopupMenu())
    {
        if (! locked && onRightClick != nullptr)
            onRightClick (idEm (e.position), this);
        return;
    }
    // Só em cima do trilho (e do botão dele): tocar na legenda não faz saltar o volume.
    if (qual >= 0 && ! locked && medidas().trilho[qual].expanded (6.0f, getHeight() * 0.5f).contains (e.position))
    {
        arrasta = qual;
        faders[(size_t) qual]->beginChangeGesture();
        poe (qual, e.position.x);
    }
}

void FaixaTrack::mouseDrag (const juce::MouseEvent& e)
{
    if (arrasta >= 0)
        poe (arrasta, e.position.x);
}

void FaixaTrack::mouseUp (const juce::MouseEvent& e)
{
    if (arrasta >= 0)
    {
        faders[(size_t) std::exchange (arrasta, -1)]->endChangeGesture();
        return;
    }
    if (e.mods.isPopupMenu() || e.mouseWasDraggedSinceMouseDown())
        return;
    const auto m = medidas();
    if (m.play.expanded (6.0f).contains (e.position))
    {
        if (onPlay != nullptr)
            onPlay();
    }
    else if (const auto id = idEm (e.position); id == "track_repete" && onRepete != nullptr)
        onRepete();
    else if (id == "track_vel" && onVelocidade != nullptr)
        onVelocidade();
    else if (m.nome.contains (e.position) && ! locked && onNome != nullptr)
        onNome();
}

void FaixaTrack::mouseDoubleClick (const juce::MouseEvent& e)
{
    // O duplo clique põe no valor de origem, como nos outros botões.
    if (const int qual = faderEm (e.position); qual >= 0 && ! locked)
    {
        auto* p = faders[(size_t) qual];
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
        refresh();
    }
}

void FaixaTrack::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (const int qual = faderEm (e.position); qual >= 0 && ! locked)
    {
        auto* p = faders[(size_t) qual];
        p->beginChangeGesture();
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + (w.isReversed ? -w.deltaY : w.deltaY) * 0.1f));
        p->endChangeGesture();
        refresh();
    }
}

// --- Fader do EQ gráfico ---

juce::Rectangle<float> FaderEq::trilho() const
{
    const auto r = getLocalBounds().toFloat();
    const float k = juce::jlimit (0.5f, 1.3f, r.getHeight() / 162.0f);
    return juce::Rectangle<float> (8.0f * k, juce::jmax (20.0f, r.getHeight() - 52.0f * k)).withCentre ({ r.getCentreX(), r.getY() + 20.0f * k + (r.getHeight() - 52.0f * k) * 0.5f + 6.0f * k });
}

void FaderEq::refresh()
{
    if (param.getValue() != shown)
    {
        shown = param.getValue();
        repaint();
    }
}

void FaderEq::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float k = juce::jlimit (0.5f, 1.3f, r.getHeight() / 162.0f);
    const auto t = trilho();
    const float db = param.convertFrom0to1 (param.getValue());
    g.setColour (tx2);
    g.setFont (letra (12.0f * k, 700));
    const auto valor = (db > 0.05f ? "+" : "") + juce::String (juce::roundToInt (db)) + " dB";
    g.drawText (valor, r.withHeight (16.0f * k), juce::Justification::centred, false);
    g.setColour (trk);
    g.fillRoundedRectangle (t, t.getWidth() * 0.5f);
    const float zero = t.getCentreY();
    g.setColour (borda2);
    g.fillRect (juce::Rectangle<float> (36.0f * k, 1.0f).withCentre ({ t.getCentreX(), zero }));
    const float y = t.getBottom() - t.getHeight() * param.getValue();
    g.setColour (ac);
    g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (t.getX(), juce::jmin (y, zero), t.getRight(), juce::jmax (y, zero)), t.getWidth() * 0.5f);
    // O cursor: 34 x 14, cinzento claro com sombra (as cores físicas).
    const auto cursor = juce::Rectangle<float> (34.0f * k, 14.0f * k).withCentre ({ t.getCentreX(), y });
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (cursor.translated (0.0f, 2.0f), 4.0f * k);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d4cc), 0.0f, cursor.getY(), juce::Colour (0xff9e9a92), 0.0f, cursor.getBottom(), false));
    g.fillRoundedRectangle (cursor, 4.0f * k);
    g.setColour (mut);
    g.setFont (lbl (12.0f * k));
    g.drawText (frequencia, r.withTop (r.getBottom() - 18.0f * k), juce::Justification::centred, false);
}

void FaderEq::mouseDown (const juce::MouseEvent& e)
{
    if (locked)
        return;
    if (e.mods.isPopupMenu() && ! e.source.isTouch())
    {
        if (onRightClick != nullptr)
            onRightClick (getParamId(), this);
        return;
    }
    dragging = true;
    dragStart = param.getValue();
    param.beginChangeGesture();
}

void FaderEq::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        param.setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / juce::jmax (20.0f, trilho().getHeight())));
}

void FaderEq::mouseUp (const juce::MouseEvent&)
{
    if (dragging)
        param.endChangeGesture();
    dragging = false;
}

void FaderEq::mouseDoubleClick (const juce::MouseEvent&)
{
    if (locked)
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.getDefaultValue());
    param.endChangeGesture();
}


// --- Cartão de um parâmetro (painel do efeito) ---

namespace
{
    // Divide um cartão: título em cima, o valor (nos números) e o resto.
    struct CardLayout { juce::Rectangle<float> title, value, body; };

    CardLayout layoutCard (juce::Rectangle<float> r, bool withValue)
    {
        CardLayout l;
        // A margem encolhe nos cartões estreitos (um ecrã de telemóvel, v0.43), para caber o nome.
        auto inner = r.reduced (1.0f).reduced (r.getWidth() < 160.0f ? juce::jmax (7.0f, r.getWidth() * 0.06f) : 14.0f, 12.0f);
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
    {
        // Muitas opções: os nomes (os modos, os díodos, os padrões...) num menu; os números (o Lá do
        // afinador, os passos) e as listas enormes (o destino do pedal) ficam como um fader.
        int nomes = 0;
        for (const auto& o : choice->choices)
            nomes += o.isNotEmpty() && ! juce::CharacterFunctions::isDigit (o[0]) ? 1 : 0;
        if (choice->choices.size() <= 24 && nomes * 2 > choice->choices.size())
            menu = choice;
        choice = nullptr;
    }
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
    if (const bool a = naoMudaOSom != nullptr && naoMudaOSom(); a != apagado)
    {
        apagado = a;
        setAlpha (a ? 0.4f : 1.0f);
    }
}

juce::PopupMenu ParamCard::fazMenu() const
{
    juce::PopupMenu m;
    if (menu != nullptr)
        juntaOpcoes (m, *menu, [] (const juce::String& n) { return N (n); });
    return m;
}

void ParamCard::escolheNoMenu (int indice)
{
    if (menu == nullptr || indice < 0 || indice >= menu->choices.size())
        return;
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.convertTo0to1 ((float) indice));
    param.endChangeGesture();
    refresh();
}

juce::String ParamCard::tituloMostrado() const
{
    return upper (nomeTecnico ? N (title) : T (title));
}

juce::Rectangle<float> ParamCard::tituloArea() const
{
    return layoutCard (getLocalBounds().toFloat(), ! isBool && choice == nullptr && menu == nullptr).title;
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
    const bool numeric = ! isBool && choice == nullptr && menu == nullptr;
    const auto l = layoutCard (getLocalBounds().toFloat(), numeric);
    g.setColour (muted);
    grafite::escreve (g, misto (tituloMostrado()), l.title, l.title.getHeight() * 0.85f, 600, juce::Justification::centred);

    if (isBool)
    {
        // v0.89: ligado = cheio no azul do destaque (antes, verde).
        const bool on = param.getValue() > 0.5f;
        const auto pill = l.body.withSizeKeepingCentre (l.body.getWidth(), juce::jmin (l.body.getHeight(), 72.0f));
        grafite::botao (g, pill, on ? T ("LIGADO") : T ("DESLIGADO"), on, pressed);
        return;
    }
    if (menu != nullptr)
    {
        const auto pill = l.body.withSizeKeepingCentre (l.body.getWidth(), juce::jmin (l.body.getHeight(), 72.0f));
        grafite::botao (g, pill, N (menu->getCurrentChoiceName()) + juce::String::fromUTF8 (" ▾"), false, pressed);
        return;
    }
    if (choice != nullptr)
    {
        for (int i = 0; i < choice->choices.size(); ++i)
        {
            const auto a = optionArea (i);
            const bool selected = choice->getIndex() == i;
            if (selected)
            {
                g.setColour (colours::ac);
                g.fillRoundedRectangle (a, 6.0f);
            }
            else
            {
                g.setColour (surface2);
                g.fillRoundedRectangle (a, 6.0f);
            }
            g.setColour (selected ? grafite::tintaNoDestaque() : colours::tx);
            grafite::escreve (g, misto (N (choice->choices[i])), a.reduced (12.0f, 2.0f), juce::jmin (20.0f, a.getHeight() * 0.6f),
                              600, juce::Justification::centred);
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
    grafite::escreve (g, text, l.value, l.value.getHeight() * 0.85f, 600, juce::Justification::centred);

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
    if (rightClick || isBool || choice != nullptr || menu != nullptr)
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
    else if (! rightClick && pressed && menu != nullptr && getLocalBounds().contains (e.getPosition()))
    {
        juce::Component::SafePointer<ParamCard> eu (this);
        auto m = fazMenu();
        m.setLookAndFeel (aspetoDosMenus (*this));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [eu] (int r)
        {
            if (eu != nullptr && r > 0)
                eu->escolheNoMenu (r - 1);
        });
    }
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
    if (isBool || choice != nullptr || menu != nullptr)
        return;
    param.setValueNotifyingHost (param.getDefaultValue());   // duplo clique: o valor por omissão
}

void ActionTile::paint (juce::Graphics& g)
{
    // v0.89: um botão do Grafite (aceso = cheio no azul do destaque).
    grafite::botao (g, getLocalBounds().toFloat(), feito ? text : T (text), aceso, pressed, ! isEnabled());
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
        if (paramId.startsWith ("od_") && paramId != "od_on")
            card->naoMudaOSom = [&proc, paramId] { return proc.odSemEfeito (paramId); };
        addAndMakeVisible (*card);
        return card;
    };
    if (onParamId != nullptr)
    {
        onCard = makeCard (onParamId, "Ligar / desligar");
        onCard->nomeTecnico = false;   // (não é um nome: segue a língua da interface)
    }
    // Os cartões dos parâmetros vão para a grelha, que rola se não couberem (v0.43).
    vista.setViewedComponent (&grelha, false);
    vista.setScrollBarsShown (true, false);
    vista.setScrollBarThickness (14);
    vista.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, muted.withAlpha (0.6f));
    vista.getVerticalScrollBar().setColour (juce::ScrollBar::trackColourId, surface);
    addAndMakeVisible (vista);
    grelha.pinta = [this] (juce::Graphics& g) { pintaTitulosGrupo (g); };
    for (const auto& item : items)
    {
        cards.push_back (makeCard (item.paramId, item.name));
        grelha.addAndMakeVisible (*cards.back());
        grupos.push_back (item.grupo != nullptr ? juce::String::fromUTF8 (item.grupo) : juce::String());
    }
}

void EffectPanel::setNomesDaInterface()
{
    for (auto& c : cards)
        c->nomeTecnico = false;
    repaint();
}

void EffectPanel::setExtra (std::unique_ptr<juce::Component> c, std::function<void()> refreshExtra)
{
    extra = std::move (c);
    extraRefresh = std::move (refreshExtra);
    if (extra != nullptr)
        grelha.addAndMakeVisible (*extra);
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
            s.mid2Hz = v ("peq_mid2_freq"); s.mid2Db = v ("peq_mid2_gain"); s.mid2Q = v ("peq_mid2_q");
            s.highHz = v ("peq_high_freq"); s.highDb = v ("peq_high_gain"); s.lpHz = v ("peq_lp");
            s.corte24 = v ("peq_24db") > 0.5f ? 1.0f : 0.0f; s.inclinaDb = v ("peq_inclina"); s.nivelDb = v ("peq_level");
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
    // v0.89: o título como numa frase, claro; a cor do efeito fica num ponto à esquerda.
    {
        auto t = titleArea.toFloat();
        const float d = 12.0f;
        g.setColour (accent);
        g.fillEllipse (juce::Rectangle<float> (d, d).withPosition (t.getX() + 4.0f, t.getCentreY() - d * 0.5f));
        grafite::titulo (g, N (title), t.withTrimmedLeft (d + 16.0f));
    }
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

void EffectPanel::pintaTitulosGrupo (juce::Graphics& g)
{
    // Os títulos dos grupos: texto apagado à esquerda e um fio até ao fim do grupo.
    for (const auto& t : titulosGrupo)
    {
        const auto r = t.area.toFloat();
        const auto texto = upper (T (t.texto));
        g.setColour (muted);
        g.setFont (display (r.getHeight() * 0.8f));
        const float w = juce::jmin (r.getWidth(), juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), texto) + 2.0f);
        drawFitted (g, texto, r.withWidth (w), r.getHeight() * 0.8f, juce::Justification::centredLeft);
        if (r.getWidth() - w > 20.0f)
        {
            g.setColour (line);
            g.fillRect (juce::Rectangle<float> (r.getX() + w + 8.0f, r.getCentreY(), r.getWidth() - w - 8.0f, 1.0f));
        }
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
            linhas.push_back ({ c->nomeTecnico ? N (c->getTitle()) : T (c->getTitle()), d });
    };
    if (onCard != nullptr)
        junta (onCard.get());
    for (auto& c : cards)
        junta (c.get());
    auto caixa = std::make_unique<CaixaAjuda> (N (title), ajuda::painel (ajudaChave), std::move (linhas), accent);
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
    // Estreito (um telemóvel ao alto, v0.43): o cabeçalho, as ações e os cartões encolhem para caber.
    const bool estreito = getWidth() < 700;
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (juce::jmin (estreito ? 64 : 100, r.getHeight() / 6));
    back.setBounds (top.removeFromLeft (juce::jmin (190, top.getWidth() / 4)));
    top.removeFromLeft (estreito ? 10 : 20);
    if (onCard != nullptr)
    {
        onCard->setBounds (top.removeFromRight (juce::jmin (300, top.getWidth() / 2)).withTrimmedTop (-6).withTrimmedBottom (-6));
        top.removeFromRight (estreito ? 10 : 20);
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

    const int gap = estreito ? 8 : 12;
    // As ações: uma fila em baixo, todas da mesma largura (estreito: duas por fila, para caber o texto).
    if (! actionTiles.empty())
    {
        const int count = (int) actionTiles.size();
        const int porFila = estreito ? juce::jmax (1, juce::jmin (count, r.getWidth() / 190)) : count;
        const int filas = (count + porFila - 1) / porFila;
        const int altura = estreito ? juce::jmin (52, r.getHeight() / 10) : juce::jmin (90, r.getHeight() / 6);
        auto strip = r.removeFromBottom (filas * altura + (filas - 1) * gap);
        r.removeFromBottom (gap);
        const int w = (strip.getWidth() - gap * (porFila - 1)) / porFila;
        for (int i = 0; i < count; ++i)
            actionTiles[(size_t) i]->setBounds (strip.getX() + (i % porFila) * (w + gap), strip.getY() + (i / porFila) * (altura + gap), w, altura);
    }

    // Os cartões: na grelha, que rola se não couberem com uma altura que se use.
    const auto zona = r;
    int largura = zona.getWidth();
    int altura = arrumaCartoes ({ 0, 0, largura, zona.getHeight() }, gap, estreito);
    if (altura > zona.getHeight())
    {
        largura -= vista.getScrollBarThickness() + 4;
        altura = arrumaCartoes ({ 0, 0, largura, zona.getHeight() }, gap, estreito);
    }
    vista.setBounds (zona);
    grelha.setSize (largura, juce::jmax (altura, zona.getHeight()));
}

int EffectPanel::arrumaCartoes (juce::Rectangle<int> r, int gap, bool estreito)
{
    // Altura mínima de um cartão (o fader tem de se poder usar): abaixo disto, a grelha rola.
    const int minAltura = estreito ? 150 : 110;
    // Quantos cartões cabem lado a lado: cada um com pelo menos 125 px (estreito: 112).
    const int maxCol = juce::jmax (1, (r.getWidth() + gap) / ((estreito ? 112 : 125) + gap));
    titulosGrupo.clear();
    const bool comGrupos = std::any_of (grupos.begin(), grupos.end(), [] (const juce::String& g) { return g.isNotEmpty(); });
    if (! comGrupos)
    {
        // Os parâmetros: numa fila até 6; mais do que isso, em duas filas (ou as que forem precisas).
        const int n = (int) cards.size() + (extra != nullptr ? 1 : 0);   // o quadro a mais conta como um parâmetro (o último)
        int rowsNeeded = n > 6 ? 2 : 1;
        rowsNeeded = juce::jmax (rowsNeeded, (n + maxCol - 1) / maxCol);
        const int perRow = (n + rowsNeeded - 1) / rowsNeeded;
        const int rowHeight = juce::jmax (minAltura, (r.getHeight() - gap * (rowsNeeded - 1)) / rowsNeeded);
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
        return rowsNeeded * rowHeight + (rowsNeeded - 1) * gap;
    }

    // Com grupos (v0.43): primeiro os sem grupo, numa grelha equilibrada; depois os grupos, pela
    // ordem, cada um inteiro na mesma fila se lá couber, com o título por cima.
    struct Lugar { int card, fila, col; };
    std::vector<Lugar> lugares;
    std::vector<int> colunasDaFila;   // colunas de cada fila (a largura dos cartões dessa fila)
    std::vector<bool> filaComTitulo;
    std::vector<int> semGrupo;
    for (int i = 0; i < (int) cards.size(); ++i)
        if (grupos[(size_t) i].isEmpty())
            semGrupo.push_back (i);
    if (! semGrupo.empty())
    {
        const int n = (int) semGrupo.size();
        const int filas = (n + maxCol - 1) / maxCol;
        const int porFila = (n + filas - 1) / filas;
        for (int k = 0; k < n; ++k)
            lugares.push_back ({ semGrupo[(size_t) k], k / porFila, k % porFila });
        for (int f = 0; f < filas; ++f)
        {
            colunasDaFila.push_back (porFila);
            filaComTitulo.push_back (false);
        }
    }
    // Os grupos: a ordem em que aparecem e quantos cartões tem cada um.
    std::vector<std::pair<juce::String, std::vector<int>>> lista;
    for (int i = 0; i < (int) cards.size(); ++i)
        if (grupos[(size_t) i].isNotEmpty())
        {
            if (lista.empty() || lista.back().first != grupos[(size_t) i])
                lista.push_back ({ grupos[(size_t) i], {} });
            lista.back().second.push_back (i);
        }
    int totalComGrupo = 0;
    for (auto& [nome, membros] : lista)
        totalComGrupo += (int) membros.size();
    const int colGrupos = juce::jmin (maxCol, totalComGrupo);
    struct InicioGrupo { int fila, col, n; juce::String nome; };
    std::vector<InicioGrupo> inicios;
    int fila = (int) colunasDaFila.size(), col = 0;
    auto novaFila = [&]
    {
        colunasDaFila.push_back (colGrupos);
        filaComTitulo.push_back (true);
    };
    novaFila();
    for (auto& [nome, membros] : lista)
    {
        const int n = (int) membros.size();
        if (col > 0 && col + n > colGrupos)
        {
            ++fila;
            col = 0;
            novaFila();
        }
        for (int k = 0; k < n; ++k)
        {
            if (col >= colGrupos)
            {
                ++fila;
                col = 0;
                novaFila();
            }
            if (k == 0 || col == 0)
                inicios.push_back ({ fila, col, juce::jmin (n - k, colGrupos - col), nome });
            lugares.push_back ({ membros[(size_t) k], fila, col++ });
        }
    }

    // As alturas: as filas todas iguais; as dos grupos levam o título por cima.
    const int filas = (int) colunasDaFila.size();
    const int titulo = estreito ? 18 : 24;
    int comTitulo = 0;
    for (bool t : filaComTitulo)
        comTitulo += t ? 1 : 0;
    const int altura = juce::jmax (minAltura, (r.getHeight() - gap * (filas - 1) - comTitulo * (titulo + 4)) / juce::jmax (1, filas));
    std::vector<int> yDaFila ((size_t) filas);
    int y = r.getY();
    for (int f = 0; f < filas; ++f)
    {
        if (filaComTitulo[(size_t) f])
            y += titulo + 4;
        yDaFila[(size_t) f] = y;
        y += altura + gap;
    }
    auto colX = [&] (int f, int c, int& largura)
    {
        const int nc = juce::jmax (1, colunasDaFila[(size_t) f]);
        largura = (r.getWidth() - gap * (nc - 1)) / nc;
        return r.getX() + c * (largura + gap);
    };
    for (const auto& l : lugares)
    {
        int w = 0;
        const int x = colX (l.fila, l.col, w);
        cards[(size_t) l.card]->setBounds (x, yDaFila[(size_t) l.fila], w, altura);
    }
    for (const auto& i : inicios)
    {
        int w = 0;
        const int x = colX (i.fila, i.col, w);
        titulosGrupo.push_back ({ { x, yDaFila[(size_t) i.fila] - titulo - 4, i.n * w + (i.n - 1) * gap, titulo }, i.nome });
    }
    if (extra != nullptr)
        extra->setBounds ({});
    return y - gap - r.getY();
}

namespace
{
    // O que cada painel tem (o de ecrã inteiro e o de propriedades, em baixo): o título, o parâmetro
    // de ligar (nullptr: nenhum) e os parâmetros, pela ordem. Vazio (sem itens nem onId) se a chave
    // não existe.
    struct Espec { const char* onId = nullptr; std::vector<EffectPanel::Item> items; juce::String titulo; };
    Espec especDoPainel (const juce::String& key, int eqModo)
    {
        Espec e;
        e.titulo = key;
    if (key == "COMPRESSOR")   e = { "comp_on", { { "comp_modo", "Modo" }, { "comp_sustain", "Sustain" }, { "comp_level", "Nível" },
                                                                       { "comp_attack", "Ataque" }, { "comp_release", "Libertação" },
                                                                       { "comp_mix", "Mistura (em paralelo)" }, { "comp_filtro", "Filtro (graves)" },
                                                                       { "comp_ratio", "Razão" }, { "comp_tom", "Tom" }, { "comp_estavel", "Volume estável" } } };
    else if (key == "OCTAVER")      e = { "oct_on", { { "oct_mode", "Modo" }, { "oct_level", "Oitava abaixo" }, { "oct_up_mix", "Oitava acima" },
                                                                      { "oct_dry", "Direto" }, { "oct_ataque", "Ataque" }, { "oct_detune", "Desafinação" }, { "oct_nudge", "200 Hz Nudge" } } };
    else if (key == "FUZZ")         e = { "fuzz_on", { { "fuzz_drive", "Drive" }, { "fuzz_tone", "Tom" }, { "fuzz_level", "Nível" },
                                                                       { "fuzz_quality", "Qualidade" } } };
    else if (key == "BOOST")        e = { "boost_on", { { "boost_voz", "Voz" }, { "boost_level", "Nível" }, { "boost_graves", "Graves" }, { "boost_treble", "Agudos" },
                                                                        { "boost_tight", "Tight" }, { "boost_cor", "Cor" } } };
    else if (key == "PEDAL NAM")    e = { "nam_on", { { "nam_drive", "Drive" }, { "nam_tone", "Tom" }, { "nam_level", "Nível" }, { "nam_mix", "Misturar" },
                                                                       { "nam_hicut", "Corte de agudos" }, { "nam_bright", "Brilho" },
                                                                       { "nam_mid", "Médios" }, { "nam_mid_freq", "Médios: frequência" } } };
    else if (key == "OVERDRIVE")    e = { "od_on", { { "od_voice", "Voz" }, { "od_diode", "Díodos" }, { "od_series", "Díodos em série" },
                                                                     { "od_drive", "Drive" }, { "od_tone", "Tom" }, { "od_level", "Nível" },
                                                                     { "od_bass", "Graves" }, { "od_tight", "Aperto" },
                                                                     { "od_mid", "Médios" }, { "od_mid_freq", "Médios: frequência" },
                                                                     { "od_hicut", "Corte de agudos" }, { "od_bright", "Brilho" },
                                                                     { "od_clip", "Onde corta" }, { "od_opamp", "Amp. op." },
                                                                     { "od_lows", "Graves antes do corte" }, { "od_gain", "Ganho" },
                                                                     { "od_tonetype", "Tipo de tom" }, { "od_tonebass", "Graves do tom" },
                                                                     { "od_cleanlo", "Graves limpos" },
                                                                     { "od_stack", "Dois andares" }, { "od_voice2", "Modo 2" }, { "od_drive2", "Drive 2" },
                                                                     { "od_solo", "Solo" }, { "od_solo_db", "Solo: ganho" },
                                                                     { "od_mix", "Mistura" }, { "od_quality", "Qualidade" },
                                                                     { "od_supply", "Alimentação" } } };
    else if (key == "PHASER")       e = { "phaser_on", { { "phaser_sync", "Sincronia" }, { "phaser_rate", "Velocidade (livre)" }, { "phaser_depth", "Profundidade" },
                                                                         { "phaser_fb", "Ressonância" }, { "phaser_andares", "Andares" },
                                                                         { "phaser_centro", "Centro" }, { "phaser_cor", "Cor" }, { "phaser_largura", "Largura" } } };
    else if (key == "UNIVIBE")      e = { "univibe_on", { { "univibe_mode", "Modo" }, { "univibe_sync", "Sincronia" }, { "univibe_modelo", "Circuito" }, { "univibe_rate", "Velocidade (livre)" },
                                                                          { "univibe_depth", "Intensidade" }, { "univibe_cor", "Cor" }, { "univibe_largura", "Largura" }, { "univibe_level", "Volume" } } };
    else if (key == "AUTO-WAH")     e = { "awah_on", { { "awah_sens", "Sensibilidade" }, { "awah_freq", "Frequência" },   // (v1.23: a 1.ª página são estes quatro)
                                                                       { "awah_q", "Ressonância" }, { "awah_level", "Volume" },
                                                                       { "awah_type", "Tipo" }, { "awah_dir", "Sentido" },
                                                                       { "awah_controlo", "Controlo" }, { "awah_range", "Alcance" },
                                                                       { "awah_cor", "Cor" }, { "awah_mix", "Mistura" },
                                                                       { "awah_attack", "Ataque" }, { "awah_release", "Libertação" }, { "awah_estavel", "Volume estável" } } };
    else if (key == "PITCH")        e = { "pitch_on", { { "pitch_semi", "Semitons" }, { "pitch_cents", "Afinação fina (cents)" },
                                                                        { "pitch_mix", "Mistura" }, { "pitch_v2", "2.ª voz" }, { "pitch_semi2", "Semitons (2.ª voz)" } } };
    else if (key == "FLANGER")      e = { "flanger_on", { { "flanger_sync", "Sincronia (lento: jato)" }, { "flanger_rate", "Velocidade (livre)" },
                                                                          { "flanger_depth", "Profundidade" }, { "flanger_fb", "Realimentação" },
                                                                          { "flanger_delay", "Atraso" }, { "flanger_mix", "Mistura" } } };
    else if (key == "SLICER")       e = { "slicer_on", { { "slicer_div", "Divisão" }, { "slicer_depth", "Profundidade" },   // (v1.26: a 1.ª página são os quatro primeiros)
                                                                         { "slicer_filtro", "Filtro" }, { "slicer_balanco", "Balanço" },
                                                                         { "slicer_pattern", "Padrão" }, { "slicer_forma", "Forma" }, { "slicer_smooth", "Suavidade" },
                                                                         { "slicer_duty", "Duração" }, { "slicer_estereo", "Estéreo" },
                                                                         { "slicer_ao_tocar", "Recomeça ao tocar" }, { "slicer_estavel", "Volume estável" }, { "slicer_meu", "Meu padrão" } } };
    else if (key == "PARAM EQ")
    {
        e = { "peq_on", { // (v1.23) Três páginas: os ganhos ao lado da curva; onde fica cada coisa; e o que mexe em tudo.
                                          { "peq_low_gain", "Graves" }, { "peq_mid_gain", "Médios" }, { "peq_mid2_gain", "Médios 2" }, { "peq_high_gain", "Agudos" },
                                          { "peq_hp", "Passa-alto (no mínimo: desligado)" }, { "peq_low_freq", "Graves: frequência" },
                                          { "peq_mid_freq", "Médios: frequência" }, { "peq_mid_q", "Médios: Q (largura)" },
                                          { "peq_mid2_freq", "Médios 2: frequência" }, { "peq_mid2_q", "Médios 2: Q (largura)" },
                                          { "peq_high_freq", "Agudos: frequência" }, { "peq_lp", "Passa-baixo (no máximo: desligado)" },
                                          { "peq_mid_din", "Médios: dinâmica" }, { "peq_mid2_din", "Médios 2: dinâmica" },
                                          { "peq_inclina", "Inclinação" }, { "peq_level", "Nível" }, { "peq_24db", "Cortes de 24 dB" } } };
    }
    else if (key == "TREMOLO")      e = { "trem_on", { { "trem_modo", "Modo" }, { "trem_wave", "Onda" }, { "trem_sync", "Sincronia" },
                                                                       { "trem_rate", "Velocidade (livre)" }, { "trem_depth", "Profundidade" },
                                                                       { "trem_simetria", "Simetria" }, { "trem_dinamica", "Dinâmica" } } };
    else if (key == "DELAY")        e = { "delay_on", { { "delay_sync", "Sincronia" }, { "delay_tipo", "Tipo" }, { "delay_time", "Tempo (livre)" }, { "delay_fb", "Repetições" },
                                                                        { "delay_mix", "Mistura" }, { "delay_age", "Fita" },
                                                                        { "delay_lowcut", "Corte de graves" }, { "delay_highcut", "Corte de agudos" },
                                                                        { "delay_pingpong", "Largura" }, { "delay_diffusion", "Difusão" }, { "delay_duck", "Ducking" },
                                                                        { "delay_mod", "Modulação" }, { "delay_modrate", "Ritmo" },
                                                                        { "delay_cabeca2", "2.ª cabeça" }, { "delay_cabeca2_nivel", "Nível da 2.ª" },
                                                                        { "delay_hold", "Hold (segurar)" } } };
    else if (key == "REVERB")       e = { "reverb_on", { { "reverb_mode", "Modo" }, { "reverb_hold", "Hold (congelar a cauda)" },
                                                                         { "reverb_size", "Tamanho" }, { "reverb_mix", "Mistura" },
                                                                         { "reverb_predelay", "Pré-atraso extra" }, { "reverb_tom", "Tom" },
                                                                         { "reverb_duck", "Ducking" }, { "reverb_tensao", "Tensão (mola)" }, { "reverb_oitava", "Shimmer" },
                                                                         { "reverb_width", "Largura" }, { "reverb_mode2", "2.º modo" },
                                                                         { "reverb_bal", "Equilíbrio (1.º · 2.º)" },
                                                                         { "reverb_mod", "Modulação" }, { "reverb_graves", "Graves" } } };
    else if (key == "CHORUS")       e = { "chorus_on", { { "chorus_modo", "Modo" }, { "chorus_sync", "Sincronia" }, { "chorus_rate", "Velocidade (livre)" }, { "chorus_depth", "Profundidade" },
                                                                         { "chorus_cor", "Cor" }, { "chorus_lowcut", "Corte de graves" }, { "chorus_mix", "Mistura" } } };
    else if (key == "SINTETIZADOR") e = { "synth_on", { { "synth_mix", "Mistura" },   // (v1.26: a 1.ª página são os quatro primeiros que o motor de agora tem)
                                                                        { "synth_brilho", "Brilho" }, { "synth_espaco", "Espaço" },
                                                                        { "synth_filter", "Filtro" }, { "synth_env", "Envelope" }, { "synth_sustain", "Sustentação" },
                                                                        { "synth_wave", "Onda" }, { "synth_pos", "Posição" }, { "synth_reso", "Ressonância" },
                                                                        { "synth_attack", "Ataque" }, { "synth_larga", "Largada" }, { "synth_oitava", "Oitava" }, { "synth_toque", "Toque" }, { "synth_cresce", "Crescer" },
                                                                        { "synth_nivel", "Nível" },
                                                                        { "synth_queda", "Queda" }, { "synth_sub", "Sub" },
                                                                        { "synth_detune", "Desafinação" }, { "synth_polos", "24 dB" }, { "synth_novo", "Polifónico" } } };
    else if (key == "ARPEJO")       e = { "arp_on", { { "arp_division", "Divisão" }, { "arp_oitavas", "Oitavas" },   // (v1.25: a 1.ª página são os quatro primeiros)
                                                                      { "arp_tone", "Tom" }, { "arp_mix", "Mistura" },
                                                                      { "arp_pattern", "Padrão" }, { "arp_wave", "Som" }, { "arp_passos", "Passos" },
                                                                      { "arp_gate", "Duração" }, { "arp_swing", "Swing" }, { "arp_voz", "Notas" },
                                                                      { "arp_humano", "Humanizar" }, { "arp_level", "Nível" },
                                                                      { "arp_chance", "Chance" }, { "arp_eu_hits", "Euclidiano" },
                                                                      { "arp_eu_rodar", "Rodar" }, { "arp_attacks", "Ataques" },
                                                                      { "arp_sync", "Tempo da DAW" }, { "arp_seguir", "Seguir" },
                                                                      { "arp_pos", "Posição" } } };
    else if (key == "CLEAN" || key == "CRUNCH" || key == "LEAD")
        e = { nullptr, { { "gain", "Drive" }, { "bass", "Graves" }, { "mid", "Médios" }, { "treble", "Agudos" },
                         { "master", "Master" }, { "saida", "Output" }, { "input", "Entrada" }, { "nam_tight", "Aperto" }, { "per_channel", "Botões por canal" },
                         { "cab", "Cabine ligada" }, { "loop_antes_cab", "Loop antes da coluna" } } };
    else if (key == "LOOPER")
        e = { nullptr, { { "loop_level", "Nível do loop" }, { "loop_half", "Meia velocidade" }, { "loop_quant", "Acertar ao compasso" }, { "loop_1btn", "Um só botão MIDI" },
                         { "loop_reverse", "Ao contrário" }, { "loop_desgaste", "Desgaste das camadas" }, { "loop_saida", "Desvanecer ao parar" },
                         { "met_on", "Metrónomo" }, { "met_bpm", "BPM" }, { "met_level", "Nível do metrónomo" } } };
    else if (key == "GATE")
    {
        e = { "gate_on", { { "gate_thresh", "Limiar do gate" }, { "gate_auto", "Limiar automático (segue o ruído)" },
                           { "gate_release", "Fecho do gate" }, { "gate_range", "Atenuação (range)" }, { "gate_ratio", "Razão" },
                           { "gate_hold", "Retenção (hold)" }, { "gate_nr", "Redução de chiado (com a nota a soar)" },
                           { "hum", "Filtro de zumbido da corrente" } } };
        e.titulo = juce::String::fromUTF8 ("RUÍDO: GATE E FILTROS");
    }
    else if (key == "MIDI")
    {
        e = { nullptr, { { "midi_clock", "Relógio MIDI" }, { "pc_out", "Program Change deste preset (0 = nenhum)" },
                         { "pc_channel", "Canal do Program Change" } } };
        e.titulo = "MIDI PARA FORA";
    }
    else if (key == "EQ")
    {
        e = { "geq_on", { { "geq_dez", "10 bandas" } } };   // (v1.12) as 10 bandas já existiam, sem maneira de lá chegar
        for (int b = 0; b < fx::GraphicEq::bandCount (eqModo); ++b)
            e.items.push_back ({ BactoneProcessor::eqBandaId (eqModo, b), BactoneProcessor::eqBandaNome (eqModo, b) });
        e.titulo = juce::String::fromUTF8 ("EQ GRÁFICO");
    }
    else if (key == "TAP")
    {
        e = { "met_on", { { "met_bpm", "BPM do metrónomo" }, { "met_level", "Nível do metrónomo" }, { "arp_sync", "Tempo da DAW" } } };
        e.titulo = "TEMPO";
    }
    else if (key == "AFINADOR")
        e = { "tuner_on", { { "tuner_tuning", "Afinação" }, { "tuner_ref", "Lá" },
                            { "expr_mode", "Pedal de expressão" }, { "expr_target", "Destino do pedal" },
                            { "expr_min", "Pedal mínimo" }, { "expr_max", "Pedal máximo" },
                            { "expr_invert", "Inverter pedal" } } };
    if (key == "PARAM EQ")
        e.titulo = juce::String::fromUTF8 ("EQ PARAMÉTRICO");
    if (key != "GATE" && key != "MIDI" && key != "EQ" && key != "TAP" && key != "PARAM EQ")
        e.titulo = key;
    return e;
    }

}

// --- O painel de propriedades (em baixo) ---

namespace
{
    // O nome de cada pedal nas pílulas e nos painéis (o id é o da ordem do som).
    juce::String nomeDoPedal (const juce::String& id)
    {
        if (id == "SINTETIZADOR") return "SYNTH";
        if (id == "ARPEJO")       return "ARPEG.";
        return id;
    }
    juce::String tituloDoPedal (const juce::String& id)
    {
        if (id == "SINTETIZADOR") return "SYNTH";
        if (id == "ARPEJO")       return "ARPEGGIATOR";
        return id;
    }

    // O nome curto de um parâmetro, para debaixo de um botão: o do painel sem o que vem entre
    // parênteses ("Tempo (livre)" -> "TEMPO"), na língua dos nomes (inglês por omissão).
    juce::String nomeCurto (const char* nome)
    {
        auto t = N (juce::String::fromUTF8 (nome));
        if (t.containsChar ('('))
            t = t.upToFirstOccurrenceOf ("(", false, false).trimEnd();
        return upper (t);
    }

    // A voz de um pedal (as pílulas da esquerda): a primeira lista do painel, se tiver até 6 opções.
    bool eVoz (juce::RangedAudioParameter* p)
    {
        auto* c = dynamic_cast<juce::AudioParameterChoice*> (p);
        // (v1.10: as divisões do andamento são até doze, e veem-se sempre todas)
        return c != nullptr && c->paramID != "comp_ratio" && c->paramID != "reverb_mode2" && c->choices.size() >= 2 && c->choices.size() <= (c->paramID.endsWith ("_sync") || c->paramID == "slicer_pattern" || c->paramID == "reverb_mode" ? 12 : 6);
    }
}

PainelPropriedades::PainelPropriedades (BactoneProcessor& p, std::function<void (const juce::String&, juce::Component*)> menu)
    : proc (p), midiMenu (std::move (menu))
{
    tirar.fraca = true;
    tirar.onClick = [this] { if (onTirar != nullptr) onTirar (id); };
    ligar.comLed = true;
    ligar.peso = 800;
    ligar.px = 12.0f;
    tirar.px = 12.0f;
    ligar.onClick = [this]
    {
        if (auto* par = proc.params.getParameter (onParam))
        {
            par->beginChangeGesture();
            par->setValueNotifyingHost (par->getValue() > 0.5f ? 0.0f : 1.0f);
            par->endChangeGesture();
        }
    };
    addAndMakeVisible (tirar);
    addAndMakeVisible (ligar);
}

// --- A fila «My patches» (v0.73) ---

void FilaPatches::set (const juce::StringArray& n, int a)
{
    if (n == nomes && a == atual)
        return;
    nomes = n;
    atual = a;
    repaint();
}

void FilaPatches::setMarca (Marca m)
{
    if (m != marca)
    {
        marca = m;
        repaint();
    }
}

juce::Rectangle<float> FilaPatches::marcaArea() const
{
    if (atual < 0 || (marca != Marca::gravar && marca != Marca::desfazer))
        return {};
    const float k = juce::jlimit (0.7f, 1.2f, (float) getHeight() / 116.0f);
    const auto r = lugar (atual).reduced (7.0f * k);
    const float w = juce::jmin (r.getWidth() * 0.72f, juce::GlyphArrangement::getStringWidth (letra (13.0f * k, 700), T (marca == Marca::gravar ? "Gravar" : "Desfazer")) + 20.0f * k);
    return { r.getRight() - w, r.getY(), w, 26.0f * k };
}

juce::Rectangle<float> FilaPatches::gravarArea() const
{
    const auto b = getLocalBounds().toFloat().reduced (10.0f, 10.0f);
    const float w = juce::jmin (130.0f, b.getWidth() * 0.12f);
    return b.withLeft (b.getRight() - w);
}

juce::Rectangle<float> FilaPatches::lugar (int i) const
{
    const auto b = getLocalBounds().toFloat().reduced (10.0f, 10.0f);
    const auto g = gravarArea();
    const float gap = 8.0f;
    const float w = (g.getX() - gap - b.getX() - gap * 7.0f) / 8.0f;
    return { b.getX() + (float) i * (w + gap), b.getY(), w, b.getHeight() };
}

int FilaPatches::sitioDe (juce::Point<float> p) const
{
    if (gravarArea().contains (p))
        return -1;
    if (const auto m = marcaArea(); ! m.isEmpty() && m.expanded (6.0f).contains (p))
        return -3;
    for (int i = 0; i < 8; ++i)
        if (lugar (i).contains (p))
            return i;
    return -2;
}

void FilaPatches::paint (juce::Graphics& g)
{
    // (v0.88, o Grafite; maquete final) A caixa lisa; cada patch num lugar escuro com o número em cima e o
    // nome em baixo; os livres a tracejado; o que toca fica claro como um LED aceso (escolha do
    // utilizador, 16/12/2026).
    const auto b = getLocalBounds().toFloat();
    desenhaCartao (g, b, 8.0f);
    const float k = juce::jlimit (0.7f, 1.2f, b.getHeight() / 116.0f);
    for (int i = 0; i < 8; ++i)
    {
        const auto r = lugar (i).reduced (0.5f);
        const bool tem = nomes[i].isNotEmpty();
        const bool este = i == atual && tem;
        juce::Path forma;
        forma.addRoundedRectangle (r, 6.0f);
        if (este)
        {
            // O brilho à volta (duas camadas), o corpo claro com a luz ao meio e a borda quase branca.
            // v0.89: no esquema claro ao contrário (o corpo escuro), para se ver como o que toca.
            const bool claro = ambienteClaro();
            for (const auto& [mais, alfa] : { std::pair<float, float> { 5.0f, 0.09f }, { 2.5f, 0.16f } })
            {
                g.setColour ((claro ? ac : juce::Colour (0xffe1ebff)).withAlpha (alfa));
                g.fillRoundedRectangle (r.expanded (mais), 6.0f + mais);
            }
            juce::ColourGradient luz (juce::Colour (claro ? 0xff3a424b : 0xfff4f6f9), r.getCentreX(), r.getY() + r.getHeight() * 0.4f,
                                      juce::Colour (claro ? 0xff161a1e : 0xffd3d8df), r.getCentreX() + r.getWidth() * 0.6f, r.getY() + r.getHeight() * 0.4f, true);
            luz.addColour (0.6, juce::Colour (claro ? 0xff262c32 : 0xffe6e9ee));
            g.setGradientFill (luz);
            g.fillPath (forma);
            g.setColour (juce::Colour (claro ? 0xff14181c : 0xffeef1f4));
            g.strokePath (forma, juce::PathStrokeType (1.0f));
        }
        else if (tem)
        {
            g.setColour (fundo);
            g.fillPath (forma);
            g.setColour (borda);
            g.strokePath (forma, juce::PathStrokeType (1.0f));
        }
        else
        {
            juce::Path tracejado;
            const float tracos[] = { 4.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (tracejado, forma, tracos, 2);
            g.setColour (borda);
            g.fillPath (tracejado);
        }
        if (carregado == i)
        {
            g.setColour ((este ? juce::Colours::black : juce::Colours::white).withAlpha (0.06f));
            g.fillPath (forma);
        }
        auto d = r.reduced (12.0f * k, 9.0f * k);
        // v0.90 (o Live mode D5): o número grande e o nome mais forte, para ler ao longe.
        const bool grande = colours::pedais == ambiente::Cores::blocos;
        g.setColour (este ? juce::Colour (grande ? 0xff000000 : ambienteClaro() ? 0xffaab1b9 : 0xff525a63) : grande ? tx2 : mut);
        g.setFont (letra ((grande ? 28.0f : 12.5f) * k, grande ? 700 : 500));
        g.drawText (juce::String (i + 1), d.removeFromTop ((grande ? 30.0f : 16.0f) * k), juce::Justification::topLeft, false);
        g.setColour (este ? juce::Colour (ambienteClaro() ? 0xfff2f4f6 : 0xff101317) : tem ? tx2 : mut);
        g.setFont (letra (tem ? (grande ? 18.0f * k : juce::jmin (15.5f * k, 14.0f + 2.0f * k)) : 14.0f * k, tem ? (grande ? 700 : 600) : 400));
        g.drawFittedText (tem ? nomes[i] : T ("livre"), d.toNearestInt(), juce::Justification::bottomLeft, 2, 0.8f);
    }
    // (v1.08) A marca do patch que toca.
    if (const auto m = marcaArea(); ! m.isEmpty())
    {
        const bool grava = marca == Marca::gravar;
        const auto cor = grava ? ac : juce::Colour (ambienteClaro() ? 0xffaab1b9 : 0xff525a63);
        g.setColour (cor.withMultipliedAlpha (carregado == -3 ? 0.75f : 1.0f));
        if (grava)
            g.fillRoundedRectangle (m, 5.0f);
        else
            g.drawRoundedRectangle (m.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (grava ? (ac.getPerceivedBrightness() > 0.55f ? juce::Colour (0xff0d1115) : juce::Colours::white) : juce::Colour (ambienteClaro() ? 0xfff2f4f6 : 0xff101317));
        g.setFont (letra (13.0f * k, 700));
        g.drawFittedText (T (grava ? "Gravar" : "Desfazer"), m.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
    else if (marca == Marca::ponto && atual >= 0 && nomes[atual].isNotEmpty())
    {
        const auto r = lugar (atual).reduced (12.0f * k);
        g.setColour (juce::Colour (0xffe07a1f));
        g.fillEllipse (juce::Rectangle<float> (12.0f * k, 12.0f * k).withPosition (r.getRight() - 12.0f * k, r.getY()));
    }
    // «+ Gravar».
    const auto gr = gravarArea();
    if (carregado == -1)
    {
        g.setColour (up);
        g.fillRoundedRectangle (gr, 6.0f);
    }
    juce::Path tracejado, forma;
    forma.addRoundedRectangle (gr.reduced (0.5f), 6.0f);
    const float tracos[] = { 4.0f, 3.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (tracejado, forma, tracos, 2);
    g.setColour (borda2.brighter (0.15f));
    g.fillPath (tracejado);
    g.setColour (tx);
    g.setFont (letra (15.0f * k, 500));
    g.drawText ("+ " + T ("Gravar"), gr, juce::Justification::centred, false);
}

void FilaPatches::mouseDown (const juce::MouseEvent& e)
{
    carregado = sitioDe (e.position);
    repaint();
    if (e.mods.isPopupMenu() && carregado >= 0 && nomes[carregado].isNotEmpty() && onLongo != nullptr)
    {
        const int l = carregado;
        carregado = -2;
        onLongo (l);
    }
}

void FilaPatches::mouseUp (const juce::MouseEvent& e)
{
    const int antes = carregado;
    carregado = -2;
    repaint();
    if (antes == -2 || e.mods.isPopupMenu() || sitioDe (e.position) != antes)
        return;
    if (antes == -1)
    {
        if (onGravar != nullptr)
            onGravar();
        return;
    }
    if (antes == -3)
    {
        if (auto& f = marca == Marca::gravar ? onRegravar : onDesfazer; f != nullptr)
            f();
        return;
    }
    // Tocar e segurar (0,6 s) num lugar com patch: o menu.
    if (nomes[antes].isNotEmpty() && e.getLengthOfMousePress() >= 600 && onLongo != nullptr)
        onLongo (antes);
    else if (onToque != nullptr)
        onToque (antes);
}

// (v1.29) O que fica à vista com os parâmetros simples: o que se mexe a tocar. O que aqui não está só aparece nos completos; um pedal que
// aqui não está mostra sempre tudo.
static const juce::StringArray* simplesDoPedal (const juce::String& pedal)
{
    static const std::map<juce::String, juce::StringArray> lista {
        { "COMPRESSOR", { "comp_modo", "comp_sustain", "comp_level", "comp_mix" } },
        { "OCTAVER", { "oct_mode", "oct_level", "oct_up_mix", "oct_dry" } },
        { "BOOST", { "boost_voz", "boost_level", "boost_graves", "boost_treble" } },
        { "OVERDRIVE", { "od_voice", "od_drive", "od_tone", "od_level" } },
        { "PHASER", { "phaser_sync", "phaser_rate", "phaser_depth", "phaser_fb" } },
        { "UNIVIBE", { "univibe_mode", "univibe_sync", "univibe_rate", "univibe_depth", "univibe_level" } },
        { "AUTO-WAH", { "awah_sens", "awah_freq", "awah_q", "awah_level", "awah_estavel" } },
        { "SLICER", { "slicer_div", "slicer_depth", "slicer_filtro", "slicer_balanco" } },
        { "PARAM EQ", { "peq_low_gain", "peq_mid_gain", "peq_mid2_gain", "peq_high_gain", "peq_level" } },
        { "TREMOLO", { "trem_wave", "trem_sync", "trem_rate", "trem_depth" } },
        { "DELAY", { "delay_sync", "delay_tipo", "delay_time", "delay_fb", "delay_mix" } },
        // (a Tensão e o Shimmer só aparecem nos modos deles, e aí são o que mais conta)
        { "REVERB", { "reverb_mode", "reverb_size", "reverb_mix", "reverb_tom", "reverb_tensao", "reverb_oitava" } },
        { "CHORUS", { "chorus_modo", "chorus_sync", "chorus_rate", "chorus_depth", "chorus_mix" } },
        // (os dois motores: o polifónico e o antigo)
        { "SINTETIZADOR", { "synth_mix", "synth_nivel", "synth_brilho", "synth_espaco", "synth_sustain", "synth_novo", "synth_filter", "synth_env", "synth_reso" } },
        { "ARPEJO", { "arp_division", "arp_oitavas", "arp_tone", "arp_mix" } },
        { "GATE", { "gate_thresh", "gate_auto", "hum" } } };
    const auto it = lista.find (pedal);
    return it != lista.end() ? &it->second : nullptr;
}

bool PainelPropriedades::temSimples (const juce::String& pedal) { return simplesDoPedal (pedal) != nullptr; }

bool PainelPropriedades::parametroSimples (const juce::String& pedal, const juce::String& pid)
{
    const auto* l = simplesDoPedal (pedal);
    return l == nullptr || l->contains (pid);
}

void PainelPropriedades::setSimples (bool universal, const juce::StringArray& excecoes)
{
    const bool antes = modoSimples();
    simplesUniversal = universal;
    simplesExcecoes = excecoes;
    if (id.isNotEmpty() && modoSimples() != antes)
    {
        mostra (id);
        resized();
        repaint();
    }
}

int PainelPropriedades::escondidosMexidos() const
{
    // Com um som pronto escolhido, os escondidos são dele: não há nada a avisar.
    const int pronto = id == "AUTO-WAH" ? proc.somWahAgora() : id == "ARPEJO" ? proc.somArpAgora() : id == "SLICER" ? proc.somSlicerAgora() : id == "PARAM EQ" ? proc.somEqAgora()
                     : ! BactoneProcessor::sonsDoPedal (id).empty() ? proc.somDoPedalAgora (id) : -1;
    int n = 0;
    if (pronto < 0)
        for (const auto& pid : escondidos)
            if (auto* p = proc.params.getParameter (pid))
                n += std::abs (p->getValue() - p->getDefaultValue()) > 0.004f ? 1 : 0;
    return n;
}

void PainelPropriedades::mostra (const juce::String& novo)
{
    id = novo;
    escondidos.clear();
    textoEstavel = {};
    completo.reset();
    eqModo = proc.eqModo();
    auto e = especDoPainel (id, eqModo);
    const bool canal = id == "CLEAN" || id == "CRUNCH" || id == "LEAD";
    // O nome: o da pílula (por extenso) para os pedais das filas; o do painel para os outros.
    titulo = BactoneProcessor::pedalOnParam (id) != nullptr ? tituloDoPedal (id) : e.titulo;
    onParam = e.onId != nullptr ? e.onId : "";
    vozParam = {};
    vozParam2 = {};
    seletor2Param = {};
    knobs.clear();
    faders.clear();
    vozes.clear();
    bandas.clear();
    acoes.clear();
    botoesLooper.clear();
    passosArp.reset();
    passosSlicer.reset();
    barraWah.reset();
    curvaViva.reset();
    paginaArp.reset();
    somDoArp.reset();
    prontos.reset();
    visorNam.reset();
    ruido = {};
    // (v1.29) O interruptor da gaveta: aceso com todos os parâmetros, apagado só com os simples.
    if (temSimples (id))
    {
        completo = std::make_unique<PilulaTexto> ("COMPLETO");
        completo->botao = true;
        completo->setComponentID ("completo:");
        completo->escolhida = ! modoSimples();
        completo->onClick = [this]
        {
            // (a gaveta refaz-se e este botão com ela: fica para depois do clique)
            juce::MessageManager::callAsync ([eu = juce::Component::SafePointer<PainelPropriedades> (this), pedal = id, s = ! modoSimples()]
            {
                if (eu != nullptr && eu->onSimples != nullptr)
                    eu->onSimples (pedal, s);
            });
        };
        addAndMakeVisible (*completo);
    }
    if (id == "ARPEJO" && ! modoSimples())
    {
        passosArp = std::make_unique<PassosArpejo> (proc);
        addAndMakeVisible (*passosArp);
    }
    if (id == "SLICER" && ! modoSimples())
    {
        passosSlicer = std::make_unique<PassosSlicer> (proc);
        addAndMakeVisible (*passosSlicer);
    }
    if (id == "AUTO-WAH")
    {
        barraWah = std::make_unique<BarraWah> (proc);
        addAndMakeVisible (*barraWah);
    }
    if (id == "PARAM EQ" && ! compacto)
    {
        curvaViva = std::make_unique<CurvaViva> (proc);
        addAndMakeVisible (*curvaViva);
    }
    if (! modoSimples() && (id == "ARPEJO" || id == "DELAY" || id == "REVERB" || id == "AUTO-WAH" || id == "PARAM EQ" || id == "SINTETIZADOR" || id == "SLICER"))
    {
        // (v1.22: também o Delay) Se os botões não chegam aos 44 px, vão a duas páginas e este botão troca de uma para a outra.
        paginaArp = std::make_unique<PilulaTexto> (juce::String::fromUTF8 ("MAIS ›"));
        paginaArp->botao = true;
        paginaArp->setComponentID (id == "DELAY" ? "delay_pagina:" : id == "REVERB" ? "reverb_pagina:" : id == "AUTO-WAH" ? "awah_pagina:" : id == "SINTETIZADOR" ? "synth_pagina:" : id == "SLICER" ? "slicer_pagina:" : id == "PARAM EQ" ? "peq_pagina:" : "arp_pagina:");
        paginaArp->onClick = [this]
        {
            auto& vista = id == "DELAY" ? paginaDelayVista : id == "REVERB" ? paginaReverbVista : id == "AUTO-WAH" ? paginaWahVista : id == "SINTETIZADOR" ? paginaSynthVista : id == "SLICER" ? paginaSlicerVista : id == "PARAM EQ" ? paginaEqVista : paginaArpVista;
            vista = (vista + 1) % (id == "PARAM EQ" || id == "ARPEJO" ? 3 : 2);
            resized();
            repaint();
        };
        addChildComponent (*paginaArp);
    }
    looperEstado = looperCamadas = -1;
    podeTirar = BactoneProcessor::pedalOnParam (id) != nullptr;

    auto param = [this] (const char* pid) { return dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (pid)); };
    // (v0.67, ecrã R1) Sem o pedal desenhado à esquerda: o painel tem os botões todos do pedal
    // (também os que eram da cara: as 7 bandas do EQ, os seletores, os interruptores).
    compacto = false;
    itensNoPedal.clear();
    juce::StringArray feitos;
    auto junta = [&] (const juce::String& pid, const juce::String& nome)
    {
        auto* par = param (pid.toRawUTF8());
        if (par == nullptr || feitos.contains (pid) || pid == onParam || (id == "PEDAL NAM" && ! mostraNoPedalNam (pid))
            || (pid == "reverb_tensao" && ! reverbNoModo (3)) || (pid == "reverb_oitava" && ! reverbNoModo (5)) || ((pid == "chorus_cor" || pid == "chorus_lowcut") && ! chorusLargo())
            || (pid == "reverb_bal" && ! reverbComDois())
            || (pid == "arp_wave" && proc.somDoArpejo() >= 0)   // (v1.27) com um som do Synth, a onda não conta
            || (id == "SINTETIZADOR" && ! synthMostra (pid)))   // (v1.12) o Equilíbrio só com um 2.º modo
            return;
        feitos.add (pid);
        if (escondeNoSimples (pid))
        {
            escondidos.add (pid);
            return;
        }
        if (dynamic_cast<juce::AudioParameterBool*> (par) != nullptr)
        {
            // Um interruptor: uma pílula que se liga (acesa com o parâmetro ligado).
            auto b = std::make_unique<PilulaTexto> (nome);
            b->peso = 800;
            b->traduzido = true;   // (o nome já vem na língua dos nomes)
            b->setComponentID (pid);
            b->onClick = [this, pid]
            {
                if (pid == "synth_novo" && proc.somPoliAgora() < 0)   // (v1.26) entra já com um som pronto
                {
                    proc.aplicaSomPoli ((int) proc.params.getRawParameterValue ("synth_som")->load());
                    proc.synthNovoAoNivel();   // (v1.27) e ao volume da guitarra
                    return;
                }
                if (auto* q = proc.params.getParameter (pid))
                {
                    q->beginChangeGesture();
                    q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f);
                    q->endChangeGesture();
                }
            };
            addAndMakeVisible (*b);
            acoes.push_back (std::move (b));
            return;
        }
        // A primeira lista curta em pílulas (a voz); as outras são seletores rotativos (cabem).
        // (v0.91: o modo e os díodos do Overdrive têm mais posições, mas continuam nos seletores)
        if ((eVoz (par) || pid == "od_voice") && id != "ARPEJO" && id != "LOOPER" && id != "AUTO-WAH" && id != "SINTETIZADOR" && id != "SLICER" && vozParam.isEmpty())
        {
            vozParam = pid;
            return;
        }
        // (13/12/2026, pedido do utilizador) A 2.ª lista curta num seletor como o do modo, e não num botão.
        if ((eVoz (par) || pid == "od_diode") && id != "LOOPER" && id != "AUTO-WAH" && id != "SINTETIZADOR" && id != "EQ" && id != "ARPEJO" && id != "SLICER" && seletor2Param.isEmpty()
            && dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (vozParam)) != nullptr)
        {
            seletor2Param = pid;
            return;
        }
        auto k = std::make_unique<AmpKnob> (*par, nome);
        k->fader = id == "EQ";   // (v0.85) as bandas do EQ são faders de consola
        k->onRightClick = midiMenu;
        k->setTooltip (ajuda::parametro (pid));
        if (pid == "slicer_pattern")   // escolher um padrão feito sai do «Meu padrão»
            k->onChange = [this] { escreveParam ("slicer_meu", 0.0f); };
        addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
    };
    if (id == "EQ")
    {
        // As vozes do EQ são onde entra (FRENTE · LOOP · POST); as 7 bandas são botões.
        vozParam = "geq_pos";
        feitos.add ("geq_pos");
        feitos.add ("geq_dez");
        for (int b = 0; b < fx::GraphicEq::bandCount (eqModo); ++b)   // (v1.12) 7, ou 10 com o interruptor
        {
            const auto pid = BactoneProcessor::eqBandaId (eqModo, b);
            if (auto* par = param (pid))
            {
                // «EQ 7 bandas 100 Hz» / «7-Band EQ 100 Hz» -> «100 HZ» (já na língua dos nomes)
                const auto nome = par->getName (60);
                junta (juce::String (pid), (nome.contains ("bandas ") ? nome.fromFirstOccurrenceOf ("bandas ", false, false)
                                                                          : nome.fromLastOccurrenceOf ("EQ ", false, false)));
            }
        }
        // (v1.20) E o Nível, o último fader, como nos EQ de pedaleira.
        if (param ("geq_level") != nullptr)
            junta ("geq_level", upper (N (juce::String::fromUTF8 ("Nível"))));
    }
    else
    {
        // Os pedais desenhados das filas: só os da cara, pela ordem dela (os outros estão em «Todos
        // os ajustes ›», como antes); com o nome do painel, se o tiver.
        const auto naCara = PedalDesenhado::paramsNaCara (id);
        const bool comDesenho = BactoneProcessor::pedaisDasFilas().contains (id) && PedalDesenhado::temDesenho (id);
        if (comDesenho)
            for (const auto& pid : naCara)
                for (const auto& item : e.items)
                    if (pid == item.paramId)
                        junta (pid, nomeCurto (item.name));
        for (const auto& item : e.items)
        {
            if (id == "LOOPER" && juce::String (item.paramId) != "loop_level")
                continue;   // o Looper: só o nível (a meia velocidade e o um só botão são pílulas)
            // (v1.08) O Som, o Tom e os Ataques do arpejador também: sem «Todos os ajustes ›» não se chegava a eles.
            if (id == "ARPEJO" && juce::String (item.paramId) == "arp_pos")
                continue;   // (tem botão próprio)
            if (comDesenho && ! naCara.contains (item.paramId) && juce::String (item.paramId) != "comp_estavel")   // (não está na cara do pedal desenhado)
            {
                // (fora da cara só passa a voz, a primeira lista curta: a Sincronia do delay...)
                auto* par = param (item.paramId);
                if (par == nullptr || ! eVoz (par) || ! vozParam.isEmpty())
                    continue;
            }
            junta (item.paramId, canal ? upper (T (item.name)) : nomeCurto (item.name));
        }
        // Os que só estavam na cara do pedal (os interruptores do octaver, a forma do tremolo...).
        // O nome sem o do pedal à frente («OCTAVER DRY CUT» -> «DRY CUT»).
        for (const auto& pid : naCara)
            if (auto* par = param (pid.toRawUTF8()))
            {
                // (o nome do parâmetro sem o do pedal, antes de o traduzir: «Tremolo Depth» -> «Depth»)
                auto bruto = par->getName (60);
                for (const auto& prefixo : { id, titulo, juce::String (N (titulo)) })
                    if (prefixo.isNotEmpty() && bruto.startsWithIgnoreCase (prefixo + " ") && bruto.length() > prefixo.length() + 1)
                    {
                        bruto = bruto.substring (prefixo.length() + 1);
                        break;
                    }
                // (o getName já vem na língua dos nomes: não se traduz outra vez)
                if (bruto.containsChar ('('))
                    bruto = bruto.upToFirstOccurrenceOf ("(", false, false).trimEnd();
                junta (pid, upper (bruto));
            }
    }
    if (id == "ARPEJO")
    {
        // (v0.76) Onde o arpejo entra: um botão que passa por EM FRENTE, NO LOOP e EM POST.
        auto b = std::make_unique<PilulaTexto> (N ("EM FRENTE"));
        b->peso = 800;
        b->traduzido = true;
        b->escolhida = true;
        b->setComponentID ("arp_pos:");
        b->onClick = [this]
        {
            proc.setArpPos (((int) proc.params.getRawParameterValue ("arp_pos")->load() + 1) % 3);
        };
        if (modoSimples())
            escondidos.add ("arp_pos");
        else
        {
            addAndMakeVisible (*b);
            acoes.push_back (std::move (b));
        }
    }
    if (id == "PHASER")
    {
        // (v1.23) Como varre: um menu (as pílulas já são da Sincronia e dos Andares).
        auto b = std::make_unique<PilulaTexto> (juce::String());
        b->peso = 800;
        b->traduzido = true;
        b->setComponentID ("phaser_modo:");
        auto* alvo = b.get();
        b->onClick = [this, alvo]
        {
            juce::PopupMenu m;
            const int agora = (int) proc.params.getRawParameterValue ("phaser_modo")->load();
            for (int i = 0; i < BactoneProcessor::phaserModoNames.size(); ++i)
                m.addItem (i + 1, N (BactoneProcessor::phaserModoNames[i]), true, i == agora);
            juce::Component::SafePointer<PainelPropriedades> eu (this);
            m.setLookAndFeel (aspetoDosMenus (*this));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (alvo), [eu] (int r)
            {
                if (eu != nullptr && r > 0)
                    eu->escreveParam ("phaser_modo", (float) (r - 1));
            });
        };
        addAndMakeVisible (*b);
        acoes.push_back (std::move (b));
    }
    if (id == "EQ")
    {
        // (v1.24) Os sons prontos, num menu; o Exato (cada fader dá o que marca) entra ligado em quem ainda não mexeu em nada.
        proc.poeGeqExatoSePlano();
        auto ex = std::make_unique<PilulaTexto> (N ("EXATO"));
        ex->peso = 800;
        ex->traduzido = true;
        ex->setComponentID ("geq_exato");   // (acende com o parâmetro)
        ex->onClick = [this] { escreveParam ("geq_exato", proc.params.getRawParameterValue ("geq_exato")->load() > 0.5f ? 0.0f : 1.0f); };
        addAndMakeVisible (*ex);
        acoes.push_back (std::move (ex));
        // (v0.85, pedido do utilizador) «Modo fino»: liga-se e desliga-se com o dedo (no ecrã tátil
        // não há Shift); ligado, os faders andam 4 vezes menos.
        auto b = std::make_unique<PilulaTexto> (N ("MODO FINO"));
        b->peso = 800;
        b->traduzido = true;
        b->escolhida = AmpKnob::modoFino;
        b->setComponentID ("eq_fino:");
        auto* bp = b.get();
        b->onClick = [bp]
        {
            AmpKnob::modoFino = ! AmpKnob::modoFino;
            bp->escolhida = AmpKnob::modoFino;
            bp->repaint();
        };
        addAndMakeVisible (*b);
        acoes.push_back (std::move (b));
        // (v1.12) «10 bandas»: troca as 7 de oitava pelas 10 de 2/3 de oitava (cada modo guarda os seus faders); a gaveta refaz-se.
        auto d = std::make_unique<PilulaTexto> (N ("10 BANDAS"));
        d->peso = 800;
        d->traduzido = true;
        d->escolhida = eqModo == 1;
        d->setComponentID ("eq_dez:");
        d->onClick = [this]
        {
            if (auto* par = proc.params.getParameter ("geq_dez"))
                par->setValueNotifyingHost (par->getValue() > 0.5f ? 0.0f : 1.0f);
        };
        addAndMakeVisible (*d);
        acoes.push_back (std::move (d));
        // (o último, para o layout o pôr na fila de cima, ao lado do Post)
        auto sons = std::make_unique<PilulaTexto> (upper (T ("Sons")) + juce::String::fromUTF8 (" ▾"));
        sons->peso = 800;
        sons->traduzido = true;
        sons->setComponentID ("geq_som:");
        auto* alvo = sons.get();
        sons->onClick = [this, alvo]
        {
            juce::PopupMenu m;
            for (int i = 0; i < (int) BactoneProcessor::sonsGeq().size(); ++i)
                m.addItem (i + 1, N (BactoneProcessor::sonsGeq()[(size_t) i].nome), true, i == proc.somGeqAgora());
            juce::Component::SafePointer<PainelPropriedades> eu (this);
            m.setLookAndFeel (aspetoDosMenus (*this));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (alvo), [eu] (int r)
            {
                if (eu != nullptr && r > 0)
                    eu->proc.aplicaSomGeq (r - 1);
            });
        };
        addAndMakeVisible (*sons);
        acoes.push_back (std::move (sons));
    }
    if (id == "LOOPER")
    {
        // Os quatro botões grandes (v0.37): cores fixas por ação, iguais em todos os ambientes.
        auto& looper = proc.looper;
        using Estado = loop::Looper::State;
        const std::tuple<const char*, juce::uint32, std::function<void()>> lista[] {
            { "GRAVAR / SOBREPOR", 0xffff4d4d, [&looper] { looper.press(); } },   // (o ciclo de sempre)
            { "TOCAR / PARAR", 0xff34d07f, [&looper]
              {
                  // Parado: volta a tocar do início; a gravar, a tocar ou a sobrepor: para.
                  if (looper.getState() == Estado::stopped)
                      looper.press();
                  else if (looper.getState() != Estado::empty)
                      looper.stop();
              } },
            { "DESFAZER", 0xff5b8cff, [&looper] { looper.undo(); } },
            { "APAGAR LOOP", 0xffb4b9c2, [&looper] { looper.clear(); } } };
        for (const auto& [texto, cor, faz] : lista)
        {
            auto b = std::make_unique<BotaoLooper> (juce::String::fromUTF8 (texto), juce::Colour (cor));
            b->onCarrega = faz;
            addAndMakeVisible (*b);
            botoesLooper.push_back (std::move (b));
        }
        // O pedal MIDI do Looper aprende-se no GRAVAR (clique direito).
        botoesLooper[0]->onRightClick = [this] (juce::Component* c) { if (midiMenu != nullptr) midiMenu ("loop_btn", c); };
        // A meia velocidade e o modo de um só botão (para um pedal MIDI): pílulas que se ligam.
        for (const auto& [texto, pid] : { std::pair<const char*, const char*> { "AO COMPASSO", "loop_quant" }, { "½ VELOCIDADE", "loop_half" }, { "MIDI: UM BOTÃO", "loop_1btn" }, { "AO CONTRÁRIO", "loop_reverse" } })
        {
            auto b = std::make_unique<PilulaTexto> (juce::String::fromUTF8 (texto));
            b->peso = 800;
            b->nome = true;   // são parâmetros (loop_half, loop_1btn)
            b->setComponentID (pid);
            const juce::String pidS (pid);
            b->onClick = [this, pidS]
            {
                if (auto* par = proc.params.getParameter (pidS))
                {
                    par->beginChangeGesture();
                    par->setValueNotifyingHost (par->getValue() > 0.5f ? 0.0f : 1.0f);
                    par->endChangeGesture();
                }
            };
            addAndMakeVisible (*b);
            acoes.push_back (std::move (b));
        }
        // (v1.23) O resto num menu: refazer, o desgaste das camadas, desvanecer ao parar, e o loop num ficheiro.
        auto mais = std::make_unique<PilulaTexto> (juce::String::fromUTF8 ("MAIS ▾"));
        mais->peso = 800;
        mais->setComponentID ("loop_mais:");
        auto* alvo = mais.get();
        mais->onClick = [this, alvo] { menuDoLooper (alvo); };
        addAndMakeVisible (*mais);
        acoes.push_back (std::move (mais));
    }
    if (id == "OVERDRIVE")
    {
        // (v0.91) As receitas (F1), igualar o volume (F6) e o ruído que o ajuste levanta (F2).
        auto receitas = std::make_unique<PilulaTexto> (juce::String::fromUTF8 ("RECEITAS ▾"));
        receitas->peso = 800;
        receitas->setComponentID ("od_receitas:");
        auto* rp = receitas.get();
        receitas->onClick = [this, rp]
        {
            juce::PopupMenu m;
            const auto& lista = BactoneProcessor::receitasOd();
            for (int i = 0; i < (int) lista.size(); ++i)
                m.addItem (i + 1, T (lista[(size_t) i].nome));
            juce::Component::SafePointer<PainelPropriedades> eu (this);
            m.setLookAndFeel (aspetoDosMenus (*this));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rp), [eu] (int r)
            {
                if (eu != nullptr && r > 0)
                    eu->proc.aplicaReceitaOd (r - 1);
            });
        };
        addAndMakeVisible (*receitas);
        acoes.push_back (std::move (receitas));
        auto igualar = std::make_unique<PilulaTexto> ("IGUALAR VOLUME");
        igualar->peso = 800;
        igualar->setComponentID ("od_igualar:");
        igualar->onClick = [this] { proc.igualarOd.pede(); };
        addAndMakeVisible (*igualar);
        acoes.push_back (std::move (igualar));
    }
    if (id == "COMPRESSOR")
    {
        // (v1.08) Igualar volume, como no Overdrive e no pedal NAM.
        auto igualar = std::make_unique<PilulaTexto> ("IGUALAR VOLUME");
        igualar->peso = 800;
        igualar->setComponentID ("comp_igualar:");
        igualar->onClick = [this] { proc.igualarComp.pede(); };
        addAndMakeVisible (*igualar);
        acoes.push_back (std::move (igualar));
    }
    if (id == "PARAM EQ" && ! compacto)
    {
        auto achar = std::make_unique<PilulaTexto> ("ACHAR ASPEREZA");
        achar->peso = 800;
        achar->setComponentID ("peq_achar:");
        achar->onClick = [this]
        {
            if (curvaViva != nullptr && ! locked)
            {
                paginaEqVista = 0;
                resized();
                curvaViva->procuraAspereza();
            }
        };
        addAndMakeVisible (*achar);
        acoes.push_back (std::move (achar));
    }
    if (id == "PEDAL NAM")
    {
        // (v1.06) O modelo numa caixa como a do amp: tocar abre a lista dos pedais, ‹ › passam ao anterior e ao seguinte.
        visorNam = std::make_unique<ChipButton>();
        visorNam->caraCor = colours::ac;
        visorNam->rotulo = juce::String::fromUTF8 ("PEDAL · MODELO NAM");
        visorNam->onClick = [this]
        {
            if (auto* palco = findParentComponentOfClass<StageView>())
                palco->openNamPanel (NamPanel::captura);
        };
        visorNam->onStep = [this] (int dir)
        {
            if (auto* palco = findParentComponentOfClass<StageView>())
                palco->passoCaptura (dir);
        };
        addAndMakeVisible (*visorNam);
        auto igualar = std::make_unique<PilulaTexto> ("IGUALAR VOLUME");
        igualar->peso = 800;
        igualar->setComponentID ("nam_igualar:");
        igualar->onClick = [this] { proc.igualarNam.pede(); };
        addAndMakeVisible (*igualar);
        acoes.push_back (std::move (igualar));
    }
    refazVozes();
    tirar.setVisible (false);   // (v0.72: saiu; tira-se arrastando o pedal para fora da fila)
    ligar.setVisible (onParam.isNotEmpty() && ! compacto);   // (compacto: o footswitch do pedal)
    refresh ({}, {});
    resized();
    repaint();
}

// (v0.92, F5; v1.06) Escolher o modelo do pedal NAM: carrega-o e liga o pedal, para se ouvir.
bool poeCapturaOd (BactoneProcessor& proc, const juce::File& f, juce::String& erro)
{
    if (! proc.loadCapturaOd (f, erro))
        return false;
    if (auto* par = proc.params.getParameter ("nam_on"); par != nullptr && par->getValue() < 0.5f)
    {
        par->beginChangeGesture();
        par->setValueNotifyingHost (1.0f);
        par->endChangeGesture();
    }
    return true;
}

void PainelPropriedades::refazVozes()
{
    // As pílulas de cada grupo: o 1.º com o id «i», o 2.º com «100 + i».
    vozes.clear();
    seletor.reset();
    seletor2.reset();
    // (v0.72) A voz de um pedal (o modo) num seletor rotativo; as pílulas ficam, escondidas, para o resto
    // (o EQ continua com FRENTE · LOOP · POST em pílulas).
    if (auto* cv = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (vozParam));
        cv != nullptr && vozParam != "geq_pos" && id != "LOOPER" && ! compacto && cv->choices.size() >= 2 && (cv->choices.size() <= 8 || vozParam == "od_voice" || vozParam.endsWith ("_sync")))
    {
        seletor = std::make_unique<SeletorRotativo>();
        seletor->nomes = cv->choices;
        seletor->ordem = BactoneProcessor::getOrdemSync (vozParam);
        seletor->escolhido = cv->getIndex();
        if (vozParam == "od_voice")
        {
            // (v0.91) O modo do Overdrive num menu com grupos: os overdrives e as distorções.
            seletor->rotulo = "Modo";
            SeletorRotativo::Grupo od { "Overdrive", {} }, dist { juce::String::fromUTF8 ("Distorção"), {} };
            for (int v = 0; v < fx::Overdrive::numVoices; ++v)
                (fx::Overdrive::modoDistorcao (v) ? dist : od).itens.push_back (v);
            seletor->grupos = { od, dist };
        }
        const auto pid = vozParam;
        seletor->onEscolhe = [this, pid] (int i)
        {
            if (auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (pid)))
            {
                par->beginChangeGesture();
                par->setValueNotifyingHost (par->convertTo0to1 ((float) i));
                par->endChangeGesture();
            }
        };
        addAndMakeVisible (*seletor);
        if (auto* c2 = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (seletor2Param)))
        {
            seletor2 = std::make_unique<SeletorRotativo>();
            seletor2->nomes = c2->choices;
            seletor2->ordem = BactoneProcessor::getOrdemSync (seletor2Param);
            seletor2->escolhido = c2->getIndex();
            const auto pid2 = seletor2Param;
            if (pid2 == "od_diode")
            {
                // (v1.06, pedido do utilizador: «o overdrive está uma salgalhada») Os díodos também num menu, com os nomes inteiros.
                seletor2->rotulo = juce::String::fromUTF8 ("Díodos");
                SeletorRotativo::Grupo todos { juce::String::fromUTF8 ("Díodos"), {} };
                for (int v = 0; v < c2->choices.size(); ++v)
                    todos.itens.push_back (v);
                seletor2->grupos = { todos };
            }
            seletor2->onEscolhe = [this, pid2] (int i)
            {
                if (auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (pid2)))
                {
                    par->beginChangeGesture();
                    par->setValueNotifyingHost (par->convertTo0to1 ((float) i));
                    par->endChangeGesture();
                }
                if (pid2 == "slicer_pattern")   // (v1.23) escolher um padrão feito sai do «Meu padrão»
                    escreveParam ("slicer_meu", 0.0f);
            };
            addAndMakeVisible (*seletor2);
        }
    }
    // (v1.23) O Auto-wah: em vez do tipo de filtro, os sons prontos. Os ajustes do filtro estão em «MAIS ›».
    if (id == "PARAM EQ" && ! compacto)
    {
        seletor = std::make_unique<SeletorRotativo>();
        for (const auto& s : BactoneProcessor::sonsEq())
            seletor->nomes.add (s.nome);
        seletor->escolhido = proc.somEqAgora();
        seletor->onEscolhe = [this] (int i) { proc.aplicaSomEq (i); };
        addAndMakeVisible (*seletor);
    }
    if (id == "ARPEJO" && ! compacto)   // (v1.25) os sons prontos; o padrão está em «MAIS ›»
    {
        seletor = std::make_unique<SeletorRotativo>();
        for (const auto& som : BactoneProcessor::sonsArp())
            seletor->nomes.add (som.nome);
        seletor->escolhido = proc.somArpAgora();
        seletor->onEscolhe = [this] (int i) { proc.aplicaSomArp (i); };
        addAndMakeVisible (*seletor);
        arpEraClassico = proc.somDoArpejo() < 0;
        somDoArp = std::make_unique<PilulaTexto> (nomeDoSomArp());
        somDoArp->botao = true;
        somDoArp->traduzido = true;
        somDoArp->setComponentID ("arp_som:");
        somDoArp->onClick = [this]
        {
            juce::Component::SafePointer<PainelPropriedades> eu (this);
            auto m = menuDoSomArp();
            m.setLookAndFeel (aspetoDosMenus (*this));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (somDoArp.get()), [eu] (int r)
            {
                if (eu != nullptr && r > 0)
                    eu->escolheSomArp (r);
            });
        };
        addAndMakeVisible (*somDoArp);
    }
    if (id == "SINTETIZADOR" && ! compacto)   // (v1.25) também com sons prontos; a onda e o resto em «MAIS ›»
    {
        seletor = std::make_unique<SeletorRotativo>();
        const bool novo = proc.params.getRawParameterValue ("synth_novo")->load() > 0.5f;
        if (novo)
        {
            // (v1.26) O polifónico: à esquerda as famílias, à direita os sons da escolhida. Mudar de família põe o primeiro dela.
            using Poli = synth::SintePoli;
            synthFamilia = Poli::categoriaDoSom (proc.somPoliAgora());
            for (int c = 0; c < Poli::numCategorias; ++c)
                seletor->nomes.add (juce::String::fromUTF8 (Poli::nomeDaCategoria (c)));
            seletor->escolhido = synthFamilia;
            auto daFamilia = [] (int familia) { std::vector<int> r; for (int i = 0; i < Poli::numSons(); ++i) if (Poli::categoriaDoSom (i) == familia) r.push_back (i); return r; };
            seletor->onEscolhe = [this, daFamilia] (int c)
            {
                if (const auto sons = daFamilia (c); ! sons.empty() && c != synthFamilia)
                    proc.aplicaSomPoli (sons.front());
            };
            synthSons = daFamilia (synthFamilia);
            seletor2 = std::make_unique<SeletorRotativo>();
            for (int i : synthSons)
                seletor2->nomes.add (BactoneProcessor::sonsPoliNomes[i]);
            seletor2->escolhido = (int) (std::find (synthSons.begin(), synthSons.end(), proc.somPoliAgora()) - synthSons.begin());
            seletor2->onEscolhe = [this] (int i) { if (i >= 0 && i < (int) synthSons.size()) proc.aplicaSomPoli (synthSons[(size_t) i]); };
            addAndMakeVisible (*seletor2);
        }
        else
        {
            for (const auto& som : BactoneProcessor::sonsSynth())
                seletor->nomes.add (som.nome);
            seletor->escolhido = proc.somSynthAgora();
            seletor->onEscolhe = [this] (int i) { proc.aplicaSomSynth (i); };
        }
        addAndMakeVisible (*seletor);
    }
    if (id == "SLICER" && ! compacto)   // (v1.26) o mesmo; os padrões feitos estão em «MAIS ›»
    {
        seletor = std::make_unique<SeletorRotativo>();
        for (const auto& som : BactoneProcessor::sonsSlicer())
            seletor->nomes.add (som.nome);
        seletor->escolhido = proc.somSlicerAgora();
        seletor->onEscolhe = [this] (int i) { proc.aplicaSomSlicer (i); };
        addAndMakeVisible (*seletor);
    }
    if (! compacto && ! BactoneProcessor::sonsDoPedal (id).empty())
    {
        prontos = std::make_unique<PilulaTexto> (nomeDoPronto());
        prontos->botao = true;
        prontos->traduzido = true;
        prontos->setComponentID ("prontos:");
        prontos->onClick = [this]
        {
            juce::Component::SafePointer<PainelPropriedades> eu (this);
            auto m = menuDosProntos();
            m.setLookAndFeel (aspetoDosMenus (*this));
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (prontos.get()), [eu] (int r)
            {
                if (eu != nullptr && r > 0)
                    eu->escolhePronto (r);
            });
        };
        addAndMakeVisible (*prontos);
    }
    if (id == "AUTO-WAH" && ! compacto)
    {
        seletor = std::make_unique<SeletorRotativo>();
        for (const auto& s : BactoneProcessor::sonsWah())
            seletor->nomes.add (s.nome);
        seletor->escolhido = proc.somWahAgora();
        seletor->onEscolhe = [this] (int i) { proc.aplicaSomWah (i); };
        addAndMakeVisible (*seletor);
    }
    for (int grupo = 0; grupo < 2; ++grupo)
    {
        const auto pid = grupo == 0 ? vozParam : vozParam2;
        auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (pid));
        if (c == nullptr)
            continue;
        // O EQ: FRENTE · LOOP · POST, por esta ordem (as opções do parâmetro são Loop, Frente, Post).
        const bool eq = pid == "geq_pos";
        for (int k = 0; k < c->choices.size(); ++k)
        {
            const int i = eq && k < 2 ? 1 - k : k;
            auto b = std::make_unique<PilulaTexto> (eq ? juce::String (i == 1 ? "Frente" : i == 0 ? "Loop" : "Post") : c->choices[i]);
            b->nome = true;
            b->setComponentID (juce::String (grupo * 100 + i));
            b->onClick = [this, pid, i]
            {
                if (auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (pid)))
                {
                    par->beginChangeGesture();
                    par->setValueNotifyingHost (par->convertTo0to1 ((float) i));
                    par->endChangeGesture();
                }
            };
            addChildComponent (*b);
            b->setVisible (seletor == nullptr);
            vozes.push_back (std::move (b));
        }
    }
}

juce::String PainelPropriedades::getTituloMostrado() const
{
    return upper (N (titulo));
}

bool PainelPropriedades::mostraNoPedalNam (const juce::String& pid) const
{
    // Os quatro da cara, sempre; os outros só se um patch de antes (a captura no Overdrive) os usa.
    if (! juce::StringArray { "nam_hicut", "nam_bright", "nam_mid", "nam_mid_freq" }.contains (pid))
        return true;
    auto* p = proc.params.getParameter (pid == "nam_mid_freq" ? juce::String ("nam_mid") : pid);
    return p != nullptr && std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-3f;
}

juce::StringArray PainelPropriedades::getKnobIds() const
{
    juce::StringArray l;
    for (const auto& k : knobs)
        l.add (k->getParamId());
    return l;
}

std::vector<AmpKnob*> PainelPropriedades::getKnobs() const
{
    std::vector<AmpKnob*> l;
    for (const auto& k : knobs)
        l.push_back (k.get());
    return l;
}

bool PainelPropriedades::synthMostra (const juce::String& pid) const
{
    // Os botões que cada motor do Synth usa.
    static const juce::StringArray soDoNovo { "synth_brilho", "synth_espaco", "synth_larga", "synth_oitava", "synth_toque", "synth_cresce", "synth_nivel" },
                                   soDoAntigo { "synth_filter", "synth_env", "synth_wave", "synth_reso", "synth_queda", "synth_sub", "synth_detune", "synth_polos" };
    return ! (proc.params.getRawParameterValue ("synth_novo")->load() > 0.5f ? soDoAntigo : soDoNovo).contains (pid);
}

void PainelPropriedades::refresh (const juce::String& learningId, const juce::StringArray& learnedIds)
{
    if (id.isEmpty())
        return;
    // O EQ com outro número de bandas: refaz-se.
    if (id == "EQ" && eqModo != proc.eqModo())
    {
        mostra (id);
        return;
    }
    if (id == "SINTETIZADOR" && getKnobIds().contains ("synth_brilho") != (proc.params.getRawParameterValue ("synth_novo")->load() > 0.5f))
    {
        mostra (id);   // o outro motor tem outros botões
        return;
    }
    if (const int som = id == "SINTETIZADOR" ? proc.somPoliAgora() : -1; som >= 0 && seletor2 != nullptr)
    {
        if (synth::SintePoli::categoriaDoSom (som) != synthFamilia)
        {
            mostra (id);   // outra família, outros sons
            return;
        }
        if (const int qual = (int) (std::find (synthSons.begin(), synthSons.end(), som) - synthSons.begin()); seletor2->escolhido != qual)
        {
            seletor2->escolhido = qual;
            seletor2->repaint();
        }
    }
    if (id == "REVERB")
        if (const auto ids = getKnobIds(); ids.contains ("reverb_tensao") != reverbNoModo (3) || ids.contains ("reverb_oitava") != reverbNoModo (5)
                                         || (ids.contains ("reverb_bal") != reverbComDois() && ! escondeNoSimples ("reverb_bal")))
        {
            mostra (id);   // a Tensão aparece com a Mola e o Shimmer com o modo dele
            return;
        }
    if (id == "CHORUS" && getKnobIds().contains ("chorus_cor") != chorusLargo() && ! escondeNoSimples ("chorus_cor"))
    {
        mostra (id);   // a Cor é só do Largo
        return;
    }
    // (v1.30) Um Auto-wah ligado sem o Volume estável (os guardados antes da 1.26) sobe uns 7 dB: o botão dele diz o que fazer.
    if (id == "AUTO-WAH")
        for (auto& b : acoes)
            if (b != nullptr && b->getComponentID() == "awah_estavel")
            {
                if (textoEstavel.isEmpty())
                    textoEstavel = b->texto;
                const bool sugere = proc.params.getRawParameterValue ("awah_on")->load() > 0.5f && proc.params.getRawParameterValue ("awah_estavel")->load() < 0.5f;
                const auto texto = sugere ? N ("Estabilizar volume") : textoEstavel;
                if (b->texto != texto)
                {
                    b->texto = texto;
                    resized();
                    b->repaint();
                }
            }
    if (completo != nullptr)
    {
        // Nos simples, quantos dos escondidos estão mexidos: «COMPLETO · 3».
        const int mexidos = modoSimples() ? escondidosMexidos() : 0;
        const auto texto = T ("COMPLETO") + (mexidos > 0 ? juce::String::fromUTF8 (" · ") + juce::String (mexidos) : juce::String());
        completo->traduzido = true;
        if (completo->texto != texto)
        {
            completo->texto = texto;
            resized();
            completo->repaint();
        }
    }
    if (visorNam != nullptr)
    {
        // Um patch de antes que use um dos botões que não estão à vista: aparece.
        const auto vistos = getKnobIds();
        for (const char* pid : { "nam_hicut", "nam_bright", "nam_mid", "nam_mid_freq" })
            if (mostraNoPedalNam (pid) && ! vistos.contains (pid))
            {
                mostra (id);
                return;
            }
        const auto f = proc.getCapturaOdFile();
        const bool sem = f == juce::File();
        const auto nome = sem ? T ("Sem modelo") : biblioteca::nomeParaMostrar (proc.getNamBibliotecaPasta(), f);
        const auto baixo = locked ? juce::String() : sem ? T ("Toca para escolher um pedal") : T ("Toca para trocar");
        if (visorNam->caraSub != nome || visorNam->caraNome != baixo || visorNam->locked != locked)
        {
            visorNam->locked = locked;
            visorNam->caraSub = nome;
            visorNam->caraNome = baixo;
            visorNam->setDetails ({}, {}, sem);
            visorNam->repaint();
        }
    }
    auto value = [this] (const juce::String& p) { return proc.params.getRawParameterValue (p)->load(); };
    const bool ligado = onParam.isNotEmpty() && value (onParam) > 0.5f;
    const auto estado = ligado ? juce::String ("LIGADO") : juce::String ("DESLIGADO");
    if (ligar.texto != estado || ligar.ligada != ligado)
    {
        ligar.texto = estado;
        ligar.ligada = ligado;
        ligar.repaint();
        resized();
    }
    // (v1.10) Com uma divisão escolhida, a velocidade não conta: esbatida (rodá-la tira a divisão).
    static const std::pair<const char*, const char*> aTempo[] { { "delay_time", "delay_sync" }, { "trem_rate", "trem_sync" }, { "chorus_rate", "chorus_sync" },
                                                                { "phaser_rate", "phaser_sync" }, { "univibe_rate", "univibe_sync" } };
    for (auto& kn : knobs)
        for (const auto& [vel, sinc] : aTempo)
            if (kn->getParamId() == vel)
                kn->setAlpha (value (sinc) > 0.5f ? 0.45f : 1.0f);
    // Os interruptores em pílula (os parâmetros de ligar e desligar): acesos com o parâmetro ligado.
    for (auto& b : acoes)
        if (b != nullptr && b->getComponentID().isNotEmpty())
            if (auto* q = dynamic_cast<juce::AudioParameterBool*> (proc.params.getParameter (b->getComponentID())))
                if (b->escolhida != q->get())
                {
                    b->escolhida = q->get();
                    b->repaint();
                }
    // (v0.91) O estado de igualar o volume (o Overdrive e o pedal NAM) e o ruído que o ajuste do Overdrive levanta.
    for (auto& b : acoes)
        if (b != nullptr && b->getComponentID().endsWith ("_igualar:"))
        {
            auto& ig = b->getComponentID() == "od_igualar:" ? proc.igualarOd : b->getComponentID() == "nam_igualar:" ? proc.igualarNam : proc.igualarComp;
            static const char* const estados[] { "IGUALAR VOLUME", "A MEDIR: TOQUE", "IGUALAR VOLUME", "SEM SOM: TOQUE E REPITA", "VOLUME IGUALADO" };
            const int e = juce::jlimit (0, 4, ig.estado.load());
            const juce::String t (estados[e]);
            const bool muda = b->texto != t || b->escolhida != (e == 1);
            b->escolhida = e == 1;
            if (e >= 3 && ! b->isMouseOverOrDragging() && juce::Time::getMillisecondCounter() - igualarVisto > 2500)
                ig.esquece();
            if (e < 3)
                igualarVisto = juce::Time::getMillisecondCounter();
            if (muda)
            {
                b->texto = t;
                b->repaint();
            }
        }
    if (id == "COMPRESSOR")
    {
        // Sobe logo e desce devagar, para se ver.
        const float agora = ligado ? juce::jlimit (0.0f, 30.0f, -proc.getCompressorReductionDb()) : 0.0f;
        const float nova = juce::jmax (agora, reducaoVista - 1.5f);
        if (std::abs (nova - reducaoVista) > 0.05f || (nova == 0.0f && reducaoVista != 0.0f))
        {
            reducaoVista = nova;
            repaint (reducaoArea);
        }
    }
    if (id == "OVERDRIVE")
    {
        const int db = juce::roundToInt (proc.ruidoOd());
        const auto t = ligado && db > 0 ? T ("Ruído") + " +" + juce::String (db) + " dB" : juce::String();
        if (t != ruido)
        {
            ruido = t;
            repaint();
        }
    }
    // (v0.76) O botão da posição do arpejo.
    for (auto& b : acoes)
        if (b != nullptr && b->getComponentID() == "arp_pos:")
        {
            static const char* const nomes[] { "EM FRENTE", "NO LOOP", "EM POST" };
            const auto t = N (nomes[juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("arp_pos")->load())]);
            if (b->texto != t)
            {
                b->texto = t;
                b->repaint();
            }
        }
    if (id == "EQ" && ! compacto)
    {
        // (v1.24) O som pronto escolhido, e a curva por trás dos faders quando mexe.
        const int som = proc.somGeqAgora();
        const auto t = upper (som > 0 ? N (BactoneProcessor::sonsGeq()[(size_t) som].nome) : T ("Sons")) + juce::String::fromUTF8 (" ▾");
        for (auto& b : acoes)
            if (b != nullptr && b->getComponentID() == "geq_som:" && (b->texto != t || b->escolhida != (som > 0)))
            {
                b->texto = t;
                b->escolhida = som > 0;
                b->repaint();
            }
        const auto agora = proc.getGeqFaders();
        const bool exato = proc.params.getRawParameterValue ("geq_exato")->load() > 0.5f;
        if (agora != geqDesenhado || exato != geqExatoDesenhado)
        {
            geqDesenhado = agora;
            geqExatoDesenhado = exato;
            repaint (direita);
        }
    }
    for (auto& b : acoes)
        if (b != nullptr && b->getComponentID() == "phaser_modo:")
        {
            const int m = juce::jlimit (0, BactoneProcessor::phaserModoNames.size() - 1, (int) proc.params.getRawParameterValue ("phaser_modo")->load());
            const auto t = upper (N (BactoneProcessor::phaserModoNames[m])) + juce::String::fromUTF8 (" ▾");
            if (b->texto != t || b->escolhida != (m > 0))
            {
                b->texto = t;
                b->escolhida = m > 0;
                b->repaint();
            }
        }
    // Onde está: «Fita · no loop · desligado».
    juce::String o;
    juce::String voz;
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (vozParam)))
    {
        voz = c->getCurrentChoiceName();
        if (seletor != nullptr && seletor->escolhido != c->getIndex())
        {
            seletor->escolhido = c->getIndex();
            seletor->repaint();
        }
        if (auto* s2 = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (seletor2Param));
            s2 != nullptr && seletor2 != nullptr)
        {
            const bool meu = seletor2Param == "slicer_pattern" && proc.params.getRawParameterValue ("slicer_meu")->load() > 0.5f;
            if (const int esta = meu ? -1 : s2->getIndex(); seletor2->escolhido != esta)
            {
                seletor2->escolhido = esta;
                seletor2->repaint();
            }
        }
        auto* c2 = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (vozParam2));
        for (auto& b : vozes)
        {
            const int k = b->getComponentID().getIntValue();
            const bool esta = k >= 100 ? (c2 != nullptr && k - 100 == c2->getIndex()) : k == c->getIndex();
            if (b->escolhida != esta)
            {
                b->escolhida = esta;
                b->repaint();
            }
        }
    }
    const auto ponto = juce::String::fromUTF8 (" · ");
    if (voz.isNotEmpty() && id != "EQ")
        o << N (voz) << ponto;
    if (auto* c2 = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter (vozParam2)))
        o << N (c2->getCurrentChoiceName()) << ponto;   // (um 2.º grupo de pílulas, se houver)
    if (id == "LOOPER")
    {
        // (o estado, as camadas e o tempo estão em letras grandes por baixo)
        o << T ("no fim da cadeia");
        if (value ("loop_1btn") > 0.5f)
        {
            o << ponto << T ("MIDI: um botão");
            if (const auto m = proc.describeMidiFor ("loop_btn"); ! m.isEmpty())
                o << " (" << m.joinIntoString (", ") << ")";
            else
                o << " (" << T ("pad 8") << ")";
        }
    }
    else if (id == "GATE")
        o << T ("no amp, antes do modelo");
    else if (const int fila = proc.filaDe (id); fila >= 0 && BactoneProcessor::pedalOnParam (id) != nullptr)
        o << (fila == 0 ? T ("em frente") : T ("no loop"));
    if (onParam.isNotEmpty())
        o << (o.isEmpty() ? juce::String() : ponto) << (ligado ? T ("ligado") : T ("desligado"));
    // (v1.16) O Arpeggiator diz o acorde que leu (o mesmo que aparece no mosaico do pedal).
    if (id == "ARPEJO" && ligado)
    {
        const auto st = proc.getArpStatus();
        o << ponto << (st.chord.isValid() ? T ("acorde") + " " + st.chord.getName() : T ("à espera de um acorde"));
    }
    if (o != onde)
    {
        onde = o;
        repaint();
    }
    if (id == "EQ")
    {
        // As pílulas estão por ordem 5, 7, 10 (os modos 0, 2, 1).
        static constexpr int modoDa[] = { 0, 2, 1 };
        const int modo = proc.eqModo();
        for (int i = 0; i < (int) bandas.size() && i < 3; ++i)
            if (bandas[(size_t) i]->escolhida != (modoDa[i] == modo))
            {
                bandas[(size_t) i]->escolhida = modoDa[i] == modo;
                bandas[(size_t) i]->repaint();
            }
    }
    for (auto& k : knobs)
    {
        k->refresh();
        const bool learningNow = k->getParamId() == learningId, learnedNow = learnedIds.contains (k->getParamId());
        if (learningNow != k->learning || learnedNow != k->learned || learningNow)
        {
            k->learning = learningNow;
            k->learned = learnedNow;
            k->repaint();
        }
        k->locked = locked;
    }
    for (auto& f : faders)
    {
        f->refresh();
        f->locked = locked;
    }
    if (passosArp != nullptr)
    {
        passosArp->locked = locked;
        passosArp->refresh();
    }
    if (passosSlicer != nullptr)
    {
        passosSlicer->locked = locked;
        passosSlicer->refresh();
    }
    if (curvaViva != nullptr)
    {
        curvaViva->locked = locked;
        curvaViva->refresh();
        if (const int som = proc.somEqAgora(); seletor != nullptr && seletor->escolhido != som)
        {
            seletor->escolhido = som;
            seletor->repaint();
        }
    }
    if (prontos != nullptr)
        if (const auto nome = nomeDoPronto(); nome != prontos->texto)
        {
            prontos->texto = nome;
            prontos->repaint();
        }
    if (id == "ARPEJO" && somDoArp != nullptr)
    {
        if (arpEraClassico != (proc.somDoArpejo() < 0))
        {
            mostra (id);   // com um som do Synth não há a onda, e ao contrário
            return;
        }
        if (const auto nome = nomeDoSomArp(); nome != somDoArp->texto)
        {
            somDoArp->texto = nome;
            somDoArp->repaint();
        }
    }
    if ((id == "SINTETIZADOR" || id == "ARPEJO" || id == "SLICER") && seletor != nullptr)
        if (const int som = id == "SLICER" ? proc.somSlicerAgora() : id == "ARPEJO" ? proc.somArpAgora() : proc.somPoliAgora() >= 0 ? synthFamilia : proc.somSynthAgora(); seletor->escolhido != som)
        {
            seletor->escolhido = som;
            seletor->repaint();
        }
    if (barraWah != nullptr)
    {
        barraWah->refresh();
        if (const int som = proc.somWahAgora(); seletor != nullptr && seletor->escolhido != som)
        {
            seletor->escolhido = som;
            seletor->repaint();
        }
    }
    if (id == "LOOPER")
        refrescaLooper (learningId, learnedIds);
}

namespace { void juntaInterruptor (juce::PopupMenu& menu, int id, const juce::String& texto, bool ligado); }

juce::String PainelPropriedades::nomeDoPronto() const
{
    const int som = proc.somDoPedalAgora (id);
    return (som >= 0 ? N (BactoneProcessor::sonsDoPedal (id)[(size_t) som].nome) : N ("Sons prontos")) + juce::String::fromUTF8 (" ›");
}

juce::PopupMenu PainelPropriedades::menuDosProntos() const
{
    juce::PopupMenu m;
    const auto& sons = BactoneProcessor::sonsDoPedal (id);
    const int agora = proc.somDoPedalAgora (id);
    for (int i = 0; i < (int) sons.size(); ++i)
        m.addItem (100 + i, N (sons[(size_t) i].nome), true, i == agora);
    if (const char* estavel = BactoneProcessor::estavelDoPedal (id))
    {
        m.addSeparator();
        juntaInterruptor (m, 1, N ("Volume estável"), proc.params.getRawParameterValue (estavel)->load() > 0.5f);
    }
    return m;
}

void PainelPropriedades::escolhePronto (int qual)
{
    if (qual >= 100)
        proc.aplicaSomDoPedal (id, qual - 100);
    else if (const char* estavel = BactoneProcessor::estavelDoPedal (id); estavel != nullptr && qual == 1)
        escreveParam (estavel, proc.params.getRawParameterValue (estavel)->load() > 0.5f ? 0.0f : 1.0f);
}

juce::String PainelPropriedades::nomeDoSomArp() const
{
    const int som = proc.somDoArpejo();
    const auto nome = som >= 0 ? N (BactoneProcessor::sonsPoliNomes[som]) : proc.params.getParameter ("arp_wave")->getCurrentValueAsText();
    return N ("Som") + ": " + nome + juce::String::fromUTF8 (" ›");
}

juce::PopupMenu PainelPropriedades::menuDoSomArp() const
{
    using Poli = synth::SintePoli;
    juce::PopupMenu m;
    const int agora = proc.somDoArpejo();
    for (int c = 0; c < Poli::numCategorias; ++c)
    {
        juce::PopupMenu familia;
        for (int i = 0; i < Poli::numSons(); ++i)
            if (Poli::categoriaDoSom (i) == c)
                familia.addItem (100 + i, N (BactoneProcessor::sonsPoliNomes[i]), true, i == agora);
        m.addSubMenu (N (juce::String::fromUTF8 (Poli::nomeDaCategoria (c))), familia, true, nullptr, agora >= 0 && Poli::categoriaDoSom (agora) == c);
    }
    // Os oito de antes, para quem gostava deles.
    if (auto* onda = dynamic_cast<juce::AudioParameterChoice*> (proc.params.getParameter ("arp_wave")))
    {
        juce::PopupMenu antigos;
        for (int i = 0; i < onda->choices.size(); ++i)
            antigos.addItem (10 + i, N (onda->choices[i]), true, agora < 0 && onda->getIndex() == i);
        m.addSeparator();
        m.addSubMenu (N (juce::String::fromUTF8 ("Clássicos")), antigos, true, nullptr, agora < 0);
    }
    return m;
}

void PainelPropriedades::escolheSomArp (int qual)
{
    if (qual >= 100)
        proc.escolheSomDoArpejo (qual - 100);
    else if (qual >= 10)
        proc.escolheSomDoArpejo (-1, qual - 10);
}

void PainelPropriedades::escreveParam (const char* pid, float valor)
{
    if (auto* q = proc.params.getParameter (pid))
    {
        q->beginChangeGesture();
        q->setValueNotifyingHost (q->convertTo0to1 (valor));
        q->endChangeGesture();
    }
}

void PainelPropriedades::menuDoLooper (juce::Component* alvo)
{
    static constexpr float desgastes[] { 0.0f, 10.0f, 20.0f, 35.0f, 50.0f, 100.0f }, saidas[] { 0.0f, 1.0f, 2.0f, 4.0f, 8.0f };
    const float desgaste = proc.params.getRawParameterValue ("loop_desgaste")->load(), saida = proc.params.getRawParameterValue ("loop_saida")->load();
    const auto estado = proc.looper.getState();
    const bool ha = estado != loop::Looper::State::empty && estado != loop::Looper::State::recording;
    juce::PopupMenu m, camadas, parar;
    for (int i = 0; i < (int) std::size (desgastes); ++i)
        camadas.addItem (100 + i, i == 0 ? T ("Ficam como estão") : i == 5 ? T ("Saem (só fica a nova)") : T ("Perdem {n} % por volta").replace ("{n}", juce::String ((int) desgastes[i])),
                         true, std::abs (desgaste - desgastes[i]) < 0.5f);
    for (int i = 0; i < (int) std::size (saidas); ++i)
        parar.addItem (200 + i, i == 0 ? T ("Pára logo") : T ("Desvanece em {n} s").replace ("{n}", juce::String ((int) saidas[i])), true, std::abs (saida - saidas[i]) < 0.05f);
    m.addItem (1, T ("Refazer a camada"), proc.looper.canRedo());
    m.addSeparator();
    m.addSubMenu (T ("Ao sobrepor, as camadas antigas"), camadas);
    m.addSubMenu (T ("Ao parar"), parar);
    m.addSeparator();
    m.addItem (2, T ("Guardar o loop..."), ha);
    m.addItem (3, T ("Abrir um loop..."), estado != loop::Looper::State::recording);
    juce::Component::SafePointer<PainelPropriedades> eu (this);
    m.setLookAndFeel (aspetoDosMenus (*this));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (alvo), [eu] (int r)
    {
        if (eu == nullptr || r <= 0)
            return;
        if (r == 1)
            eu->proc.looper.redo();
        else if (r >= 200)
            eu->escreveParam ("loop_saida", saidas[r - 200]);
        else if (r >= 100)
            eu->escreveParam ("loop_desgaste", desgastes[r - 100]);
        else
        {
            const bool guardar = r == 2;
            const auto pasta = Recorder::defaultFolder();
            pasta.createDirectory();
            const auto sitio = guardar ? pasta.getChildFile ("Loop " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + ".wav") : pasta;
            eu->escolheLoop = std::make_unique<juce::FileChooser> (T (guardar ? "Guardar o loop" : "Abrir um loop"), sitio, guardar ? "*.wav" : "*.wav;*.aif;*.aiff;*.flac");
            using B = juce::FileBrowserComponent;
            eu->escolheLoop->launchAsync (guardar ? B::saveMode | B::canSelectFiles | B::warnAboutOverwriting : B::openMode | B::canSelectFiles, [eu, guardar] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (eu == nullptr || f == juce::File())
                    return;
                juce::String erro;
                if (guardar && f.getFileExtension().isEmpty())
                    f = f.withFileExtension ("wav");
                if (! (guardar ? eu->proc.guardaLoop (f, erro) : eu->proc.abreLoop (f, erro)))
                    if (auto* palco = eu->findParentComponentOfClass<StageView>())
                        palco->showErrors (juce::StringArray (f.getFileName() + ": " + erro));
            });
        }
    });
}

juce::String PainelPropriedades::getEstadoLooper() const
{
    static const char* const estados[] { "VAZIO", "A GRAVAR", "A TOCAR", "A SOBREPOR", "PARADO" };
    return T (estados[juce::jlimit (0, 4, (int) proc.looper.getState())]);
}

void PainelPropriedades::refrescaLooper (const juce::String& learningId, const juce::StringArray& learnedIds)
{
    using Estado = loop::Looper::State;
    using Icone = BotaoLooper::Icone;
    const auto estado = proc.looper.getState();
    const bool vazio = estado == Estado::empty;
    if (botoesLooper.size() == 4)
    {
        static const char* const gravarSub[] { "gravar", "fechar o loop", "sobrepor", "acabar a camada", "tocar" };
        const bool sobrepondo = estado == Estado::overdubbing;
        botoesLooper[0]->set (Icone::gravar, juce::String::fromUTF8 (gravarSub[(int) estado]), juce::Colour (sobrepondo ? 0xffff9a2e : 0xffff4d4d),
                              estado == Estado::recording || sobrepondo, true);
        const bool soa = estado == Estado::playing || sobrepondo || estado == Estado::recording;
        botoesLooper[1]->set (soa ? Icone::parar : Icone::tocar, juce::String::fromUTF8 (vazio ? "sem loop" : soa ? "parar" : "tocar do início"),
                              juce::Colour (0xff34d07f), estado == Estado::playing || sobrepondo, ! vazio);
        const bool soRefaz = proc.looper.canRedo() && ! proc.looper.canUndo();   // (v1.23) desfaz camada a camada; no fim, o mesmo botão refaz
        botoesLooper[2]->set (Icone::desfazer, juce::String::fromUTF8 (soRefaz ? "refazer a camada" : "última camada"), juce::Colour (0xff5b8cff), soRefaz,
                              proc.looper.canUndo() || proc.looper.canRedo() || sobrepondo);
        botoesLooper[3]->set (Icone::apagar, juce::String::fromUTF8 ("começar de novo"), juce::Colour (0xffb4b9c2), false, ! vazio);
        const bool aprender = learningId == "loop_btn", aprendido = learnedIds.contains ("loop_btn");
        if (botoesLooper[0]->learning != aprender || botoesLooper[0]->learned != aprendido || aprender)
        {
            botoesLooper[0]->learning = aprender;
            botoesLooper[0]->learned = aprendido;
            botoesLooper[0]->repaint();
        }
    }
    for (auto& b : acoes)
    {
        auto* par = proc.params.getParameter (b->getComponentID());
        const bool on = par != nullptr && par->getValue() > 0.5f;
        if (b->escolhida != on)
        {
            b->escolhida = on;
            b->repaint();
        }
    }
    // O lado esquerdo (o estado em letras grandes, as camadas, a barra da volta).
    const int camadas = proc.looper.getLayers();
    const float dur = (float) proc.looper.getLengthSeconds(), pos = (float) proc.looper.getPositionSeconds();
    const bool umBotao = proc.params.getRawParameterValue ("loop_1btn")->load() > 0.5f;
    if ((int) estado != looperEstado || camadas != looperCamadas || std::abs (dur - looperDur) > 0.04f || std::abs (pos - looperPos) > 0.02f
        || umBotao != looperUmBotao)
    {
        looperEstado = (int) estado;
        looperCamadas = camadas;
        looperDur = dur;
        looperPos = pos;
        looperUmBotao = umBotao;
        repaint (esquerdaLooper());
        repaint (ondaLooper);
    }
}

juce::Rectangle<int> PainelPropriedades::esquerdaLooper() const
{
    const float k = juce::jlimit (0.7f, 1.2f, juce::jmin ((float) getHeight() / 186.0f, (float) getWidth() / 1100.0f));
    return juce::Rectangle<int> (0, juce::roundToInt (60.0f * k), divisoria, getHeight() - juce::roundToInt (60.0f * k));
}

void PainelPropriedades::resized()
{
    const auto r = getLocalBounds();
    if (compacto)
    {
        // Uma faixa: «Tirar da cadeia» e as vozes à esquerda, «Todos os ajustes ›» à direita.
        const float k = juce::jlimit (0.7f, 1.2f, (float) r.getHeight() / 56.0f);
        const int h = juce::roundToInt (30.0f * k), gap = juce::roundToInt (8.0f * k);
        const auto f = lbl (11.0f * k);
        const int wTodos = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, T ("Todos os ajustes ›")) + 20.0f * k);
        juce::ignoreUnused (wTodos);
        todosArea = {};   // (13/12/2026: sem «Todos os ajustes ›» em lado nenhum)
        int x = juce::roundToInt (16.0f * k);
        const int y = r.getCentreY() - h / 2;
        if (tirar.isVisible())
        {
            tirar.px = 12.0f * k;
            tirar.setBounds (x, y, tirar.larguraPara(), h);
            x += tirar.getWidth() + gap * 2;
        }
        for (auto& b : vozes)
        {
            if (&b != &vozes.front() && b->getComponentID() == "100")
                x += gap * 2;   // entre os dois grupos
            b->px = 13.0f * k;
            const int w = b->larguraPara();
            b->setVisible (x + w <= r.getRight() - juce::roundToInt (16.0f * k));
            b->setBounds (x, y, w, h);
            x += w + gap;
        }
        direita = {};
        return;
    }
    // As medidas da especificação (1552 x 186), na proporção do painel.
    // (v0.71: também pela largura; com o amp e as filas mais baixos a gaveta ficou mais alta e as letras
    // da esquerda comiam a largura dos botões)
    const float k = juce::jlimit (0.7f, 1.2f, juce::jmin ((float) r.getHeight() / 186.0f, (float) r.getWidth() / 1100.0f));
    divisoria = juce::jlimit (300, 360, juce::roundToInt ((float) r.getWidth() * 0.232f));
    const int x0 = juce::roundToInt (24.0f * k);
    // A linha de cima: o nome (encolhe se for preciso), «Tirar da cadeia» e LIGADO.
    const int hBotao = juce::roundToInt (30.0f * k);
    {
        // (v0.49) Ao lado do pedal desenhado o painel é mais estreito: a coluna da esquerda alarga
        // até caberem o nome, «Tirar da cadeia» e o LIGADO (até 45 % do painel).
        int precisa = x0 * 2 + juce::roundToInt (juce::GlyphArrangement::getStringWidth (letra (26.0f * k, 800), upper (N (titulo)))) + 2;
        for (auto* b : { &ligar, &tirar })
            if (b->isVisible())
            {
                b->px = 12.0f * k;
                precisa += b->larguraPara() + juce::roundToInt (14.0f * k);
            }
        divisoria = juce::jmax (divisoria, juce::jmin (precisa, juce::roundToInt ((float) r.getWidth() * 0.45f)));
        // (13/12/2026) Com dois seletores lado a lado, a coluna alarga para os nomes caberem.
        // (v1.12) Com muitos botões (os nove do Delay) os dois seletores ficam um por cima do outro e a coluna não alarga: os botões
        // não podem encolher abaixo dos 44 px.
        if ((seletor2 != nullptr && ! seletoresEmpilhados()) || visorNam != nullptr || id == "OVERDRIVE")
            divisoria = juce::jmax (divisoria, juce::jmin (juce::roundToInt (500.0f * k), juce::roundToInt ((float) r.getWidth() * 0.4f)));
        // (v1.13) Muitos botões e nada na coluna da esquerda além do nome (o EQ paramétrico, com doze): a coluna encolhe até ao nome,
        // para os botões não ficarem pequenos na janela pequena.
        if (knobs.size() >= 10 && seletor == nullptr && seletor2 == nullptr && visorNam == nullptr && acoes.empty())
            divisoria = juce::jmin (divisoria, juce::jmax (precisa, juce::roundToInt (170.0f * k)));
        // (v1.27) O Delay num ecrã largo: a coluna alarga enquanto sobrarem 66 px para cada botão (as letras da sincronia ficavam minúsculas).
        if (seletor2 != nullptr && seletoresEmpilhados())
            divisoria = juce::jmax (divisoria, juce::jmin (juce::roundToInt (450.0f * k), r.getWidth() - 66 * (int) knobs.size()));
        // (v1.27) O arpejador: doze arpejos prontos em três colunas, e o som na linha do nome.
        if (id == "ARPEJO")
            divisoria = juce::jmax (divisoria, juce::jmin (juce::roundToInt (520.0f * k), juce::roundToInt ((float) r.getWidth() * 0.44f)));
        // (v1.12) Uma 2.ª lista comprida (os doze padrões do Slicer) com poucos botões: a coluna vai até mais de metade.
        if (seletor2 != nullptr && ((seletor2->nomes.size() >= 8 && knobs.size() <= 5) || id == "SINTETIZADOR"))
            divisoria = juce::jmax (divisoria, juce::jmin (juce::roundToInt (660.0f * k), juce::roundToInt ((float) r.getWidth() * 0.56f)));
    }
    int direitaDoNome = divisoria - x0;
    for (auto* b : { &ligar, &tirar })
    {
        b->px = 12.0f * k;
        if (! b->isVisible())
            continue;
        const int w = b->larguraPara();
        direitaDoNome -= w + juce::roundToInt (14.0f * k);
    }
    {
        // A largura que o nome pede (26 px, 800), até ao que sobra.
        const float wNome = juce::GlyphArrangement::getStringWidth (letra (26.0f * k, 800), upper (N (titulo)));
        int x = x0 + juce::jmin (juce::roundToInt (wNome) + 2, juce::jmax (60, direitaDoNome - x0)) + juce::roundToInt (14.0f * k);
        const int y = juce::roundToInt (20.0f * k + 16.0f * k) - hBotao / 2;
        for (auto* b : { &tirar, &ligar })
            if (b->isVisible())
            {
                const int w = b->larguraPara();
                b->setBounds (x, y, w, hBotao);
                x += w + juce::roundToInt (14.0f * k);
            }
    }
    if (prontos != nullptr)
    {
        prontos->px = 12.0f * k;
        const int x = ligar.getRight() + juce::roundToInt (12.0f * k);
        prontos->setBounds (x, ligar.getY(), juce::jmin (divisoria - x0 - x, juce::roundToInt (200.0f * k)), hBotao);
    }
    // As vozes (ou as ações da coluna e do Looper), a partir de 96 px, em linhas de 316.
    const int hVoz = juce::roundToInt (28.0f * k);
    const int largura = divisoria - x0 * 2 + juce::roundToInt (4.0f * k);
    auto poeLinhas = [&] (std::vector<std::unique_ptr<PilulaTexto>>& lista, int y)
    {
        int x = x0;
        for (auto& b : lista)
        {
            b->px = 13.0f * k;
            const int w = juce::jmin (largura, b->larguraPara());
            if (x > x0 && x + w > x0 + largura)
            {
                x = x0;
                y += hVoz + juce::roundToInt (6.0f * k);
            }
            b->setBounds (x, y, w, hVoz);
            x += w + juce::roundToInt (6.0f * k);
        }
        return y + hVoz;
    };
    if (id == "OVERDRIVE" && seletor != nullptr)
    {
        // (v1.06) Duas filas de dois, com os nomes inteiros: os menus Modo e Díodos, e por baixo as Receitas e Igualar volume.
        const int gap = juce::roundToInt (12.0f * k), w = (divisoria - 2 * x0 - gap) / 2, y = juce::roundToInt (62.0f * k);
        const int resto = r.getHeight() - y - juce::roundToInt (18.0f * k) - gap;
        const int hCaixa = juce::jmin (juce::roundToInt (56.0f * k), juce::roundToInt ((float) resto * 0.6f)), hBt = juce::jmin (juce::roundToInt (36.0f * k), resto - hCaixa);
        seletor->k = k;
        const int m = juce::roundToInt (2.0f * k);   // (a caixa do menu pinta-se 2 px para dentro)
        seletor->setBounds (x0 - m, y, (seletor2 != nullptr ? w : 2 * w + gap) + 2 * m, hCaixa);   // (v1.29: nos simples não há os Díodos)
        if (seletor2 != nullptr)
        {
            seletor2->k = k;
            seletor2->setBounds (x0 + w + gap - m, y, w + 2 * m, hCaixa);
        }
        for (size_t i = 0; i < acoes.size(); ++i)
        {
            acoes[i]->px = 13.0f * k;
            acoes[i]->setBounds (x0 + (int) i * (w + gap), y + hCaixa + gap - m, w, hBt);
        }
    }
    else if (visorNam != nullptr)
    {
        // O pedal NAM: a caixa do modelo por baixo do nome; Igualar volume em cima, encostado à direita.
        const int y = juce::roundToInt (66.0f * k);
        visorNam->setBounds (x0, y, divisoria - 2 * x0, juce::jmin (juce::roundToInt (112.0f * k), r.getHeight() - y - juce::roundToInt (16.0f * k)));
        for (auto& b : acoes)
        {
            b->px = 13.0f * k;
            const int esquerda = ligar.getRight() + juce::roundToInt (10.0f * k), w = juce::jmin (b->larguraPara(), divisoria - x0 - esquerda);
            b->setBounds (divisoria - x0 - w, ligar.getY(), w, hBotao);
        }
    }
    else if (seletor != nullptr)
    {
        // (v0.72) O seletor rotativo por baixo do nome; os interruptores (o HOLD) como botões à direita dele.
        seletor->k = k;
        int wBotoes = 0;
        // (v1.26) Com as duas listas do Synth, o «Polifónico» vai para a linha do nome.
        const bool acaoEmCima = id == "SINTETIZADOR" && seletor2 != nullptr;
        if (id != "LOOPER" && ! acaoEmCima)
            for (auto& b : acoes)
            {
                b->botao = true;
                b->px = 12.0f * k;
                wBotoes = juce::jmax (wBotoes, b->larguraPara() + juce::roundToInt (18.0f * k));
            }
        const int yS = juce::roundToInt (60.0f * k);
        reducaoArea = {};
        if (id == "COMPRESSOR")
        {
            // (v1.23) O modo numa fila, por baixo quanto comprime agora, e o Igualar volume no fundo.
            seletor->setBounds (x0, juce::roundToInt (54.0f * k), largura, juce::roundToInt (44.0f * k));
            reducaoArea = { x0, juce::roundToInt (102.0f * k), largura, juce::roundToInt (36.0f * k) };
            // (v1.26: com o Volume estável, os dois lado a lado)
            const int gapC = juce::roundToInt (8.0f * k), wC = juce::jmin (wBotoes, (largura - gapC * ((int) acoes.size() - 1)) / juce::jmax (1, (int) acoes.size()));
            int xC = x0;
            for (auto& b : acoes)
            {
                b->setBounds (xC, juce::roundToInt (146.0f * k), wC, juce::roundToInt (28.0f * k));
                xC += wC + gapC;
            }
        }
        const int hS = r.getHeight() - yS - juce::roundToInt (10.0f * k);
        const int wLivre = juce::jmax (40, largura - (wBotoes > 0 ? wBotoes + juce::roundToInt (8.0f * k) : 0));
        if (id == "COMPRESSOR")
            ;   // (já está)
        else if (seletor2 != nullptr && seletoresEmpilhados())
        {
            // (v1.12) Um por cima do outro: o primeiro com duas filas, o segundo com uma.
            seletor2->k = k;
            const int gapS = juce::roundToInt (6.0f * k), hBaixo = (hS - gapS) / 3;
            seletor->setBounds (x0, yS, wLivre, hS - gapS - hBaixo);
            seletor2->setBounds (x0, yS + hS - hBaixo, wLivre, hBaixo);
        }
        else if (seletor2 != nullptr)
        {
            // Dois seletores lado a lado (o modo e a 2.ª lista), cada um com metade.
            seletor2->k = k;
            // (v1.10) As divisões são mais e precisam de mais lugar: quase dois terços.
            const int gapS = juce::roundToInt (10.0f * k);
            const float parte = ! seletor->ordem.empty() ? 0.62f : ! seletor2->ordem.empty() ? 0.38f : seletor2->nomes.size() >= 8 || id == "SINTETIZADOR" ? 0.3f : 0.5f;
            const int wS = juce::roundToInt ((float) (wLivre - gapS) * parte);
            seletor->setBounds (x0, yS, wS, hS);
            seletor2->setBounds (x0 + wS + gapS, yS, wLivre - gapS - wS, hS);
        }
        else
            seletor->setBounds (x0, yS, wLivre, hS);
        if (somDoArp != nullptr)
        {
            somDoArp->px = 12.0f * k;
            const int x = ligar.getRight() + juce::roundToInt (12.0f * k);
            somDoArp->setBounds (x, ligar.getY(), divisoria - x0 - x, hBotao);
        }
        if (acaoEmCima)
            for (auto& b : acoes)
            {
                b->botao = true;
                b->px = 12.0f * k;
                const int w = b->larguraPara() + juce::roundToInt (18.0f * k);
                b->setBounds (divisoria - x0 - w, ligar.getY(), w, hBotao);
            }
        else if (id != "LOOPER" && id != "COMPRESSOR")
        {
            // (v0.93) Só os botões à vista contam, e encolhem para caberem na altura do painel.
            const int gapB = juce::roundToInt (8.0f * k);
            int quantos = 0;
            for (auto& b : acoes)
                quantos += b->isVisible() ? 1 : 0;
            const int hB = quantos > 0 ? juce::jmin (juce::roundToInt (32.0f * k), (hS - gapB * (quantos - 1)) / quantos) : 0;
            int y = yS + hS / 2 - (quantos * (hB + gapB) - gapB) / 2;
            for (auto& b : acoes)
            {
                if (! b->isVisible())
                    continue;
                b->setBounds ((seletor2 != nullptr ? seletor2->getRight() : seletor->getRight()) + juce::roundToInt (8.0f * k), y, wBotoes, hB);
                y += hB + gapB;
            }
        }
    }
    else
    {
        int yFim = poeLinhas (vozes, juce::roundToInt (96.0f * k));
        reducaoArea = {};
        if (id == "COMPRESSOR")
        {
            // (v1.08) Por baixo do nome, quanto comprime agora; e o Igualar volume.
            reducaoArea = { x0, juce::roundToInt (72.0f * k), divisoria - 2 * x0, juce::roundToInt (40.0f * k) };
            poeLinhas (acoes, juce::jmin (juce::roundToInt (128.0f * k), r.getHeight() - hVoz - juce::roundToInt (16.0f * k)));
        }
        else if (! acoes.empty() && id != "LOOPER")
            poeLinhas (acoes, vozes.empty() ? juce::roundToInt (96.0f * k) : yFim + juce::roundToInt (8.0f * k));
        // (v1.24) Os sons prontos do EQ: ao lado de FRENTE · LOOP · POST (o nome escolhido pode ser comprido e empurrava as pílulas de baixo).
        if (id == "EQ" && ! vozes.empty() && ! acoes.empty() && acoes.back()->getComponentID() == "geq_som:")
        {
            const auto v = vozes.back()->getBounds();
            const int x = v.getRight() + juce::roundToInt (8.0f * k);
            acoes.back()->setBounds (x, v.getY(), juce::jmax (40, divisoria - juce::roundToInt (12.0f * k) - x), v.getHeight());
        }
    }
    if (! bandas.empty())
    {
        // BANDAS 5 | 10, na linha de baixo.
        int x = x0 + juce::roundToInt (juce::GlyphArrangement::getStringWidth (lbl (11.0f * k), N ("BANDAS")) + 10.0f * k);
        for (auto& b : bandas)
        {
            b->px = 13.0f * k;
            const int w = juce::jmax (juce::roundToInt (44.0f * k), b->larguraPara());
            b->setBounds (x, juce::roundToInt (136.0f * k), w, hVoz);
            x += w + juce::roundToInt (8.0f * k);
        }
    }
    // «Todos os ajustes ›» no canto de cima à direita.
    {
        const auto f = lbl (11.0f * k);
        const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, T ("Todos os ajustes ›")) + 20.0f * k);
        juce::ignoreUnused (w);
        todosArea = {};   // (13/12/2026, pedido do utilizador: «remove isso em todo o lado») sem «Todos os ajustes ›»
    }
    // À direita: os botões (ou os faders), espaçados por igual.
    direita = juce::Rectangle<int>::leftTopRightBottom (divisoria + juce::roundToInt (24.0f * k), 0, r.getRight() - juce::roundToInt (24.0f * k), r.getBottom());
    if (! botoesLooper.empty())
    {
        // O Looper: os quatro botões grandes a toda a altura e, à direita, o nível (por baixo de
        // «Todos os ajustes ›») e as pílulas ½ VELOCIDADE e MIDI: UM BOTÃO.
        const int gap = juce::roundToInt (12.0f * k);
        auto a = direita.withTrimmedTop (juce::roundToInt (14.0f * k)).withTrimmedBottom (juce::roundToInt (14.0f * k));
        int wPilulas = 0;
        // (v1.23) «Ao contrário» e «Mais» vão para a coluna da esquerda, ao lado do nome: à direita não cabiam cinco.
        std::vector<PilulaTexto*> aDireita;
        int xMais = divisoria - x0;
        for (auto it = acoes.rbegin(); it != acoes.rend(); ++it)
        {
            auto& b = *it;
            b->px = 12.0f * k;
            if (b->getComponentID() == "loop_mais:" || b->getComponentID() == "loop_reverse")
            {
                const int w = b->larguraPara(), h = juce::roundToInt (30.0f * k);
                b->setBounds (xMais - w, juce::roundToInt (36.0f * k) - h / 2, w, h);
                xMais -= w + juce::roundToInt (6.0f * k);
            }
            else
                aDireita.insert (aDireita.begin(), b.get());
        }
        for (auto* b : aDireita)
        {
            wPilulas = juce::jmax (wPilulas, b->larguraPara());
        }
        wPilulas = juce::jmin (wPilulas + juce::roundToInt (8.0f * k), a.getWidth() / 5);
        auto colPilulas = a.removeFromRight (wPilulas);
        a.removeFromRight (gap);
        colPilulas.removeFromTop (juce::jmax (0, todosArea.getBottom() + juce::roundToInt (8.0f * k) - colPilulas.getY()));
        {
            const int hP = juce::jmin (juce::roundToInt (32.0f * k), (colPilulas.getHeight() - gap) / juce::jmax (2, (int) aDireita.size()));
            auto y = colPilulas.getBottom() - (int) aDireita.size() * hP - ((int) aDireita.size() - 1) * juce::roundToInt (8.0f * k);
            for (auto* b : aDireita)
            {
                b->setBounds (colPilulas.getX(), y, colPilulas.getWidth(), hP);
                y += hP + juce::roundToInt (8.0f * k);
            }
        }
        if (! knobs.empty())
        {
            const int wK = juce::roundToInt (84.0f * k);
            auto colK = a.removeFromRight (wK);
            a.removeFromRight (gap);
            auto* kn = knobs[0].get();
            kn->diametroMax = 48.0f * k;
            kn->letraNome = 12.0f * k;
            kn->letraValor = 10.0f * k;
            kn->setBounds (colK.withSizeKeepingCentre (wK, juce::jmin (colK.getHeight(), juce::roundToInt (110.0f * k))));
        }
        // (v0.83, a L3.4) Os botões redondos à esquerda e a forma de onda do loop no resto.
        const int n = (int) botoesLooper.size();
        // (v0.84) A onda fica com pelo menos 38 % da largura (antes só sobrava uma tira estreita).
        const int paraBotoes = juce::roundToInt ((float) a.getWidth() * 0.68f);
        const int w = juce::jmax (juce::roundToInt (70.0f * k),
                                  juce::jmin ((paraBotoes - gap * (n - 1)) / n, juce::roundToInt ((float) a.getHeight() * 0.9f), juce::roundToInt (118.0f * k)));
        for (int i = 0; i < n; ++i)
        {
            botoesLooper[(size_t) i]->k = k;
            botoesLooper[(size_t) i]->setBounds (a.getX() + i * (w + gap), a.getY(), w, a.getHeight());
        }
        ondaLooper = a.withTrimmedLeft (n * (w + gap) + juce::roundToInt (12.0f * k));
        if (ondaLooper.getWidth() < juce::roundToInt (80.0f * k))
            ondaLooper = {};
    }
    else if (! faders.empty())
    {
        // (por baixo de «Todos os ajustes ›»)
        const auto a = direita.withTrimmedTop (juce::roundToInt (34.0f * k)).withTrimmedBottom (juce::roundToInt (8.0f * k));
        const int n = (int) faders.size();
        const int w = juce::jmin (juce::roundToInt (60.0f * k), a.getWidth() / n);
        const float passo = (float) a.getWidth() / (float) n;   // space-evenly (como na especificação)
        for (int i = 0; i < n; ++i)
            faders[(size_t) i]->setBounds (juce::Rectangle<int> (w, a.getHeight()).withCentre ({ a.getX() + juce::roundToInt (passo * ((float) i + 0.5f)), a.getCentreY() }));
    }
    else if (! knobs.empty())
    {
        // (v1.29) O «Completo» no canto de cima, à direita; o que lá estava (a faixa dos passos, o «Mais») fica à esquerda dele.
        int fimDeCima = direita.getRight(), fimDaFaixa = r.getRight() - juce::roundToInt (20.0f * k);
        if (completo != nullptr)
        {
            completo->px = 12.0f * k;
            const int wC = completo->larguraPara() + juce::roundToInt (12.0f * k);
            completo->setBounds (direita.getRight() - wC, juce::roundToInt ((passosArp != nullptr || passosSlicer != nullptr ? 11.0f : 5.0f) * k), wC, juce::roundToInt (26.0f * k));
            fimDeCima = fimDaFaixa = completo->getX() - juce::roundToInt (8.0f * k);
        }
        auto a = direita.withTrimmedTop (juce::roundToInt ((passosArp != nullptr || passosSlicer != nullptr ? 42.0f : 34.0f) * k)).withTrimmedBottom (juce::roundToInt (10.0f * k));
        if (passosSlicer != nullptr)
        {
            passosSlicer->k = k;
            passosSlicer->setBounds (juce::Rectangle<int>::leftTopRightBottom (direita.getX(), juce::roundToInt (10.0f * k),
                                                                               fimDaFaixa, juce::roundToInt (38.0f * k)));
        }
        if (passosArp != nullptr)
        {
            // (v0.76) O sequenciador na faixa de cima, até à direita (os botões ficam do tamanho de sempre).
            passosArp->k = k;
            passosArp->setBounds (juce::Rectangle<int>::leftTopRightBottom (direita.getX(), juce::roundToInt (10.0f * k),
                                                                            fimDaFaixa, juce::roundToInt (38.0f * k)));
        }
        // (v1.13) Muitos botões sem nada na coluna da esquerda (o EQ paramétrico, com doze): se não chegam aos 44 px, a gaveta deixa de
        // ter coluna — o nome fica por cima e os botões ocupam a largura toda.
        semColuna = false;
        if (passosArp == nullptr && seletor == nullptr && seletor2 == nullptr && visorNam == nullptr && acoes.empty()
            && (float) a.getWidth() / (float) knobs.size() - 22.0f < 44.0f)
        {
            semColuna = true;
            a = juce::Rectangle<int>::leftTopRightBottom (x0, juce::roundToInt (58.0f * k), r.getWidth() - x0, r.getHeight() - juce::roundToInt (6.0f * k));
        }
        // (v0.85) Se os botões ficavam com menos de 44 px, o arpejador passa a duas páginas
        // (os 8 de sempre e os do sequenciador) e «MAIS ›» troca de uma para a outra.
        std::vector<AmpKnob*> vistos;
        for (auto& kn : knobs)
            vistos.push_back (kn.get());
        if (paginaArp != nullptr)
        {
            const bool cabem = id != "ARPEJO" && id != "AUTO-WAH" && id != "SINTETIZADOR" && id != "SLICER" && id != "PARAM EQ" && (float) a.getWidth() / (float) knobs.size() - 22.0f >= 44.0f;
            // (v1.22) No Delay a 1.ª página são os nove de sempre; na 2.ª, a Modulação e a 2.ª cabeça.
            const size_t primeiros = id == "DELAY" ? 9 : id == "AUTO-WAH" || id == "SINTETIZADOR" || id == "SLICER" ? 4 : 8;
            const int vista = id == "DELAY" ? paginaDelayVista : id == "REVERB" ? paginaReverbVista : id == "AUTO-WAH" ? paginaWahVista : id == "SINTETIZADOR" ? paginaSynthVista : id == "SLICER" ? paginaSlicerVista : id == "PARAM EQ" ? paginaEqVista : paginaArpVista;
            paginaArp->setVisible (! cabem);
            if (! cabem && knobs.size() > primeiros)
            {
                vistos.clear();
                for (size_t i = 0; i < knobs.size(); ++i)
                {
                    const bool nesta = id == "PARAM EQ" || id == "ARPEJO" ? (i < 4 ? 0 : i < 12 ? 1 : 2) == vista : vista == 0 ? i < primeiros : i >= primeiros;
                    knobs[i]->setVisible (nesta);
                    if (nesta)
                        vistos.push_back (knobs[i].get());
                }
                paginaArp->texto = juce::String::fromUTF8 (vista == 0 || ((id == "PARAM EQ" || id == "ARPEJO") && vista == 1) ? "MAIS ›" : "‹ VOLTAR");
                paginaArp->px = 12.0f * k;
                const int wP = paginaArp->larguraPara() + juce::roundToInt (12.0f * k);
                if (passosArp != nullptr)
                {
                    auto faixa = passosArp->getBounds();
                    paginaArp->setBounds (faixa.removeFromRight (wP).withSizeKeepingCentre (wP, juce::roundToInt (28.0f * k)));
                    faixa.removeFromRight (juce::roundToInt (8.0f * k));
                    passosArp->setBounds (faixa);
                }
                else if (passosSlicer != nullptr)
                {
                    auto faixa = passosSlicer->getBounds();
                    paginaArp->setBounds (faixa.removeFromRight (wP).withSizeKeepingCentre (wP, juce::roundToInt (28.0f * k)));
                    faixa.removeFromRight (juce::roundToInt (8.0f * k));
                    passosSlicer->setBounds (faixa);
                }
                else   // (o Delay: no canto de cima, à direita, por cima dos botões)
                    paginaArp->setBounds (fimDeCima - wP, juce::roundToInt (5.0f * k), wP, juce::roundToInt (26.0f * k));
                if (curvaViva != nullptr)
                {
                    // A curva ocupa o que os quatro botões não precisam; nas outras páginas são só botões.
                    curvaViva->k = k;
                    curvaViva->setVisible (vista == 0);
                    if (vista == 0)
                    {
                        const int wB = juce::roundToInt (juce::jmax (4.0f * 67.0f, 4.0f * 78.0f * k));
                        curvaViva->setBounds (juce::Rectangle<int>::leftTopRightBottom (direita.getX() - juce::roundToInt (8.0f * k), juce::roundToInt (12.0f * k),
                                                                                       a.getRight() - wB - juce::roundToInt (8.0f * k), r.getHeight() - juce::roundToInt (12.0f * k)));
                        a = a.removeFromRight (wB);
                    }
                }
                if (barraWah != nullptr)
                {
                    barraWah->k = k;
                    barraWah->setBounds (juce::Rectangle<int>::leftTopRightBottom (direita.getX() + juce::roundToInt (12.0f * k), paginaArp->getY(),
                                                                                   paginaArp->getX() - juce::roundToInt (16.0f * k), paginaArp->getBottom()));
                }
            }
            else
                for (auto& kn : knobs)
                    kn->setVisible (true);
        }
        else if (modoSimples() && curvaViva != nullptr)
        {
            // Nos simples, uma só página: a curva e os botões dela.
            const int wB = juce::roundToInt ((float) vistos.size() * juce::jmax (67.0f, 78.0f * k));
            curvaViva->k = k;
            curvaViva->setBounds (juce::Rectangle<int>::leftTopRightBottom (direita.getX() - juce::roundToInt (8.0f * k), juce::roundToInt (12.0f * k),
                                                                           a.getRight() - wB - juce::roundToInt (8.0f * k), r.getHeight() - juce::roundToInt (12.0f * k)));
            a = a.removeFromRight (wB);
        }
        else if (modoSimples() && barraWah != nullptr)
        {
            barraWah->k = k;
            barraWah->setBounds (juce::Rectangle<int>::leftTopRightBottom (direita.getX() + juce::roundToInt (12.0f * k), completo->getY(),
                                                                           completo->getX() - juce::roundToInt (16.0f * k), completo->getBottom()));
        }
        const int n = (int) vistos.size();
        const int w = juce::jmin (juce::roundToInt (130.0f * k), a.getWidth() / n);
        const float passo = (float) a.getWidth() / (float) n;
        const float diam = juce::jmin (72.0f * k, (float) w - 22.0f);   // v0.88: 72 px, como na maquete
        for (int i = 0; i < n; ++i)
        {
            auto* kn = vistos[(size_t) i];
            kn->diametroMax = diam;
            kn->letraNome = juce::jmin (14.0f * k, (float) w / 7.0f);
            kn->letraValor = juce::jmin (13.0f * k, (float) w / 8.0f);
            kn->setBounds (juce::Rectangle<int> (w, a.getHeight()).withCentre ({ a.getX() + juce::roundToInt (passo * ((float) i + 0.5f)), a.getCentreY() })
                               .withY (a.getY()));
        }
    }
}

// (v1.24) A curva verdadeira do EQ gráfico, por trás dos faders e à escala deles: com o Exato passa no meio das tampas.
void PainelPropriedades::pintaCurvaDoGeq (juce::Graphics& g) const
{
    const int modo = proc.eqModo(), n = fx::GraphicEq::bandCount (modo);
    if ((int) knobs.size() < n || n < 2)
        return;
    const double taxa = proc.getCurrentSampleRate() > 0.0 ? proc.getCurrentSampleRate() : 48000.0;
    const auto certos = geqExatoDesenhado ? fx::GraphicEq::ganhosCertos (taxa, modo, geqDesenhado) : geqDesenhado;
    const auto calha = knobs[0]->calha().translated ((float) knobs[0]->getX(), (float) knobs[0]->getY());
    auto xDe = [&] (int b) { return (float) knobs[(size_t) b]->getBounds().getCentreX(); };
    const float porDb = calha.getHeight() * 0.5f / fx::GraphicEq::maxDb (modo);
    juce::Path linha;
    for (int b = 0; b + 1 < n; ++b)
        for (int i = b == 0 ? 0 : 1; i <= 12; ++i)
        {
            const float t = (float) i / 12.0f;
            const double hz = fx::GraphicEq::frequency (modo, b) * std::pow ((double) fx::GraphicEq::frequency (modo, b + 1) / fx::GraphicEq::frequency (modo, b), (double) t);
            const float x = xDe (b) + (xDe (b + 1) - xDe (b)) * t;
            const float y = calha.getCentreY() - juce::jlimit (-calha.getHeight() * 0.62f, calha.getHeight() * 0.62f, (float) fx::GraphicEq::responseDb (taxa, modo, certos, hz) * porDb);
            if (b == 0 && i == 0)   // (o isEmpty do Path só conta linhas)
                linha.startNewSubPath (x, y);
            else
                linha.lineTo (x, y);
        }
    auto area = linha;
    area.lineTo (xDe (n - 1), calha.getCentreY());
    area.lineTo (xDe (0), calha.getCentreY());
    area.closeSubPath();
    g.setColour (colours::ac.withAlpha (0.10f));
    g.fillPath (area);
    g.setColour (colours::ac.withAlpha (0.65f));
    g.strokePath (linha, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void PainelPropriedades::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (compacto)
    {
        const float k = juce::jlimit (0.7f, 1.2f, r.getHeight() / 56.0f);
        desenhaCartao (g, r, 8.0f);
        if (! locked && ! todosArea.isEmpty())
        {
            g.setColour (fundo2);
            g.fillRoundedRectangle (todosArea.toFloat(), 4.0f * k);
            g.setColour (tx);
            g.setFont (lbl (11.0f * k));
            g.drawText (T ("Todos os ajustes ›"), todosArea.toFloat(), juce::Justification::centred, false);
        }
        return;
    }
    const float k = juce::jlimit (0.7f, 1.2f, juce::jmin (r.getHeight() / 186.0f, r.getWidth() / 1100.0f));
    desenhaCartao (g, r, 8.0f);
    g.setColour (borda);
    if (! semColuna)
        g.fillRect (juce::Rectangle<float> ((float) divisoria, 20.0f * k, 1.0f, r.getHeight() - 40.0f * k));
    if (id.isEmpty())
        return;
    if (id == "EQ")
        pintaCurvaDoGeq (g);
    const float x0 = 24.0f * k;
    // O nome (v0.88: 23 px, 600, como numa frase), até onde começam os botões.
    const float fim = tirar.isVisible() ? (float) tirar.getX() : ligar.isVisible() ? (float) ligar.getX() : (float) divisoria - x0;
    if (colours::pedais == ambiente::Cores::blocos)
    {
        // v0.90 (o Live mode D5): o nome grande, em maiúsculas, na cor da família, com uma barra dessa cor à esquerda.
        const auto cor = PedalPill::corDaCategoria (id);
        g.setColour (cor);
        g.fillRect (juce::Rectangle<float> (0.0f, 10.0f * k, 5.0f * k, r.getHeight() - 20.0f * k));
        grafite::escreve (g, upper (N (titulo)), juce::Rectangle<float> (x0, 10.0f * k, juce::jmax (40.0f, fim - x0 - 10.0f * k), 52.0f * k),
                          38.0f * k, 700);
    }
    else
    {
    g.setColour (tx2);
    g.setFont (letra (23.0f * k, 600));
    g.drawFittedText (misto (upper (N (titulo))), juce::Rectangle<float> (x0, 16.0f * k, juce::jmax (40.0f, fim - x0 - 10.0f * k), 40.0f * k).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.6f);
    }
    g.setColour (mut);
    g.setFont (lbl (11.0f * k));
    if (ruido.isNotEmpty())   // (v1.06) o ruído do ajuste do Overdrive: uma nota ao lado do ON
        g.drawFittedText (ruido, juce::Rectangle<int>::leftTopRightBottom (ligar.getRight() + juce::roundToInt (14.0f * k), ligar.getY(), divisoria - juce::roundToInt (x0), ligar.getBottom()),
                          juce::Justification::centredLeft, 1, 0.7f);
    if (semColuna)   // (v1.13) sem coluna: «no loop · ligado» ao lado do ON
        g.drawFittedText (onde, juce::Rectangle<int> (ligar.getRight() + juce::roundToInt (14.0f * k), ligar.getY(), juce::roundToInt (220.0f * k), ligar.getHeight()),
                          juce::Justification::centredLeft, 1, 0.8f);
    else if (seletor == nullptr && visorNam == nullptr && reducaoArea.isEmpty())   // (v0.72: com o seletor rotativo a linha «modo · no loop · ligado» sai, como na maqueta)
        g.drawFittedText (onde, juce::Rectangle<float> (x0, 62.0f * k, (float) divisoria - x0 * 1.5f, 16.0f * k).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    if (! reducaoArea.isEmpty())
    {
        // A redução do compressor: 0 a 24 dB, com o número.
        auto a = reducaoArea.toFloat();
        auto cima = a.removeFromTop (20.0f * k);
        g.setFont (letra (13.0f * k, 600));
        g.setColour (mut);
        g.drawText (T ("A comprimir"), cima, juce::Justification::centredLeft, false);
        g.setColour (reducaoVista >= 0.5f ? tx2 : mut);
        g.drawText (reducaoVista >= 0.5f ? juce::String::fromUTF8 ("−") + juce::String (juce::roundToInt (reducaoVista)) + " dB" : juce::String ("0 dB"),
                    cima, juce::Justification::centredRight, false);
        const auto barra = a.withTrimmedTop (6.0f * k).withHeight (8.0f * k);
        g.setColour (trk);
        g.fillRoundedRectangle (barra, barra.getHeight() * 0.5f);
        if (reducaoVista >= 0.5f)
        {
            g.setColour (ac);
            g.fillRoundedRectangle (barra.withWidth (barra.getWidth() * juce::jlimit (0.03f, 1.0f, reducaoVista / 24.0f)), barra.getHeight() * 0.5f);
        }
    }
    if (! bandas.empty())
        g.drawText (N ("BANDAS"), juce::Rectangle<float> (x0, 136.0f * k, 80.0f * k, 28.0f * k), juce::Justification::centredLeft, false);
    if (id == "LOOPER")
    {
        // O estado em letras grandes (com a cor da ação), as camadas e a duração, a barra da volta
        // (a gravar: o que já se gravou dos 60 s) e, no modo de um só botão, o que faz o pedal.
        using Estado = loop::Looper::State;
        const auto estado = proc.looper.getState();
        const float largura = (float) divisoria - x0 * 2.0f;
        const auto corEstado = estado == Estado::recording ? juce::Colour (0xffff4d4d) : estado == Estado::overdubbing ? juce::Colour (0xffff9a2e)
                             : estado == Estado::playing ? juce::Colour (0xff34d07f) : tx2;
        g.setColour (legivel (corEstado, sup));
        g.setFont (letra (32.0f * k, 800));
        g.drawFittedText (getEstadoLooper(), juce::Rectangle<float> (x0, 80.0f * k, largura, 36.0f * k).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        const int camadas = proc.looper.getLayers();
        const double dur = proc.looper.getLengthSeconds(), pos = proc.looper.getPositionSeconds();
        const auto ponto = juce::String::fromUTF8 (" · ");
        juce::String linha = (camadas == 1 ? T ("1 camada") : T ("{n} camadas").replace ("{n}", juce::String (camadas)));
        if (estado != Estado::empty)
            linha << ponto << (estado == Estado::recording ? decimal ((float) dur, 1) + " s" : decimal ((float) pos, 1) + " / " + decimal ((float) dur, 1) + " s");
        g.setColour (tx);
        g.setFont (letra (13.0f * k, 700));
        g.drawFittedText (linha, juce::Rectangle<float> (x0, 118.0f * k, largura, 18.0f * k).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        const auto barra = juce::Rectangle<float> (x0, 142.0f * k, largura, 6.0f * k);
        g.setColour (trk);
        g.fillRoundedRectangle (barra, 3.0f * k);
        const float frac = estado == Estado::recording ? (float) (dur / 120.0)   /* a memória do Looper */ : dur > 0.0 ? (float) (pos / dur) : 0.0f;
        if (estado != Estado::empty && estado != Estado::stopped)
        {
            g.setColour (legivel (corEstado, sup));
            g.fillRoundedRectangle (barra.withWidth (juce::jmax (barra.getHeight(), barra.getWidth() * juce::jlimit (0.0f, 1.0f, frac))), 3.0f * k);
        }
        if (! ondaLooper.isEmpty())
        {
            // (v0.83) A forma de onda: barras do que já se tocou na cor do estado, o resto apagado;
            // por baixo o tempo.
            auto o = ondaLooper.toFloat();
            auto rodape = o.removeFromBottom (18.0f * k);
            o.removeFromBottom (4.0f * k);
            const int nb = juce::jlimit (8, 160, juce::roundToInt (o.getWidth() / (5.0f * k)));
            float picos[160] {};
            proc.looper.picos (picos, nb);
            const float passo = o.getWidth() / (float) nb, wb = juce::jmax (1.5f, passo * 0.6f);
            const float fracOnda = estado == Estado::recording ? 1.0f : dur > 0.0 ? (float) (pos / dur) : 0.0f;
            for (int i = 0; i < nb; ++i)
            {
                const float h = juce::jmax (2.0f * k, o.getHeight() * juce::jmin (1.0f, std::sqrt (picos[i]) * 1.1f));
                const bool tocado = estado != Estado::empty && estado != Estado::stopped && ((float) i + 0.5f) / (float) nb <= fracOnda;
                g.setColour (estado == Estado::empty ? trk : tocado ? legivel (ac, sup) : mut.withAlpha (0.6f));
                g.fillRoundedRectangle (juce::Rectangle<float> (o.getX() + passo * (float) i + (passo - wb) * 0.5f, o.getCentreY() - h * 0.5f, wb, h), wb * 0.5f);
            }
            auto minutos = [] (double t) { const int s = juce::roundToInt (std::floor (t)); return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2); };
            g.setColour (tx);
            g.setFont (letra (13.0f * k, 700));
            g.drawText (estado == Estado::empty ? juce::String ("0:00") : estado == Estado::recording ? minutos (dur) : minutos (pos) + " / " + minutos (dur),
                        rodape, juce::Justification::centredLeft, false);
            g.setColour (mut);
            g.setFont (lbl (11.0f * k));
            g.drawText (T ("DEPOIS DO AMP"), rodape, juce::Justification::centredRight, false);
        }
        if (proc.params.getRawParameterValue ("loop_1btn")->load() > 0.5f)
        {
            g.setColour (mut);
            g.setFont (letra (11.0f * k, 600));
            g.drawFittedText (T ("pedal: toque · 2 toques param · segurar 1 s desfaz, 2 s apaga"),
                              juce::Rectangle<float> (x0, 154.0f * k, largura, 26.0f * k).toNearestInt(), juce::Justification::centredLeft, 2, 0.75f);
        }
    }
    // «Todos os ajustes ›» (abre o painel de ecrã inteiro, com a ajuda e as ações).
    if (! locked && ! todosArea.isEmpty())
    {
        g.setColour (fundo2);
        g.fillRoundedRectangle (todosArea.toFloat(), 4.0f * k);
        g.setColour (tx);
        g.drawText (T ("Todos os ajustes ›"), todosArea.toFloat(), juce::Justification::centred, false);
    }
}

void PainelPropriedades::mouseUp (const juce::MouseEvent& e)
{
    if (! locked && todosArea.contains (e.getPosition()) && onTodos != nullptr)
        onTodos (id);
}


// --- O Palco ---

namespace
{
    const char* const canalNome[] = { "CLEAN", "CRUNCH", "LEAD" };
    // Um pedal que muda de lugar (arrastando): os da ordem do som. O EQ, o delay e o reverb têm o seu sítio.
    bool arrasta (const juce::String& id) { return BactoneProcessor::defaultPedalChain (id) >= 0; }
    // O Synth fica em frente (precisa da guitarra limpa; ver o LEIA-ME). (v0.76: o Arpeggiator já
    // vai para o loop; a posição dele segue a fila onde o largam.)
    bool soEmFrente (const juce::String& id) { return id == "SINTETIZADOR"; }
    // O nome de um pedal no nome sugerido de um patch ("Overdrive", "Param EQ").
    juce::String nomeBonito (const juce::String& id)
    {
        if (id == "SINTETIZADOR") return "Synth";
        if (id == "ARPEJO")       return "Arpeggiator";
        if (id == "PARAM EQ")     return "Param EQ";
        if (id == "EQ")           return "EQ";
        if (id == "AUTO-WAH")     return "Auto-wah";
        if (id == "PEDAL NAM")    return "NAM";
        return id.substring (0, 1) + id.substring (1).toLowerCase();
    }
}

StageView::StageView (BactoneProcessor& p, std::function<void (const juce::String&, juce::Component*)> menu)
    : proc (p), midiMenu (std::move (menu)), logo (logotipo::cria()), propriedades (p, midiMenu), pedalDesenhado (p, midiMenu)
{
    // O amp: os canais, o visor do modelo (a lista num toque, ‹ › o anterior e o seguinte), os seis
    // botões, e o AJUSTAR (o painel do canal, em ecrã inteiro).
    combo = std::make_unique<AmpCombo> (proc);
    combo->onChannel = [this] (int canal) { setParam ("amp", (float) canal); };
    combo->learnId = "amp";
    combo->onRightClick = [this] (juce::Component* c) { midiMenu ("amp", c); };
    combo->onAdjust = [this]
    {
        const int canal = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
        openPanel (juce::String (canalNome[canal]));
    };
    combo->modelChip.onClick = [this] { openNamPanel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load())); };
    combo->modelChip.onStep = [this] (int dir) { stepNamModel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()), dir); };
    for (auto& k : combo->knobs)
        k->onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
    // O gate é um botão do amp: no mínimo fica desligado; rodado, liga-se. Carregar 1 s: as propriedades do gate.
    combo->gateKnob->onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
    combo->gateKnob->onChange = [this] { setParam ("gate_on", proc.params.getRawParameterValue ("gate_thresh")->load() > -79.5f ? 1.0f : 0.0f); };
    combo->gateKnob->onAdjust = [this] { abrePropriedades ("GATE"); };
    addAndMakeVisible (*combo);

    // A coluna (v0.51): as definições estão no próprio cartão; um toque no resto abre a lista das IR
    // (no Live mode não: nada de listas).
    cab.onClick = [this] { if (! concert) showCabMenu(); };
    cab.onLigar = [this] { trocaColuna (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load())); };
    cab.onEscolherIr = [this] { showCabMenu(); };
    cab.onImportarIr = [this] { chooseIrFiles (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load())); };
    cab.onSemIr = [this] { proc.clearImpulseResponse (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load())); };
    cab.learnId = "cab";
    cab.onRightClick = [this] (juce::Component* c) { midiMenu ("cab", c); };
    // v0.53 (a proposta 6D): o cartão sai de ao lado do amp (o amp fica com a largura toda); a coluna
    // abre-se com o pedal «Coluna» do fim da fila (até à v0.59, um botão do rodapé), à esquerda das filas.
    addChildComponent (cab);
    addChildComponent (cabo);
    painelColuna.onEscolheCanal = [this] (int c)
    {
        colunaCanal = c;
        atualizaPainelColuna();
    };
    painelColuna.onLigar = [this] { trocaColuna (canalDaColuna()); };
    painelColuna.onEscolherIr = [this] { openIrPanel (canalDaColuna()); };
    painelColuna.onImportarIr = [this] { chooseIrFiles (canalDaColuna()); };
    painelColuna.onSemIr = [this] { proc.clearSegundaIr (canalDaColuna()); proc.clearImpulseResponse (canalDaColuna()); sincronizaColunas(); };
    painelColuna.criaBotoes (proc.params);
    for (auto& b : painelColuna.getKnobs())
    {
        b->onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
        b->setTooltip (ajuda::parametro (b->getParamId()));
    }
    painelColuna.onEscolherSegunda = [this] { openIrPanel (canalDaColuna(), true); };
    painelColuna.onTirarSegunda = [this] { proc.clearSegundaIr (canalDaColuna()); sincronizaColunas(); atualizaPainelColuna(); };
    painelColuna.onPassoSegunda = [this] (int dir) { passoSegundaIr (canalDaColuna(), dir); };
    painelColuna.onMesma = [this] { poeColunaMesma (! colunaMesma()); };
    painelColuna.onPassoIr = [this] (int dir) { passoIr (canalDaColuna(), dir); };
    // (v0.73) A fila «My patches».
    filaPatches.onToque = [this] (int lugar)
    {
        if (proc.patchNome (lugar).isEmpty())
            gravaNoLugar (lugar);
        else if (proc.loadPatch (lugar))
        {
            refrescaPatches();
            refresh ({}, {}, {}, {});
        }
    };
    filaPatches.onGravar = [this]
    {
        // O primeiro lugar livre (todos cheios: o menu do último chamado, para gravar por cima).
        for (int i = 0; i < BactoneProcessor::numPatches; ++i)
            if (proc.patchNome (i).isEmpty())
            {
                gravaNoLugar (i);
                return;
            }
        menuDoPatch (juce::jmax (0, proc.getPatchAtual()));
    };
    filaPatches.onLongo = [this] (int lugar) { menuDoPatch (lugar); };
    filaPatches.onRegravar = [this]
    {
        if (proc.regravaPatch())
            regravadoEm = juce::Time::getMillisecondCounter();
        atualizaMarcaDoPatch();
    };
    filaPatches.onDesfazer = [this]
    {
        proc.desfazRegravacao();
        atualizaMarcaDoPatch();
    };
    addAndMakeVisible (filaPatches);
    refrescaPatches();
    faixaColuna.onEscolherIr = [this] { openIrPanel (canalDaColuna()); };
    faixaColuna.onImportarIr = painelColuna.onImportarIr;
    faixaColuna.onSemIr = painelColuna.onSemIr;
    faixaColuna.onCopiar = [this] (int para) { copiaColuna (canalDaColuna(), para); };
    // (22/12/2026, pedido do utilizador) Passou para cima, num cartão ao lado do amp; as opções dela (os três canais, Escolher
    // IR...) abrem na gaveta com um toque, como as dos pedais, e as filas ficam com a largura toda.
    painelColuna.caixa = true;
    addChildComponent (painelColuna);
    cartaoColuna.onLigar = [this] { trocaColuna (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load())); };
    cartaoColuna.onAbrir = [this] { abreColuna (! colunaAberta); };
    cartaoColuna.onPassoIr = [this] (int dir) { passoIr (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()), dir); };
    addAndMakeVisible (cartaoColuna);
    // (v1.19) O outboard: duas unidades à direita das filas.
    for (int u = 0; u < BactoneProcessor::numOutboards; ++u)
    {
        auto* drive = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (BactoneProcessor::outboardParam (u, "drive")));
        auto* mix = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (BactoneProcessor::outboardParam (u, "mix")));
        auto unidade = std::make_unique<UnidadeOutboard> (u, *drive, *mix);
        unidade->onLigar = [this, u]
        {
            if (auto* par = proc.params.getParameter (BactoneProcessor::outboardParam (u, "on")))
            {
                // Sem captura, ligar abre o menu para escolher uma (uma unidade vazia ligada não faz nada).
                if (par->getValue() < 0.5f && proc.getOutboardFile (u) == juce::File() && ! concert)
                {
                    showMenu (outboardMenu (u), outboard[(size_t) u].get());
                    return;
                }
                par->beginChangeGesture();
                par->setValueNotifyingHost (par->getValue() > 0.5f ? 0.0f : 1.0f);
                par->endChangeGesture();
            }
        };
        unidade->onMenu = [this, u] { if (! concert) showMenu (outboardMenu (u), outboard[(size_t) u].get()); };
        unidade->onPasso = [this, u] (int dir) { passoOutboard (u, dir); };
        for (int i = 0; i < 2; ++i)
        {
            unidade->getKnob (i).onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
            unidade->getKnob (i).setTooltip (ajuda::parametro (BactoneProcessor::outboardParam (u, i == 0 ? "drive" : "mix")));
        }
        addAndMakeVisible (*unidade);
        outboard[(size_t) u] = std::move (unidade);
    }
    addChildComponent (faixaColuna);

    // As pílulas: todas existem; só as da fila ficam à vista (arrumaFilas).
    for (const auto& id : BactoneProcessor::pedaisDasFilas())
    {
        auto pill = std::make_unique<PedalPill> (id, nomeDoPedal (id));
        const juce::String on (BactoneProcessor::pedalOnParam (id));
        pill->onClick = [this, on] { toggle (on.toRawUTF8()); };
        pill->learnId = on;
        // (v0.85, pedido do utilizador) O botão direito também oferece «Tirar da cadeia».
        pill->onRightClick = [this, on, id] (juce::Component* c) { pedalDoMenu = id; midiMenu (on, c); pedalDoMenu = {}; };
        pill->onAdjust = [this, id] { abrePropriedades (id); };
        // (v0.72) Todos os pedais com LIGADO se arrastam: para fora das filas, tira-se da cadeia (o
        // «Tirar da cadeia» saiu); os do sítio fixo (EQ, delay, reverb) só saem, não mudam de lugar.
        if (BactoneProcessor::pedalOnParam (id) != nullptr)
            pill->onArrasta = [this, id] (juce::Point<int> ponto, int fase) { arrastaPedal (id, ponto, fase); };
        if (const auto tecla = teclaDe (id); tecla != 0)
            pill->keyHint = juce::String::charToString (tecla);
        addChildComponent (*pill);
        pills[id] = std::move (pill);
    }
    for (int c = 0; c < 2; ++c)
    {
        addButtons[(size_t) c] = std::make_unique<PedalPill> ("+", "+");
        addButtons[(size_t) c]->mais = true;
        addButtons[(size_t) c]->onClick = [this, c] { abreJuntar (c); };
        addChildComponent (*addButtons[(size_t) c]);
    }
    looperPill = std::make_unique<PedalPill> ("LOOPER", "LOOPER");
    looperPill->toqueAbre = true;
    looperPill->onAdjust = [this] { abrePropriedades ("LOOPER"); };
    addChildComponent (*looperPill);   // (v0.83: fora das filas; abre-se pelo botão do rodapé)
    rodapeLooper.onClick = [this] { abrePropriedades ("LOOPER"); };
    addAndMakeVisible (rodapeLooper);
    // A coluna (v0.60, pedido do utilizador: «a cabine pode passar a ser pedal»): o último pedal da fila,
    // ao lado do Looper. Um toque abre (ou fecha) o painel dela à esquerda; a luz diz se a IR do canal soa.
    colunaPill = std::make_unique<PedalPill> ("COLUNA", "COLUNA");
    colunaPill->toqueAbre = true;
    colunaPill->nomeNaLingua = true;
    colunaPill->onAdjust = [this] { abreColuna (! colunaAberta); };
    addChildComponent (*colunaPill);   // (v0.83: a coluna passou a ser a caixa à direita das filas)

    // O painel de propriedades.
    propriedades.onSimples = [this] (const juce::String& pedal, bool s) { setSimplesDoPedal (pedal, s); };
    painelColuna.onSimples = [this] (bool s) { setSimplesDoPedal ("COLUNA", s); };
    propriedades.onTirar = [this] (const juce::String& id) { removePedal (id); };
    propriedades.onTodos = [this] (const juce::String& id) { openPanel (id); };
    addAndMakeVisible (propriedades);
    addChildComponent (pedalDesenhado);

    // As ferramentas do cabeçalho.
    tap.onClick = [this] { proc.tapTempo(); };
    tap.onAdjust = [this] { abrePropriedades ("TAP"); };
    tap.keyHint = juce::String::fromUTF8 ("ESPAÇO");
    tap.learnId = "tap_btn";   // (v1.10) aprende um pedal MIDI
    tap.onRightClick = [this] (juce::Component* c) { midiMenu ("tap_btn", c); };
    tunerTile.onClick = [this] { toggle ("tuner_on"); };
    tunerTile.onAdjust = [this] { tunerAberto = true; };   // o ecrã inteiro
    tunerTile.learnId = "tuner_on";
    tunerTile.onRightClick = [this] (juce::Component* c) { midiMenu ("tuner_on", c); };
    tunerOverlay.onTurnOff = [this] { tunerAberto = false; };
    tunerOverlay.onMute = [this] { toggle ("tuner_on"); };
    tunerOverlay.onOptions = [this] { tunerAberto = false; openPanel ("AFINADOR"); };
    tunerOverlay.onStrobeChanged = [this] (bool s) { proc.params.state.setProperty ("afinadorEstrobo", s, nullptr); };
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
    output = std::make_unique<OutputTile> (*dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter ("saida")));
    output->learnId = "saida";
    output->onRightClick = [this] (juce::Component* c) { midiMenu ("saida", c); };
    for (auto* c : std::initializer_list<juce::Component*> { &tap, &tunerTile, output.get() })
        addAndMakeVisible (c);

    // A barra de baixo e os botões do cabeçalho.
    recordButton.onClick = [this] { if (onRecord != nullptr) onRecord(); };
    comboButton.onCarregar = [this] (bool carregado) { setParam ("combo", carregado ? 1.0f : 0.0f); };
    comboButton.onRightClick = [this] (juce::Component* c) { midiMenu ("combo", c); };
    comboButton.setTooltip (T ("COMBO: enquanto carrega, liga os pedais do COMBO (para um solo). Os pedais escolhem-se com o botão direito em cada pedal; o botão direito aqui faz o MIDI learn."));
    // (21/12/2026) Escondido a pedido do utilizador: os patches fazem o mesmo. O parâmetro "combo" e o
    // MIDI continuam (um controlador que o tenha aprendido ainda funciona).
    addChildComponent (comboButton);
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
    // v0.80 (pedido do utilizador): o Layout do cabeçalho e o «Options» da barra do título juntam-se
    // no botão Opções, na barra de baixo. Saíram os botões Presets, Som A/B e Desfazer.
    opcoesButton.onClick = [this] { showMenu (styleMenu(), &opcoesButton); };
    patchAntes.onClick = [this] { passoPatch (-1); };
    patchDepois.onClick = [this] { passoPatch (1); };
    patchAntes.setTooltip (T ("Patch anterior"));
    patchDepois.setTooltip (T ("Patch seguinte"));
    gravarButton.destaque = true;
    gravarButton.primario = true;   // v0.88: o botão cheio do fundo do painel do lado
    gravarButton.onClick = [this] { abreGravar(); };
    gravarButton.setTooltip (T ("Gravar este som como patch (Ctrl+S)"));
    // (v0.67, ecrã R1) O painel do lado: os patches, os modelos NAM e as IR do canal.
    // Antes dos botões: o Gravar vai para o fundo dele (por cima).
    // (21/12/2026, pedido do utilizador) O painel do lado saiu do RIG: é a página do separador BIBLIOTECA.
    lado.pagina = true;
    lado.onRecolher = [this] { mostraBiblioteca (false); };
    abaRig.soToque = abaBiblioteca.soToque = abaYoutube.soToque = abaYoutube.traduzido = true;   // desenha-os o Palco (a caixa, o escolhido um tom acima)
    abaRig.traduzido = true;
    abaRig.escolhida = true;
    abaRig.onClick = [this] { mostraBiblioteca (false); };
    abaYoutube.onClick = [this] { mostraYoutube (true); };
    addChildComponent (abaYoutube);
    // (v1.14) O separador BACKING TRACKS.
    abaFaixas.soToque = abaFaixas.traduzido = true;
    abaFaixas.onClick = [this] { mostraFaixas (true); };
    addChildComponent (abaFaixas);
    addChildComponent (paginaFaixas);
    paginaFaixas.setPasta (namFolder.getSiblingFile ("Backing tracks"));
    paginaFaixas.onMudou = [this]
    {
        // Uma faixa carregada: o misturador passa a mandar nela; a tocar, o YouTube cala-se.
        const auto e = proc.getLeitorFaixa().estado();
        fonteFicheiro = e.ha;
        trackPedida = e.toca;
        setParam ("track_toca", e.toca ? 1.0f : 0.0f);
        if (e.toca && paginaYoutube.getEstado().toca)
            paginaYoutube.setToca (false);
        proc.getLeitorFaixa().setVelocidade (velocidadesDaTrack[juce::jlimit (0, 2, velVista)]);
        acompanhaTrack();
        repaint();
    };
    paginaFaixas.onPlay = [this] { fonteFicheiro = true; trackPlay(); };
    paginaFaixas.onRepete = [this] { fonteFicheiro = true; proc.getLeitorFaixa().repete(); acompanhaTrack(); };
    paginaFaixas.onVelocidade = [this] { fonteFicheiro = true; trackVelocidade(); };
    paginaFaixas.onErros = [this] (const juce::StringArray& erros) { showErrors (erros); };
    addChildComponent (paginaYoutube);
    paginaYoutube.onVoltar = [this] { mostraYoutube (! noYoutube); };
    paginaYoutube.onVolumeDaPagina = [this] (float v) { setParam ("track_vol", v); };
    paginaYoutube.onEstado = [this]
    {
        const auto& e = paginaYoutube.getEstado();
        if (e.toca && fonteFicheiro)
        {
            // (v1.14) O YouTube a tocar: o misturador volta a mandar nele e a faixa para.
            fonteFicheiro = false;
            proc.getLeitorFaixa().toca (false);
        }
        if (! fonteFicheiro && trackPedida != e.toca)
        {
            // O play mexido na página: o parâmetro (o MIDI, a DAW) vai atrás.
            trackPedida = e.toca;
            setParam ("track_toca", e.toca ? 1.0f : 0.0f);
        }
        if (e.ha && e.endereco != layout.youtube)
        {
            layout.youtube = e.endereco;
            layout.grava (layoutFile);
        }
        repaint (abasArea);
        acompanhaTrack();
    };
    faixaTrack = std::make_unique<FaixaTrack> (*dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter ("saida")),
                                               *dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter ("track_vol")));
    faixaTrack->onPlay = [this] { trackPlay(); };
    faixaTrack->onNome = [this] { if (fonteFicheiro || ! youtube::disponivel()) mostraFaixas (true); else mostraYoutube (true); };
    faixaTrack->onRepete = [this]
    {
        if (fonteFicheiro)
            proc.getLeitorFaixa().repete();
        else
            paginaYoutube.repete();
        acompanhaTrack();
    };
    faixaTrack->onVelocidade = [this] { trackVelocidade(); };
    paginaYoutube.onVelocidadeDaPagina = [this] (float v)
    {
        // Mudada no leitor: se for uma das nossas, o parâmetro vai atrás (as outras mostram-se, sem ele).
        for (int i = 0; i < 3; ++i)
            if (std::abs (v - velocidadesDaTrack[i]) < 1.0f)
                setParam ("track_vel", (float) (velVista = i));
    };
    faixaTrack->onRightClick = [this] (const juce::String& id, juce::Component* c) { midiMenu (id, c); };
    addChildComponent (*faixaTrack);
    setParam ("track_toca", 0.0f);   // ainda não há nada a tocar (o estado guardado podia dizer que sim)
    setParam ("track_vel", 0.0f);    // e começa-se sempre à velocidade normal
    repeteVisto = proc.params.getRawParameterValue ("track_repete")->load() > 0.5f;
    abaBiblioteca.onClick = [this] { mostraBiblioteca (true); };
    addAndMakeVisible (abaRig);
    addAndMakeVisible (abaBiblioteca);
    addAndMakeVisible (medidorEntrada);
    addAndMakeVisible (medidorSaida);
    lado.onTudo = [this] (int s)
    {
        const int canal = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
        if (s == PainelLado::presets)      openPanel ("PRESETS");
        else if (s == PainelLado::nam)     openNamPanel (canal);
        else                               openIrPanel (canal);
    };
    lado.onIr = [this] (const juce::File& f)
    {
        const int canal = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
        return escolheIr (canal, f);
    };
    lado.onMudou = [this]
    {
        esqueceNomesNam();   // (pode ter mudado o nome de um modelo)
        updateAmpAndCab();
        sincronizaColunas();
    };
    addAndMakeVisible (lado);
    for (auto* b : { &recordButton, &concertButton, &opcoesButton, &patchAntes, &patchDepois })
        addAndMakeVisible (b);
    lado.addAndMakeVisible (gravarButton);   // no fundo do painel do lado
    // O patch no cabeçalho saiu (v0.67: o nome já está no visor do amp; o afinador fica com o lugar).
    patchAntes.setVisible (false);
    patchDepois.setVisible (false);
    updateButton.onClick = [this] { procuraVersao(); };
    updateButton.feito = true;   // o texto muda com o estado: já vem na língua certa
    updateButton.setTooltip (T ("Procura uma versão nova em tonedraw.com e atualiza o programa"));
    addChildComponent (updateButton);
    // A faixa do MIDI learn: por cima de tudo; tocar nela cancela.
    faixaMidi.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1f4fa8));
    faixaMidi.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff1f4fa8));
    faixaMidi.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    faixaMidi.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    faixaMidi.onClick = [this]
    {
        if (proc.getMidiLearnTarget().isNotEmpty())
            proc.cancelMidiLearn();
        aprendendoAntes = {};
        faixaMidiAte = 0;
        faixaMidi.setVisible (false);
    };
    addChildComponent (faixaMidi);
    avisoPlaca.onEscolher = [this] { if (audioSettingsAction != nullptr) audioSettingsAction(); };
    addChildComponent (avisoPlaca);

    layout = disposicao::Disposicao::le (layoutFile);
    // (v1.29) Uma instalação nova começa com os parâmetros simples; quem já usava o programa continua a ver tudo. (O Palco.json só nasce ao
    // mudar uma opção: quem já o abriu tem a marca da primeira vez ou a das novidades.) Fica logo escrito.
    if (novosEmSimples && ! layoutFile.existsAsFile() && ! pastaUtilizador().getChildFile ("PrimeiraVez.txt").existsAsFile()
        && ! pastaUtilizador().getChildFile ("Novidades.txt").existsAsFile())
    {
        layout.simples = true;
        layout.grava (layoutFile);
    }
    aplicaLayout (false);
    aplicaSimples();
    abrePropriedades ("DELAY");
}

PedalPill* StageView::getPill (const juce::String& id) const
{
    const auto it = pills.find (id);
    return it != pills.end() && it->second->isVisible() ? it->second.get() : nullptr;
}

juce::StringArray StageView::filaNoEcra (int fila) const
{
    return naFilaMostrada[(size_t) juce::jlimit (0, 1, fila)];
}

bool StageView::comPedalDesenhado() const
{
    return BactoneProcessor::pedaisDasFilas().contains (aberto);
}

void StageView::abrePropriedades (const juce::String& id)
{
    colunaAberta = false;   // a gaveta é só uma: abrir um pedal fecha a coluna
    mostraGaveta (id);
}

void StageView::mostraGaveta (const juce::String& id)
{
    aberto = id;
    propriedades.locked = concert;
    propriedades.mostra (id);
    pedalDesenhado.locked = concert;
    pedalDesenhado.mostra (id, propriedades.getItensNoPedal());
    propriedades.setVisible (! colunaAberta);
    painelColuna.setVisible (colunaAberta);
    for (auto& [pid, pill] : pills)
        pill->set (pill->isOn(), pid == aberto && ! colunaAberta);
    looperPill->set (false, aberto == "LOOPER" && ! colunaAberta);
    colunaPill->set (colunaPill->isOn(), colunaAberta);
    updateAmpAndCab();
    repaint();
}

void StageView::mostraBiblioteca (bool sim)
{
    // (21/12/2026) RIG: o amp, os pedais, a coluna, a gaveta e os patches. BIBLIOTECA: o painel do lado
    // (patches, NAM e IR) em página inteira, por cima do RIG; os painéis de ecrã inteiro ficam por cima dele.
    naBiblioteca = sim && ! concert && bibliotecaDisponivel;
    noYoutube = nasFaixas = false;
    juntarPedal.reset();
    resized();
    if (naBiblioteca)
    {
        lado.toFront (false);
        for (juce::Component* c : std::initializer_list<juce::Component*> { panel.get(), namPanel.get(), irPanel.get(), presetPanel.get(),
                                                                             midiPanel.get(), gravar.get(), janelaVolumes.get(), primeiraVez.get(), janelaAtualizar.get(), janelaBeta.get() })
            if (c != nullptr && c->isVisible())
                c->toFront (false);
        if (tunerOverlay.isVisible())
            tunerOverlay.toFront (false);
        if (faixaMidi.isVisible())
            faixaMidi.toFront (false);
        if (avisoPlaca.isVisible())
            avisoPlaca.toFront (false);
    }
    repaint();
}

void StageView::mostraYoutube (bool sim)
{
    // (v1.08) O separador YOUTUBE: a página por cima do RIG, do cabeçalho à barra de baixo. Voltar ao RIG não a para: a música continua.
    noYoutube = sim && ! concert && youtube::disponivel();
    juntarPedal.reset();
    if (noYoutube)
        naBiblioteca = nasFaixas = false;
    resized();
    if (noYoutube)
    {
        paginaYoutube.toFront (false);
        paginaYoutube.abre (layout.youtube);
        for (juce::Component* c : std::initializer_list<juce::Component*> { panel.get(), namPanel.get(), irPanel.get(), presetPanel.get(),
                                                                             midiPanel.get(), gravar.get(), janelaVolumes.get(), primeiraVez.get(), janelaAtualizar.get(),
                                                                             &tunerOverlay, &faixaMidi, &avisoPlaca })
            if (c != nullptr && c->isVisible())
                c->toFront (false);
    }
    acompanhaTrack();
    repaint();
}

void StageView::mostraFaixas (bool sim)
{
    // (v1.14) O separador BACKING TRACKS: a página por cima do RIG, como a do YouTube. Voltar ao RIG não para a música.
    nasFaixas = sim && ! concert;
    juntarPedal.reset();
    if (nasFaixas)
        naBiblioteca = noYoutube = false;
    resized();
    if (nasFaixas)
    {
        paginaFaixas.toFront (false);
        for (juce::Component* c : std::initializer_list<juce::Component*> { panel.get(), namPanel.get(), irPanel.get(), presetPanel.get(),
                                                                             midiPanel.get(), gravar.get(), janelaVolumes.get(), primeiraVez.get(), janelaAtualizar.get(),
                                                                             &tunerOverlay, &faixaMidi, &avisoPlaca })
            if (c != nullptr && c->isVisible())
                c->toFront (false);
    }
    acompanhaTrack();
    repaint();
}

void StageView::trackVelocidade()
{
    if (fonteFicheiro)
    {
        // (v1.14) A faixa: 100, 75, 50 e volta.
        velVista = (juce::jlimit (0, 2, velVista) + 1) % 3;
        setParam ("track_vel", (float) velVista);
        proc.getLeitorFaixa().setVelocidade (velocidadesDaTrack[velVista]);
        acompanhaTrack();
        return;
    }
    const float v = paginaYoutube.getVelocidade();
    velVista = v > 100.5f ? 0 : v > 75.5f ? 1 : v > 50.5f ? 2 : 0;
    setParam ("track_vel", (float) velVista);
    paginaYoutube.setVelocidade (velocidadesDaTrack[velVista]);
    acompanhaTrack();
}

void StageView::trackPlay()
{
    if (fonteFicheiro || ! youtube::disponivel())
    {
        // (v1.14) A faixa: sem nenhuma carregada, abre o separador.
        auto& leitor = proc.getLeitorFaixa();
        if (! leitor.estado().ha)
        {
            mostraFaixas (true);
            return;
        }
        fonteFicheiro = true;
        trackPedida = ! leitor.estado().toca;
        setParam ("track_toca", trackPedida ? 1.0f : 0.0f);
        leitor.toca (trackPedida);
        if (trackPedida && paginaYoutube.getEstado().toca)
            paginaYoutube.setToca (false);
        acompanhaTrack();
        return;
    }
    if (! paginaYoutube.getEstado().ha)
    {
        mostraYoutube (true);
        return;
    }
    trackPedida = ! paginaYoutube.getEstado().toca;
    setParam ("track_toca", trackPedida ? 1.0f : 0.0f);
    paginaYoutube.setToca (trackPedida);
}

void StageView::acompanhaTrack()
{
    if (fonteFicheiro || ! youtube::disponivel())
    {
        // (v1.14) A faixa: os parâmetros (o MIDI, a DAW), o leitor e o misturador de acordo uns com os outros.
        auto& leitor = proc.getLeitorFaixa();
        auto e = leitor.estado();
        if (e.ha)
        {
            if (trackPedida && ! e.toca)
            {
                // Chegou ao fim (parou sozinha): o parâmetro vai atrás.
                trackPedida = false;
                setParam ("track_toca", 0.0f);
            }
            else if (const bool pede = proc.params.getRawParameterValue ("track_toca")->load() > 0.5f; pede != trackPedida)
            {
                trackPedida = pede;
                leitor.toca (pede);
            }
            if (const bool rp = proc.params.getRawParameterValue ("track_repete")->load() > 0.5f; rp != repeteVisto)
            {
                repeteVisto = rp;
                leitor.repete();
            }
            if (const int v = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("track_vel")->load()); v != velVista)
            {
                velVista = v;
                leitor.setVelocidade (velocidadesDaTrack[v]);
            }
            e = leitor.estado();
        }
        faixaTrack->locked = concert;
        faixaTrack->set (e.ha, e.toca, e.titulo);
        faixaTrack->setTempo (e.repete, e.a, e.b, e.pos, e.dura, e.velocidade);
        faixaTrack->refresh();
        if (youtube::disponivel())
            paginaYoutube.setTapada (isPanelOpen() || midiPanel != nullptr || tunerOverlay.isVisible() || faixaMidi.isVisible() || avisoPlaca.isVisible()
                                     || (primeiraVez != nullptr && primeiraVez->isVisible()) || (janelaAtualizar != nullptr && janelaAtualizar->isVisible()) || janelaBeta != nullptr);
        return;
    }
    // O MIDI (ou a DAW) mexeu no play ou no volume: a página vai atrás.
    if (const bool pede = proc.params.getRawParameterValue ("track_toca")->load() > 0.5f; pede != trackPedida)
    {
        trackPedida = pede;
        if (paginaYoutube.getEstado().ha)
            paginaYoutube.setToca (pede);
    }
    paginaYoutube.setVolume (proc.params.getRawParameterValue ("track_vol")->load());
    if (const bool r = proc.params.getRawParameterValue ("track_repete")->load() > 0.5f; r != repeteVisto)
    {
        repeteVisto = r;
        paginaYoutube.repete();
    }
    if (const int v = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("track_vel")->load()); v != velVista)
    {
        velVista = v;
        paginaYoutube.setVelocidade (velocidadesDaTrack[v]);
    }
    // O navegador é uma janela do Windows: ficava à frente das do Tonedraw.
    paginaYoutube.setTapada (isPanelOpen() || midiPanel != nullptr || tunerOverlay.isVisible() || faixaMidi.isVisible() || avisoPlaca.isVisible()
                             || (primeiraVez != nullptr && primeiraVez->isVisible()) || (janelaAtualizar != nullptr && janelaAtualizar->isVisible()) || janelaBeta != nullptr);
    const auto& e = paginaYoutube.getEstado();
    faixaTrack->locked = concert;
    faixaTrack->set (e.ha, e.toca, e.titulo);
    faixaTrack->setTempo (e.repete, e.a, e.b, e.pos, e.dura, paginaYoutube.getVelocidade());
    faixaTrack->refresh();
}

void StageView::aplicaLayout (bool save)
{
    proc.setPoupanca (layout.poupanca);
    if (ladoRecolhido != layout.ladoRecolhido)
    {
        ladoRecolhido = layout.ladoRecolhido;
        resized();
    }
    estiloPotAmp = juce::jmax (0, disposicao::indiceDoEstiloPot (layout.potAmp));
    estiloPotPedais = juce::jmax (0, disposicao::indiceDoEstiloPot (layout.potPedais));
    combo->setLonge (ampAoLonge());
    cab.setLonge (ampAoLonge());
    // v0.90: no Live mode, o esquema «palco» (maquete D5) e os botões em anel com o número; à saída, os escolhidos.
    if (concert)
        estiloPotAmp = estiloPotPedais = estiloArco;
    const juce::String alvo = concert ? juce::String ("palco") : layout.ambiente;
    if (alvo != appliedAmbiente)
    {
        aplicaAmbiente (alvo);
        appliedAmbiente = alvo;
        menuLook.setColour (juce::PopupMenu::backgroundColourId, up);
        menuLook.setColour (juce::PopupMenu::textColourId, tx2);
        menuLook.setColour (juce::PopupMenu::headerTextColourId, legivel (mut, up));
        menuLook.setColour (juce::PopupMenu::highlightedBackgroundColourId, up.overlaidWith (tx2.withAlpha (0.13f)));
        menuLook.setColour (juce::PopupMenu::highlightedTextColourId, tx2);
        menuLook.acento = ac;
        menuLook.contorno = borda2;
        // As janelas do JUCE que o Palco não desenha (perguntas, guardar o preset): as cores do ambiente.
        auto& aspeto = getLookAndFeel();
        aspeto.setColour (juce::AlertWindow::backgroundColourId, sup);
        aspeto.setColour (juce::AlertWindow::textColourId, tx2);
        aspeto.setColour (juce::AlertWindow::outlineColourId, borda);
        aspeto.setColour (juce::TextEditor::backgroundColourId, fundo2);
        aspeto.setColour (juce::TextEditor::textColourId, tx2);
        aspeto.setColour (juce::TextEditor::outlineColourId, borda2);
        aspeto.setColour (juce::TextEditor::highlightColourId, ac.withAlpha (0.35f));
        aspeto.setColour (juce::CaretComponent::caretColourId, ac);
        aspeto.setColour (juce::TextButton::buttonColourId, sup);
        aspeto.setColour (juce::TextButton::textColourOffId, tx2);
        aspeto.setColour (juce::Label::textColourId, tx2);
        aspeto.setColour (juce::ComboBox::backgroundColourId, sup);
        aspeto.setColour (juce::ComboBox::textColourId, tx2);
        aspeto.setColour (juce::PopupMenu::backgroundColourId, sup);
        aspeto.setColour (juce::PopupMenu::textColourId, tx2);
        aspeto.setColour (juce::PopupMenu::highlightedBackgroundColourId, sup.overlaidWith (tx2.withAlpha (0.16f)));
        aspeto.setColour (juce::PopupMenu::highlightedTextColourId, tx2);
        aspeto.setColour (juce::ListBox::backgroundColourId, sup);
        lado.cores();
        // O logótipo é creme: no ambiente claro passa à cor do texto.
        logo = logotipo::cria();
        if (logo != nullptr && ambienteClaro())
        {
            logo->replaceColour (juce::Colour (0xffece8e0), tx2);
            logo->replaceColour (juce::Colour (0xff9aa1ab), mut);
        }
        logoImage = {};
    }
    resized();
    repaint();
    if (save)
        layout.grava (layoutFile);
}

void StageView::garanteAmbiente()
{
    if (colours::ambienteAtual != appliedAmbiente)
        aplicaAmbiente (appliedAmbiente);
    // (os estilos de potenciómetro também são globais: com duas janelas, cada uma põe os seus)
    estiloPotAmp = juce::jmax (0, disposicao::indiceDoEstiloPot (layout.potAmp));
    estiloPotPedais = juce::jmax (0, disposicao::indiceDoEstiloPot (layout.potPedais));
    if (concert)
        estiloPotAmp = estiloPotPedais = estiloArco;
}

void StageView::setEstiloPot (bool doAmp, const juce::String& id)
{
    // Só o desenho dos botões: uma preferência do ecrã (Palco.json), não do som.
    if (disposicao::indiceDoEstiloPot (id) < 0)
        return;
    (doAmp ? layout.potAmp : layout.potPedais) = id;
    aplicaLayout (true);
    for (auto* c : getChildren())
        c->repaint();
}

void StageView::setVistaAmp (const juce::String& id)
{
    // Só o desenho do amp e da coluna: uma preferência do ecrã (Palco.json), não do som.
    if (disposicao::indiceDaVistaAmp (id) < 0 || id == layout.vistaAmp)
        return;
    layout.vistaAmp = id;
    aplicaLayout (true);
}

void StageView::setLayoutFile (const juce::File& f)
{
    layoutFile = f;
    layout = disposicao::Disposicao::le (f);
    aplicaLayout (false);
    aplicaSimples();
}

void StageView::setAmbiente (const juce::String& id)
{
    // Só as cores: o som não sabe nada disto, e os painéis abertos ficam (repintam-se).
    if (! disposicao::ambienteExiste (id))
        return;
    layout.ambiente = id;
    aplicaLayout (true);
    for (auto* c : getChildren())
        c->repaint();
}

void StageView::setFundo (const juce::String& id)
{
    // Só o desenho: uma preferência do ecrã (Palco.json), não do som.
    if (! disposicao::fundoExiste (id) || id == layout.fundo)
        return;
    layout.fundo = id;
    aplicaLayout (true);
}

void StageView::setPoupanca (bool on)
{
    // Uma preferência do programa (Palco.json), não do preset: não mexe no estado do som.
    layout.poupanca = on;
    proc.setPoupanca (on);
    layout.grava (layoutFile);
    repaint();
}

void StageView::setSimples (bool universal)
{
    // O universal põe todos os pedais iguais: os que estavam ao contrário deixam de estar.
    layout.simples = universal;
    layout.simplesExcecoes.clear();
    layout.grava (layoutFile);
    aplicaSimples();
}

void StageView::setSimplesDoPedal (const juce::String& pedal, bool simples)
{
    layout.simplesExcecoes.removeString (pedal);
    if (simples != layout.simples)
        layout.simplesExcecoes.add (pedal);
    layout.grava (layoutFile);
    aplicaSimples();
}

void StageView::aplicaSimples()
{
    propriedades.setSimples (layout.simples, layout.simplesExcecoes);
    painelColuna.setSimples (simplesNoPedal ("COLUNA"));
    recordButton.setVisible (! layout.simples || proc.recorder.isRecording());
    resized();
    repaint();
}

void StageView::setDicas (bool on)
{
    // Uma preferência do programa (Palco.json): o editor pergunta por ela antes de mostrar cada dica.
    layout.dicas = on;
    layout.grava (layoutFile);
}

void StageView::setLanguage (lingua::Lingua l)
{
    // Os textos estão guardados em português e traduzem-se ao pintar: basta fechar o que estiver
    // aberto (os painéis nascem com a língua do momento) e voltar a arrumar e a pintar tudo.
    lingua::escolhe (l);
    closePanel();
    abrePropriedades (aberto);
    aplicaLayout (false);
    for (auto* c = getParentComponent(); c != nullptr; c = c->getParentComponent())
        c->repaint();
}

void StageView::setNomesEmPortugues (bool sim)
{
    // Como a língua: os painéis abertos fecham-se e o resto volta a pintar-se. Os nomes que o
    // anfitrião VST3 vê ficam como estavam até o programa voltar a abrir.
    lingua::escolheNomesEmPortugues (sim);
    closePanel();
    abrePropriedades (aberto);
    aplicaLayout (false);
    for (auto* c = getParentComponent(); c != nullptr; c = c->getParentComponent())
        c->repaint();
}

juce::Rectangle<int> StageView::getTileBounds (const juce::String& id) const
{
    if (id == "AMP")      return combo->getBounds();
    if (id == "COLUNA")   return cartaoColuna.getBounds();
    if (id == "TAP")      return tap.getBounds();
    if (id == "AFINADOR") return tunerTile.getBounds();
    if (id == "OUTPUT")   return output->getBounds();
    if (id == "LOOPER")   return rodapeLooper.getBounds();
    if (auto* p = getPill (id))
        return p->getBounds();
    return {};
}


void StageView::refresh (const tuner::Reading& tunerReading, const juce::String& learningId,
                         const juce::StringArray& learnedIds, const juce::String& recordText)
{
    garanteAmbiente();
    if (juntarPedal != nullptr)
        juntarPedal->refresh();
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

    // A calibração da entrada pergunta-se uma vez (v0.65): ao aparecer o 1.º modelo que diz com
    // que nível foi captado. Só com a janela à vista e fora do modo concerto.
    if (! perguntouCalibracao && ! concert && isShowing() && proc.calibrationQuestionPending())
        askCalibration();

    // O MIDI learn: a faixa diz o que está a aprender (ou que não há controlador ligado) e, no fim,
    // o que ficou aprendido (3 s).
    if (const auto a = juce::StringArray { "saida", "track_vol", "track_toca", "track_repete", "track_vel" }.contains (learningId) ? learningId : juce::String(); a != faixaTrack->aprende)
    {
        faixaTrack->aprende = a;
        faixaTrack->repaint();
    }
    if (learningId.isNotEmpty())
    {
        auto nome = BactoneProcessor::parameterName (learningId);
        if (nome.isEmpty())
            nome = learningId;
        if (entradasMidi != nullptr && entradasMidi() == 0)
            mostraFaixaMidi (lingua::T ("MIDI learn: não há nenhum controlador MIDI ligado. Liga-o por USB (tocar aqui cancela)."));
        else
            mostraFaixaMidi (lingua::T ("MIDI learn de «{nome}»: mexe num botão, fader ou pad do controlador (tocar aqui cancela).")
                                 .replace ("{nome}", nome));
        if (learningId != aprendendoAntes)
            midiAntes = proc.describeMidiFor (learningId).joinIntoString (", ");
        faixaMidiAte = 0;
    }
    else if (aprendendoAntes.isNotEmpty())
    {
        // Só se mudou (cancelar não diz «aprendido»).
        if (const auto midi = proc.describeMidiFor (aprendendoAntes); ! midi.isEmpty() && midi.joinIntoString (", ") != midiAntes)
        {
            auto nome = BactoneProcessor::parameterName (aprendendoAntes);
            mostraFaixaMidi (lingua::T ("Aprendido: {nome} com {midi}.").replace ("{nome}", nome.isEmpty() ? aprendendoAntes : nome)
                                                                        .replace ("{midi}", midi.joinIntoString (", ")));
            faixaMidiAte = juce::Time::getMillisecondCounter() + 3000;
        }
        else
            faixaMidi.setVisible (false);
    }
    else if (faixaMidi.isVisible() && (faixaMidiAte == 0 || juce::Time::getMillisecondCounter() > faixaMidiAte))
        faixaMidi.setVisible (false);
    aprendendoAntes = learningId;
    // A lista "Ligar a guitarra" (só no programa): abre-se sozinha quando faz falta.
    if (estadoDaPlaca != nullptr)
    {
        verificaNovidades();   // v0.93: uma vez, antes da lista
        verificaPrimeiraVez ((double) (juce::Time::getMillisecondCounter() - arranque) * 0.001);
    }

    // Um pedal ligado (pelo MIDI, um preset) que não estava na fila entra nela, se houver lugar
    // (senão a fila mostra-o na mesma, como exceção: nada soa escondido).
    for (const auto& id : BactoneProcessor::pedaisDasFilas())
        if (const char* on = BactoneProcessor::pedalOnParam (id); isOn (on) && ! proc.estaNaFila (id))
            if (const int fila = proc.filaDe (id); fila >= 0)
            {
                int quantos = 0;
                for (const auto& outro : proc.getNaFila (fila))
                    quantos += proc.estaNaFila (outro) ? 1 : 0;
                if (quantos < BactoneProcessor::lugaresDaFila (fila))
                    proc.setNaFila (id, true);
            }
    // As filas: um preset (ou a DAW, ou um pedal que se ligou) muda o que se vê.
    if (arrastoId.isEmpty() && (proc.getNaFila (0) != naFilaMostrada[0] || proc.getNaFila (1) != naFilaMostrada[1]))
        arrumaFilas();
    for (auto& [id, pill] : pills)
    {
        pill->set (isOn (BactoneProcessor::pedalOnParam (id)), id == aberto && ! colunaAberta);
        if (id == "PEDAL NAM")
        {
            // O nome lê-se quando o modelo muda, e de 2 em 2 s (pode ter-se mudado o nome dele na lista).
            const auto f = proc.getCapturaOdFile();
            const auto agora = juce::Time::getMillisecondCounter();
            if (f != modeloNamVisto || modeloNamNome.isEmpty() || agora - modeloNamEm > 2000)
            {
                modeloNamVisto = f;
                modeloNamEm = agora;
                modeloNamNome = f == juce::File() ? T ("Sem modelo") : biblioteca::nomeParaMostrar (proc.getNamBibliotecaPasta(), f);
            }
            pill->setModelo (modeloNamNome, f == juce::File());
        }
        if (id == "ARPEJO")
        {
            // (v1.16, pedido do utilizador: «o arpeggiator deve dizer o acorde que está a ler, tanto no painel como no pedal em si»)
            // O acorde que o arpejador leu, por baixo do nome do pedal, enquanto está ligado.
            const auto st = proc.getArpStatus();
            const bool ha = proc.params.getRawParameterValue ("arp_on")->load() > 0.5f && st.chord.isValid();
            pill->setModelo (ha ? st.chord.getName() : juce::String(), false);
        }
        {
            // (v0.67) Os dois primeiros botões da cara do pedal, no mini pedal.
            float v[2] { -1.0f, -1.0f };
            int n = 0;
            for (const auto& pid : PedalDesenhado::paramsNaCara (id))
                if (auto* par = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (pid)))
                    if (n < 2 && dynamic_cast<juce::AudioParameterBool*> (par) == nullptr && dynamic_cast<juce::AudioParameterChoice*> (par) == nullptr)
                        v[n++] = par->getValue();
            pill->setBotoes (v[0], v[1]);
        }
        const bool learningNow = pill->learnId == learningId, learnedNow = learnedIds.contains (pill->learnId);
        if (learningNow != pill->learning || learnedNow != pill->learned || learningNow)
        {
            pill->learning = learningNow;
            pill->learned = learnedNow;
            pill->repaint();
        }
    }
    {
        const auto estado = proc.looper.getState();
        using LoopState = loop::Looper::State;
        // A luz do Looper acende a gravar, a tocar ou a sobrepor.
        const bool aceso = estado == LoopState::recording || estado == LoopState::playing || estado == LoopState::overdubbing;
        looperPill->set (aceso, aberto == "LOOPER");
        std::array<float, 24> picos {};
        proc.looper.picos (picos.data(), (int) picos.size());
        rodapeLooper.locked = concert;
        rodapeLooper.set ((int) estado, (float) proc.looper.getPositionSeconds(), (float) proc.looper.getLengthSeconds(), picos, aberto == "LOOPER");
        // A luz da Coluna: a cabine ligada e uma IR no canal que toca.
        const int canalAgora = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
        colunaPill->set (colunaLigada (canalAgora) && proc.getImpulseResponseFile (canalAgora) != juce::File(), colunaAberta);
    }
    atualizaAvisos();
    if (const bool apagado = ! isOn ("gate_on"); apagado != combo->gateKnob->apagado)
    {
        combo->gateKnob->apagado = apagado;
        combo->gateKnob->repaint();
    }
    for (auto* k : { combo->knobs[0].get(), combo->knobs[1].get(), combo->knobs[2].get(), combo->knobs[3].get(),
                     combo->knobs[4].get(), combo->gateKnob.get() })
    {
        k->refresh();
        const bool learningNow = k->getParamId() == learningId, learnedNow = learnedIds.contains (k->getParamId());
        if (learningNow != k->learning || learnedNow != k->learned || learningNow)
        {
            k->learning = learningNow;
            k->learned = learnedNow;
            k->repaint();
        }
    }
    for (auto* t : std::initializer_list<Tile*> { combo.get(), &cab, &tap, &tunerTile, output.get() })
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

    // Tap: o andamento do arpejador (ou do metrónomo, se estiver ligado), a piscar ao tempo.
    const auto arpStatus = proc.getArpStatus();
    float bpm = arpStatus.bpm > 0.0f ? arpStatus.bpm : proc.getTapFixo();
    if (bpm <= 0.0f && isOn ("met_on"))
        bpm = value ("met_bpm");
    bool beat = false;
    if (bpm > 0.0f)
        beat = std::fmod (juce::Time::getMillisecondCounterHiRes(), 60000.0 / bpm) < 110.0;
    // (v1.10) Sem Tap, o número é o do metrónomo ou da DAW: é o que os efeitos seguem (só não pisca).
    tap.set (bpm > 0.0f ? bpm : proc.getTempoAgora(), beat);
    tunerTile.set (isOn ("tuner_on"), tunerReading);

    // O ecrã inteiro do afinador (menos quando há um painel aberto, por exemplo o do afinador).
    const bool showTuner = tunerAberto && ! isPanelOpen();
    if (showTuner != tunerOverlay.isVisible())
    {
        tunerOverlay.setVisible (showTuner);
        if (showTuner)
            tunerOverlay.toFront (false);
    }
    tunerOverlay.setFps (layout.poupanca ? 30 : 60);
    if (showTuner)
        tunerOverlay.set (tunerReading, (int) proc.params.getRawParameterValue ("tuner_tuning")->load(), lingua::em (lingua::dosNomes(), choiceName ("tuner_ref")),
                          (bool) proc.params.state.getProperty ("afinadorEstrobo", false), isOn ("tuner_on"));
    output->set (value ("saida"));
    acompanhaTrack();
    medidorSaida.set (juce::Decibels::gainToDecibels (proc.takeOutputPeak(), -100.0f), false);
    output->setMeter (juce::Decibels::gainToDecibels (proc.takeOutputPeakL(), -100.0f), juce::Decibels::gainToDecibels (proc.takeOutputPeakR(), -100.0f),
                      proc.takeLimiterHits() > 0);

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
        atualizaBotaoDaVersao();
        const auto c = proc.getCarga();
        const auto ponto = juce::String::fromUTF8 (" · ");
        juce::String t;
        if (c.taxa > 0.0 && c.bloco > 0)
        {
            const int pico = juce::roundToInt (juce::jmax (c.media, c.pico) * 100.0f);
            if (false)   // (o medidor do CPU já o mostra)
            {
                t << "CPU " << pico << " %" << ponto;
                if (layout.poupanca)
                    t << T ("poupança") << ponto;
            }
            notaCarga (juce::jmax (c.media, c.pico));
            t << juce::String (c.taxa / 1000.0, c.taxa == std::floor (c.taxa / 1000.0) * 1000.0 ? 0 : 1) << " kHz";
            // v0.79: os modelos são quase todos de 48 kHz; a 44,1 (ou 88,2) kHz reamostra-se com um
            // filtro bom, mas a 48 kHz poupa-se CPU e latência (e o modelo ouve tudo até aos 24 kHz).
            {
                bool a48 = false;
                for (int a = 0; a < 3; ++a)
                    a48 = a48 || proc.getNamResampleRate (a) == 48000.0;
                if (a48 && std::fmod (c.taxa, 48000.0) != 0.0)
                    t << " (" << T ("48 kHz é melhor") << ")";
            }
            t << ponto << c.bloco;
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
                repaint (statusArea);
            }
        }
    }

    // (v1.15) Os beta testers: com um código ligado, conta o tempo aberto e o tempo com guitarra à entrada.
    if (contaBeta != nullptr)
    {
        const double agora = juce::Time::getMillisecondCounterHiRes();
        contaBeta->passo ((agora - relogioBeta) * 0.001, inputDb > beta::Conta::sinalMinimoDb);
        relogioBeta = agora;
    }

    // Medidor de entrada: cai devagar e sobe logo, como o de saída; o aviso fica ~1,5 s.
    {
        const float db = juce::jmax (juce::Decibels::gainToDecibels (proc.takeInputPeak(), -100.0f), inputDb - 1.2f);
        const int clipFrames = proc.takeInputClips() > 0 ? 30 : juce::jmax (0, inputClipFrames - 1);
        // Só o medidor da entrada, e só quando a barra muda de meio píxel (era a barra de baixo toda a cada 0,05 dB).
        const int px = juce::roundToInt ((float) inputArea.getWidth() * 2.0f * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f));
        const bool alertaMuda = (clipFrames > 0) != (inputClipFrames > 0) || (db > -3.0f) != (inputDb > -3.0f) || (db > -12.0f) != (inputDb > -12.0f);
        if (px != inputPx || alertaMuda)
            repaint (inputArea);
        inputPx = px;
        inputDb = db;
        inputClipFrames = clipFrames;
        medidorEntrada.set (db, clipFrames > 0);
    }
    if (const auto ruido = proc.takeLearnedNoise())
    {
        // Acabou de medir o ruído: o limiar fica acima do pico dele, o gate liga-se e, se há
        // zumbido da corrente, liga-se o filtro certo (sem zumbido, o filtro fica como estava).
        gateLearnedDb = ruido->ruidoDb;
        gateLearnedHum = ruido->zumbidoHz;
        setParam ("gate_thresh", juce::jlimit (-80.0f, BactoneProcessor::gateLimiarMax, fx::NoiseGate::suggestedThreshold (ruido->ruidoDb,
                      proc.params.getRawParameterValue ("gate_range")->load(), proc.params.getRawParameterValue ("gate_ratio")->load())));
        setParam ("gate_on", 1.0f);
        if (ruido->zumbidoHz != 0)
            setParam ("hum", ruido->zumbidoHz == 50 ? 1.0f : 2.0f);
    }

    // O painel de propriedades (a coluna: o que se sabe das IR).
    propriedades.locked = concert;
    propriedades.refresh (learningId, learnedIds);
    pedalDesenhado.locked = concert;
    if (pedalDesenhado.isVisible())
        pedalDesenhado.refresh();
    if (panel != nullptr)
        panel->refresh (learningId, learnedIds);
    if (namPanel != nullptr)
        namPanel->refresh();
    if (irPanel != nullptr)
        irPanel->refresh();
    if (presetPanel != nullptr)
        presetPanel->refresh();

    recordButton.setButtonText (proc.recorder.isRecording() ? juce::String::fromUTF8 ("Parar gravação") : juce::String ("Gravar DI"));
    if (comboButton.destaque != proc.comboAtivo())
    {
        comboButton.destaque = proc.comboAtivo();
        comboButton.repaint();
    }
    atualizaMarcaDoPatch();
    const auto somAtual = proc.getSomAtual();   // (v1.07) o patch ou o preset, o último que se chamou
    juce::String status;
    if (recordText.isNotEmpty())
        status << (status.isEmpty() ? "" : "   ") << recordText;
    if (concert)
        status = T ("LIVE MODE")   // o nome que o botão tem nas duas línguas (pedido do Filipe)
                  + (status.isEmpty() ? juce::String() : "   " + status);
    // O nome do patch (com «•» se o som mudou) também se refaz aqui.
    const auto nome = (somAtual.isEmpty() ? T ("sem preset") : somAtual) + (proc.isPresetModified() ? juce::String::fromUTF8 (" •") : juce::String());
    // Só a zona que mudou (era o ecrã todo: a gravar a DI, uma vez por segundo, pelo relógio).
    if (status != statusText)
    {
        statusText = status;
        repaint (statsArea);
    }
    if (nome != patchTexto)
    {
        patchTexto = nome;
        repaint (patchNome);
    }
}


void StageView::resized()
{
    for (juce::Component* c : std::initializer_list<juce::Component*> { panel.get(), &tunerOverlay, janelaAtualizar.get(), janelaBeta.get(), primeiraVez.get(),
                                                                         namPanel.get(), presetPanel.get(), midiPanel.get(), gravar.get(), janelaVolumes.get(),
                                                                         irPanel.get() })
        if (c != nullptr)
            c->setBounds (getLocalBounds());

    // As medidas da especificação (1600 x 940), na proporção da janela; o cabeçalho e a barra de
    // baixo encolhem pouco (até 80 %), as pílulas nunca abaixo dos 56 px.
    const float W = (float) getWidth(), H = (float) getHeight();
    const float kx = juce::jlimit (0.6f, 1.0f, W / 1600.0f);
    const float ky = juce::jlimit (0.6f, 1.15f, H / 940.0f);
    const float kc = juce::jlimit (0.8f, 1.0f, H / 940.0f);
    const int topo = juce::roundToInt (14.0f * ky);
    // (21/12/2026) Os medidores ao alto, encostados às bordas, de cima a baixo; o resto fica entre eles.
    // (v1.06, pedido do utilizador: «alarga um pouco os meters laterais e dá padding interior»)
    const int wMedidor = juce::jlimit (44, 60, juce::roundToInt (58.0f * juce::jmin (kc, juce::jmax (0.78f, kx))));
    const int mMedidor = juce::roundToInt (8.0f * kx);
    medidorEntrada.setBounds (mMedidor, topo, wMedidor, getHeight() - 2 * topo);
    medidorSaida.setBounds (getWidth() - mMedidor - wMedidor, topo, wMedidor, getHeight() - 2 * topo);
    const int m = mMedidor + wMedidor + juce::roundToInt (12.0f * kx);
    header = { m, topo, getWidth() - 2 * m, juce::roundToInt (64.0f * kc) };

    // O cabeçalho, da direita para a esquerda: Output, Tap e Afinador (v0.80: o Layout passou para as Opções).
    {
        const int gap = juce::roundToInt (14.0f * kx);
        const int hBotao = juce::roundToInt (34.0f * kc);
        auto r = header;
        output->setBounds (r.removeFromRight (juce::roundToInt (214.0f * juce::jmax (0.72f, kx))));
        r.removeFromRight (gap);
        tap.setBounds (r.removeFromRight (juce::roundToInt (150.0f * juce::jmax (0.68f, kx))));
        r.removeFromRight (gap);
        // À esquerda: o logótipo e a versão; o afinador fica com o resto (v0.67: o patch saiu do
        // cabeçalho, o nome está no visor do amp e o Gravar no fundo do painel do lado).
        // (v1.16) O logótipo novo é só o nome (sem a linha «GUITAR MODELER»): mais baixo, com a mesma largura de antes.
        const int hLogo = juce::roundToInt (26.0f * kc);
        logoArea = { r.getX(), r.getY() + juce::roundToInt (8.0f * kc), juce::roundToInt ((float) hLogo * logotipo::area.getWidth() / logotipo::area.getHeight()), hLogo };
        r.setLeft (logoArea.getRight() + juce::roundToInt (22.0f * kx));
        // Os separadores RIG e BIBLIOTECA (não no Live mode, que só tem o RIG).
        abasArea = {};
        // (v1.12: sem a BIBLIOTECA ficam o RIG e o YOUTUBE; sem nenhum dos dois, o RIG sozinho não precisa de separador)
        // (v1.14) Mais o BACKING TRACKS, que há sempre: cada separador com a largura do seu nome.
        const bool comBiblioteca = bibliotecaDisponivel, comYoutube = youtube::disponivel();
        abaRig.setVisible (! concert);
        abaBiblioteca.setVisible (! concert && comBiblioteca);
        abaYoutube.setVisible (! concert && comYoutube);
        abaFaixas.setVisible (! concert);
        if (! concert)
        {
            std::vector<std::pair<PilulaTexto*, float>> abas { { &abaRig, 5.0f } };
            if (comBiblioteca) abas.push_back ({ &abaBiblioteca, 9.0f });
            if (comYoutube)    abas.push_back ({ &abaYoutube, 9.0f });
            abas.push_back ({ &abaFaixas, 14.5f });
            float soma = 0.0f;
            for (const auto& a : abas)
                soma += a.second;
            abasArea = r.removeFromLeft (juce::jlimit (juce::roundToInt (soma * 9.5f), juce::roundToInt (soma * 16.0f), juce::roundToInt (soma * 13.6f * kx)));
            auto dentro = abasArea.reduced (5);
            const int total = dentro.getWidth();
            for (size_t i = 0; i < abas.size(); ++i)
                abas[i].first->setBounds (i + 1 == abas.size() ? dentro : dentro.removeFromLeft (juce::roundToInt ((float) total * abas[i].second / soma)));
            r.removeFromLeft (gap);
        }
        patchNome = {};
        if (concert)
        {
            // v0.80: no Live mode (sem o painel do lado) o nome do patch vem para o cabeçalho; tocar-lhe
            // abre a lista grande dos patches.
            patchNome = r.removeFromLeft (r.getWidth() * 2 / 5).withSizeKeepingCentre (r.getWidth() * 2 / 5 - 4, juce::roundToInt (52.0f * kc));
            r.removeFromLeft (gap);
        }
        tunerTile.setBounds (r);
    }

    // O painel do lado (v0.67): de baixo do cabeçalho até ao fundo; recolhido, uma tira com «›».
    const int yCartoes = header.getBottom() + juce::roundToInt (14.0f * ky);
    const int hBarra = juce::roundToInt (40.0f * kc);
    const int yBarra = getHeight() - juce::roundToInt (14.0f * ky) - hBarra;
    // (21/12/2026, pedido do utilizador) O painel do lado já não fica à esquerda do RIG: é a página do
    // separador BIBLIOTECA, por cima do RIG, do cabeçalho à barra de baixo (que fica à vista).
    if (concert)
        naBiblioteca = noYoutube = nasFaixas = false;
    abaRig.escolhida = ! naBiblioteca && ! noYoutube && ! nasFaixas;
    abaBiblioteca.escolhida = naBiblioteca;
    abaYoutube.escolhida = noYoutube;
    abaFaixas.escolhida = nasFaixas;
    lado.recolhido = false;
    lado.locked = concert;
    lado.setBounds (m, yCartoes, getWidth() - 2 * m, yBarra - juce::roundToInt (10.0f * ky) - yCartoes);
    lado.setVisible (naBiblioteca);
    paginaYoutube.setBounds (lado.getBounds());
    paginaYoutube.setVisible (noYoutube);
    paginaFaixas.setBounds (lado.getBounds());
    paginaFaixas.setVisible (nasFaixas);
    gravarButton.setVisible (naBiblioteca && ! lado.areaDoFundo().isEmpty());
    if (gravarButton.isVisible())
        gravarButton.setBounds (lado.areaDoFundo());
    const int mx = m;   // onde começa o resto

    // (v0.67, ecrã R1) De cima para baixo, à direita do painel do lado: o amp numa faixa, as duas
    // filas (até 150 px) e a gaveta do pedal aberto (o que sobra); a barra no fundo.
    const int largura = getWidth() - m - mx;
    const int hAmp = juce::jmax (130, juce::roundToInt (160.0f * ky));   // (v0.71: mais baixo)
    const int gapFilas = juce::roundToInt (14.0f * ky);
    const int yFila1 = yCartoes + hAmp + juce::roundToInt (12.0f * ky);
    const int fimGaveta = yBarra - juce::roundToInt (16.0f * ky);
    // (v0.73) Por baixo da gaveta, a fila «My patches».
    const int hPatches = juce::jmax (64, juce::roundToInt (116.0f * ky)), gapPatches = juce::roundToInt (12.0f * ky);
    const int hFila = juce::jlimit (56, juce::roundToInt (124.0f * ky),   // (v0.71: pedais mais baixos)
                                    (fimGaveta - yFila1 - gapFilas - juce::roundToInt (22.0f * ky) - 150 - hPatches - gapPatches) / 2);
    const int yFila2 = yFila1 + hFila + gapFilas;
    const int yPainel = yFila2 + hFila + juce::roundToInt (22.0f * ky);
    const int hPainel = juce::jmax (120, fimGaveta - yPainel - hPatches - gapPatches);
    cabo.setVisible (false);
    {
        // (22/12/2026) A coluna à direita do amp, à mesma altura.
        const int gapColuna = juce::roundToInt (14.0f * kx), wColuna = CartaoColuna::larguraPara (hAmp, kx);
        combo->setBounds (mx, yCartoes, largura - gapColuna - wColuna, hAmp);
        cartaoColuna.setBounds (mx + largura - wColuna, yCartoes, wColuna, hAmp);
    }
    cab.setBounds (combo->getBounds().withWidth (juce::jmax (1, largura * 300 / 1552)).withX (combo->getRight()));
    cab.setVisible (false);
    // O pedal desenhado à esquerda saiu (v0.67: os botões estão na gaveta); o painel da coluna fica
    // à esquerda das filas, como antes.
    // (v0.72) A coluna abre-se na gaveta (como os pedais), não à esquerda das filas.
    emL = false;
    int xDireita = mx;
    if (emL)
    {
        const int mBaixo = juce::roundToInt (20.0f * ky);
        const int hPedal = juce::roundToInt ((float) (yBarra + hBarra - mBaixo - yFila1) * 0.9f);
        const int wPedal = juce::jmin (juce::roundToInt ((float) hPedal * PedalDesenhado::largura / PedalDesenhado::altura),
                                       juce::roundToInt (W * 0.2f));
        const int hArte = juce::roundToInt ((float) wPedal * PedalDesenhado::altura / PedalDesenhado::largura);
        painelColuna.setBounds (mx, yFila1, wPedal, juce::jmin (hPedal, hArte));
        xDireita = mx + wPedal + juce::roundToInt (14.0f * kx);
    }
    pedalDesenhado.setVisible (false);
    const int larguraDireita = mx + largura - xDireita;
    if (emL)
    {
        const int hFaixa = juce::jmax (44, juce::roundToInt (56.0f * ky));
        const int yFaixa = yPainel + hPainel - hFaixa;
        const int gapFaixa = juce::roundToInt (16.0f * ky);
        const int hFilaL = (yFaixa - gapFaixa - gapFilas - yFila1) / 2;
        filas[0] = { xDireita, yFila1, larguraDireita, hFilaL };
        filas[1] = { xDireita, yFila1 + hFilaL + gapFilas, larguraDireita, hFilaL };
        propriedades.setBounds (xDireita, yFaixa, larguraDireita, hFaixa);
        faixaColuna.setBounds (propriedades.getBounds());
    }
    else
    {
        // (v1.19, escolha do utilizador) O terço da direita das filas é do outboard: duas unidades, uma à altura de cada fila.
        const bool comOutboard = ! BactoneProcessor::filasDeAntes;
        const int gapOutboard = comOutboard ? juce::roundToInt (14.0f * kx) : 0, wOutboard = comOutboard ? juce::roundToInt ((float) larguraDireita * 0.3f) : 0;
        filas[0] = { xDireita, yFila1, larguraDireita - wOutboard - gapOutboard, hFila };
        filas[1] = { xDireita, yFila2, larguraDireita - wOutboard - gapOutboard, hFila };
        for (int u = 0; u < BactoneProcessor::numOutboards; ++u)
        {
            outboard[(size_t) u]->setVisible (comOutboard);
            outboard[(size_t) u]->setBounds (xDireita + larguraDireita - wOutboard, u == 0 ? yFila1 : yFila2, wOutboard, hFila);
        }
        propriedades.setBounds (xDireita, yPainel, larguraDireita, hPainel);
        filaPatches.setBounds (xDireita, yPainel + hPainel + gapPatches, larguraDireita, hPatches);
        faixaColuna.setBounds (propriedades.getBounds());
    }
    if (juntarPedal != nullptr)   // (v1.11) por cima das filas, da gaveta e dos patches; o amp continua à vista
    {
        const int cima = filas[0].getY() - juce::roundToInt (6.0f * ky);
        juntarPedal->setBounds (xDireita, cima, larguraDireita, juce::jmax (propriedades.getBottom(), filaPatches.getBottom()) - cima);
    }
    painelColuna.setBounds (propriedades.getBounds());
    propriedades.setVisible (! colunaAberta);
    painelColuna.setVisible (colunaAberta);
    faixaColuna.setVisible (false);   // (v0.72: o «Copiar para» fica no painel da coluna: «A mesma coluna»)

    // A barra de baixo: os botões à direita; à esquerda os medidores (entrada e CPU) e o estado.
    {
        auto bar = juce::Rectangle<int> (mx, yBarra, largura, hBarra);
        const int hBotao = juce::roundToInt (34.0f * kc);
        for (auto* b : { &opcoesButton, &recordButton, &concertButton, &updateButton })
        {
            if (! b->isVisible())
                continue;
            const bool curto = (b == &updateButton && b->getButtonText().length() <= 2);
            const int w = curto ? hBotao + 6 : juce::jmax (84, b->larguraPara());
            b->setBounds (bar.removeFromRight (w).withSizeKeepingCentre (w, hBotao));
            bar.removeFromRight (juce::roundToInt (8.0f * kx));
        }
        // (v0.85) O COMBO, logo à esquerda do Live mode.
        if (comboButton.isVisible())
        {
            const int w = juce::jmax (84, comboButton.larguraPara());
            comboButton.setBounds (bar.removeFromRight (w).withSizeKeepingCentre (w, hBotao));
            bar.removeFromRight (juce::roundToInt (8.0f * kx));
        }
        // (v0.83, a L3.4) O Looper: um botão largo à esquerda dos outros.
        {
            const int w = juce::jlimit (180, 320, juce::roundToInt (316.0f * kx));
            rodapeLooper.setBounds (bar.removeFromRight (w).withSizeKeepingCentre (w, juce::roundToInt (42.0f * kc)));
            bar.removeFromRight (juce::roundToInt (12.0f * kx));
        }
        // (v1.08) O misturador da track, à esquerda do Looper; sem lugar para ele (uma janela estreita com muitos botões), não aparece.
        const int wTrack = juce::jmin (juce::roundToInt (660.0f * kx), bar.getWidth() - 96);
        const bool comTrack = wTrack >= 250;   // (v1.14) há sempre: as backing tracks não precisam do YouTube
        faixaTrack->setVisible (comTrack);
        if (comTrack)
        {
            faixaTrack->setBounds (bar.removeFromRight (wTrack).withSizeKeepingCentre (wTrack, juce::roundToInt (42.0f * kc)));
            bar.removeFromRight (juce::roundToInt (12.0f * kx));
        }
        statusArea = comTrack ? bar : bar.withTrimmedRight (16);
        // (21/12/2026) A entrada passou para o medidor ao alto da esquerda; fica o DSP.
        inputArea = statusArea.withWidth (0);
        cpuArea = statusArea.withWidth (juce::jmin (210, statusArea.getWidth()));
        statsArea = statusArea.withLeft (cpuArea.getRight() + 16);
        if (comTrack)
        {
            // Com o misturador, o DSP em cima e o estado (a taxa, a gravação) por baixo dele.
            const auto duas = statusArea.withSizeKeepingCentre (statusArea.getWidth(), juce::roundToInt (32.0f * kc));
            cpuArea = duas.withHeight (duas.getHeight() / 2).withWidth (juce::jmin (210, duas.getWidth()));
            statsArea = duas.withTrimmedTop (duas.getHeight() / 2);
        }
    }
    arrumaFilas();
    {
        const int w = juce::jmin (760, getWidth() - 40), h = juce::roundToInt (40.0f * kc);
        faixaMidi.setBounds ((getWidth() - w) / 2, getHeight() - juce::roundToInt (130.0f * kc), w, h);
    }
    {
        // O aviso da placa: por cima das filas dos pedais (sem som, o resto pode esperar).
        const int w = juce::jmin (juce::roundToInt (900.0f * kx) + 100, getWidth() - 2 * m), h = juce::jmax (64, juce::roundToInt (84.0f * kc));
        avisoPlaca.setBounds ((getWidth() - w) / 2, filas[0].getY() + (filas[1].getBottom() - filas[0].getY() - h) / 2, w, h);
    }
}

void StageView::mostraPlaca (int estado, const juce::String& nome)
{
    avisoPlaca.setVisible (estado != 0);
    if (estado == 0)
        return;
    avisoPlaca.set (estado == 2, nome);
    avisoPlaca.toFront (false);
}

void StageView::mostraFaixaMidi (const juce::String& texto)
{
    if (faixaMidi.getButtonText() != texto)
        faixaMidi.setButtonText (texto);
    if (! faixaMidi.isVisible())
        faixaMidi.setVisible (true);
    faixaMidi.toFront (false);
}

void StageView::arrumaFilas()
{
    // As pílulas de cada fila, pela ordem do som; o «+» se a fila tem menos de 5; e, no loop, o
    // «FIM DA CADEIA» e o LOOPER encostados à direita. Todas da mesma largura (as colunas das duas
    // filas alinham-se), maiores que na especificação de 9 por fila.
    for (int c = 0; c < 2; ++c)
        naFilaMostrada[(size_t) c] = proc.getNaFila (c);
    for (auto& [id, pill] : pills)
        pill->setVisible (false);
    if (filas[0].isEmpty())
        return;
    const float W = (float) getWidth();
    const float kx = juce::jlimit (0.7f, 1.0f, W / 1600.0f);
    const int hFila = filas[0].getHeight();
    const float kh = (float) hFila / 112.0f;
    const int gap = juce::roundToInt ((emL ? 6.0f : 10.0f) * kx);
    // (com o pedal desenhado à esquerda, a etiqueta e o LOOPER só com a largura do texto)
    const auto letraEtiqueta = lbl (11.0f * juce::jmax (0.85f, kh));
    // (na disposição em L as etiquetas ficam ao alto, a ler de baixo para cima)
    // (v0.67, o R1) Os nomes das filas sempre ao alto, à esquerda das filas.
    const int wEtiqueta = juce::roundToInt (letraEtiqueta.getHeight() + 6.0f);
    const float px = juce::jlimit (11.0f, 19.0f, 18.0f * juce::jmin (kh, kx));
    // (v0.83) O Looper saiu das filas (botão no rodapé). (22/12/2026) A coluna está em cima, ao lado do amp: as filas
    // têm a largura toda.
    looperPill->letraPx = colunaPill->letraPx = px;
    looperPill->setVisible (false);
    colunaPill->setVisible (false);
    const int x0 = filas[0].getX() + wEtiqueta + juce::roundToInt (8.0f * kx);
    std::array<int, 2> wMais;
    wMais.fill (juce::jmax (56, juce::roundToInt (72.0f * kx)));
    std::array<bool, 2> mais {};
    std::array<int, 2> lugares { BactoneProcessor::maxNaFila(), BactoneProcessor::maxNaFila() };   // (v1.06: cada fila com os seus)
    for (int c = 0; c < 2; ++c)
    {
        int escolhidos = 0;
        for (const auto& id : naFilaMostrada[(size_t) c])
            escolhidos += proc.estaNaFila (id) ? 1 : 0;
        bool haFora = false;   // há algum pedal à espera fora desta fila
        for (const auto& id : BactoneProcessor::pedaisDasFilas())
            haFora = haFora || (podeIrPara (id, c) && ! proc.estaNaFila (id) && ! naFilaMostrada[0].contains (id) && ! naFilaMostrada[1].contains (id));
        mais[(size_t) c] = escolhidos < BactoneProcessor::lugaresDaFila (c) && ! concert && haFora;
        // O «+» ocupa um lugar como os dos pedais.
        lugares[(size_t) c] = juce::jmax (lugares[(size_t) c], naFilaMostrada[(size_t) c].size() + (mais[(size_t) c] ? 1 : 0));
    }
    // (n lugares, mais o do «+», do princípio da fila até 'direita')
    auto larguraDasPilulas = [&] (int direita, int n, int wDoMais)
    {
        const int disponivel = direita - x0;
        return juce::jmax (44, (disponivel - wDoMais - gap * (n - (wDoMais > 0 ? 0 : 1))) / n);
    };
    auto fimDoLoop = [&] { return filas[0].getRight(); };
    float nomeMaior = 0.0f;   // o nome mais comprido das duas filas, com a letra mais pequena
    for (int c = 0; c < 2; ++c)
        for (const auto& id : naFilaMostrada[(size_t) c])
            nomeMaior = juce::jmax (nomeMaior, pills[id]->larguraNatural (10.0f) + 4.0f);
    fimDaCadeia = {};
    std::array<int, 2> wPilulas;
    for (int c = 0; c < 2; ++c)
        wPilulas[(size_t) c] = larguraDasPilulas (fimDoLoop(), lugares[(size_t) c], 0);
    if ((float) juce::jmin (wPilulas[0], wPilulas[1]) >= nomeMaior)
        wMais = wPilulas;
    else
    {
        // Ainda não cabem (seis pedais em frente, numa janela estreita): cada fila fica com a sua largura
        // (as colunas deixam de alinhar), com o «+» estreito; e uma fila cheia, sem o «+», não lhe guarda o lugar.
        for (int c = 0; c < 2; ++c)
            wPilulas[(size_t) c] = larguraDasPilulas (fimDoLoop(),
                                                      juce::jmax (BactoneProcessor::maxNaFila(), naFilaMostrada[(size_t) c].size()),
                                                      mais[(size_t) c] ? wMais[(size_t) c] : 0);
    }
    // A letra que caiba em todas (o nome mais comprido manda).
    float letraFila = px;
    for (int c = 0; c < 2; ++c)
        for (const auto& id : naFilaMostrada[(size_t) c])
            while (letraFila > 10.0f && pills[id]->larguraNatural (letraFila) > (float) wPilulas[(size_t) c] - 4.0f)
                letraFila -= 0.5f;
    letraDasPilulas = letraFila;
    for (int c = 0; c < 2; ++c)
    {
        etiquetaFila[(size_t) c] = filas[(size_t) c].withWidth (wEtiqueta);
        int x = x0;
        for (const auto& id : naFilaMostrada[(size_t) c])
        {
            auto& pill = *pills[id];
            pill.letraPx = letraFila;
            pill.setBounds (juce::Rectangle<int> (x, filas[(size_t) c].getY(), wPilulas[(size_t) c], hFila).expanded (4));
            pill.setVisible (true);
            x += wPilulas[(size_t) c] + gap;
        }
        auto& botao = *addButtons[(size_t) c];
        botao.letraPx = letraFila;
        botao.setBounds (juce::Rectangle<int> (x, filas[(size_t) c].getY(), wMais[(size_t) c], hFila).expanded (4));
        botao.setVisible (mais[(size_t) c]);
    }
    atualizaAvisos();
    repaint();
}

void StageView::paint (juce::Graphics& g)
{
    garanteAmbiente();
    g.fillAll (fundo);
    // (v0.83) O fundo: uma fotografia a cobrir a janela, sempre escurecida a 80 % (pedido do utilizador).
    if (layout.fundo != "liso")
    {
        if (fundoFotoId != layout.fundo)
        {
            fundoFotoId = layout.fundo;
            fundoPintado = {};
            fundoFoto = layout.fundo == "madeira" ? juce::ImageCache::getFromMemory (pedais::fundo_madeira_jpg, pedais::fundo_madeira_jpgSize)
                                                  : juce::ImageCache::getFromMemory (pedais::fundo_metal_jpg, pedais::fundo_metal_jpgSize);
        }
        if (fundoFoto.isValid() && getWidth() > 0 && getHeight() > 0)
        {
            // (v0.85) Aos píxeis reais do ecrã (com a escala do Windows a 150 % ou 200 % a imagem
            // feita ao tamanho lógico era esticada e ficava desfocada), e reduzida com a melhor qualidade.
            const float escala = juce::jlimit (1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
            const int wP = juce::roundToInt ((float) getWidth() * escala), hP = juce::roundToInt ((float) getHeight() * escala);
            if (fundoPintado.getWidth() != wP || fundoPintado.getHeight() != hP)
            {
                // Uma vez por tamanho: cortada ao meio para cobrir, e o preto por cima.
                fundoPintado = juce::Image (juce::Image::RGB, wP, hP, true);
                juce::Graphics gf (fundoPintado);
                gf.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                const float k = juce::jmax ((float) wP / (float) fundoFoto.getWidth(), (float) hP / (float) fundoFoto.getHeight());
                const float w = (float) fundoFoto.getWidth() * k, h = (float) fundoFoto.getHeight() * k;
                gf.drawImage (fundoFoto, juce::Rectangle<float> (((float) wP - w) / 2.0f, ((float) hP - h) / 2.0f, w, h));
                gf.fillAll (juce::Colours::black.withAlpha (0.8f));
            }
            g.drawImage (fundoPintado, getLocalBounds().toFloat());
        }
    }
    placaDoLogo = {};
    if (layout.fundo != "liso")
    {
        // A placa por trás do logótipo e da versão (sobre a fotografia o logótipo lia-se mal).
        placaDoLogo = logoArea.expanded (14, 8).withHeight (logoArea.getHeight() + 34).withY (logoArea.getY() - 8);
        g.setColour (sup);
        g.fillRoundedRectangle (placaDoLogo.toFloat(), 10.0f);
        g.setColour (borda);
        g.drawRoundedRectangle (placaDoLogo.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }
    g.setOpacity (1.0f);   // o drawImage do logótipo usa a opacidade da última cor
    // (v0.71) As molduras finas de metal à volta do afinador, do TAP, do painel da esquerda e da gaveta
    // (por fora de cada um; nos ambientes escuros).
    // (v0.88) No fundo liso do Grafite não há molduras: cada zona tem a sua caixa.
    if (! ambienteClaro() && layout.fundo != "liso")
        for (auto* c : { (juce::Component*) &tunerTile, (juce::Component*) &tap, (juce::Component*) &lado, (juce::Component*) &propriedades,
                         (juce::Component*) &filaPatches })
            if (c->isVisible() && ! c->getBounds().isEmpty())
            {
                const float grossa = c == &propriedades || c == &filaPatches ? 5.0f : 3.0f;
                desenhaMolduraMetal (g, c->getBounds().toFloat().expanded (grossa), grossa, 12.0f);
            }
    const float kc = juce::jlimit (0.8f, 1.0f, (float) getHeight() / 940.0f);
    if (logo != nullptr)
    {
        const auto escala = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int largura = juce::roundToInt ((float) logoArea.getWidth() * escala);
        const int altura = juce::roundToInt ((float) logoArea.getHeight() * escala);
        if (logoImage.getWidth() != largura || logoImage.getHeight() != altura)
            logoImage = logotipo::rasteriza (*logo, largura, altura);
        g.drawImage (logoImage, logoArea.toFloat());
    }
    else
    {
        g.setColour (tx2);
        g.setFont (letra (28.0f * kc, 800));
        g.drawText ("tonedraw", logoArea, juce::Justification::centredLeft);
    }
    // A versão, por baixo do logótipo.
    {
        g.setColour (mut);
        g.setFont (lbl (11.0f * kc));
        g.drawText (versaoDoPrograma(), logoArea.getX(), logoArea.getBottom() + 3, header.getWidth() / 3, juce::roundToInt (14.0f * kc),
                    juce::Justification::centredLeft, true);
    }
    // (21/12/2026) Os separadores RIG e BIBLIOTECA: um cartão como os do cabeçalho, o escolhido um tom acima.
    if (! abasArea.isEmpty())
    {
        desenhaCartao (g, abasArea.toFloat(), 8.0f);
        g.setFont (letra (juce::jlimit (13.0f, 17.0f, 16.0f * kc), 700));
        for (auto* aba : { &abaRig, &abaBiblioteca, &abaYoutube, &abaFaixas })
        {
            if (! aba->isVisible())
                continue;
            const auto c = aba->getBounds().toFloat();
            if (aba->escolhida)
            {
                g.setColour (up2);
                g.fillRoundedRectangle (c, 6.0f);
                g.setColour (borda2);
                g.drawRoundedRectangle (c.reduced (0.5f), 6.0f, 1.0f);
            }
            else if (aba->estaCarregada())
            {
                g.setColour (up);
                g.fillRoundedRectangle (c, 6.0f);
            }
            g.setColour (aba->escolhida ? tx2 : mut);
            // (v1.08) A track a tocar: um ponto verde, para se saber no RIG de onde vem a música.
            const bool ponto = (aba == &abaYoutube && paginaYoutube.getEstado().toca) || (aba == &abaFaixas && proc.getLeitorFaixa().estado().toca);
            const float d = 7.0f * kc;
            g.drawFittedText (aba->mostrado(), (ponto ? c.withTrimmedRight (d + 6.0f) : c).reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            if (ponto)
            {
                g.setColour (colours::on);
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ c.getRight() - d - 3.0f, c.getCentreY() }));
            }
        }
    }
    // O nome do patch: um botão (abre a lista), com «•» quando o som mudou.
    if (! patchNome.isEmpty())
    {
        const auto r = patchNome.toFloat().reduced (0.5f);
        g.setColour (sup);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (borda2);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
        auto dentro = r.reduced (12.0f, 0.0f);
        {
            // A seta para baixo: abre a lista.
            const auto seta = dentro.removeFromRight (12.0f);
            juce::Path p;
            const auto c = seta.getCentre();
            p.addTriangle (c.x - 4.5f, c.y - 2.5f, c.x + 4.5f, c.y - 2.5f, c.x, c.y + 3.0f);
            g.setColour (mut);
            g.fillPath (p);
        }
        const bool alterado = patchTexto.endsWith (juce::String::fromUTF8 (" •"));
        const auto nome = alterado ? patchTexto.dropLastCharacters (2) : patchTexto;
        g.setFont (letra ((concert ? 26.0f : 15.0f) * kc, 700));
        if (alterado)
        {
            g.setColour (ac);
            g.drawText (juce::String::fromUTF8 ("•"), dentro.removeFromRight (14.0f), juce::Justification::centred, false);
        }
        g.setColour (tx2);
        g.drawFittedText (nome, dentro.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

    // As etiquetas das filas e o fim da cadeia.
    const float kh = juce::jmax (0.85f, (float) filas[0].getHeight() / 112.0f);
    g.setFont (lbl (11.0f * kh));
    for (int c = 0; c < 2; ++c)
    {
        g.setColour (mut);   // (v0.88) as duas da mesma cor discreta, como na maquete
        const auto texto = T (c == 0 ? "EM FRENTE" : "NO LOOP");
        const auto r = etiquetaFila[(size_t) c].toFloat();
        {
            // Ao alto (v0.67: sempre): roda 90° à volta do centro da etiqueta.
            juce::Graphics::ScopedSaveState guarda (g);
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, r.getCentreX(), r.getCentreY()));
            g.drawFittedText (texto, juce::Rectangle<float> (r.getHeight(), r.getWidth()).withCentre (r.getCentre()).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }
    g.setColour (mut);
    if (fimDaCadeia.getWidth() > 0)
        g.drawText (T ("FIM DA CADEIA"), fimDaCadeia, juce::Justification::centredRight, false);

    // A barra de baixo: a entrada (de -60 a 0 dBFS; vermelha perto de 0, onde a placa pode saturar),
    // o DSP (a carga do áudio: o pior bloco do último meio segundo) e o estado.
    g.setFont (lbl (11.0f * kc));
    auto medidor = [&] (juce::Rectangle<int> area, const juce::String& texto, float frac, juce::Colour cor, bool alerta)
    {
        if (area.getWidth() < 60)
            return;
        auto a = area.toFloat();
        const float wTexto = juce::jmin (a.getWidth() * 0.55f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), texto) + 4.0f);
        g.setColour (alerta ? lead : mut);
        g.drawFittedText (texto, a.removeFromLeft (wTexto).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        a.removeFromLeft (8.0f);
        const auto barra = a.withSizeKeepingCentre (a.getWidth(), 5.0f);
        g.setColour (trk);
        g.fillRoundedRectangle (barra, 2.5f);
        g.setColour (cor);
        g.fillRoundedRectangle (barra.withWidth (barra.getWidth() * juce::jlimit (0.0f, 1.0f, frac)), 2.5f);
    };
    const bool alta = inputClipFrames > 0;
    medidor (inputArea, alta ? T ("ENTRADA ALTA") : T ("ENTRADA"), (inputDb + 60.0f) / 60.0f,
             alta || inputDb > -3.0f ? lead : inputDb > -12.0f ? warn : colours::on, alta);
    const int pct = juce::roundToInt (cpuPico * 100.0f);
    // (v1.08) Com o misturador da track o estado fica por baixo do DSP; sem estado, o DSP fica a meio.
    const bool soDsp = statsArea.getY() >= cpuArea.getBottom() && statusText.isEmpty() && audioStats.isEmpty();
    medidor (soDsp ? cpuArea.withBottom (statsArea.getBottom()) : cpuArea, "DSP " + juce::String (pct) + "%" + (layout.poupanca ? juce::String::fromUTF8 (" · ") + T ("POUPANÇA") : juce::String()),
             cpuPico, audioStatsAlert || pct >= 80 ? lead : pct >= 60 ? warn : colours::on, audioStatsAlert);
    if (statsArea.getWidth() > 60)
    {
        g.setColour (audioStatsAlert ? lead : mut);
        g.drawFittedText (statusText.isNotEmpty() ? statusText : audioStats, statsArea, juce::Justification::centredLeft, 1, 0.8f);
    }
}

void StageView::mouseUp (const juce::MouseEvent& e)
{
    if (patchNome.contains (e.getPosition()))
        abreListaDoPalco();
    else if (cpuArea.contains (e.getPosition()) && ! concert)   // (v1.26) no Live mode não se muda nada
        showMenu (menuDaQualidade(), nullptr);
}

juce::String StageView::getTooltip()
{
    if (! cpuArea.contains (getMouseXYRelative()))
        return {};
    return T ("Carga do áudio: quanto do tempo de cada bloco de áudio se gasta a processar (o pior bloco do último meio segundo). "
              "Não é o CPU do Gestor de Tarefas, que é a média de todos os núcleos. A 100 % ouvem-se estalidos. Toca aqui para escolher a qualidade.");
}

void StageView::paintOverChildren (juce::Graphics& g)
{
    if (arrastoId.isNotEmpty())
    {
        // A arrastar um pedal: uma barra mostra onde fica e o nome segue o dedo.
        if (! arrastoBarra.isEmpty())
        {
            g.setColour (arrastoCheia ? lead : ac);
            g.fillRoundedRectangle (arrastoBarra.toFloat(), 3.0f);
        }
        const auto f = letra (14.0f, 800);
        // Por cima da outra fila, cheia: diz porque não cai lá.
        const auto nome = arrastoFora ? T ("LARGA PARA TIRAR DA CADEIA") : arrastoCheia ? T ("FILA CHEIA: TIRA UM PEDAL") : upper (N (nomeDoPedal (arrastoId)));
        const float w = juce::GlyphArrangement::getStringWidth (f, nome) + 28.0f;
        const auto etiqueta = juce::Rectangle<float> (w, 32.0f).withCentre (arrastoPonto.toFloat().translated (0.0f, -36.0f));
        g.setColour (sup.withAlpha (0.96f));
        g.fillRoundedRectangle (etiqueta, 8.0f);
        g.setColour (arrastoCheia || arrastoFora ? lead : ac);
        g.drawRoundedRectangle (etiqueta, 8.0f, 2.0f);
        g.setColour (tx2);
        g.setFont (f);
        g.drawText (nome, etiqueta, juce::Justification::centred);
    }
    if (! fileDragging)
        return;

    // A arrastar ficheiros: a janela escurece, o amp fica marcado e uma caixa diz para onde vai cada coisa.
    g.fillAll (juce::Colours::black.withAlpha (0.5f));
    if (dragAmp >= 0)
    {
        g.setColour (ac);
        g.drawRoundedRectangle (combo->getBounds().toFloat().reduced (1.0f), 12.0f, 4.0f);
    }
    auto caixa = getLocalBounds().toFloat().withSizeKeepingCentre (juce::jmin (680.0f, (float) getWidth() - 40.0f), 110.0f);
    g.setColour (sup);
    g.fillRoundedRectangle (caixa, 12.0f);
    g.setColour (ac);
    g.drawRoundedRectangle (caixa, 12.0f, 2.0f);
    g.setColour (tx2);
    drawFitted (g, T ("LARGA PARA IMPORTAR"), caixa.removeFromTop (60.0f).reduced (16.0f, 8.0f), 44.0f);
    const int active = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    g.setColour (mut);
    g.setFont (letra (13.0f, 700));
    g.drawFittedText (upper (T ("o modelo NAM e a IR ficam no {canal} (o canal escolhido)").replace ("{canal}", canalNome[active])),
                      caixa.reduced (16.0f, 4.0f).toNearestInt(), juce::Justification::centred, 2);
}


int StageView::eqModo() const
{
    return proc.eqModo();
}

void StageView::openPanel (const juce::String& key)
{
    if (key == "NAM")   // a lista dos modelos do canal que está a tocar
    {
        openNamPanel (juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load()));
        return;
    }
    if (key == "IR")   // a lista das IR do canal do painel da coluna
    {
        openIrPanel();
        return;
    }
    if (key == "PRESETS")
    {
        closePanel();
        presetPanel = std::make_unique<PresetPanel> (proc, concert);
        juce::Component::SafePointer<StageView> safe (this);
        presetPanel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePanel(); }); };
        presetPanel->onMidi = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->openPanel ("MIDI"); }); };
        addAndMakeVisible (*presetPanel);
        presetPanel->setBounds (getLocalBounds());
        presetPanel->toFront (true);
        return;
    }
    auto e = especDoPainel (key, eqModo());
    if (e.onId == nullptr && e.items.empty())
        return;
    const int canalDoPainel = key == "CLEAN" ? 0 : key == "CRUNCH" ? 1 : key == "LEAD" ? 2 : -1;
    std::vector<EffectPanel::Action> actions;
    int ampForActions = -1;
    juce::Colour accent = colours::on;
    if (key == "CLEAN" || key == "CRUNCH" || key == "LEAD")
    {
        // Os botões do amp são os do canal ativo: abrir o painel de um canal escolhe esse canal.
        const int amp = key == "CLEAN" ? 0 : key == "CRUNCH" ? 1 : 2;
        setParam ("amp", (float) amp);
        proc.syncChannelKnobs();
        accent = amp == 0 ? clean : amp == 1 ? crunch : lead;
        ampForActions = amp;
    }
    else if (key == "LOOPER")
    {
        auto& looper = proc.looper;
        actions = { { [] { return T ("GRAVAR / TOCAR"); },  [&looper] { looper.press(); } },
                    { [] { return T ("PARAR"); },           [&looper] { looper.stop(); } },
                    { [] { return T ("DESFAZER CAMADA"); }, [&looper] { looper.undo(); } },
                    { [] { return T ("APAGAR LOOP"); },     [&looper] { looper.clear(); } } };
    }
    else if (key == "GATE")
    {
        // Medir o ruído: uns segundos sem tocar; o refresh põe o limiar acima do que ouviu.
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
                              // v0.61: e o zumbido da corrente que o filtro em Auto está a tirar.
                              const int zumbido = (int) p->params.getRawParameterValue ("hum")->load() == 3 ? p->humAutoHz() : 0;
                              return (zumbido != 0 ? T ("AUTO: RUÍDO {r} dB · ABRE A {l} dB · ZUMBIDO DE {z} Hz TIRADO · MEDIR DE NOVO")
                                                   : T ("AUTO: RUÍDO {r} dB · ABRE A {l} dB · MEDIR DE NOVO"))
                                         .replace ("{r}", juce::String (juce::roundToInt (piso)))
                                         .replace ("{l}", juce::String (juce::roundToInt (p->gateEffectiveThresholdDb())))
                                         .replace ("{z}", juce::String (zumbido));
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

    if (ampForActions >= 0)
    {
        // O modelo NAM e a IR de cabine são deste canal.
        auto* p = &proc;
        const int amp = ampForActions;
        actions = { { [this, p, amp] { const auto n = biblioteca::nomeParaMostrar (namFolder, p->getNamModelFile (amp));
                                 return n.isEmpty() ? T ("IMPORTAR MODELO NAM") : "NAM: " + n; },
                      [this, amp] { chooseNamFiles (amp); } },
                    { [] { return T ("SEM MODELO (SOM DIRETO)"); }, [p, amp] { p->clearNamModel (amp); } },
                    { [this, p, amp] { const auto n = biblioteca::nomeParaMostrar (irFolder, p->getImpulseResponseFile (amp));
                                 return n.isEmpty() ? T ("IMPORTAR IR DE CABINE") : "IR: " + n; },
                      [this, amp] { chooseIrFiles (amp); } },
                    { [] { return T ("SEM IR"); }, [p, amp] { p->clearImpulseResponse (amp); } } };
    }

    closePanel();
    panel = std::make_unique<EffectPanel> (proc, e.titulo, accent, e.onId, e.items, midiMenu);
    panel->setAjuda (key);
    panelKey = key;
    if (canalDoPainel >= 0)
        panel->setNomesDaInterface();   // os nomes do canal seguem a língua da interface (v0.43)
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
    for (const auto& id : BactoneProcessor::pedaisDasFilas())
        k.add (id);
    k.addArray ({ "LOOPER", "GATE", "TAP", "AFINADOR", "MIDI" });
    return k;
}

void StageView::openNamPanel (int amp)
{
    if (concert || amp < 0 || amp > NamPanel::captura)
        return;
    esqueceBiblioteca();
    closePanel();
    namPanel = std::make_unique<NamPanel> (proc, namFolder, amp);
    namPanel->onClose = [this]
    {
        juce::Component::SafePointer<StageView> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePanel(); });
    };
    namPanel->onMoreOptions = [this, amp] (juce::Component* alvo) { showMenu (amp == NamPanel::captura ? capturaMenu() : ampMenu (amp, true), alvo); };
    addAndMakeVisible (*namPanel);
    namPanel->setBounds (getLocalBounds());
    namPanel->toFront (true);
}

void StageView::abreTone3000()
{
    // (21/12/2026) Sem a ligação à API: abre o tone3000.com no browser; o que lá se descarrega entra
    // pelo «Importar» ou arrastado para a janela.
    juce::URL ("https://www.tone3000.com").launchInDefaultBrowser();
}

void StageView::abreListaDoPalco()
{
    // No Live mode: a lista grande (um toque escolhe e fecha); fora dele, a de sempre.
    openPanel ("PRESETS");
}

void StageView::openMidiPanel()
{
    if (concert)
        return;
    closePanel();
    midiPanel = std::make_unique<MidiPanel> (proc);
    juce::Component::SafePointer<StageView> safe (this);
    midiPanel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePanel(); }); };
    if (audioSettingsAction != nullptr)
        midiPanel->onPlaca = audioSettingsAction;
    midiPanel->entradas = entradasMidi;
    addAndMakeVisible (*midiPanel);
    midiPanel->setBounds (getLocalBounds());
    midiPanel->toFront (true);
}

void StageView::closePanel()
{
    namPanel.reset();
    irPanel.reset();
    panel.reset();
    panelKey.clear();
    presetPanel.reset();
    midiPanel.reset();
    gravar.reset();
    janelaVolumes.reset();
    juntarPedal.reset();
}

void StageView::updateAmpAndCab()
{
    using biblioteca::Cabine;
    garanteAmbiente();
    const int active = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    const bool cabOn = proc.params.getRawParameterValue ("cab")->load() > 0.5f;
    const juce::String canal (canalNome[active]);
    combo->set (active);

    // O modelo do canal escolhido, no visor, com o que diz da cabine.
    const auto ficheiro = proc.getNamModelFile (active);
    if (ficheiro != shownNam[(size_t) active])
    {
        // Os metadados leem-se uma vez por modelo (isto corre 20 vezes por segundo).
        shownNam[(size_t) active] = ficheiro;
        biblioteca::Modelo m;
        juce::String erro;
        const bool leu = ficheiro != juce::File() && biblioteca::leNam (ficheiro, m, erro);
        shownNamName[(size_t) active] = ficheiro == juce::File() ? juce::String() : leu ? m.nome : ficheiro.getFileNameWithoutExtension();
        // (21/12/2026) O nome que o utilizador lhe deu, se lhe mudou o nome; nos que vêm com o programa,
        // o nome sem marcas e o detalhe sem o equipamento (v1.02).
        if (leu)
        {
            std::vector<biblioteca::Modelo> um { m };
            biblioteca::aplicaNomes (namFolder, um);
            m = um.front();
            shownNamName[(size_t) active] = m.nome;
        }
        else if (const auto proprio = ficheiro == juce::File() ? juce::String() : biblioteca::nomeProprio (namFolder, ficheiro); proprio.isNotEmpty())
            shownNamName[(size_t) active] = proprio;
        shownNamDetail[(size_t) active] = leu ? m.detalhe : juce::String();
        const auto [pos, total] = namPosition (active);
        shownNamPos[(size_t) active] = pos > 0 ? juce::String (pos) + "/" + juce::String (total) : juce::String();
    }
    const auto ir = proc.getImpulseResponseFile (active);
    const bool temNam = ficheiro != juce::File();
    const auto cabNam = proc.getNamCabinet (active);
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
            cor = tx;
        }
        else if (proc.isInputCalibrationOn() && std::isfinite (proc.getNamInputLevel (active)))
        {
            // A calibração à vista (v0.65): o que soma à entrada deste modelo.
            const double db = proc.getNamCalibrationDb (active);
            tag = T ("entrada calibrada: {db} dB").replace ("{db}", (db < 0.0 ? "-" : "+") + decimal (std::abs (db), 1));
            cor = tx;
        }
    }
    combo->modelChip.set (texto, tag, cor, true);
    combo->modelChip.setDetails (T ("modelo NAM do {canal}").replace ("{canal}", canal), {}, ! temNam);
    // O amp tem cara (v0.53): a cabeça de amplificador do canal, com o nome do modelo NAM no visor.
    // (v0.82, pedido do utilizador: a cara C1 sempre, também sem modelo; o visor diz «Sem modelo».)
    combo->setCara (active, texto);

    // A coluna: a IR de cada canal (ou o que lhe acontece) e o aviso, se o modelo precisa de cabine
    // e não a tem (ou se já a tem: a IR não se aplica, como hoje).
    const bool temIr = ir != juce::File();
    const bool irIgnorada = temNam && proc.cabinetSkipped (active);
    std::array<juce::String, 3> nomes;
    for (int c = 0; c < 3; ++c)
    {
        const auto f = proc.getImpulseResponseFile (c);
        nomes[(size_t) c] = f == juce::File() ? T ("nenhuma") : biblioteca::nomeParaMostrar (irFolder, f);
    }
    if (! cabOn)
        nomes[(size_t) active] = T ("cabine desligada");
    else if (! temNam)
        nomes[(size_t) active] = T ("sem modelo: não se aplica");
    juce::String aviso;
    if (irIgnorada)
        aviso = T ("o modelo já tem cabine");
    else if (temNam && cabNam == Cabine::precisa)
    {
        if (! cabOn)
            aviso = T ("O {canal} precisa de cabine: liga-a").replace ("{canal}", canal);
        else if (! temIr)
            aviso = T ("O {canal} precisa de cabine: escolhe uma IR").replace ("{canal}", canal);
    }
    cab.set (nomes, active, cabOn && temNam && ! irIgnorada && temIr, cabOn, aviso);
    // Os altifalantes da coluna: os da IR do canal que toca (lidos uma vez por ficheiro).
    if (! altifalantesLidos || ir != irDosAltifalantes)
    {
        altifalantesLidos = true;
        irDosAltifalantes = ir;
        altifalantesDaIr = coluna::daIr (ir);
    }
    cab.setAltifalantes (altifalantesDaIr, temIr);
    sincronizaColunas();
    atualizaPainelColuna();
}

// --- O painel da coluna (v0.53, a proposta 6D) ---

void StageView::abreColuna (bool sim)
{
    // (22/12/2026) O cartão em cima está sempre à vista; aqui abrem-se as opções, na gaveta, no lugar das do pedal.
    colunaAberta = sim && ! concert;
    if (sim)
        colunaCanal = -1;   // abre no canal que toca
    mostraGaveta (aberto);
    updateAmpAndCab();
}

int StageView::canalDaColuna() const
{
    return colunaCanal >= 0 ? juce::jlimit (0, 2, colunaCanal) : juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
}

bool StageView::colunaMesma() const
{
    return (bool) proc.params.state.getProperty ("colunaMesma", false);
}

void StageView::poeColunaMesma (bool sim)
{
    // Ligar: os outros dois canais ficam com a coluna do escolhido; daí em diante, o que mudar num
    // canal passa aos outros (sincronizaColunas). Vai no estado e nos presets.
    if (sim)
        proc.params.state.setProperty ("colunaMesma", true, nullptr);
    else
        proc.params.state.removeProperty ("colunaMesma", nullptr);
    if (sim)
    {
        const int de = canalDaColuna();
        for (int c = 0; c < 3; ++c)
            if (c != de)
                copiaColuna (de, c);
    }
    for (int c = 0; c < 3; ++c)
        colunaVista[(size_t) c] = assinaturaColuna (c);
    atualizaPainelColuna();
}

juce::String StageView::assinaturaColuna (int canal) const
{
    // O que define a coluna de um canal: a IR (o ficheiro).
    return "I:" + proc.getImpulseResponseFile (canal).getFullPathName() + "|" + proc.getSegundaIrFile (canal).getFullPathName();
}

void StageView::copiaColuna (int de, int para)
{
    if (de == para || de < 0 || para < 0 || de > 2 || para > 2 || assinaturaColuna (de) == assinaturaColuna (para))
        return;
    if (const auto b = proc.getSegundaIrFile (de); b != proc.getSegundaIrFile (para))
    {
        if (b == juce::File() || ! proc.loadSegundaIr (para, b))
            proc.clearSegundaIr (para);
    }
    const auto ir = proc.getImpulseResponseFile (de);
    if (ir == proc.getImpulseResponseFile (para))
        return;
    if (ir == juce::File())
        proc.clearImpulseResponse (para);
    else if (! proc.loadImpulseResponse (para, ir))
        showErrors (juce::StringArray (ir.getFileName() + ": " + T ("não deu para ler a IR")));
}

void StageView::sincronizaColunas()
{
    // Com «a mesma coluna nos três canais»: o canal que mudou desde a última vez (de preferência o
    // escolhido no painel) passa aos outros. Corre com o updateAmpAndCab (20 vezes por segundo);
    // sem mudanças só compara textos.
    std::array<juce::String, 3> agora;
    for (int c = 0; c < 3; ++c)
        agora[(size_t) c] = assinaturaColuna (c);
    if (colunaMesma())
    {
        int de = -1;
        const int esc = canalDaColuna();
        if (agora[(size_t) esc] != colunaVista[(size_t) esc])
            de = esc;
        for (int c = 0; c < 3 && de < 0; ++c)
            if (agora[(size_t) c] != colunaVista[(size_t) c])
                de = c;
        if (de >= 0)
        {
            for (int c = 0; c < 3; ++c)
                copiaColuna (de, c);
            for (int c = 0; c < 3; ++c)
                agora[(size_t) c] = assinaturaColuna (c);
        }
    }
    colunaVista = agora;
}

const std::vector<juce::File>& StageView::listaIrs (bool agora)
{
    const auto t = juce::Time::getMillisecondCounter();
    if (agora || irsLidasEm == 0 || t - irsLidasEm > 2000)
    {
        irsLidas = biblioteca::irs (irFolder);
        irsLidasEm = juce::jmax ((juce::uint32) 1, t);
    }
    return irsLidas;
}

// (v1.05, pedido do utilizador: «se não for preciso coluna, aparece por defeito desligada», e dá para a ligar à mão) A coluna
// de um canal está ligada se a Cabine estiver e o modelo dele não trouxer já a coluna, ou se o utilizador a ligou na mesma.
bool StageView::colunaLigada (int canal) const
{
    return proc.params.getRawParameterValue ("cab")->load() > 0.5f && ! proc.cabinetSkipped (canal);
}

void StageView::ligaColuna (int canal)
{
    if (proc.cabinetSkipped (canal))
        proc.poeIrForcada (canal, true);
    if (proc.params.getRawParameterValue ("cab")->load() < 0.5f)
        setParam ("cab", 1.0f);
}

void StageView::trocaColuna (int canal)
{
    // Desligar num modelo que já traz a coluna volta ao normal só nesse canal; nos outros é a Cabine (nos três).
    if (! colunaLigada (canal))
        ligaColuna (canal);
    else if (proc.getNamCabinet (canal) == biblioteca::Cabine::incluida)
        proc.poeIrForcada (canal, false);
    else
        setParam ("cab", 0.0f);
    updateAmpAndCab();
}

void StageView::passoIr (int canal, int dir)
{
    // Como escolher a IR na lista: liga a cabine. Dá a volta nas pontas; sem IR (ou uma de fora da
    // biblioteca), › vai à primeira e ‹ à última.
    const auto& lista = listaIrs (true);
    if (lista.empty())
    {
        chooseIrFiles (canal);
        return;
    }
    const int n = (int) lista.size();
    const auto atual = proc.getImpulseResponseFile (canal);
    int i = -1;
    for (int k = 0; k < n; ++k)
        if (lista[(size_t) k] == atual)
            i = k;
    const int novo = i < 0 ? (dir > 0 ? 0 : n - 1) : ((i + dir) % n + n) % n;
    const auto& f = lista[(size_t) novo];
    if (proc.loadImpulseResponse (canal, f))
        ligaColuna (canal);
    else
        showErrors (juce::StringArray (f.getFileName() + ": " + T ("não deu para ler a IR")));
    sincronizaColunas();
    updateAmpAndCab();
}

void StageView::passoSegundaIr (int canal, int dir)
{
    const auto& lista = listaIrs (true);
    if (lista.empty())
        return;
    const int n = (int) lista.size();
    const auto pos = std::find (lista.begin(), lista.end(), proc.getSegundaIrFile (canal));
    const int i = pos == lista.end() ? (dir > 0 ? -1 : n) : (int) (pos - lista.begin());
    const auto& f = lista[(size_t) (((i + dir) % n + n) % n)];
    if (! proc.loadSegundaIr (canal, f))
        showErrors (juce::StringArray (f.getFileName() + ": " + T ("não deu para ler a IR")));
    sincronizaColunas();
    atualizaPainelColuna();
}

void StageView::atualizaPainelColuna()
{
    {
        const auto b = proc.getSegundaIrFile (canalDaColuna());
        const bool primeira = proc.getImpulseResponseFile (canalDaColuna()) != juce::File();
        painelColuna.setSegunda (b != juce::File() ? biblioteca::nomeParaMostrar (irFolder, b) : T (primeira ? "Junta outra IR" : "Escolhe primeiro a IR do canal"), b != juce::File() && primeira);
        painelColuna.refreshBotoes();
    }
    const int active = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    const bool cabOn = proc.params.getRawParameterValue ("cab")->load() > 0.5f;
    std::array<PainelColuna::Canal, 3> canais;
    for (int c = 0; c < 3; ++c)
    {
        auto& k = canais[(size_t) c];
        const auto f = proc.getImpulseResponseFile (c);
        const bool temNam = proc.getNamModelFile (c) != juce::File();
        if (f != juce::File())
        {
            k.fonte = PainelColuna::fonteIr;
            k.nome = biblioteca::nomeParaMostrar (irFolder, f);
            const auto& lista = listaIrs();
            for (size_t i = 0; i < lista.size(); ++i)
                if (lista[i] == f)
                    k.posicao = T ("{n} de {total}").replace ("{n}", juce::String ((int) i + 1)).replace ("{total}", juce::String ((int) lista.size()));
            if (c == active && f == irDosAltifalantes && altifalantesLidos)
                k.altifalantes = altifalantesDaIr;
            else
                k.altifalantes = coluna::doTexto (f.getFileNameWithoutExtension() + " " + f.getParentDirectory().getFileName());
        }
        else
        {
            k.fonte = PainelColuna::fonteNenhuma;
            k.nome = T ("sem IR");
        }
        const bool ignorada = temNam && proc.cabinetSkipped (c);
        if (! temNam)
            k.detalhe = T ("sem modelo: não se aplica");
        else if (proc.getNamCabinet (c) == biblioteca::Cabine::incluida)
            k.detalhe = T ("o modelo já tem cabine");
        k.soa = temNam && ! ignorada && cabOn;
    }
    painelColuna.locked = concert;
    painelColuna.set (canais, active, canalDaColuna(), colunaLigada (canalDaColuna()), colunaMesma());
    cartaoColuna.locked = concert;
    cartaoColuna.set (canais[(size_t) active], colunaLigada (active), colunaAberta);
    refreshOutboard();
    if (faixaColuna.isVisible())
        faixaColuna.set (canalDaColuna(), concert);
}

void StageView::atualizaAvisos()
{
    // Uma etiqueta discreta (v0.34) onde o sítio é estranho, sem o proibir: o octaver e o pitch no loop
    // (ouvem as notas da guitarra; depois do amp, enganam-se; v1.16: o auto-wah já não, que no loop segue a guitarra), um pedal
    // mono no loop depois do chorus ou do flanger (o estéreo fica mono) e o chorus ou o flanger em
    // frente (o amp é mono: eles também).
    const auto loop = proc.getPedalOrder (1);
    int estereo = loop.size();
    for (const char* faz : { "CHORUS", "FLANGER" })
        if (const int k = loop.indexOf (faz); k >= 0)
            estereo = juce::jmin (estereo, k);
    for (auto& [id, pill] : pills)
    {
        juce::String aviso;
        const int noLoop = loop.indexOf (id);
        if ((id == "OCTAVER" || id == "PITCH") && noLoop >= 0)
            aviso = "MELHOR EM FRENTE";
        else if (BactoneProcessor::pedalMono (id) && noLoop > estereo)
            aviso = "SOMA EM MONO";
        else if ((id == "CHORUS" || id == "FLANGER") && noLoop < 0)
            aviso = "FICA MONO";
        if (pill->aviso != aviso)
        {
            pill->aviso = aviso;
            pill->repaint();
        }
    }
}

juce::String StageView::avisoDoPedal (const juce::String& id)
{
    const auto it = pills.find (id);
    return it != pills.end() ? it->second->aviso : juce::String();
}

void StageView::removePedal (const juce::String& id)
{
    // Sai da fila e desliga-se (fora da fila não soa). O painel passa ao primeiro da fila.
    if (const char* on = BactoneProcessor::pedalOnParam (id))
        setParam (on, 0.0f);
    proc.setNaFila (id, false);
    arrumaFilas();
    if (aberto == id)
    {
        const int fila = proc.filaDe (id);
        const auto resto = proc.getNaFila (juce::jmax (0, fila));
        abrePropriedades (! resto.isEmpty() ? resto[0] : ! proc.getNaFila (1 - juce::jmax (0, fila)).isEmpty() ? proc.getNaFila (1 - juce::jmax (0, fila))[0] : juce::String ("LOOPER"));
    }
}

bool StageView::poePedal (const juce::String& id)
{
    // Volta ao seu lugar da ordem (a ordem guarda o lugar de quem está fora), se a fila tiver lugar.
    const int fila = proc.filaDe (id);
    if (fila < 0 || proc.estaNaFila (id))
        return false;
    int quantos = 0;
    for (const auto& outro : proc.getNaFila (fila))
        quantos += proc.estaNaFila (outro) ? 1 : 0;
    if (quantos >= BactoneProcessor::lugaresDaFila (fila))
        return false;
    if (id == "ARPEJO" && proc.arpDeOrigem())
        proc.aplicaSomArp (0);
    if (id == "SINTETIZADOR" && proc.synthDeOrigem())
    {
        proc.aplicaSomPoli (0);   // (v1.26) entra no polifónico, no Vapor
        proc.synthNovoAoNivel();  // (v1.27) ao volume da guitarra pelo amp
    }
    if (id == "SLICER" && proc.slicerDeOrigem())
        proc.aplicaSomSlicer (0);
    if (id != "REVERB" && proc.pedalDeOrigem (id))   // (v1.27)
        proc.aplicaSomDoPedal (id, 0);
    if (id == "AUTO-WAH" && proc.wahDeOrigem())   // (v1.23) entra logo com um som que se use
        proc.aplicaSomWah (0);
    proc.setNaFila (id, true);
    arrumaFilas();
    abrePropriedades (id);
    return true;
}

bool StageView::podeIrPara (const juce::String& id, int fila) const
{
    // O delay e o reverb são do fim do loop e o Synth só vive em frente; os outros vão para onde se quiser.
    if (id == "DELAY" || id == "REVERB")
        return fila == 1;
    return fila == 0 || ! soEmFrente (id);
}

int StageView::lugaresLivres (int fila) const
{
    int quantos = 0;
    for (const auto& id : proc.getNaFila (fila))
        quantos += proc.estaNaFila (id) ? 1 : 0;
    return BactoneProcessor::lugaresDaFila (fila) - quantos;
}

bool StageView::poePedalEm (const juce::String& id, int fila)
{
    if (proc.estaNaFila (id) || ! podeIrPara (id, fila) || lugaresLivres (fila) <= 0)
        return false;
    if (id == "EQ")
        setParam ("geq_pos", fila == 0 ? 1.0f : 0.0f);
    else if (proc.filaDe (id) != fila)
    {
        // Muda de fila: entra no fim dela.
        juce::StringArray ordem[2] { proc.getPedalOrder (0), proc.getPedalOrder (1) };
        ordem[1 - fila].removeString (id);
        ordem[fila].removeString (id);
        ordem[fila].add (id);
        proc.setPedalOrders (ordem[0], ordem[1]);
        if (id == "ARPEJO")
            proc.setArpPos (fila);
    }
    return poePedal (id);
}

void StageView::abreJuntar (int fila)
{
    if (concert)
        return;
    closePanel();
    juntarPedal = std::make_unique<EcraPedais> (proc, fila);
    juntarPedal->midiMenu = midiMenu;
    juntarPedal->estaNaCadeia = [this] (const juce::String& id)
    {
        return proc.estaNaFila (id) || naFilaMostrada[0].contains (id) || naFilaMostrada[1].contains (id);
    };
    juntarPedal->cabeEm = [this] (const juce::String& id, int f) { return podeIrPara (id, f) && lugaresLivres (f) > 0; };
    juce::Component::SafePointer<StageView> safe (this);
    juntarPedal->onFechar = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->juntarPedal.reset(); }); };
    juntarPedal->onEscolha = [this] (const juce::String& id, int f)
    {
        if (! poePedalEm (id, f))
            abrePropriedades (id);   // já estava: abre-se a gaveta dele
        juntarPedal->onFechar();
    };
    addAndMakeVisible (*juntarPedal);
    resized();
    juntarPedal->comeca();
    juntarPedal->toFront (true);
}

void StageView::arrastaPedal (const juce::String& id, juce::Point<int> p, int fase)
{
    if (concert)
        return;
    if (fase == 0)
        arrastoId = id;
    if (arrastoId != id)
        return;
    arrastoPonto = p;
    // (v0.72) Longe das duas filas (por cima ou por baixo, a mais de meia fila): largar tira o pedal da
    // cadeia.
    {
        const int meia = filas[0].getHeight() / 2;
        arrastoFora = p.y < filas[0].getY() - meia || p.y > filas[1].getBottom() + meia;
    }
    if (arrastoFora || ! arrasta (id))
    {
        arrastoBarra = {};
        arrastoCheia = false;
        if (fase == 2)
        {
            const bool tira = arrastoFora;
            arrastoId.clear();
            arrastoFora = false;
            if (tira)
                removePedal (id);
            else
                arrumaFilas();
        }
        repaint();
        return;
    }
    // A fila: a que está debaixo do dedo (ou a mais próxima); o Synth e o Arpeggiator só em frente.
    int fila = std::abs (p.y - filas[0].getCentreY()) <= std::abs (p.y - filas[1].getCentreY()) ? 0 : 1;
    if (soEmFrente (id))
        fila = 0;
    const int filaAgora = proc.getPedalChain (id);
    // A outra fila cheia (5 escolhidos): não cai lá.
    int naOutra = 0;
    for (const auto& outro : proc.getNaFila (fila))
        naOutra += proc.estaNaFila (outro) && outro != id ? 1 : 0;
    arrastoCheia = fila != filaAgora && naOutra >= BactoneProcessor::lugaresDaFila (fila);
    // O lugar: antes da primeira pílula da fila (dos pedais que se movem) cujo meio fica à direita do dedo.
    juce::StringArray naFila;
    for (const auto& outro : naFilaMostrada[(size_t) fila])
        if (outro != id && arrasta (outro))
            naFila.add (outro);
    arrastoPos = naFila.size();
    for (int k = 0; k < naFila.size(); ++k)
        if (auto* pill = getPill (naFila[k]); pill != nullptr && p.x < pill->getBounds().getCentreX())
        {
            arrastoPos = k;
            break;
        }
    arrastoFila = fila;
    {
        // A barra: entre as pílulas, na fila.
        int x = filas[(size_t) fila].getX() + juce::roundToInt (110.0f * juce::jlimit (0.7f, 1.0f, (float) getWidth() / 1600.0f));
        if (arrastoPos < naFila.size())
        {
            if (auto* pill = getPill (naFila[arrastoPos]))
                x = pill->getX() - 1;
        }
        else if (! naFila.isEmpty())
        {
            if (auto* pill = getPill (naFila[naFila.size() - 1]))
                x = pill->getRight() + 1;
        }
        arrastoBarra = { x - 3, filas[(size_t) fila].getY() + 6, 6, filas[(size_t) fila].getHeight() - 12 };
    }
    if (fase == 2)
    {
        if (! arrastoCheia)
        {
            // A ordem nova: a da fila à vista com o pedal no lugar dele; os que estão fora ficam
            // no lugar que tinham (a seguir ao que estava antes deles).
            juce::StringArray ordem[2] { proc.getPedalOrder (0), proc.getPedalOrder (1) };
            ordem[0].removeString (id);
            ordem[1].removeString (id);
            auto& destino = ordem[fila];
            int onde = destino.size();
            if (arrastoPos < naFila.size())
                onde = destino.indexOf (naFila[arrastoPos]);
            else if (! naFila.isEmpty())
                onde = destino.indexOf (naFila[naFila.size() - 1]) + 1;
            destino.insert (juce::jlimit (0, destino.size(), onde), id);
            proc.setPedalOrders (ordem[0], ordem[1]);
            if (id == "ARPEJO")
                proc.setArpPos (fila);   // (v0.76) largado em frente ou no loop: a posição acompanha
        }
        arrastoId.clear();
        arrastoBarra = {};
        arrastoCheia = false;
        arrumaFilas();
    }
    repaint();
}

bool StageView::handleKey (const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
        return false;   // Ctrl+Z, Ctrl+S e afins ficam para a janela
    if (gravar != nullptr)
        return false;   // a escrever o nome do patch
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

    if (key == juce::KeyPress::F2Key && youtube::disponivel()) { mostraYoutube (! noYoutube); return true; }
    if (key == juce::KeyPress::F3Key) { mostraFaixas (! nasFaixas); return true; }   // (v1.14) alterna com as backing tracks   // (v1.08) alterna com o YouTube
    if (key == juce::KeyPress::spaceKey)        { proc.tapTempo(); return true; }
    if (key == juce::KeyPress::leftKey)         { passoPatch (-1); return true; }   // o patch anterior e o seguinte
    if (key == juce::KeyPress::rightKey)        { passoPatch (1); return true; }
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
    if (c == 'Z')
    {
        // O gate: desliga-o, ou liga-o (com o limiar de sempre, se o botão estava no mínimo).
        if (proc.params.getRawParameterValue ("gate_on")->load() < 0.5f && proc.params.getRawParameterValue ("gate_thresh")->load() <= -79.5f)
            setParam ("gate_thresh", -68.0f);
        toggle ("gate_on");
        return true;
    }
    if (c == teclaDe ("LOOPER"))
    {
        proc.looper.press();
        return true;
    }
    for (const auto& id : BactoneProcessor::pedaisDasFilas())
        if (teclaDe (id) == c)
        {
            toggle (BactoneProcessor::pedalOnParam (id));
            return true;
        }
    return false;
}

juce::juce_wchar StageView::teclaDe (const juce::String& id)
{
    // As de sempre (o ecrã de antes, pela ordem do som de então): Q a U em frente, S a G no loop, C V B
    // o synth, o arpejo e o looper; A o EQ; H, I, O, J e K os que vieram depois. Cada pedal fica
    // com a sua tecla, esteja ou não na fila.
    static const std::pair<const char*, char> teclas[] {
        { "COMPRESSOR", 'Q' }, { "OCTAVER", 'W' }, { "FUZZ", 'E' }, { "OVERDRIVE", 'R' }, { "BOOST", 'T' }, { "PHASER", 'Y' },
        { "UNIVIBE", 'U' }, { "AUTO-WAH", 'I' }, { "PITCH", 'O' }, { "EQ", 'A' }, { "CHORUS", 'S' }, { "TREMOLO", 'D' },
        { "DELAY", 'F' }, { "REVERB", 'G' }, { "PARAM EQ", 'H' }, { "FLANGER", 'J' }, { "SLICER", 'K' },
        { "SINTETIZADOR", 'C' }, { "ARPEJO", 'V' }, { "LOOPER", 'B' }, { "PEDAL NAM", 'N' } };
    for (const auto& [pedal, tecla] : teclas)
        if (id == pedal)
            return (juce::juce_wchar) tecla;
    return 0;
}

void StageView::setConcertMode (bool on)
{
    concert = on;
    closePanel();
    // Só o toque simples (ligar e desligar, mudar de canal, o Tap...): nada de toques longos, listas,
    // arrastos nem MIDI learn; os botões não rodam sem querer. O Gravar esconde-se.
    for (auto* t : std::initializer_list<Tile*> { combo.get(), &cab, &tap, &tunerTile, output.get(), looperPill.get(),
                                                  addButtons[0].get(), addButtons[1].get() })
    {
        t->locked = on;
        t->repaint();
    }
    cab.resized();   // os botões da coluna saem no Live mode
    for (auto& [id, pill] : pills)
        pill->locked = on;
    combo->modelChip.locked = on;
    combo->modelChip.repaint();
    for (auto& k : combo->knobs)
        k->locked = on;
    combo->gateKnob->locked = on;
    propriedades.locked = on;
    abrePropriedades (aberto);
    for (auto* b : { &recordButton, &opcoesButton, &gravarButton })
        b->setVisible (! on);
    concertButton.setButtonText (on ? juce::String::fromUTF8 ("Sair: duplo clique") : juce::String ("Live mode"));
    concertButton.red = on;
    // v0.90: o aspeto do Live mode (maquete D5 «Palco»); à saída volta o esquema escolhido. Não grava nada.
    aplicaLayout (false);
    std::function<void (juce::Component&)> repinta = [&] (juce::Component& c) { c.repaint(); for (auto* f : c.getChildren()) repinta (*f); };
    repinta (*this);
    // No programa (não no plugin), ecrã inteiro.
    if (juce::JUCEApplicationBase::isStandaloneApp())
        if (auto* top = getTopLevelComponent(); top != nullptr && top != this)
            juce::Desktop::getInstance().setKioskModeComponent (on ? top : nullptr, false);
    resized();
    repaint();
}

namespace
{
    // Uma linha que se liga e desliga (v1.05): com um interruptor à direita, em vez do visto das escolhas.
    void juntaInterruptor (juce::PopupMenu& menu, int id, const juce::String& texto, bool ligado)
    {
        juce::PopupMenu::Item item (texto);
        item.itemID = id;
        item.isTicked = ligado;
        item.shortcutKeyDescription = interruptor (ligado);
        menu.addItem (std::move (item));
    }

    // (v1.26) As qualidades, cada uma com o que os modelos carregados devem gastar neste PC.
    void juntaQualidades (juce::PopupMenu& menu, const BactoneProcessor& p, bool poupanca)
    {
        menu.addSectionHeader (p.cargaDaQualidade (BactoneProcessor::baixa) > 0.0 ? T ("QUALIDADE: % DE UM NÚCLEO NOS MODELOS") : T ("QUALIDADE"));
        const juce::String nomes[] { T ("Automática: ajusta-se a este PC (recomendada)"), T ("Baixa: o mínimo de CPU"), T ("Média: leve e com pouco aliasing"),
                                     T ("Alta: o som mais fiel"), T ("Máxima: a mais limpa nas notas agudas") };
        const int agora = p.getQualidade();
        for (int q = 0; q < BactoneProcessor::numQualidades; ++q)
        {
            auto texto = nomes[q];
            if (const double carga = p.cargaDaQualidade (q); carga > 0.0)
                texto << "  -  " << juce::jmax (1, juce::roundToInt (carga * 100.0)) << " %";
            menu.addItem (StageView::idDaQualidade + q, texto, true, q == agora);
        }
        if (agora == BactoneProcessor::aMinha)
            menu.addItem (StageView::idDaQualidade + agora, T ("A minha (escolhida no menu do amp)"), false, true);
        // O que gasta cada parte agora, em média (o medidor do DSP mostra o pior bloco).
        if (const float total = p.getCargaMedia(); total > 0.005f)
        {
            const auto partes = p.getPartesDaCarga();
            const juce::String nomesP[] { "Amp", N ("Pedal NAM"), "Outboard", T ("Coluna"), "Synth" };
            float resto = total;
            juce::StringArray linha;
            for (size_t q = 0; q < partes.size(); ++q)
            {
                resto -= partes[q];
                if (partes[q] >= 0.005f)
                    linha.add (nomesP[q] + " " + juce::String (juce::roundToInt (partes[q] * 100.0f)) + " %");
            }
            linha.add (T ("Pedais") + " " + juce::String (juce::jmax (0, juce::roundToInt (resto * 100.0f))) + " %");
            menu.addSectionHeader (T ("AGORA, EM MÉDIA: {p} %").replace ("{p}", juce::String (juce::roundToInt (total * 100.0f))));
            menu.addItem (StageView::idDaQualidade + 9, linha.joinIntoString ("  "), false, false);
        }
        menu.addSeparator();
        juntaInterruptor (menu, StageView::idDaPoupanca, T ("Poupança de CPU (portáteis)"), poupanca);
    }
    juce::String nomeDaQualidade (int q)
    {
        const char* nomes[] { "Automática", "Baixa", "Média", "Alta", "Máxima", "A minha" };
        return T (juce::String::fromUTF8 (nomes[juce::jlimit (0, 5, q)]));
    }
}

void StageView::setQualidade (int qual)
{
    // A Baixa liga também a poupança (pedais e ecrã); ao sair dela, desliga-se.
    const bool eraBaixa = proc.getQualidade() == BactoneProcessor::baixa;
    proc.setQualidade (qual);
    if ((qual == BactoneProcessor::baixa) != layout.poupanca && (qual == BactoneProcessor::baixa || eraBaixa || qual >= BactoneProcessor::alta))
        setPoupanca (qual == BactoneProcessor::baixa);
    repaint();
}

StageView::Menu StageView::menuDaQualidade()
{
    Menu m;
    juntaQualidades (m.menu, proc, layout.poupanca);
    m.escolhe = [this] (int escolha)
    {
        if (escolha == idDaPoupanca)
            setPoupanca (! layout.poupanca);
        else if (escolha >= idDaQualidade && escolha < idDaQualidade + BactoneProcessor::numQualidades)
            setQualidade (escolha - idDaQualidade);
    };
    return m;
}

StageView::Menu StageView::styleMenu()
{
    // O botão Opções (v0.80, antes Layout, no cabeçalho): a poupança de CPU, a língua e o que antes estava no cabeçalho (a placa de som,
    // «Ligar a guitarra», a versão nova). v0.69 (pedido do utilizador, 12/12/2026): sem o ambiente,
    // os estilos dos potenciómetros, o aspeto do amp, o afinador em ecrã inteiro (abre-se a tocar no
    // afinador) e o MIDI para fora (no painel dos presets).
    Menu resultado;
    juce::PopupMenu menu;
    // v0.83: o esquema de cores e o fundo; v0.85 (pedido do utilizador, 15/12/2026) saíram do menu:
    // fica sempre Carvão com o fundo de madeira.
    menu.addSectionHeader (T ("DESEMPENHO"));
    {
        juce::PopupMenu qualidades;
        juntaQualidades (qualidades, proc, layout.poupanca);
        menu.addSubMenu (T ("Qualidade: {q}").replace ("{q}", nomeDaQualidade (proc.getQualidade())), qualidades);
    }
    // v0.88 (escolha do utilizador, 16/12/2026): o botão rotativo é o de aparelho (o de origem) ou o
    // anel com o número lá dentro; vale para o amp e para os pedais.
    // v0.89 (escolha do utilizador, 17/12/2026): o esquema de cores, escuro (o de origem) ou claro.
    // v1.14 (pedido do utilizador, 27/12/2026: «elimina a possibilidade de escolha do light skin, esquece isso»): saiu do menu;
    // fica sempre o escuro, e um «claro» gravado já não conta (Disposicao::deVar).
    menu.addSectionHeader (T ("BOTÕES ROTATIVOS"));
    menu.addItem (idDoBotao, T ("Botão de aparelho"), true, layout.potPedais != "arco");
    menu.addItem (idDoBotao + 1, T ("Anel com número"), true, layout.potPedais == "arco");
    // A língua (v0.49: só inglês): o menu só a oferece quando há outra em uso (nos testes).
    if (lingua::atual() == lingua::Lingua::pt)
    {
        menu.addSectionHeader (juce::String::fromUTF8 ("LÍNGUA / LANGUAGE"));
        for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
            menu.addItem (idDaLingua + (int) l, lingua::nome (l), true, lingua::atual() == l);
        juntaInterruptor (menu, idDosNomes, T ("Pedais e parâmetros em português"), lingua::nomesEmPortugues());
    }
    // (v1.29, pedido do utilizador) O universal; cada gaveta tem também o seu.
    menu.addSectionHeader (T ("BOTÕES À VISTA"));
    menu.addItem (idDosSimples, T ("Parâmetros simples"), true, layout.simples);
    menu.addItem (idDosSimples + 1, T ("Parâmetros completos"), true, ! layout.simples);
    // (v1.16, pedido do utilizador: «adiciona uma opção para que estes ajudantes possam ser ligados/desligados»)
    menu.addSectionHeader (T ("AJUDA"));
    juntaInterruptor (menu, idDasDicas, T ("Dicas ao parar o rato"), layout.dicas);
    menu.addSectionHeader (T ("MAIS"));
    if (audioSettingsAction != nullptr)
        menu.addItem (idDaPlaca, T ("Placa de som…"));
    if (estadoDaPlaca != nullptr)
        menu.addItem (idDaGuitarra, T ("Ligar a guitarra…"));
    menu.addItem (idDosVolumes, T ("Volume dos patches…"), ! concert);
    menu.addItem (idDoMidi, T ("Controladores MIDI…"));
    if (versaoNova)
        menu.addItem (idDaVersao, T ("Versão nova…"));
    else if (instalaAtualizacao != nullptr)
        menu.addItem (idDaProcura, T ("Procurar atualização"));
    // (v1.15) Só no programa: o código de beta tester, o feedback.
    if (contaBeta != nullptr)
        menu.addItem (idDoBeta, T ("Beta tester…"), true, contaBeta->ligado());
    resultado.menu = menu;
    resultado.escolhe = [this] (int escolha)
    {
        if (escolha >= idDoAmbiente && escolha < idDoAmbiente + (int) disposicao::ambientes().size())
            setAmbiente (disposicao::ambientes()[(size_t) (escolha - idDoAmbiente)].id);
        else if (escolha >= idDoFundo && escolha < idDoFundo + (int) disposicao::fundos().size())
            setFundo (disposicao::fundos()[(size_t) (escolha - idDoFundo)].id);
        else if (escolha == idDaLingua + (int) lingua::Lingua::pt || escolha == idDaLingua + (int) lingua::Lingua::en)
            setLanguage (escolha == idDaLingua ? lingua::Lingua::pt : lingua::Lingua::en);
        else if (escolha == idDosNomes)
            setNomesEmPortugues (! lingua::nomesEmPortugues());
        else if (escolha == idDaPoupanca || (escolha >= idDaQualidade && escolha < idDaQualidade + BactoneProcessor::numQualidades))
            menuDaQualidade().escolhe (escolha);
        else if (escolha == idDasDicas)
            setDicas (! layout.dicas);
        else if (escolha == idDosSimples || escolha == idDosSimples + 1)
            setSimples (escolha == idDosSimples);
        else if (escolha == idDoBotao || escolha == idDoBotao + 1)
        {
            const juce::String id (escolha == idDoBotao ? "aparelho" : "arco");
            setEstiloPot (true, id);
            setEstiloPot (false, id);
        }
        else if (escolha == idDaPlaca && audioSettingsAction != nullptr)
            audioSettingsAction();
        else if (escolha == idDaGuitarra)
            openChecklist();
        else if (escolha == idDaVersao)
            abreAtualizacao();
        else if (escolha == idDosVolumes)
            abreVolumes();
        else if (escolha == idDoMidi)
            openMidiPanel();
        else if (escolha == idDaProcura)
            procuraVersao();
        else if (escolha == idDoBeta)
            abreBeta();
    };
    return resultado;
}

// --- (v1.19) O outboard ---

void StageView::refreshOutboard()
{
    for (int u = 0; u < BactoneProcessor::numOutboards; ++u)
    {
        auto& unidade = *outboard[(size_t) u];
        const auto f = proc.getOutboardFile (u);
        unidade.locked = concert;
        unidade.set (f.getFileNameWithoutExtension(), f != juce::File(),
                     proc.params.getRawParameterValue (BactoneProcessor::outboardParam (u, "on"))->load() > 0.5f);
        unidade.refresh();
    }
}

std::vector<juce::File> StageView::capturasDoOutboard (int unidade) const
{
    std::vector<juce::File> lista;
    for (const auto& m : modelosDaBiblioteca())
        if (biblioteca::eOutboard (m))
            lista.push_back (m.ficheiro);
    // Sem nenhuma marcada na biblioteca: as que estão na pasta da que lá está (por ordem do nome).
    if (const auto atual = proc.getOutboardFile (unidade); lista.empty() && atual != juce::File())
    {
        auto irmas = atual.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.nam");
        irmas.sort();
        for (const auto& f : irmas)
            lista.push_back (f);
    }
    return lista;
}

// Carrega a captura e liga a unidade (como o pedal NAM).
static bool poeOutboard (BactoneProcessor& proc, int unidade, const juce::File& f, juce::String& erro)
{
    const bool vazia = proc.getOutboardFile (unidade) == juce::File();
    if (! proc.loadOutboard (unidade, f, erro))
        return false;
    // (v1.26) Numa unidade vazia entra com o Volume estável: ouve-se a cor do aparelho, e não o volume dele.
    if (auto* par = proc.params.getParameter (BactoneProcessor::outboardParam (unidade, "estavel")); par != nullptr && vazia && par->getValue() < 0.5f)
    {
        par->beginChangeGesture();
        par->setValueNotifyingHost (1.0f);
        par->endChangeGesture();
    }
    if (auto* par = proc.params.getParameter (BactoneProcessor::outboardParam (unidade, "on")); par != nullptr && par->getValue() < 0.5f)
    {
        par->beginChangeGesture();
        par->setValueNotifyingHost (1.0f);
        par->endChangeGesture();
    }
    return true;
}

void StageView::passoOutboard (int unidade, int dir)
{
    const auto lista = capturasDoOutboard (unidade);
    const int n = (int) lista.size();
    if (n == 0)
    {
        showMenu (outboardMenu (unidade), outboard[(size_t) juce::jlimit (0, BactoneProcessor::numOutboards - 1, unidade)].get());
        return;
    }
    const auto it = std::find (lista.begin(), lista.end(), proc.getOutboardFile (unidade));
    int i = it == lista.end() ? (dir > 0 ? -1 : n) : (int) (it - lista.begin());
    juce::StringArray erros;
    for (int tentativas = 0; tentativas < juce::jmin (n, 8); ++tentativas)
    {
        i = ((i + (dir > 0 ? 1 : -1)) % n + n) % n;
        juce::String erro;
        if (poeOutboard (proc, unidade, lista[(size_t) i], erro))
            break;
        erros.add (lista[(size_t) i].getFileNameWithoutExtension() + ": " + erro);
    }
    if (! erros.isEmpty())
        showErrors (erros);
}

StageView::Menu StageView::outboardMenu (int unidade)
{
    constexpr int nivelDoMenu = 50;   // 38 a 62: o nível em dB
    Menu resultado;
    const auto atual = proc.getOutboardFile (unidade);
    const auto lista = capturasDoOutboard (unidade);
    resultado.menu.addSectionHeader ("OUTBOARD " + juce::String (unidade + 1));
    resultado.menu.addItem (1, T ("Sem captura (som direto)"), atual != juce::File());
    // (v1.25) O Nível da unidade: na frente dela não cabe um terceiro botão com 44 px.
    {
        juce::PopupMenu niveis;
        const float agora = (proc.params.getRawParameterValue (BactoneProcessor::outboardParam (unidade, "level"))->load() - 5.0f) * 2.4f;
        for (int db = 12; db >= -12; db -= 2)
            niveis.addItem (nivelDoMenu + db, (db > 0 ? "+" : "") + juce::String (db) + " dB", true, std::abs (agora - (float) db) < 1.0f);
        resultado.menu.addSubMenu (T ("Nível"), niveis);
    }
    juntaInterruptor (resultado.menu, 2, T ("Volume estável"), proc.params.getRawParameterValue (BactoneProcessor::outboardParam (unidade, "estavel"))->load() > 0.5f);
    constexpr int primeira = 100, maximo = 60;
    for (int i = 0; i < juce::jmin (maximo, (int) lista.size()); ++i)
        resultado.menu.addItem (primeira + i, lista[(size_t) i].getFileNameWithoutExtension(), true, lista[(size_t) i] == atual);
    resultado.menu.addSectionHeader (T ("JUNTAR CAPTURAS"));
    resultado.menu.addItem (10, T ("Escolher um ficheiro .nam..."));
    resultado.menu.addItem (14, T ("Mais modelos gratuitos em tone3000.com..."));
    resultado.menu.addItem (11, T ("Abrir a pasta dos modelos"));
    resultado.escolhe = [this, unidade, lista] (int escolha)
    {
        if (escolha == 1)
            proc.clearOutboard (unidade);
        else if (escolha == 2)
        {
            const auto pid = BactoneProcessor::outboardParam (unidade, "estavel");
            setParam (pid.toRawUTF8(), proc.params.getRawParameterValue (pid)->load() > 0.5f ? 0.0f : 1.0f);
        }
        else if (escolha >= nivelDoMenu - 12 && escolha <= nivelDoMenu + 12)
            setParam (BactoneProcessor::outboardParam (unidade, "level").toRawUTF8(), 5.0f + (float) (escolha - nivelDoMenu) / 2.4f);
        else if (escolha == 14)
            abreTone3000();
        else if (escolha == 11)
        {
            namFolder.createDirectory();
            namFolder.startAsProcess();
        }
        else if (escolha >= primeira && escolha - primeira < (int) lista.size())
        {
            juce::String erro;
            if (! poeOutboard (proc, unidade, lista[(size_t) (escolha - primeira)], erro))
                showErrors (juce::StringArray (lista[(size_t) (escolha - primeira)].getFileName() + ": " + erro));
        }
        else if (escolha == 10)
        {
            juce::Component::SafePointer<StageView> eu (this);
            const auto pasta = proc.getOutboardFile (unidade) != juce::File() ? proc.getOutboardFile (unidade).getParentDirectory() : namFolder;
            escolheOutboard = std::make_unique<juce::FileChooser> (T ("Captura NAM de um aparelho de estúdio"), pasta, "*.nam");
            escolheOutboard->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                          [eu, unidade] (const juce::FileChooser& fc)
                                          {
                                              juce::String erro;
                                              if (eu != nullptr && fc.getResult() != juce::File() && ! poeOutboard (eu->proc, unidade, fc.getResult(), erro))
                                                  eu->showErrors (juce::StringArray (fc.getResult().getFileName() + ": " + erro));
                                          });
        }
    };
    return resultado;
}

StageView::Menu StageView::capturaMenu()
{
    Menu resultado;
    resultado.menu.addSectionHeader (T ("PEDAL NAM"));
    resultado.menu.addItem (1, T ("Sem modelo (som direto)"), proc.getCapturaOdFile() != juce::File());
    resultado.menu.addSectionHeader (T ("JUNTAR MODELOS"));
    resultado.menu.addItem (10, T ("Escolher um ficheiro .nam..."));
    resultado.menu.addItem (14, T ("Mais modelos gratuitos em tone3000.com..."));
    resultado.menu.addItem (11, T ("Abrir a pasta dos modelos"));
    resultado.escolhe = [this] (int escolha)
    {
        if (escolha == 1)
            proc.clearCapturaOd();
        else if (escolha == 14)
            abreTone3000();
        else if (escolha == 11)
        {
            namFolder.createDirectory();
            namFolder.startAsProcess();
        }
        else if (escolha == 10)
        {
            juce::Component::SafePointer<StageView> eu (this);
            escolheCaptura = std::make_unique<juce::FileChooser> (T ("Modelo NAM de um pedal"), namFolder, "*.nam");
            escolheCaptura->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [eu] (const juce::FileChooser& fc)
                                         {
                                             juce::String erro;
                                             if (eu != nullptr && fc.getResult() != juce::File() && ! poeCapturaOd (eu->proc, fc.getResult(), erro))
                                                 eu->showErrors (juce::StringArray (fc.getResult().getFileName() + ": " + erro));
                                         });
        }
    };
    return resultado;
}

void StageView::showAmpMenu (int amp)
{
    if (! concert && amp >= 0 && amp <= 2)
        showMenu (ampMenu (amp), &combo->modelChip);
}

void StageView::showCabMenu()
{
    if (! concert)
        showMenu (cabMenu(), &cab);
}

void StageView::showPresetMenu()
{
    openPanel ("PRESETS");
}

// --- Os patches (cabeçalho) ---

void StageView::passoPatch (int dir)
{
    const auto nomes = proc.presets.getNames();
    if (nomes.isEmpty())
        return;
    const int agora = nomes.indexOf (proc.presets.getCurrent());
    const int n = nomes.size();
    const int seguinte = agora < 0 ? (dir > 0 ? 0 : n - 1) : ((agora + dir) % n + n) % n;
    proc.presets.load (nomes[seguinte]);
}

// --- Os patches (v0.73) ---

void StageView::refrescaPatches()
{
    juce::StringArray nomes;
    for (int i = 0; i < BactoneProcessor::numPatches; ++i)
        nomes.add (proc.patchNome (i));
    filaPatches.set (nomes, proc.getPatchAtual());
}

void StageView::atualizaMarcaDoPatch()
{
    // (v1.08) Um patch chamado por fora (um botão MIDI) também acende o quadrado dele.
    if (filaPatches.getAtual() != proc.getPatchAtual())
        refrescaPatches();
    using Marca = FilaPatches::Marca;
    auto m = Marca::nenhuma;
    if (proc.getPatchAtual() >= 0)
    {
        if (proc.isPresetModified())
            m = concert ? Marca::ponto : Marca::gravar;
        else if (! concert && proc.podeDesfazerRegravacao() && juce::Time::getMillisecondCounter() - regravadoEm < 6000)
            m = Marca::desfazer;
    }
    filaPatches.setMarca (m);
}

void StageView::gravaNoLugar (int lugar)
{
    if (concert)
        return;
    // O nome que se sugere: o modelo NAM do canal e o número do lugar («Brit 59 · 3»).
    const int canal = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    juce::String modelo;
    const auto ficheiro = proc.getNamModelFile (canal);
    if (ficheiro != juce::File())
        modelo = biblioteca::nomeDoModelo (namFolder, ficheiro);
    else
        modelo = juce::String (canalNome[canal]).substring (0, 1) + juce::String (canalNome[canal]).substring (1).toLowerCase();
    const auto atual = proc.patchNome (lugar);
    const auto sugerido = atual.isNotEmpty() ? atual : modelo + juce::String::fromUTF8 (" · ") + juce::String (lugar + 1);
    if (gravarPatchSemPerguntar)
    {
        proc.savePatch (lugar, sugerido);
        refrescaPatches();
        return;
    }
    auto* janela = new juce::AlertWindow (T ("Gravar o patch"), T ("O nome do patch:"), juce::MessageBoxIconType::NoIcon, this);
    janela->addTextEditor ("nome", sugerido);
    janela->addButton (T ("Gravar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    janela->addButton (T ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<StageView> safe (this);
    janela->enterModalState (true, juce::ModalCallbackFunction::create ([safe, janela, lugar] (int r)
    {
        if (r == 1 && safe != nullptr)
        {
            safe->proc.savePatch (lugar, janela->getTextEditorContents ("nome"));
            safe->refrescaPatches();
        }
    }), true);
}

void StageView::menuDoPatch (int lugar)
{
    if (concert || proc.patchNome (lugar).isEmpty())
        return;
    Menu m;
    m.menu.addSectionHeader (proc.patchNome (lugar).toUpperCase());
    m.menu.addItem (1, T ("Mudar o nome"));
    m.menu.addItem (2, T ("Gravar por cima (o som de agora)"));
    m.menu.addItem (3, T ("Apagar"));
    m.menu.addSeparator();
    m.menu.addItem (6, T ("Volume dos patches…"));
    // (v0.85) Chamar este patch com um botão do controlador.
    const auto pid = BactoneProcessor::paramDoPatch (lugar);
    const auto midi = proc.describeMidiFor (pid);
    m.menu.addSeparator();
    m.menu.addItem (4, T ("MIDI learn: carrega num botão ou pad do controlador")
                         + (midi.isEmpty() ? juce::String() : "  (" + midi.joinIntoString (", ") + ")"));
    if (! midi.isEmpty())
        m.menu.addItem (5, T ("Esquecer o MIDI deste controlo"));
    m.escolhe = [this, lugar, pid] (int r)
    {
        if (r == 4)
        {
            proc.startMidiLearn (pid);
            return;
        }
        if (r == 5)
        {
            proc.forgetMidiFor (pid);
            return;
        }
        if (r == 6)
        {
            abreVolumes();
            return;
        }
        if (r == 1)
        {
            auto* janela = new juce::AlertWindow (T ("Mudar o nome"), T ("O nome do patch:"), juce::MessageBoxIconType::NoIcon, this);
            janela->addTextEditor ("nome", proc.patchNome (lugar));
            janela->addButton (T ("Mudar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            janela->addButton (T ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            juce::Component::SafePointer<StageView> safe (this);
            janela->enterModalState (true, juce::ModalCallbackFunction::create ([safe, janela, lugar] (int res)
            {
                if (res == 1 && safe != nullptr)
                {
                    safe->proc.renamePatch (lugar, janela->getTextEditorContents ("nome"));
                    safe->refrescaPatches();
                }
            }), true);
        }
        else if (r == 2)
        {
            proc.savePatch (lugar, proc.patchNome (lugar));
            refrescaPatches();
        }
        else if (r == 3)
        {
            proc.removePatch (lugar);
            refrescaPatches();
        }
    };
    showMenu (std::move (m), &filaPatches);
}

juce::String StageView::nomeSugerido() const
{
    // O modelo do canal escolhido (o nome dele, ou o canal) e os pedais ligados, pela ordem do som:
    // «Brit 59 · Overdrive + Delay». Até três pedais.
    const int canal = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    juce::String modelo;
    const auto ficheiro = proc.getNamModelFile (canal);
    if (ficheiro != juce::File())
        modelo = biblioteca::nomeDoModelo (namFolder, ficheiro);
    else
        modelo = juce::String (canalNome[canal]).substring (0, 1) + juce::String (canalNome[canal]).substring (1).toLowerCase();
    juce::StringArray ligados;
    for (int fila = 0; fila < 2; ++fila)
        for (const auto& id : proc.getNaFila (fila))
            if (const char* on = BactoneProcessor::pedalOnParam (id); on != nullptr && proc.params.getRawParameterValue (on)->load() > 0.5f)
                ligados.add (nomeBonito (id));
    juce::String nome = modelo.trim();
    if (! ligados.isEmpty())
    {
        juce::StringArray poucos;
        for (int i = 0; i < juce::jmin (3, ligados.size()); ++i)
            poucos.add (ligados[i]);
        nome << juce::String::fromUTF8 (" · ") << poucos.joinIntoString (" + ") << (ligados.size() > 3 ? juce::String::fromUTF8 (" +…") : juce::String());
    }
    // Sem os caracteres que os nomes de ficheiro não aceitam.
    return juce::File::createLegalFileName (nome).trim();
}

bool StageView::gravaPatch (const juce::String& nomePedido, bool substituir)
{
    auto nome = juce::File::createLegalFileName (nomePedido.trim()).trim();
    if (substituir)
        nome = proc.presets.getCurrent();
    if (nome.isEmpty())
        return false;
    if (! substituir)
    {
        // Gravar como novo nunca estraga outro: com um nome que já existe, junta-se um número.
        const auto nomes = proc.presets.getNames();
        const auto base = nome;
        for (int n = 2; nomes.contains (nome); ++n)
            nome = base + " " + juce::String (n);
    }
    const bool ok = proc.savePreset (nome);
    repaint();
    return ok;
}

void StageView::abreGravar()
{
    if (concert)
        return;
    closePanel();
    const auto atual = proc.presets.getCurrent();
    const bool doUtilizador = atual.isNotEmpty() && ! PresetManager::factoryNames().contains (atual);
    gravar = std::make_unique<GravarJanela> (nomeSugerido(), doUtilizador ? atual : juce::String());
    juce::Component::SafePointer<StageView> safe (this);
    gravar->onGravar = [safe] (const juce::String& nome, bool substituir)
    {
        if (safe == nullptr)
            return;
        safe->gravaPatch (nome, substituir);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->gravar.reset(); });
    };
    gravar->onFechar = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->gravar.reset(); }); };
    addAndMakeVisible (*gravar);
    gravar->setBounds (getLocalBounds());
    gravar->toFront (true);
    gravar->getNome().grabKeyboardFocus();
}

void StageView::atualizaBotaoDaVersao()
{
    // O site respondeu ao toque no botão: havendo versão nova, descarrega já (sem mais perguntas).
    if (procuraPedida && verificaVersao.pronto())
    {
        procuraPedida = false;
        if (verificaVersao.haNova())
            abreAtualizacao (true);
        else
        {
            avisoDaVersao = verificaVersao.ultima().numero > 0 ? T ("Já tens a última versão") : T ("Sem resposta do site");
            avisoDaVersaoAte = juce::Time::getMillisecondCounter() + 6000;
        }
    }
    versaoNova = verificaVersao.haNova();
    // v0.80: «Procurar atualização» passou para as Opções; no rodapé o botão só aparece com uma versão
    // nova à espera, enquanto procura ou com a resposta do site.
    const bool aviso = avisoDaVersao.isNotEmpty() && juce::Time::getMillisecondCounter() < avisoDaVersaoAte;
    const bool mostra = instalaAtualizacao != nullptr && ! concert && (versaoNova || procuraPedida || aviso);
    juce::String texto;
    if (versaoNova)
        texto = T ("Atualizar para a {v}").replace ("{v}", verificaVersao.ultima().versao) + juce::String::fromUTF8 (" ↓");
    else if (procuraPedida)
        texto = T ("A procurar…");
    else if (aviso)
        texto = avisoDaVersao;
    else   // (numa janela estreita o rodapé não tem lugar para o texto: fica só a seta, com a dica)
        texto = getWidth() >= 1200 ? T ("Procurar atualização") : getWidth() >= 1080 ? T ("Atualizar") : juce::String::fromUTF8 ("↓");
    if (mostra == updateButton.isVisible() && texto == updateButton.getButtonText() && updateButton.destaque == versaoNova)
        return;
    updateButton.setButtonText (texto);
    updateButton.destaque = versaoNova;
    updateButton.setVisible (mostra);
    resized();
    repaint();
}

void StageView::procuraVersao (bool vaiARede)
{
    if (verificaVersao.haNova())
    {
        abreAtualizacao (true);   // já se sabe que há: um toque e começa a descarregar
        return;
    }
    if (procuraPedida)
        return;
    procuraPedida = true;
    avisoDaVersao.clear();
    if (vaiARede)
        verificaVersao.procura();
    atualizaBotaoDaVersao();
}


// --- A lista dos patches ---

PresetPanel::PresetPanel (BactoneProcessor& p, bool palco) : proc (p), grande (palco)
{
    setOpaque (true);
    back.onClick = [this] { if (onClose != nullptr) onClose(); };
    renomear.onClick = [this] { pedeNome(); };
    apagar.onClick = [this] { pedeApagar(); };
    midi.onClick = [this] { if (onMidi != nullptr) onMidi(); };
    lista.setRowHeight (grande ? 78 : 46);
    lista.setColour (juce::ListBox::backgroundColourId, sup);
    lista.setColour (juce::ListBox::outlineColourId, borda);
    lista.setOutlineThickness (1);
    addAndMakeVisible (lista);
    procura.setFont (letra (20.0f, 600));
    procura.setTextToShowWhenEmpty (T ("Procurar…"), mut);
    procura.setColour (juce::TextEditor::backgroundColourId, fundo2);
    procura.setColour (juce::TextEditor::textColourId, tx2);
    procura.setColour (juce::TextEditor::outlineColourId, borda2);
    procura.setColour (juce::TextEditor::focusedOutlineColourId, ac);
    procura.onTextChange = [this] { filtra(); };
    procura.onReturnKey = [this]
    {
        for (int r = 0; r < numRows(); ++r)
            if (! rowIsHeader (r))
            {
                chooseRow (r, true);
                return;
            }
    };
    procura.onEscapeKey = [this] { if (onClose != nullptr) onClose(); };
    addAndMakeVisible (procura);
    for (auto* b : { &back, &renomear, &apagar, &midi })
    {
        b->feito = false;
        addAndMakeVisible (b);
    }
    if (grande)   // no Live mode só se escolhe: nada de mudar nomes nem apagar
        for (auto* b : { &renomear, &apagar, &midi })
            b->setVisible (false);
    filtra();
}

void PresetPanel::filtra()
{
    // Os do utilizador em cima, os de fábrica por baixo, cada grupo com o seu título. A procura
    // aceita todas as palavras, por qualquer ordem, sem maiúsculas.
    const auto nomes = proc.presets.getNames();
    const auto fabrica = PresetManager::factoryNames();
    juce::StringArray palavras;
    palavras.addTokens (procura.getText().toLowerCase(), " ", "");
    palavras.removeEmptyStrings();
    auto passa = [&] (const juce::String& n)
    {
        const auto t = (n + " " + lingua::nomeDePreset (n)).toLowerCase();
        for (const auto& w : palavras)
            if (! t.contains (w))
                return false;
        return true;
    };
    linhas.clear();
    for (const bool deFabrica : { false, true })
    {
        std::vector<Linha> grupo;
        for (const auto& n : nomes)
            if (fabrica.contains (n) == deFabrica && passa (n))
                grupo.push_back ({ n, deFabrica, false });
        if (grupo.empty())
            continue;
        linhas.push_back ({ deFabrica ? T ("DE FÁBRICA") : T ("OS MEUS PATCHES"), deFabrica, true });
        linhas.insert (linhas.end(), grupo.begin(), grupo.end());
    }
    lista.updateContent();
    lista.repaint();
    refresh();
}

void PresetPanel::setSearch (const juce::String& t)
{
    procura.setText (t, true);
    filtra();
}

juce::String PresetPanel::rowName (int row) const
{
    return row >= 0 && row < numRows() && ! linhas[(size_t) row].titulo ? linhas[(size_t) row].nome : juce::String();
}

bool PresetPanel::rowIsFactory (int row) const { return row >= 0 && row < numRows() && linhas[(size_t) row].fabrica; }
bool PresetPanel::rowIsHeader (int row) const { return row >= 0 && row < numRows() && linhas[(size_t) row].titulo; }

void PresetPanel::chooseRow (int row, bool fechar)
{
    const auto nome = rowName (row);
    if (nome.isEmpty())
        return;
    proc.presets.load (nome);
    refresh();
    if (fechar && onClose != nullptr)
        onClose();
}

bool PresetPanel::renameCurrent (const juce::String& novo)
{
    const auto atual = proc.presets.getCurrent();
    const auto nome = juce::File::createLegalFileName (novo.trim()).trim();
    if (atual.isEmpty() || PresetManager::factoryNames().contains (atual) || nome.isEmpty() || ! proc.presets.rename (atual, nome))
        return false;
    filtra();
    return true;
}

bool PresetPanel::deleteCurrent()
{
    const auto atual = proc.presets.getCurrent();
    if (atual.isEmpty() || PresetManager::factoryNames().contains (atual) || ! proc.presets.remove (atual))
        return false;
    filtra();
    return true;
}

void PresetPanel::pedeNome()
{
    const auto atual = proc.presets.getCurrent();
    if (atual.isEmpty() || PresetManager::factoryNames().contains (atual))
        return;
    auto* janela = new juce::AlertWindow (T ("Mudar o nome"), T ("O nome novo do patch:"), juce::MessageBoxIconType::NoIcon, this);
    janela->addTextEditor ("nome", atual);
    janela->addButton (T ("Mudar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    janela->addButton (T ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetPanel> safe (this);
    janela->enterModalState (true, juce::ModalCallbackFunction::create ([safe, janela] (int r)
    {
        if (r == 1 && safe != nullptr)
            safe->renameCurrent (janela->getTextEditorContents ("nome"));
    }), true);
}

void PresetPanel::pedeApagar()
{
    const auto atual = proc.presets.getCurrent();
    if (atual.isEmpty() || PresetManager::factoryNames().contains (atual))
        return;
    juce::Component::SafePointer<PresetPanel> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::QuestionIcon, T ("Apagar o patch"),
                                      T ("Apagar «{nome}»? Não se pode desfazer.").replace ("{nome}", atual), T ("Apagar"), T ("Cancelar"), this),
                                  [safe] (int r) { if (r == 1 && safe != nullptr) safe->deleteCurrent(); });
}

void PresetPanel::refresh()
{
    const auto atual = proc.presets.getCurrent();
    const bool doUtilizador = atual.isNotEmpty() && ! PresetManager::factoryNames().contains (atual);
    renomear.setEnabled (doUtilizador);
    apagar.setEnabled (doUtilizador);
    renomear.setAlpha (doUtilizador ? 1.0f : 0.4f);
    apagar.setAlpha (doUtilizador ? 1.0f : 0.4f);
    if (atual != mostrado)
    {
        mostrado = atual;
        lista.repaint();
        repaint();
    }
}

void PresetPanel::Modelo::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= panel.numRows())
        return;
    const auto& l = panel.linhas[(size_t) row];
    if (l.titulo)
    {
        g.setColour (mut);
        g.setFont (lbl (12.0f));
        g.drawText (l.nome, 16, 0, w - 32, h, juce::Justification::bottomLeft, false);
        return;
    }
    const bool atual = l.nome == panel.proc.presets.getCurrent();
    if (atual)   // v0.89: como no painel do lado (o fundo e o fio do destaque)
        grafite::linhaEscolhida (g, juce::Rectangle<float> (6.0f, 3.0f, (float) w - 12.0f, (float) h - 6.0f));
    g.setColour (atual ? tx2 : tx);
    g.setFont (letra (panel.grande ? 32.0f : 18.0f, 600));
    g.drawText (lingua::nomeDePreset (l.nome), 22, 0, w - 44, h, juce::Justification::centredLeft, true);
}

void PresetPanel::paint (juce::Graphics& g)
{
    g.fillAll (fundo);
    grafite::titulo (g, T ("PATCHES"), titleArea.toFloat());
}

void PresetPanel::resized()
{
    auto r = getLocalBounds().reduced (24);
    auto top = r.removeFromTop (64);
    back.setBounds (top.removeFromRight (150));
    top.removeFromRight (10);
    midi.setBounds (top.removeFromRight (190));
    top.removeFromRight (10);
    apagar.setBounds (top.removeFromRight (130));
    top.removeFromRight (10);
    renomear.setBounds (top.removeFromRight (190));
    titleArea = top;
    r.removeFromTop (14);
    procura.setBounds (r.removeFromTop (48));
    r.removeFromTop (12);
    lista.setBounds (r);
}

// --- Os controladores MIDI (v0.80) ---

MidiPanel::MidiPanel (BactoneProcessor& p) : proc (p)
{
    setOpaque (true);
    back.onClick = [this] { proc.cancelMidiLearn(); if (onClose != nullptr) onClose(); };
    esquecer.onClick = [this]
    {
        juce::Component::SafePointer<MidiPanel> safe (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::QuestionIcon, T ("Esquecer todo o MIDI"),
                                          T ("Desligar todos os comandos dos controladores MIDI?"), T ("Esquecer"), T ("Cancelar"), this),
                                      [safe] (int r) { if (r == 1 && safe != nullptr) { safe->proc.forgetAllMidi(); safe->lista.repaint(); } });
    };
    placa.onClick = [this] { if (onPlaca != nullptr) onPlaca(); };
    origem.onClick = [this]
    {
        juce::Component::SafePointer<MidiPanel> safe (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::QuestionIcon, T ("Repor de origem"),
                                          T ("Voltar aos CC e pads de origem? As ligações que fizeste saem."), T ("Repor os de origem"), T ("Cancelar"), this),
                                      [safe] (int r) { if (r == 1 && safe != nullptr) { safe->proc.reporMidiDeOrigem(); safe->filtra(); } });
    };
    lista.setRowHeight (44);
    lista.setColour (juce::ListBox::backgroundColourId, sup);
    lista.setColour (juce::ListBox::outlineColourId, borda);
    lista.setOutlineThickness (1);
    addAndMakeVisible (lista);
    procura.setFont (letra (20.0f, 600));
    procura.setTextToShowWhenEmpty (T ("Procurar…"), mut);
    procura.setColour (juce::TextEditor::backgroundColourId, fundo2);
    procura.setColour (juce::TextEditor::textColourId, tx2);
    procura.setColour (juce::TextEditor::outlineColourId, borda2);
    procura.setColour (juce::TextEditor::focusedOutlineColourId, ac);
    procura.onTextChange = [this] { filtra(); };
    procura.onEscapeKey = [this] { back.onClick(); };
    addAndMakeVisible (procura);
    for (auto* b : { &back, &esquecer, &origem, &placa })
    {
        b->feito = false;
        addAndMakeVisible (b);
    }
    filtra();
    startTimerHz (10);
}

void MidiPanel::filtra()
{
    // Todos os parâmetros que se podem automatizar, pelo nome na língua de agora; a procura aceita as
    // palavras por qualquer ordem, sem maiúsculas (e encontra também «CC 74» ou «Nota 36»).
    juce::StringArray palavras;
    palavras.addTokens (procura.getText().toLowerCase(), " ", "");
    palavras.removeEmptyStrings();
    linhas.clear();
    for (auto* param : proc.getParameters())
        if (auto* comId = dynamic_cast<juce::AudioProcessorParameterWithID*> (param); comId != nullptr && param->isAutomatable())
        {
            Linha l { comId->paramID, param->getName (60) };
            const auto t = (l.nome + " " + proc.describeMidiFor (l.id).joinIntoString (" ")).toLowerCase();
            bool passa = true;
            for (const auto& w : palavras)
                passa = passa && t.contains (w);
            if (passa)
                linhas.push_back (l);
        }
    lista.updateContent();
    lista.repaint();
}

void MidiPanel::setSearch (const juce::String& t)
{
    procura.setText (t, true);
    filtra();
}

juce::String MidiPanel::rowId (int row) const
{
    return row >= 0 && row < numRows() ? linhas[(size_t) row].id : juce::String();
}

juce::String MidiPanel::rowText (int row) const
{
    if (row < 0 || row >= numRows())
        return {};
    const auto& l = linhas[(size_t) row];
    const auto ligado = proc.describeMidiFor (l.id);
    return l.nome + " · " + (proc.getMidiLearnTarget() == l.id ? T ("À espera…") : ligado.isEmpty() ? juce::String::fromUTF8 ("—") : ligado.joinIntoString (", "));
}

void MidiPanel::clickRow (int row, bool noX)
{
    const auto id = rowId (row);
    if (id.isEmpty())
        return;
    if (noX && ! proc.describeMidiFor (id).isEmpty())
        proc.forgetMidiFor (id);
    else if (proc.getMidiLearnTarget() == id)
        proc.cancelMidiLearn();   // tocar outra vez desiste
    else if (! proc.describeMidiFor (id).isEmpty())
        abreEditor (id);          // já tem MIDI: o modo e os limites
    else
        proc.startMidiLearn (id);
    lista.repaint();
}

void MidiPanel::abreEditor (const juce::String& id)
{
    fechaEditor();
    editor = std::make_unique<Editor> (*this, id);
    addAndMakeVisible (*editor);
    editor->setBounds (getLocalBounds());
}

void MidiPanel::fechaEditor()
{
    if (editor == nullptr)
        return;
    // Não se apaga já: pode vir de um botão dele.
    auto* velho = editor.release();
    velho->setVisible (false);
    juce::MessageManager::callAsync ([velho] { delete velho; });
    lista.repaint();
}

void MidiPanel::mudaModoNoEditor (int linha, int modo)
{
    if (editor == nullptr || linha < 0 || linha >= (int) editor->linhas.size())
        return;
    auto l = editor->linhas[(size_t) linha]->lig;
    l.modo = modo;
    proc.setLigacaoMidi (l);
    editor->monta();
}

void MidiPanel::mudaLimitesNoEditor (int linha, float minimo, float maximo)
{
    if (editor == nullptr || linha < 0 || linha >= (int) editor->linhas.size())
        return;
    auto l = editor->linhas[(size_t) linha]->lig;
    l.minimo = minimo;
    l.maximo = maximo;
    proc.setLigacaoMidi (l);
    editor->linhas[(size_t) linha]->lig = l;
}

MidiPanel::Editor::Editor (MidiPanel& p, const juce::String& i) : panel (p), id (i)
{
    if (auto* param = panel.proc.params.getParameter (id))
        titulo = param->getName (60);
    outro.setButtonText (T ("＋ Aprender outro"));
    fechar.setButtonText (T ("Fechar"));
    outro.onClick = [this]
    {
        panel.proc.startMidiLearn (id, true);
        panel.fechaEditor();
    };
    fechar.onClick = [this] { panel.fechaEditor(); };
    for (auto* b : { &outro, &fechar })
        addAndMakeVisible (b);
    monta();
}

void MidiPanel::Editor::monta()
{
    // Uma linha por ligação: «CC 74», o modo, o mínimo e o máximo (só nos que os usam) e o ✕.
    linhas.clear();
    auto* param = panel.proc.params.getParameter (id);
    const auto todas = panel.proc.ligacoesDe (id);
    for (size_t k = 0; k < todas.size(); ++k)
    {
        auto l = std::make_unique<Linha>();
        l->lig = todas[k];
        const int n = (int) k;
        l->nome.setText ((l->lig.nota ? T ("Nota {n}").replace ("{n}", juce::String (l->lig.numero)) : "CC " + juce::String (l->lig.numero)),
                         juce::dontSendNotification);
        l->nome.setFont (letra (18.0f, 700));
        l->nome.setColour (juce::Label::textColourId, tx2);
        for (int m = 0; m < BactoneProcessor::numModosMidi; ++m)
            l->modo.addItem (BactoneProcessor::nomeDoModoMidi (m), m + 1);
        l->modo.setSelectedId (l->lig.modo + 1, juce::dontSendNotification);
        l->modo.onChange = [this, n] { const int m = linhas[(size_t) n]->modo.getSelectedId() - 1; juce::MessageManager::callAsync ([this, n, m] { panel.mudaModoNoEditor (n, m); }); };
        for (auto* sl : { &l->minimo, &l->maximo })
        {
            sl->setSliderStyle (juce::Slider::LinearHorizontal);
            sl->setRange (0.0, 1.0, 0.0);
            sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 90, 24);
            sl->setColour (juce::Slider::thumbColourId, ac);
            sl->setColour (juce::Slider::trackColourId, acf);
            sl->setColour (juce::Slider::textBoxTextColourId, tx2);
            if (param != nullptr)
                sl->textFromValueFunction = [param] (double v) { return param->getText ((float) v, 20) + " " + param->getLabel(); };
            sl->onValueChange = [this, n] { auto& li = *linhas[(size_t) n]; panel.mudaLimitesNoEditor (n, (float) li.minimo.getValue(), (float) li.maximo.getValue()); };
        }
        l->minimo.setValue (l->lig.minimo, juce::dontSendNotification);
        l->maximo.setValue (l->lig.maximo, juce::dontSendNotification);
        l->minimo.updateText();
        l->maximo.updateText();
        const auto lig = l->lig;
        l->tira.onClick = [this, lig] { juce::MessageManager::callAsync ([this, lig] { panel.proc.esqueceLigacaoMidi (lig.nota, lig.numero); monta(); if (linhas.empty()) panel.fechaEditor(); }); };
        for (juce::Component* c : std::initializer_list<juce::Component*> { &l->nome, &l->modo, &l->minimo, &l->maximo, &l->tira })
            addAndMakeVisible (c);
        linhas.push_back (std::move (l));
    }
    resized();
    repaint();
}

void MidiPanel::Editor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    g.setColour (fundo);
    g.fillRoundedRectangle (caixa.toFloat(), 12.0f);
    g.setColour (borda2);
    g.drawRoundedRectangle (caixa.toFloat(), 12.0f, 1.5f);
    grafite::titulo (g, titulo, caixa.reduced (24, 0).withHeight (64).withY (caixa.getY() + 8).toFloat());
    g.setColour (mut);
    g.setFont (letra (14.0f, 600));
    auto cab = caixa.reduced (24, 0).withY (caixa.getY() + 70).withHeight (20);
    g.drawText ("MIDI", cab.removeFromLeft (120), juce::Justification::centredLeft, false);
    g.drawText (T ("MODO"), cab.removeFromLeft (220), juce::Justification::centredLeft, false);
    const int w = (cab.getWidth() - 60) / 2;
    g.drawText (T ("MÍNIMO"), cab.removeFromLeft (w), juce::Justification::centredLeft, false);
    g.drawText (T ("MÁXIMO"), cab.removeFromLeft (w), juce::Justification::centredLeft, false);
}

void MidiPanel::Editor::resized()
{
    const int altura = 160 + (int) linhas.size() * 52;
    caixa = getLocalBounds().withSizeKeepingCentre (juce::jmin (900, getWidth() - 40), juce::jmin (altura, getHeight() - 40));
    auto r = caixa.reduced (24, 0).withTrimmedTop (96).withTrimmedBottom (16);
    auto baixo = r.removeFromBottom (44);
    fechar.setBounds (baixo.removeFromRight (140));
    baixo.removeFromRight (10);
    outro.setBounds (baixo.removeFromRight (220));
    for (auto& l : linhas)
    {
        auto f = r.removeFromTop (52).reduced (0, 6);
        l->nome.setBounds (f.removeFromLeft (120));
        l->modo.setBounds (f.removeFromLeft (210));
        f.removeFromLeft (10);
        l->tira.setBounds (f.removeFromRight (44));
        f.removeFromRight (16);
        const int w = f.getWidth() / 2;
        l->minimo.setBounds (f.removeFromLeft (w).reduced (4, 0));
        l->maximo.setBounds (f.reduced (4, 0));
    }
}

void MidiPanel::timerCallback()
{
    // A última mensagem do controlador, e a lista quando o aprender acaba.
    if (const int n = proc.contadorMidi(); n != contador)
    {
        contador = n;
        ultimaTexto = proc.ultimaMensagemMidi();
        lista.repaint();
    }
    juce::String info;
    if (entradas != nullptr)
    {
        const int e = entradas();
        info = e == 0 ? T ("Nenhum controlador MIDI ligado: liga-o por USB (ou escolhe-o em ENTRADAS MIDI).")
                      : T ("Controladores ligados: {n}").replace ("{n}", juce::String (e));
    }
    info << "   " << (ultimaTexto.isEmpty() ? T ("Ainda não chegou nenhuma mensagem.") : T ("Última mensagem: {m}").replace ("{m}", ultimaTexto));
    if (proc.getMidiLearnTarget().isNotEmpty())
        info << "   " << T ("Mexe num botão, fader ou pad do controlador.");
    if (info != infoTexto)
    {
        infoTexto = info;
        repaint (infoArea);
        lista.repaint();
    }
}

void MidiPanel::Modelo::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= panel.numRows())
        return;
    const auto& l = panel.linhas[(size_t) row];
    const bool aEsperar = panel.proc.getMidiLearnTarget() == l.id;
    const auto ligado = panel.proc.describeMidiFor (l.id);
    if (aEsperar)
    {
        g.setColour (acf);
        g.fillRoundedRectangle (juce::Rectangle<float> (6.0f, 3.0f, (float) w - 12.0f, (float) h - 6.0f), 8.0f);
        g.setColour (ac);
        g.drawRoundedRectangle (juce::Rectangle<float> (6.0f, 3.0f, (float) w - 12.0f, (float) h - 6.0f), 8.0f, 2.0f);
    }
    g.setColour (tx2);
    g.setFont (letra (18.0f, 700));
    g.drawText (l.nome, 22, 0, w / 2, h, juce::Justification::centredLeft, true);
    g.setFont (letra (17.0f, 600));
    g.setColour (aEsperar ? ac3 : ligado.isEmpty() ? mut : ac);
    juce::StringArray partes;
    for (const auto& lig : panel.proc.ligacoesDe (l.id))
        partes.add ((lig.nota ? T ("Nota {n}").replace ("{n}", juce::String (lig.numero)) : "CC " + juce::String (lig.numero))
                    + (lig.modo != BactoneProcessor::midiAuto ? " (" + BactoneProcessor::nomeDoModoMidi (lig.modo).toLowerCase() + ")" : juce::String()));
    const auto texto = aEsperar ? T ("À espera…") : ligado.isEmpty() ? T ("Tocar para aprender") : partes.joinIntoString (", ");
    g.drawText (texto, w / 2, 0, w / 2 - 80, h, juce::Justification::centredRight, true);
    if (! ligado.isEmpty())
    {
        g.setColour (mut);
        g.setFont (letra (20.0f, 700));
        g.drawText (juce::String::fromUTF8 ("✕"), w - 70, 0, 50, h, juce::Justification::centred, false);
    }
}

void MidiPanel::paint (juce::Graphics& g)
{
    g.fillAll (fundo);
    grafite::titulo (g, T ("CONTROLADORES MIDI"), titleArea.toFloat());
    g.setColour (mut);
    g.setFont (letra (16.0f, 600));
    g.drawFittedText (infoTexto, infoArea, juce::Justification::centredLeft, 2);
}

void MidiPanel::resized()
{
    auto r = getLocalBounds().reduced (24);
    auto top = r.removeFromTop (64);
    back.setBounds (top.removeFromRight (150));
    top.removeFromRight (10);
    esquecer.setBounds (top.removeFromRight (200));
    top.removeFromRight (10);
    origem.setBounds (top.removeFromRight (220));
    top.removeFromRight (10);
    placa.setVisible (onPlaca != nullptr);
    if (onPlaca != nullptr)
    {
        placa.setBounds (top.removeFromRight (200));
        top.removeFromRight (10);
    }
    titleArea = top;
    infoArea = r.removeFromTop (40);
    r.removeFromTop (6);
    procura.setBounds (r.removeFromTop (48));
    r.removeFromTop (12);
    lista.setBounds (r);
    if (editor != nullptr)
        editor->setBounds (getLocalBounds());
}

// --- Os patches ao mesmo volume (v1.07) ---

JanelaVolumes::JanelaVolumes (BactoneProcessor& p, std::vector<volumepatches::Copia>& c, juce::File f) : proc (p), copias (c), di (std::move (f))
{
    if (! di.existsAsFile())
        di = juce::File();
    contam.fill (true);
    for (int i = 0; i < volumepatches::num; ++i)
        if (const auto n = proc.patchNome (i); n.isNotEmpty())
        {
            lugares.push_back (i);
            nomes.add (n);
        }
    setWantsKeyboardFocus (true);
    igualar.destaque = true;
    igualar.onClick = [this] { iguala(); };
    repor.onClick = [this] { repoe(); };
    fechar.onClick = [this] { if (onFechar != nullptr) onFechar(); };
    guitarra.feito = true;
    guitarra.onClick = [this] { if (onEscolherGuitarra != nullptr && medidor == nullptr) onEscolherGuitarra (&guitarra); };
    for (auto* b : { &igualar, &repor, &fechar, &guitarra })
        addAndMakeVisible (b);
    comeca();
}

void JanelaVolumes::setGuitarra (const juce::File& f)
{
    di = f.existsAsFile() ? f : juce::File();
    igualado = false;
    comeca();
}

void JanelaVolumes::comeca()
{
    medidas = {};
    if (! lugares.empty())
    {
        medidor = std::make_unique<volumepatches::Medidor> (proc, di);
        startTimer (15);
    }
    atualizaBotoes();
    repaint();
}

void JanelaVolumes::timerCallback()
{
    if (medidor == nullptr)
    {
        stopTimer();
        return;
    }
    medidor->passo (12.0);   // (a interface continua a responder)
    recebe();
}

void JanelaVolumes::recebe()
{
    medidas = medidor->medidas();
    if (medidor->acabou())
    {
        medidor.reset();
        stopTimer();
        atualizaBotoes();
    }
    repaint (caixa);
}

void JanelaVolumes::mede()
{
    while (medidor != nullptr)
    {
        if (! medidor->passo (1000.0))
            juce::Thread::sleep (5);
        recebe();
    }
}

void JanelaVolumes::iguala()
{
    if (medidor != nullptr)
        return;
    // Um Igualar a seguir a outro: o Repor volta ao que estava antes do primeiro.
    auto novas = volumepatches::aplica (proc, volumepatches::acertos (medidas, contam));
    for (auto& n : novas)
    {
        bool junta = false;
        for (auto& c : copias)
            if (c.lugar == n.lugar && c.depois == n.antes)
            {
                c.depois = n.depois;
                junta = true;
            }
        if (! junta)
        {
            copias.erase (std::remove_if (copias.begin(), copias.end(), [&n] (const auto& c) { return c.lugar == n.lugar; }), copias.end());
            copias.push_back (n);
        }
    }
    igualado = true;
    comeca();   // volta a medir: o que se vê é o que ficou
}

void JanelaVolumes::repoe()
{
    if (medidor != nullptr || copias.empty())
        return;
    volumepatches::repoe (proc, copias);
    copias.clear();
    igualado = false;
    comeca();
}

void JanelaVolumes::setConta (int lugar, bool sim)
{
    contam[(size_t) lugar] = sim;
    atualizaBotoes();
    repaint();
}

double JanelaVolumes::diferenca (int lugar) const
{
    return medidas[(size_t) lugar].db - volumepatches::alvo (medidas, contam);
}

void JanelaVolumes::atualizaBotoes()
{
    const auto d = volumepatches::acertos (medidas, contam);
    const bool ha = medidor == nullptr && std::any_of (d.begin(), d.end(), [] (float v) { return std::abs (v) >= 0.3f; });
    guitarra.setButtonText (T ("Guitarra") + ": " + (di == juce::File() ? T ("a do Tonedraw") : di.getFileNameWithoutExtension()));
    for (auto [b, sim] : { std::pair<BarButton*, bool> { &igualar, ha }, { &repor, medidor == nullptr && ! copias.empty() }, { &guitarra, medidor == nullptr } })
    {
        b->setEnabled (sim);
        b->setAlpha (sim ? 1.0f : 0.4f);
    }
}

juce::Rectangle<float> JanelaVolumes::linha (int i) const
{
    return caixa.reduced (24, 0).withTop (caixa.getY() + 96 + i * 40).withHeight (36).toFloat();
}

void JanelaVolumes::resized()
{
    const int n = juce::jmax (1, (int) lugares.size());
    caixa = getLocalBounds().withSizeKeepingCentre (juce::jmin (680, getWidth() - 40), 96 + n * 40 + 78);
    auto r = caixa.reduced (24).removeFromBottom (38);
    igualar.setBounds (r.removeFromLeft (juce::jmax (150, igualar.larguraPara())));
    r.removeFromLeft (10);
    repor.setBounds (r.removeFromLeft (juce::jmax (110, repor.larguraPara())));
    fechar.setBounds (r.removeFromRight (110));
    const int w = juce::jmin (caixa.getWidth() / 2, juce::jmax (210, guitarra.larguraPara()));
    guitarra.setBounds (caixa.getRight() - 24 - w, caixa.getY() + 16, w, 32);
}

void JanelaVolumes::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    desenhaCartao (g, caixa.toFloat(), 12.0f);
    auto topo = caixa.reduced (24, 0);
    g.setColour (tx2);
    g.setFont (letra (22.0f, 600));
    g.drawText (T ("Volume dos patches"), topo.withTop (caixa.getY() + 18).withHeight (30), juce::Justification::centredLeft, false);
    // O que se passa: a medir, como ficou, ou o que os botões fazem.
    {
        juce::String frase;
        if (lugares.empty())
            frase = T ("Ainda não há patches gravados.");
        else if (medidor != nullptr)
            frase = T ("A medir o volume de cada patch…");
        else
        {
            double maior = 0.0;
            for (const int l : lugares)
                if (conta (l) && medidas[(size_t) l].soa())
                    maior = juce::jmax (maior, std::abs (diferenca (l)));
            frase = maior < 0.5 ? T (igualado ? "Feito. Estes patches têm agora o mesmo volume." : "Os patches já têm o mesmo volume.")
                                : T ("Toca num patch para o deixar como está, por exemplo um solo mais alto.");
        }
        g.setColour (mut);
        g.setFont (letra (14.0f, 600));
        g.drawFittedText (frase, topo.withTop (caixa.getY() + 50).withHeight (22), juce::Justification::centredLeft, 1, 0.8f);
        if (medidor != nullptr)
        {
            const auto barra = topo.withTop (caixa.getY() + 80).withHeight (4).toFloat();
            g.setColour (trk);
            g.fillRoundedRectangle (barra, 2.0f);
            g.setColour (ac);
            g.fillRoundedRectangle (barra.withWidth (barra.getWidth() * medidor->progresso()), 2.0f);
        }
    }
    const double meio = volumepatches::alvo (medidas, contam);
    for (int i = 0; i < (int) lugares.size(); ++i)
    {
        const int l = lugares[(size_t) i];
        const auto& m = medidas[(size_t) l];
        const bool sim = conta (l);
        auto r = linha (i);
        g.setColour (up);
        g.fillRoundedRectangle (r, 6.0f);
        r.reduce (12.0f, 0.0f);
        // O visto: conta ou fica como está.
        const auto caixinha = r.removeFromLeft (18.0f).withSizeKeepingCentre (18.0f, 18.0f);
        g.setColour (sim ? ac : borda2);
        if (sim)
        {
            g.fillRoundedRectangle (caixinha, 4.0f);
            juce::Path v;
            v.startNewSubPath (caixinha.getX() + 4.5f, caixinha.getCentreY() + 0.5f);
            v.lineTo (caixinha.getX() + 7.8f, caixinha.getBottom() - 5.2f);
            v.lineTo (caixinha.getRight() - 4.2f, caixinha.getY() + 5.4f);
            g.setColour (juce::Colours::white);
            g.strokePath (v, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
            g.drawRoundedRectangle (caixinha.reduced (0.75f), 4.0f, 1.5f);
        r.removeFromLeft (12.0f);
        g.setColour (sim ? tx2 : mut);
        g.setFont (letra (16.0f, 600));
        g.drawFittedText (juce::String (l + 1) + "   " + nomes[i], r.removeFromLeft (r.getWidth() * 0.38f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        // Quanto acima ou abaixo dos outros.
        const auto valor = r.removeFromRight (86.0f);
        const auto barra = r.reduced (12.0f, 0.0f).withSizeKeepingCentre (r.getWidth() - 24.0f, 6.0f);
        g.setColour (trk);
        g.fillRoundedRectangle (barra, 3.0f);
        g.setColour (mut);
        g.fillRect (juce::Rectangle<float> (barra.getCentreX() - 0.75f, barra.getY() - 5.0f, 1.5f, 16.0f));
        juce::String texto;
        g.setFont (letra (14.0f, 700));
        if (! m.medido)
            texto = medidor != nullptr ? juce::String::fromUTF8 ("…") : juce::String::fromUTF8 ("—");
        else if (! m.soa())
            texto = T ("sem som");
        else
        {
            const double d = m.db - meio;
            const bool igual = std::abs (d) < 0.5;
            if (! igual)
            {
                const float x = barra.getCentreX() + (float) juce::jlimit (-1.0, 1.0, d / 12.0) * barra.getWidth() * 0.5f;
                g.setColour (sim ? ac : mut);
                g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (x, barra.getCentreX()), barra.getY(),
                                                                                    juce::jmax (x, barra.getCentreX()), barra.getBottom()), 3.0f);
            }
            texto = igual ? T ("igual") : (d > 0.0 ? "+" : juce::String::fromUTF8 ("−")) + juce::String (std::abs (d), 1) + " dB";
        }
        g.setColour (sim ? tx2 : mut);
        g.drawFittedText (texto, valor.toNearestInt(), juce::Justification::centredRight, 1, 0.8f);
    }
}

void JanelaVolumes::mouseUp (const juce::MouseEvent& e)
{
    if (! caixa.contains (e.getPosition()))   // um toque fora da caixa fecha-a
    {
        if (onFechar != nullptr)
            onFechar();
        return;
    }
    for (int i = 0; i < (int) lugares.size(); ++i)
        if (linha (i).contains (e.position))
            setConta (lugares[(size_t) i], ! conta (lugares[(size_t) i]));
}

bool JanelaVolumes::keyPressed (const juce::KeyPress& k)
{
    if (k != juce::KeyPress::escapeKey)
        return false;
    if (onFechar != nullptr)
        onFechar();
    return true;
}

void StageView::poeGuitarraDaMedida (const juce::File& f)
{
    if (f != juce::File() && volumepatches::leGuitarra (f, 48000.0).empty())
    {
        showErrors (juce::StringArray (f.getFileName() + ": " + T ("não deu para usar esta gravação (é preciso um ficheiro de som com 2 segundos ou mais, só com a guitarra)")));
        return;
    }
    layout.guitarraDaMedida = f.getFullPathName();
    layout.grava (layoutFile);
    if (janelaVolumes != nullptr)
    {
        janelaVolumes->setGuitarra (f);
        janelaVolumes->resized();
    }
}

StageView::Menu StageView::menuDaGuitarra()
{
    Menu m;
    const auto ultima = volumepatches::ultimaDi (Recorder::defaultFolder());
    const juce::File agora = janelaVolumes != nullptr ? janelaVolumes->getGuitarra() : juce::File();
    m.menu.addSectionHeader (T ("MEDIR COM"));
    m.menu.addItem (1, T ("A guitarra do Tonedraw"), true, agora == juce::File());
    m.menu.addItem (2, ultima == juce::File() ? T ("A tua última gravação (faz uma em Gravar DI)") : T ("A tua última gravação") + "   (" + ultima.getFileNameWithoutExtension() + ")",
                    ultima != juce::File(), ultima != juce::File() && agora == ultima);
    m.menu.addItem (3, T ("Escolher um ficheiro…"));
    m.escolhe = [this, ultima] (int r)
    {
        if (r == 1)
            poeGuitarraDaMedida ({});
        else if (r == 2)
            poeGuitarraDaMedida (ultima);
        else if (r == 3)
        {
            chooser = std::make_unique<juce::FileChooser> (T ("Escolher a gravação da guitarra"), Recorder::defaultFolder(), "*.wav;*.aif;*.aiff;*.flac");
            juce::Component::SafePointer<StageView> safe (this);
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult().existsAsFile())
                    safe->poeGuitarraDaMedida (fc.getResult());
            });
        }
    };
    return m;
}

void StageView::abreVolumes()
{
    if (concert)
        return;
    closePanel();
    janelaVolumes = std::make_unique<JanelaVolumes> (proc, copiasDosVolumes, juce::File::isAbsolutePath (layout.guitarraDaMedida) ? juce::File (layout.guitarraDaMedida) : juce::File());
    janelaVolumes->onEscolherGuitarra = [this] (juce::Component* c) { showMenu (menuDaGuitarra(), c); };
    juce::Component::SafePointer<StageView> safe (this);
    janelaVolumes->onFechar = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->janelaVolumes.reset(); }); };
    addAndMakeVisible (*janelaVolumes);
    janelaVolumes->setBounds (getLocalBounds());
    janelaVolumes->toFront (true);
}

// --- A caixa de gravar um patch ---

GravarJanela::GravarJanela (juce::String sugerido, juce::String atual) : substituirAtual (std::move (atual))
{
    nome.setFont (letra (20.0f, 600));
    nome.setText (sugerido, false);
    nome.setColour (juce::TextEditor::backgroundColourId, fundo2);
    nome.setColour (juce::TextEditor::textColourId, tx2);
    nome.setColour (juce::TextEditor::outlineColourId, borda2);
    nome.setColour (juce::TextEditor::focusedOutlineColourId, ac);
    nome.setColour (juce::TextEditor::highlightColourId, ac.withAlpha (0.35f));
    nome.setSelectAllWhenFocused (true);
    nome.onReturnKey = [this] { gravaComoNovo(); };
    nome.onEscapeKey = [this] { if (onFechar != nullptr) onFechar(); };
    nome.addKeyListener (this);
    addAndMakeVisible (nome);
    novo.destaque = true;
    novo.onClick = [this] { gravaComoNovo(); };
    substituir.feito = true;
    substituir.setButtonText (T ("Substituir «{nome}»").replace ("{nome}", lingua::nomeDePreset (substituirAtual)));
    substituir.onClick = [this] { if (onGravar != nullptr) onGravar (substituirAtual, true); };
    cancelar.onClick = [this] { if (onFechar != nullptr) onFechar(); };
    addAndMakeVisible (novo);
    addChildComponent (substituir);
    substituir.setVisible (substituirAtual.isNotEmpty());
    addAndMakeVisible (cancelar);
}

GravarJanela::~GravarJanela()
{
    nome.removeKeyListener (this);
}

void GravarJanela::gravaComoNovo()
{
    if (nome.getText().trim().isNotEmpty() && onGravar != nullptr)
        onGravar (nome.getText().trim(), false);
}

bool GravarJanela::keyPressed (const juce::KeyPress& k, juce::Component*)
{
    if (k == juce::KeyPress::escapeKey)
    {
        if (onFechar != nullptr)
            onFechar();
        return true;
    }
    return false;
}

void GravarJanela::visibilityChanged()
{
    if (isShowing())
        nome.grabKeyboardFocus();
}

void GravarJanela::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    desenhaCartao (g, caixa.toFloat(), 12.0f);
    g.setColour (tx2);
    g.setFont (letra (22.0f, 600));
    g.drawText (misto (T ("GRAVAR O PATCH")), caixa.reduced (24, 0).withTop (caixa.getY() + 18).withHeight (30), juce::Justification::centredLeft, false);
    g.setColour (mut);
    g.setFont (lbl (11.0f));
    g.drawText (T ("NOME (FICAM OS MODELOS, AS IR, OS PEDAIS E A ORDEM)"), caixa.reduced (24, 0).withTop (caixa.getY() + 56).withHeight (16),
                juce::Justification::centredLeft, true);
}

void GravarJanela::resized()
{
    const int w = juce::jmin (620, getWidth() - 40);
    caixa = getLocalBounds().withSizeKeepingCentre (w, 210);
    auto r = caixa.reduced (24);
    r.removeFromTop (54);
    nome.setBounds (r.removeFromTop (46));
    r.removeFromTop (18);
    auto botoes = r.removeFromTop (38);
    novo.setBounds (botoes.removeFromLeft (juce::jmax (160, novo.larguraPara())));
    botoes.removeFromLeft (10);
    if (substituir.isVisible())
        substituir.setBounds (botoes.removeFromLeft (juce::jmin (botoes.getWidth() - 130, juce::jmax (180, substituir.larguraPara()))));
    cancelar.setBounds (botoes.removeFromRight (110));
}

void GravarJanela::mouseUp (const juce::MouseEvent& e)
{
    // Um toque fora da caixa fecha-a.
    if (! caixa.contains (e.getPosition()) && onFechar != nullptr)
        onFechar();
}


void StageView::octaverKey (int key, bool pressedNow)
{
    if (key < 0 || key > 2)
        return;
    static const char* const ids[] = { "oct_on", "oct_cut_on", "oct_up_on" };
    const char* id = ids[key];
    auto ligado = [this] (const char* p) { return proc.params.getRawParameterValue (p)->load() > 0.5f; };
    // Soam enquanto se segura a tecla (v0.50: o Trinco das oitavas saiu); ao largar, voltam ao que estavam.
    if (pressedNow)
    {
        octaverBefore[(size_t) key] = ligado (id);
        setParam (id, 1.0f);
    }
    else
        setParam (id, octaverBefore[(size_t) key] ? 1.0f : 0.0f);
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

// --- Modelos NAM e IR: as listas, a importação e o arrastar de ficheiros ---

namespace
{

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

// --- A lista dos modelos NAM (ecrã inteiro) ---

NamPanel::NamPanel (BactoneProcessor& p, juce::File pastaNam, int canal)
    : proc (p), pasta (std::move (pastaNam)), amp (juce::jlimit (0, captura, canal))
{
    // Pinta o ecrã todo (fillAll): opaco, o Palco por baixo não se volta a pintar a cada
    // repintura do painel (passar o rato, rolar a lista, os medidores do Palco).
    setOpaque (true);
    inicial = doAlvo();
    auto lista = biblioteca::modelosNam (pasta);
    if (amp == captura)   // só os pedais
        lista.erase (std::remove_if (lista.begin(), lista.end(), [] (const biblioteca::Modelo& m) { return ! biblioteca::ePedal (m); }), lista.end());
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
    modelosList.setRowHeight (58);
    modelosList.setColour (juce::ListBox::backgroundColourId, surface);
    modelosList.setColour (juce::ListBox::outlineColourId, line);
    modelosList.setOutlineThickness (1);
    modelosList.addKeyListener (this);
    addAndMakeVisible (modelosList);
    for (auto* b : { &back, &mais })
        addAndMakeVisible (b);
    for (int i = 0; i < 4; ++i)
    {
        auto& b = filtroBotoes[i];
        b.feito = true;   // CLEAN, CRUNCH e LEAD ficam iguais nas duas línguas
        if (i == 3)
            b.setText (T ("Pedais").toUpperCase());
        b.onClick = [this, i] { pastaEscolhida = 0; setFilter (filtro == i ? -1 : i); };
        addAndMakeVisible (b);
    }
    // (v1.05) Os favoritos e os últimos usados estavam na barra da esquerda, que saiu a pedido do utilizador.
    listaBotoes[0].setText (T (juce::String::fromUTF8 ("★ Favoritos")).toUpperCase());
    listaBotoes[1].setText (T (juce::String::fromUTF8 ("Últimos usados")).toUpperCase());
    for (int i = 0; i < 2; ++i)
    {
        auto& b = listaBotoes[i];
        b.feito = true;
        b.onClick = [this, i]
        {
            pastaEscolhida = pastaEscolhida == i + 1 ? 0 : i + 1;
            setFilter (-1);
        };
        addAndMakeVisible (b);
    }
    // Abre no filtro do canal (Clean, Crunch ou Lead), se houver modelos dele.
    filtro = -1;
    for (const auto& m : modelos)
        if (amp != captura && ! biblioteca::ePedal (m) && m.categoria == (amp == 0 ? biblioteca::Categoria::limpo : amp == 1 ? biblioteca::Categoria::crunch
                                                                                               : biblioteca::Categoria::distorcido))
        {
            filtro = amp;
            break;
        }
    for (int i = 0; i < 4; ++i)
        filtroBotoes[i].aceso = filtro == i;

    // Abre em "Todos", com o modelo de agora à vista (filtra seleciona-o).
    modelosList.addMouseListener (&toqueLongo, true);
    filtra();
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
                          "Clean", "Crunch", "Lead", "Pastas" };
    for (const auto& ps : pastas)
        n.add (ps.joinIntoString (" / "));
    return n;
}

void NamPanel::setFilter (int qual)
{
    filtro = juce::jlimit (-1, 3, qual);
    for (int i = 0; i < 4; ++i)
    {
        filtroBotoes[i].aceso = filtro == i;
        filtroBotoes[i].repaint();
    }
    filtra();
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
    }
    else
    {
        pastaEscolhida = index;
        if (index >= linhasFixas)
            pastasAbertas = true;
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
}

void pedeNomeNam (juce::Component* dono, const juce::File& pasta, const juce::File& modelo,
                  const juce::String& nomeAtual, std::function<void()> depois)
{
    auto* janela = new juce::AlertWindow (T ("Mudar o nome"), T ("O nome novo do modelo (vazio volta ao original):"),
                                          juce::MessageBoxIconType::NoIcon, dono);
    janela->addTextEditor ("nome", nomeAtual);
    janela->addButton (T ("Mudar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    janela->addButton (T ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    janela->enterModalState (true, juce::ModalCallbackFunction::create ([janela, pasta, modelo, depois] (int r)
    {
        if (r != 1)
            return;
        biblioteca::escolheNome (pasta, modelo, janela->getTextEditorContents ("nome"));
        if (depois != nullptr)
            depois();
    }), true);
}

juce::PopupMenu NamPanel::menuDaLinha (int row) const
{
    if (row < 0 || row >= (int) visiveis.size())
        return {};
    using biblioteca::Categoria;
    const auto& m = modelos[(size_t) visiveis[(size_t) row]];
    juce::PopupMenu menu;
    menu.addSectionHeader (m.nome);
    // (21/12/2026, pedido do utilizador) Mudar o nome no programa (o .nam não muda).
    menu.addItem (10, T ("Mudar o nome"));
    menu.addItem (11, T ("Voltar ao nome original"), m.nome != m.nomeOriginal);
    menu.addSeparator();
    menu.addSectionHeader (T ("CATEGORIA"));
    menu.addItem (1, T ("Automático ({categoria})").replace ("{categoria}", biblioteca::nomeCategoria (biblioteca::categoriaAutomatica (m))),
                  true, ! m.categoriaEscolhida);
    for (const auto c : { Categoria::limpo, Categoria::crunch, Categoria::distorcido })
        menu.addItem ((int) c + 1, biblioteca::nomeCategoria (c), true, m.categoriaEscolhida && m.categoria == c);
    return menu;
}

void NamPanel::categoryMenu (int row)
{
    if (row < 0 || row >= (int) visiveis.size())
        return;
    auto menu = menuDaLinha (row);
    const auto& m = modelos[(size_t) visiveis[(size_t) row]];
    const auto ficheiro = m.ficheiro;
    const auto nome = m.nome;
    juce::Component::SafePointer<NamPanel> safe (this);
    menu.setLookAndFeel (aspetoDosMenus (*this));
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, ficheiro, nome] (int escolha)
    {
        if (safe == nullptr || escolha <= 0)
            return;
        if (escolha >= 10)
        {
            auto depois = [safe, ficheiro]
            {
                if (safe == nullptr)
                    return;
                const auto proprio = biblioteca::nomeProprio (safe->pasta, ficheiro);
                for (auto& mm : safe->modelos)
                    if (mm.ficheiro == ficheiro)
                        mm.nome = proprio.isNotEmpty() ? proprio : mm.nomeOriginal;
                safe->filtra();
                if (auto* palco = safe->findParentComponentOfClass<StageView>())
                    palco->esqueceNomesNam();
            };
            if (escolha == 11)
            {
                biblioteca::escolheNome (safe->pasta, ficheiro, {});
                depois();
            }
            else
                pedeNomeNam (safe.getComponent(), safe->pasta, ficheiro, nome, depois);
            return;
        }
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
    // O filtro por botão: os pedais à parte; CLEAN, CRUNCH e LEAD só os amps dessa categoria.
    auto passaFiltro = [this] (const biblioteca::Modelo& m)
    {
        if (filtro < 0)
            return true;
        if (filtro == 3)
            return biblioteca::ePedal (m);
        const auto c = filtro == 0 ? biblioteca::Categoria::limpo : filtro == 1 ? biblioteca::Categoria::crunch : biblioteca::Categoria::distorcido;
        return ! biblioteca::ePedal (m) && m.categoria == c;
    };
    const auto texto = procura.getText().trim();
    visiveis.clear();
    auto naLista = [] (const juce::Array<juce::File>& l, const juce::File& f) { return l.contains (f); };
    std::vector<int> ordemLista;   // favoritos e últimos: pela ordem dessas listas
    if (pastaEscolhida == 1 || pastaEscolhida == 2)
    {
        const auto& l = pastaEscolhida == 1 ? favoritos : recentes;
        for (const auto& f : l)
            for (size_t k = 0; k < modelos.size(); ++k)
                if (modelos[k].ficheiro == f && passaFiltro (modelos[k]))
                    ordemLista.push_back ((int) k);
    }
    else
        for (size_t k = 0; k < modelos.size(); ++k)
        {
            const auto& m = modelos[k];
            if (const auto c = categoriaDaLinha (pastaEscolhida); c != biblioteca::Categoria::automatica && m.categoria != c)
                continue;
            if (! passaFiltro (m))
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
    for (int i = 0; i < 2; ++i)
    {
        listaBotoes[i].aceso = pastaEscolhida == i + 1;
        listaBotoes[i].repaint();
    }
    const auto atual = doAlvo();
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
    if (doAlvo() != f)
    {
        juce::String erro;
        if (! (amp == captura ? poeCapturaOd (proc, f, erro) : proc.loadNamModel (amp, f, erro)))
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
    const auto atual = doAlvo();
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

juce::File NamPanel::doAlvo() const
{
    return amp == captura ? proc.getCapturaOdFile() : proc.getNamModelFile (amp);
}

int NamPanel::fonte() const
{
    return doAlvo() != juce::File() ? 1 : 2;
}

void NamPanel::refresh()
{
    const auto atual = doAlvo();
    if (atual != mostrado)
    {
        mostrado = atual;
        modelosList.repaint();
        repaint();
    }
}

void NamPanel::Modelos::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= panel.numRows())
        return;
    const auto& m = panel.modelos[(size_t) panel.visiveis[(size_t) row]];
    const bool tocar = m.ficheiro == panel.doAlvo();
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (6.0f, 3.0f);
    // v0.89 (Grafite): o que está a tocar com o fundo e o fio do destaque, não verde.
    if (tocar)
        grafite::linhaEscolhida (g, r);
    else
    {
        g.setColour (selected ? colours::up2 : colours::up);
        g.fillRoundedRectangle (r, 6.0f);
    }
    // A estrela, à direita: tocar nela junta ou tira dos favoritos.
    auto estrela = r.removeFromRight (r.getHeight());
    const bool fav = panel.favoritos.contains (m.ficheiro);
    g.setColour (fav ? colours::ac : muted.withAlpha (0.5f));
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
        g.setColour (corCat.withAlpha (0.16f));
        g.fillRoundedRectangle (etiqueta, 5.0f);
        g.setColour (corCat.withAlpha (0.55f));
        g.drawRoundedRectangle (etiqueta.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (legivel (corCat, up.overlaidWith (corCat.withAlpha (0.16f))));
        g.setFont (fonte);
        g.drawText (nomeCat, etiqueta, juce::Justification::centred);
    }
    // Os A2 (v0.65): o Full e o Lite no mesmo ficheiro; a etiqueta diz qual toca (o menu escolhe).
    if (m.a2)
    {
        const auto nomeA2 = panel.proc.getNamA2Lite() ? juce::String ("A2 LITE") : juce::String ("A2 FULL");
        const auto fonte = mono (11.0f);
        const float largura = juce::GlyphArrangement::getStringWidth (fonte, nomeA2) + 16.0f;
        auto etiqueta = r.removeFromRight (largura + 6.0f).withTrimmedRight (6.0f).withSizeKeepingCentre (largura, 20.0f);
        g.setColour (muted.withAlpha (0.7f));
        g.drawRoundedRectangle (etiqueta.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (fg);
        g.setFont (fonte);
        g.drawText (nomeA2, etiqueta, juce::Justification::centred);
    }

    auto texto = r.reduced (14.0f, 6.0f);
    const auto linhaNome = texto.removeFromTop (texto.getHeight() * 0.58f);
    g.setColour (tocar ? colours::tx2 : colours::tx);
    g.setFont (letra (19.0f, 600));
    g.drawFittedText (m.nome, linhaNome.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    // A qualidade da captura (v0.65) à frente: é o que ajuda a escolher entre modelos parecidos.
    juce::String info = biblioteca::qualidadeCaptura (m.esr);
    if (! m.pastas.isEmpty())
        info << (info.isEmpty() ? "" : "  ·  ") << m.pastas.joinIntoString (" / ");
    if (m.detalhe.isNotEmpty() && ! m.pastas.contains (m.detalhe))   // "ENGL · ENGL" não
        info << (info.isEmpty() ? "" : "  ·  ") << m.detalhe;
    g.setColour (muted);
    g.setFont (letra (12.5f, 600));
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
    const juce::String canal = amp == 0 ? "Clean" : amp == 1 ? "Crunch" : "Lead";
    if (amp == captura)
        grafite::titulo (g, misto (T ("PEDAL NAM")), titleArea.toFloat());
    else
        grafite::titulo (g, misto (T ("AMP DO {canal}").replace ("{canal}", "#")).replace ("#", canal), titleArea.toFloat());
    // O que está a tocar.
    {
        juce::String agora;
        if (fonte() == 1)
        {
            // O nome da lista (o dos metadados), se o modelo está na biblioteca; senão o do ficheiro.
            const auto ficheiro = doAlvo();
            juce::String nome = ficheiro.getFileNameWithoutExtension();
            for (const auto& m : modelos)
                if (m.ficheiro == ficheiro)
                    nome = m.nome;
            agora = T ("A tocar: o modelo NAM «{m}»").replace ("{m}", nome);
        }
        else if (amp == captura)
            agora = T ("Sem modelo. Escolhe um pedal da lista");
        else
            agora = T ("A tocar: a guitarra direta, sem amp. Escolhe um modelo NAM da lista");
        g.setColour (fg);
        g.setFont (letra (17.0f, 700));
        g.drawFittedText (agora, agoraArea, juce::Justification::centredLeft, 1, 0.8f);
    }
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
    top.removeFromRight (16);
    titleArea = top;
    // O que está a tocar (uma linha). Tirar o amp está em MAIS OPÇÕES (v1.05: saíram os botões MODELO NAM e SEM AMP).
    r.removeFromTop (6);
    agoraArea = r.removeFromTop (26);
    r.removeFromTop (4);
    procura.setBounds (r.removeFromTop (48));
    r.removeFromTop (8);
    filtrosArea = r.removeFromTop (juce::jmin (52, juce::jmax (40, r.getHeight() / 12)));
    {
        auto f = filtrosArea;
        // (na captura do Overdrive são todos pedais: só os favoritos e os últimos usados)
        const int largura = (f.getWidth() - 5 * 8) / 6;
        for (auto* b : { &filtroBotoes[0], &filtroBotoes[1], &filtroBotoes[2], &filtroBotoes[3], &listaBotoes[0], &listaBotoes[1] })
        {
            const bool doAmp = b != &listaBotoes[0] && b != &listaBotoes[1];
            b->setVisible (! doAmp || amp != captura);
            if (! b->isVisible())
                continue;
            b->setBounds (f.removeFromLeft (largura));
            f.removeFromLeft (8);
        }
    }
    r.removeFromTop (6);
    countArea = r.removeFromTop (20);
    r.removeFromTop (6);
    modelosList.setBounds (r);
}

// --- A lista das IR da coluna (ecrã inteiro, v0.60) ---

namespace
{
    constexpr int linhasFixasIr = 3;   // Todas, Favoritas, Últimas usadas; depois as pastas

    // «4x12» pelo nome do ficheiro ou pelas duas pastas acima dele. Sem abrir o ficheiro (o
    // coluna::daIr lê os metadados do WAV): a biblioteca pode ter milhares de IR.
    juce::String formatoPeloNome (const juce::File& f)
    {
        if (const auto a = coluna::doTexto (f.getFileNameWithoutExtension()); a.sabido)
            return coluna::formato (a);
        auto pasta = f.getParentDirectory();
        for (int i = 0; i < 2 && pasta != juce::File(); ++i, pasta = pasta.getParentDirectory())
            if (const auto a = coluna::doTexto (pasta.getFileName()); a.sabido)
                return coluna::formato (a);
        return {};
    }
}

IrPanel::IrPanel (BactoneProcessor& p, juce::File pastaIr, int canal)
    : proc (p), pasta (std::move (pastaIr)), amp (juce::jlimit (0, 2, canal))
{
    setOpaque (true);   // pinta o ecrã todo, como a lista dos modelos
    inicial = proc.getImpulseResponseFile (amp);
    for (const auto& f : biblioteca::irs (pasta))
    {
        Ir ir { f, biblioteca::pastasParaMostrar (f, pasta), formatoPeloNome (f), biblioteca::nomeParaMostrar (pasta, f) };
        // Cada pasta (e as de cima dela) uma vez, pela ordem em que aparecem.
        for (int d = 1; d <= ir.pastas.size(); ++d)
        {
            juce::StringArray prefixo;
            for (int j = 0; j < d; ++j)
                prefixo.add (ir.pastas[j]);
            if (std::find (pastas.begin(), pastas.end(), prefixo) == pastas.end())
                pastas.push_back (prefixo);
        }
        irs.push_back (std::move (ir));
    }
    // Os botões dos formatos: os que há mais na biblioteca (até quatro), do mais pequeno ao maior.
    {
        std::map<juce::String, int> conta;
        for (const auto& ir : irs)
            if (ir.formato.isNotEmpty())
                ++conta[ir.formato];
        std::vector<std::pair<int, juce::String>> porConta;
        for (const auto& [nome, n] : conta)
            porConta.push_back ({ n, nome });
        std::stable_sort (porConta.begin(), porConta.end(), [] (const auto& a, const auto& b) { return a.first > b.first; });
        for (size_t i = 0; i < porConta.size() && i < (size_t) maxFormatos; ++i)
            formatos.add (porConta[i].second);
        formatos.sortNatural();
    }
    favoritos = biblioteca::leLista (pasta, ".favoritos");
    recentes = biblioteca::leLista (pasta, ".recentes");

    back.onClick = [this] { fecha(); };
    mais.onClick = [this] { if (onMoreOptions != nullptr) onMoreOptions (&mais); };
    procura.setFont (juce::FontOptions (22.0f));
    procura.setTextToShowWhenEmpty (T ("Procurar: nome ou pasta (ex.: 4x12, 57)"), muted);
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
    linhasList.setRowHeight (58);
    linhasList.setColour (juce::ListBox::backgroundColourId, surface);
    linhasList.setColour (juce::ListBox::outlineColourId, line);
    linhasList.setOutlineThickness (1);
    linhasList.addKeyListener (this);
    addAndMakeVisible (linhasList);
    for (auto* b : { &back, &mais })
        addAndMakeVisible (b);
    for (int i = 0; i < formatos.size(); ++i)
    {
        auto& b = formatoBotoes[i];
        b.feito = true;
        b.setText (formatos[i]);
        b.onClick = [this, i] { pastaEscolhida = 0; setFormato (filtro == i ? -1 : i); };
        addAndMakeVisible (b);
    }
    listaBotoes[0].setText (T (juce::String::fromUTF8 ("★ Favoritas")).toUpperCase());
    listaBotoes[1].setText (T (juce::String::fromUTF8 ("Últimas usadas")).toUpperCase());
    for (int i = 0; i < 2; ++i)
    {
        auto& b = listaBotoes[i];
        b.feito = true;
        b.onClick = [this, i]
        {
            pastaEscolhida = pastaEscolhida == i + 1 ? 0 : i + 1;
            setFormato (-1);
        };
        addAndMakeVisible (b);
    }
    filtra();
}

void IrPanel::setFormato (int qual)
{
    filtro = qual >= 0 && qual < formatos.size() ? qual : -1;
    filtra();
}

void IrPanel::visibilityChanged()
{
    if (isShowing())
        procura.grabKeyboardFocus();   // escrever logo filtra
}

juce::StringArray IrPanel::folderNames() const
{
    juce::StringArray nomes { "Todas", juce::String::fromUTF8 ("★ Favoritas"), juce::String::fromUTF8 ("Últimas usadas") };
    for (const auto& ps : pastas)
        nomes.add (ps.joinIntoString (" / "));
    return nomes;
}

void IrPanel::selectFolder (int index)
{
    if (index < 0 || index >= linhasFixasIr + (int) pastas.size())
        return;
    pastaEscolhida = index;
    filtro = -1;
    filtra();
}

void IrPanel::setSearch (const juce::String& texto)
{
    procura.setText (texto, false);
    filtra();
}

int IrPanel::numRows() const
{
    return (int) visiveis.size();
}

juce::File IrPanel::rowFile (int row) const
{
    return row >= 0 && row < (int) visiveis.size() ? irs[(size_t) visiveis[(size_t) row]].ficheiro : juce::File();
}

juce::String IrPanel::rowName (int row) const
{
    return row >= 0 && row < (int) visiveis.size() ? irs[(size_t) visiveis[(size_t) row]].nome : juce::String();
}

int IrPanel::rowAtual() const
{
    const auto atual = proc.getImpulseResponseFile (amp);
    if (atual != juce::File())
        for (size_t r = 0; r < visiveis.size(); ++r)
            if (irs[(size_t) visiveis[r]].ficheiro == atual)
                return (int) r;
    return -1;
}

void IrPanel::filtra()
{
    const auto texto = procura.getText().trim();
    visiveis.clear();
    std::vector<int> ordem;   // favoritas e últimas: pela ordem dessas listas
    if (pastaEscolhida == 1 || pastaEscolhida == 2)
    {
        for (const auto& f : (pastaEscolhida == 1 ? favoritos : recentes))
            for (size_t k = 0; k < irs.size(); ++k)
                if (irs[k].ficheiro == f)
                    ordem.push_back ((int) k);
    }
    else
        for (size_t k = 0; k < irs.size(); ++k)
        {
            if (pastaEscolhida >= linhasFixasIr)
            {
                const auto& ps = pastas[(size_t) (pastaEscolhida - linhasFixasIr)];
                const auto& dela = irs[k].pastas;
                bool dentro = dela.size() >= ps.size();
                for (int j = 0; j < ps.size() && dentro; ++j)
                    dentro = dela[j] == ps[j];
                if (! dentro)
                    continue;
            }
            ordem.push_back ((int) k);
        }
    for (const int k : ordem)
        if (filtro >= 0 && irs[(size_t) k].formato != formatos[filtro])
            continue;
        else if (texto.isEmpty() || biblioteca::procuraIr (irs[(size_t) k].ficheiro, irs[(size_t) k].pastas, texto, irs[(size_t) k].nome))
            visiveis.push_back (k);
    linhasList.updateContent();
    linhasList.repaint();
    for (int i = 0; i < maxFormatos; ++i)
        formatoBotoes[i].aceso = filtro == i;
    for (int i = 0; i < 2; ++i)
        listaBotoes[i].aceso = pastaEscolhida == i + 1;
    for (auto* b : { &formatoBotoes[0], &formatoBotoes[1], &formatoBotoes[2], &formatoBotoes[3], &listaBotoes[0], &listaBotoes[1] })
        b->repaint();
    if (const int r = rowAtual(); r >= 0)
    {
        linhasList.selectRow (r, false, true);
        linhasList.scrollToEnsureRowIsOnscreen (r);
    }
    else
        linhasList.deselectAllRows();
    repaint (countArea);
}

void IrPanel::chooseRow (int row, bool fechar)
{
    if (row < 0 || row >= numRows())
        return;
    if (onIr == nullptr || ! onIr (rowFile (row)))
        return;   // não deu para ler a IR (o Palco já o disse)
    linhasList.selectRow (row, false, true);
    linhasList.repaint();
    repaint();
    if (fechar)
        fecha();
}

void IrPanel::toggleFavourite (int row)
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
    linhasList.repaint();
}

void IrPanel::fecha()
{
    // A escolhida vai para as últimas usadas (só essa: as que se ouviram de passagem não).
    const auto atual = proc.getImpulseResponseFile (amp);
    if (atual != juce::File() && atual != inicial)
        biblioteca::juntaRecente (pasta, atual);
    if (onClose != nullptr)
        onClose();
}

bool IrPanel::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
    {
        const int n = numRows();
        if (n == 0)
            return true;
        const int sel = linhasList.getSelectedRow();
        const int novo = sel < 0 ? (key == juce::KeyPress::downKey ? 0 : n - 1)
                                 : juce::jlimit (0, n - 1, sel + (key == juce::KeyPress::downKey ? 1 : -1));
        chooseRow (novo, false);
        linhasList.scrollToEnsureRowIsOnscreen (novo);
        return true;
    }
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::escapeKey)
    {
        fecha();
        return true;
    }
    return false;
}

void IrPanel::refresh()
{
    // A coluna do canal pode ter mudado por fora (o pedal da coluna, um preset, «a mesma nos três»).
    const auto agora = proc.getImpulseResponseFile (amp).getFullPathName();
    if (agora != mostrado)
    {
        mostrado = agora;
        linhasList.repaint();
        repaint();
        if (const int r = rowAtual(); r >= 0)
            linhasList.selectRow (r, false, true);
        else
            linhasList.deselectAllRows();
    }
}

void IrPanel::Linhas::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (row < 0 || row >= panel.numRows())
        return;
    const bool tocar = row == panel.rowAtual();
    auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (6.0f, 3.0f);
    if (tocar)   // v0.89: o fundo e o fio do destaque, não verde
        grafite::linhaEscolhida (g, r);
    else
    {
        g.setColour (selected ? colours::up2 : colours::up);
        g.fillRoundedRectangle (r, 6.0f);
    }
    juce::String formato, info;
    {
        const auto& ir = panel.irs[(size_t) panel.visiveis[(size_t) row]];
        formato = ir.formato;
        info = ir.pastas.joinIntoString (" / ");
        // A estrela, à direita: tocar nela junta ou tira das favoritas.
        auto estrela = r.removeFromRight (r.getHeight());
        const bool fav = panel.favoritos.contains (ir.ficheiro);
        g.setColour (fav ? colours::ac : muted.withAlpha (0.5f));
        g.setFont (juce::FontOptions (26.0f));
        g.drawText (fav ? juce::String::fromUTF8 ("★") : juce::String::fromUTF8 ("☆"), estrela, juce::Justification::centred);
    }
    // O formato da coluna (4x12, 2x12...), se o nome ou as pastas o disserem: uma etiqueta pequena.
    if (formato.isNotEmpty())
    {
        const auto fonte = mono (11.0f);
        const float largura = juce::GlyphArrangement::getStringWidth (fonte, formato) + 16.0f;
        auto etiqueta = r.removeFromRight (largura + 6.0f).withTrimmedRight (6.0f).withSizeKeepingCentre (largura, 20.0f);
        g.setColour (fg.withAlpha (0.08f));
        g.fillRoundedRectangle (etiqueta, 5.0f);
        g.setColour (muted.withAlpha (0.7f));
        g.drawRoundedRectangle (etiqueta.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (fg.withAlpha (0.85f));
        g.setFont (fonte);
        g.drawText (formato, etiqueta, juce::Justification::centred);
    }
    auto texto = r.reduced (14.0f, 6.0f);
    const auto linhaNome = info.isEmpty() ? texto : texto.removeFromTop (texto.getHeight() * 0.58f);
    g.setColour (tocar ? colours::tx2 : colours::tx);
    g.setFont (letra (19.0f, 600));
    g.drawFittedText (panel.rowName (row), linhaNome.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    if (info.isNotEmpty())
    {
        g.setColour (muted);
        g.setFont (letra (12.5f, 600));
        g.drawFittedText (info, texto.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
}

void IrPanel::Linhas::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    // A estrela (a parte da direita, um quadrado da altura da linha) muda a favorita; o resto carrega.
    const int h = panel.linhasList.getRowHeight();
    if (e.x > panel.linhasList.getVisibleRowWidth() - h)
        panel.toggleFavourite (row);
    else
        panel.chooseRow (row, false);
}

void IrPanel::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    const juce::String canal (canalNome[amp]);
    grafite::titulo (g, misto (T ("COLUNA DO {canal}").replace ("{canal}", "#")).replace ("#", misto (canal)), titleArea.toFloat());
    // O que está a tocar (ou porque não se ouve).
    {
        juce::String agora;
        const auto ir = proc.getImpulseResponseFile (amp);
        if (proc.params.getRawParameterValue ("cab")->load() < 0.5f)
            agora = T ("A cabine está desligada nos três canais: escolher uma coluna liga-a");
        else if (proc.getNamModelFile (amp) == juce::File())
            agora = T ("O {canal} não tem modelo: a guitarra passa direta, sem IR").replace ("{canal}", canal);
        else if (proc.cabinetSkipped (amp))
            agora = T ("O modelo do {canal} já traz a cabine: a IR está desligada. Escolher uma liga-a na mesma").replace ("{canal}", canal);
        else if (ir != juce::File())
            agora = T ("A tocar: a IR «{n}»").replace ("{n}", biblioteca::nomeParaMostrar (pasta, ir));
        else
            agora = T ("O {canal} está sem coluna. Escolhe uma IR da lista").replace ("{canal}", canal);
        g.setColour (fg);
        g.setFont (letra (17.0f, 700));
        g.drawFittedText (agora, agoraArea, juce::Justification::centredLeft, 1, 0.8f);
    }
    g.setColour (muted);
    g.setFont (mono (12.0f));
    juce::String c;
    if (irs.empty())
        c = T ("Ainda não há IR: em MAIS OPÇÕES, importa ficheiros .wav ou descarrega IR gratuitas");
    else
        c << T ("{n} de {total} IR").replace ("{n}", juce::String (numRows())).replace ("{total}", juce::String ((int) irs.size()))
          << juce::String::fromUTF8 ("  ·  ") << T ("toque: ouvir  ·  duplo toque ou Enter: ficar  ·  ↑ ↓ andar  ·  ☆ favorita");
    g.drawText (c, countArea, juce::Justification::centredLeft, true);
}

void IrPanel::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (juce::jmin (80, juce::jmax (56, r.getHeight() / 9)));
    back.setBounds (top.removeFromLeft (160));
    top.removeFromLeft (16);
    mais.setBounds (top.removeFromRight (juce::jmin (220, top.getWidth() / 4)));
    top.removeFromRight (16);
    titleArea = top;
    r.removeFromTop (6);
    agoraArea = r.removeFromTop (26);
    r.removeFromTop (4);
    procura.setBounds (r.removeFromTop (48));
    r.removeFromTop (8);
    {
        // A fila dos filtros, como a dos amps: os formatos que houver, as favoritas e as últimas usadas.
        auto f = r.removeFromTop (juce::jmin (52, juce::jmax (40, r.getHeight() / 12)));
        const int largura = (f.getWidth() - 5 * 8) / 6;
        auto poe = [&] (ActionTile& b)
        {
            b.setBounds (f.removeFromLeft (largura));
            f.removeFromLeft (8);
        };
        for (int i = 0; i < formatos.size(); ++i)
            poe (formatoBotoes[i]);
        for (auto& b : listaBotoes)
            poe (b);
    }
    r.removeFromTop (6);
    countArea = r.removeFromTop (20);
    r.removeFromTop (6);
    linhasList.setBounds (r);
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
        case NamAcao::pastaAnterior:    stepNamFolder (amp, -1); break;
        case NamAcao::anterior:         stepNamModel (amp, -1); break;
        case NamAcao::seguinte:         stepNamModel (amp, 1); break;
        case NamAcao::pastaSeguinte:    stepNamFolder (amp, 1); break;
        case NamAcao::marcar:           toggleNamFavourite (amp); break;
        case NamAcao::favoritoSeguinte: stepNamFavourite (amp, 1); break;
        case NamAcao::trocar:           swapNamPrevious (amp); break;
        default: break;
    }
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

void StageView::passoCaptura (int dir)
{
    // Como as setas do amp, só pelos pedais (sem modelo, › vai ao primeiro e ‹ ao último).
    std::vector<juce::File> lista;
    for (const auto& m : modelosDaBiblioteca())
        if (biblioteca::ePedal (m))
            lista.push_back (m.ficheiro);
    const int n = (int) lista.size();
    if (n == 0)
    {
        openNamPanel (NamPanel::captura);
        return;
    }
    const auto it = std::find (lista.begin(), lista.end(), proc.getCapturaOdFile());
    int i = it == lista.end() ? (dir > 0 ? -1 : n) : (int) (it - lista.begin());
    juce::StringArray erros;
    for (int tentativas = 0; tentativas < juce::jmin (n, 8); ++tentativas)
    {
        i = ((i + (dir > 0 ? 1 : -1)) % n + n) % n;
        juce::String erro;
        if (poeCapturaOd (proc, lista[(size_t) i], erro))
            break;
        erros.add (lista[(size_t) i].getFileNameWithoutExtension() + ": " + erro);
    }
    if (! erros.isEmpty())
        showErrors (erros);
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

// 'soOpcoes' (v1.05): o do botão MAIS OPÇÕES da lista dos modelos. Curto e por grupos, sem repetir a lista que está por trás
// (os favoritos, os últimos usados, a procura e os modelos).
StageView::Menu StageView::ampMenu (int amp, bool soOpcoes)
{
    esqueceBiblioteca();   // a lista abre-se sempre com o que está no disco
    using biblioteca::Cabine;
    Menu resultado;
    if (amp < 0 || amp > 2)
        return resultado;
    const auto modelos = biblioteca::modelosNam (namFolder);
    proc.setNamNivelTipico (biblioteca::nivelTipico (modelos));
    const auto atual = proc.getNamModelFile (amp);

    juce::PopupMenu menu;
    // O valor de agora à direita, a cinzento (no menu curto); no comprido, no texto.
    auto junta = [&menu, soOpcoes] (const juce::String& nome, const juce::String& valor, const juce::String& comprido, const juce::PopupMenu& sub)
    {
        juce::PopupMenu::Item item (soOpcoes ? nome : comprido);
        item.subMenu = std::make_unique<juce::PopupMenu> (sub);
        if (soOpcoes)
            item.shortcutKeyDescription = valor;
        menu.addItem (std::move (item));
    };
    menu.addSectionHeader (T ("AMP DO {canal}").replace ("{canal}", canalNome[amp]));
    menu.addItem (1, T ("Sem modelo (som direto)"), true, atual == juce::File());

    auto juntaCabine = [&]
    {
        if (atual == juce::File())
            return;
        biblioteca::Modelo m;
        juce::String erro;
        biblioteca::leNam (atual, m, erro);
        juce::PopupMenu cabine;
        cabine.addItem (20, T ("Já tem cabine (a IR do canal não se aplica)"), true,
                        m.escolhida && m.cabine == Cabine::incluida);
        cabine.addItem (21, T ("Precisa de cabine"), true, m.escolhida && m.cabine == Cabine::precisa);
        cabine.addItem (22, T ("O que o ficheiro diz: {isto}").replace ("{isto}", etiquetaCabine (biblioteca::cabineDoTipo (m.tipo))), true, ! m.escolhida);
        junta (T ("Este modelo tem cabine?"), etiquetaCabine (m.cabine), T ("Este modelo tem cabine?"), cabine);
    };
    const auto favoritos = biblioteca::leLista (namFolder, ".favoritos");
    const auto recentes = biblioteca::leLista (namFolder, ".recentes");
    if (soOpcoes)
        juntaCabine();
    else
    {
        // No topo, os favoritos e os últimos usados; depois a pesquisa. Com uma biblioteca grande,
        // escolher pela árvore das pastas cansa.
        auto nomeDe = [&] (const juce::File& f)
        {
            for (const auto& m : modelos)
                if (m.ficheiro == f)
                    return m.nome + (m.pastas.isEmpty() ? juce::String() : "   (" + m.pastas.joinIntoString (" / ") + ")");
            return f.getFileNameWithoutExtension();
        };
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
        // (v1.12) «Só as melhores capturas»: ficam as ótimas e as boas (ESR abaixo de 0,035) e o modelo que está a tocar. A escolha fica
        // guardada na pasta dos modelos (um ficheiro vazio, como as listas dos favoritos).
        const bool soMelhores = namFolder.getChildFile (".so-melhores").existsAsFile();
        int comNota = 0, escondidos = 0;
        for (const auto& m : modelos)
            comNota += biblioteca::notaCaptura (m.esr) >= 0 ? 1 : 0;
        if (comNota > 0)
            menu.addItem (16, T ("Só as melhores capturas (ótimas e boas)"), true, soMelhores);
        Arvore arvore;
        for (size_t k = 0; k < modelos.size(); ++k)
        {
            const int nota = biblioteca::notaCaptura (modelos[k].esr);
            if (soMelhores && comNota > 0 && (nota < 0 || nota > 1) && modelos[k].ficheiro != atual)
            {
                ++escondidos;
                continue;
            }
            arvore.junta (modelos[k].pastas, (int) k);
        }
        if (escondidos > 0)
            menu.addItem (17, T ("Escondidos: {n} (capturas mais fracas ou sem nota)").replace ("{n}", juce::String (escondidos)), false, false);
        const bool atualNaLista = arvore.enche (menu, 100,
            [&] (int k)
            {
                const auto& m = modelos[(size_t) k];
                const auto qualidade = biblioteca::qualidadeCaptura (m.esr);
                return m.nome + (m.a2 ? "   [A2]" : "") + "   -   " + etiquetaCabine (m.cabine)
                       + (m.detalhe.isNotEmpty() ? "   (" + m.detalhe + ")" : juce::String())
                       + (qualidade.isNotEmpty() ? "   -   " + qualidade : juce::String());
            },
            [&] (int k) { return modelos[(size_t) k].ficheiro == atual; });
        if (atual != juce::File() && ! atualNaLista)
            menu.addItem (2, atual.getFileNameWithoutExtension() + "   " + T ("(noutra pasta)"), true, true);
        if (modelos.empty())
            menu.addItem (3, T ("Ainda não há modelos: importa ficheiros .nam ou arrasta-os para a janela"), false, false);
    }
    if (soOpcoes)
        menu.addSectionHeader (T ("JUNTAR MODELOS"));
    else
        menu.addSeparator();
    menu.addItem (10, T ("Importar modelos NAM..."));
    menu.addItem (14, T ("Mais modelos gratuitos em tone3000.com..."));
    if (! soOpcoes)
        juntaCabine();
    else
    {
        menu.addItem (11, T ("Abrir a pasta dos modelos"));
        if (! layout.simples)
            menu.addSectionHeader (T ("NOS TRÊS CANAIS"));
    }
    if (! layout.simples)   // (v1.29: a calibração, a qualidade e os A2 só com os parâmetros completos)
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
            if (! std::isfinite (nivel) && proc.namNivelEstimado (amp))
                cal.addItem (31, T ("Este modelo não diz com que nível foi captado: usa o típico da biblioteca, {nivel} dBu")
                                     .replace ("{nivel}", db (proc.getNamNivelTipico(), 1)), false, false);
            else if (! std::isfinite (nivel))
                cal.addItem (31, T ("Este modelo não diz com que nível foi captado: não se calibra"), false, false);
            else if (ligada)
                cal.addItem (31, T ("Este modelo foi captado com a placa a {nivel} dBu: a entrada fica {db} dB")
                                     .replace ("{nivel}", db (nivel, 1)).replace ("{db}", db (proc.getNamCalibrationDb (amp), 1)), false, false);
            else
                cal.addItem (31, T ("Este modelo foi captado com a placa a {nivel} dBu").replace ("{nivel}", db (nivel, 1)), false, false);
        }
        junta (T ("Calibrar a entrada"), ligada ? db (placa, 0) + " dBu" : T ("desligada"), ligada ? T ("Calibrar a entrada (todos os canais): placa a {nivel} dBu").replace ("{nivel}", db (placa, 0))
                                : T ("Calibrar a entrada (todos os canais): desligada"), cal);
    }
    if (! layout.simples)
    {
        // Qualidade (sobreamostragem): vale para todos os canais, é do PC (o CPU que gasta).
        const int q = proc.getNamQuality();
        juce::PopupMenu qual;
        qual.addItem (75, T ("Automática: 4x nos modelos de muito ganho, 2x nos outros, menos se o CPU não chegar (recomendada)"), true, q == 0);
        qual.addItem (70, T ("Normal (1x): o mínimo de CPU"), true, q == 1);
        qual.addItem (71, T ("Alta (2x): menos aliasing nas notas agudas"), true, q == 2);
        qual.addItem (72, T ("Máxima (4x): o 4x do CPU"), true, q == 4);
        juce::String agora = q == 1 ? T ("Normal") : q == 2 ? T ("Alta") : q == 4 ? T ("Máxima") : T ("Automática");
        if (q == 0 && atual != juce::File())
            agora << " (" << proc.getNamOversampling (amp) << "x)";
        junta (T ("Qualidade dos modelos"), agora, T ("Qualidade dos modelos (todos os canais): {q}").replace ("{q}", agora), qual);
    }
    {
        // Os modelos A2 trazem o Full e o Lite no mesmo ficheiro (v0.65): vale para todos os canais.
        const int modo = proc.getNamA2Modo();
        const bool lite = proc.getNamA2Lite();
        juce::PopupMenu a2;
        a2.addItem (76, T ("Automático: o Full, e o Lite se o CPU não chegar (recomendado)"), true, modo == 0);
        a2.addItem (73, T ("Full: o som mais fiel"), true, modo == 1);
        a2.addItem (74, T ("Lite: cerca de um terço do CPU, um pouco menos fiel"), true, modo == 2);
        const juce::String agora = modo == 0 ? T ("Automático") + (lite ? " (Lite)" : " (Full)") : lite ? juce::String ("Lite") : juce::String ("Full");
        junta (T ("Modelos A2"), agora, T ("Modelos A2 (todos os canais): {q}").replace ("{q}", agora), a2);
    }
    if (! soOpcoes)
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
            carrega (favoritos[escolha - 5000], biblioteca::nomeParaMostrar (namFolder, favoritos[escolha - 5000]));
        else if (escolha >= 6000 && escolha - 6000 < recentes.size())
            carrega (recentes[escolha - 6000], biblioteca::nomeParaMostrar (namFolder, recentes[escolha - 6000]));
        else if (escolha == 12)
        {
            showSearch (amp);
            return;
        }
        else if (escolha == 16)
        {
            const auto marca = namFolder.getChildFile (".so-melhores");
            if (marca.existsAsFile())
                marca.deleteFile();
            else
                marca.replaceWithText ({});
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
            // Os modelos gratuitos do Tone3000: abre o site (descarregam-se lá e importam-se aqui).
            abreTone3000();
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
            p.poeIrForcada (amp, false);   // o que aqui se diz é o que vale
            p.refreshNamCabinets();
        }
        else if (escolha == 30)
            p.setInputCalibration (false, p.getInterfaceDbu());
        else if (escolha >= 40 && escolha <= 66)
            p.setInputCalibration (true, (double) (escolha - 40));
        else if (escolha >= 70 && escolha <= 72)   // (40 a 66 são da calibração)
            p.setNamQuality (escolha == 70 ? 1 : escolha == 71 ? 2 : 4);
        else if (escolha == 75)
            p.setNamQuality (0);
        else if (escolha >= 73 && escolha <= 76)
            p.setNamA2Modo (escolha == 76 ? 0 : escolha == 73 ? 1 : 2);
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

juce::String StageView::calibrationQuestionText (double nivel)
{
    auto db = [] (double v, int casas) { return (v < 0.0 ? "-" : "+") + decimal (std::abs (v), casas); };
    return T ("Este modelo diz com que nível foi captado: a placa de quem o fez dava 0 dBFS com {nivel} dBu.")
               .replace ("{nivel}", db (nivel, 1))
           + "\n\n"
           + T ("Diz o nível da tua placa de som (os dBu que dão 0 dBFS na entrada da guitarra; vem no manual) e cada modelo "
                "passa a receber a guitarra com a força com que o amp verdadeiro a recebia. O Drive continua a mexer por cima.")
           + "\n\n"
           + T ("Não sabes? Fica +12 dBu, o de muitas placas. Só se pergunta esta vez: muda-se no menu do modelo, em «Calibrar a entrada».");
}

void StageView::askCalibration()
{
    perguntouCalibracao = true;
    // O nível do modelo do canal que toca (ou o do primeiro que o diz).
    const int ativo = juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    double nivel = proc.getNamInputLevel (ativo);
    for (int c = 0; c < 3 && ! std::isfinite (nivel); ++c)
        nivel = proc.getNamInputLevel (c);
    if (! std::isfinite (nivel))
        return;

    auto* janela = new juce::AlertWindow (T ("Calibrar a entrada"), calibrationQuestionText (nivel), juce::MessageBoxIconType::QuestionIcon, this);
    juce::StringArray niveis;
    for (int n = 0; n <= 26; ++n)
        niveis.add ("+" + juce::String (n) + " dBu");
    janela->addComboBox ("placa", niveis, T ("A tua placa a 0 dBFS"));
    if (auto* escolha = janela->getComboBoxComponent ("placa"))
        escolha->setSelectedItemIndex (juce::jlimit (0, 26, (int) std::lround (proc.getInterfaceDbu())), juce::dontSendNotification);
    janela->addButton (T ("Calibrar"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    janela->addButton (T ("Agora não"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<StageView> seguro (this);
    janela->enterModalState (true, juce::ModalCallbackFunction::create ([seguro, janela] (int resposta)
    {
        if (seguro == nullptr)
            return;   // a janela do programa fechou: volta a perguntar-se na próxima vez
        auto& p = seguro->proc;
        if (resposta == 1)
        {
            const auto* escolha = janela->getComboBoxComponent ("placa");
            p.setInputCalibration (true, escolha != nullptr ? (double) escolha->getSelectedItemIndex() : 12.0);
        }
        else
            p.setInputCalibration (false, p.getInterfaceDbu());   // «Agora não»: desligada, e não volta a perguntar
        seguro->updateAmpAndCab();
    }), true);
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

bool StageView::escolheIr (int canal, const juce::File& f)
{
    canal = juce::jlimit (0, 2, canal);
    auto& p = proc;
    const bool leu = p.loadImpulseResponse (canal, f);
    if (leu)
        ligaColuna (canal);   // também num modelo que já traz a coluna (queixa de 7/12/2026: «os ajustes não fazem nada»)
    else
        showErrors (juce::StringArray (f.getFileName() + ": " + T ("não deu para ler a IR")));
    updateAmpAndCab();
    return leu;
}

void StageView::openIrPanel (int qual, bool segunda)
{
    if (concert)
        return;
    const int canal = qual >= 0 ? juce::jlimit (0, 2, qual) : canalDaColuna();
    closePanel();
    listaIrs (true);   // as setas do pedal passam a ver o que a lista vê
    irPanel = std::make_unique<IrPanel> (proc, irFolder, canal);
    juce::Component::SafePointer<StageView> safe (this);
    irPanel->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->closePanel(); }); };
    irPanel->onMoreOptions = [this, canal] (juce::Component* alvo) { showMenu (cabMenu (canal, true), alvo); };
    irPanel->onIr = [this, canal, segunda] (const juce::File& f)
    {
        if (! segunda)
            return escolheIr (canal, f);
        const bool leu = proc.loadSegundaIr (canal, f);
        if (! leu)
            showErrors (juce::StringArray (f.getFileName() + ": " + T ("não deu para ler a IR")));
        updateAmpAndCab();
        return leu;
    };
    addAndMakeVisible (*irPanel);
    irPanel->setBounds (getLocalBounds());
    irPanel->toFront (true);
}

StageView::Menu StageView::cabMenu (int canal, bool semLista)
{
    Menu resultado;
    const int active = canal >= 0 ? juce::jlimit (0, 2, canal) : juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
    const bool cabOn = proc.params.getRawParameterValue ("cab")->load() > 0.5f;
    const auto ir = proc.getImpulseResponseFile (active);
    const auto lista = biblioteca::irs (irFolder);

    juce::PopupMenu menu;
    if (proc.getNamModelFile (active) == juce::File())
        menu.addSectionHeader (T ("O {canal} não tem modelo: a guitarra passa direta, sem IR").replace ("{canal}", canalNome[active]));
    else if (proc.cabinetSkipped (active))
        menu.addSectionHeader (T ("O modelo do {canal} já traz a cabine: a IR está desligada. Escolher uma liga-a na mesma").replace ("{canal}", canalNome[active]));
    menu.addItem (1, T ("Cabine desligada (nos três canais)"), true, ! cabOn);
    menu.addItem (2, T ("Sem IR no {canal}").replace ("{canal}", canalNome[active]), true, cabOn && ir == juce::File());
    menu.addSeparator();
    if (! semLista)
    {
        menu.addSectionHeader (T ("IR DO {canal}").replace ("{canal}", canalNome[active]));
        Arvore arvore;
        for (size_t k = 0; k < lista.size(); ++k)
            arvore.junta (biblioteca::pastasParaMostrar (lista[k], irFolder), (int) k);
        const bool irNaLista = std::any_of (lista.begin(), lista.end(), [&] (const juce::File& f) { return f == ir; });
        arvore.enche (menu, 100, [&] (int k) { return biblioteca::nomeParaMostrar (irFolder, lista[(size_t) k]); },
                      [&] (int k) { return cabOn && lista[(size_t) k] == ir; });
        if (ir != juce::File() && ! irNaLista)
            menu.addItem (5, ir.getFileNameWithoutExtension() + "   " + T ("(noutra pasta)"), true, cabOn);
        if (lista.empty())
            menu.addItem (6, T ("Ainda não há IR: importa ficheiros .wav ou arrasta-os para a janela"), false, false);
        menu.addSeparator();
    }
    menu.addItem (10, T ("Importar IR de cabine..."));
    menu.addItem (12, T ("Mais IR gratuitas em tone3000.com..."));
    menu.addItem (11, T ("Abrir a pasta das IR"));
    juntaInterruptor (menu, 13, T ("Fase mínima (tira o atraso do micro: ataque mais seco)"), proc.getIrFaseMinima());

    resultado.menu = menu;
    resultado.escolhe = [this, lista, active] (int escolha)
    {
        auto& p = proc;
        if (escolha == 13)
        {
            p.setIrFaseMinima (! p.getIrFaseMinima());
            return;
        }
        if (escolha >= 100 && escolha - 100 < (int) lista.size())
        {
            escolheIr (active, lista[(size_t) (escolha - 100)]);
            return;
        }
        if (escolha == 1)
            setParam ("cab", 0.0f);
        else if (escolha == 2)
        {
            p.clearImpulseResponse (active);
            sincronizaColunas();
            setParam ("cab", 1.0f);
        }
        else if (escolha == 5)
            ligaColuna (active);
        else if (escolha == 10)
        {
            chooseIrFiles (active);
            return;
        }
        else if (escolha == 12)
        {
            abreTone3000();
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
    // Uma lista aberta (a dos modelos ou a das IR) volta a abrir-se, para mostrar o que entrou (v0.60).
    if (namPanel != nullptr || irPanel != nullptr)
    {
        const bool aDosModelos = namPanel != nullptr;
        const int canal = aDosModelos ? namPanel->getCanal() : irPanel->getCanal();
        juce::Component::SafePointer<StageView> safe (this);
        juce::MessageManager::callAsync ([safe, aDosModelos, canal]
        {
            if (safe == nullptr)
                return;
            if (aDosModelos && safe->namPanel != nullptr)
                safe->openNamPanel (canal);
            else if (! aDosModelos && safe->irPanel != nullptr)
                safe->openIrPanel (canal);
        });
    }
    return erros;
}

void StageView::abreAtualizacao (bool jaADescarregar)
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
    janelaAtualizar = std::make_unique<atualizacao::Janela> (pub, trabalho, enderecoDaAtualizacao);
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
    if (jaADescarregar)
        janelaAtualizar->atualizar();
}

void StageView::fechaAtualizacao()
{
    janelaAtualizar.reset();
}

// (v1.15) Os beta testers: o programa (não o plugin) chama isto ao arrancar; a partir daí há a entrada nas Opções
// e, com um código ligado, o relógio do Palco conta os minutos (Beta.h).
void StageView::ligaBeta (const juce::File& ondeGuarda, beta::Transporte transporte)
{
    janelaBeta.reset();
    contaBeta = std::make_unique<beta::Conta> (ondeGuarda, std::move (transporte), versaoDoPrograma().upToFirstOccurrenceOf (" ", false, false),
                                               juce::SystemStats::getOperatingSystemName());
    relogioBeta = juce::Time::getMillisecondCounterHiRes();
}

void StageView::abreBeta()
{
    if (contaBeta == nullptr)
        return;
    janelaBeta = std::make_unique<beta::Janela> (*contaBeta);
    juce::Component::SafePointer<StageView> eu (this);
    janelaBeta->onFechar = [eu] { juce::MessageManager::callAsync ([eu] { if (eu != nullptr) eu->fechaBeta(); }); };
    janelaBeta->onPagina = [eu] { if (eu != nullptr && eu->abrePaginaBeta != nullptr) eu->abrePaginaBeta(); };
    addAndMakeVisible (*janelaBeta);
    janelaBeta->setBounds (getLocalBounds());
    janelaBeta->grabKeyboardFocus();
}

void StageView::fechaBeta()
{
    janelaBeta.reset();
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
    if (concert)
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
    f.abreTone3000 = [eu]
    {
        // O tone3000.com no browser; a lista fica aberta.
        if (eu != nullptr)
            eu->abreTone3000();
    };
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

void StageView::verificaNovidades()
{
    if (novidadesVistas)
        return;
    novidadesVistas = true;
    const auto lista = ficheiroPrimeiraVez != juce::File() ? ficheiroPrimeiraVez : pastaUtilizador().getChildFile ("PrimeiraVez.txt");
    const auto f = ficheiroNovidades != juce::File() ? ficheiroNovidades : lista.getSiblingFile ("Novidades.txt");
    const juce::String atual (JucePlugin_VersionString);
    auto vista = f.loadFileAsString().trim();
    // Fica escrita a versão de agora: a janela só volta com a próxima atualização.
    f.getParentDirectory().createDirectory() && f.replaceWithText (atual);
    if (vista.isEmpty())
    {
        // Sem marca: uma instalação nova (a lista da primeira vez ainda não foi vista) não tem
        // novidades; quem já usava uma versão antes desta janela (até à 0.92) vê as desta.
        if (lista.loadFileAsString().trim().isEmpty())
            return;
        vista = "0.92";
    }
    if (novidades::compara (vista, atual) >= 0)
        return;
    const auto texto = novidades::texto (vista, atual, lingua::atual() == lingua::Lingua::en);
    if (texto.isEmpty())
        return;
    ultimasNovidades = texto;
    auto curta = atual;
    while (curta.endsWith (".0") && curta.containsChar ('.') && curta.indexOfChar ('.') != curta.lastIndexOfChar ('.'))
        curta = curta.dropLastCharacters (2);
    const auto titulo = T ("Novidades da versão {v}").replace ("{v}", curta);
    if (onNovidades != nullptr)
        onNovidades (titulo, texto);
    else
        juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOk (juce::MessageBoxIconType::InfoIcon, titulo, texto), nullptr);
}

void StageView::verificaPrimeiraVez (double segundos)
{
    if (estadoDaPlaca == nullptr || primeiraVez != nullptr || primeiraVezVista || panel != nullptr || namPanel != nullptr || irPanel != nullptr
        || janelaAtualizar != nullptr || presetPanel != nullptr || midiPanel != nullptr || concert)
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


bool StageView::notaCarga (float carga)
{
    cargaAltaSeguida = carga >= 0.8f ? cargaAltaSeguida + 1 : 0;
    const int qual = proc.getQualidade();
    if (cargaAltaSeguida < 40 || (qual == BactoneProcessor::baixa && layout.poupanca) || layout.poupancaSugerida)
        return false;
    layout.poupancaSugerida = true;   // uma vez só
    layout.grava (layoutFile);
    if (onSugerePoupanca != nullptr)
    {
        onSugerePoupanca();
        return true;
    }
    // (v1.26) O degrau abaixo do de agora; a Automática já desceu o que podia, por isso vai para a Baixa.
    const bool pesam = proc.cargaDaQualidade (BactoneProcessor::alta) > proc.cargaDaQualidade (BactoneProcessor::media) + 1.0e-6;
    const int nova = pesam && (qual == BactoneProcessor::alta || qual == BactoneProcessor::maxima || qual == BactoneProcessor::aMinha) ? BactoneProcessor::media
                                                                                                                                      : BactoneProcessor::baixa;
    juce::Component::SafePointer<StageView> safe (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, T ("CPU alto"),
                                        T ("O processador está acima de 80 % há algum tempo e o som pode estalar. Baixar a qualidade? "
                                           "Muda-se quando quiseres, a tocar no medidor do DSP."),
                                        T ("Qualidade: {q}").replace ("{q}", nomeDaQualidade (nova)), T ("Agora não"), this,
                                        juce::ModalCallbackFunction::create ([safe, nova] (int r)
                                        {
                                            if (r == 1 && safe != nullptr)
                                                safe->setQualidade (nova);
                                        }));
    return true;
}

// --- O aspeto das listas (v0.81) ---

// (v1.05, pedido do utilizador: «devem ser melhorados e muito») O texto maior e alinhado com os títulos, sem a goteira das marcas;
// o escolhido é a linha toda pintada, com o visto à direita; o que se liga e desliga leva um interruptor; os títulos ficam colados
// ao seu grupo.
namespace
{
    const juce::String interruptorLigado ("\x02"), interruptorDesligado ("\x03");
    constexpr float margemDoMenu = 18.0f;
}

juce::String interruptor (bool ligado) { return ligado ? interruptorLigado : interruptorDesligado; }

void AspetoDosMenus::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (findColour (juce::PopupMenu::backgroundColourId));
    g.setColour (contorno);
    g.drawRect (0, 0, w, h, 1);
}

juce::Font AspetoDosMenus::getPopupMenuFont()
{
    return letra (14.5f, 600);
}

void AspetoDosMenus::getIdealPopupMenuItemSize (const juce::String& texto, bool separador, int alturaPedida, int& w, int& h)
{
    if (separador)
    {
        w = 60;
        h = 13;
        return;
    }
    // O JUCE mede um título com a altura -1 (e soma-lhe metade da altura e um quarto da largura).
    const bool titulo = alturaPedida < 0;
    w = juce::GlyphArrangement::getStringWidthInt (getPopupMenuFont(), texto);
    w = titulo ? juce::roundToInt ((float) w * 0.8f) + 30 : juce::jmax (260, w + 2 * (int) margemDoMenu + 44);
    h = titulo ? 24 : alturaPedida > 0 ? alturaPedida : 38;
}

void AspetoDosMenus::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& nome)
{
    // Em baixo, encostado às linhas dele.
    auto r = area.toFloat().reduced (margemDoMenu, 0.0f);
    r.removeFromTop (r.getHeight() * 0.28f);
    auto f = letra (11.0f, 700);
    f.setExtraKerningFactor (0.08f);
    g.setFont (f);
    g.setColour (findColour (juce::PopupMenu::headerTextColourId));
    g.drawFittedText (nome, r.toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);
}

void AspetoDosMenus::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool separador, bool ativo,
                                        bool realcado, bool escolhido, bool temSubmenu, const juce::String& texto,
                                        const juce::String& atalho, const juce::Drawable*, const juce::Colour* cor)
{
    const auto fundoMenu = findColour (juce::PopupMenu::backgroundColourId);
    const auto txt = cor != nullptr ? *cor : findColour (juce::PopupMenu::textColourId);
    if (separador)
    {
        g.setColour (contorno.withAlpha (0.6f));
        g.fillRect (area.withSizeKeepingCentre (area.getWidth() - 2 * (int) margemDoMenu, 1));
        return;
    }
    const float alfa = ativo ? 1.0f : 0.42f;
    const bool eInterruptor = atalho == interruptorLigado || atalho == interruptorDesligado;
    const bool marcado = escolhido && ! eInterruptor;
    auto r = area.toFloat().reduced (7.0f, 1.5f);
    const auto fundoLinha = fundoMenu.overlaidWith (acento.withAlpha (0.20f));
    if (marcado)
    {
        g.setColour (fundoLinha);
        g.fillRoundedRectangle (r, 6.0f);
    }
    if (realcado && ativo)
    {
        g.setColour (marcado ? fundoMenu.overlaidWith (acento.withAlpha (0.32f)) : findColour (juce::PopupMenu::highlightedBackgroundColourId));
        g.fillRoundedRectangle (r, 6.0f);
    }
    auto zona = area.toFloat().reduced (margemDoMenu, 0.0f);
    const float cy = zona.getCentreY();
    auto traco = [&g] (std::initializer_list<juce::Point<float>> pontos, float grossura)
    {
        juce::Path p;
        bool primeiro = true;
        for (const auto& q : pontos)
        {
            primeiro ? p.startNewSubPath (q) : p.lineTo (q);
            primeiro = false;
        }
        g.strokePath (p, juce::PathStrokeType (grossura, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    if (eInterruptor)
    {
        const bool ligado = atalho == interruptorLigado;
        const auto caixa = zona.removeFromRight (32.0f).withSizeKeepingCentre (32.0f, 18.0f);
        g.setColour ((ligado ? acento : contorno).withMultipliedAlpha (alfa));
        g.fillRoundedRectangle (caixa, 9.0f);
        g.setColour (ligado ? inkFor (acento) : fundoMenu);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ ligado ? caixa.getRight() - 9.0f : caixa.getX() + 9.0f, cy }));
        zona.removeFromRight (12.0f);
    }
    else if (temSubmenu)
    {
        const float x = zona.removeFromRight (12.0f).getRight() - 6.0f;
        g.setColour (txt.withMultipliedAlpha (alfa * 0.7f));
        traco ({ { x, cy - 4.5f }, { x + 4.5f, cy }, { x, cy + 4.5f } }, 1.8f);
        zona.removeFromRight (8.0f);
    }
    if (marcado)
    {
        const float x = zona.removeFromRight (16.0f).getX() + 2.0f;
        g.setColour (acento.withMultipliedAlpha (alfa));
        traco ({ { x, cy + 0.5f }, { x + 4.5f, cy + 5.0f }, { x + 13.0f, cy - 5.0f } }, 2.2f);
        zona.removeFromRight (10.0f);
    }
    if (atalho.isNotEmpty() && ! eInterruptor)
    {
        g.setFont (getPopupMenuFont());
        g.setColour (findColour (juce::PopupMenu::headerTextColourId).withMultipliedAlpha (alfa));
        const auto larg = (float) juce::GlyphArrangement::getStringWidthInt (getPopupMenuFont(), atalho) + 2.0f;
        g.drawText (atalho, zona.removeFromRight (larg), juce::Justification::centredRight, false);
        zona.removeFromRight (16.0f);
    }
    g.setFont (letra (14.5f, marcado ? 700 : 600));
    g.setColour (txt.withMultipliedAlpha (alfa));
    g.drawFittedText (texto, zona.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

StageView::~StageView()
{
    // Uma lista aberta usa as cores de menuLook, que vai deixar de existir.
    juce::PopupMenu::dismissAllActiveMenus();
}

juce::LookAndFeel* aspetoDosMenus (juce::Component& c)
{
    auto* palco = dynamic_cast<StageView*> (&c);
    if (palco == nullptr)
        palco = c.findParentComponentOfClass<StageView>();
    return palco != nullptr ? &palco->getMenuLook() : nullptr;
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
}