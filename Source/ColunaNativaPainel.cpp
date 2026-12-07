#include "ColunaNativaPainel.h"
#include "Ajuda.h"
#include "Biblioteca.h"

// O painel da coluna nativa (ver ColunaNativaPainel.h). Os textos estão em português e passam pelo
// T() ao pintar (as pílulas fazem-no sozinhas).
namespace stage
{
using lingua::T;
using namespace colunanativa;

namespace
{
    const juce::Colour coresMicro[numMicros] { juce::Colour (0xffe0a530), juce::Colour (0xff6fb7ff), juce::Colour (0xffe36fa8) };
    juce::Colour corMicro (int k) { return k == 0 ? colours::ac : coresMicro[k]; }
    const char* const nomeCanal[3] { "CLEAN", "CRUNCH", "LEAD" };
    constexpr int margem = 16, vao = 8, altPilula = 34, altBarra = 46;
}

// --- Uma barra (um valor que se arrasta; toque e rato; duplo clique volta ao de origem) ---

class ColunaNativaPainel::Barra : public juce::Component
{
public:
    juce::String nome;
    float minimo = 0, maximo = 1, valor = 0, omissao = 0;
    juce::Colour cor { colours::ac };
    std::function<juce::String (float)> texto;
    std::function<void (float)> onMuda;
    bool arrastando = false;

    void set (float v) { if (v != valor) { valor = v; repaint(); } }

    juce::Rectangle<float> trilho() const
    {
        return getLocalBounds().toFloat().reduced (10.0f, 0.0f).removeFromBottom (20.0f).withSizeKeepingCentre ((float) getWidth() - 20.0f, 6.0f);
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f, 0.0f);
        auto topo = r.removeFromTop (20.0f);
        g.setFont (letra (12.0f, 700));
        g.setColour (colours::mut);
        g.drawText (T (nome), topo, juce::Justification::centredLeft, true);
        g.setColour (colours::tx2);
        g.setFont (letra (13.0f, 800));
        g.drawText (texto != nullptr ? texto (valor) : juce::String (valor, 1), topo, juce::Justification::centredRight, true);
        const auto t = trilho();
        g.setColour (colours::trk);
        g.fillRoundedRectangle (t, 3.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (valor - minimo) / (maximo - minimo));
        g.setColour (cor);
        g.fillRoundedRectangle (t.withWidth (t.getWidth() * frac), 3.0f);
        const float x = t.getX() + t.getWidth() * frac;
        g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ x, t.getCentreY() }));
        if (arrastando)
        {
            g.setColour (cor.withAlpha (0.25f));
            g.fillEllipse (juce::Rectangle<float> (28.0f, 28.0f).withCentre ({ x, t.getCentreY() }));
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { arrastando = true; mexe (e); }
    void mouseDrag (const juce::MouseEvent& e) override { mexe (e); }
    void mouseUp (const juce::MouseEvent&) override { arrastando = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { muda (omissao); }

private:
    void mexe (const juce::MouseEvent& e)
    {
        const auto t = trilho();
        const float frac = juce::jlimit (0.0f, 1.0f, ((float) e.x - t.getX()) / t.getWidth());
        muda (minimo + frac * (maximo - minimo));
    }
    void muda (float v)
    {
        valor = v;
        repaint();
        if (onMuda != nullptr)
            onMuda (v);
    }
};

// --- O altifalante: de frente (posição de cada micro) e de lado (distância e ângulo) ---

class ColunaNativaPainel::Vista : public juce::Component
{
public:
    explicit Vista (ColunaNativaPainel& p) : painel (p) {}
    std::function<void()> onMuda, onEscolhe;
    int escolhido = 0;

    juce::Rectangle<float> frente() const
    {
        auto r = getLocalBounds().toFloat().reduced (8.0f);
        const float lado = juce::jmin (r.getHeight(), r.getWidth() * 0.56f);
        return r.removeFromLeft (lado).withSizeKeepingCentre (lado, lado);
    }
    juce::Rectangle<float> deLado() const
    {
        auto r = getLocalBounds().toFloat().reduced (8.0f);
        r.removeFromLeft (frente().getRight() - r.getX() + 12.0f);
        return r;
    }
    float raioCone() const { return frente().getWidth() * 0.46f * 0.86f; }
    juce::Point<float> pontoFrente (int k) const
    {
        const auto& m = painel.aj.micros[(size_t) k];
        const float a = juce::MathConstants<float>::twoPi * m.roda;
        return frente().getCentre() + juce::Point<float> (std::cos (a), std::sin (a)) * (m.posicao * raioCone());
    }
    float baffle() const { const auto s = deLado(); return s.getX() + s.getWidth() * 0.30f; }
    float alcance() const { const auto s = deLado(); return s.getRight() - 64.0f - baffle(); }
    juce::Point<float> pontoLado (int k) const
    {
        const auto& m = painel.aj.micros[(size_t) k];
        const auto s = deLado();
        const float raio = juce::jmin (s.getHeight() * 0.36f, raioCone());
        // A altura é a mesma do desenho de frente (o micro acima ou abaixo do centro).
        juce::ignoreUnused (k);
        return { baffle() + 8.0f + m.distancia / 30.0f * alcance(),
                 s.getCentreY() + m.posicao * raio * std::sin (juce::MathConstants<float>::twoPi * m.roda) };
    }

    void paint (juce::Graphics& g) override
    {
        const auto f = frente();
        g.setColour (colours::fundo2);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
        g.setColour (colours::borda);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);

        // De frente: a moldura, o anel, o cone com as nervuras e a tampa.
        const auto c = f.getCentre();
        const float rAnel = f.getWidth() * 0.46f, rCone = raioCone(), rTampa = rAnel * 0.27f;
        g.setColour (juce::Colour (0xff17191d));
        g.fillEllipse (juce::Rectangle<float> (rAnel * 2.06f, rAnel * 2.06f).withCentre (c));
        g.setColour (juce::Colour (0xff2a2c31));
        g.fillEllipse (juce::Rectangle<float> (rAnel * 2.0f, rAnel * 2.0f).withCentre (c));
        juce::ColourGradient cone (juce::Colour (0xff3a3833), c, juce::Colour (0xff1d1c1a), c.translated (rCone, 0), true);
        g.setGradientFill (cone);
        g.fillEllipse (juce::Rectangle<float> (rCone * 2.0f, rCone * 2.0f).withCentre (c));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        for (float q : { 0.45f, 0.62f, 0.8f })
            g.drawEllipse (juce::Rectangle<float> (rCone * 2.0f * q, rCone * 2.0f * q).withCentre (c), 1.0f);
        juce::ColourGradient tampa (juce::Colour (0xff57534b), c.translated (-rTampa * 0.4f, -rTampa * 0.4f), juce::Colour (0xff24221f), c.translated (rTampa, rTampa), true);
        g.setGradientFill (tampa);
        g.fillEllipse (juce::Rectangle<float> (rTampa * 2.0f, rTampa * 2.0f).withCentre (c));
        g.setFont (letra (11.0f, 700));
        g.setColour (colours::mut);
        g.drawText (T ("centro"), juce::Rectangle<float> (80.0f, 14.0f).withCentre (c.translated (0, rTampa + 9.0f)), juce::Justification::centred, false);
        g.drawText (T ("borda"), juce::Rectangle<float> (80.0f, 14.0f).withCentre (c.translated (0, rCone - 9.0f)), juce::Justification::centred, false);

        // De lado: o painel da frente, o cone (trapézio) com o íman, e cada micro.
        const auto s = deLado();
        if (s.getWidth() > 60.0f)
        {
            const float bx = baffle(), cy = s.getCentreY(), raio = juce::jmin (s.getHeight() * 0.36f, rCone);
            g.setColour (juce::Colour (0xff2a2c31));
            g.fillRect (juce::Rectangle<float> (bx - 3.0f, s.getY() + 10.0f, 6.0f, s.getHeight() - 20.0f));
            juce::Path p;
            p.startNewSubPath (bx, cy - raio);
            p.lineTo (bx - s.getWidth() * 0.16f, cy - raio * 0.22f);
            p.lineTo (bx - s.getWidth() * 0.16f, cy + raio * 0.22f);
            p.lineTo (bx, cy + raio);
            p.closeSubPath();
            g.setColour (juce::Colour (0xff3a3833));
            g.fillPath (p);
            g.setColour (juce::Colour (0xff4a4740));
            g.fillRoundedRectangle (juce::Rectangle<float> (bx - s.getWidth() * 0.27f, cy - raio * 0.3f, s.getWidth() * 0.11f, raio * 0.6f), 3.0f);
            // A régua da distância (0 a 30 cm).
            g.setColour (colours::borda2);
            const float yr = s.getBottom() - 16.0f;
            g.drawLine (bx + 8.0f, yr, bx + 8.0f + alcance(), yr, 1.0f);
            g.setFont (letra (11.0f, 700));
            g.setColour (colours::mut);
            for (int cm : { 0, 10, 20, 30 })
            {
                const float x = bx + 8.0f + cm / 30.0f * alcance();
                g.drawLine (x, yr - 3.0f, x, yr + 3.0f, 1.0f);
                g.drawText (juce::String (cm), juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ x, yr - 10.0f }), juce::Justification::centred, false);
            }
            g.drawText ("cm", juce::Rectangle<float> (40.0f, 12.0f).withCentre ({ bx + alcance() + 2.0f, yr + 10.0f }), juce::Justification::centredRight, false);
            g.setFont (letra (11.0f, 700));
            g.drawText (T ("de lado"), juce::Rectangle<float> (s.getX(), s.getY() + 4.0f, s.getWidth(), 14.0f), juce::Justification::centredLeft, false);
            for (int k = numMicros - 1; k >= 0; --k)
                if (painel.aj.micros[(size_t) k].ligado)
                    pintaMicroDeLado (g, k);
        }
        g.setFont (letra (11.0f, 700));
        g.setColour (colours::mut);
        g.drawText (T ("de frente"), juce::Rectangle<float> (f.getX(), getLocalBounds().toFloat().getY() + 6.0f, f.getWidth(), 14.0f).translated (6.0f, 0), juce::Justification::centredLeft, false);
        for (int k = numMicros - 1; k >= 0; --k)
            if (painel.aj.micros[(size_t) k].ligado)
                pintaMicroDeFrente (g, k);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        agarrado = -1;
        deLadoAgarrado = false;
        float melhor = 26.0f;
        for (int k = 0; k < numMicros; ++k)
        {
            if (! painel.aj.micros[(size_t) k].ligado)
                continue;
            if (const float dd = p.getDistanceFrom (pontoFrente (k)); dd < melhor)
            {
                melhor = dd;
                agarrado = k;
                deLadoAgarrado = false;
            }
            if (deLado().getWidth() > 60.0f)
                if (const float dd = p.getDistanceFrom (pontoLado (k)); dd < melhor)
                {
                    melhor = dd;
                    agarrado = k;
                    deLadoAgarrado = true;
                }
        }
        if (agarrado < 0)
        {
            // Num sítio vazio do cone: o micro escolhido vai para lá.
            agarrado = escolhido;
            deLadoAgarrado = ! frente().contains (p);
        }
        if (agarrado != escolhido)
        {
            escolhido = agarrado;
            if (onEscolhe != nullptr)
                onEscolhe();
        }
        anguloInicial = painel.aj.micros[(size_t) agarrado].angulo;
        yInicial = p.y;
        mexe (p, false);
    }
    void mouseDrag (const juce::MouseEvent& e) override { mexe (e.position, true); }
    void mouseUp (const juce::MouseEvent&) override { agarrado = -1; }

private:
    void mexe (juce::Point<float> p, bool arrastar)
    {
        if (agarrado < 0)
            return;
        auto& m = painel.aj.micros[(size_t) agarrado];
        if (! deLadoAgarrado)
        {
            const auto d = p - frente().getCentre();
            m.posicao = juce::jlimit (0.0f, 1.0f, d.getDistanceFromOrigin() / raioCone());
            if (d.getDistanceFromOrigin() > 2.0f)
            {
                float a = std::atan2 (d.y, d.x) / juce::MathConstants<float>::twoPi;
                m.roda = a < 0.0f ? a + 1.0f : a;
            }
        }
        else
        {
            m.distancia = juce::jlimit (0.0f, 30.0f, (p.x - baffle() - 8.0f) / alcance() * 30.0f);
            if (arrastar)
                m.angulo = juce::jlimit (0.0f, 90.0f, anguloInicial + (yInicial - p.y) * 0.5f);
        }
        repaint();
        if (onMuda != nullptr)
            onMuda();
    }
    void pintaMicroDeFrente (juce::Graphics& g, int k)
    {
        const auto p = pontoFrente (k);
        const auto cor = corMicro (k);
        if (k == escolhido)
        {
            g.setColour (cor.withAlpha (0.3f));
            g.fillEllipse (juce::Rectangle<float> (40.0f, 40.0f).withCentre (p));
        }
        g.setColour (cor);
        g.fillEllipse (juce::Rectangle<float> (26.0f, 26.0f).withCentre (p));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (juce::Rectangle<float> (26.0f, 26.0f).withCentre (p), 1.5f);
        g.setColour (inkFor (cor));
        g.setFont (letra (14.0f, 800));
        g.drawText (juce::String (k + 1), juce::Rectangle<float> (26.0f, 26.0f).withCentre (p), juce::Justification::centred, false);
    }
    void pintaMicroDeLado (juce::Graphics& g, int k)
    {
        const auto& m = painel.aj.micros[(size_t) k];
        const auto p = pontoLado (k);
        const auto cor = corMicro (k);
        // O corpo do micro, a apontar para o cone e inclinado pelo ângulo (a cabeça fica no sítio).
        juce::Path corpo;
        const float comp = 54.0f, larg = m.tipo == condensador ? 16.0f : 11.0f;
        corpo.addRoundedRectangle (0.0f, -larg * 0.5f, comp, larg, larg * 0.45f);
        corpo.applyTransform (juce::AffineTransform::rotation (-juce::degreesToRadians (m.angulo)).translated (p));
        g.setColour (k == escolhido ? cor : cor.withAlpha (0.75f));
        g.fillPath (corpo);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (corpo, juce::PathStrokeType (1.2f));
        g.setColour (cor);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (p));
        g.setColour (colours::tx2);
        g.setFont (letra (12.0f, 800));
        g.drawText (juce::String (k + 1), juce::Rectangle<float> (16.0f, 14.0f).withCentre (p.translated (-14.0f, -12.0f)), juce::Justification::centred, false);
    }

    ColunaNativaPainel& painel;
    int agarrado = -1;
    bool deLadoAgarrado = false;
    float anguloInicial = 0.0f, yInicial = 0.0f;
};

// --- A folha: todos os controlos, arrumados pela largura ---

class ColunaNativaPainel::Folha : public juce::Component
{
public:
    explicit Folha (ColunaNativaPainel& p) : painel (p), vista (p)
    {
        voltar.texto = juce::String::fromUTF8 ("‹ Voltar");
        voltar.onClick = [this] { if (painel.onClose != nullptr) painel.onClose(); };
        modoIr.texto = "IR";
        modoIr.onClick = [this] { muda ([] (Ajustes& a) { a.ligada = false; }); };
        modoNativa.texto = "Coluna nativa";
        modoNativa.onClick = [this] { muda ([this] (Ajustes& a) { a = liga (a, painel.canal); }); };
        escolherIr.texto = juce::String::fromUTF8 ("Escolher a IR…");
        escolherIr.onClick = [this] { if (painel.onEscolherIr != nullptr) painel.onEscolherIr(); };
        for (auto* b : { &voltar, &modoIr, &modoNativa, &escolherIr })
            addAndMakeVisible (*b);
        // O botão do aviso: resolve ali mesmo o que cala a coluna (queixa de 7/12/2026: «os ajustes
        // não fazem nada»: o modelo estava marcado com cabine).
        addChildComponent (resolve);
        resolve.onClick = [this]
        {
            auto& p = painel.proc;
            const int c = painel.canal;
            auto poe = [&p] (const char* id, float valor)
            {
                if (auto* par = p.params.getParameter (id))
                    par->setValueNotifyingHost (par->convertTo0to1 (valor));
            };
            if (resolveFaz == 1)
                poe ("cab", 1.0f);
            else if (resolveFaz == 2)
            {
                biblioteca::escolheCabine (p.getNamModelFile (c), biblioteca::Cabine::precisa);
                p.refreshNamCabinets();
            }
            else if (resolveFaz == 3)
                poe ("amp", (float) c);
            if (painel.onAvisoResolvido != nullptr)
                painel.onAvisoResolvido();
            resized();
            repaint();
        };
        for (int t = 0; t < numTipos; ++t)
        {
            tipos[(size_t) t].texto = juce::String::fromUTF8 (nomeTipo (t));
            tipos[(size_t) t].onClick = [this, t] { muda ([t] (Ajustes& a) { a.tipo = t; }); };
            addAndMakeVisible (tipos[(size_t) t]);
        }
        for (int t = 0; t < numAltifalantes; ++t)
        {
            alts[(size_t) t].texto = juce::String::fromUTF8 (nomeAltifalante (t));
            alts[(size_t) t].onClick = [this, t] { muda ([t] (Ajustes& a) { a.altifalante = t; }); };
            addAndMakeVisible (alts[(size_t) t]);
        }
        sala.nome = "Sala";
        sala.minimo = 0.0f;
        sala.maximo = 100.0f;
        sala.texto = [] (float v) { return juce::String (juce::roundToInt (v)) + " %"; };
        sala.onMuda = [this] (float v) { muda ([v] (Ajustes& a) { a.sala = v / 100.0f; }); };
        addAndMakeVisible (sala);
        breakup.nome = "Breakup";
        breakup.minimo = 0.0f;
        breakup.maximo = 10.0f;
        breakup.texto = [] (float v) { return juce::String (v, 1); };
        breakup.onMuda = [this] (float v) { muda ([v] (Ajustes& a) { a.breakup = v / 10.0f; }); };
        addAndMakeVisible (breakup);
        alinhar.texto = "Alinhar os micros";
        alinhar.onClick = [this] { muda ([] (Ajustes& a) { a.alinhar = ! a.alinhar; }); };
        addAndMakeVisible (alinhar);
        vista.onMuda = [this] { painel.aplica(); refresca(); };
        vista.onEscolhe = [this] { refresca(); };
        addAndMakeVisible (vista);

        for (int k = 0; k < numMicros; ++k)
        {
            auto& f = faixas[(size_t) k];
            f.ligar.texto = T ("＋ Micro {n}").replace ("{n}", juce::String (k + 1));
            f.ligar.onClick = [this, k] { vista.escolhido = k; muda ([k] (Ajustes& a) { a.micros[(size_t) k].ligado = true; }); };
            f.tirar.texto = "Tirar";
            f.tirar.fraca = true;
            f.tirar.onClick = [this, k] { if (vista.escolhido == k) vista.escolhido = 0; muda ([k] (Ajustes& a) { a.micros[(size_t) k].ligado = false; }); };
            f.fase.texto = juce::String::fromUTF8 ("Fase invertida");
            f.fase.onClick = [this, k] { muda ([k] (Ajustes& a) { a.micros[(size_t) k].fase = ! a.micros[(size_t) k].fase; }); };
            for (int t = 0; t < numTiposMicro; ++t)
            {
                f.tipos[(size_t) t].texto = juce::String::fromUTF8 (nomeMicro (t));
                f.tipos[(size_t) t].onClick = [this, k, t] { vista.escolhido = k; muda ([k, t] (Ajustes& a) { a.micros[(size_t) k].tipo = t; }); };
            }
            auto barra = [this, k] (Barra& b, const char* nome, float mn, float mx, float omissao, std::function<juce::String (float)> texto,
                                    std::function<void (Micro&, float)> poe)
            {
                b.nome = juce::String::fromUTF8 (nome);
                b.minimo = mn;
                b.maximo = mx;
                b.omissao = omissao;
                b.cor = corMicro (k);
                b.texto = std::move (texto);
                b.onMuda = [this, k, poe] (float v) { vista.escolhido = k; muda ([k, v, poe] (Ajustes& a) { poe (a.micros[(size_t) k], v); }); };
            };
            barra (f.posicao, "Posição", 0.0f, 100.0f, 30.0f,
                   [] (float v) { return v < 5.0f ? T ("centro") : v > 95.0f ? T ("borda") : juce::String (juce::roundToInt (v)) + " %"; },
                   [] (Micro& m, float v) { m.posicao = v / 100.0f; });
            barra (f.distancia, "Distância", 0.0f, 30.0f, 1.0f, [] (float v) { return juce::String (v, 1) + " cm"; },
                   [] (Micro& m, float v) { m.distancia = v; });
            barra (f.angulo, "Ângulo", 0.0f, 90.0f, 0.0f, [] (float v) { return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("°"); },
                   [] (Micro& m, float v) { m.angulo = v; });
            barra (f.nivel, "Nível", -30.0f, 6.0f, 0.0f, [] (float v) { return juce::String (v, 1) + " dB"; },
                   [] (Micro& m, float v) { m.nivel = v; });
            for (auto* c : f.componentes())
                addAndMakeVisible (*c);
        }
        refresca();
    }

    void refresca()
    {
        const auto& a = painel.aj;
        auto escolhe = [] (PilulaTexto& b, bool e) { if (b.escolhida != e) { b.escolhida = e; b.repaint(); } };
        escolhe (modoIr, ! a.ligada);
        escolhe (modoNativa, a.ligada);
        for (int t = 0; t < numTipos; ++t)
            escolhe (tipos[(size_t) t], a.tipo == t);
        for (int t = 0; t < numAltifalantes; ++t)
            escolhe (alts[(size_t) t], a.altifalante == t);
        escolhe (alinhar, a.alinhar);
        if (! sala.arrastando)
            sala.set (a.sala * 100.0f);
        if (! breakup.arrastando)
            breakup.set (a.breakup * 10.0f);
        for (int k = 0; k < numMicros; ++k)
        {
            auto& f = faixas[(size_t) k];
            const auto& m = a.micros[(size_t) k];
            for (int t = 0; t < numTiposMicro; ++t)
                escolhe (f.tipos[(size_t) t], m.tipo == t);
            escolhe (f.fase, m.fase);
            if (! f.posicao.arrastando)  f.posicao.set (m.posicao * 100.0f);
            if (! f.distancia.arrastando) f.distancia.set (m.distancia);
            if (! f.angulo.arrastando)   f.angulo.set (m.angulo);
            if (! f.nivel.arrastando)    f.nivel.set (m.nivel);
        }
        if (! a.micros[(size_t) vista.escolhido].ligado)
            vista.escolhido = 0;
        const bool mudouModo = nativaArrumada != a.ligada;
        const int ligados = a.microsLigados();
        if (mudouModo || ligadosArrumados != ligados)
            arruma();
        vista.repaint();
        repaint();
    }

    int arruma()
    {
        const auto& a = painel.aj;
        nativaArrumada = a.ligada;
        ligadosArrumados = a.microsLigados();
        const int largura = juce::jmax (300, getWidth());
        const int visivel = juce::jmax (400, alturaVisivel);
        const bool estreito = largura < 760;
        int y = margem;

        // O cabeçalho: ‹ Voltar, o título e IR | Coluna nativa.
        voltar.setBounds (margem, y, voltar.larguraPara(), altPilula);
        const int wn = modoNativa.larguraPara(), wi = modoIr.larguraPara();
        if (estreito)
        {
            titulo = { voltar.getRight() + 12, y, largura - voltar.getRight() - 12 - margem, altPilula };
            y += altPilula + vao;
            modoIr.setBounds (margem, y, wi, altPilula);
            modoNativa.setBounds (modoIr.getRight() + vao, y, wn, altPilula);
        }
        else
        {
            modoNativa.setBounds (largura - margem - wn, y, wn, altPilula);
            modoIr.setBounds (modoNativa.getX() - vao - wi, y, wi, altPilula);
            titulo = { voltar.getRight() + 16, y, modoIr.getX() - voltar.getRight() - 32, altPilula };
        }
        y += altPilula + 14;

        const bool nativa = a.ligada;
        escolherIr.setVisible (! nativa);
        for (auto* c : controlosDaNativa())
            c->setVisible (nativa);
        if (! nativa)
        {
            avisoIr = { margem, y, largura - 2 * margem, 48 };
            y += 48;
            escolherIr.setBounds (margem, y, escolherIr.larguraPara(), altPilula);
            y += altPilula + margem;
            ajudaArea = { margem, y, largura - 2 * margem, alturaDaAjuda (largura - 2 * margem) };
            return y + ajudaArea.getHeight() + margem;
        }

        // O aviso, se a coluna deste canal não está a soar (v0.56; queixa de 7/12/2026: «estes
        // controlos não fazem nada»).
        avisoArrumado = avisoQueCala (&resolveFaz);
        avisoNativa = {};
        resolve.setVisible (false);
        if (avisoArrumado.isNotEmpty())
        {
            avisoNativa = { margem, y, largura - 2 * margem, 40 };
            if (resolveFaz != 0)
            {
                resolve.texto = resolveFaz == 1 ? T ("Ligar a cabine")
                              : resolveFaz == 2 ? T ("Usar a coluna com este modelo")
                                                : T ("Tocar o {canal}").replace ("{canal}", juce::String (nomeCanal[painel.canal]));
                const int w = juce::jmin (resolve.larguraPara(), avisoNativa.getWidth() / 2);
                resolve.setBounds (avisoNativa.getRight() - w - 6, avisoNativa.getY() + (40 - altPilula) / 2, w, altPilula);
                resolve.setVisible (true);
            }
            y += 40 + 10;
        }

        // Pílulas em fila, a passar à linha seguinte se não couberem.
        auto emFila = [&] (std::vector<juce::Component*> lista, int& yy, juce::Rectangle<int>& etiqueta)
        {
            etiqueta = { margem, yy, largura - 2 * margem, 18 };
            yy += 20;
            int x = margem;
            for (auto* c : lista)
            {
                int w = 0;
                if (auto* pl = dynamic_cast<PilulaTexto*> (c))
                    w = pl->larguraPara();
                else
                    w = juce::jmin (260, largura - 2 * margem);
                const int h = dynamic_cast<Barra*> (c) != nullptr ? altBarra : altPilula;
                if (x > margem && x + w > largura - margem)
                {
                    x = margem;
                    yy += altBarra + vao;
                }
                c->setBounds (x, yy + (altBarra - h) / 2, juce::jmin (w, largura - 2 * margem), h);
                x += w + vao;
            }
            yy += altBarra + 10;
        };
        std::vector<juce::Component*> lt;
        for (auto& t : tipos)
            lt.push_back (&t);
        emFila (lt, y, etiquetaTipos);
        std::vector<juce::Component*> la;
        for (auto& t : alts)
            la.push_back (&t);
        la.push_back (&sala);
        la.push_back (&breakup);
        la.push_back (&alinhar);
        emFila (la, y, etiquetaAlts);

        // O altifalante e as faixas dos micros: lado a lado no computador, uns por baixo dos outros
        // no estreito.
        etiquetaMicros = { margem, y, largura - 2 * margem, 18 };
        y += 20;
        const int ajudaH = alturaDaAjuda (largura - 2 * margem);
        if (! estreito)
        {
            const int vh = juce::jlimit (260, 520, visivel - y - margem - ajudaH - 12);
            const int vw = juce::jmin ((int) (vh * 1.55f), (int) (largura * 0.48f));
            vista.setBounds (margem, y, vw, juce::jmin (vh, (int) (vw / 1.3f)));
            const int x0 = vista.getRight() + 16, cw = (largura - margem - x0 - 2 * 12) / 3;
            int fundo = vista.getBottom();
            for (int k = 0; k < numMicros; ++k)
                fundo = juce::jmax (fundo, arrumaFaixa (k, { x0 + k * (cw + 12), y, cw, 400 }));
            y = fundo + 12;
        }
        else
        {
            const int vw = largura - 2 * margem;
            vista.setBounds (margem, y, vw, (int) (vw / 1.45f));
            y = vista.getBottom() + 12;
            for (int k = 0; k < numMicros; ++k)
                y = arrumaFaixa (k, { margem, y, vw, 400 }) + 12;
        }
        ajudaArea = { margem, y, largura - 2 * margem, ajudaH };
        return y + ajudaH + margem;
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (colours::bg);
        const auto& a = painel.aj;
        g.setColour (colours::fg);
        drawFitted (g, upper (T ("COLUNA · {canal}").replace ("{canal}", nomeCanal[painel.canal])), titulo.toFloat(), 30.0f,
                    juce::Justification::centredLeft);
        auto etiqueta = [&g] (juce::Rectangle<int> r, const juce::String& t)
        {
            g.setColour (colours::mut);
            g.setFont (letra (12.0f, 800));
            g.drawText (upper (t), r, juce::Justification::centredLeft, true);
        };
        if (! a.ligada)
        {
            const auto ir = painel.proc.getImpulseResponseFile (painel.canal);
            g.setColour (colours::tx);
            g.setFont (letra (15.0f, 700));
            g.drawFittedText (T ("A coluna do canal é a IR: {ir}").replace ("{ir}", ir == juce::File() ? T ("nenhuma") : ir.getFileNameWithoutExtension()),
                              avisoIr, juce::Justification::centredLeft, 2, 0.8f);
        }
        else
        {
            if (! avisoNativa.isEmpty())
            {
                const auto r = avisoNativa.toFloat();
                g.setColour (colours::warn.withAlpha (0.14f));
                g.fillRoundedRectangle (r, 8.0f);
                g.setColour (colours::warn);
                g.setFont (letra (14.0f, 700));
                g.drawFittedText (avisoArrumado, avisoNativa.reduced (12, 2).withTrimmedRight (resolve.isVisible() ? resolve.getWidth() + 8 : 0),
                                  juce::Justification::centredLeft, 2, 0.8f);
            }
            etiqueta (etiquetaTipos, T ("Coluna"));
            etiqueta (etiquetaAlts, T ("Altifalante"));
            {
                // Estreito, a explicação longa não cabe: fica só o começo.
                const auto longa = T ("Micros: arrasta-os no altifalante (de frente: centro → borda; de lado: distância e ângulo)");
                const bool cabe = juce::GlyphArrangement::getStringWidth (letra (12.0f, 800), upper (longa)) <= (float) etiquetaMicros.getWidth();
                etiqueta (etiquetaMicros, cabe ? longa : T ("Micros: arrasta-os no altifalante"));
            }
            for (int k = 0; k < numMicros; ++k)
            {
                const auto& f = faixas[(size_t) k];
                const auto r = f.cabeca.toFloat();
                const bool lig = a.micros[(size_t) k].ligado;
                g.setColour (lig ? corMicro (k) : colours::borda2);
                g.fillEllipse (r.withWidth (r.getHeight()).reduced (5.0f));
                g.setColour (lig ? colours::tx2 : colours::mut);
                g.setFont (letra (14.0f, 800));
                g.drawText (upper (T ("Micro {n}").replace ("{n}", juce::String (k + 1))), r.withTrimmedLeft (r.getHeight() + 4.0f),
                            juce::Justification::centredLeft, true);
                if (lig && k == vista.escolhido)
                {
                    g.setColour (corMicro (k).withAlpha (0.12f));
                    g.fillRoundedRectangle (f.area.toFloat().expanded (6.0f, 4.0f), 8.0f);
                }
            }
        }
        g.setColour (colours::mut);
        g.setFont (letra (13.0f, 600));
        g.drawFittedText (ajuda::painel ("COLUNA NATIVA"), ajudaArea, juce::Justification::topLeft, 8, 1.0f);
    }

    juce::StringArray cortados() const
    {
        juce::StringArray l;
        for (const auto* c : getChildren())
            if (auto* p = dynamic_cast<const PilulaTexto*> (c); p != nullptr && p->isVisible() && p->larguraPara() > p->getWidth() + 1)
                l.add (p->mostrado());
        if (titulo.getWidth() < 60)
            l.add ("titulo");
        return l;
    }

    int alturaVisivel = 800;
    Vista vista;

private:
    struct Faixa
    {
        PilulaTexto ligar, tirar, fase;
        std::array<PilulaTexto, numTiposMicro> tipos;
        Barra posicao, distancia, angulo, nivel;
        juce::Rectangle<int> cabeca, area;
        std::vector<juce::Component*> componentes()
        {
            return { &ligar, &tirar, &fase, &tipos[0], &tipos[1], &tipos[2], &posicao, &distancia, &angulo, &nivel };
        }
    };

    std::vector<juce::Component*> controlosDaNativa()
    {
        std::vector<juce::Component*> l { &sala, &breakup, &alinhar, &vista };
        for (auto& t : tipos)
            l.push_back (&t);
        for (auto& t : alts)
            l.push_back (&t);
        for (auto& f : faixas)
            for (auto* c : f.componentes())
                l.push_back (c);
        return l;
    }

    int arrumaFaixa (int k, juce::Rectangle<int> r)
    {
        auto& f = faixas[(size_t) k];
        const bool lig = painel.aj.micros[(size_t) k].ligado;
        int y = r.getY();
        f.cabeca = { r.getX(), y, r.getWidth(), 30 };
        const int wl = juce::jmin (r.getWidth() - 100, f.ligar.larguraPara());
        f.ligar.setBounds (r.getRight() - wl, y, wl, 30);
        f.tirar.setBounds (r.getRight() - f.tirar.larguraPara(), y, f.tirar.larguraPara(), 30);
        f.ligar.setVisible (! lig);
        f.tirar.setVisible (lig && k > 0);
        y += 30 + vao;
        for (auto* c : std::initializer_list<juce::Component*> { &f.fase, &f.tipos[0], &f.tipos[1], &f.tipos[2], &f.posicao, &f.distancia, &f.angulo, &f.nivel })
            c->setVisible (lig);
        // A fase de um micro sozinho não se ouve (v0.56): só aparece com dois ou mais.
        const bool comFase = painel.aj.microsLigados() > 1;
        f.fase.setVisible (lig && comFase);
        if (! lig)
        {
            f.area = { r.getX(), r.getY(), r.getWidth(), y - r.getY() };
            return y;
        }
        const int tw = (r.getWidth() - 2 * 6) / 3;
        for (int t = 0; t < numTiposMicro; ++t)
        {
            // O nome inteiro se couber; senão o curto («Din.»).
            auto& b = f.tipos[(size_t) t];
            b.texto = juce::String::fromUTF8 (nomeMicro (t));
            if (b.larguraPara() > tw)
                b.texto = juce::String::fromUTF8 (nomeMicroCurto (t));
            b.setBounds (r.getX() + t * (tw + 6), y, tw, altPilula);
        }
        y += altPilula + vao;
        for (auto* b : { &f.posicao, &f.distancia, &f.angulo, &f.nivel })
        {
            b->setBounds (r.getX(), y, r.getWidth(), altBarra);
            y += altBarra + 2;
        }
        if (comFase)
        {
            y += 4;
            f.fase.setBounds (r.getX(), y, juce::jmin (r.getWidth(), f.fase.larguraPara()), altPilula);
            y += altPilula;
        }
        f.area = { r.getX(), r.getY(), r.getWidth(), y - r.getY() };
        return y;
    }

public:
    // Porque é que a coluna deste canal não soa agora (vazio: soa). As mesmas regras do
    // BactoneProcessor::cabineQuer, e o canal que toca, se for outro.
    juce::String avisoQueCala (int* faz = nullptr) const
    {
        int nada = 0;
        int& f = faz != nullptr ? *faz : nada;
        f = 0;
        auto& p = painel.proc;
        const int c = painel.canal;
        const juce::String nome (nomeCanal[c]);
        if (p.params.getRawParameterValue ("cab")->load() <= 0.5f && (f = 1) != 0)
            return T ("A cabine está desligada: a coluna não soa.");
        if (! p.isNativeAmp (c))
        {
            if (p.getNamModelFile (c) == juce::File())
                return T ("O {canal} não tem modelo: a coluna não soa.").replace ("{canal}", nome);
            if (p.cabinetSkipped (c) && (f = 2) != 0)
                return T ("O modelo do {canal} está marcado com cabine: a coluna não soa.").replace ("{canal}", nome);
        }
        const int toca = juce::jlimit (0, 2, (int) p.params.getRawParameterValue ("amp")->load());
        if (toca != c && (f = 3) != 0)
            return T ("Está a tocar o {outro}: o que mudares aqui é a coluna do {canal}.").replace ("{outro}", nomeCanal[toca]).replace ("{canal}", nome);
        return {};
    }
    juce::String avisoArrumado;

private:
    int alturaDaAjuda (int largura) const
    {
        juce::AttributedString s;
        s.append (ajuda::painel ("COLUNA NATIVA"), letra (13.0f, 600));
        juce::TextLayout t;
        t.createLayout (s, (float) juce::jmax (100, largura));
        return (int) std::ceil (t.getHeight()) + 8;
    }

    template <typename F>
    void muda (F f)
    {
        f (painel.aj);
        painel.aplica();
        refresca();
    }

    ColunaNativaPainel& painel;
    PilulaTexto voltar, modoIr, modoNativa, escolherIr, alinhar, resolve;
    int resolveFaz = 0;   // 1 liga a cabine, 2 marca o modelo sem cabine, 3 toca este canal
    std::array<PilulaTexto, numTipos> tipos;
    std::array<PilulaTexto, numAltifalantes> alts;
    Barra sala, breakup;
    std::array<Faixa, numMicros> faixas;
    juce::Rectangle<int> avisoNativa;
    juce::Rectangle<int> titulo, avisoIr, etiquetaTipos, etiquetaAlts, etiquetaMicros, ajudaArea;
    bool nativaArrumada = false;
    int ligadosArrumados = -1;
};

// --- O painel ---

ColunaNativaPainel::ColunaNativaPainel (BactoneProcessor& p, int c) : proc (p), canal (juce::jlimit (0, 2, c))
{
    aj = proc.getColunaNativa (canal);
    folha = std::make_unique<Folha> (*this);
    rolo.setViewedComponent (folha.get(), false);
    rolo.setScrollBarsShown (true, false);
    rolo.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);
    addAndMakeVisible (rolo);
    startTimerHz (10);
}

ColunaNativaPainel::~ColunaNativaPainel() = default;

void ColunaNativaPainel::aplica()
{
    proc.setColunaNativa (canal, aj);
}

void ColunaNativaPainel::mudaAjustes (const Ajustes& a)
{
    aj = a;
    aplica();
    folha->refresca();
}

void ColunaNativaPainel::timerCallback()
{
    // Um preset (ou outra janela) mudou a coluna: acompanha-a, menos a meio de um gesto.
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        return;
    const auto agora = proc.getColunaNativa (canal);
    if (agora != aj)
    {
        aj = agora;
        folha->refresca();
    }
    else if (! aj.ligada)
        folha->repaint();   // o nome da IR
    // O aviso de que a coluna não soa (v0.56): aparece e desaparece com o canal, a cabine e o modelo.
    if (aj.ligada && folha->avisoQueCala() != folha->avisoArrumado)
        resized();
}

void ColunaNativaPainel::paint (juce::Graphics& g)
{
    g.fillAll (colours::bg);
}

void ColunaNativaPainel::resized()
{
    rolo.setBounds (getLocalBounds());
    folha->alturaVisivel = getHeight();
    const int largura = getWidth();
    folha->setSize (largura, 10);
    int h = folha->arruma();
    if (h > getHeight())
    {
        // Com a barra de rolar à direita, a folha fica mais estreita.
        folha->setSize (largura - rolo.getScrollBarThickness(), h);
        h = folha->arruma();
    }
    folha->setSize (folha->getWidth(), juce::jmax (h, getHeight()));
}

juce::Component* ColunaNativaPainel::getVista() const { return &folha->vista; }

juce::Point<float> ColunaNativaPainel::pontoDoMicro (int micro) const
{
    return getLocalPoint (&folha->vista, folha->vista.pontoFrente (juce::jlimit (0, numMicros - 1, micro)));
}

int ColunaNativaPainel::alturaDoConteudo() const { return folha->getHeight(); }

juce::StringArray ColunaNativaPainel::cortados() const { return folha->cortados(); }
}
