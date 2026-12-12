// O painel do lado (v0.67, ecrã R1; ver Palco.h): PRESETS · SETLIST · NAM · IR, a procura e a lista.
#include "Palco.h"
#include "Lingua.h"
#include "PresetManager.h"

namespace stage
{
using namespace colours;
using lingua::T;

namespace
{
    juce::Font etiqueta (float px)
    {
        return letra (px, 600).withExtraKerningFactor (0.6f / 11.0f);
    }

    // A procura: todas as palavras, por qualquer ordem, sem maiúsculas.
    bool passa (const juce::String& texto, const juce::StringArray& palavras)
    {
        const auto t = texto.toLowerCase();
        for (const auto& w : palavras)
            if (! t.contains (w))
                return false;
        return true;
    }
}

PainelLado::PainelLado (BactoneProcessor& p, juce::File nam, juce::File irs)
    : proc (p), pastaNam (std::move (nam)), pastaIr (std::move (irs))
{
    const char* nomes[] { "PRESETS", "SETLIST", "NAM", "IR" };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = abas[(size_t) i];
        b.texto = juce::String (nomes[i]);
        b.soToque = true;   // desenha-os o painel (sublinhado no escolhido)
        b.onClick = [this, i] { setSeparador (i); };
        addAndMakeVisible (b);
    }
    recolher.soToque = true;   // a seta desenha-a o painel
    recolher.onClick = [this] { if (onRecolher != nullptr) onRecolher(); };
    addAndMakeVisible (recolher);
    tudo.soToque = true;       // os três pontos desenha-os o painel
    tudo.onClick = [this] { if (onTudo != nullptr) onTudo (separador); };
    addAndMakeVisible (tudo);

    procura.setFont (letra (14.0f, 600));
    cores();
    procura.onTextChange = [this] { filtra(); };
    procura.onEscapeKey = [this] { procura.setText ({}, true); filtra(); };
    addAndMakeVisible (procura);

    lista.setModel (this);
    lista.setRowHeight (34);
    lista.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    lista.setOutlineThickness (0);
    addAndMakeVisible (lista);
    setSeparador (presets);
    startTimer (400);
}

PainelLado::~PainelLado()
{
    lista.setModel (nullptr);
}

void PainelLado::cores()
{
    procura.setTextToShowWhenEmpty (T ("Procurar…"), mut);
    procura.setColour (juce::TextEditor::backgroundColourId, fundo2);
    procura.setColour (juce::TextEditor::textColourId, tx2);
    procura.setColour (juce::TextEditor::outlineColourId, borda2);
    procura.setColour (juce::TextEditor::focusedOutlineColourId, ac);
    procura.applyColourToAllText (tx2);
    repaint();
}

int PainelLado::canal() const
{
    return juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
}

void PainelLado::setSeparador (int s)
{
    separador = juce::jlimit (0, 3, s);
    for (int i = 0; i < 4; ++i)
    {
        abas[(size_t) i].escolhida = i == separador;
        abas[(size_t) i].repaint();
    }
    if ((separador == nam || separador == ir) && ! lidos)
        releBiblioteca();
    filtra();
}

void PainelLado::releBiblioteca()
{
    modelos = biblioteca::modelosNam (pastaNam);
    ficheirosIr = biblioteca::irs (pastaIr);
    lidos = true;
    if (separador == nam || separador == ir)
        filtra();
}

void PainelLado::filtra()
{
    juce::StringArray palavras;
    palavras.addTokens (procura.getText().toLowerCase(), " ", "");
    palavras.removeEmptyStrings();
    linhas.clear();
    if (separador == presets)
    {
        const auto nomes = proc.presets.getNames();
        const auto fabrica = PresetManager::factoryNames();
        for (const bool deFabrica : { false, true })
        {
            std::vector<Linha> grupo;
            for (const auto& n : nomes)
                if (fabrica.contains (n) == deFabrica && passa (n + " " + lingua::nomeDePreset (n), palavras))
                    grupo.push_back ({ n, {}, false, {}, -1 });
            if (grupo.empty())
                continue;
            linhas.push_back ({ deFabrica ? T ("DE FÁBRICA") : T ("OS MEUS PATCHES"), {}, true, {}, -1 });
            linhas.insert (linhas.end(), grupo.begin(), grupo.end());
        }
    }
    else if (separador == setlist)
    {
        const auto s = proc.getSetlist();
        for (int i = 0; i < s.size(); ++i)
            if (passa (s[i] + " " + lingua::nomeDePreset (s[i]), palavras))
                linhas.push_back ({ s[i], juce::String (i + 1), false, {}, i });
    }
    else if (separador == nam)
    {
        // v0.73: arrumados por canal (Limpo, Crunch, Distorcido), o do canal à vista primeiro;
        // dentro de cada um, pela ordem da biblioteca. O título do canal à vista tem indice 1.
        using biblioteca::Categoria;
        const Categoria ordem[] = { Categoria::limpo, Categoria::crunch, Categoria::distorcido };
        const auto atual = ordem[canal()];
        std::vector<Categoria> cats { atual };
        for (auto c : ordem)
            if (c != atual)
                cats.push_back (c);
        for (auto c : cats)
        {
            std::vector<Linha> grupo;
            for (const auto& m : modelos)
                if (m.categoria == c && passa (m.nome + " " + m.pastas.joinIntoString (" ") + " " + m.equipamento, palavras))
                    grupo.push_back ({ m.nome, {}, false, m.ficheiro, -1 });
            if (grupo.empty())
                continue;
            linhas.push_back ({ biblioteca::nomeCategoria (c).toUpperCase(), {}, true, {}, c == atual ? 1 : -1 });
            linhas.insert (linhas.end(), grupo.begin(), grupo.end());
        }
    }
    else
    {
        juce::String pasta = "\x01";
        for (const auto& f : ficheirosIr)
        {
            const auto ps = biblioteca::subpastas (f, pastaIr).joinIntoString (" / ");
            if (! passa (f.getFileNameWithoutExtension() + " " + ps, palavras))
                continue;
            if (ps != pasta && ps.isNotEmpty())
                linhas.push_back ({ ps.toUpperCase(), {}, true, {}, -1 });
            pasta = ps;
            linhas.push_back ({ f.getFileNameWithoutExtension(), {}, false, f, -1 });
        }
    }
    vista = assinatura();
    lista.updateContent();
    lista.repaint();
}

juce::String PainelLado::assinatura() const
{
    // O que, mudando, obriga a refazer a lista ou a repintá-la.
    juce::String a (separador);
    a << "|" << proc.presets.getCurrent() << "|" << proc.presets.getNames().joinIntoString ("/")
      << "|" << proc.getSetlist().joinIntoString ("/") << "|" << proc.getSetlistIndex() << "|" << canal()
      << "|" << proc.getNamModelFile (canal()).getFullPathName() << "|" << proc.getImpulseResponseFile (canal()).getFullPathName()
      << "|" << (int) locked;
    return a;
}

void PainelLado::timerCallback()
{
    if (isShowing() && assinatura() != vista)
        filtra();
}

bool PainelLado::linhaAtual (int i) const
{
    if (i < 0 || i >= numLinhas() || linhas[(size_t) i].titulo)
        return false;
    const auto& l = linhas[(size_t) i];
    switch (separador)
    {
        case presets: return l.texto == proc.presets.getCurrent();
        case setlist: return l.indice == proc.getSetlistIndex();
        case nam:     return l.f == proc.getNamModelFile (canal());
        default:      return l.f == proc.getImpulseResponseFile (canal());
    }
}

void PainelLado::escolhe (int i)
{
    if (i < 0 || i >= numLinhas() || linhas[(size_t) i].titulo)
        return;
    if (locked && separador != setlist)
        return;
    const auto l = linhas[(size_t) i];
    if (separador == presets)
        proc.presets.load (l.texto);
    else if (separador == setlist)
        proc.setlistGo (l.indice);
    else if (separador == nam)
    {
        if (proc.getNamModelFile (canal()) != l.f)
        {
            juce::String erro;
            if (! proc.loadNamModel (canal(), l.f, erro))
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Tonedraw",
                                                        l.f.getFileNameWithoutExtension() + ": " + erro);
                return;
            }
            biblioteca::juntaRecente (pastaNam, l.f);
        }
    }
    else if (onIr == nullptr || ! onIr (l.f))
        return;
    filtra();
    if (onMudou != nullptr)
        onMudou();
}

void PainelLado::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    escolhe (row);
}

void PainelLado::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= numLinhas())
        return;
    const auto& l = linhas[(size_t) row];
    if (l.titulo)
    {
        g.setColour (l.indice == 1 && separador == nam ? ac3 : mut);
        g.setFont (etiqueta (10.5f));
        g.drawFittedText (l.texto, 10, 0, w - 20, h - 4, juce::Justification::bottomLeft, 1, 0.8f);
        return;
    }
    const bool atual = linhaAtual (row);
    const auto r = juce::Rectangle<float> (4.0f, 2.0f, (float) w - 8.0f, (float) h - 4.0f);
    if (atual)
    {
        g.setColour (acf);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (ac);
        g.fillRoundedRectangle (r.withWidth (3.0f), 1.5f);
    }
    int x = 12;
    if (l.sub.isNotEmpty())
    {
        g.setColour (mut);
        g.setFont (letra (12.0f, 700));
        g.drawText (l.sub, x, 0, 22, h, juce::Justification::centredLeft, false);
        x += 24;
    }
    const auto nome = separador == presets || separador == setlist ? lingua::nomeDePreset (l.texto) : l.texto;
    g.setColour (atual ? ac3 : tx2);
    g.setFont (letra (14.0f, atual ? 800 : 600));
    g.drawFittedText (nome, x, 0, w - x - 10, h, juce::Justification::centredLeft, 1, 0.75f);
}

void PainelLado::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r, 12.0f);
    // A seta de recolher («‹» aberto, «›» recolhido).
    {
        const auto c = recolher.getBounds().toFloat();
        if (recolher.estaCarregada())
        {
            g.setColour (tx.withAlpha (0.08f));
            g.fillRoundedRectangle (c, 6.0f);
        }
        const float s = 5.0f, x = c.getCentreX(), y = c.getCentreY();
        juce::Path p;
        const float d = recolhido ? s * 0.5f : -s * 0.5f;
        p.startNewSubPath (x - d, y - s);
        p.lineTo (x + d, y);
        p.lineTo (x - d, y + s);
        g.setColour (tx);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (recolhido)
        return;
    // Os separadores: o nome (encolhe para caber) e o escolhido com a cor de destaque e um traço.
    for (int i = 0; i < 4; ++i)
    {
        const auto& b = abas[(size_t) i];
        const auto c = b.getBounds();
        const bool esc = i == separador;
        g.setColour (esc ? ac3 : mut);
        g.setFont (etiqueta (11.0f).withExtraKerningFactor (0.03f));
        g.drawFittedText (b.texto, c.reduced (2, 0), juce::Justification::centred, 1, 0.6f);
        g.setColour (esc ? ac : borda);
        g.fillRect (juce::Rectangle<int> (c.getX(), c.getBottom() - (esc ? 2 : 1), c.getWidth(), esc ? 2 : 1));
    }
    // «···»: a lista inteira do separador.
    {
        const auto c = tudo.getBounds().toFloat();
        g.setColour (tudo.estaCarregada() ? tx.withAlpha (0.08f) : juce::Colours::transparentBlack);
        g.fillRoundedRectangle (c.reduced (1.0f), c.getHeight() * 0.5f);
        g.setColour (borda2);
        g.drawRoundedRectangle (c.reduced (1.0f), c.getHeight() * 0.5f, 1.0f);
        g.setColour (tx);
        for (int k = -1; k <= 1; ++k)
            g.fillEllipse (juce::Rectangle<float> (3.6f, 3.6f).withCentre ({ c.getCentreX() + (float) k * 7.0f, c.getCentreY() }));
    }
    if (linhas.empty())
    {
        g.setColour (mut);
        g.setFont (letra (13.0f, 600));
        const auto texto = separador == setlist ? T ("A setlist está vazia: junte patches em ⚙.")
                         : separador == nam ? T ("Sem modelos NAM na biblioteca.")
                         : separador == ir ? T ("Sem IR na biblioteca.") : T ("Sem patches.");
        g.drawFittedText (texto, lista.getBounds().reduced (12, 0).withHeight (60), juce::Justification::centred, 3, 0.8f);
    }
}

void PainelLado::resized()
{
    auto r = getLocalBounds().reduced (8);
    const bool aberto = ! recolhido;
    for (auto& b : abas)
        b.setVisible (aberto);
    procura.setVisible (aberto);
    lista.setVisible (aberto);
    tudo.setVisible (aberto);
    recolher.texto = juce::String::fromUTF8 (aberto ? "‹" : "›");
    if (! aberto)
    {
        recolher.setBounds (r.removeFromTop (30));
        fundo = {};
        return;
    }
    auto topo = r.removeFromTop (30);
    recolher.setBounds (topo.removeFromRight (26));
    topo.removeFromRight (4);
    // Os quatro separadores dividem o que sobra.
    const int w = topo.getWidth() / 4;
    for (int i = 0; i < 4; ++i)
        abas[(size_t) i].setBounds (i < 3 ? topo.removeFromLeft (w) : topo);
    r.removeFromTop (8);
    procura.setBounds (r.removeFromTop (32));
    r.removeFromTop (6);
    // O fundo: o Gravar do Palco e o «⚙».
    auto baixo = r.removeFromBottom (36);
    tudo.setBounds (baixo.removeFromRight (40));
    baixo.removeFromRight (6);
    fundo = baixo;
    r.removeFromBottom (6);
    lista.setBounds (r);
}
}
