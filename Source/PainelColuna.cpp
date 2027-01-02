// O painel da coluna e a faixa das ações (v0.53, a proposta 6D; ver Palco.h).
#include "Palco.h"
#include "Lingua.h"
#include "Icones.h"
#include "BinaryData_pedais.h"

namespace stage
{
using namespace colours;
using lingua::T;

namespace
{
    const char* const nomesCanais[] { "CLEAN", "CRUNCH", "LEAD" };

    // As etiquetas pequenas (como as do Palco): 600, letras espaçadas.
    juce::Font fonteEtiqueta (float px)
    {
        return letra (px, 600).withExtraKerningFactor (0.6f / 11.0f);
    }
}

// --- O painel ---

PainelColuna::PainelColuna()
{
    ligar.comLed = true;
    ligar.onClick = [this] { if (onLigar != nullptr) onLigar(); };
    // (13/12/2026, pedido do utilizador: dois botões em vez do interruptor) Uma coluna para todos os
    // canais | Colunas separadas; o escolhido fica aceso, e só o outro muda.
    mesmaBotao.texto = juce::String::fromUTF8 ("Uma coluna para todos os canais");
    separadasBotao.texto = juce::String::fromUTF8 ("Colunas separadas");
    mesmaBotao.onClick = [this] { if (! locked && ! mesma && onMesma != nullptr) onMesma(); };
    separadasBotao.onClick = [this] { if (! locked && (mesma || caixa) && onMesma != nullptr) onMesma(); };   // (na caixa: «Por canal» liga e desliga)
    const juce::String textos[] { "Escolher IR", "Importar IR", "Sem IR" };
    for (size_t i = 0; i < acoes.size(); ++i)
    {
        acoes[i].texto = textos[i];
        acoes[i].onClick = [this, i]
        {
            if (locked)
                return;
            const std::function<void()>* f[] { &onEscolherIr, &onImportarIr, &onSemIr };
            if (*f[i] != nullptr)
                (*f[i])();
        };
    }
    // ‹ › à volta do nome da IR (v0.56; o utilizador: «uns botõezinhos para a esquerda e para a direita»).
    irAnterior.onClick = [this] { if (! locked && onPassoIr != nullptr) onPassoIr (-1); };
    irSeguinte.onClick = [this] { if (! locked && onPassoIr != nullptr) onPassoIr (1); };
    // v0.59 (o utilizador: «a cabinet pode ser também tipo um pedal, com botões para mudar esquerda e
    // direita»): os ‹ › são dois pisadores em baixo, desenhados pelo painel (as pílulas ficam só como
    // zona de toque).
    irAnterior.soToque = irSeguinte.soToque = true;
    pe = juce::ImageCache::getFromMemory (pedais::footswitch_png, pedais::footswitch_pngSize);
    for (auto* p : { &ligar, &mesmaBotao, &separadasBotao, &irAnterior, &irSeguinte })
        addAndMakeVisible (p);
    for (auto& a : acoes)
        addAndMakeVisible (a);
    // (v1.23) As duas páginas, e o segundo microfone.
    abas[0].texto = "Canais";
    abas[1].texto = "Som";
    segundaBotoes[0].texto = "Escolher IR";
    segundaBotoes[1].texto = "Tirar";
    for (int i = 0; i < 2; ++i)
        abas[(size_t) i].onClick = [this, i] { mostraPagina (i); };
    segundaBotoes[0].onClick = [this] { if (! locked && onEscolherSegunda != nullptr) onEscolherSegunda(); };
    segundaBotoes[1].onClick = [this] { if (! locked && onTirarSegunda != nullptr) onTirarSegunda(); };
    segundaBotoes[2].onClick = [this] { if (! locked && onPassoSegunda != nullptr) onPassoSegunda (-1); };
    segundaBotoes[3].onClick = [this] { if (! locked && onPassoSegunda != nullptr) onPassoSegunda (1); };
    segundaBotoes[2].soToque = segundaBotoes[3].soToque = true;
    completo.texto = "COMPLETO";
    completo.botao = true;
    completo.escolhida = true;
    completo.setComponentID ("completo:");
    completo.onClick = [this] { if (onSimples != nullptr) onSimples (! simples); };
    addChildComponent (completo);
    for (auto& b : abas)
        addChildComponent (b);
    for (auto& b : segundaBotoes)
        addChildComponent (b);
}

void PainelColuna::criaBotoes (juce::AudioProcessorValueTreeState& params)
{
    const std::pair<const char*, const char*> lista[] { { "cab_mix", "Microfones" }, { "cab_corpo", "Corpo" }, { "cab_lowcut", "Corte de graves" }, { "cab_highcut", "Corte de agudos" },
                                                        { "cab_cone", "Altifalante" }, { "cab_sala", "Sala" }, { "cab_dobra", "Dobra" } };
    for (const auto& [id, nome] : lista)
    {
        botoes.push_back (std::make_unique<AmpKnob> (*params.getParameter (id), lingua::N (nome)));
        addChildComponent (*botoes.back());
    }
    botoes[0]->apagado = true;   // (até haver um segundo microfone)
}

void PainelColuna::setSegunda (const juce::String& nome, bool tem)
{
    if (nome == segundaNome && tem == temSegunda)
        return;
    segundaNome = nome;
    temSegunda = tem;
    if (! botoes.empty())
    {
        botoes[0]->apagado = ! tem;
        botoes[0]->repaint();
    }
    resized();
    repaint();
}

void PainelColuna::refreshBotoes()
{
    // (v1.29) Nos simples, quantos dos escondidos estão mexidos.
    int mexidos = simples && temSegunda ? 1 : 0;
    for (auto& b : botoes)
        if (simples && juce::StringArray { "cab_cone", "cab_sala", "cab_dobra" }.contains (b->getParamId()) && b->getValor() > 0.004f)
            ++mexidos;
    const auto texto = T ("COMPLETO") + (mexidos > 0 ? juce::String::fromUTF8 (" · ") + juce::String (mexidos) : juce::String());
    completo.traduzido = true;
    if (completo.texto != texto)
    {
        completo.texto = texto;
        resized();
        completo.repaint();
    }
    if (pagina == 1)
        for (auto& b : botoes)
        {
            b->locked = locked;
            b->refresh();
        }
}

void PainelColuna::setSimples (bool s)
{
    if (s == simples)
        return;
    simples = s;
    completo.escolhida = ! s;
    resized();
    repaint();
}

void PainelColuna::mostraPagina (int p)
{
    if (p == pagina)
        return;
    pagina = p;
    resized();
    repaint();
}

void PainelColuna::set (const std::array<Canal, 3>& novos, int tocar, int esc, bool lig, bool mes)
{
    esc = juce::jlimit (0, 2, esc);
    if (novos == canais && tocar == aTocar && esc == escolhido && lig == ligada && mes == mesma)
        return;
    canais = novos;
    aTocar = tocar;
    escolhido = esc;
    ligada = lig;
    mesma = mes;
    ligar.ligada = ligada;
    ligar.texto = ligada ? "LIGADO" : "DESLIGADO";
    mesmaBotao.escolhida = mesma;
    separadasBotao.escolhida = ! mesma;
    for (auto* p : { &ligar, &mesmaBotao, &separadasBotao })
        p->repaint();
    resized();   // (o LIGADO / DESLIGADO muda de largura)
    repaint();
}

// Os dois botões lado a lado: o primeiro com mais lugar (o texto é maior).
void PainelColuna::poeMesmaSeparadas (juce::Rectangle<float> r, float gap)
{
    for (auto* b : { &mesmaBotao, &separadasBotao })
    {
        b->px = 11.0f * k;
        b->peso = 600;
    }
    const float w1 = (r.getWidth() - gap) * 0.58f;
    mesmaBotao.setBounds (r.removeFromLeft (w1).toNearestInt());
    r.removeFromLeft (gap);
    separadasBotao.setBounds (r.toNearestInt());
}

void PainelColuna::resized()
{
    if (caixa)
    {
        arrumaCaixa();
        return;
    }
    // Como um pedal (v0.59), no lugar do pedal desenhado de 284 x 427, na proporção: em cima COLUNA e o
    // LIGADO; o visor com a coluna (a IR) do canal escolhido; os três canais; as ações; «A mesma
    // coluna»; e em baixo os dois pisadores ‹ ›.
    const auto r = getLocalBounds().toFloat();
    metal = {};
    deitado = r.getWidth() > r.getHeight() * 1.8f;
    if (deitado)
    {
        // (v0.72) Na gaveta, deitado: à esquerda COLUNA e o LIGADO, o visor e as ações; ao meio os três
        // canais; à direita os dois pisadores ‹ ›.
        k = juce::jlimit (0.6f, 1.3f, juce::jmin (r.getHeight() / 200.0f, r.getWidth() / 1100.0f));
        const float m = 20.0f * k, gap = 8.0f * k;
        auto dentro = r.reduced (m, 14.0f * k);
        auto esq = dentro.removeFromLeft (juce::jmin (330.0f * k, dentro.getWidth() * 0.34f));
        dentro.removeFromLeft (24.0f * k);
        auto cima = esq.removeFromTop (34.0f * k);
        ligar.px = 12.0f * k;
        ligar.setBounds (cima.removeFromRight ((float) ligar.larguraPara()).withSizeKeepingCentre ((float) ligar.larguraPara(), 30.0f * k).toNearestInt());
        titulo = cima;
        esq.removeFromTop (8.0f * k);
        visor = esq.removeFromTop (juce::jmin (48.0f * k, esq.getHeight() * 0.35f));
        escolhidoArea = visor;
        nomeIrArea = visor.reduced (10.0f * k, 5.0f * k);
        esq.removeFromTop (gap);
        const float hBotao = juce::jmin (28.0f * k, (esq.getHeight() - 2.0f * gap) / 3.0f);
        for (auto& a : acoes)
            a.px = 11.5f * k;
        auto l1 = esq.removeFromTop (hBotao);
        const float w3 = (l1.getWidth() - 2.0f * gap) / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            acoes[(size_t) i].setBounds (l1.removeFromLeft (w3).toNearestInt());
            l1.removeFromLeft (gap);
        }
        esq.removeFromTop (gap);
        poeMesmaSeparadas (esq.removeFromTop (hBotao), gap);
        // Os pisadores à direita.
        auto pes = dentro.removeFromRight (juce::jmin (220.0f * k, dentro.getWidth() * 0.28f));
        dentro.removeFromRight (24.0f * k);
        {
            auto metade = pes.getWidth() * 0.5f;
            auto e1 = pes.withWidth (metade), e2 = pes.withTrimmedLeft (metade);
            const float hPe = juce::jmin (pes.getHeight(), 90.0f * k);
            for (auto [pilula, zona] : { std::pair<PilulaTexto*, juce::Rectangle<float>> { &irAnterior, e1 }, { &irSeguinte, e2 } })
            {
                pilula->px = 10.0f * k;
                pilula->setVisible (true);
                pilula->setBounds (zona.withSizeKeepingCentre (zona.getWidth() - 6.0f * k, hPe).toNearestInt());
            }
        }
        // Os três canais.
        const float wCartao = juce::jmin ((dentro.getWidth() - 2.0f * gap) / 3.0f, dentro.getHeight() * 1.3f);
        auto linha = dentro.withSizeKeepingCentre (wCartao * 3.0f + 2.0f * gap, dentro.getHeight());
        for (size_t c = 0; c < 3; ++c)
        {
            cartoes[c] = linha.removeFromLeft (wCartao);
            linha.removeFromLeft (gap);
        }
        dica = {};
        for (auto& a : acoes)
            a.setVisible (! a.getBounds().isEmpty());
        return;
    }
    k = juce::jlimit (0.6f, 1.6f, juce::jmin (r.getWidth() / 284.0f, r.getHeight() / 427.0f));
    const float m = 14.0f * k, gap = 6.0f * k;
    auto dentro = r.reduced (m, 12.0f * k);
    const float px = 12.0f * k;

    auto cima = dentro.removeFromTop (26.0f * k);
    ligar.px = px;
    const float wLigar = juce::jmin ((float) ligar.larguraPara(), cima.getWidth() * 0.55f);
    ligar.setBounds (cima.removeFromRight (wLigar).toNearestInt());
    titulo = cima;
    dentro.removeFromTop (8.0f * k);

    // Os pisadores, de baixo para cima: o nome por cima de cada um.
    auto baixo = dentro.removeFromBottom (juce::jmin (74.0f * k, dentro.getHeight() * 0.2f));
    {
        const float dPe = juce::jmin (50.0f * k, baixo.getHeight() - 16.0f * k);
        auto metade = baixo.getWidth() * 0.5f;
        auto esq = baixo.withWidth (metade), dir = baixo.withTrimmedLeft (metade);
        for (auto [pilula, zona] : { std::pair<PilulaTexto*, juce::Rectangle<float>> { &irAnterior, esq }, { &irSeguinte, dir } })
        {
            pilula->px = 10.0f * k;
            pilula->setVisible (true);
            pilula->setBounds (zona.withSizeKeepingCentre (juce::jmax (dPe, zona.getWidth() * 0.66f), zona.getHeight()).toNearestInt());
        }
        juce::ignoreUnused (dPe);
    }
    dentro.removeFromBottom (8.0f * k);

    // O visor: o canal, a coluna e por baixo o que mais se diz.
    visor = dentro.removeFromTop (48.0f * k);
    escolhidoArea = visor;
    nomeIrArea = visor.reduced (10.0f * k, 5.0f * k);
    dentro.removeFromTop (8.0f * k);

    // Os três canais lado a lado.
    auto linha = dentro.removeFromTop (juce::jmin (112.0f * k, dentro.getHeight() * 0.44f));
    const float wCartao = (linha.getWidth() - 2.0f * gap) / 3.0f;
    for (size_t c = 0; c < 3; ++c)
    {
        cartoes[c] = linha.removeFromLeft (wCartao);
        linha.removeFromLeft (gap);
    }
    dentro.removeFromTop (8.0f * k);

    // Escolher e Importar lado a lado; Sem IR por baixo, a toda a largura.
    const float hBotao = 26.0f * k;
    auto grelha = dentro.removeFromTop (hBotao * 2.0f + gap);
    for (auto& a : acoes)
        a.px = 11.5f * k;
    {
        auto l1 = grelha.removeFromTop (hBotao);
        grelha.removeFromTop (gap);
        acoes[0].setBounds (l1.removeFromLeft ((l1.getWidth() - gap) * 0.5f).toNearestInt());
        l1.removeFromLeft (gap);
        acoes[1].setBounds (l1.toNearestInt());
        acoes[2].setBounds (grelha.toNearestInt());
    }
    dentro.removeFromTop (8.0f * k);
    poeMesmaSeparadas (dentro.removeFromTop (26.0f * k), 8.0f * k);
    dica = {};
    for (auto& a : acoes)
        a.setVisible (! a.getBounds().isEmpty());
}

void PainelColuna::paint (juce::Graphics& g)
{
    if (caixa)
    {
        pintaCaixa (g);
        return;
    }
    const auto r = getLocalBounds().toFloat();
    const float raio = 14.0f * k;
    if (deitado)
    {
        // (v0.72) Na gaveta: o fundo escuro da gaveta, sem metal nem parafusos.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b1d20), 0.0f, 0.0f, juce::Colour (0xff0d0e10), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colour (0xffeceef0));
        g.setFont (oswald (26.0f * k).withExtraKerningFactor (0.05f));
        g.drawText (lingua::N ("COLUNA"), titulo, juce::Justification::centredLeft, false);
        pintaResto (g);
        return;
    }

    // A caixa: metal escovado (riscos finos ao acaso, feitos uma vez por tamanho), sombra e parafusos.
    if (! metal.isValid() || metal.getWidth() != getWidth() || metal.getHeight() != getHeight())
    {
        metal = juce::Image (juce::Image::ARGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), true);
        juce::Graphics gm (metal);
        gm.setGradientFill (juce::ColourGradient (juce::Colour (0xff767c85), 0.0f, 0.0f, juce::Colour (0xff4a4f57), 0.0f, r.getBottom(), false));
        gm.fillAll();
        juce::Random acaso (59);
        for (int y = 0; y < getHeight(); ++y)
        {
            const float a = 0.02f + 0.07f * acaso.nextFloat();
            gm.setColour ((acaso.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (a));
            const float x0 = acaso.nextFloat() * r.getWidth() * 0.3f;
            gm.fillRect (juce::Rectangle<float> (x0, (float) y, r.getWidth() - x0 - acaso.nextFloat() * r.getWidth() * 0.3f, 1.0f));
        }
    }
    {
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (r.reduced (1.0f).translated (0.0f, 3.0f), raio);
        juce::Path caixa;
        caixa.addRoundedRectangle (r.reduced (1.0f).withTrimmedBottom (3.0f), raio);
        juce::Graphics::ScopedSaveState guarda (g);
        g.reduceClipRegion (caixa);
        g.drawImageAt (metal, 0, 0);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.strokePath (caixa, juce::PathStrokeType (1.2f));
    }
    for (auto canto : { juce::Point<float> (0, 0), { 1, 0 }, { 0, 1 }, { 1, 1 } })
    {
        // Os parafusos nos cantos.
        const float d = 9.0f * k, mg = 9.0f * k;
        const auto c = juce::Point<float> (canto.x > 0 ? r.getRight() - mg - d * 0.5f : mg + d * 0.5f,
                                           canto.y > 0 ? r.getBottom() - 3.0f - mg - d * 0.5f : mg + d * 0.5f);
        const auto e = juce::Rectangle<float> (d, d).withCentre (c);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9dde2), e.getX(), e.getY(), juce::Colour (0xff6c727a), e.getRight(), e.getBottom(), false));
        g.fillEllipse (e);
        g.setColour (juce::Colour (0xff2b2f35));
        g.drawLine (c.x - d * 0.32f, c.y, c.x + d * 0.32f, c.y, 1.3f * k);
        g.drawLine (c.x, c.y - d * 0.32f, c.x, c.y + d * 0.32f, 1.3f * k);
    }

    // O nome gravado (como as letras dos pedais desenhados), com o espaço dos parafusos.
    g.setColour (juce::Colour (0xffe8eaee));
    g.setFont (fonteEtiqueta (13.0f * k));
    g.drawText (lingua::N ("COLUNA"), titulo.withTrimmedLeft (10.0f * k), juce::Justification::centredLeft, false);

    pintaResto (g);
}

void PainelColuna::pintaResto (juce::Graphics& g)
{
    // O visor: o canal escolhido (na cor de destaque), a coluna e por baixo o resto.
    {
        g.setColour (juce::Colour (0xff0b0c0e));
        g.fillRoundedRectangle (visor, 6.0f * k);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (visor.reduced (0.5f), 6.0f * k, 1.0f);
        auto a = nomeIrArea;
        const auto& canal = canais[(size_t) escolhido];
        auto linha1 = a.removeFromTop (a.getHeight() * 0.58f);
        const juce::String nomeCanal (nomesCanais[escolhido]);
        g.setColour (ac3);
        g.setFont (fonteEtiqueta (10.5f * k));
        const float wc = juce::GlyphArrangement::getStringWidth (fonteEtiqueta (10.5f * k), nomeCanal) + 8.0f * k;
        g.drawText (nomeCanal, linha1.removeFromLeft (wc), juce::Justification::centredLeft, false);
        g.setColour (juce::Colour (0xfff2f3f5));
        g.setFont (letra (15.0f * k, 700));
        g.drawFittedText (canal.nome, linha1.toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
        g.setColour (juce::Colour (0xffa9aeb6));
        g.setFont (letra (10.0f * k, 600));
        g.drawFittedText (canal.detalhe.isNotEmpty() ? canal.detalhe : canal.posicao, a.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }

    for (int c = 0; c < 3; ++c)
    {
        const auto& canal = canais[(size_t) c];
        auto a = cartoes[(size_t) c];
        const bool esc = c == escolhido;
        g.setColour (juce::Colour (0xff15171a).withAlpha (0.8f));
        g.fillRoundedRectangle (a, 8.0f * k);
        g.setColour (esc ? ac : juce::Colours::white.withAlpha (0.12f));
        g.drawRoundedRectangle (a.reduced (0.75f), 8.0f * k, esc ? 2.0f : 1.0f);
        a = a.reduced (5.0f * k, 5.0f * k);
        // O nome do canal, com um LED verde no que está a tocar.
        auto nome = a.removeFromTop (15.0f * k);
        g.setColour (esc ? ac3 : tx2);
        g.setFont (letra (12.0f * k, 800));
        g.drawFittedText (nomesCanais[c], nome.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        if (c == aTocar)
        {
            const float d = 6.0f * k;
            g.setColour (colours::on);
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ a.getRight() - d * 0.5f, nome.getCentreY() }));
        }
        a.removeFromTop (3.0f * k);
        auto texto = a.removeFromBottom (13.0f * k);
        auto desenho = a;
        desenhaColunaFisica (g, desenho.withSizeKeepingCentre (juce::jmin (desenho.getWidth(), desenho.getHeight() * 1.3f), desenho.getHeight()),
                             canal.altifalantes, canal.fonte != fonteNenhuma, ligada && canal.soa);
        g.setColour (tx2);
        g.setFont (letra (10.0f * k, 600));
        g.drawFittedText (canal.nome, texto.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    // Os pisadores ‹ › (a imagem dos pedais desenhados; carregado, mais escuro e mais baixo), com o nome
    // por cima, e o logótipo entre os dois.
    for (auto* p : { &irAnterior, &irSeguinte })
    {
        if (! p->isVisible())
            continue;
        auto zona = p->getBounds().toFloat();
        auto rotulo = zona.removeFromTop (14.0f * k);
        g.setColour (juce::Colour (0xffe8eaee));
        g.setFont (fonteEtiqueta (10.0f * k));
        g.drawText (p->mostrado(), rotulo, juce::Justification::centred, false);
        const float d = juce::jmin (zona.getWidth(), zona.getHeight()) * 0.92f;
        auto e = juce::Rectangle<float> (d, d).withCentre (zona.getCentre());
        const bool aCarregar = p->estaCarregada();
        if (aCarregar)
            e = e.reduced (d * 0.02f).translated (0.0f, 1.0f * k);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (e.translated (0.0f, 3.0f * k).expanded (1.0f * k));
        if (pe.isValid())
            g.drawImage (pe, e);
        else
        {
            g.setColour (juce::Colour (0xffb9bec6));
            g.fillEllipse (e);
        }
        if (aCarregar)
        {
            g.setColour (juce::Colours::black.withAlpha (0.2f));
            g.fillEllipse (e);
        }
    }
    if (! deitado)   // (na gaveta não cabe entre os pisadores)
    {
        const auto a = irAnterior.getBounds().toFloat(), b = irSeguinte.getBounds().toFloat();
        const auto meio = juce::Rectangle<float> (a.getRight(), a.getY() + 14.0f * k, juce::jmax (0.0f, b.getX() - a.getRight()), a.getHeight() - 14.0f * k);
        g.setColour (juce::Colour (0xffe8eaee).withAlpha (0.7f));
        g.setFont (letra (11.0f * k, 700));
        g.drawText ("tonedraw", meio.withSizeKeepingCentre (juce::jmax (meio.getWidth(), 70.0f * k), meio.getHeight()), juce::Justification::centred, false);
    }
}

// --- As peças comuns ao painel e ao cartão da coluna ---

namespace
{
    // ‹ ou › num botão quadrado com contorno, como os do visor do amp.
    void desenhaPasso (juce::Graphics& g, const PilulaTexto& p, bool direita, float k, bool ativo)
    {
        const auto zona = p.getBounds().toFloat();
        const auto a = zona.withSizeKeepingCentre (juce::jmin (zona.getWidth(), 44.0f * k), juce::jmin (zona.getHeight(), 36.0f * k));
        g.setColour (p.estaCarregada() && ativo ? up2 : up);
        g.fillRoundedRectangle (a, 6.0f * k);
        g.setColour (borda2);
        g.drawRoundedRectangle (a.reduced (0.5f), 6.0f * k, 1.0f);
        g.setColour (tx.withAlpha (ativo ? 1.0f : 0.3f));
        g.setFont (letra (juce::jmax (13.0f, 20.0f * k), 500));
        g.drawText (juce::String::fromUTF8 (direita ? "›" : "‹"), a.translated (0.0f, -1.5f * k), juce::Justification::centred, false);
    }

    // O nome de uma IR em até duas linhas, partido entre palavras; o que não couber encolhe um pouco.
    void desenhaNomeIr (juce::Graphics& g, const juce::String& nome, juce::Rectangle<float> a, float px)
    {
        g.setFont (letra (px, 600));
        g.drawFittedText (nome, a.toNearestInt(), juce::Justification::topLeft, a.getHeight() > px * 2.0f ? 2 : 1, 0.75f);
    }
}

// --- A coluna na gaveta (22/12/2026, a proposta 4 da coluna em cima): à esquerda o nome, o LIGADO e as ações; à
// direita os três canais, cada um com a coluna desenhada e a IR dele. ‹ › mudam a IR do canal escolhido.

void PainelColuna::arrumaCaixa()
{
    const auto r = getLocalBounds().toFloat();
    k = juce::jlimit (0.6f, 1.3f, juce::jmin (r.getHeight() / 194.0f, r.getWidth() / 1300.0f));
    const float gap = 10.0f * k;
    auto dentro = r.reduced (24.0f * k, 18.0f * k);
    auto esq = dentro.removeFromLeft (juce::jmin (300.0f * k, dentro.getWidth() * 0.32f));
    dentro.removeFromLeft (26.0f * k);

    titulo = esq.removeFromTop (juce::jmax (24.0f, 36.0f * k));
    ligar.soToque = false;
    ligar.px = juce::jmax (10.5f, 12.0f * k);
    {
        const float w = juce::jmin ((float) ligar.larguraPara(), titulo.getWidth() * 0.6f);
        ligar.setBounds (titulo.withTrimmedLeft (titulo.getWidth() - w).withSizeKeepingCentre (w, juce::jmax (24.0f, 30.0f * k)).toNearestInt());
    }
    {
        // (v1.23) As duas páginas, por baixo do título.
        esq.removeFromTop (6.0f * k);
        auto linha = esq.removeFromTop (juce::jmax (24.0f, 30.0f * k));
        const float w = (linha.getWidth() - gap) * 0.5f;
        for (int i = 0; i < 2; ++i)
        {
            auto& b = abas[(size_t) i];
            b.px = juce::jmax (11.0f, 13.0f * k);
            b.escolhida = i == pagina;
            b.setBounds (linha.withX (linha.getX() + (float) i * (w + gap)).withWidth (w).toNearestInt());
            b.setVisible (true);
            b.repaint();
        }
        esq.removeFromTop (6.0f * k);
    }
    separadasBotao.texto = juce::String::fromUTF8 ("Por canal");
    const float hBotao = juce::jmin (40.0f * k, (esq.getHeight() - gap) * 0.5f), w2 = (esq.getWidth() - gap) * 0.5f;
    auto fundoBotoes = esq.removeFromBottom (2.0f * hBotao + gap);
    int n = 0;
    for (auto* b : { &acoes[0], &acoes[1], &acoes[2], &separadasBotao })
    {
        b->px = juce::jmax (11.0f, 13.5f * k);
        b->peso = 500;
        b->setBounds (juce::Rectangle<float> (fundoBotoes.getX() + (float) (n % 2) * (w2 + gap), fundoBotoes.getY() + (float) (n / 2) * (hBotao + gap), w2, hBotao).toNearestInt());
        b->setVisible (true);
        ++n;
    }
    mesmaBotao.setVisible (false);

    // (v1.29) Nos simples, o Corpo e os cortes; nos completos, também o 2.º microfone, o Altifalante, a Sala e a Dobra.
    std::vector<AmpKnob*> vistos;
    for (auto& b : botoes)
    {
        const bool ve = pagina == 1 && (! simples || juce::StringArray { "cab_corpo", "cab_lowcut", "cab_highcut" }.contains (b->getParamId()));
        b->setVisible (ve);
        if (ve)
            vistos.push_back (b.get());
    }
    for (auto& b : segundaBotoes)
        b.setVisible (pagina == 1 && ! simples);
    completo.setVisible (pagina == 1);
    segundaArea = segundaTexto = {};
    if (pagina == 1)
    {
        completo.px = juce::jmax (10.5f, 12.0f * k);
        const float wC = (float) completo.larguraPara() + 12.0f * k, hC = juce::jmax (22.0f, 26.0f * k);
        completo.setBounds (juce::Rectangle<float> (r.getRight() - 24.0f * k - wC, 5.0f * k, wC, hC).toNearestInt());
        for (auto& c : cartoes)
            c = {};
        irAnterior.setVisible (false);
        irSeguinte.setVisible (false);
        visor = nomeIrArea = escolhidoArea = dica = {};
        auto lado = dentro;
        if (! simples)
        {
            segundaArea = lado.removeFromLeft (dentro.getWidth() * 0.27f);
            lado.removeFromLeft (gap);
        }
        lado.removeFromTop (juce::jmax (0.0f, 5.0f * k + hC - lado.getY()));
        auto a = segundaArea.reduced (12.0f * k, 10.0f * k);
        auto baixo = a.removeFromBottom (juce::jmax (26.0f, 36.0f * k));
        segundaTexto = a;
        const float w = (baixo.getWidth() - gap) * 0.5f;
        segundaBotoes[1].setVisible (temSegunda && ! simples);
        for (int i = 0; i < 2; ++i)
        {
            segundaBotoes[(size_t) i].px = juce::jmax (10.5f, 13.0f * k);
            segundaBotoes[(size_t) i].peso = 500;
            segundaBotoes[(size_t) i].setBounds (baixo.withX (baixo.getX() + (float) i * (w + gap)).withWidth (temSegunda || i == 1 ? w : baixo.getWidth()).toNearestInt());
        }
        auto cima = a.removeFromTop (juce::jmax (24.0f, 30.0f * k));
        const float ws = juce::jmax (30.0f, 34.0f * k);
        segundaBotoes[3].setBounds (cima.removeFromRight (ws).toNearestInt());
        cima.removeFromRight (4.0f * k);
        segundaBotoes[2].setBounds (cima.removeFromRight (ws).toNearestInt());
        const float wb = lado.getWidth() / (float) juce::jmax ((size_t) 1, vistos.size());
        for (auto* b : vistos)
        {
            b->letraNome = juce::jmax (10.5f, 15.0f * k);
            b->letraValor = juce::jmax (9.5f, 12.0f * k);
            b->diametroMax = 80.0f * k;
            b->setBounds (lado.removeFromLeft (wb).toNearestInt());
        }
        return;
    }
    const float w3 = (dentro.getWidth() - 2.0f * gap) / 3.0f;
    for (auto& c : cartoes)
    {
        c = dentro.removeFromLeft (w3);
        dentro.removeFromLeft (gap);
    }
    {
        // Os ‹ › em baixo, à direita do desenho, no cartão do canal escolhido (44 px de toque, pelo menos).
        auto a = textoDoCartao (escolhido);
        auto baixo = a.removeFromBottom (juce::jmax (40.0f, 40.0f * k));
        const float w = juce::jmin (44.0f * juce::jmax (1.0f, k), baixo.getWidth() * 0.5f);
        irAnterior.setBounds (baixo.removeFromLeft (w).toNearestInt());
        baixo.removeFromLeft (juce::jmin (6.0f * k, baixo.getWidth() - w));
        irSeguinte.setBounds (baixo.removeFromLeft (w).toNearestInt());
        irAnterior.setVisible (true);
        irSeguinte.setVisible (true);
    }
    visor = nomeIrArea = escolhidoArea = dica = {};
}

juce::Rectangle<float> PainelColuna::desenhoDoCartao (int c) const
{
    const auto a = cartoes[(size_t) c].reduced (10.0f * k);
    const float lado = juce::jmin (a.getHeight(), a.getWidth() * 0.45f);
    return a.withWidth (lado).withSizeKeepingCentre (lado, lado);
}

juce::Rectangle<float> PainelColuna::textoDoCartao (int c) const
{
    const auto a = cartoes[(size_t) c].reduced (10.0f * k);
    return a.withLeft (desenhoDoCartao (c).getRight() + 14.0f * k);
}

void PainelColuna::pintaCaixa (juce::Graphics& g)
{
    desenhaCartao (g, getLocalBounds().toFloat(), 8.0f);
    g.setColour (tx2);
    g.setFont (letra (juce::jmax (16.0f, 26.0f * k), 600));
    g.drawText (misto (lingua::N ("COLUNA")), titulo.withRight ((float) ligar.getX() - 6.0f), juce::Justification::centredLeft, false);
    if (pagina == 1)
    {
        if (simples)
            return;
        // (v1.23) O segundo microfone do canal escolhido; os botões desenham-se a si próprios.
        g.setColour (up);
        g.fillRoundedRectangle (segundaArea, 6.0f * k);
        g.setColour (borda2);
        g.drawRoundedRectangle (segundaArea.reduced (0.5f), 6.0f * k, 1.0f);
        auto t = segundaTexto;
        auto cima = t.removeFromTop (juce::jmax (24.0f, 30.0f * k));
        g.setColour (ac);
        g.setFont (letra (juce::jmax (9.5f, 12.0f * k), 600).withExtraKerningFactor (0.06f));
        g.drawFittedText (T ("2.º MICROFONE") + juce::String::fromUTF8 (" · ") + nomesCanais[escolhido], cima.withRight ((float) segundaBotoes[2].getX() - 4.0f).toNearestInt(),
                          juce::Justification::centredLeft, 2, 0.8f);
        g.setColour (temSegunda ? tx2 : mut);
        desenhaNomeIr (g, segundaNome, t.withTrimmedTop (2.0f * k).withTrimmedBottom (2.0f * k), juce::jmax (11.5f, 16.0f * k));
        desenhaPasso (g, segundaBotoes[2], false, juce::jmax (0.7f, k * 0.82f), ! locked);
        desenhaPasso (g, segundaBotoes[3], true, juce::jmax (0.7f, k * 0.82f), ! locked);
        return;
    }
    // Os três canais: o escolhido um tom acima, com a risca da cor de destaque à esquerda; um ponto verde no que
    // está a tocar.
    for (int c = 0; c < 3; ++c)
    {
        const auto& canal = canais[(size_t) c];
        const auto a = cartoes[(size_t) c];
        const bool esc = c == escolhido;
        const float raio = 6.0f * k;
        if (esc)
        {
            g.setColour (up);
            g.fillRoundedRectangle (a, raio);
        }
        g.setColour (esc ? borda2 : borda);
        g.drawRoundedRectangle (a.reduced (0.5f), raio, 1.0f);
        if (esc)
        {
            juce::Graphics::ScopedSaveState guarda (g);
            juce::Path forma;
            forma.addRoundedRectangle (a, raio);
            g.reduceClipRegion (forma);
            g.setColour (ac);
            g.fillRect (a.withWidth (2.0f));
        }
        const bool temIr = canal.fonte != fonteNenhuma, soa = canal.soa;   // (cada canal com a sua)
        desenhaColunaFisica (g, desenhoDoCartao (c), canal.altifalantes, temIr, soa);
        auto t = textoDoCartao (c);
        auto cima = t.removeFromTop (juce::jmax (13.0f, 16.0f * k));
        g.setColour (esc ? ac : mut);
        g.setFont (letra (juce::jmax (9.5f, 12.0f * k), 600).withExtraKerningFactor (0.06f));
        g.drawText (nomesCanais[c], cima, juce::Justification::centredLeft, false);
        if (c == aTocar)
        {
            const float d = juce::jmax (5.0f, 7.0f * k);
            g.setColour (colours::on);
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ cima.getRight() - d * 0.5f, cima.getCentreY() }));
        }
        t.removeFromTop (4.0f * k);
        if (esc)
            t.setBottom ((float) irAnterior.getY() - 2.0f * k);
        else if (canal.detalhe.isNotEmpty() || canal.posicao.isNotEmpty())
        {
            // O que mais se diz (ou onde está na biblioteca), onde o escolhido tem os ‹ ›.
            const auto baixo = t.removeFromBottom (juce::jmax (12.0f, 16.0f * k));
            g.setColour (mut);
            g.setFont (letra (juce::jmax (9.5f, 12.5f * k), 500));
            g.drawFittedText (canal.detalhe.isNotEmpty() ? canal.detalhe : canal.posicao, baixo.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }
        g.setColour (soa && temIr ? tx2 : mut);
        desenhaNomeIr (g, canal.nome, t, juce::jmax (12.0f, 19.0f * k));
    }
    desenhaPasso (g, irAnterior, false, juce::jmax (0.8f, k), ! locked);
    desenhaPasso (g, irSeguinte, true, juce::jmax (0.8f, k), ! locked);
}

// --- O cartão da coluna, em cima, ao lado do amp (22/12/2026, a proposta 4 com a coluna maior) ---

CartaoColuna::CartaoColuna()
{
    for (auto* p : { &ligar, &irAnterior, &irSeguinte })
    {
        p->soToque = true;
        addAndMakeVisible (p);
    }
    ligar.onClick = [this] { if (onLigar != nullptr) onLigar(); };
    irAnterior.onClick = [this] { if (! locked && onPassoIr != nullptr) onPassoIr (-1); };
    irSeguinte.onClick = [this] { if (! locked && onPassoIr != nullptr) onPassoIr (1); };
}

int CartaoColuna::larguraPara (int altura, float kx)
{
    // O desenho à altura toda do cartão, e ao lado o nome da IR e os ‹ ›.
    const float sc = (float) altura / 160.0f;
    return juce::roundToInt ((float) altura - 20.0f * sc + 34.0f * sc + juce::jlimit (96.0f, 190.0f, 190.0f * (kx - 0.6f) / 0.4f));
}

void CartaoColuna::set (const PainelColuna::Canal& c, bool lig, bool estaAberto)
{
    if (c == canal && lig == ligar.ligada && estaAberto == aberto)
        return;
    canal = c;
    ligar.ligada = lig;
    aberto = estaAberto;
    repaint();
}

void CartaoColuna::resized()
{
    const auto r = getLocalBounds().toFloat();
    k = juce::jlimit (0.6f, 1.3f, r.getHeight() / 160.0f);
    const float m = 10.0f * k;
    auto a = r.reduced (m);
    desenho = a.removeFromLeft (juce::jmin (a.getHeight(), a.getWidth() * 0.62f));
    a.removeFromLeft (14.0f * k);
    texto = a;
    cima = texto.removeFromTop (juce::jmax (14.0f, 18.0f * k));
    ligar.setBounds (cima.withLeft (cima.getRight() - 60.0f * k).expanded (m, m).getIntersection (r).toNearestInt());
    auto baixo = texto.removeFromBottom (juce::jmax (40.0f, 40.0f * k));
    const float w = juce::jmin (44.0f * juce::jmax (1.0f, k), baixo.getWidth() * 0.5f);
    irAnterior.setBounds (baixo.removeFromLeft (w).toNearestInt());
    baixo.removeFromLeft (juce::jmin (6.0f * k, baixo.getWidth() - w));
    irSeguinte.setBounds (baixo.removeFromLeft (w).toNearestInt());
}

void CartaoColuna::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r, 8.0f);
    if (carregado)
    {
        g.setColour (up);
        g.fillRoundedRectangle (r.reduced (1.0f), 7.0f);
    }
    const bool temIr = canal.fonte != PainelColuna::fonteNenhuma, soa = ligar.ligada && canal.soa;
    desenhaColunaFisica (g, desenho, canal.altifalantes, temIr, soa);
    // Em cima, à direita, o ponto e ON / OFF (verde com a coluna ligada); à esquerda, se couber, o nome.
    {
        const auto cor = ligar.ligada ? colours::on : mut;
        const auto f = letra (juce::jmax (9.5f, 11.5f * k), 700).withExtraKerningFactor (0.06f);
        const juce::String estado (ligar.ligada ? "ON" : "OFF");
        const float w = juce::GlyphArrangement::getStringWidth (f, estado) + 2.0f, d = juce::jmax (5.0f, 7.0f * k);
        g.setColour (cor);
        g.setFont (f);
        g.drawText (estado, cima, juce::Justification::centredRight, false);
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ cima.getRight() - w - 5.0f * k - d * 0.5f, cima.getCentreY() }));
        const auto nome = upper (lingua::N ("COLUNA"));
        const auto fn = letra (juce::jmax (8.5f, 11.5f * k), 600).withExtraKerningFactor (0.06f);
        if (juce::GlyphArrangement::getStringWidth (fn, nome) < cima.getWidth() - w - 14.0f * k - d)
        {
            g.setColour (mut);
            g.setFont (fn);
            g.drawText (nome, cima, juce::Justification::centredLeft, false);
        }
    }
    // O nome da IR; quando a coluna não se aplica, por baixo diz porquê.
    auto t = texto.withTrimmedTop (4.0f * k);
    if (canal.detalhe.isNotEmpty())
    {
        const auto baixo = t.removeFromBottom (juce::jmax (12.0f, 16.0f * k));
        g.setColour (mut);
        g.setFont (letra (juce::jmax (9.5f, 12.0f * k), 500));
        g.drawFittedText (canal.detalhe, baixo.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
    g.setColour (soa && temIr ? tx2 : mut);
    desenhaNomeIr (g, canal.nome, t, juce::jmax (12.0f, 18.0f * k));
    desenhaPasso (g, irAnterior, false, juce::jmax (0.8f, k), ! locked);
    desenhaPasso (g, irSeguinte, true, juce::jmax (0.8f, k), ! locked);
    if (aberto)
    {
        // Aberta na gaveta: o contorno claro, como nos pedais.
        g.setColour (tx2);
        g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 2.0f);
    }
}

void CartaoColuna::mouseDown (const juce::MouseEvent&)
{
    carregado = ! locked;
    repaint();
}

void CartaoColuna::mouseUp (const juce::MouseEvent& e)
{
    const bool foi = carregado && getLocalBounds().contains (e.getPosition());
    carregado = false;
    repaint();
    if (foi && onAbrir != nullptr)
        onAbrir();
}

// --- (v1.19) Uma unidade do outboard: um aparelho de rack à direita das filas dos pedais ---

UnidadeOutboard::UnidadeOutboard (int u, juce::RangedAudioParameter& drive, juce::RangedAudioParameter& mix) : unidade (u)
{
    for (auto* p : { &ligar, &anterior, &seguinte })
    {
        p->soToque = true;
        addAndMakeVisible (p);
    }
    ligar.onClick = [this] { if (onLigar != nullptr) onLigar(); };
    anterior.onClick = [this] { if (! locked && onPasso != nullptr) onPasso (-1); };
    seguinte.onClick = [this] { if (! locked && onPasso != nullptr) onPasso (1); };
    knobs[0] = std::make_unique<AmpKnob> (drive, "Drive");
    knobs[1] = std::make_unique<AmpKnob> (mix, lingua::N ("Mistura"));
    for (auto& kn : knobs)
        addAndMakeVisible (*kn);
}

void UnidadeOutboard::set (const juce::String& n, bool temCaptura, bool lig)
{
    if (n == nome && temCaptura == tem && lig == ligar.ligada)
        return;
    nome = n;
    tem = temCaptura;
    ligar.ligada = lig;
    for (auto& kn : knobs)
        if (const bool apagado = ! (lig && temCaptura); kn->apagado != apagado)
        {
            kn->apagado = apagado;
            kn->repaint();
        }
    repaint();
}

void UnidadeOutboard::refresh()
{
    for (auto& kn : knobs)
    {
        kn->locked = locked;
        kn->refresh();
    }
    if (const float p = knobs[0]->getParam().getValue(); std::abs (p - ponteiro) > 0.002f)
    {
        ponteiro = p;
        repaint (medidor.getSmallestIntegerContainer());
    }
}

void UnidadeOutboard::resized()
{
    const auto r = getLocalBounds().toFloat();
    k = juce::jlimit (0.6f, 1.3f, r.getHeight() / 116.0f);
    const float m = 9.0f * k, orelha = 14.0f * k;
    auto a = r.reduced (orelha + 4.0f * k, m);
    // À direita os dois botões, à altura toda (numa janela pequena é a altura que há); à esquerda, em cima, o nome da unidade e o
    // ON / OFF; por baixo o medidor (se couber) e o nome da captura com os ‹ ›.
    const float wBotao = juce::jlimit (44.0f, 66.0f, a.getWidth() * 0.17f);
    for (int i = 1; i >= 0; --i)
    {
        auto& kn = *knobs[(size_t) i];
        // (numa janela pequena a unidade é baixa: os botões ficam com a altura toda dela e encostam ao fundo, para o disco não minguar)
        const bool baixa = r.getHeight() < 92.0f;
        kn.letraNome = juce::jmax (9.5f, 12.0f * k);
        kn.letraValor = juce::jmax (8.5f, 10.5f * k);
        kn.aoFundo = baixa;
        kn.diametroMax = 48.0f;
        const auto zona = a.removeFromRight (wBotao);
        kn.setBounds ((baixa ? zona.withY (r.getY() + 2.0f).withBottom (r.getBottom() - 3.0f) : zona).toNearestInt());
    }
    a.removeFromRight (8.0f * k);
    cima = a.removeFromTop (juce::jmax (12.0f, 15.0f * k));
    // (a zona de toque do ON / OFF cresce para cima, para baixo e para a esquerda; à direita estão os botões)
    ligar.setBounds (cima.withLeft (cima.getRight() - 58.0f * k).expanded (m, m).getIntersection (r.withRight (cima.getRight() + 3.0f * k)).toNearestInt());
    a.removeFromTop (3.0f * k);
    medidor = {};
    const bool baixa = a.getHeight() < 56.0f;   // (aí os ‹ › vão para a direita do nome: o medidor só entra se sobrar largura)
    if (a.getWidth() > (baixa ? 260.0f : 190.0f * k))
    {
        medidor = a.removeFromLeft (58.0f * k).withSizeKeepingCentre (58.0f * k, juce::jmin (36.0f * k, a.getHeight()));
        a.removeFromLeft (10.0f * k);
    }
    texto = a;
    const float w = baixa ? 28.0f : juce::jmin (36.0f * juce::jmax (1.0f, k), texto.getWidth() * 0.22f + 14.0f);
    if (baixa)
    {
        // Baixa: os ‹ › à direita do nome, na mesma linha.
        auto setas = texto.removeFromRight (2.0f * w + 4.0f).withSizeKeepingCentre (2.0f * w + 4.0f, juce::jmin (texto.getHeight(), 32.0f));
        texto.removeFromRight (6.0f);
        anterior.setBounds (setas.removeFromLeft (w).toNearestInt());
        seguinte.setBounds (setas.removeFromRight (w).toNearestInt());
    }
    else
    {
        auto baixo = texto.removeFromBottom (juce::jmax (28.0f, 30.0f * k));
        anterior.setBounds (baixo.removeFromLeft (w).toNearestInt());
        baixo.removeFromLeft (juce::jmin (6.0f * k, juce::jmax (0.0f, baixo.getWidth() - w)));
        seguinte.setBounds (baixo.removeFromLeft (w).toNearestInt());
    }
}

void UnidadeOutboard::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    // A frente do aparelho: um degradê suave, o contorno e os dois parafusos das orelhas do rack.
    g.setGradientFill ({ up2, 0.0f, r.getY(), up, 0.0f, r.getBottom(), false });
    g.fillRoundedRectangle (r.reduced (0.5f), 6.0f);
    if (carregado)
    {
        g.setColour (up2.withAlpha (0.5f));
        g.fillRoundedRectangle (r.reduced (1.0f), 6.0f);
    }
    g.setColour (borda2);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    for (const float x : { r.getX() + 10.0f * k, r.getRight() - 10.0f * k })
    {
        const auto p = juce::Rectangle<float> (7.0f * k, 7.0f * k).withCentre ({ x, r.getCentreY() });
        g.setColour (bg);
        g.fillEllipse (p);
        g.setColour (borda2);
        g.drawEllipse (p, 1.0f);
    }
    const bool soa = ligar.ligada && tem;
    // Em cima: OUTBOARD n e o ON / OFF (verde com a unidade ligada).
    {
        g.setColour (mut);
        g.setFont (fonteEtiqueta (juce::jmax (8.5f, 10.5f * k)));
        g.drawText ("OUTBOARD " + juce::String (unidade + 1), cima, juce::Justification::centredLeft, false);
        const auto cor = ligar.ligada ? colours::on : mut;
        const auto f = letra (juce::jmax (9.5f, 11.0f * k), 700).withExtraKerningFactor (0.06f);
        const juce::String estado (ligar.ligada ? "ON" : "OFF");
        const float w = juce::GlyphArrangement::getStringWidth (f, estado) + 2.0f, d = juce::jmax (5.0f, 6.5f * k);
        g.setColour (cor);
        g.setFont (f);
        g.drawText (estado, cima, juce::Justification::centredRight, false);
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ cima.getRight() - w - 5.0f * k - d * 0.5f, cima.getCentreY() }));
    }
    // O medidor: o ponteiro segue o Drive (quanto se empurra o aparelho); apagado sem som.
    if (! medidor.isEmpty())
    {
        const auto vidro = juce::Colour (0xfff0deb0).withMultipliedBrightness (soa ? 1.0f : 0.55f);
        g.setGradientFill ({ vidro, 0.0f, medidor.getY(), vidro.darker (0.18f), 0.0f, medidor.getBottom(), false });
        g.fillRoundedRectangle (medidor, 4.0f * k);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (medidor.reduced (0.5f), 4.0f * k, 1.0f);
        const juce::Point<float> eixo (medidor.getCentreX(), medidor.getBottom() + medidor.getHeight() * 0.25f);
        const float comprimento = medidor.getHeight() * 1.05f, ang = (ponteiro - 0.5f) * 1.5f;   // ±43 graus
        juce::Graphics::ScopedSaveState estado (g);
        g.reduceClipRegion (medidor.reduced (1.5f).toNearestInt());
        g.setColour (juce::Colour (0xff2a2a2a));
        g.drawLine ({ eixo, eixo + juce::Point<float> (std::sin (ang), -std::cos (ang)) * comprimento }, juce::jmax (1.2f, 1.6f * k));
    }
    // O nome da captura (ou o convite para escolher uma) e os ‹ ›.
    g.setColour (soa ? tx2 : mut);
    desenhaNomeIr (g, tem ? nome : T ("Escolher uma captura…"), texto, juce::jmax (11.5f, 15.5f * k));
    desenhaPasso (g, anterior, false, juce::jmax (0.7f, k * 0.82f), ! locked);
    desenhaPasso (g, seguinte, true, juce::jmax (0.7f, k * 0.82f), ! locked);
}

void UnidadeOutboard::mouseDown (const juce::MouseEvent& e)
{
    carregado = ! locked && texto.expanded (4.0f).contains (e.position);
    repaint();
}

void UnidadeOutboard::mouseUp (const juce::MouseEvent& e)
{
    const bool foi = carregado && getLocalBounds().contains (e.getPosition());
    carregado = false;
    repaint();
    if (foi && onMenu != nullptr)
        onMenu();
}

void PainelColuna::mouseUp (const juce::MouseEvent& e)
{
    if (locked || e.mouseWasDraggedSinceMouseDown())
        return;
    for (int c = 0; c < 3; ++c)
        if (cartoes[(size_t) c].contains (e.position) && onEscolheCanal != nullptr)
        {
            onEscolheCanal (c);
            return;
        }
}

// --- A faixa ---

FaixaColuna::FaixaColuna()
{
    const juce::String textos[] { "Escolher IR", "Importar IR", "Sem IR", {}, {} };
    for (size_t i = 0; i < botoes.size(); ++i)
    {
        botoes[i].texto = textos[i];
        botoes[i].onClick = [this, i]
        {
            if (i < 3)
            {
                const std::function<void()>* f[] { &onEscolherIr, &onImportarIr, &onSemIr };
                if (*f[i] != nullptr)
                    (*f[i])();
            }
            else if (onCopiar != nullptr)
            {
                // Os outros dois canais, pela ordem.
                int outro = 0, n = 0;
                for (int c = 0; c < 3; ++c)
                    if (c != canal && n++ == (int) i - 3)
                        outro = c;
                onCopiar (outro);
            }
        };
        addAndMakeVisible (botoes[i]);
    }
    botoes[0].escolhida = true;
}

void FaixaColuna::set (int novo, bool locked)
{
    novo = juce::jlimit (0, 2, novo);
    bool mudou = novo != canal;
    canal = novo;
    int n = 0;
    for (int c = 0; c < 3; ++c)
        if (c != canal)
        {
            const auto t = T ("Copiar para o {canal}").replace ("{canal}", nomesCanais[c]);
            auto& b = botoes[(size_t) (3 + n++)];
            mudou = mudou || b.texto != t;
            b.texto = t;
        }
    for (auto& b : botoes)
        if (b.isVisible() == locked)
        {
            b.setVisible (! locked);
            mudou = true;
        }
    if (mudou)
    {
        resized();
        repaint();
    }
}

void FaixaColuna::resized()
{
    // Como a faixa do pedal aberto: o nome do canal à esquerda e as pílulas a seguir; as de copiar
    // depois de um separador. Se não couberem, a letra encolhe.
    const auto r = getLocalBounds().toFloat();
    const float k = juce::jlimit (0.7f, 1.2f, r.getHeight() / 56.0f);
    const float hBotao = juce::jmin (30.0f * k, r.getHeight() - 8.0f);
    const float gap = 8.0f * k, sep = 18.0f * k;
    float px = 12.5f * k;
    const auto larguraCom = [&] (float p)
    {
        float w = juce::GlyphArrangement::getStringWidth (fonteEtiqueta (12.0f * k), "CRUNCH") + 16.0f * k + sep;
        for (auto& b : botoes)
        {
            b.px = p;
            w += (float) b.larguraPara() + gap;
        }
        return w;
    };
    while (px > 9.0f && larguraCom (px) > r.getWidth() - 20.0f * k)
        px -= 0.5f;
    larguraCom (px);
    auto linha = r.reduced (12.0f * k, 0.0f);
    etiqueta = linha.removeFromLeft (juce::GlyphArrangement::getStringWidth (fonteEtiqueta (12.0f * k), "CRUNCH") + 16.0f * k);
    for (size_t i = 0; i < botoes.size(); ++i)
    {
        if (i == 3)
            linha.removeFromLeft (sep);
        const float w = (float) botoes[i].larguraPara();
        botoes[i].setBounds (linha.removeFromLeft (w).withSizeKeepingCentre (w, hBotao).toNearestInt());
        linha.removeFromLeft (gap);
    }
}

void FaixaColuna::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r.reduced (0.5f), 12.0f);
    const float k = juce::jlimit (0.7f, 1.2f, r.getHeight() / 56.0f);
    g.setColour (ac3);
    g.setFont (fonteEtiqueta (12.0f * k));
    g.drawText (nomesCanais[canal], etiqueta, juce::Justification::centredLeft, false);
    if (botoes[3].isVisible())
    {
        g.setColour (borda2);
        const float x = (float) botoes[3].getX() - 9.0f * k;
        g.fillRect (juce::Rectangle<float> (x, r.getCentreY() - 11.0f * k, 1.0f, 22.0f * k));
    }
}
}
