// O ecrã de juntar um pedal (v1.11, escolha do utilizador entre quatro desenhos; ver Palco.h): os pedais todos à esquerda e, à direita, o que
// faz o escolhido, os botões principais dele e onde entra.
#include "Palco.h"
#include "Ajuda.h"
#include "Icones.h"
#include "Lingua.h"

namespace stage
{
using namespace colours;
using lingua::T;
using lingua::N;

namespace
{
    struct Ficha
    {
        const char *id, *titulo, *familia;
        std::vector<std::pair<const char*, const char*>> botoes;   // os principais (até cinco): o parâmetro e o nome
    };

    // Por famílias, pela ordem de se verem.
    const std::vector<Ficha>& fichas()
    {
        static const std::vector<Ficha> l {
            { "COMPRESSOR",   "COMPRESSOR",  "Dinâmica",       { { "comp_sustain", "Sustain" }, { "comp_attack", "Ataque" }, { "comp_release", "Libertação" }, { "comp_level", "Nível" } } },
            { "BOOST",        "BOOST",       "Dinâmica",       { { "boost_level", "Nível" }, { "boost_graves", "Graves" }, { "boost_treble", "Agudos" } } },
            { "OVERDRIVE",    "OVERDRIVE",   "Distorção",      { { "od_drive", "Drive" }, { "od_tone", "Tom" }, { "od_level", "Nível" }, { "od_bass", "Graves" } } },
            { "FUZZ",         "FUZZ",        "Distorção",      { { "fuzz_drive", "Drive" }, { "fuzz_tone", "Tom" }, { "fuzz_level", "Nível" } } },
            { "PEDAL NAM",    "PEDAL NAM",   "Distorção",      { { "nam_drive", "Drive" }, { "nam_tone", "Tom" }, { "nam_level", "Nível" }, { "nam_mix", "Misturar" } } },
            { "OCTAVER",      "OCTAVER",     "Altura e synth", { { "oct_level", "Oitava abaixo" }, { "oct_up_mix", "Oitava acima" }, { "oct_dry", "Direto" } } },
            { "PITCH",        "PITCH",       "Altura e synth", { { "pitch_semi", "Semitons" }, { "pitch_mix", "Mistura" } } },
            { "SINTETIZADOR", "SYNTH",       "Altura e synth", { { "synth_mix", "Mistura" }, { "synth_filter", "Filtro" }, { "synth_reso", "Ressonância" }, { "synth_env", "Envelope" } } },
            { "ARPEJO",       "ARPEGGIATOR", "Altura e synth", { { "arp_gate", "Duração" }, { "arp_tone", "Tom" }, { "arp_level", "Nível" }, { "arp_mix", "Mistura" } } },
            { "AUTO-WAH",     "AUTO-WAH",    "Filtros e EQ",   { { "awah_sens", "Sensibilidade" }, { "awah_range", "Alcance" }, { "awah_q", "Q" }, { "awah_level", "Volume" } } },
            { "EQ",           "EQ",          "Filtros e EQ",   {} },
            { "PARAM EQ",     "PARAM EQ",    "Filtros e EQ",   { { "peq_low_gain", "Graves" }, { "peq_mid_gain", "Médios" }, { "peq_mid_freq", "Médios: frequência" }, { "peq_high_gain", "Agudos" } } },
            { "CHORUS",       "CHORUS",      "Modulação",      { { "chorus_rate", "Velocidade" }, { "chorus_depth", "Profundidade" }, { "chorus_cor", "Cor" }, { "chorus_mix", "Mistura" } } },
            { "FLANGER",      "FLANGER",     "Modulação",      { { "flanger_rate", "Velocidade" }, { "flanger_depth", "Profundidade" }, { "flanger_fb", "Realimentação" }, { "flanger_mix", "Mistura" } } },
            { "PHASER",       "PHASER",      "Modulação",      { { "phaser_rate", "Velocidade" }, { "phaser_depth", "Profundidade" }, { "phaser_fb", "Ressonância" }, { "phaser_cor", "Cor" } } },
            { "UNIVIBE",      "UNIVIBE",     "Modulação",      { { "univibe_rate", "Velocidade" }, { "univibe_depth", "Intensidade" }, { "univibe_cor", "Cor" }, { "univibe_largura", "Largura" } } },
            { "TREMOLO",      "TREMOLO",     "Modulação",      { { "trem_rate", "Velocidade" }, { "trem_depth", "Profundidade" } } },
            { "SLICER",       "SLICER",      "Modulação",      { { "slicer_depth", "Profundidade" }, { "slicer_smooth", "Suavidade" }, { "slicer_estereo", "Estéreo" } } },
            { "DELAY",        "DELAY",       "Delay e reverb", { { "delay_time", "Tempo" }, { "delay_fb", "Repetições" }, { "delay_mix", "Mistura" }, { "delay_age", "Fita" } } },
            { "REVERB",       "REVERB",      "Delay e reverb", { { "reverb_size", "Tamanho" }, { "reverb_tom", "Tom" }, { "reverb_mix", "Mistura" } } },
        };
        return l;
    }

    const Ficha& fichaDe (const juce::String& id)
    {
        for (const auto& f : fichas())
            if (id == f.id)
                return f;
        return fichas().front();
    }

    juce::String u8 (const char* t) { return juce::String::fromUTF8 (t); }

    juce::Colour corDoPedal (const juce::String& id, juce::Colour fundoDele)
    {
        return legivel (colours::pedais == ambiente::Cores::soLigados ? ac : PedalPill::corDe (id), fundoDele);
    }
}

juce::String EcraPedais::nomeBonito (const juce::String& id) { return misto (upper (N (u8 (fichaDe (id).titulo)))); }

EcraPedais::EcraPedais (BactoneProcessor& p, int filaDoMais) : proc (p), filaPedida (filaDoMais)
{
    setWantsKeyboardFocus (true);
    fechar.setTitle (T ("Fechar"));
    fechar.onClick = [this] { if (onFechar != nullptr) onFechar(); };
    for (int f = 0; f < 2; ++f)
    {
        lugares[(size_t) f].nome = false;
        lugares[(size_t) f].texto = f == 0 ? "Em frente" : "No loop";
        lugares[(size_t) f].botao = true;
        lugares[(size_t) f].onClick = [this, f] { setFila (f); };
        addChildComponent (lugares[(size_t) f]);
    }
    juntar.primario = juntar.feito = true;
    juntar.onClick = [this] { confirma(); };
    addAndMakeVisible (juntar);
    addAndMakeVisible (fechar);
}

void EcraPedais::comeca()
{
    // Os que faltam primeiro, por famílias; depois os que já estão na cadeia.
    ids.clear();
    livres = 0;
    for (const bool dentro : { false, true })
        for (const auto& f : fichas())
            if (BactoneProcessor::pedaisDasFilas().contains (f.id) && naCadeia (f.id) == dentro)
            {
                ids.add (f.id);
                livres += dentro ? 0 : 1;
            }
    // O primeiro que caiba na fila do «+» em que se tocou.
    juce::String primeiro = ids[0];
    for (int i = livres; --i >= 0;)
        if (podeIr (ids[i], filaPedida))
            primeiro = ids[i];
    escolhe (primeiro);
}

bool EcraPedais::naCadeia (const juce::String& id) const { return estaNaCadeia != nullptr && estaNaCadeia (id); }
bool EcraPedais::podeIr (const juce::String& id, int f) const { return cabeEm != nullptr && cabeEm (id, f); }

void EcraPedais::escolhe (const juce::String& id)
{
    if (! ids.contains (id))
        return;
    escolhido = id;
    fila = podeIr (id, filaPedida) ? filaPedida : podeIr (id, 1 - filaPedida) ? 1 - filaPedida : -1;
    botoes.clear();
    auto junta = [this] (const juce::String& pid, const juce::String& nome)
    {
        if (auto* par = dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (pid)))
        {
            auto b = std::make_unique<AmpKnob> (*par, nome);
            b->onRightClick = midiMenu;
            b->setTooltip (ajuda::parametro (pid));
            addAndMakeVisible (*b);
            botoes.push_back (std::move (b));
        }
    };
    if (id == "EQ")
        for (const int banda : { 0, 2, 4, 6 })   // quatro das sete bandas, dos graves aos agudos
            junta (BactoneProcessor::eqBandaId (2, banda), BactoneProcessor::eqBandaNome (2, banda));
    for (const auto& [pid, nome] : fichaDe (id).botoes)
        junta (pid, upper (N (u8 (nome))));
    atualiza();
}

void EcraPedais::setFila (int f)
{
    if (! podeIr (escolhido, f))
        return;
    fila = f;
    atualiza();
}

void EcraPedais::atualiza()
{
    const bool dentro = naCadeia (escolhido);
    for (int f = 0; f < 2; ++f)
    {
        auto& l = lugares[(size_t) f];
        l.setVisible (! dentro);
        l.escolhida = fila == f;
        l.fraca = ! podeIr (escolhido, f);
        l.setEnabled (! l.fraca);
        l.repaint();
    }
    juntar.setButtonText ((dentro ? T ("Abrir {pedal}") : T ("Juntar {pedal}")).replace ("{pedal}", nomeBonito (escolhido)));
    juntar.setEnabled (dentro || fila >= 0);
    resized();
    repaint();
}

void EcraPedais::confirma()
{
    if (onEscolha != nullptr && (naCadeia (escolhido) || fila >= 0))
        onEscolha (escolhido, fila);
}

juce::String EcraPedais::aviso() const
{
    // Onde o sítio é estranho ou não há lugar, diz-se antes de juntar.
    if (naCadeia (escolhido))
        return T ("Já está na cadeia.");
    if (fila < 0)
        return misto (T ("FILA CHEIA: TIRA UM PEDAL"));
    if (fila == 1 && (escolhido == "OCTAVER" || escolhido == "PITCH"))
        return T ("Funciona melhor em frente do amp.");
    // (v1.16) Quando o outro sítio só não se pode escolher por estar cheio, diz-se porquê.
    if (fila == 0 && escolhido != "SINTETIZADOR" && ! podeIr (escolhido, 1) && escolhido != "CHORUS" && escolhido != "PHASER" && escolhido != "UNIVIBE" && escolhido != "FLANGER")
        return T ("O loop está cheio: para o pôr lá, tira primeiro um pedal do loop.");
    if (fila == 1 && ! podeIr (escolhido, 0) && escolhido != "DELAY" && escolhido != "REVERB")
        return T ("A fila da frente está cheia: para o pôr lá, tira primeiro um pedal.");
    if (fila == 0 && (escolhido == "CHORUS" || escolhido == "PHASER" || escolhido == "UNIVIBE" || escolhido == "FLANGER"))
        return podeIr (escolhido, 1) ? T ("Em frente fica em mono. No loop abre em estéreo.") : T ("Em frente fica em mono. Para o ter em estéreo, tira um pedal do loop.");
    return {};
}

float EcraPedais::escala() const { return juce::jlimit (0.6f, 1.4f, juce::jmin ((float) getWidth() / 1444.0f, (float) getHeight() / 612.0f)); }

juce::Rectangle<float> EcraPedais::ficha() const
{
    const float k = escala(), m = 26.0f * k;
    auto r = getLocalBounds().toFloat().reduced (m);
    r.removeFromTop (juce::jmax (30.0f, 46.0f * k) - 0.0f);
    return r.removeFromRight (r.getWidth() * 0.5f);
}

juce::Rectangle<float> EcraPedais::area (int i) const
{
    const float k = escala(), m = 26.0f * k, gap = 9.0f * k;
    auto r = getLocalBounds().toFloat().reduced (m);
    r.removeFromTop (juce::jmax (30.0f, 46.0f * k));
    r = r.removeFromLeft (r.getWidth() * 0.5f - 22.0f * k);
    const int filas = juce::jmax (1, (ids.size() + 2) / 3);
    const float w = (r.getWidth() - 2.0f * gap) / 3.0f, h = juce::jmin (72.0f * k, (r.getHeight() - (float) (filas - 1) * gap) / (float) filas);
    return { r.getX() + (float) (i % 3) * (w + gap), r.getY() + (float) (i / 3) * (h + gap), w, h };
}

int EcraPedais::qual (juce::Point<float> p) const
{
    for (int i = 0; i < ids.size(); ++i)
        if (area (i).contains (p))
            return i;
    return -1;
}

void EcraPedais::resized()
{
    const float k = escala(), dentro = 32.0f * k;
    const int lado = juce::roundToInt (juce::jmax (26.0f, 34.0f * k));
    fechar.setBounds (getWidth() - lado - juce::roundToInt (20.0f * k), juce::roundToInt (18.0f * k), lado, lado);
    auto r = ficha().reduced (dentro, 26.0f * k);
    // Em baixo: onde entra e o botão de juntar.
    auto baixo = r.removeFromBottom (juce::jmax (32.0f, 48.0f * k)).toNearestInt();
    if (lugares[0].isVisible())
    {
        baixo.removeFromLeft (juce::roundToInt (62.0f * k));
        for (auto& l : lugares)
        {
            l.px = juce::jmax (12.0f, 17.0f * k);
            l.setBounds (baixo.removeFromLeft (juce::jmax (juce::roundToInt (104.0f * k), l.larguraPara() + juce::roundToInt (juce::jmax (20.0f, 26.0f * k)))));
            baixo.removeFromLeft (juce::roundToInt (10.0f * k));
        }
    }
    juntar.pxMax = juce::jmax (13.0f, 20.0f * k);
    juntar.setBounds (baixo);
    r.removeFromBottom (34.0f * k);   // o aviso
    auto zona = r.removeFromBottom (138.0f * k);
    const int n = (int) botoes.size();
    const float w = zona.getWidth() / (float) juce::jmax (1, juce::jmax (n, 3));
    zona = zona.withSizeKeepingCentre (w * (float) n, zona.getHeight());
    for (auto& b : botoes)
    {
        b->diametroMax = 74.0f * k;
        b->letraNome = juce::jmax (11.0f, 16.0f * k);
        b->letraValor = juce::jmax (10.5f, 15.0f * k);
        b->setBounds (zona.removeFromLeft (w).toNearestInt());
    }
}

void EcraPedais::paint (juce::Graphics& g)
{
    const float k = escala();
    g.fillAll (fundo);
    desenhaCartao (g, getLocalBounds().toFloat(), 9.0f);
    const float m = 26.0f * k;
    g.setColour (tx2);
    g.setFont (letra (juce::jmax (17.0f, 26.0f * k), 600));
    g.drawText (T ("Juntar um pedal"), juce::Rectangle<float> (m, m - 8.0f * k, (float) getWidth() * 0.5f, 36.0f * k), juce::Justification::centredLeft, false);

    for (int i = 0; i < ids.size(); ++i)
    {
        const auto r = area (i).reduced (0.5f);
        const bool dentro = i >= livres, este = ids[i] == escolhido;
        const auto cheio = este ? up2 : dentro ? fundo2 : i == porCima ? up2 : up;
        g.setColour (cheio);
        g.fillRoundedRectangle (r, 7.0f * k);
        g.setColour (este ? tx2 : i == porCima ? mut : borda2.withMultipliedAlpha (dentro ? 0.6f : 1.0f));
        g.drawRoundedRectangle (este ? r.reduced (0.5f) : r, 7.0f * k, este ? 1.8f : 1.0f);
        const float alfa = dentro && ! este ? 0.45f : 1.0f, lado = juce::jmin (r.getHeight() * 0.5f, 25.0f * k);
        desenhaIcone (g, ids[i], juce::Rectangle<float> (lado, lado).withCentre ({ r.getX() + 13.0f * k + lado * 0.5f, r.getCentreY() }), corDoPedal (ids[i], cheio).withMultipliedAlpha (alfa));
        g.setColour (dentro && ! este ? mut.withMultipliedAlpha (0.85f) : tx2);
        g.setFont (letra (juce::jmax (12.0f, 18.0f * k), 600));
        g.drawFittedText (nomeBonito (ids[i]), r.withTrimmedLeft (lado + 24.0f * k).withTrimmedRight (6.0f * k).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

    // A ficha do escolhido.
    const auto f = ficha();
    g.setColour (fundo2);
    g.fillRoundedRectangle (f, 9.0f * k);
    g.setColour (borda2);
    g.drawRoundedRectangle (f.reduced (0.5f), 9.0f * k, 1.0f);
    auto r = f.reduced (32.0f * k, 26.0f * k);
    const auto cor = corDoPedal (escolhido, fundo2);
    auto topo = r.removeFromTop (66.0f * k);
    desenhaIcone (g, escolhido, topo.removeFromLeft (62.0f * k).withSizeKeepingCentre (60.0f * k, 60.0f * k), cor);
    topo.removeFromLeft (20.0f * k);
    g.setColour (tx2);
    g.setFont (letra (juce::jmax (20.0f, 36.0f * k), 600));
    g.drawFittedText (nomeBonito (escolhido), topo.removeFromTop (42.0f * k).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (cor);
    g.setFont (letra (juce::jmax (9.5f, 13.0f * k), 600).withExtraKerningFactor (0.12f));
    g.drawText (upper (T (u8 (fichaDe (escolhido).familia))), topo, juce::Justification::centredLeft, false);

    // O que faz: as frases da ajuda que couberem inteiras.
    r.removeFromTop (14.0f * k);
    const float base = f.getBottom() - 26.0f * k - juce::jmax (32.0f, 48.0f * k) - (34.0f + 138.0f) * k;
    r = r.withBottom (base - 6.0f * k);
    auto frases = juce::StringArray::fromTokens (ajuda::painel (escolhido).replace (". ", ".\n"), "\n", {});
    juce::TextLayout texto;
    while (! frases.isEmpty())
    {
        juce::AttributedString a (frases.joinIntoString (" "));
        a.setFont (letra (juce::jmax (12.5f, 18.5f * k), 500));
        a.setColour (tx2.withMultipliedAlpha (0.9f));
        a.setLineSpacing (3.0f * k);
        texto.createLayout (a, r.getWidth());
        if (texto.getHeight() <= r.getHeight() || frases.size() == 1)
            break;
        frases.remove (frases.size() - 1);
    }
    texto.draw (g, r);

    if (const auto a = aviso(); a.isNotEmpty())
    {
        const auto linha = juce::Rectangle<float> (f.getX() + 32.0f * k, base + 138.0f * k, f.getWidth() - 64.0f * k, 26.0f * k);
        g.setColour (mut);
        g.setFont (letra (juce::jmax (11.0f, 15.0f * k), 600));
        g.drawFittedText (a, linha.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
    if (lugares[0].isVisible())
    {
        g.setColour (mut);
        g.setFont (letra (juce::jmax (9.5f, 12.5f * k), 600).withExtraKerningFactor (0.1f));
        g.drawText (T ("ONDE"), juce::Rectangle<float> (f.getX() + 32.0f * k, (float) lugares[0].getY(), 60.0f * k, (float) lugares[0].getHeight()), juce::Justification::centredLeft, false);
    }
}

void EcraPedais::mouseMove (const juce::MouseEvent& e)
{
    if (const int i = qual (e.position); i != porCima)
    {
        porCima = i;
        setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void EcraPedais::mouseExit (const juce::MouseEvent&)
{
    porCima = -1;
    repaint();
}

void EcraPedais::mouseDown (const juce::MouseEvent& e)
{
    if (const int i = qual (e.position); i >= 0)
        escolhe (ids[i]);
}

void EcraPedais::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (qual (e.position) >= 0)
        confirma();
}

bool EcraPedais::keyPressed (const juce::KeyPress& t)
{
    if (t == juce::KeyPress::escapeKey)
    {
        if (onFechar != nullptr)
            onFechar();
        return true;
    }
    if (t == juce::KeyPress::returnKey)
    {
        confirma();
        return true;
    }
    const int passo = t == juce::KeyPress::leftKey ? -1 : t == juce::KeyPress::rightKey ? 1 : t == juce::KeyPress::upKey ? -3 : t == juce::KeyPress::downKey ? 3 : 0;
    if (passo == 0)
        return false;
    escolhe (ids[juce::jlimit (0, ids.size() - 1, ids.indexOf (escolhido) + passo)]);
    return true;
}

void EcraPedais::refresh()
{
    for (auto& b : botoes)
        b->refresh();
}

void EcraPedais::Cruz::paintButton (juce::Graphics& g, bool porCimaDela, bool)
{
    const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (13.0f, 13.0f);
    g.setColour (porCimaDela ? tx2 : mut);
    g.drawLine ({ r.getTopLeft(), r.getBottomRight() }, 2.0f);
    g.drawLine ({ r.getTopRight(), r.getBottomLeft() }, 2.0f);
}
}
