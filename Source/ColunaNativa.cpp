#include "ColunaNativa.h"

#include <cmath>
#include <cstring>


// A coluna nativa (ver ColunaNativa.h e docs/dsp/07-coluna-nativa.md). Os filtros são os do
// «Audio EQ Cookbook» de R. Bristow-Johnson (domínio público), pela transformação bilinear.
namespace colunanativa
{
namespace
{
    constexpr double pi = 3.14159265358979323846;
    constexpr double somCmPorSegundo = 34300.0;
    // Os limiares do breakup com o botão a meio e o altifalante clássico (amplitude à entrada da coluna):
    // o curso do cone (nos graves), o cone a partir-se (os picos) e a potência média (o calor da bobina).
    // Medidos com a frase da guitarra sintética à saída do amp nativo: com o Drive a 4, picos até +4 dBFS (o
    // Clean), picos dos graves até -5 dBFS e a potência média (1,5 s) até -12,5 dBFS; no máximo (Drive e
    // Potência a 10) a potência sobe ~6 dB e os picos quase nada (o amp comprime).
    constexpr double limiarCurso = 1.5, limiarCone = 4.0, limiarCalor = 0.45;

    // --- As colunas ---
    struct DadosTipo
    {
        const char* nome;
        int altifalantes, polegadas;
        bool aberta;
        float fres, qres;              // a ressonância do altifalante na caixa (o passa-altos de 2.ª ordem)
        float cancelHz, cancelDb;      // aberta: o cancelamento da onda de trás nos graves
        float caixaHz, caixaQ, caixaDb;   // o modo da caixa (o «corpo»)
        float espaco;                  // cm entre os centros dos altifalantes
    };
    const DadosTipo tipos[numTipos] {
        { "1x12 aberta",  1, 12, true,  90.0f, 0.80f, 160.0f, -3.0f, 220.0f, 1.2f, 1.0f,  0.0f },   // v0.55: o cancelamento era -6 dB
        { "2x12 aberta",  2, 12, true,  85.0f, 0.90f, 130.0f, -2.5f, 200.0f, 1.0f, 1.5f, 32.0f },   // v0.55: era -5 dB
        { "2x12 fechada", 2, 12, false, 100.0f, 1.30f, 0.0f, 0.0f,   180.0f, 1.0f, 2.0f, 32.0f },
        { "4x12 fechada", 4, 12, false, 110.0f, 1.00f, 0.0f, 0.0f,   160.0f, 0.8f, 2.5f, 32.0f },   // v0.55: era 95 Hz, Q 1,5 (os graves de baixo a mais)
        { "4x10 fechada", 4, 10, false, 115.0f, 1.10f, 0.0f, 0.0f,   220.0f, 1.0f, 0.5f, 27.0f },   // v0.55: Q 1,3 e +2 dB (com os médios-graves novos ficava com mais graves do que a 4x12)
        { "1x10 pequena", 1, 10, true,  135.0f, 0.90f, 220.0f, -4.0f, 650.0f, 1.5f, 2.5f, 0.0f },   // v0.55: era -6 dB
    };

    // --- Os altifalantes (frequências de um de 12"; os de 10" sobem 18 %) ---
    struct DadosAlt
    {
        const char* nome;
        float qMult, fresMais;
        float baixoHz, baixoQ, baixoDb;   // médios-graves
        float presHz, presQ, presDb;      // a presença do cone
        float q1Hz, q1Q, q1Db;            // «breakup»: os picos do cone a partir-se
        float q2Hz, q2Q, q2Db;
        float valeHz, valeQ, valeDb;      // o vale característico
        float coneHz;                     // onde o cone deixa de radiar (passa-baixo de 4.ª ordem)
        // O breakup (v0.45): o limiar em relação ao clássico (dB: o vintage, de pouca potência, parte
        // mais cedo; o moderno, de muita, mais tarde), a assimetria do motor (o 2.º harmónico) e o calor.
        float breakupDb, assim, calor;
    };
    // v0.55: comparados com IR verdadeiras de colunas 4x12 (médias de 1/3 de oitava contra os médios), os
    // três tinham um buraco de 4 a 7 dB entre 300 e 640 Hz (o corpo) e outro de 5 dB nos 2,5 kHz: os
    // médios-graves subiram 6,5 dB, o vale ficou mais fraco e mais acima, a presença mais alta e o 1.º pico
    // do breakup mais baixo. O desvio da 4x12 passou de 3,6 para 0,9 dB (rms, 100 Hz a 6,4 kHz).
    const DadosAlt alts[numAltifalantes] {
        { "Clássico de médios", 1.00f, 0.0f,  450.0f, 0.8f, 4.5f, 2600.0f, 1.2f, 6.0f, 1400.0f, 2.5f, 0.5f, 3600.0f, 3.0f, 3.0f, 3300.0f, 5.0f, -1.5f, 5000.0f, 0.0f, 0.15f, 0.25f },
        { "Moderno, graves firmes", 0.85f, 10.0f, 500.0f, 0.8f, 3.0f, 3000.0f, 1.1f, 5.0f, 1800.0f, 2.5f, 0.5f, 4200.0f, 3.0f, 3.5f, 3700.0f, 5.0f, -1.0f, 5800.0f, 5.0f, 0.08f, 0.15f },
        { "Vintage suave", 1.10f, -5.0f, 300.0f, 0.8f, 6.0f, 2200.0f, 1.1f, 4.0f, 1200.0f, 2.5f, 0.5f, 3200.0f, 3.0f, 2.0f, 2900.0f, 5.0f, -1.0f, 4300.0f, -4.0f, 0.25f, 0.35f },
    };

    const char* const micros[numTiposMicro] { "Dinâmico", "Condensador", "De fita" };
    const char* const microsCurtos[numTiposMicro] { "Din.", "Cond.", "De fita" };

    // --- Filtros (RBJ) ---
    Biquad normaliza (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0), (float) (a1 / a0), (float) (a2 / a0) };
    }
    double limitaHz (double f, double taxa) { return juce::jlimit (10.0, 0.45 * taxa, f); }

    Biquad pico (double f, double q, double db, double taxa)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * limitaHz (f, taxa) / taxa, al = std::sin (w) / (2.0 * q);
        return normaliza (1 + al * A, -2 * std::cos (w), 1 - al * A, 1 + al / A, -2 * std::cos (w), 1 - al / A);
    }
    Biquad prateleira (bool agudos, double f, double q, double db, double taxa)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * limitaHz (f, taxa) / taxa, c = std::cos (w);
        const double al = std::sin (w) / (2.0 * q), r = 2.0 * std::sqrt (A) * al;
        if (agudos)
            return normaliza (A * ((A + 1) + (A - 1) * c + r), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - r),
                              (A + 1) - (A - 1) * c + r, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - r);
        return normaliza (A * ((A + 1) - (A - 1) * c + r), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - r),
                          (A + 1) + (A - 1) * c + r, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - r);
    }
    Biquad passaBaixo (double f, double q, double taxa)
    {
        const double w = 2.0 * pi * limitaHz (f, taxa) / taxa, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return normaliza ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    Biquad passaAltos (double f, double q, double taxa)
    {
        const double w = 2.0 * pi * limitaHz (f, taxa) / taxa, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        return normaliza ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    float umPolo (double f, double taxa) { return (float) (1.0 - std::exp (-2.0 * pi * limitaHz (f, taxa) / taxa)); }
    float dbParaGanho (double db) { return (float) std::pow (10.0, db / 20.0); }

    inline float corre (const Biquad& b, float (&z)[2], float x)
    {
        const float y = b.b0 * x + z[0];
        z[0] = b.b1 * x - b.a1 * y + z[1];
        z[1] = b.b2 * x - b.a2 * y;
        return y;
    }

    // Linear até 'lim' (o lado positivo um pouco antes, 'assim'), depois um joelho macio até 1,5 vezes.
    inline float limita (float v, float lim, float assim)
    {
        const float l = v >= 0.0f ? lim * (1.0f - assim) : lim * (1.0f + assim), a = std::abs (v);
        if (a <= l)
            return v;
        const float w = 0.5f * l, r = l + w * std::tanh ((a - l) / w);
        return v >= 0.0f ? r : -r;
    }

    // A geometria de um micro: o caminho até ao centro do cone (onde está a bobina), em cm.
    struct Geometria { double raio, fundo, plano, caminho; };
    Geometria geometria (const DadosTipo& t, const Micro& m)
    {
        Geometria g;
        g.raio = t.polegadas == 10 ? 10.8 : 13.0;   // o raio que radia (cm)
        g.fundo = t.polegadas == 10 ? 3.4 : 4.0;    // a bobina fica atrás da grelha
        g.plano = m.distancia + 1.0 + g.fundo;
        g.caminho = std::sqrt (juce::square (m.posicao * g.raio) + juce::square (g.plano));
        return g;
    }
}

bool Micro::operator== (const Micro& o) const
{
    return ligado == o.ligado && tipo == o.tipo && posicao == o.posicao && roda == o.roda && distancia == o.distancia
        && angulo == o.angulo && nivel == o.nivel && fase == o.fase;
}

Ajustes::Ajustes()
{
    micros[0] = { true, dinamico, 0.3f, 0.125f, 1.0f, 0.0f, 0.0f, false };
    micros[1] = { false, fita, 0.6f, 0.45f, 10.0f, 0.0f, -3.0f, false };
    micros[2] = { false, condensador, 0.0f, 0.8f, 25.0f, 0.0f, -6.0f, false };
}

bool Ajustes::operator== (const Ajustes& o) const
{
    return ligada == o.ligada && tipo == o.tipo && altifalante == o.altifalante && sala == o.sala && alinhar == o.alinhar
        && breakup == o.breakup && micros == o.micros;
}

int Ajustes::microsLigados() const
{
    int n = 0;
    for (const auto& m : micros)
        n += m.ligado ? 1 : 0;
    return n;
}

Ajustes deOrigem (int tipo)
{
    Ajustes a;
    a.tipo = juce::jlimit (0, numTipos - 1, tipo);
    return a;
}

Ajustes liga (Ajustes a, int canal)
{
    if (a == Ajustes())
        a = deOrigem (canal == 0 ? aberta2x12 : canal == 1 ? fechada2x12 : fechada4x12);
    a.ligada = true;
    return a;
}

juce::String paraTexto (const Ajustes& a)
{
    juce::StringArray p;
    p.add ("v=1");
    p.add ("l=" + juce::String (a.ligada ? 1 : 0));
    p.add ("t=" + juce::String (a.tipo));
    p.add ("a=" + juce::String (a.altifalante));
    p.add ("s=" + juce::String (a.sala, 3));
    p.add ("al=" + juce::String (a.alinhar ? 1 : 0));
    p.add ("b=" + juce::String (a.breakup, 3));
    for (int k = 0; k < numMicros; ++k)
    {
        const auto& m = a.micros[(size_t) k];
        p.add ("m" + juce::String (k) + "=" + juce::String (m.ligado ? 1 : 0) + "," + juce::String (m.tipo) + ","
               + juce::String (m.posicao, 3) + "," + juce::String (m.roda, 3) + "," + juce::String (m.distancia, 2) + ","
               + juce::String (m.angulo, 1) + "," + juce::String (m.nivel, 2) + "," + juce::String (m.fase ? 1 : 0));
    }
    return p.joinIntoString (";");
}

bool doTexto (const juce::String& texto, Ajustes& a)
{
    if (! texto.startsWith ("v=1"))
        return false;
    Ajustes r;
    for (const auto& par : juce::StringArray::fromTokens (texto, ";", {}))
    {
        const auto chave = par.upToFirstOccurrenceOf ("=", false, false);
        const auto valor = par.fromFirstOccurrenceOf ("=", false, false);
        if (chave == "l")       r.ligada = valor.getIntValue() != 0;
        else if (chave == "t")  r.tipo = juce::jlimit (0, numTipos - 1, valor.getIntValue());
        else if (chave == "a")  r.altifalante = juce::jlimit (0, numAltifalantes - 1, valor.getIntValue());
        else if (chave == "s")  r.sala = juce::jlimit (0.0f, 1.0f, valor.getFloatValue());
        else if (chave == "al") r.alinhar = valor.getIntValue() != 0;
        else if (chave == "b")  r.breakup = juce::jlimit (0.0f, 1.0f, valor.getFloatValue());
        else if (chave.length() == 2 && chave[0] == 'm')
        {
            const int k = chave.substring (1).getIntValue();
            const auto v = juce::StringArray::fromTokens (valor, ",", {});
            if (k < 0 || k >= numMicros || v.size() < 8)
                continue;
            auto& m = r.micros[(size_t) k];
            m.ligado = v[0].getIntValue() != 0;
            m.tipo = juce::jlimit (0, numTiposMicro - 1, v[1].getIntValue());
            m.posicao = juce::jlimit (0.0f, 1.0f, v[2].getFloatValue());
            m.roda = juce::jlimit (0.0f, 1.0f, v[3].getFloatValue());
            m.distancia = juce::jlimit (0.0f, 30.0f, v[4].getFloatValue());
            m.angulo = juce::jlimit (0.0f, 90.0f, v[5].getFloatValue());
            m.nivel = juce::jlimit (-30.0f, 6.0f, v[6].getFloatValue());
            m.fase = v[7].getIntValue() != 0;
        }
    }
    r.micros[0].ligado = true;   // o 1.º micro está sempre ligado
    a = r;
    return true;
}

const char* nomeTipo (int t)        { return tipos[juce::jlimit (0, numTipos - 1, t)].nome; }
const char* nomeAltifalante (int t) { return alts[juce::jlimit (0, numAltifalantes - 1, t)].nome; }
const char* nomeMicro (int t)       { return micros[juce::jlimit (0, numTiposMicro - 1, t)]; }
const char* nomeMicroCurto (int t)  { return microsCurtos[juce::jlimit (0, numTiposMicro - 1, t)]; }

coluna::Altifalantes altifalantes (int tipo)
{
    const auto& t = tipos[juce::jlimit (0, numTipos - 1, tipo)];
    coluna::Altifalantes a;
    a.n = t.altifalantes;
    a.polegadas = t.polegadas;
    a.sabido = true;
    return a;
}

namespace
{
// O breakup do altifalante (v0.45; ver Motor::processa). Os limiares estão na escala do que chega à
// coluna (a saída do amp): com o botão a meio, o volume normal (Drive 4) fica abaixo deles em todos os
// altifalantes (nada muda); com o amp no máximo, o vintage já comprime ~2 dB, o clássico um pouco e o
// moderno nada. Cada 0,1 do botão são 2,4 dB.
void poeBreakup (Desenho& d, const Ajustes& aj, double taxa)
{
    const auto& t = tipos[juce::jlimit (0, numTipos - 1, aj.tipo)];
    const auto& al = alts[juce::jlimit (0, numAltifalantes - 1, aj.altifalante)];
    const double g = std::pow (10.0, ((0.5 - (double) aj.breakup) * 24.0 + al.breakupDb) / 20.0);
    auto& b = d.breakup;
    b.ativo = 1.0f;
    b.kCurso = umPolo (t.fres, taxa);
    b.limCurso = (float) (limiarCurso * g);
    b.limCone = (float) (limiarCone * g);
    b.assim = al.assim;
    b.kCalor = (float) (1.0 - std::exp (-1.0 / (1.5 * taxa)));   // a bobina aquece e arrefece em ~1,5 s
    b.limCalor = (float) juce::square (limiarCalor * g);
    b.calor = al.calor;
}

// O desenho sem o volume (ganho 1).
Desenho desenhaSemGanho (const Ajustes& aj, double taxa)
{
    const auto& t = tipos[juce::jlimit (0, numTipos - 1, aj.tipo)];
    const auto& al = alts[juce::jlimit (0, numAltifalantes - 1, aj.altifalante)];
    const double esc = t.polegadas == 10 ? 1.18 : 1.0;   // os cones mais pequenos vão mais alto
    Desenho d;

    // O altifalante na caixa.
    d.comuns[0] = passaAltos (t.fres + al.fresMais, t.qres * al.qMult, taxa);
    if (t.aberta)
        d.comuns[1] = prateleira (false, t.cancelHz, 0.6, t.cancelDb, taxa);
    d.comuns[2] = pico (t.caixaHz, t.caixaQ, t.caixaDb, taxa);
    d.comuns[3] = pico (al.baixoHz, al.baixoQ, al.baixoDb, taxa);
    d.comuns[4] = pico (al.presHz * esc, al.presQ, al.presDb, taxa);
    d.comuns[5] = pico (al.q1Hz * esc, al.q1Q, al.q1Db, taxa);
    d.comuns[6] = pico (al.q2Hz * esc, al.q2Q, al.q2Db, taxa);
    d.comuns[7] = pico (al.valeHz * esc, al.valeQ, al.valeDb, taxa);
    d.comuns[8] = passaBaixo (al.coneHz * esc, 0.707, taxa);
    d.comuns[9] = passaBaixo (al.coneHz * esc * 1.25, 1.1, taxa);

    // Os micros: o caminho de cada um até à bobina dá o atraso (o mais perto fica a 0).
    std::array<Geometria, numMicros> geo {};
    double caminhoMin = 1.0e9;
    for (int k = 0; k < numMicros; ++k)
    {
        geo[(size_t) k] = geometria (t, aj.micros[(size_t) k]);
        if (aj.micros[(size_t) k].ligado || k == 0)
            caminhoMin = std::min (caminhoMin, geo[(size_t) k].caminho);
    }
    const double amostrasPorCm = taxa / somCmPorSegundo;
    for (int k = 0; k < numMicros; ++k)
    {
        const auto& m = aj.micros[(size_t) k];
        auto& dm = d.micros[(size_t) k];
        if (! m.ligado && k != 0)
            continue;
        const auto& g = geo[(size_t) k];
        const double ang = juce::degreesToRadians ((double) m.angulo), c = std::cos (ang);
        const bool oito = m.tipo == fita;   // a fita é em figura de 8; os outros cardioides
        const double direcao = oito ? std::max (std::abs (c), 0.03) : 0.5 + 0.5 * c;
        dm.ativo = 1;
        dm.atraso = aj.alinhar ? 0.0f : (float) ((g.caminho - caminhoMin) * amostrasPorCm);
        dm.ganho = (float) (g.raio / (m.distancia + g.raio) * direcao);
        dm.saida = dbParaGanho (m.nivel) * (m.fase ? -1.0f : 1.0f);

        // Os vizinhos (nas colunas de 2 e 4): chegam mais tarde, mais fracos e fora do eixo deles.
        if (t.altifalantes > 1)
        {
            const double base = aj.alinhar ? g.caminho : caminhoMin;
            auto vizinho = [&] (int i, double espaco, double quantos)
            {
                const double caminho = std::sqrt (espaco * espaco + g.plano * g.plano);
                dm.vizAtraso[i] = (float) ((caminho - base) * amostrasPorCm);
                dm.vizGanho[i] = (float) (quantos * 0.6 * g.raio / (caminho + g.raio) * direcao);
                return g.plano / caminho;   // o cosseno do ângulo
            };
            const double cosV = vizinho (0, t.espaco, t.altifalantes == 4 ? 1.6 : 1.0);
            if (t.altifalantes == 4)
                vizinho (1, t.espaco * std::sqrt (2.0), 0.8);
            // O micro está fora do eixo dos vizinhos: um cone de raio a, visto a um ângulo de seno s, cai
            // como um pistão, 2 J1(k a s) / (k a s): -3 dB onde k a s = 1,6 e depressa a seguir (os vários
            // pontos do cone chegam com atrasos diferentes e anulam-se). Dois polos, -3 dB nessa frequência
            // (v0.45; antes um polo em 700 + 2800 cos: deixava os vizinhos quase inteiros até aos 3 kHz e o
            // pente da 4x12 a 30 cm cavava 6,5 dB perto de 1 kHz).
            const double senV = std::sqrt (std::max (0.04, 1.0 - cosV * cosV));
            const double f3 = 1.6 * somCmPorSegundo / (2.0 * pi * g.raio * senV);
            dm.vizLp = umPolo (1.554 * f3, taxa);
            // A diretividade do pistão é real (não atrasa nada); os dois polos atrasam (1 - k) / k amostras
            // cada um nos graves e puxavam o pente para baixo: tira-se esse atraso ao do vizinho.
            const double atrasoLp = 2.0 * (1.0 - dm.vizLp) / std::max (1.0e-3, (double) dm.vizLp);
            for (int i = 0; i < (t.altifalantes == 4 ? 2 : 1); ++i)
                dm.vizAtraso[i] = (float) std::max (0.0, (double) dm.vizAtraso[i] - atrasoLp);
        }

        // Os filtros do micro. Ao longe, o centro e a borda contam menos (ouve-se o cone todo).
        const double p = m.posicao + (0.5 - m.posicao) * 0.6 * std::min (1.0, m.distancia / 30.0);
        dm.filtros[0] = prateleira (true, 2200.0, 0.7, 3.0 - 10.0 * p, taxa);
        dm.filtros[1] = pico (4500.0 * esc, 1.4, 3.0 * juce::square (1.0 - p), taxa);
        static const double proxMax[numTiposMicro] { 8.0, 5.0, 11.0 };
        const double prox = proxMax[m.tipo] * std::exp (-m.distancia / 6.0) * (oito ? std::abs (c) : 0.5 + 0.5 * c);
        dm.filtros[2] = prateleira (false, 160.0, 0.7, prox, taxa);
        if (m.tipo == dinamico)
        {
            dm.filtros[3] = pico (5500.0, 1.2, 5.0, taxa);
            dm.filtros[4] = passaBaixo (13000.0, 0.7, taxa);
        }
        else if (m.tipo == condensador)
        {
            dm.filtros[3] = pico (3000.0, 0.6, 1.5, taxa);
            dm.filtros[4] = prateleira (true, 10000.0, 0.7, 2.0, taxa);
        }
        else
        {
            dm.filtros[3] = prateleira (true, 4000.0, 0.7, -5.0, taxa);
            dm.filtros[4] = passaBaixo (8500.0, 0.6, taxa);
        }
        static const double foraMax[numTiposMicro] { 10.0, 7.0, 4.0 };
        dm.filtros[5] = prateleira (true, 3000.0, 0.7, -foraMax[m.tipo] * std::pow (m.angulo / 90.0, 1.5), taxa);
    }

    // A sala: umas reflexões (e, nas abertas, a onda de trás que volta da parede, invertida).
    static const double salaMs[numSala] { 3.1, 4.7, 7.9, 11.3, 16.9, 23.5, 2.2 };
    static const double salaG[numSala] { 0.55, -0.45, 0.38, -0.30, 0.24, -0.18, 0.0 };
    for (int i = 0; i < numSala; ++i)
    {
        d.salaAtraso[i] = (float) std::round (salaMs[i] * 0.001 * taxa);
        d.salaGanho[i] = (float) (salaG[i] * 0.5 * aj.sala);
    }
    if (t.aberta)
        d.salaGanho[numSala - 1] = (float) (-0.5 * aj.sala);
    d.salaLp = umPolo (3500.0, taxa);

    return d;
}

// A energia da resposta a impulso (0,15 s): toda, e a que fica numa banda que segue a guitarra
// (passa-altos de 80 Hz e passa-baixo suave de 1 kHz, os dois de 2.ª ordem: onde a guitarra tem a
// energia; escolhidos a medir o volume da guitarra sintética, ver o teste).
struct Energias { double toda = 0, banda = 0; };
Energias mede (const Desenho& d, double taxa)
{
    Motor medida;
    medida.prepara (taxa);
    medida.aplica (d);
    const Biquad banda[2] { passaAltos (80.0, 0.707, taxa), passaBaixo (1000.0, 0.5, taxa) };
    double zb[2][2] {};
    const int total = (int) (0.15 * taxa);
    std::vector<float> bloco (512);
    Energias e;
    for (int pos = 0; pos < total; pos += (int) bloco.size())
    {
        std::fill (bloco.begin(), bloco.end(), 0.0f);
        if (pos == 0)
            bloco[0] = 1.0f;
        medida.processa (bloco.data(), (int) bloco.size());
        for (float v : bloco)
        {
            e.toda += (double) v * v;
            double x = v;
            for (int k = 0; k < 2; ++k)
            {
                const auto& b = banda[k];
                const double y = b.b0 * x + zb[k][0];
                zb[k][0] = b.b1 * x - b.a1 * y + zb[k][1];
                zb[k][1] = b.b2 * x - b.a2 * y;
                x = y;
            }
            e.banda += x * x;
        }
    }
    return e;
}
}

// O volume: a energia da resposta a impulso fica a das IR (como as IR, que se normalizam), mas
// medida onde a guitarra tem o som (a banda de 'mede'): só com a energia toda, uma coluna com mais
// graves ou mais agudos do que a guitarra tem soava mais baixo. A 4x12 de origem fica com a
// energia toda igual à de uma IR, e as outras com a mesma energia na banda que ela.
Desenho desenha (const Ajustes& aj, double taxa, double energiaAlvo)
{
    static const double proporcao = []
    {
        const auto e = mede (desenhaSemGanho (deOrigem (fechada4x12), 48000.0), 48000.0);
        return e.banda / e.toda;
    }();
    auto d = desenhaSemGanho (aj, taxa);
    const auto e = mede (d, taxa);
    if (e.banda > 1.0e-12 && std::isfinite (e.banda))
        d.ganho = (float) std::sqrt (energiaAlvo * proporcao / e.banda);
    // O nível do micro mais alto é o volume da coluna (v0.56): a normalização só fica com a mistura
    // dos micros. Antes, com um micro só, o Nível não fazia nada (queixa de 7/12/2026).
    float maior = aj.micros[0].nivel;
    for (int k = 1; k < numMicros; ++k)
        if (aj.micros[(size_t) k].ligado)
            maior = juce::jmax (maior, aj.micros[(size_t) k].nivel);
    d.ganho *= dbParaGanho (maior);
    poeBreakup (d, aj, taxa);
    return d;
}

// --- Motor ---

void Motor::prepara (double taxa)
{
    int n = 1;
    while (n < (int) (atrasoMaximo * taxa) + 16)
        n <<= 1;
    linha.assign ((size_t) n, 0.0f);
    mascara = n - 1;
    limpa();
}

void Motor::limpa()
{
    std::memset (zc, 0, sizeof (zc));
    std::memset (zm, 0, sizeof (zm));
    std::memset (vizEstado, 0, sizeof (vizEstado));
    std::memset (vizEstado2, 0, sizeof (vizEstado2));
    cursoEstado = calorEstado = 0.0f;
    salaEstado = 0.0f;
    std::fill (linha.begin(), linha.end(), 0.0f);
    escrita = 0;
}

void Motor::copiaEstadoDe (const Motor& o)
{
    std::memcpy (zc, o.zc, sizeof (zc));
    std::memcpy (zm, o.zm, sizeof (zm));
    std::memcpy (vizEstado, o.vizEstado, sizeof (vizEstado));
    std::memcpy (vizEstado2, o.vizEstado2, sizeof (vizEstado2));
    cursoEstado = o.cursoEstado;
    calorEstado = o.calorEstado;
    salaEstado = o.salaEstado;
    if (linha.size() == o.linha.size())
        std::copy (o.linha.begin(), o.linha.end(), linha.begin());
    escrita = o.escrita;
}

void Motor::processa (float* dados, int n)
{
    if (linha.empty())
        return;
    const int maxAtraso = mascara - 4;
    // Os atrasos fixos deste desenho: o principal com Lagrange de 3.ª ordem (o pente entre micros
    // tem de ficar certo), os vizinhos lineares (vão por um passa-baixo) e a sala inteira.
    struct Leitura { int base; float c[4]; };
    auto lagrange = [maxAtraso] (float atraso)
    {
        Leitura l {};
        const float D = juce::jlimit (0.0f, (float) maxAtraso, atraso);
        const int i = (int) D;
        const float f = D - (float) i;
        if (f < 1.0e-6f)
        {
            l.base = i;
            l.c[0] = 1.0f;
            return l;
        }
        l.base = i >= 1 ? i - 1 : 0;
        const float x = D - (float) l.base;
        l.c[0] = -(x - 1) * (x - 2) * (x - 3) / 6.0f;
        l.c[1] = x * (x - 2) * (x - 3) / 2.0f;
        l.c[2] = -x * (x - 1) * (x - 3) / 2.0f;
        l.c[3] = x * (x - 1) * (x - 2) / 6.0f;
        return l;
    };
    Leitura principal[numMicros];
    int vizI[numMicros][numVizinhos];
    float vizF[numMicros][numVizinhos];
    bool ativo[numMicros], comVizinhos[numMicros];
    for (int k = 0; k < numMicros; ++k)
    {
        const auto& dm = des.micros[k];
        ativo[k] = dm.ativo > 0.5f;
        principal[k] = lagrange (dm.atraso);
        comVizinhos[k] = false;
        for (int v = 0; v < numVizinhos; ++v)
        {
            const float D = juce::jlimit (0.0f, (float) maxAtraso, dm.vizAtraso[v]);
            vizI[k][v] = (int) D;
            vizF[k][v] = D - (float) vizI[k][v];
            comVizinhos[k] = comVizinhos[k] || dm.vizGanho[v] != 0.0f;
        }
    }
    int salaI[numSala];
    bool comSala = false;
    for (int s = 0; s < numSala; ++s)
    {
        salaI[s] = juce::jlimit (0, maxAtraso, (int) des.salaAtraso[s]);
        comSala = comSala || des.salaGanho[s] != 0.0f;
    }
    float* buf = linha.data();
    const int m = mascara;
    const auto& br = des.breakup;
    const bool comBreakup = br.ativo > 0.5f;

    for (int i = 0; i < n; ++i)
    {
        float y = dados[i];
        if (comBreakup)
        {
            // O altifalante com nível alto (v0.45): o curso do cone nos graves chega ao fim da suspensão
            // (comprime e dá harmónicos ímpares, um pouco de pares pela assimetria do motor), o cone parte-se
            // nos picos, e a bobina aquece (a resistência sobe: a potência média comprime tudo devagar). Abaixo
            // dos limiares as diferenças são zero e o som passa igual, amostra a amostra.
            const float x = y;
            cursoEstado += br.kCurso * (x - cursoEstado);
            y = x + (limita (cursoEstado, br.limCurso, br.assim) - cursoEstado) + (limita (x, br.limCone, br.assim) - x);
            calorEstado += br.kCalor * (x * x - calorEstado);
            if (calorEstado > br.limCalor)
                y *= std::pow (br.limCalor / calorEstado, br.calor);
        }
        for (int c = 0; c < numComuns; ++c)
            y = corre (des.comuns[c], zc[c], y);
        buf[escrita] = y;

        float saida = 0.0f;
        for (int k = 0; k < numMicros; ++k)
        {
            if (! ativo[k])
                continue;
            const auto& dm = des.micros[k];
            const auto& l = principal[k];
            const int b = escrita - l.base;
            float s = l.c[0] * buf[b & m] + l.c[1] * buf[(b - 1) & m] + l.c[2] * buf[(b - 2) & m] + l.c[3] * buf[(b - 3) & m];
            s *= dm.ganho;
            if (comVizinhos[k])
            {
                float v = 0.0f;
                for (int q = 0; q < numVizinhos; ++q)
                {
                    const int j = escrita - vizI[k][q];
                    v += dm.vizGanho[q] * (buf[j & m] + vizF[k][q] * (buf[(j - 1) & m] - buf[j & m]));
                }
                vizEstado[k] += dm.vizLp * (v - vizEstado[k]);
                vizEstado2[k] += dm.vizLp * (vizEstado[k] - vizEstado2[k]);
                s += vizEstado2[k];
            }
            for (int f = 0; f < numFiltrosMicro; ++f)
                s = corre (dm.filtros[f], zm[k][f], s);
            saida += dm.saida * s;
        }
        if (comSala)
        {
            float r = 0.0f;
            for (int s = 0; s < numSala; ++s)
                r += des.salaGanho[s] * buf[(escrita - salaI[s]) & m];
            salaEstado += des.salaLp * (r - salaEstado);
            saida += salaEstado;
        }
        dados[i] = saida * des.ganho;
        escrita = (escrita + 1) & m;
    }
}

// --- Caixa ---

void Caixa::escreve (const Desenho& d)
{
    float v[floatsDoDesenho];
    std::memcpy (v, &d, sizeof (Desenho));
    const auto s = sequencia.load (std::memory_order_relaxed);
    sequencia.store (s + 1, std::memory_order_relaxed);
    std::atomic_thread_fence (std::memory_order_release);
    for (int i = 0; i < floatsDoDesenho; ++i)
        valores[(size_t) i].store (v[i], std::memory_order_relaxed);
    sequencia.store (s + 2, std::memory_order_release);
}

bool Caixa::le (Desenho& d)
{
    const auto s1 = sequencia.load (std::memory_order_acquire);
    if ((s1 & 1u) != 0 || s1 == lida)
        return false;
    float v[floatsDoDesenho];
    for (int i = 0; i < floatsDoDesenho; ++i)
        v[i] = valores[(size_t) i].load (std::memory_order_relaxed);
    std::atomic_thread_fence (std::memory_order_acquire);
    if (sequencia.load (std::memory_order_relaxed) != s1)
        return false;
    std::memcpy (&d, v, sizeof (Desenho));
    lida = s1;
    return true;
}

// --- Coluna ---

void Coluna::prepara (double taxa, int maxBloco)
{
    for (auto& mo : motores)
        mo.prepara (taxa);
    outro.assign ((size_t) juce::jmax (1, maxBloco), 0.0f);
    fadeTotal = juce::jmax (1, (int) (0.025 * taxa));   // 25 ms
    fade = 0;
    frio = true;
    temPendente = false;
}

void Coluna::limpa()
{
    // Uma troca a meio acaba já no desenho novo; o que esperava entra logo.
    if (fade > 0)
        ativo = 1 - ativo;
    fade = 0;
    if (temPendente)
        motores[(size_t) ativo].aplica (pendente);
    temPendente = false;
    for (auto& mo : motores)
        mo.limpa();
    frio = true;
}

void Coluna::comeca (const Desenho& d)
{
    auto& novo = motores[(size_t) (1 - ativo)];
    novo.copiaEstadoDe (motores[(size_t) ativo]);
    novo.aplica (d);
    fade = fadeTotal;
}

void Coluna::processa (Caixa& caixa, float* dados, int n)
{
    if (Desenho novo; caixa.le (novo))
    {
        if (frio)
            motores[(size_t) ativo].aplica (novo);
        else if (fade > 0)
        {
            pendente = novo;
            temPendente = true;
        }
        else
            comeca (novo);
    }
    frio = false;
    if (fade == 0 && temPendente)
    {
        temPendente = false;
        comeca (pendente);
    }
    if (fade == 0)
    {
        motores[(size_t) ativo].processa (dados, n);
        return;
    }
    n = juce::jmin (n, (int) outro.size());
    std::copy (dados, dados + n, outro.data());
    motores[(size_t) ativo].processa (outro.data(), n);
    motores[(size_t) (1 - ativo)].processa (dados, n);
    for (int i = 0; i < n; ++i)
    {
        // Cosseno levantado: a soma dos ganhos é sempre 1.
        const int feito = fadeTotal - fade + i;
        const float t = feito >= fadeTotal ? 1.0f : (float) feito / (float) fadeTotal;
        const float g = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t);
        dados[i] = g * dados[i] + (1.0f - g) * outro[(size_t) i];
    }
    fade = juce::jmax (0, fade - n);
    if (fade == 0)
        ativo = 1 - ativo;
}
}
