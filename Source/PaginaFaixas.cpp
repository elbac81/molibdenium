// (v1.14) A página do separador BACKING TRACKS (ver Palco.h e Faixa.h).
#include "Palco.h"
#include "Lingua.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace stage
{
using namespace colours;
using lingua::T;

namespace
{
    // «Tom» já é o botão Tone dos pedais: aqui é o tom da música (Key).
    juce::String nomeDoTom() { return lingua::atual() == lingua::Lingua::en ? "Key" : "Tom"; }

    juce::String tempo (double s)
    {
        const int t = juce::jmax (0, (int) std::floor (s));
        return juce::String (t / 60) + ":" + juce::String (t % 60).paddedLeft ('0', 2);
    }
}

PaginaFaixas::PaginaFaixas (faixa::Leitor& l) : leitor (l) {}

void PaginaFaixas::setPasta (const juce::File& p)
{
    pasta = p;
    refresca();
}

void PaginaFaixas::refresca()
{
    const auto carregada = leitor.som() != nullptr ? leitor.som()->ficheiro : juce::File();
    lista.clear();
    atual = -1;
    if (pasta.isDirectory())
    {
        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        auto ficheiros = pasta.findChildFiles (juce::File::findFiles, false);
        ficheiros.sort();
        for (const auto& f : ficheiros)
        {
            if (! faixa::eFaixa (f))
                continue;
            Linha l { f, f.getFileNameWithoutExtension(), 0.0 };
            if (std::unique_ptr<juce::AudioFormatReader> r (formatos.createReaderFor (f)); r != nullptr && r->sampleRate > 0.0)
                l.segundos = (double) r->lengthInSamples / r->sampleRate;
            if (f == carregada)
                atual = (int) lista.size();
            lista.push_back (std::move (l));
        }
    }
    rolado = juce::jlimit (0, juce::jmax (0, quantas() - 1), rolado);
    repaint();
}

juce::StringArray PaginaFaixas::importa (const juce::Array<juce::File>& ficheiros)
{
    juce::StringArray erros;
    juce::File primeiro;
    pasta.createDirectory();
    for (const auto& f : ficheiros)
    {
        if (! faixa::eFaixa (f))
        {
            erros.add (f.getFileName() + ": " + T ("Não deu para ler este ficheiro de som."));
            continue;
        }
        const auto destino = pasta.getChildFile (f.getFileName());
        if (f != destino && ! (destino.existsAsFile() && destino.getSize() == f.getSize()) && ! f.copyFileTo (destino))
        {
            erros.add (T ("Não deu para copiar {nome}.").replace ("{nome}", f.getFileName()));
            continue;
        }
        if (primeiro == juce::File())
            primeiro = destino;
    }
    refresca();
    if (primeiro != juce::File() && leitor.som() == nullptr)
        for (int i = 0; i < quantas(); ++i)
            if (lista[(size_t) i].ficheiro == primeiro)
                escolhe (i, false);
    if (! erros.isEmpty() && onErros != nullptr)
        onErros (erros);
    return erros;
}

bool PaginaFaixas::escolhe (int i, bool tocar)
{
    if (! juce::isPositiveAndBelow (i, quantas()))
        return false;
    juce::String erro;
    auto som = faixa::le (lista[(size_t) i].ficheiro, erro);
    if (som == nullptr)
    {
        if (onErros != nullptr)
            onErros ({ lista[(size_t) i].nome + ": " + T (erro) });
        return false;
    }
    leitor.poe (som);
    leitor.setTom (tomGuardado (lista[(size_t) i].ficheiro));
    atual = i;
    if (tocar)
        leitor.toca (true);
    if (onMudou != nullptr)
        onMudou();
    repaint();
    return true;
}

void PaginaFaixas::tira (int i)
{
    if (! juce::isPositiveAndBelow (i, quantas()))
        return;
    if (i == atual)
    {
        leitor.poe (nullptr);
        leitor.setTom (0);
    }
    guardaTom (lista[(size_t) i].ficheiro, 0);
    lista[(size_t) i].ficheiro.deleteFile();
    refresca();
    if (onMudou != nullptr)
        onMudou();
}

PaginaFaixas::Medidas PaginaFaixas::medidas() const
{
    Medidas m;
    auto r = getLocalBounds();
    m.k = juce::jlimit (0.75f, 1.3f, juce::jmin ((float) r.getWidth() / 1400.0f, (float) r.getHeight() / 560.0f));
    const float k = m.k;
    const int margem = juce::roundToInt (22.0f * k);
    r.reduce (margem, margem);
    m.esquerda = r.removeFromLeft (juce::jlimit (260, 520, r.getWidth() * 36 / 100));
    r.removeFromLeft (juce::roundToInt (24.0f * k));
    m.direita = r;
    auto e = m.esquerda;
    e.removeFromTop (juce::roundToInt (62.0f * k));   // o título e a explicação
    m.juntar = e.removeFromTop (juce::roundToInt (40.0f * k));
    e.removeFromTop (juce::roundToInt (12.0f * k));
    m.linhas = e;
    m.hLinha = juce::roundToInt (44.0f * k);
    auto d = m.direita;
    d.removeFromTop (juce::roundToInt (62.0f * k));   // o nome da faixa
    const int hBotoes = juce::roundToInt (46.0f * k);
    auto fundo = d.removeFromBottom (juce::roundToInt (34.0f * k));   // a explicação
    juce::ignoreUnused (fundo);
    d.removeFromBottom (juce::roundToInt (10.0f * k));
    auto botoes = d.removeFromBottom (hBotoes);
    d.removeFromBottom (juce::roundToInt (14.0f * k));
    m.onda = d;
    const int gap = juce::roundToInt (10.0f * k);
    m.play = botoes.removeFromLeft (juce::roundToInt (130.0f * k));
    botoes.removeFromLeft (gap);
    m.repete = botoes.removeFromLeft (juce::roundToInt (84.0f * k));
    botoes.removeFromLeft (gap);
    m.velocidade = botoes.removeFromLeft (juce::roundToInt (84.0f * k));
    botoes.removeFromLeft (gap);
    m.tomMenos = botoes.removeFromLeft (juce::roundToInt (40.0f * k));
    m.tom = botoes.removeFromLeft (juce::roundToInt (92.0f * k));
    m.tomMais = botoes.removeFromLeft (juce::roundToInt (40.0f * k));
    m.tirar = botoes.removeFromRight (juce::roundToInt (170.0f * k));
    return m;
}

juce::Rectangle<int> PaginaFaixas::areaLinha (int i) const
{
    const auto m = medidas();
    const int y = m.linhas.getY() + (i - rolado) * m.hLinha;
    if (i < rolado || y + m.hLinha > m.linhas.getBottom())
        return {};
    return { m.linhas.getX(), y, m.linhas.getWidth(), m.hLinha - 4 };
}

juce::Rectangle<int> PaginaFaixas::areaJuntar() const     { return medidas().juntar; }
juce::Rectangle<int> PaginaFaixas::areaOnda() const       { return medidas().onda; }
juce::Rectangle<int> PaginaFaixas::areaPlay() const       { return medidas().play; }
juce::Rectangle<int> PaginaFaixas::areaRepete() const     { return medidas().repete; }
juce::Rectangle<int> PaginaFaixas::areaVelocidade() const { return medidas().velocidade; }
juce::Rectangle<int> PaginaFaixas::areaTirar() const      { return medidas().tirar; }
juce::Rectangle<int> PaginaFaixas::areaTomMenos() const   { return medidas().tomMenos; }
juce::Rectangle<int> PaginaFaixas::areaTomMais() const    { return medidas().tomMais; }
juce::Rectangle<int> PaginaFaixas::areaTom() const        { return medidas().tom; }

// (v1.15) O tom de cada faixa: um objeto {nome do ficheiro: meios-tons} em faixas.json, na pasta das faixas (só as que não estão a zero).
int PaginaFaixas::tomGuardado (const juce::File& f) const
{
    const auto v = juce::JSON::parse (pasta.getChildFile ("faixas.json"));
    if (const auto* o = v.getDynamicObject())
        return juce::jlimit (-faixa::maxTom, faixa::maxTom, (int) o->getProperty (f.getFileName()));
    return 0;
}

void PaginaFaixas::guardaTom (const juce::File& f, int meiosTons)
{
    const auto ficheiro = pasta.getChildFile ("faixas.json");
    auto v = juce::JSON::parse (ficheiro);
    if (v.getDynamicObject() == nullptr)
    {
        if (meiosTons == 0)
            return;
        v = juce::var (new juce::DynamicObject());
    }
    auto* o = v.getDynamicObject();
    if (meiosTons == 0)
        o->removeProperty (f.getFileName());
    else
        o->setProperty (f.getFileName(), meiosTons);
    if (o->getProperties().isEmpty())
        ficheiro.deleteFile();
    else
        ficheiro.replaceWithText (juce::JSON::toString (v));
}

void PaginaFaixas::mudaTom (int delta)
{
    const auto som = leitor.som();
    if (som == nullptr)
        return;
    const int novo = juce::jlimit (-faixa::maxTom, faixa::maxTom, leitor.estado().tom + delta);
    leitor.setTom (novo);
    guardaTom (som->ficheiro, novo);
    repaint();
}

void PaginaFaixas::paint (juce::Graphics& g)
{
    const auto m = medidas();
    const float k = m.k;
    desenhaCartao (g, getLocalBounds().toFloat(), 8.0f);
    auto botao = [&] (juce::Rectangle<int> r, const juce::String& texto, bool aceso, juce::Colour corTexto)
    {
        g.setColour (aceso ? ac.withAlpha (0.22f) : up2);
        g.fillRoundedRectangle (r.toFloat(), 6.0f * k);
        g.setColour (aceso ? ac : borda2);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f * k, 1.0f);
        g.setColour (corTexto);
        g.setFont (letra (15.0f * k, 700));
        g.drawFittedText (texto, r.reduced (6, 0), juce::Justification::centred, 1, 0.75f);
    };

    // À esquerda: o título, a explicação, «Juntar faixas» e a lista.
    g.setColour (tx2);
    g.setFont (letra (22.0f * k, 700));
    g.drawText ("BACKING TRACKS", m.esquerda.withHeight (juce::roundToInt (30.0f * k)), juce::Justification::centredLeft, false);
    g.setColour (mut);
    g.setFont (letra (13.0f * k, 600));
    g.drawFittedText (T ("As tuas músicas, para tocares por cima: WAV, MP3, FLAC, OGG ou AIFF."),
                      m.esquerda.withTrimmedTop (juce::roundToInt (30.0f * k)).withHeight (juce::roundToInt (26.0f * k)), juce::Justification::centredLeft, 2, 0.8f);
    botao (m.juntar, T ("+ Juntar faixas"), false, tx2);
    if (lista.empty())
    {
        g.setColour (mut);
        g.setFont (letra (15.0f * k, 600));
        g.drawFittedText (T ("Ainda não há faixas. Arrasta as tuas músicas para aqui, ou toca em «Juntar faixas»."),
                          m.linhas.withHeight (juce::roundToInt (70.0f * k)), juce::Justification::centredLeft, 3, 0.9f);
    }
    for (int i = rolado; i < quantas(); ++i)
    {
        const auto r = areaLinha (i);
        if (r.isEmpty())
            break;
        const bool esta = i == atual;
        g.setColour (esta ? up2 : up);
        g.fillRoundedRectangle (r.toFloat(), 6.0f * k);
        if (esta)
        {
            g.setColour (ac);
            g.fillRoundedRectangle (r.toFloat().withWidth (4.0f * k), 2.0f * k);
        }
        g.setColour (esta ? tx2 : tx);
        g.setFont (letra (16.0f * k, esta ? 700 : 600));
        const int wTempo = juce::roundToInt (58.0f * k);
        g.drawFittedText (lista[(size_t) i].nome, r.withTrimmedLeft (juce::roundToInt (14.0f * k)).withTrimmedRight (wTempo + 6), juce::Justification::centredLeft, 1, 0.75f);
        g.setColour (mut);
        g.setFont (letra (13.0f * k, 600));
        g.drawText (tempo (lista[(size_t) i].segundos), r.withLeft (r.getRight() - wTempo).withTrimmedRight (juce::roundToInt (10.0f * k)), juce::Justification::centredRight, false);
    }

    // À direita: a faixa carregada.
    const auto e = leitor.estado();
    const auto som = leitor.som();
    if (som == nullptr)
    {
        g.setColour (mut);
        g.setFont (letra (17.0f * k, 600));
        g.drawFittedText (T ("Escolhe uma faixa à esquerda."), m.direita, juce::Justification::centred, 2, 0.9f);
        return;
    }
    g.setColour (tx2);
    g.setFont (letra (24.0f * k, 600));
    g.drawFittedText (e.titulo, m.direita.withHeight (juce::roundToInt (34.0f * k)), juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (mut);
    g.setFont (letra (14.0f * k, 600));
    g.drawText (tempo (e.pos) + " / " + tempo (e.dura) + (e.velocidade < 99.5f ? "   ·   " + juce::String (juce::roundToInt (e.velocidade)) + "%" : juce::String())
                    + (e.tom != 0 ? "   ·   " + nomeDoTom() + " " + (e.tom > 0 ? "+" : "") + juce::String (e.tom) : juce::String()),
                m.direita.withTrimmedTop (juce::roundToInt (34.0f * k)).withHeight (juce::roundToInt (20.0f * k)), juce::Justification::centredLeft, false);
    // A onda: os picos, o bocado que repete, e onde vai.
    const auto o = m.onda.toFloat();
    g.setColour (up);
    g.fillRoundedRectangle (o, 6.0f * k);
    g.setColour (borda);
    g.drawRoundedRectangle (o.reduced (0.5f), 6.0f * k, 1.0f);
    const auto dentro = o.reduced (8.0f * k, 10.0f * k);
    const float xPos = dentro.getX() + dentro.getWidth() * (float) (e.dura > 0.0 ? e.pos / e.dura : 0.0);
    if (e.repete > 0 && e.dura > 0.0)
    {
        const float xa = dentro.getX() + dentro.getWidth() * (float) (e.a / e.dura);
        const float xb = e.repete == 2 ? dentro.getX() + dentro.getWidth() * (float) (e.b / e.dura) : xPos;
        g.setColour (ac.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xa, dentro.getY(), juce::jmax (xa + 1.0f, xb), dentro.getBottom()));
        g.setColour (ac);
        g.fillRect (xa - 1.0f, dentro.getY(), 2.0f, dentro.getHeight());
        if (e.repete == 2)
            g.fillRect (xb - 1.0f, dentro.getY(), 2.0f, dentro.getHeight());
    }
    const int barras = juce::jlimit (40, faixa::numPicos, (int) (dentro.getWidth() / 3.0f));
    const float passo = dentro.getWidth() / (float) barras;
    for (int b = 0; b < barras; ++b)
    {
        float pico = 0.0f;
        const int de = b * faixa::numPicos / barras, ate = juce::jmax (de + 1, (b + 1) * faixa::numPicos / barras);
        for (int j = de; j < ate && j < (int) som->picos.size(); ++j)
            pico = juce::jmax (pico, som->picos[(size_t) j]);
        const float x = dentro.getX() + passo * (float) b, h = juce::jmax (2.0f, dentro.getHeight() * juce::jmin (1.0f, pico));
        g.setColour (x <= xPos ? ac : mut.withAlpha (0.55f));
        g.fillRect (x, dentro.getCentreY() - h * 0.5f, juce::jmax (1.0f, passo - 1.0f), h);
    }
    g.setColour (tx2);
    g.fillRect (xPos - 1.0f, o.getY() + 4.0f, 2.0f, o.getHeight() - 8.0f);
    // Os botões.
    botao (m.play, e.toca ? T ("Pausar") : T ("Tocar"), e.toca, tx2);
    botao (m.repete, "A-B", e.repete > 0, e.repete > 0 ? tx2 : tx);
    botao (m.velocidade, juce::String (juce::roundToInt (e.velocidade)) + "%", e.velocidade < 99.5f, e.velocidade < 99.5f ? tx2 : tx);
    // (v1.15) O tom: menos, o valor (tocar nele volta a zero) e mais.
    botao (m.tomMenos, juce::String::fromUTF8 ("\xe2\x88\x92"), false, e.tom > -faixa::maxTom ? tx2 : mut);
    botao (m.tom, nomeDoTom() + " " + (e.tom > 0 ? "+" : e.tom < 0 ? juce::String::fromUTF8 ("\xe2\x88\x92") : juce::String()) + juce::String (std::abs (e.tom)), e.tom != 0, e.tom != 0 ? tx2 : tx);
    botao (m.tomMais, "+", false, e.tom < faixa::maxTom ? tx2 : mut);
    g.setColour (mut);
    g.setFont (letra (14.0f * k, 600));
    g.drawFittedText (T ("Tirar da lista"), m.tirar, juce::Justification::centredRight, 1, 0.8f);
    g.setFont (letra (13.0f * k, 600));
    g.drawFittedText (T ("Toca na onda para saltar. A-B: um toque no princípio do bocado e outro no fim; fica a repetir. Tom: meio-tom acima ou abaixo, à mesma velocidade."),
                      m.direita.withTop (m.play.getBottom() + juce::roundToInt (10.0f * k)), juce::Justification::centredLeft, 2, 0.85f);
}

void PaginaFaixas::mouseDown (const juce::MouseEvent& ev)
{
    const auto m = medidas();
    const auto p = ev.getPosition();
    if (m.juntar.contains (p))
    {
        abreEscolha();
        return;
    }
    for (int i = rolado; i < quantas(); ++i)
        if (areaLinha (i).contains (p))
        {
            escolhe (i, true);
            return;
        }
    if (leitor.som() == nullptr)
        return;
    if (m.onda.contains (p))
        mouseDrag (ev);
    else if (m.play.contains (p) && onPlay != nullptr)
        onPlay();
    else if (m.repete.contains (p) && onRepete != nullptr)
        onRepete();
    else if (m.velocidade.contains (p) && onVelocidade != nullptr)
        onVelocidade();
    else if (m.tomMenos.contains (p))
        mudaTom (-1);
    else if (m.tomMais.contains (p))
        mudaTom (1);
    else if (m.tom.contains (p))
        mudaTom (-leitor.estado().tom);
    else if (m.tirar.contains (p))
        tira (atual);
    repaint();
}

void PaginaFaixas::mouseDrag (const juce::MouseEvent& ev)
{
    const auto m = medidas();
    if (leitor.som() == nullptr || ! m.onda.contains (ev.getMouseDownPosition()))
        return;
    const auto dentro = m.onda.toFloat().reduced (8.0f * m.k, 10.0f * m.k);
    leitor.vaiPara (leitor.estado().dura * (double) juce::jlimit (0.0f, 1.0f, (ev.position.x - dentro.getX()) / dentro.getWidth()));
    repaint();
}

void PaginaFaixas::mouseWheelMove (const juce::MouseEvent& ev, const juce::MouseWheelDetails& w)
{
    if (! medidas().esquerda.contains (ev.getPosition()))
        return;
    const auto m = medidas();
    const int cabem = juce::jmax (1, m.linhas.getHeight() / m.hLinha);
    rolado = juce::jlimit (0, juce::jmax (0, quantas() - cabem), rolado - (w.deltaY > 0.0f ? 1 : w.deltaY < 0.0f ? -1 : 0));
    repaint();
}

void PaginaFaixas::visibilityChanged()
{
    if (isVisible())
    {
        refresca();
        startTimerHz (15);
    }
    else
        stopTimer();
}

void PaginaFaixas::timerCallback()
{
    if (leitor.estado().toca)
        repaint();
}

bool PaginaFaixas::isInterestedInFileDrag (const juce::StringArray& ficheiros)
{
    for (const auto& f : ficheiros)
        if (faixa::extensoes().contains (juce::File (f).getFileExtension().toLowerCase()))
            return true;
    return false;
}

void PaginaFaixas::filesDropped (const juce::StringArray& ficheiros, int, int)
{
    juce::Array<juce::File> lidos;
    for (const auto& f : ficheiros)
        lidos.add (juce::File (f));
    importa (lidos);
}

void PaginaFaixas::abreEscolha()
{
    escolha = std::make_unique<juce::FileChooser> (T ("Juntar faixas"), juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    juce::Component::SafePointer<PaginaFaixas> eu (this);
    escolha->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                          [eu] (const juce::FileChooser& fc)
                          {
                              if (eu != nullptr && ! fc.getResults().isEmpty())
                                  eu->importa (fc.getResults());
                          });
}
}
