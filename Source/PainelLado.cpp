// O painel do lado (v0.67, ecrã R1; ver Palco.h): PRESETS · NAM · IR, a procura e a lista.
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
    const char* nomes[] { "PRESETS", "NAM", "IR" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = abas[(size_t) i];
        b.texto = juce::String (nomes[i]);
        b.soToque = true;   // desenha-os o painel (sublinhado no escolhido)
        // (v0.88) Com o painel fechado, um toque num separador abre-o nesse separador.
        b.onClick = [this, i]
        {
            setSeparador (i);
            if (recolhido && onRecolher != nullptr)
                onRecolher();
        };
        addAndMakeVisible (b);
    }
    recolher.soToque = true;   // a seta desenha-a o painel
    recolher.onClick = [this] { if (onRecolher != nullptr) onRecolher(); };
    addAndMakeVisible (recolher);
    tudo.soToque = true;       // os três pontos desenha-os o painel
    tudo.onClick = [this] { if (onTudo != nullptr) onTudo (separador); };
    addAndMakeVisible (tudo);

    procura.setFont (letra (14.5f, 500));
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
    // (v0.88) A caixa da procura (cantos redondos) desenha-a o painel; o campo fica sem fundo nem contorno.
    procura.setTextToShowWhenEmpty (T ("Procurar…"), mut);
    procura.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    procura.setColour (juce::TextEditor::textColourId, tx2);
    procura.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    procura.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    procura.applyColourToAllText (tx2);
    repaint();
}

int PainelLado::canal() const
{
    return juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
}

void PainelLado::setSeparador (int s)
{
    separador = juce::jlimit (0, 2, s);
    for (int i = 0; i < 3; ++i)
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
    proc.setNamNivelTipico (biblioteca::nivelTipico (modelos));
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
    if (recolhido)
        repaint();   // (fechado, o painel mostra o nome do preset que toca)
}

juce::String PainelLado::assinatura() const
{
    // O que, mudando, obriga a refazer a lista ou a repintá-la.
    juce::String a (separador);
    a << "|" << proc.presets.getCurrent() << "|" << proc.presets.getNames().joinIntoString ("/")
      << "|" << canal()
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
        case nam:     return l.f == proc.getNamModelFile (canal());
        default:      return l.f == proc.getImpulseResponseFile (canal());
    }
}

void PainelLado::escolhe (int i)
{
    if (i < 0 || i >= numLinhas() || linhas[(size_t) i].titulo)
        return;
    if (locked && separador != presets)   // em Live mode só se escolhem os patches
        return;
    const auto l = linhas[(size_t) i];
    if (separador == presets)
        proc.presets.load (l.texto);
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
        g.setColour (l.indice == 1 && separador == nam ? ac2 : mut);
        g.setFont (etiqueta (11.0f));
        g.drawFittedText (l.texto, 10, 0, w - 20, h - 5, juce::Justification::bottomLeft, 1, 0.8f);
        return;
    }
    // (v0.88, o Grafite) A linha escolhida: o fundo azul escuro, a risca de destaque à esquerda e o texto branco.
    const bool atual = linhaAtual (row);
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h);
    if (atual)
    {
        juce::Path forma;
        forma.addRoundedRectangle (r, 5.0f);
        g.setColour (acf);
        g.fillPath (forma);
        juce::Graphics::ScopedSaveState guarda (g);
        g.reduceClipRegion (forma);
        g.setColour (ac);
        g.fillRect (r.withWidth (2.0f));
    }
    int x = 10;
    if (l.sub.isNotEmpty())
    {
        g.setColour (mut);
        g.setFont (letra (12.0f, 600));
        g.drawText (l.sub, x, 0, 22, h, juce::Justification::centredLeft, false);
        x += 24;
    }
    const auto nome = separador == presets ? lingua::nomeDePreset (l.texto) : l.texto;
    g.setColour (atual ? (ambienteClaro() ? tx2 : juce::Colours::white) : tx2);
    g.setFont (letra (15.0f, 500));
    g.drawFittedText (nome, x, 0, w - x - 8, h, juce::Justification::centredLeft, 1, 0.75f);
}

void PainelLado::paint (juce::Graphics& g)
{
    // (v0.88, o Grafite; maquete final) Aberto: os separadores numa caixa (o escolhido um tom acima), «‹»,
    // a procura, a lista e em baixo o Gravar com «···». Fechado: uma tira com «›», os separadores ao alto
    // e, em baixo, o nome do preset que toca.
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r, 8.0f);
    const auto seta = [&] (juce::Rectangle<float> c, bool paraDireita, juce::Colour cor)
    {
        const float s = 4.5f, x = c.getCentreX(), y = c.getCentreY();
        juce::Path p;
        const float d = paraDireita ? s * 0.5f : -s * 0.5f;
        p.startNewSubPath (x - d, y - s);
        p.lineTo (x + d, y);
        p.lineTo (x - d, y + s);
        g.setColour (cor);
        g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const auto aoAlto = [&] (const juce::String& texto, juce::Rectangle<float> c)
    {
        // O texto de baixo para cima: roda 90° à volta do centro da zona.
        juce::Graphics::ScopedSaveState guarda (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, c.getCentreX(), c.getCentreY()));
        g.drawFittedText (texto, juce::Rectangle<float> (c.getHeight(), c.getWidth()).withCentre (c.getCentre()).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    };
    // A caixa dos separadores.
    g.setColour (colours::fundo);
    g.fillRoundedRectangle (abasArea.toFloat(), 6.0f);
    g.setFont (letra (12.5f, 600));
    for (int i = 0; i < 3; ++i)
    {
        const auto& b = abas[(size_t) i];
        const auto c = b.getBounds().toFloat();
        const bool esc = i == separador;
        if (esc)
        {
            g.setColour (up2);
            g.fillRoundedRectangle (c, 4.0f);
        }
        g.setColour (esc ? tx2 : mut);
        if (recolhido)
            aoAlto (misto (b.texto), c);
        else
            g.drawFittedText (misto (b.texto), c.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }
    if (recolhido)
    {
        // «›» num botão com contorno.
        const auto c = recolher.getBounds().toFloat().reduced (0.5f);
        if (recolher.estaCarregada())
        {
            g.setColour (up2);
            g.fillRoundedRectangle (c, 6.0f);
        }
        g.setColour (borda);
        g.drawRoundedRectangle (c, 6.0f, 1.0f);
        seta (c, true, tx);
        // O preset que toca, ao alto, em baixo.
        const auto nome = lingua::nomeDePreset (proc.presets.getCurrent());
        const float livre = r.getBottom() - 12.0f - ((float) abasArea.getBottom() + 16.0f);
        if (nome.isNotEmpty() && livre > 50.0f)
        {
            const auto f = letra (13.5f, 600);
            const float h = juce::jmin (livre, juce::GlyphArrangement::getStringWidth (f, nome) + 24.0f);
            const auto c2 = juce::Rectangle<float> (30.0f, h).withCentre ({ r.getCentreX(), r.getBottom() - 12.0f - h * 0.5f });
            juce::Path forma;
            forma.addRoundedRectangle (c2, 5.0f);
            g.setColour (acf);
            g.fillPath (forma);
            {
                juce::Graphics::ScopedSaveState guarda (g);
                g.reduceClipRegion (forma);
                g.setColour (ac);
                g.fillRect (c2.withHeight (2.0f));
            }
            g.setColour (ambienteClaro() ? tx2 : juce::Colours::white);
            g.setFont (f);
            aoAlto (nome, c2.reduced (0.0f, 8.0f));
        }
        return;
    }
    // «‹»: recolhe o painel.
    {
        const auto c = recolher.getBounds().toFloat();
        if (recolher.estaCarregada())
        {
            g.setColour (up2);
            g.fillRoundedRectangle (c.reduced (1.0f, 3.0f), 5.0f);
        }
        seta (c, false, mut);
    }
    // A caixa da procura.
    g.setColour (colours::fundo);
    g.fillRoundedRectangle (procuraArea.toFloat(), 6.0f);
    g.setColour (borda);
    g.drawRoundedRectangle (procuraArea.toFloat().reduced (0.5f), 6.0f, 1.0f);
    // «···»: a lista inteira do separador.
    {
        const auto c = tudo.getBounds().toFloat().reduced (0.5f);
        g.setColour (tudo.estaCarregada() ? up2 : sup);
        g.fillRoundedRectangle (c, 6.0f);
        g.setColour (borda);
        g.drawRoundedRectangle (c, 6.0f, 1.0f);
        g.setColour (tx2);
        for (int k = -1; k <= 1; ++k)
            g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre ({ c.getCentreX() + (float) k * 6.0f, c.getCentreY() }));
    }
    if (linhas.empty())
    {
        g.setColour (mut);
        g.setFont (letra (13.5f, 500));
        const auto texto = separador == nam ? T ("Sem modelos NAM na biblioteca.")
                         : separador == ir ? T ("Sem IR na biblioteca.") : T ("Sem patches.");
        g.drawFittedText (texto, lista.getBounds().reduced (12, 0).withHeight (60), juce::Justification::centred, 3, 0.8f);
    }
}

void PainelLado::resized()
{
    auto r = getLocalBounds().reduced (10);
    const bool aberto = ! recolhido;
    procura.setVisible (aberto);
    lista.setVisible (aberto);
    tudo.setVisible (aberto);
    recolher.texto = juce::String::fromUTF8 (aberto ? "‹" : "›");
    if (! aberto)
    {
        // Fechado: «›» em cima e os três separadores ao alto, numa caixa.
        const int cx = getWidth() / 2;
        recolher.setBounds (juce::Rectangle<int> (34, 34).withCentre ({ cx, 10 + 17 }));
        const auto f = letra (12.5f, 600);
        int y = recolher.getBottom() + 12 + 3;
        const int y0 = y - 3;
        for (int i = 0; i < 3; ++i)
        {
            const int h = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, misto (abas[(size_t) i].texto))) + 22;
            abas[(size_t) i].setBounds (cx - 13, y, 26, h);
            y += h + 3;
        }
        abasArea = { cx - 16, y0, 32, y - y0 };
        procuraArea = {};
        fundo = {};
        return;
    }
    auto topo = r.removeFromTop (34);
    recolher.setBounds (topo.removeFromRight (28));
    topo.removeFromRight (2);
    abasArea = topo;
    // Os três separadores dividem a caixa.
    auto dentro = topo.reduced (3);
    const int w = dentro.getWidth() / 3;
    for (int i = 0; i < 3; ++i)
        abas[(size_t) i].setBounds (i < 2 ? dentro.removeFromLeft (w) : dentro);
    r.removeFromTop (10);
    procuraArea = r.removeFromTop (34);
    procura.setBounds (procuraArea.reduced (7, 3));
    r.removeFromTop (6);
    // O fundo: o Gravar do Palco e «···».
    auto baixo = r.removeFromBottom (34);
    tudo.setBounds (baixo.removeFromRight (38));
    baixo.removeFromRight (8);
    fundo = baixo;
    r.removeFromBottom (8);
    lista.setBounds (r);
}
}
