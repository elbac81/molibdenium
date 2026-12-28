#include "Beta.h"
#include "Palco.h"
#include "Lingua.h"
#include "PastaUtilizador.h"
#include "Registo.h"

using lingua::T;

namespace beta
{
juce::String limpa (const juce::String& escrito)
{
    auto s = escrito.toUpperCase().retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
    if (s.length() == 14 && s.startsWith ("TD"))
        s = s.substring (2);
    if (s.length() != 12)
        return {};
    return "TD-" + s.substring (0, 4) + "-" + s.substring (4, 8) + "-" + s.substring (8, 12);
}

juce::var Estado::paraVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("codigo", codigo);
    o->setProperty ("lugar", lugar);
    o->setProperty ("aberto", aberto);
    o->setProperty ("tocado", tocado);
    return juce::var (o);
}

Estado Estado::deVar (const juce::var& v)
{
    Estado e;
    if (! v.isObject())
        return e;
    e.codigo = limpa (v.getProperty ("codigo", "").toString());
    if (e.codigo.isEmpty())
        return e;
    e.lugar = juce::jlimit (0, total, (int) v.getProperty ("lugar", 0));
    e.aberto = juce::jlimit (0, 1440, (int) v.getProperty ("aberto", 0));
    e.tocado = juce::jlimit (0, e.aberto, (int) v.getProperty ("tocado", 0));
    return e;
}

Estado Estado::le (const juce::File& f)
{
    return f.existsAsFile() ? deVar (juce::JSON::parse (f.loadFileAsString())) : Estado();
}

bool Estado::grava (const juce::File& f) const
{
    if (codigo.isEmpty())
        return ! f.existsAsFile() || f.deleteFile();
    f.getParentDirectory().createDirectory();
    return f.replaceWithText (juce::JSON::toString (paraVar()));
}

juce::File ficheiro()
{
    return pastaUtilizador().getChildFile ("beta.json");
}

static juce::String campo (const juce::String& nome, const juce::String& valor)
{
    return nome + "=" + juce::URL::addEscapeChars (valor, true);
}

juce::String corpoLiga (const juce::String& codigo)
{
    return campo ("codigo", codigo);
}

juce::String corpoUso (const juce::String& codigo, const juce::String& versao, const juce::String& so, int aberto, int tocado)
{
    return campo ("codigo", codigo) + "&" + campo ("versao", versao) + "&" + campo ("so", so)
           + "&aberto=" + juce::String (juce::jmax (0, aberto)) + "&tocado=" + juce::String (juce::jlimit (0, juce::jmax (0, aberto), tocado));
}

juce::String corpoFeedback (const juce::String& codigo, const juce::String& versao, const juce::String& texto)
{
    return campo ("codigo", codigo) + "&" + campo ("versao", versao) + "&" + campo ("texto", texto.substring (0, 4000));
}

Resposta leResposta (const juce::String& json)
{
    Resposta r;
    const auto v = juce::JSON::parse (json);
    if (! v.isObject())
        return r;
    r.chegou = true;
    r.ok = (bool) v.getProperty ("ok", false);
    r.lugar = (int) v.getProperty ("lugar", 0);
    r.erro = v.getProperty ("erro", "").toString();
    return r;
}

Transporte transporteDaRede()
{
    return [] (const juce::String& acao, const juce::String& corpo)
    {
        int estado = 0;
        const auto url = juce::URL (juce::String (endereco) + "?a=" + acao).withPOSTData (corpo);
        const auto resposta = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                                         .withConnectionTimeoutMs (8000)
                                                         .withNumRedirectsToFollow (2)
                                                         .withStatusCode (&estado)
                                                         .withExtraHeaders ("Content-Type: application/x-www-form-urlencoded"));
        return resposta != nullptr ? resposta->readString().substring (0, 600) : juce::String();
    };
}

// --- A conta ----------------------------------------------------------------------------------------------
Conta::Conta (juce::File ondeGuarda, Transporte t, juce::String v, juce::String s)
    : juce::Thread ("Tonedraw beta"), onde (std::move (ondeGuarda)), transporte (std::move (t)), versao (std::move (v)), so (std::move (s))
{
    e = Estado::le (onde);
}

Conta::~Conta()
{
    stopThread (9000);
    if (e.codigo.isNotEmpty())
        e.grava (onde);
}

void Conta::pede (const juce::String& acao, const juce::String& corpo)
{
    if (isThreadRunning() || porRecolher)
        return;
    acaoPedida = acao;
    corpoPedido = corpo;
    respostaLida = {};
    porRecolher = true;
    startThread();
}

void Conta::run()
{
    respostaLida = transporte != nullptr ? transporte (acaoPedida, corpoPedido) : juce::String();
}

void Conta::liga (const juce::String& escrito)
{
    const auto c = limpa (escrito);
    if (c.isEmpty())
    {
        if (onAviso)
            onAviso (Aviso::codigoErrado);
        return;
    }
    codigoPedido = c;
    pede ("liga", corpoLiga (c));
}

void Conta::desliga()
{
    stopThread (9000);
    porRecolher = false;
    e = {};
    segAberto = segTocado = 0.0;
    e.grava (onde);
    if (onAviso)
        onAviso (Aviso::desligado);
}

void Conta::feedback (const juce::String& texto)
{
    const auto t = texto.trim();
    if (! ligado())
        return;
    if (t.length() < 10)
    {
        if (onAviso)
            onAviso (Aviso::feedbackCurto);
        return;
    }
    pede ("feedback", corpoFeedback (e.codigo, versao, t));
}

void Conta::recolhe()
{
    if (! porRecolher || isThreadRunning())
        return;
    porRecolher = false;
    const auto r = leResposta (respostaLida);
    Aviso aviso = Aviso::nada;
    if (acaoPedida == "liga")
    {
        if (r.chegou && r.ok && r.lugar > 0)
        {
            e = {};
            e.codigo = codigoPedido;
            e.lugar = r.lugar;
            e.grava (onde);
            desdeEnvio = 0.0;
            aviso = Aviso::ligado;
            registo::escreve ("Beta: codigo ligado, lugar " + juce::String (r.lugar) + ".");
        }
        else
            aviso = ! r.chegou ? Aviso::semRede : r.erro == "devagar" ? Aviso::devagar : Aviso::codigoErrado;
    }
    else if (acaoPedida == "uso")
    {
        if (r.chegou && r.ok)
        {
            e.aberto = juce::jmax (0, e.aberto - abertoPedido);
            e.tocado = juce::jlimit (0, e.aberto, e.tocado - tocadoPedido);
            e.grava (onde);
        }
        else if (r.chegou && r.erro == "codigo")
        {
            // O código deixou de existir no site (a inscrição foi apagada): deixa de contar e de enviar.
            e.lugar = 0;
            e.aberto = e.tocado = 0;
            e.grava (onde);
            aviso = Aviso::codigoErrado;
            registo::escreve ("Beta: o site ja nao conhece o codigo; deixou de contar.");
        }
        abertoPedido = tocadoPedido = 0;
    }
    else if (acaoPedida == "feedback")
        aviso = r.chegou && r.ok ? Aviso::feedbackEnviado : ! r.chegou ? Aviso::semRede : r.erro == "curto" ? Aviso::feedbackCurto
                : r.erro == "devagar" ? Aviso::devagar : Aviso::codigoErrado;
    if (aviso != Aviso::nada && onAviso)
        onAviso (aviso);
}

void Conta::passo (double segundos, bool comGuitarra)
{
    recolhe();
    if (! ligado() || segundos <= 0.0)
        return;
    segundos = juce::jmin (segundos, 5.0);   // (o computador a dormir não conta como uso)
    segAberto += segundos;
    if (comGuitarra)
        segTocado += segundos;
    desdeEnvio += segundos;
    bool mudou = false;
    while (segAberto >= 60.0)
    {
        segAberto -= 60.0;
        e.aberto = juce::jmin (1440, e.aberto + 1);
        if (segTocado >= 30.0)   // um minuto conta como tocado se teve guitarra em metade dele
            e.tocado = juce::jmin (e.aberto, e.tocado + 1);
        segTocado = 0.0;
        mudou = true;
    }
    if (mudou && e.aberto % 5 == 0)
        e.grava (onde);
    if (e.aberto > 0 && desdeEnvio >= segundosEntreEnvios && ! isThreadRunning() && ! porRecolher)
    {
        desdeEnvio = 0.0;
        abertoPedido = e.aberto;
        tocadoPedido = e.tocado;
        pede ("uso", corpoUso (e.codigo, versao, so, e.aberto, e.tocado));
    }
}

// --- A janela ---------------------------------------------------------------------------------------------
Janela::Janela (Conta& c) : conta (c)
{
    setWantsKeyboardFocus (true);
    using namespace stage::colours;
    for (auto* ed : { &codigo, &texto })
    {
        ed->setFont (stage::mono (15.0f));
        ed->setColour (juce::TextEditor::backgroundColourId, bg);
        ed->setColour (juce::TextEditor::textColourId, fg);
        ed->setColour (juce::TextEditor::outlineColourId, line);
        ed->setColour (juce::TextEditor::focusedOutlineColourId, ac);
        ed->setColour (juce::CaretComponent::caretColourId, fg);
        addChildComponent (ed);
    }
    codigo.setFont (stage::mono (20.0f));
    codigo.setJustification (juce::Justification::centredLeft);
    codigo.setIndents (12, 0);
    texto.setIndents (10, 8);
    codigo.setInputRestrictions (24);
    codigo.setTextToShowWhenEmpty ("TD-XXXX-XXXX-XXXX", muted);
    codigo.onReturnKey = [this] { ligar.onClick(); };
    texto.setMultiLine (true, true);
    texto.setReturnKeyStartsNewLine (true);
    texto.setInputRestrictions (4000);
    for (auto* b : { &ligar, &enviar, &desligar, &fechar, &pagina })
        addChildComponent (b);
    ligar.onClick = [this] { dito = T ("A conferir o código…"); ditoMau = false; repaint(); conta.liga (codigo.getText()); };
    enviar.onClick = [this] { dito = T ("A enviar…"); ditoMau = false; repaint(); conta.feedback (texto.getText()); };
    desligar.onClick = [this] { conta.desliga(); };
    fechar.onClick = [this] { if (onFechar) onFechar(); };
    pagina.onClick = [this] { if (onPagina) onPagina(); };
    conta.onAviso = [this] (Aviso a) { mostra (a); };
    acerta();
}

Janela::~Janela()
{
    conta.onAviso = nullptr;
}

void Janela::mostra (Aviso a)
{
    ditoMau = a == Aviso::codigoErrado || a == Aviso::semRede || a == Aviso::feedbackCurto || a == Aviso::devagar;
    switch (a)
    {
        case Aviso::ligado:          dito = {}; break;
        case Aviso::codigoErrado:    dito = T ("Esse código não existe. Copia-o da tua página em tonedraw.com/beta."); break;
        case Aviso::semRede:         dito = T ("Não deu para chegar ao tonedraw.com. Vê a ligação à internet e tenta outra vez."); break;
        case Aviso::feedbackEnviado: dito = T ("Enviado. Obrigado!"); texto.clear(); break;
        case Aviso::feedbackCurto:   dito = T ("Escreve um pouco mais: pelo menos uma frase."); break;
        case Aviso::devagar:         dito = T ("Muitas tentativas. Espera um pouco e tenta outra vez."); break;
        case Aviso::desligado:       dito = T ("Código desligado. O programa já não envia nada."); codigo.clear(); break;
        case Aviso::nada:            break;
    }
    acerta();
}

void Janela::acerta()
{
    const bool sim = conta.ligado();
    codigo.setVisible (! sim);
    ligar.setVisible (! sim);
    pagina.setVisible (! sim);
    texto.setVisible (sim);
    enviar.setVisible (sim);
    desligar.setVisible (sim);
    fechar.setVisible (true);
    resized();
    repaint();
}

juce::Rectangle<int> Janela::cartao() const
{
    const int w = juce::jmin (620, getWidth() - 32), h = juce::jmin (conta.ligado() ? 470 : 340, getHeight() - 32);
    return getLocalBounds().withSizeKeepingCentre (w, h);
}

void Janela::resized()
{
    auto c = cartao().reduced (24, 20);
    auto fila = c.removeFromBottom (44);
    fechar.setBounds (fila.removeFromRight (120));
    fila.removeFromRight (12);
    if (conta.ligado())
    {
        enviar.setBounds (fila.removeFromRight (juce::jmin (190, fila.getWidth())));
        fila.removeFromRight (12);
        desligar.setBounds (fila.removeFromLeft (juce::jmin (190, fila.getWidth())));
        c.removeFromBottom (40);                      // a linha do aviso
        c.removeFromTop (40 + 12 + 92);               // o título e o texto
        texto.setBounds (c);
    }
    else
    {
        ligar.setBounds (fila.removeFromRight (juce::jmin (160, fila.getWidth())));
        fila.removeFromRight (12);
        pagina.setBounds (fila.removeFromLeft (juce::jmin (250, fila.getWidth())));
        c.removeFromBottom (40);
        codigo.setBounds (c.removeFromBottom (44).withWidth (juce::jmin (300, c.getWidth())));
    }
}

bool Janela::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && onFechar)
        onFechar();
    return true;   // por cima do Palco: as teclas não chegam aos pedais
}

void Janela::paint (juce::Graphics& g)
{
    using namespace stage::colours;
    g.fillAll (juce::Colours::black.withAlpha (0.62f));
    const auto c = cartao().toFloat();
    g.setColour (surface);
    g.fillRoundedRectangle (c, 12.0f);
    g.setColour (line);
    g.drawRoundedRectangle (c.reduced (0.5f), 12.0f, 1.0f);

    auto dentro = c.reduced (24.0f, 20.0f);
    const bool sim = conta.ligado();
    g.setColour (fg);
    stage::drawFitted (g, sim ? T ("BETA TESTER N.º {n} DE {t}").replace ("{n}", juce::String (conta.estado().lugar)).replace ("{t}", juce::String (total))
                              : T ("BETA TESTER"),
                       dentro.removeFromTop (40.0f), 34.0f, juce::Justification::centredLeft);
    dentro.removeFromTop (12.0f);
    dentro.removeFromBottom (44.0f);
    auto aviso = dentro.removeFromBottom (40.0f);
    const auto explica = sim
        ? T ("Com o código ligado, o Tonedraw diz ao tonedraw.com em que dias foi usado e durante quantos minutos (aberto e com guitarra), a versão dele e a do Windows. Mais nada.")
          + "\n\n" + T ("O que funciona, o que não funciona, o que falta? Escreve aqui:")
        : T ("Os primeiros 100 beta testers ficam com o Tonedraw de graça para sempre. Pede um convite em tonedraw.com/beta e cola aqui o teu código.")
          + "\n\n" + T ("Com o código ligado, o Tonedraw diz ao tonedraw.com em que dias foi usado e durante quantos minutos (aberto e com guitarra), a versão dele e a do Windows. Mais nada.")
          + " " + T ("Sem código não envia nada.");
    g.setColour (muted);
    g.setFont (stage::mono (14.0f));
    g.drawFittedText (explica, (sim ? dentro.removeFromTop (92.0f) : dentro.withTrimmedBottom (52.0f)).toNearestInt(), juce::Justification::topLeft, 9, 0.9f);
    if (dito.isNotEmpty())
    {
        g.setColour (ditoMau ? warn : stage::colours::on);
        g.drawFittedText (dito, aviso.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
    }
}

void Janela::Botao::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace stage::colours;
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const auto fundo = cheio ? on : surface2;
    g.setColour (down ? fundo.darker (0.15f) : highlighted ? fundo.brighter (0.08f) : fundo);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (cheio ? on.darker (0.3f) : line);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    g.setColour (cheio ? onInk : fg);
    g.setFont (stage::mono (13.0f));
    g.drawFittedText (T (getButtonText()), getLocalBounds().reduced (6, 0), juce::Justification::centred, 1, 0.85f);
}
}
