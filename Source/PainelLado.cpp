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

    // (21/12/2026) Os filtros da página da Biblioteca (só nos NAM): tocar outra vez tira o filtro.
    const char* nomesFiltros[] { "CLEAN", "CRUNCH", "LEAD", "PEDAIS" };
    for (int i = 0; i < 4; ++i)
    {
        auto& f = filtros[(size_t) i];
        f.texto = juce::String (nomesFiltros[i]);
        f.traduzido = i < 3;   // os nomes dos canais são iguais nas duas línguas
        f.onClick = [this, i] { setFiltro (filtro == i ? -1 : i); };
        addChildComponent (f);
    }
    lista.addMouseListener (&toqueLongo, true);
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
    lista.removeMouseListener (&toqueLongo);
    lista.setModel (nullptr);
}

void PainelLado::setFiltro (int qual)
{
    filtro = juce::jlimit (-1, 3, qual);
    for (int i = 0; i < 4; ++i)
    {
        filtros[(size_t) i].escolhida = i == filtro;
        filtros[(size_t) i].repaint();
    }
    filtra();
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
    if (pagina)
        resized();   // os filtros só nos NAM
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
            {
                // (21/12/2026) Na página da Biblioteca, o filtro por botão: os pedais à parte; CLEAN,
                // CRUNCH e LEAD só os amps dessa categoria.
                if (pagina && filtro >= 0
                    && (filtro == 3 ? ! biblioteca::ePedal (m) : (biblioteca::ePedal (m) || m.categoria != ordem[filtro])))
                    continue;
                if (m.categoria == c && passa (m.nome + " " + m.pastas.joinIntoString (" ") + " " + m.equipamento, palavras))
                    grupo.push_back ({ m.nome, {}, false, m.ficheiro, -1 });
            }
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
            const auto ps = biblioteca::pastasParaMostrar (f, pastaIr).joinIntoString (" / ");
            const auto nome = biblioteca::nomeParaMostrar (pastaIr, f);
            if (! passa (nome + " " + f.getFileNameWithoutExtension() + " " + ps, palavras))
                continue;
            if (ps != pasta && ps.isNotEmpty())
                linhas.push_back ({ ps.toUpperCase(), {}, true, {}, -1 });
            pasta = ps;
            linhas.push_back ({ nome, {}, false, f, -1 });
        }
    }
    vista = assinatura();
    arrumaColunas();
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
      << "|" << (int) locked << "|" << (int) pagina << "|" << filtro;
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

void PainelLado::arrumaColunas()
{
    // Uma coluna no painel estreito; na página da Biblioteca as que couberem (cada uma com 260 px ou
    // mais, até 4). Os títulos ficam numa fila sozinhos; as linhas de cada grupo enchem as filas.
    const int w = lista.getWidth() > 0 ? lista.getWidth() : getWidth();
    colunas = pagina ? juce::jlimit (1, 4, (w + 10) / 270) : 1;
    filasVis.clear();
    for (int i = 0; i < numLinhas(); ++i)
    {
        if (linhas[(size_t) i].titulo || filasVis.empty() || linhas[(size_t) filasVis.back().front()].titulo
            || (int) filasVis.back().size() >= colunas)
            filasVis.push_back ({ i });
        else
            filasVis.back().push_back (i);
    }
}

int PainelLado::linhaEm (int fila, int x) const
{
    if (fila < 0 || fila >= (int) filasVis.size())
        return -1;
    const auto& f = filasVis[(size_t) fila];
    if (f.size() == 1 && (colunas == 1 || linhas[(size_t) f.front()].titulo))
        return f.front();
    const int gap = 10;
    const int cw = (lista.getVisibleRowWidth() - (colunas - 1) * gap) / colunas;
    const int c = x / juce::jmax (1, cw + gap);
    return c >= 0 && c < (int) f.size() ? f[(size_t) c] : -1;
}

void PainelLado::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    const int linha = linhaEm (row, e.x);
    if (e.mods.isPopupMenu())
        menuDaLinha (linha);
    else
        escolhe (linha);
}

void PainelLado::menuDaLinha (int i)
{
    // Os NAM (21/12/2026, pedido do utilizador) e, desde a v1.02, as IR: mudar o nome no programa.
    if (i < 0 || i >= numLinhas() || linhas[(size_t) i].titulo || separador == presets || locked)
        return;
    const auto pasta = separador == nam ? pastaNam : pastaIr;
    const auto ficheiro = linhas[(size_t) i].f;
    const auto nome = linhas[(size_t) i].texto;
    juce::PopupMenu menu;
    menu.addSectionHeader (nome);
    menu.addItem (1, T ("Mudar o nome"));
    const auto proprio = biblioteca::nomeProprio (pasta, ficheiro);
    const bool temProprio = proprio.isNotEmpty() && proprio != biblioteca::nomeDeOrigem (pasta, ficheiro);
    menu.addItem (2, T ("Voltar ao nome original"), temProprio);
    juce::Component::SafePointer<PainelLado> safe (this);
    menu.setLookAndFeel (aspetoDosMenus (*this));
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, pasta, ficheiro, nome] (int escolha)
    {
        if (safe == nullptr || escolha <= 0)
            return;
        auto depois = [safe]
        {
            if (safe == nullptr)
                return;
            safe->releBiblioteca();
            if (safe->onMudou != nullptr)
                safe->onMudou();
        };
        if (escolha == 2)
        {
            biblioteca::escolheNome (pasta, ficheiro, {});
            depois();
        }
        else
            pedeNomeNam (safe.getComponent(), pasta, ficheiro, nome, depois);
    });
}

void PainelLado::ToqueLongo::mouseDown (const juce::MouseEvent& e)
{
    onde = e.getEventRelativeTo (&painel.lista).getPosition();
    if (e.source.isTouch() || e.source.isPen())
        startTimer (550);
}

void PainelLado::ToqueLongo::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 8)
        stopTimer();   // está a rolar a lista
}

void PainelLado::ToqueLongo::timerCallback()
{
    stopTimer();
    const int fila = painel.lista.getRowContainingPosition (onde.x, onde.y);
    if (const auto* comp = painel.lista.getComponentForRowNumber (fila))
        painel.menuDaLinha (painel.linhaEm (fila, onde.x - comp->getX()));
}

void PainelLado::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool)
{
    if (row < 0 || row >= (int) filasVis.size())
        return;
    const auto& f = filasVis[(size_t) row];
    if (f.size() == 1 && (colunas == 1 || linhas[(size_t) f.front()].titulo))
    {
        pintaLinha (g, f.front(), { 0.0f, 0.0f, (float) w, (float) h });
        return;
    }
    const float gap = 10.0f;
    const float cw = ((float) w - (float) (colunas - 1) * gap) / (float) colunas;
    for (size_t k = 0; k < f.size(); ++k)
        pintaLinha (g, f[k], { (float) k * (cw + gap), 0.0f, cw, (float) h });
}

void PainelLado::pintaLinha (juce::Graphics& g, int row, juce::Rectangle<float> r)
{
    const auto& l = linhas[(size_t) row];
    const int w = juce::roundToInt (r.getWidth()), h = juce::roundToInt (r.getHeight());
    juce::Graphics::ScopedSaveState guardaTudo (g);
    g.setOrigin (r.getPosition().toInt());
    r = r.withPosition (0.0f, 0.0f);
    if (l.titulo)
    {
        g.setColour (l.indice == 1 && separador == nam ? ac2 : mut);
        g.setFont (etiqueta (pagina ? 12.0f : 11.0f));
        g.drawFittedText (l.texto, 10, 0, w - 20, h - 5, juce::Justification::bottomLeft, 1, 0.8f);
        return;
    }
    // (v0.88, o Grafite) A linha escolhida: o fundo azul escuro, a risca de destaque à esquerda e o texto branco.
    const bool atual = linhaAtual (row);
    if (pagina)
    {
        // Na página: cada modelo num cartão (com um pouco de ar por baixo).
        r = r.withTrimmedBottom (6.0f);
        if (! atual)
        {
            g.setColour (colours::fundo);
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (borda);
            g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        }
    }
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
    g.setFont (letra (pagina ? 16.5f : 15.0f, 500));
    g.drawFittedText (nome, x + (pagina ? 4 : 0), 0, w - x - 8, juce::roundToInt (r.getHeight()), juce::Justification::centredLeft, pagina ? 2 : 1, pagina ? 0.9f : 0.75f);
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
    // «‹»: recolhe o painel (não na página da Biblioteca).
    if (! pagina)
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
    recolher.setVisible (! pagina);
    lista.setRowHeight (pagina ? 52 : 34);
    for (int i = 0; i < 4; ++i)
        filtros[(size_t) i].setVisible (pagina && separador == nam);
    if (pagina)
    {
        // A página da Biblioteca: os separadores e a procura numa fila, os filtros por baixo (nos NAM),
        // a lista; em baixo o Gravar e «···».
        r = getLocalBounds().reduced (16);
        auto topo = r.removeFromTop (44);
        abasArea = topo.removeFromLeft (juce::jmin (380, topo.getWidth() / 2));
        auto dentro = abasArea.reduced (4);
        const int w = dentro.getWidth() / 3;
        for (int i = 0; i < 3; ++i)
            abas[(size_t) i].setBounds (i < 2 ? dentro.removeFromLeft (w) : dentro);
        topo.removeFromLeft (16);
        procuraArea = topo;
        procura.setBounds (procuraArea.reduced (10, 6));
        r.removeFromTop (12);
        if (separador == nam)
        {
            auto fila = r.removeFromTop (40);
            const int gap = 10, wf = (fila.getWidth() - 3 * gap) / 4;
            for (int i = 0; i < 4; ++i)
            {
                filtros[(size_t) i].setBounds (i < 3 ? fila.removeFromLeft (wf) : fila);
                fila.removeFromLeft (gap);
            }
            r.removeFromTop (12);
        }
        auto baixo = r.removeFromBottom (40);
        tudo.setBounds (baixo.removeFromRight (44));
        baixo.removeFromRight (8);
        fundo = baixo.removeFromLeft (juce::jmin (260, baixo.getWidth()));
        r.removeFromBottom (10);
        lista.setBounds (r);
        arrumaColunas();
        lista.updateContent();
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
    arrumaColunas();
    lista.updateContent();
}
}
