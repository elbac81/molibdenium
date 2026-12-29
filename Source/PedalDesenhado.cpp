// O pedal aberto, desenhado (v0.49; ver PedalDesenhado.h).
#include "PedalDesenhado.h"
#include <map>
#include "Palco.h"
#include "Ajuda.h"
#include "BinaryData_pedais.h"

namespace stage
{
namespace
{
    // Os parâmetros dos botões de cada pedal desenhado, pela ordem da tabela (PedaisDesenho.h).
    const std::map<juce::String, juce::StringArray>& botoesDe()
    {
        static const std::map<juce::String, juce::StringArray> m {
            { "COMPRESSOR", { "comp_sustain", "comp_level", "comp_mix", "comp_attack", "comp_release" } },
            { "OCTAVER",    { "oct_level", "oct_up_mix", "oct_dry" } },
            { "OVERDRIVE",  { "od_drive", "od_tone", "od_level", "od_voice", "od_diode" } },
            { "BOOST",      { "boost_level", "boost_treble" } },
            { "EQ",         {} },
            { "CHORUS",     { "chorus_rate", "chorus_depth", "chorus_mix" } },
            { "TREMOLO",    { "trem_rate", "trem_depth" } },
            { "DELAY",      { "delay_mix", "delay_fb", "delay_time", "delay_age", "delay_lowcut", "delay_highcut", "delay_pingpong", "delay_diffusion", "delay_duck" } },
            { "REVERB",     { "reverb_size", "reverb_mix", "reverb_predelay" } } };
        return m;
    }

    const desenho::Pedal* pedalDe (const juce::String& id)
    {
        for (const auto& p : desenho::pedais)
            if (id == p.chave)
                return &p;
        return nullptr;
    }

    juce::Image imagem (const char* dados, int tamanho)
    {
        return juce::ImageCache::getFromMemory (dados, tamanho);
    }

    // As marcas do VU (dB de redução, com sinal trocado), cada uma a 10 graus da seguinte.
    constexpr float marcasVu[] { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f };

    // As formas do tremolo (no desenho de 24 x 18).
    juce::Path formaTrem (int i)
    {
        juce::Path p;
        if (i == 0)
        {
            p.startNewSubPath (2, 9);
            p.quadraticTo (7, 0, 12, 9);
            p.quadraticTo (17, 18, 22, 9);
        }
        else if (i == 1)
        {
            p.startNewSubPath (2, 14);
            p.lineTo (7, 4); p.lineTo (12, 14); p.lineTo (17, 4); p.lineTo (22, 14);
        }
        else
        {
            p.startNewSubPath (2, 14);
            p.lineTo (2, 4); p.lineTo (8, 4); p.lineTo (8, 14); p.lineTo (14, 14); p.lineTo (14, 4); p.lineTo (20, 4); p.lineTo (20, 14);
        }
        return p;
    }

    // O valor por baixo de um botão, curto como na maqueta: «25 %», «380 ms», «5.2 kHz», «-3.0 dB»;
    // as listas e os sim/não com o texto da opção.
    juce::String textoDoValor (juce::RangedAudioParameter& p)
    {
        if (dynamic_cast<juce::AudioParameterChoice*> (&p) != nullptr || dynamic_cast<juce::AudioParameterBool*> (&p) != nullptr)
            return lingua::tenta (p.getCurrentValueAsText());
        const float v = p.convertFrom0to1 (p.getValue());
        const auto un = p.getLabel();
        if (un == "Hz")
            return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        if (un == "%" || un == "ms")
            return juce::String (juce::roundToInt (v)) + " " + un;
        return un.isEmpty() ? juce::String (v, 1) : juce::String (v, 1) + " " + un;
    }

    // Os seletores rotativos (v0.56; o Panic Attack: a voz e os díodos): os nomes de cada posição e o
    // ângulo (graus, 0 em cima, a contar no sentido dos ponteiros).
    // v0.93: um seletor «dinâmico» (titulo nulo) tem uma marca por posição e não tem nomes à volta (os 16
    // modos e os 8 díodos não cabem): o nome da posição escolhida vai por baixo, e tocar-lhe abre um menu.
    struct Seletor { const char* titulo; std::vector<const char*> nomes; std::vector<float> angulos; bool dinamico = false; };
    const Seletor* seletorDe (const juce::String& pid)
    {
        static const Seletor voz { "VOICE", { "SMOOTH", "MID", "TRANSP.", "CLASSIC", "CUT", "TIGHT" }, { -125.0f, -75.0f, -25.0f, 25.0f, 75.0f, 125.0f } };
        static const Seletor diodos { "DIODES", { "SILICON", "GERMANIUM", "LED", "ASYM." }, { -110.0f, -38.0f, 38.0f, 110.0f } };
        return pid == "od_voice" ? &voz : pid == "od_diode" ? &diodos : nullptr;
    }
    // Com o parâmetro com outras posições (v0.91: 16 modos e 8 díodos) o seletor é dinâmico: as marcas
    // de -135 a +135 graus, uma por posição.
    const Seletor* seletorDinamico (int n)
    {
        static std::map<int, Seletor> feitos;
        auto& sel = feitos[n];
        if (sel.angulos.empty() && n >= 2)
        {
            sel.titulo = nullptr;
            sel.dinamico = true;
            for (int k = 0; k < n; ++k)
            {
                sel.nomes.push_back ("");
                sel.angulos.push_back (-135.0f + 270.0f * (float) k / (float) (n - 1));
            }
        }
        return &sel;
    }
    const Seletor* seletorPara (const juce::String& pid, const juce::RangedAudioParameter* p)
    {
        const auto* sel = seletorDe (pid);
        if (sel != nullptr)
            if (const auto* c = dynamic_cast<const juce::AudioParameterChoice*> (p))
                if (c->choices.size() != (int) sel->nomes.size())
                    return c->choices.size() >= 2 ? seletorDinamico (c->choices.size()) : nullptr;
        return sel;
    }
    constexpr float letraSeletor = 7.5f;

    // O sítio do nome de uma posição (px da arte): à volta do disco, encostado ao ponto do ângulo
    // (à esquerda do disco alinhado à direita, à direita alinhado à esquerda, em cima ao centro).
    juce::Rectangle<float> rotuloDoSeletor (const desenho::Caixa& disco, float angulo, const char* nome)
    {
        const float a = juce::degreesToRadians (angulo);
        const juce::Point<float> c (disco.x + disco.w * 0.5f, disco.y + disco.h * 0.5f);
        const float raio = disco.w * 0.5f + 7.0f;
        const juce::Point<float> p (c.x + std::sin (a) * raio, c.y - std::cos (a) * raio);
        const float w = juce::GlyphArrangement::getStringWidth (letra (letraSeletor, 700).withExtraKerningFactor (0.04f), nome) + 2.0f;
        const float h = 10.0f, sx = std::sin (a);
        const float x = sx < -0.3f ? p.x - w : sx > 0.3f ? p.x : p.x - w * 0.5f;
        const float y = std::cos (a) > 0.5f ? p.y - h : p.y - h * 0.5f;
        return { x, y, w, h };
    }

    // O seletor: um botão de bico (baquelite escura, o bico creme) com uma marca em cada posição.
    void desenhaSeletor (juce::Graphics& g, juce::Rectangle<float> d, float angulo, const Seletor& sel, float s)
    {
        const auto c = d.getCentre();
        const float r = d.getWidth() * 0.5f;
        // As marcas das posições.
        for (const float a0 : sel.angulos)
        {
            const float a = juce::degreesToRadians (a0);
            g.setColour (juce::Colour (0xffffd9b8).withAlpha (0.55f));
            g.drawLine (c.x + std::sin (a) * (r + 1.5f * s), c.y - std::cos (a) * (r + 1.5f * s),
                        c.x + std::sin (a) * (r + 4.5f * s), c.y - std::cos (a) * (r + 4.5f * s), 1.2f * s);
        }
        // A sombra e a base.
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (d.translated (0.0f, 2.5f * s).expanded (1.0f * s));
        const auto base = d.reduced (r * 0.12f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a3f38), base.getX(), base.getY(), juce::Colour (0xff0f0b09), base.getRight(), base.getBottom(), false));
        g.fillEllipse (base);
        // O bico: uma lágrima comprida a apontar para a posição.
        const float a = juce::degreesToRadians (angulo);
        juce::Path bico;
        bico.addRoundedRectangle (-r * 0.28f, -r * 0.98f, r * 0.56f, r * 1.55f, r * 0.26f);
        bico.addEllipse (-r * 0.46f, -r * 0.46f, r * 0.92f, r * 0.92f);
        const auto t = juce::AffineTransform::rotation (a).translated (c.x, c.y);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillPath (bico, t.translated (0.8f * s, 2.0f * s));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6ead8), c.x - r * 0.5f, c.y - r * 0.6f, juce::Colour (0xffb59a7a), c.x + r * 0.6f, c.y + r * 0.6f, false));
        g.fillPath (bico, t);
        // O risco do bico (para onde aponta).
        g.setColour (juce::Colour (0xff2a1c12));
        g.drawLine (c.x + std::sin (a) * r * 0.15f, c.y - std::cos (a) * r * 0.15f, c.x + std::sin (a) * r * 0.86f, c.y - std::cos (a) * r * 0.86f, 1.6f * s);
    }

    // O EQ: o meio dos faders e quanto anda o cursor até aos ±15 dB.
    constexpr float eqMeio = 135.0f, eqCurso = 75.0f, eqMax = 15.0f;
}

PedalDesenhado::PedalDesenhado (BactoneProcessor& p, std::function<void (const juce::String&, juce::Component*)> menu)
    : proc (p), midiMenu (std::move (menu))
{
    botoes = imagem (pedais::botao_3d_png, pedais::botao_3d_pngSize);
    pe = imagem (pedais::footswitch_png, pedais::footswitch_pngSize);
}

bool PedalDesenhado::temDesenho (const juce::String& id)
{
    return pedalDe (id) != nullptr;
}

juce::StringArray PedalDesenhado::paramsNaCara (const juce::String& id)
{
    auto it = botoesDe().find (id);
    juce::StringArray l;
    if (it != botoesDe().end())
        l = it->second;
    // (v1.18) O «200 Hz Nudge» faltava aqui: na 1.16 e na 1.17 o botão existia e não aparecia na gaveta.
    if (id == "OCTAVER")   l.addArray ({ "oct_ataque", "oct_detune", "oct_nudge", "oct_mode" });   // (13/12/2026: o Dry Cut saiu)
    if (id == "COMPRESSOR") l.addArray ({ "comp_filtro", "comp_ratio", "comp_tom" });   // (v1.08: sem «Todos os ajustes ›» não se chegava a ele)
    if (id == "TREMOLO")   l.addArray ({ "trem_simetria", "trem_dinamica", "trem_wave", "trem_sync", "trem_modo" });
    // (v1.08, pedido do utilizador: «põe à vista») Existiam desde as v0.95 a v0.97 e só o «Todos os ajustes ›», que saiu, os mostrava.
    if (id == "DELAY")     l.addArray ({ "delay_mod", "delay_modrate", "delay_cabeca2_nivel", "delay_sync", "delay_tipo", "delay_cabeca2", "delay_hold" });   // (v1.22: o delay de luxo)
    if (id == "BOOST")     l.addArray ({ "boost_tight", "boost_cor", "boost_voz" });   // (v1.22: o booster de luxo)   // (v1.12: a Sincronia primeiro, nas pílulas; o Tipo no 2.º seletor)
    if (id == "CHORUS")    l.addArray ({ "chorus_cor", "chorus_lowcut", "chorus_modo", "chorus_sync" });   // (v1.10 e v1.11)
    if (id == "REVERB")    l.addArray ({ "reverb_tom", "reverb_duck", "reverb_width", "reverb_tensao", "reverb_oitava", "reverb_hold", "reverb_mode2", "reverb_bal", "reverb_mod", "reverb_graves" });
    if (id == "BOOST")     l.insert (1, "boost_graves");
    // (v0.88) O Corte de agudos e o Brilho: sem «Todos os ajustes ›», só na gaveta se chega a eles.
    if (id == "OVERDRIVE") l.addArray ({ "od_hicut", "od_bright" });
    if (id == "EQ")
        for (int b = 0; b < 7; ++b)
            l.add (BactoneProcessor::eqBandaId (2, b));
    return l;
}

void PedalDesenhado::mostra (const juce::String& novo, std::vector<std::pair<juce::String, juce::String>> itens)
{
    id = novo;
    pedal = pedalDe (id);
    cara = {};
    vivos.clear();
    if (pedal != nullptr)
    {
        const auto nome = "pedal_" + id.toLowerCase() + "_jpg";
        int tamanho = 0;
        if (const char* dados = pedais::getNamedResource (nome.toRawUTF8(), tamanho))
            cara = imagem (dados, tamanho);
        const auto& pids = botoesDe().at (id);
        for (int i = 0; i < pedal->nBotoes && i < pids.size(); ++i)
        {
            const auto& b = pedal->botoes[i];
            vivos.push_back ({ pids[i], {}, b.disco, b.valor, b.letra, b.cor });
        }
    }
    else
    {
        // Os outros pedais: os botões numa grelha (até 3 por linha; 4 com mais de 9), entre o nome
        // em cima e o footswitch em baixo; o nome por cima de cada botão e o valor por baixo.
        const int n = (int) itens.size();
        const int colunas = n <= 3 ? juce::jmax (1, n) : n == 4 ? 2 : n <= 9 ? 3 : 4;
        const int linhas = (n + colunas - 1) / juce::jmax (1, colunas);
        const float y0 = 74.0f, y1 = 306.0f, x0 = 14.0f, x1 = largura - 14.0f;
        const float hCelula = linhas > 0 ? juce::jmin (92.0f, (y1 - y0) / (float) linhas) : 0.0f;
        const float wCelula = (x1 - x0) / (float) colunas;
        const float d = juce::jmin (60.0f, hCelula - 36.0f, wCelula - 22.0f);
        const float yTopo = y0 + ((y1 - y0) - hCelula * (float) linhas) * 0.5f;
        for (int i = 0; i < n; ++i)
        {
            const int l = i / colunas, c = i % colunas;
            const int naLinha = juce::jmin (colunas, n - l * colunas);
            const float xc = x0 + ((x1 - x0) - wCelula * (float) naLinha) * 0.5f + wCelula * ((float) c + 0.5f);
            const float yc = yTopo + hCelula * (float) l;
            vivos.push_back ({ itens[(size_t) i].first, itens[(size_t) i].second,
                               { xc - d * 0.5f, yc + 16.0f, d, d }, { xc - wCelula * 0.5f, yc + 18.0f + d, wCelula, 12.0f }, 10.0f, 0xffd2d6dc });
        }
    }
    carregado = {};
    mostrado = {};
    repaint();
}

desenho::Caixa PedalDesenhado::areaDeToque (const desenho::Caixa& c) const
{
    const float minimo = 44.0f / juce::jmax (0.1f, escala());
    const float folga = juce::jmax (6.0f, (minimo - c.w) * 0.5f);
    return { c.x - folga, c.y - folga, c.w + 2.0f * folga, c.h + 2.0f * folga };
}

juce::RangedAudioParameter* PedalDesenhado::param (const juce::String& pid) const
{
    return dynamic_cast<juce::RangedAudioParameter*> (proc.params.getParameter (pid));
}

juce::String PedalDesenhado::paramDoBotao (int i) const
{
    return i >= 0 && i < (int) vivos.size() ? vivos[(size_t) i].pid : juce::String();
}

juce::String PedalDesenhado::getBotaoParam (int i) const { return paramDoBotao (i); }

juce::String PedalDesenhado::paramDoPe (int i) const
{
    const auto on = juce::String (BactoneProcessor::pedalOnParam (id) != nullptr ? BactoneProcessor::pedalOnParam (id) : "");
    if (id == "OCTAVER")
        return i == 0 ? "oct_on" : i == 1 ? juce::String() : "oct_up_on";
    if (id == "DELAY" && i == 1)
        return {};
    if (id == "REVERB" && i == 1)
        return "reverb_hold";
    return on;
}

juce::String PedalDesenhado::paramDaLuz (int i) const
{
    return paramDoPe (i);
}

bool PedalDesenhado::luzAcesa (int i) const
{
    const auto pid = paramDaLuz (i);
    if (pid.isEmpty())
    {
        // O Tap do delay: pisca ao tempo das repetições, com o delay ligado.
        auto* on = param ("delay_on");
        const double ms = juce::jmax (40.0, (double) proc.getDelayMs());
        return on != nullptr && on->getValue() > 0.5f && std::fmod (juce::Time::getMillisecondCounterHiRes(), ms) < juce::jmin (110.0, ms * 0.4);
    }
    auto* p = param (pid);
    return p != nullptr && p->getValue() > 0.5f;
}

int PedalDesenhado::estadoDoChip (int i) const
{
    auto valor = [this] (const char* pid) { auto* p = param (pid); return p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : -1; };
    if (id == "OCTAVER")   return valor ("oct_mode") == i ? 1 : 0;
    if (id == "TREMOLO")   return valor ("trem_sync") == i ? 1 : 0;
    return 0;
}

void PedalDesenhado::poe (const juce::String& pid, float v)
{
    if (auto* p = param (pid))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
        p->endChangeGesture();
    }
}

void juntaOpcoes (juce::PopupMenu& m, const juce::AudioParameterChoice& c, const std::function<juce::String (const juce::String&)>& nome)
{
    using OD = fx::Overdrive;
    auto item = [&] (int k) { m.addItem (k + 1, nome (c.choices[k]), true, k == c.getIndex()); };
    if (c.getParameterID().startsWith ("od_voice") && c.choices.size() >= OD::numVoices)
    {
        m.addSectionHeader (lingua::T ("Overdrive"));
        for (int v = 0; v < OD::numVoices; ++v)
            if (! OD::modoDistorcao (v))
                item (v);
        m.addSectionHeader (lingua::T ("Distorção"));
        for (int v = 0; v < OD::numVoices; ++v)
            if (OD::modoDistorcao (v))
                item (v);
        return;
    }
    for (int k = 0; k < c.choices.size(); ++k)
        item (k);
}

void PedalDesenhado::abreMenuSeletor (int botao)
{
    const auto pid = paramDoBotao (botao);
    auto* c = dynamic_cast<juce::AudioParameterChoice*> (param (pid));
    if (c == nullptr)
        return;
    juce::PopupMenu m;
    juntaOpcoes (m, *c, [] (const juce::String& n) { return lingua::tenta (n); });
    juce::Component::SafePointer<PedalDesenhado> eu (this);
    const auto area = getBotaoArea (botao).toNearestInt();
    m.setLookAndFeel (aspetoDosMenus (*this));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area)), [eu, pid] (int r)
    {
        if (eu != nullptr && r > 0)
            if (auto* p = eu->param (pid))
                eu->poe (pid, p->convertTo0to1 ((float) (r - 1)));
    });
}

void PedalDesenhado::escolheChip (int i)
{
    // Os nomes à volta de um seletor rotativo (v0.56): i = botão × 16 + posição.
    if (i >= 16)
    {
        const auto pid = paramDoBotao (i / 16);
        if (auto* p = param (pid))
            poe (pid, p->convertTo0to1 ((float) (i % 16)));
        return;
    }
    const char* pid = id == "OCTAVER" ? "oct_mode" : "trem_sync";
    if (auto* p = param (pid))
        poe (pid, p->convertTo0to1 ((float) i));
}

juce::Rectangle<float> PedalDesenhado::paraEcra (const desenho::Caixa& c) const
{
    const float s = escala();
    return { c.x * s, c.y * s, c.w * s, c.h * s };
}

juce::Rectangle<float> PedalDesenhado::getBotaoArea (int i) const
{
    return i >= 0 && i < (int) vivos.size() ? paraEcra (vivos[(size_t) i].disco) : juce::Rectangle<float>();
}

juce::Rectangle<float> PedalDesenhado::getPeArea (int i) const
{
    if (pedal == nullptr)
        return i == 0 ? paraEcra (desenho::pes_compressor[0]) : juce::Rectangle<float>();
    return i >= 0 && i < pedal->nPes ? paraEcra (pedal->pes[i]) : juce::Rectangle<float>();
}

juce::Rectangle<float> PedalDesenhado::getFaderArea (int i) const
{
    if (id != "EQ" || i < 0 || i >= 7)
        return {};
    const auto& c = desenho::eqCalhas[(size_t) i];
    return paraEcra ({ c.x + c.w * 0.5f - 13.0f, c.y - 6.0f, 26.0f, c.h + 12.0f });
}

float PedalDesenhado::anguloVu() const
{
    const float gr = -std::abs (proc.getCompressorReductionDb());
    if (gr <= marcasVu[0])
        return -50.0f;
    for (int k = 1; k < 11; ++k)
        if (gr <= marcasVu[k])
            return -50.0f + 10.0f * ((float) (k - 1) + (gr - marcasVu[k - 1]) / (marcasVu[k] - marcasVu[k - 1]));
    return 50.0f;
}

PedalDesenhado::Alvo PedalDesenhado::alvoEm (juce::Point<float> a) const
{
    auto dentro = [a] (const desenho::Caixa& c, float folga)
    {
        return juce::Rectangle<float> (c.x, c.y, c.w, c.h).expanded (folga).contains (a);
    };
    for (int i = 0; i < getNumPes(); ++i)
        if (dentro (pedal != nullptr ? pedal->pes[i] : desenho::pes_compressor[0], 6.0f))
            return { Tipo::pe, i };
    // Os nomes à volta dos seletores (v0.56): tocar num escolhe essa posição. (v0.93: num seletor
    // dinâmico, o nome por baixo abre o menu.)
    for (int i = 0; i < (int) vivos.size(); ++i)
        if (const auto* sel = seletorPara (vivos[(size_t) i].pid, param (vivos[(size_t) i].pid)))
        {
            if (sel->dinamico)
            {
                const auto& v = vivos[(size_t) i].valor;
                if (dentro ({ v.x - 6.0f, v.y - 2.0f, v.w + 12.0f, v.h + 4.0f }, 0.0f))
                    return { Tipo::menu, i };
                continue;
            }
            for (size_t k = 0; k < sel->nomes.size(); ++k)
                if (rotuloDoSeletor (vivos[(size_t) i].disco, sel->angulos[k], sel->nomes[k]).expanded (2.0f, 3.0f).contains (a))
                    return { Tipo::chip, i * 16 + (int) k };
        }
    // Os botões: primeiro o disco; depois a zona de toque alargada (o mais perto).
    int perto = -1;
    float melhor = 1.0e9f;
    for (int i = 0; i < (int) vivos.size(); ++i)
    {
        const auto& c = vivos[(size_t) i].disco;
        if (dentro (c, 0.0f))
            return { Tipo::botao, i };
        if (dentro (areaDeToque (c), 0.0f))
        {
            const float dist = a.getDistanceFrom ({ c.x + c.w * 0.5f, c.y + c.h * 0.5f });
            if (dist < melhor)
            {
                melhor = dist;
                perto = i;
            }
        }
    }
    if (pedal == nullptr)
        return perto >= 0 ? Alvo { Tipo::botao, perto } : Alvo {};
    for (int i = 0; i < pedal->nChips; ++i)
        if (dentro (pedal->chips[i].caixa, 4.0f))
            return { Tipo::chip, i };
    if (id == "TREMOLO")
        for (int i = 0; i < 3; ++i)
            if (dentro (desenho::formasTrem[(size_t) i], 2.0f))
                return { Tipo::forma, i };
    if (id == "DELAY" && dentro (desenho::syncDelay, 6.0f))
        return { Tipo::sync, 0 };
    if (perto >= 0)
        return { Tipo::botao, perto };
    if (id == "EQ")
        for (int i = 0; i < 7; ++i)
        {
            const auto& c = desenho::eqCalhas[(size_t) i];
            if (dentro ({ c.x + c.w * 0.5f - 13.0f, c.y - 6.0f, 26.0f, c.h + 12.0f }, 0.0f))
                return { Tipo::fader, i };
        }
    return {};
}

juce::String PedalDesenhado::assinatura() const
{
    // O que se vê: os valores de todos os parâmetros do pedal, as luzes, a agulha e o visor.
    juce::String s (id);
    for (const auto& v : vivos)
        if (auto* p = param (v.pid))
            s << ';' << juce::roundToInt (p->getValue() * 2000.0f);
    if (pedal == nullptr)
        return s + (luzAcesa (0) ? "1" : "0");
    for (const auto& pid : paramsNaCara (id))
        if (auto* p = param (pid))
            s << ',' << juce::roundToInt (p->getValue() * 2000.0f);
    for (int i = 0; i < pedal->nLuzes; ++i)
        s << (luzAcesa (i) ? '1' : '0');
    if (id == "OVERDRIVE")
        s << 'c' << juce::roundToInt (proc.luzCorteOd() * 8.0f);   // (v0.91) a luz de corte
    if (auto* p = param ("geq_dez"))
        s << 'b' << p->getValue();
    if (auto* p = param ("delay_sync"))
        s << 's' << p->getValue();
    if (id == "COMPRESSOR")
        s << 'v' << juce::roundToInt (anguloVu() * 4.0f);
    if (id == "DELAY")
        s << 'm' << juce::roundToInt (proc.getDelayMs());
    return s;
}

void PedalDesenhado::refresh()
{
    const auto a = assinatura();
    if (a != mostrado)
    {
        mostrado = a;
        repaint();
    }
}

void PedalDesenhado::paint (juce::Graphics& g)
{
    const float s = escala();
    const auto corpo = juce::Rectangle<float> (0.0f, 0.0f, largura * s, altura * s);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    // A sombra por baixo e a caixa com os cantos redondos.
    juce::Path caixa;
    caixa.addRoundedRectangle (corpo.reduced (0.5f), 14.0f * s);
    {
        juce::Graphics::ScopedSaveState guarda (g);
        g.reduceClipRegion (caixa);
        if (cara.isValid())
            g.drawImage (cara, corpo);
        else
        {
            // Os pedais sem desenho: metal escuro, o nome ao meio e o logótipo em baixo.
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c3038), 0.0f, 0.0f, juce::Colour (0xff121417), 0.0f, corpo.getBottom(), false));
            g.fillRect (corpo);
            g.setColour (juce::Colour (0xff0a0b0d));
            g.fillRect (corpo.withTop (418.0f * s));
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.drawRoundedRectangle (corpo.reduced (1.0f).withBottom (418.0f * s), 14.0f * s, 1.0f);
            g.setColour (juce::Colour (0xffd2d6dc));
            drawFitted (g, upper (lingua::N (id == "SINTETIZADOR" ? juce::String ("SYNTH") : id == "ARPEJO" ? juce::String ("ARPEGGIATOR") : id)),
                        juce::Rectangle<float> (20.0f, 22.0f, 244.0f, 40.0f).transformedBy (juce::AffineTransform::scale (s)), 34.0f * s);
            g.setColour (juce::Colour (0xffd2d6dc).withAlpha (0.55f));
            g.setFont (letra (11.0f * s, 700));
            g.drawText ("tonedraw", juce::Rectangle<float> (0.0f, 386.0f, 284.0f, 18.0f).transformedBy (juce::AffineTransform::scale (s)), juce::Justification::centred);
        }
    }

    auto luz = [&g, s] (juce::Rectangle<float> r, juce::Colour cor, float brilho = 1.0f)
    {
        // Um LED aceso: o brilho à volta e o ponto com um reflexo. (v0.91) 'brilho' abaixo de 1: o LED do
        // Overdrive, que acende mais com a quantidade de corte (F2).
        const auto c = r.getCentre();
        const float raio = r.getWidth() * 0.5f * (0.6f + 0.4f * brilho);
        cor = cor.withMultipliedBrightness (0.55f + 0.45f * brilho);
        g.setGradientFill (juce::ColourGradient (cor.withAlpha (0.2f + 0.5f * brilho), c.x, c.y, cor.withAlpha (0.0f), c.x + raio * 3.2f, c.y, true));
        g.fillEllipse (r.expanded (raio * 2.2f));
        g.setColour (cor);
        g.fillEllipse (r);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillEllipse (r.reduced (r.getWidth() * 0.32f).translated (-r.getWidth() * 0.1f, -r.getWidth() * 0.1f));
        juce::ignoreUnused (s);
    };

    // Os botões (como os do amp), o valor por baixo na cor das letras do pedal e, nos pedais sem
    // desenho, o nome por cima.
    for (const auto& b : vivos)
    {
        auto* p = param (b.pid);
        if (p == nullptr)
            continue;
        // Iguais aos do amp (pedido do utilizador, 05/12/2026: «os amplificadores estão bem»): o arco
        // do valor na cor de destaque, o disco escuro e o ponteiro branco.
        const auto d = paraEcra (b.disco);
        if (const auto* sel = seletorPara (b.pid, p))
        {
            // Um seletor rotativo (v0.56): o bico na posição, os nomes à volta (o escolhido aceso, com
            // um LED) e o nome do seletor por baixo.
            const int n = (int) sel->nomes.size();
            const int k = juce::jlimit (0, n - 1, juce::roundToInt (p->convertFrom0to1 (p->getValue())));
            desenhaSeletor (g, d, sel->angulos[(size_t) k], *sel, s);
            if (sel->dinamico)
            {
                // v0.93: o nome da posição escolhida por baixo, numa placa (tocar-lhe abre o menu), e o
                // número da posição.
                const auto* c = dynamic_cast<juce::AudioParameterChoice*> (p);
                const auto nome = c != nullptr ? lingua::tenta (c->choices[k]).toUpperCase() + juce::String::fromUTF8 (" ▾") : juce::String();
                const auto v = paraEcra (b.valor);
                const auto placa = v.expanded (3.0f * s, 1.0f * s);
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.fillRoundedRectangle (placa, 3.0f * s);
                g.setColour (juce::Colour (0xffffb060).withAlpha (0.35f));
                g.drawRoundedRectangle (placa, 3.0f * s, 0.8f * s);
                float px = b.letra;
                while (px > 6.0f && juce::GlyphArrangement::getStringWidth (letra (px * s, 700), nome) > placa.getWidth() - 4.0f * s)
                    px -= 0.5f;
                g.setColour (juce::Colour (0xfffff0dc));
                g.setFont (letra (px * s, 700));
                g.drawText (nome, placa, juce::Justification::centred, false);
                g.setColour (juce::Colour (b.cor).withAlpha (0.7f));
                g.setFont (letra (letraSeletor * s, 700));
                g.drawText (juce::String (k + 1) + "/" + juce::String (n), juce::Rectangle<float> (d.getCentreX() - 20.0f * s, d.getY() - 13.0f * s, 40.0f * s, 10.0f * s),
                            juce::Justification::centred, false);
                continue;
            }
            g.setFont (letra (letraSeletor * s, 700).withExtraKerningFactor (0.04f));
            for (int j = 0; j < n; ++j)
            {
                const auto r = rotuloDoSeletor (b.disco, sel->angulos[(size_t) j], sel->nomes[(size_t) j]);
                const auto re = juce::Rectangle<float> (r.getX() * s, r.getY() * s, r.getWidth() * s, r.getHeight() * s);
                if (j == k)
                {
                    g.setColour (juce::Colour (0xffffb060).withAlpha (0.18f));
                    g.fillRoundedRectangle (re.expanded (2.0f * s, 0.5f * s), 3.0f * s);
                }
                g.setColour (j == k ? juce::Colour (0xfffff0dc) : juce::Colour (b.cor).withAlpha (0.55f));
                g.drawText (sel->nomes[(size_t) j], re, juce::Justification::centred, false);
            }
            const auto v = paraEcra (b.valor);
            g.setColour (juce::Colour (b.cor));
            g.setFont (letra (b.letra * s, 700).withExtraKerningFactor (0.08f));
            g.drawText (sel->titulo, v, juce::Justification::centred, false);
            continue;
        }
        desenhaBotaoLonge (g, d.expanded (d.getWidth() * 0.06f), p->getValue());
        const auto v = paraEcra (b.valor);
        const auto valor = textoDoValor (*p);
        g.setColour (juce::Colour (b.cor).withMultipliedAlpha (0.85f));
        g.setFont (letra (b.letra * s, 600));
        g.drawText (valor, juce::Rectangle<float> (d.getCentreX() - 40.0f * s, v.getY(), 80.0f * s, v.getHeight()), juce::Justification::centred, false);
        if (b.nome.isNotEmpty())
        {
            // O nome: a letra que caiba na célula (até 7,5 px CSS).
            float px = 10.0f;
            while (px > 7.5f && juce::GlyphArrangement::getStringWidth (letra (px * s, 700), b.nome) > (b.valor.w - 6.0f) * s)
                px -= 0.5f;
            g.setColour (juce::Colour (b.cor));
            g.setFont (letra (px * s, 700));
            g.drawFittedText (b.nome, juce::Rectangle<float> (b.valor.x * s, d.getY() - 16.0f * s, b.valor.w * s, 13.0f * s).toNearestInt(),
                              juce::Justification::centred, 1, 0.85f);
        }
    }

    // Os footswitches (a mesma imagem em todos; carregado, um pouco mais escuro e mais baixo).
    const int nPes = pedal != nullptr ? pedal->nPes : 1;
    for (int i = 0; i < nPes; ++i)
    {
        auto r = getPeArea (i);
        const bool aCarregar = carregado.tipo == Tipo::pe && carregado.i == i;
        if (aCarregar)
            r = r.reduced (r.getWidth() * 0.02f).translated (0.0f, 1.0f * s);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (r.translated (0.0f, 3.0f * s).expanded (1.0f * s));
        g.drawImage (pe, r);
        if (aCarregar)
        {
            g.setColour (juce::Colours::black.withAlpha (0.2f));
            g.fillEllipse (r);
        }
    }

    if (pedal == nullptr)
    {
        if (luzAcesa (0))
            luz (paraEcra (desenho::luzes_compressor[0].caixa), juce::Colour (0xffff3b30));
        return;
    }

    for (int i = 0; i < pedal->nLuzes; ++i)
        if (luzAcesa (i))
            luz (paraEcra (pedal->luzes[i].caixa), juce::Colour (pedal->luzes[i].cor),
                 id == "OVERDRIVE" && i == 0 ? juce::jlimit (0.0f, 1.0f, proc.luzCorteOd()) : 1.0f);
    for (int i = 0; i < pedal->nChips; ++i)
        if (estadoDoChip (i) != 0)
            luz (paraEcra (pedal->chips[i].luz), juce::Colour (pedal->chips[i].cor));

    if (id == "COMPRESSOR")
    {
        // A agulha do VU: a redução de ganho, presa ao mostrador.
        const auto caixaVu = paraEcra (desenho::vuCaixa);
        const float k = desenho::vuCaixa.w / 212.0f;
        const juce::Point<float> eixo (caixaVu.getX() + desenho::vuEixoX * k * s, caixaVu.getY() + desenho::vuEixoY * k * s);
        const float a = juce::degreesToRadians (anguloVu());
        const float raio = desenho::vuRaio * k * s;
        juce::Graphics::ScopedSaveState guarda (g);
        g.reduceClipRegion (caixaVu.toNearestInt());
        g.setColour (juce::Colour (0xff151210));
        g.drawLine ({ eixo, { eixo.x + std::sin (a) * raio, eixo.y - std::cos (a) * raio } }, desenho::vuTraco * k * s);
    }
    else if (id == "DELAY")
    {
        // O visor: o tempo das repetições agora (em ms), encostado ao «MS».
        const auto r = paraEcra (desenho::visorDelay);
        g.setColour (juce::Colour (desenho::visorCor));
        g.setFont (letra (desenho::visorLetra * s, 600));
        g.drawText (juce::String (juce::roundToInt (proc.getDelayMs())), r.withLeft (r.getRight() - 90.0f * s), juce::Justification::centredRight, false);
        // O SYNC: aceso com o delay a acompanhar o tempo.
        if (auto* p = param ("delay_sync"); p != nullptr && p->getValue() > 0.001f)
            luz (paraEcra (desenho::syncLuz), juce::Colour (0xffff3b30));
    }
    else if (id == "TREMOLO")
    {
        // A forma escolhida: a caixa escura com a forma a branco.
        auto* p = param ("trem_wave");
        const int f = p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
        const auto r = paraEcra (desenho::formasTrem[(size_t) juce::jlimit (0, 2, f)]);
        g.setColour (juce::Colour (0xff1d1f23));
        g.fillRoundedRectangle (r, 4.0f * s);
        auto forma = formaTrem (f);
        forma.applyTransform (juce::AffineTransform::scale (r.getHeight() / 20.0f).translated (r.getCentreX() - 12.0f * r.getHeight() / 20.0f, r.getY() + 1.0f * r.getHeight() / 20.0f));
        g.setColour (juce::Colours::white);
        g.strokePath (forma, juce::PathStrokeType (1.8f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (id == "EQ")
    {
        // As 7 bandas: a curva pelos cursores, os cursores e os valores por baixo. Com 5 ou 10 bandas
        // escolhidas, os faders ficam esbatidos (um toque passa às 7).
        auto* dez = param ("geq_dez");   // (v1.12) com as 10 bandas ligadas na gaveta
        const bool sete = dez == nullptr || dez->getValue() < 0.5f;
        const float alfa = sete ? 1.0f : 0.35f;
        std::array<juce::Point<float>, 7> pts;
        for (int b = 0; b < 7; ++b)
        {
            auto* p = param (BactoneProcessor::eqBandaId (2, b));
            const float db = p != nullptr ? p->convertFrom0to1 (p->getValue()) : 0.0f;
            const auto& c = desenho::eqCalhas[(size_t) b];
            pts[(size_t) b] = { (c.x + c.w * 0.5f) * s, (eqMeio - db / eqMax * eqCurso) * s };
        }
        juce::Path curva;
        curva.startNewSubPath (pts[0]);
        for (size_t k = 1; k < pts.size(); ++k)
        {
            const float mx = (pts[k - 1].x + pts[k].x) * 0.5f;
            curva.cubicTo (mx, pts[k - 1].y, mx, pts[k].y, pts[k].x, pts[k].y);
        }
        g.setColour (juce::Colour (0xffd2d6dc).withAlpha (0.75f * alfa));
        g.strokePath (curva, juce::PathStrokeType (2.0f * s));
        for (int b = 0; b < 7; ++b)
        {
            const auto c = pts[(size_t) b];
            const auto cursor = juce::Rectangle<float> (20.0f * s, 16.0f * s).withCentre (c);
            g.setColour (juce::Colours::black.withAlpha (0.6f * alfa));
            g.fillRoundedRectangle (cursor.translated (0.0f, 3.0f * s).expanded (1.0f * s), 3.0f * s);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f7).withAlpha (alfa), 0.0f, cursor.getY(),
                                                     juce::Colour (0xff9ea3aa).withAlpha (alfa), 0.0f, cursor.getBottom(), false));
            g.fillRoundedRectangle (cursor, 3.0f * s);
            g.setColour (juce::Colour (0xff111316).withAlpha (alfa));
            g.fillRoundedRectangle (cursor.reduced (3.0f * s, 0.0f).withHeight (2.0f * s).withCentre (c), 1.0f * s);
            auto* p = param (BactoneProcessor::eqBandaId (2, b));
            const int db = p != nullptr ? juce::roundToInt (p->convertFrom0to1 (p->getValue())) : 0;
            g.setColour (juce::Colour (desenho::eqValorCor).withAlpha (0.8f * alfa));
            g.setFont (letra (desenho::eqValorLetra * s, 700));
            g.drawText (db > 0 ? "+" + juce::String (db) : juce::String (db), paraEcra (desenho::eqValores[(size_t) b]), juce::Justification::centred, false);
        }
    }
}

void PedalDesenhado::mouseDown (const juce::MouseEvent& e)
{
    const auto a = e.position / escala();
    const auto alvo = alvoEm (a);
    // O clique direito (com o rato): o MIDI learn do que está por baixo.
    if (e.mods.isPopupMenu() && ! e.source.isTouch())
    {
        juce::String pid;
        if (alvo.tipo == Tipo::botao) pid = paramDoBotao (alvo.i);
        else if (alvo.tipo == Tipo::pe) pid = paramDoPe (alvo.i);
        else if (alvo.tipo == Tipo::fader) pid = BactoneProcessor::eqBandaId (2, alvo.i);
        if (pid.isNotEmpty() && midiMenu != nullptr)
            midiMenu (pid, this);
        return;
    }
    if (locked && alvo.tipo != Tipo::pe)
        return;
    carregado = alvo;
    mexeu = false;
    if (alvo.tipo == Tipo::botao)
    {
        if (auto* p = param (paramDoBotao (alvo.i)))
        {
            inicio = p->getValue();
            p->beginChangeGesture();
        }
    }
    else if (alvo.tipo == Tipo::fader)
    {
        // Os faders do EQ: tocar passa às 7 bandas e o cursor vai para onde se tocou.
        if (auto* b = param ("geq_dez"); b != nullptr && b->getValue() > 0.5f)
            poe ("geq_dez", 0.0f);
        if (auto* p = param (BactoneProcessor::eqBandaId (2, alvo.i)))
            p->beginChangeGesture();
        mouseDrag (e);
    }
    else if (alvo.tipo == Tipo::pe)
    {
        const auto pid = paramDoPe (alvo.i);
        if (pid.isEmpty())
            proc.tapTempo();   // o Tap do delay
        else if (auto* p = param (pid))
        {
            // Um toque liga, outro desliga. v0.51: também os três pés do Octaver (abaixo, corte e
            // acima); na v0.50 só soavam enquanto se segurava, e no ecrã isso não dava jeito. O
            // teclado (4, 5, 6) e o MIDI continuam a segurar.
            poe (pid, p->getValue() > 0.5f ? 0.0f : 1.0f);
        }
    }
    repaint();
}

void PedalDesenhado::mouseDrag (const juce::MouseEvent& e)
{
    if (carregado.tipo == Tipo::botao)
    {
        if (e.getDistanceFromDragStart() > 2)
            mexeu = true;
        if (auto* p = param (paramDoBotao (carregado.i)); p != nullptr && dynamic_cast<juce::AudioParameterBool*> (p) == nullptr)
            p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, inicio - (float) e.getDistanceFromDragStartY() / 160.0f));
    }
    else if (carregado.tipo == Tipo::fader)
    {
        if (auto* p = param (BactoneProcessor::eqBandaId (2, carregado.i)))
        {
            const float db = juce::jlimit (-eqMax, eqMax, (eqMeio - e.position.y / escala()) / eqCurso * eqMax);
            p->setValueNotifyingHost (p->convertTo0to1 (std::round (db * 2.0f) * 0.5f));
        }
    }
}

void PedalDesenhado::mouseUp (const juce::MouseEvent& e)
{
    const auto alvo = carregado;
    carregado = {};
    if (alvo.tipo == Tipo::botao)
    {
        if (auto* p = param (paramDoBotao (alvo.i)))
        {
            // Um sim/não: um toque troca.
            if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr && ! mexeu)
                p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
            // Um seletor rotativo (v0.56): um toque passa à posição seguinte (depois da última, a primeira).
            if (auto* esc = dynamic_cast<juce::AudioParameterChoice*> (p); esc != nullptr && ! mexeu)
                p->setValueNotifyingHost (p->convertTo0to1 ((float) ((esc->getIndex() + 1) % esc->choices.size())));
            p->endChangeGesture();
        }
    }
    else if (alvo.tipo == Tipo::fader)
    {
        if (auto* p = param (BactoneProcessor::eqBandaId (2, alvo.i)))
            p->endChangeGesture();
    }
    else if (alvoEm (e.position / escala()).tipo == alvo.tipo && alvo.tipo != Tipo::nada)
    {
        // Os interruptores: um toque escolhe.
        if (alvo.tipo == Tipo::chip)
            escolheChip (alvo.i);
        else if (alvo.tipo == Tipo::menu)
            abreMenuSeletor (alvo.i);
        else if (alvo.tipo == Tipo::forma)
        {
            if (auto* p = param ("trem_wave"))
                poe ("trem_wave", p->convertTo0to1 ((float) alvo.i));
        }
        else if (alvo.tipo == Tipo::sync)
        {
            // O SYNC: entre Livre e 1/4 (as outras figuras no painel de baixo).
            if (auto* p = param ("delay_sync"))
                poe ("delay_sync", p->getValue() > 0.001f ? 0.0f : p->convertTo0to1 (1.0f));
        }
    }
    repaint();
}

void PedalDesenhado::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (locked)
        return;
    const auto alvo = alvoEm (e.position / escala());
    juce::String pid = alvo.tipo == Tipo::botao ? paramDoBotao (alvo.i) : alvo.tipo == Tipo::fader ? BactoneProcessor::eqBandaId (2, alvo.i) : juce::String();
    if (auto* p = param (pid))
        poe (pid, p->getDefaultValue());
}

void PedalDesenhado::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (locked || w.deltaY == 0.0f)
        return;
    const auto alvo = alvoEm (e.position / escala());
    juce::String pid = alvo.tipo == Tipo::botao ? paramDoBotao (alvo.i) : alvo.tipo == Tipo::fader ? BactoneProcessor::eqBandaId (2, alvo.i) : juce::String();
    if (auto* esc = dynamic_cast<juce::AudioParameterChoice*> (param (pid)))
        poe (pid, esc->convertTo0to1 ((float) juce::jlimit (0, esc->choices.size() - 1, esc->getIndex() + (w.deltaY > 0.0f ? 1 : -1))));
    else if (auto* p = param (pid))
        poe (pid, p->getValue() + (w.deltaY > 0.0f ? 0.025f : -0.025f));
}
}
