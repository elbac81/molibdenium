// O painel da coluna e a faixa das ações (v0.53, a proposta 6D; ver Palco.h).
#include "Palco.h"
#include "Lingua.h"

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
    botaoIr.onClick = [this] { if (! locked && onIr != nullptr) onIr(); };
    botaoNativa.onClick = [this] { if (! locked && onNativa != nullptr) onNativa(); };
    mesmaBotao.comLed = true;
    mesmaBotao.texto = juce::String::fromUTF8 ("A mesma coluna nos três canais");
    mesmaBotao.onClick = [this] { if (! locked && onMesma != nullptr) onMesma(); };
    const juce::String textos[] { "Escolher IR", "Importar IR", "Sem IR", juce::String::fromUTF8 ("Ajustar a nativa ›") };
    for (size_t i = 0; i < acoes.size(); ++i)
    {
        acoes[i].texto = textos[i];
        acoes[i].onClick = [this, i]
        {
            if (locked)
                return;
            const std::function<void()>* f[] { &onEscolherIr, &onImportarIr, &onSemIr, &onAjustarNativa };
            if (*f[i] != nullptr)
                (*f[i])();
        };
    }
    // ‹ › à volta do nome da IR (v0.56; o utilizador: «uns botõezinhos para a esquerda e para a direita»).
    irAnterior.onClick = [this] { if (! locked && onPassoIr != nullptr) onPassoIr (-1); };
    irSeguinte.onClick = [this] { if (! locked && onPassoIr != nullptr) onPassoIr (1); };
    for (auto* p : { &ligar, &botaoIr, &botaoNativa, &mesmaBotao, &irAnterior, &irSeguinte })
        addAndMakeVisible (p);
    for (auto& a : acoes)
        addAndMakeVisible (a);
}

void PainelColuna::set (const std::array<Canal, 3>& novos, int tocar, int esc, bool lig, bool mes)
{
    esc = juce::jlimit (0, 2, esc);
    if (novos == canais && tocar == aTocar && esc == escolhido && lig == ligada && mes == mesma)
        return;
    const bool mudaBotoes = canais[(size_t) escolhido].fonte != novos[(size_t) esc].fonte || esc != escolhido;
    canais = novos;
    aTocar = tocar;
    escolhido = esc;
    ligada = lig;
    mesma = mes;
    ligar.ligada = ligada;
    ligar.texto = ligada ? "LIGADO" : "DESLIGADO";
    const bool nativa = canais[(size_t) escolhido].fonte == fonteNativa;
    botaoIr.escolhida = ! nativa;
    botaoNativa.escolhida = nativa;
    mesmaBotao.ligada = mesma;
    for (auto* p : { &ligar, &botaoIr, &botaoNativa, &mesmaBotao })
        p->repaint();
    juce::ignoreUnused (mudaBotoes);
    resized();   // (o LIGADO / DESLIGADO muda de largura; com a nativa, os botões mudam)
    repaint();
}

void PainelColuna::resized()
{
    // As medidas para o pedal desenhado de 284 x 427 (o mesmo lugar), na proporção.
    const auto r = getLocalBounds().toFloat();
    k = juce::jlimit (0.6f, 1.6f, juce::jmin (r.getWidth() / 284.0f, r.getHeight() / 427.0f));
    const float m = 12.0f * k, gap = 6.0f * k;
    auto dentro = r.reduced (m);
    const float px = 12.0f * k;

    // Em cima: CABINET e o LIGADO.
    auto cima = dentro.removeFromTop (28.0f * k);
    ligar.px = px;
    const float wLigar = juce::jmin ((float) ligar.larguraPara(), cima.getWidth() * 0.55f);
    ligar.setBounds (cima.removeFromRight (wLigar).toNearestInt());
    titulo = cima;
    dentro.removeFromTop (10.0f * k);

    // Os três canais lado a lado.
    auto linha = dentro.removeFromTop (juce::jmin (128.0f * k, dentro.getHeight() * 0.36f));
    const float wCartao = (linha.getWidth() - 2.0f * gap) / 3.0f;
    for (size_t c = 0; c < 3; ++c)
    {
        cartoes[c] = linha.removeFromLeft (wCartao);
        linha.removeFromLeft (gap);
    }
    dentro.removeFromTop (12.0f * k);

    // O canal escolhido: o nome e a coluna (com a IR, ‹ nome ›); IR | NATIVA; as ações.
    escolhidoArea = dentro.removeFromTop (34.0f * k);
    {
        auto e = escolhidoArea;
        e.removeFromLeft (juce::GlyphArrangement::getStringWidth (letra (17.0f * k, 800), nomesCanais[escolhido]) + 10.0f * k);
        const bool comSetas = canais[(size_t) escolhido].fonte != fonteNativa;
        const float ws = 44.0f * k;
        for (auto* p : { &irAnterior, &irSeguinte })
        {
            p->px = 18.0f * k;   // (a pílula tira 12 px de cada lado nesta escala)
            p->setVisible (comSetas);
        }
        if (comSetas)
        {
            irAnterior.setBounds (e.removeFromLeft (ws).withSizeKeepingCentre (ws, 30.0f * k).toNearestInt());
            irSeguinte.setBounds (e.removeFromRight (ws).withSizeKeepingCentre (ws, 30.0f * k).toNearestInt());
            e.reduce (4.0f * k, 0.0f);
        }
        nomeIrArea = e;
    }
    dentro.removeFromTop (6.0f * k);
    auto seg = dentro.removeFromTop (30.0f * k);
    for (auto* p : { &botaoIr, &botaoNativa })
    {
        p->px = px;
        p->setBounds (seg.removeFromLeft ((seg.getWidth() - gap) * (p == &botaoIr ? 0.5f : 1.0f)).toNearestInt());
        seg.removeFromLeft (gap);
    }
    dentro.removeFromTop (8.0f * k);
    // Com a IR: Escolher, Importar e Sem IR (e Ajustar a nativa à parte); com a nativa, só Ajustar a
    // nativa (larga) e Escolher IR (volta à IR).
    const bool nativa = canais[(size_t) escolhido].fonte == fonteNativa;
    const float hBotao = 30.0f * k;
    auto grelha = dentro.removeFromTop (hBotao * 2.0f + gap);
    for (auto& a : acoes)
        a.px = px;
    if (nativa)
    {
        acoes[3].setBounds (grelha.removeFromTop (hBotao).toNearestInt());
        grelha.removeFromTop (gap);
        acoes[0].setBounds (grelha.removeFromLeft ((grelha.getWidth() - gap) * 0.5f).toNearestInt());
        grelha.removeFromLeft (gap);
        acoes[1].setBounds (grelha.toNearestInt());
        acoes[2].setBounds ({});
    }
    else
    {
        auto l1 = grelha.removeFromTop (hBotao);
        grelha.removeFromTop (gap);
        const float w = (l1.getWidth() - gap) * 0.5f;
        acoes[0].setBounds (l1.removeFromLeft (w).toNearestInt());
        l1.removeFromLeft (gap);
        acoes[1].setBounds (l1.toNearestInt());
        acoes[2].setBounds (grelha.removeFromLeft (w).toNearestInt());
        grelha.removeFromLeft (gap);
        acoes[3].setBounds (grelha.toNearestInt());
    }
    dentro.removeFromTop (10.0f * k);
    mesmaBotao.px = 11.5f * k;
    mesmaBotao.peso = 600;
    mesmaBotao.setBounds (dentro.removeFromTop (30.0f * k).toNearestInt());
    dentro.removeFromTop (8.0f * k);
    dica = dentro;
    for (auto& a : acoes)
        a.setVisible (! a.getBounds().isEmpty());
}

void PainelColuna::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    desenhaCartao (g, r.reduced (0.5f), 14.0f * k);
    g.setColour (mut);
    g.setFont (fonteEtiqueta (12.0f * k));
    g.drawText (lingua::N ("COLUNA"), titulo, juce::Justification::centredLeft, false);

    for (int c = 0; c < 3; ++c)
    {
        const auto& canal = canais[(size_t) c];
        auto a = cartoes[(size_t) c];
        const bool esc = c == escolhido;
        g.setColour (fundo2);
        g.fillRoundedRectangle (a, 10.0f * k);
        g.setColour (esc ? ac : borda);
        g.drawRoundedRectangle (a.reduced (0.75f), 10.0f * k, esc ? 2.0f : 1.0f);
        a = a.reduced (5.0f * k, 7.0f * k);
        // O nome do canal, com um ponto verde no que está a tocar.
        auto nome = a.removeFromTop (18.0f * k);
        g.setColour (esc ? ac3 : tx2);
        g.setFont (letra (14.0f * k, 800));
        g.drawFittedText (nomesCanais[c], nome.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        if (c == aTocar)
        {
            const float d = 6.0f * k;
            g.setColour (colours::on);
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ a.getRight() - d * 0.5f, nome.getCentreY() }));
        }
        a.removeFromTop (4.0f * k);
        auto desenho = a.removeFromTop (a.getHeight() * 0.5f);
        desenhaColunaFisica (g, desenho.withSizeKeepingCentre (juce::jmin (desenho.getWidth(), desenho.getHeight() * 1.3f), desenho.getHeight()),
                             canal.altifalantes, canal.fonte != fonteNenhuma, ligada && canal.soa);
        a.removeFromTop (4.0f * k);
        g.setColour (tx2);
        g.setFont (letra (11.0f * k, 600));
        g.drawFittedText (canal.nome, a.removeFromTop (15.0f * k).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour (mut);
        g.setFont (letra (10.0f * k, 600));
        g.drawFittedText (canal.fonte == fonteIr ? juce::String ("IR") : canal.fonte == fonteNativa ? T ("nativa") : juce::String::fromUTF8 ("—"),
                          a.removeFromTop (13.0f * k).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }

    // A linha de cima do canal escolhido.
    {
        g.setColour (borda);
        g.fillRect (escolhidoArea.withHeight (1.0f).translated (0.0f, -6.0f * k));
        auto e = escolhidoArea;
        g.setColour (ac3);
        g.setFont (letra (17.0f * k, 800));
        const juce::String nome (nomesCanais[escolhido]);
        const float w = juce::GlyphArrangement::getStringWidth (letra (17.0f * k, 800), nome) + 10.0f * k;
        g.drawText (nome, e.removeFromLeft (w), juce::Justification::centredLeft, false);
        const auto& canal = canais[(size_t) escolhido];
        if (canal.fonte == fonteNativa)
        {
            g.setColour (mut);
            g.setFont (letra (11.0f * k, 600));
            const auto texto = canal.detalhe.isEmpty() ? canal.nome : canal.nome + juce::String::fromUTF8 (" · ") + canal.detalhe;
            g.drawFittedText (texto, e.toNearestInt(), juce::Justification::centredRight, 2, 0.75f);
        }
        else
        {
            // Entre ‹ e ›: o nome da IR e, por baixo, onde está na biblioteca (ou o que lhe acontece).
            auto a = nomeIrArea;
            g.setColour (tx);
            g.setFont (letra (13.0f * k, 700));
            g.drawFittedText (canal.nome, a.removeFromTop (a.getHeight() * 0.56f).toNearestInt(), juce::Justification::centredBottom, 1, 0.6f);
            const auto baixo = canal.detalhe.isNotEmpty() ? canal.detalhe : canal.posicao;
            g.setColour (mut);
            g.setFont (letra (10.0f * k, 600));
            g.drawFittedText (baixo, a.toNearestInt(), juce::Justification::centredTop, 1, 0.75f);
        }
    }

    if (dica.getHeight() >= 26.0f * k)
    {
        g.setColour (mut);
        g.setFont (letra (10.5f * k, 600));
        const auto texto = mesma ? T ("O que mudares aqui vale para os três canais.")
                                 : T ("Toca num canal para o escolher (não muda o que está a tocar).");
        g.drawFittedText (texto, dica.toNearestInt(), juce::Justification::topLeft, 3, 0.9f);
    }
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
    const juce::String textos[] { "Escolher IR", "Importar IR", "Sem IR", juce::String::fromUTF8 ("Nativa ›"), {}, {} };
    for (size_t i = 0; i < botoes.size(); ++i)
    {
        botoes[i].texto = textos[i];
        botoes[i].onClick = [this, i]
        {
            if (i < 4)
            {
                const std::function<void()>* f[] { &onEscolherIr, &onImportarIr, &onSemIr, &onNativa };
                if (*f[i] != nullptr)
                    (*f[i])();
            }
            else if (onCopiar != nullptr)
            {
                // Os outros dois canais, pela ordem.
                int outro = 0, n = 0;
                for (int c = 0; c < 3; ++c)
                    if (c != canal && n++ == (int) i - 4)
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
            auto& b = botoes[(size_t) (4 + n++)];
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
        if (i == 4)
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
    if (botoes[4].isVisible())
    {
        g.setColour (borda2);
        const float x = (float) botoes[4].getX() - 9.0f * k;
        g.fillRect (juce::Rectangle<float> (x, r.getCentreY() - 11.0f * k, 1.0f, 22.0f * k));
    }
}
}
