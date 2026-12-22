#include "PrimeiraVez.h"
#include "Palco.h"
#include "Lingua.h"

using lingua::T;

namespace stage
{
namespace
{
    const char* const titulos[PrimeiraVez::numPassos] = {
        "Liga a placa de som", "Escolhe a placa", "Toca e vê o medidor de entrada",
        "Silêncio: mede o ruído", "Ouves-te?", "Latência", "Escolhe um som"
    };

    constexpr float latenciaBoa = 12.0f;   // ms: abaixo disto não se nota
}

PrimeiraVez::PrimeiraVez (Fontes f) : fontes (std::move (f))
{
    setWantsKeyboardFocus (true);
    // Os botões de cada passo (até dois).
    auto novo = [this] (int passo, int qual, const juce::String& texto, bool principal, std::function<void()> acao)
    {
        auto b = std::make_unique<Botao> (texto, principal);
        b->onClick = [this, acao = std::move (acao)] { if (acao != nullptr) acao(); tique = 0; atualiza(); };
        addAndMakeVisible (*b);
        botoes[(size_t) passo][(size_t) qual] = std::move (b);
    };
    auto placaDeSom = [this] { if (fontes.abrePlaca != nullptr) fontes.abrePlaca(); };
    novo (ligar, 0, "Ver as placas", false, placaDeSom);
    novo (escolher, 0, juce::String::fromUTF8 ("Definições de áudio"), true, placaDeSom);
    novo (ruido, 0, juce::String::fromUTF8 ("Medir o ruído"), true, [this] { if (fontes.medeRuido != nullptr) fontes.medeRuido(); });
    novo (ouvir, 0, "Tocar som de teste", false, [this] { if (fontes.tocaTeste != nullptr) fontes.tocaTeste(); });
    novo (ouvir, 1, juce::String::fromUTF8 ("Ouço bem"), true, [this] { ouve = true; });
    novo (latencia, 0, juce::String::fromUTF8 ("Definições de áudio"), false, placaDeSom);
    novo (som, 0, "Abrir o tone3000.com", true, [this] { if (fontes.abreTone3000 != nullptr) fontes.abreTone3000(); });
    novo (som, 1, "Lista dos modelos", false, [this] { if (fontes.abreLista != nullptr) fontes.abreLista(); });
    feitoBotao.onClick = [this] { if (onFeito != nullptr) onFeito(); };
    naoMostrar.onClick = [this] { if (onNaoMostrar != nullptr) onNaoMostrar(); };
    addAndMakeVisible (feitoBotao);
    addAndMakeVisible (naoMostrar);
    atualiza();
    startTimerHz (10);
}

PrimeiraVez::~PrimeiraVez()
{
    stopTimer();
}

juce::Button* PrimeiraVez::botao (int passo, int qual)
{
    if (passo < 0 || passo >= numPassos || qual < 0 || qual > 1)
        return nullptr;
    auto* b = botoes[(size_t) passo][(size_t) qual].get();
    return b != nullptr && b->isVisible() ? b : nullptr;
}

bool PrimeiraVez::bibliotecaVazia() const
{
    return fontes.modelosNaBiblioteca != nullptr && fontes.modelosNaBiblioteca() == 0;
}

void PrimeiraVez::atualiza()
{
    placa = fontes.placa != nullptr ? fontes.placa() : Placa();
    const float db = fontes.entradaDb != nullptr ? fontes.entradaDb() : -100.0f;
    picoDb = juce::jmax (db, picoDb - 2.0f);   // cai 20 dB por segundo: o nível de quem está a tocar
    const bool clip = fontes.entradaClip != nullptr && fontes.entradaClip();
    entrada = clip ? 2 : picoDb < -70.0f ? 0 : picoDb < -40.0f ? 1 : 3;
    nivelBom = nivelBom || entrada == 3;   // uma vez bom, fica feito (entre notas há silêncio)

    feitos[ligar] = placa.escolhida;
    feitos[escolher] = placa.escolhida && placa.entradas > 0 && placa.saidas > 0
                       && (! placa.haAsio || placa.tipo.containsIgnoreCase ("ASIO"));
    feitos[nivel] = placa.escolhida && nivelBom && entrada != 2;
    estadoRuido = fontes.estadoDoRuido != nullptr ? fontes.estadoDoRuido() : 0;
    feitos[ruido] = placa.escolhida && estadoRuido == 2;
    feitos[ouvir] = placa.escolhida && ouve;
    feitos[latencia] = placa.escolhida && placa.latenciaMs > 0.0 && placa.latenciaMs < latenciaBoa;
    feitos[som] = fontes.temModelo != nullptr && fontes.temModelo();

    // Com a biblioteca vazia, o passo do som explica de onde vêm os modelos (e o botão do site).
    // (Ler a biblioteca custa: só de 2 em 2 s, e logo depois de um botão.)
    const bool agoraVazia = (tique++ % 20 == 0) ? bibliotecaVazia() : vazia;
    if (agoraVazia != vazia)
    {
        vazia = agoraVazia;
        resized();
    }
    if (auto* b = botoes[som][0].get())
        b->setVisible (vazia);
    repaint();
}

juce::String PrimeiraVez::ajuda (int passo) const
{
    switch (passo)
    {
        case ligar:
            return placa.escolhida ? T ("Placa ligada: {nome}.").replace ("{nome}", placa.nome)
                                   : T ("Liga a placa de som (a interface de áudio) ao PC e a guitarra à entrada da placa.");
        case escolher:
        {
            juce::String t = T ("Nas definições de áudio, escolhe a tua placa para a entrada e para a saída.");
            if (placa.haAsio && ! placa.tipo.containsIgnoreCase ("ASIO"))
                t << " " << T ("No Windows, escolhe o tipo ASIO: tem menos atraso.");
            else if (feitos[escolher])
                t = T ("Escolhida: {tipo}, {nome}.").replace ("{tipo}", placa.tipo).replace ("{nome}", placa.nome);
            return t;
        }
        case nivel:
            return entrada == 2 ? T ("A cortar: baixa o ganho na placa (o botão da entrada da guitarra).")
                 : entrada == 1 ? T ("Muito baixo: sobe o ganho na placa (o botão da entrada da guitarra).")
                 : entrada == 3 ? T ("Bom nível. Assim está bem.")
                 : nivelBom     ? T ("Bom nível. Toca outra vez quando quiseres confirmar.")
                                : T ("Toca umas notas. Ainda não chega som: confirma o cabo e a entrada escolhida.");
        case ruido:
            if (estadoRuido == 1)
                return T ("A medir... não toques e abafa as cordas.");
            if (estadoRuido == 2 && fontes.ruidoDb != nullptr)
                return T ("Medido: {db} dB. O gate e o filtro de zumbido ficaram acertados ao ruído da tua placa.").replace ("{db}", juce::String (fontes.ruidoDb(), 0));
            return T ("Abafa as cordas com a mão, não toques e carrega em «Medir o ruído» (2 segundos). O gate e o filtro de zumbido acertam-se sozinhos.");
        case ouvir:
            return T ("Escolhe as saídas onde tens os auscultadores ou as colunas, toca o som de teste e sobe o volume com cuidado.");
        case latencia:
            if (! placa.escolhida || placa.latenciaMs <= 0.0)
                return T ("O atraso entre tocar e ouvir aparece aqui quando houver placa.");
            if (placa.latenciaMs < latenciaBoa)
                return T ("{ms} ms entre tocar e ouvir: não se nota.").replace ("{ms}", juce::String (placa.latenciaMs, 1));
            return T ("{ms} ms: alta. Escolhe um buffer mais pequeno (128 ou 64 amostras); se ouvires estalos, sobe-o um pouco.")
                       .replace ("{ms}", juce::String (placa.latenciaMs, 1));
        case som:
        {
            if (! vazia)
                return T ("Escolhe um modelo de amp na lista (ou um preset em Presets).");
            // Os modelos não vêm com o programa (são de outras pessoas): de onde vêm e como entram.
            juce::String t = T ("Os modelos de amp são gratuitos e descarregam-se do tone3000.com. Para os trazer, arrasta o ficheiro .nam para cima do amp, ou usa MAIS OPÇÕES › Importar modelos NAM na lista dos modelos.");
            if (fontes.irsNaBiblioteca == nullptr || fontes.irsNaBiblioteca() == 0)
                t << " " << T ("As colunas (IR, .wav) trazem-se da mesma maneira.");
            return t;
        }
        default:
            return {};
    }
}

juce::Rectangle<int> PrimeiraVez::cartao() const
{
    const int w = juce::jmin (880, getWidth() - 32), h = juce::jmin (720, getHeight() - 32);
    return getLocalBounds().withSizeKeepingCentre (w, h);
}

std::vector<juce::Rectangle<int>> PrimeiraVez::linhas() const
{
    // O título e a frase de cima, os passos (o do som maior, com a biblioteca vazia) e os botões de baixo.
    auto c = cartao().reduced (24, 18);
    c.removeFromTop (juce::jmin (78, c.getHeight() / 8));
    c.removeFromBottom (54);
    std::vector<juce::Rectangle<int>> r;
    const float pesoSom = vazia ? 1.7f : 1.0f;
    const float total = (float) (numPassos - 1) + pesoSom;
    const int altura = c.getHeight();
    for (int i = 0; i < numPassos; ++i)
    {
        const int h = i == numPassos - 1 ? c.getHeight() : juce::roundToInt ((float) altura / total);
        r.push_back (c.removeFromTop (h));
    }
    return r;
}

void PrimeiraVez::resized()
{
    const auto zonas = linhas();
    for (int i = 0; i < numPassos; ++i)
    {
        // Os botões à direita de cada linha, ao meio dela (o do som em cima do outro, com a biblioteca vazia).
        auto z = zonas[(size_t) i].reduced (0, 6);
        auto coluna = z.removeFromRight (juce::jmin (210, z.getWidth() / 3));
        const int alto = juce::jmin (34, (z.getHeight() - 8) / 2);
        int n = 0;
        for (auto& b : botoes[(size_t) i])
            n += b != nullptr ? 1 : 0;
        if (i == ouvir || (i == som && vazia))
        {
            const auto meio = coluna.withSizeKeepingCentre (coluna.getWidth(), alto * 2 + 8);
            botoes[(size_t) i][0]->setBounds (meio.withHeight (alto));
            botoes[(size_t) i][1]->setBounds (meio.withTrimmedTop (alto + 8));
        }
        else
            for (auto& b : botoes[(size_t) i])
                if (b != nullptr)
                    b->setBounds (coluna.withSizeKeepingCentre (coluna.getWidth(), alto));
        juce::ignoreUnused (n);
    }
    auto baixo = cartao().reduced (24, 18).removeFromBottom (40);
    feitoBotao.setBounds (baixo.removeFromRight (150));
    baixo.removeFromRight (12);
    naoMostrar.setBounds (baixo.removeFromRight (juce::jmin (230, baixo.getWidth())));
}

bool PrimeiraVez::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey || k == juce::KeyPress::returnKey)
    {
        if (onFeito != nullptr)
            onFeito();
        return true;
    }
    return true;   // por cima do Palco: as teclas não chegam aos pedais
}

void PrimeiraVez::paint (juce::Graphics& g)
{
    using namespace colours;
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    const auto c = cartao().toFloat();
    g.setColour (surface);
    g.fillRoundedRectangle (c, 12.0f);
    g.setColour (line);
    g.drawRoundedRectangle (c.reduced (0.5f), 12.0f, 1.0f);

    // Em cima: o título, quantos estão feitos e a frase.
    auto dentro = c.reduced (24.0f, 18.0f);
    auto topo = dentro.removeFromTop ((float) juce::jmin (78, (int) dentro.getHeight() / 8));
    int quantos = 0;
    for (bool f : feitos)
        quantos += f ? 1 : 0;
    {
        auto linhaTitulo = topo.removeFromTop (topo.getHeight() * 0.6f);
        g.setColour (muted);
        g.setFont (mono (13.0f));
        const auto contagem = T ("{n} de {total} feitos").replace ("{n}", juce::String (quantos)).replace ("{total}", juce::String (numPassos));
        g.drawText (contagem, linhaTitulo.removeFromRight (160.0f), juce::Justification::centredRight);
        g.setColour (fg);
        drawFitted (g, T ("LIGAR A GUITARRA"), linhaTitulo, 34.0f, juce::Justification::centredLeft);
    }
    g.setColour (muted);
    g.setFont (mono (13.0f));
    g.drawFittedText (T ("Sete passos para começares a tocar. Cada um fica com um visto quando estiver feito."),
                      topo.toNearestInt(), juce::Justification::centredLeft, 1, 0.85f);

    const auto zonas = linhas();
    for (int i = 0; i < numPassos; ++i)
    {
        auto z = zonas[(size_t) i].toFloat();
        if (i > 0)
        {
            g.setColour (line);
            g.fillRect (z.getX(), z.getY(), z.getWidth(), 1.0f);
        }
        z.removeFromRight (juce::jmin (210.0f, (float) (int) (z.getWidth() / 3.0f)) + 16.0f);   // os botões

        // O círculo: o número, ou o visto verde quando está feito.
        const float d = juce::jlimit (26.0f, 34.0f, z.getHeight() * 0.42f);
        const auto bola = juce::Rectangle<float> (d, d).withPosition (z.getX(), z.getY() + juce::jmin (14.0f, (z.getHeight() - d) * 0.5f));
        if (feitos[(size_t) i])
        {
            g.setColour (on);
            g.fillEllipse (bola);
            juce::Path visto;
            visto.startNewSubPath (bola.getX() + d * 0.27f, bola.getCentreY() + d * 0.02f);
            visto.lineTo (bola.getX() + d * 0.44f, bola.getY() + d * 0.68f);
            visto.lineTo (bola.getX() + d * 0.74f, bola.getY() + d * 0.32f);
            g.setColour (onInk);
            g.strokePath (visto, juce::PathStrokeType (d * 0.11f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setColour (line.brighter (0.3f));
            g.drawEllipse (bola.reduced (1.0f), 2.0f);
            g.setColour (muted);
            g.setFont (mono (d * 0.45f).boldened());
            g.drawText (juce::String (i + 1), bola, juce::Justification::centred);
        }

        auto texto = z.withTrimmedLeft (d + 16.0f);
        const auto linhaTitulo = texto.removeFromTop (juce::jmin (28.0f, texto.getHeight() * 0.36f)).withY (bola.getY() - 2.0f);
        g.setColour (feitos[(size_t) i] ? fg : fg.withAlpha (0.92f));
        g.setFont (juce::FontOptions (juce::jlimit (15.0f, 19.0f, z.getHeight() * 0.24f), juce::Font::bold));
        g.drawText (T (titulos[i]), linhaTitulo, juce::Justification::centredLeft, true);
        texto.setY (linhaTitulo.getBottom() + 2.0f);
        texto.setBottom (z.getBottom() - 4.0f);

        if (i == nivel)
        {
            // O medidor da entrada, ao vivo: verde, âmbar perto do topo, vermelho a cortar.
            auto barra = texto.removeFromTop (10.0f).withWidth (juce::jmin (texto.getWidth(), 320.0f));
            g.setColour (surface2);
            g.fillRoundedRectangle (barra, 4.0f);
            const float x = juce::jlimit (0.0f, 1.0f, (picoDb + 60.0f) / 60.0f);
            g.setColour (entrada == 2 ? lead : picoDb > -12.0f ? warn : on);
            g.fillRoundedRectangle (barra.withWidth (barra.getWidth() * x), 4.0f);
            texto.removeFromTop (6.0f);
        }
        const auto cor = i == nivel && entrada == 2 ? lead
                       : i == nivel && entrada == 1 ? warn
                       : i == latencia && placa.escolhida && placa.latenciaMs >= latenciaBoa ? warn
                       : muted;
        g.setColour (legivel (cor, surface));   // o âmbar e o vermelho escurecem num ambiente claro
        g.setFont (mono (juce::jlimit (11.0f, 13.0f, z.getHeight() * 0.16f)));
        g.drawFittedText (ajuda (i), texto.toNearestInt(), juce::Justification::topLeft, juce::jmax (2, (int) (texto.getHeight() / 14.0f)), 0.85f);
    }
}

void PrimeiraVez::Botao::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace colours;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto fundo = cheio ? on : surface2;
    g.setColour (down ? fundo.darker (0.15f) : highlighted ? fundo.brighter (0.08f) : fundo);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (cheio ? on.darker (0.3f) : line);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    g.setColour (cheio ? onInk : fg);
    g.setFont (mono (13.0f));
    g.drawFittedText (T (getButtonText()), r.reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

// --- O aviso da placa de som (v1.05) ---

AvisoPlaca::AvisoPlaca()
{
    escolher.onClick = [this] { if (onEscolher != nullptr) onEscolher(); };
    addChildComponent (escolher);
}

void AvisoPlaca::set (bool v, const juce::String& n)
{
    voltou = v;
    nome = n;
    escolher.setVisible (! voltou);
    resized();
    repaint();
}

juce::String AvisoPlaca::getTitulo() const
{
    return voltou ? T ("A placa de som voltou") : T ("A placa de som desligou-se");
}

juce::String AvisoPlaca::getTexto() const
{
    return voltou ? nome : T ("{nome}: vê o cabo. O som volta sozinho quando ela voltar.").replace ("{nome}", nome);
}

void AvisoPlaca::resized()
{
    k = juce::jlimit (0.75f, 1.3f, (float) getHeight() / 84.0f);
    escolher.px = 14.0f * k;
    const float w = (float) escolher.larguraPara() + 8.0f;
    escolher.setBounds (juce::Rectangle<float> ((float) getWidth() - 20.0f * k - w, 0.0f, w, (float) getHeight())
                            .withSizeKeepingCentre (w, juce::jmax (44.0f, 44.0f * k)).toNearestInt());
}

juce::Rectangle<float> AvisoPlaca::zonaTexto() const
{
    auto a = getLocalBounds().toFloat().reduced (22.0f * k, 12.0f * k);
    if (escolher.isVisible())
        a.setRight ((float) escolher.getX() - 14.0f * k);
    return a;
}

juce::StringArray AvisoPlaca::cortados() const
{
    juce::StringArray falta;
    const auto a = zonaTexto();
    if (juce::GlyphArrangement::getStringWidth (letra (22.0f * k, 700), getTitulo()) > a.getWidth())
        falta.add ("título");
    if (juce::GlyphArrangement::getStringWidth (letra (15.0f * k, 600), getTexto()) * 0.7f > a.getWidth())
        falta.add ("texto");
    return falta;
}

void AvisoPlaca::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (voltou ? juce::Colour (0xff14683f) : juce::Colour (0xffa3211b));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawRoundedRectangle (r.reduced (0.75f), 10.0f, 1.5f);
    auto a = zonaTexto();
    g.setColour (juce::Colours::white);
    g.setFont (letra (22.0f * k, 700));
    g.drawText (getTitulo(), a.removeFromTop (a.getHeight() * 0.54f), juce::Justification::centredLeft, true);
    g.setFont (letra (15.0f * k, 600));
    g.drawFittedText (getTexto(), a.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
}
}
