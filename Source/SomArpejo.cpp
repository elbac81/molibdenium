#include "SomArpejo.h"
#include <cmath>

namespace arp
{
namespace
{
    constexpr double doisPi = juce::MathConstants<double>::twoPi;

    // PolyBLEP (V. Välimäki e A. Huovilainen, 2007): corrige as amostras à volta de um salto.
    float blep (double t, double dt)
    {
        if (t < dt)       { t /= dt;            return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }
    float ondaSerra (double f, double dt)    { return (float) (2.0 * f - 1.0) - blep (f, dt); }
    float ondaQuadrada (double f, double dt)
    {
        double f2 = f + 0.5;
        if (f2 >= 1.0)
            f2 -= 1.0;
        return (f < 0.5 ? 1.0f : -1.0f) + blep (f, dt) - blep (f2, dt);
    }
    void anda (double& f, double dt)
    {
        f += dt;
        if (f >= 1.0)
            f -= 1.0;
    }
    float coefDe (double segundos, double sr) { return (float) std::exp (-1.0 / (juce::jmax (1.0e-4, segundos) * sr)); }
    float branco (juce::uint32& s)
    {
        s = s * 1664525u + 1013904223u;
        return (float) (s >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }

    // A desafinação das 7 vozes do Pad (as razões medidas por A. Szabo no supersaw, à volta de 1),
    // e o peso de cada uma (a do meio mais forte).
    constexpr double desafinaPad[7] { -0.11002313, -0.06288439, -0.01952356, 0.0, 0.01991221, 0.06216538, 0.10745242 };
    constexpr float pesoPad[7] { 0.6f, 0.75f, 0.9f, 1.0f, 0.9f, 0.75f, 0.6f };
}

const SomArpejo::Receita& SomArpejo::receita (int s)
{
    //                         ataque decai  sust  largar filtro env  decaiF reso  chorus ganho
    static const Receita r[numSons] {
        /* pluck    */ { 0.0005f, 2.0f, 1.0f, 0.05f,  0.0f, 0.0f, 0.3f,  0.0f, 0.0f,  2.71f },
        /* quadrada */ { 0.002f,  0.3f, 0.55f, 0.05f, 2.0f, 2.5f, 0.25f, 0.25f, 0.0f, 1.16f },
        /* serra    */ { 0.002f,  0.35f, 0.5f, 0.06f, 2.5f, 3.0f, 0.3f,  0.2f, 0.25f, 1.76f },
        /* sino     */ { 0.001f,  1.4f, 0.0f, 0.4f,   0.0f, 0.0f, 0.5f,  0.0f, 0.35f, 0.71f },
        /* pad      */ { 0.12f,   0.8f, 0.8f, 0.45f,  3.0f, 1.0f, 0.8f,  0.1f, 0.8f,  1.76f },
        /* baixo    */ { 0.002f,  0.25f, 0.6f, 0.04f, 1.5f, 2.5f, 0.15f, 0.35f, 0.0f, 1.09f },
        /* órgão    */ { 0.004f,  0.2f, 1.0f, 0.03f,  0.0f, 0.0f, 0.3f,  0.0f, 0.6f,  1.60f },
        /* lead     */ { 0.003f,  0.4f, 0.7f, 0.08f,  3.0f, 2.0f, 0.35f, 0.45f, 0.3f, 1.67f },
    };
    return r[juce::jlimit (0, numSons - 1, s)];
}

void SomArpejo::prepare (double sampleRate)
{
    rate = sampleRate;
    for (auto& v : vozes)
        v.linha.assign ((size_t) (sampleRate / 20.0) + 8, 0.0f);   // até 20 Hz
    chorusLinha.assign ((size_t) (sampleRate * 0.03) + 4, 0.0f);
    chorusPasso = 0.45 / sampleRate;
    ajusta (som, tom);
    reset();
}

void SomArpejo::reset()
{
    for (auto& v : vozes)
    {
        v.ativa = false;
        v.s = {};
        std::fill (v.linha.begin(), v.linha.end(), 0.0f);
    }
    std::fill (chorusLinha.begin(), chorusLinha.end(), 0.0f);
    vozesAtivas = 0;
    restoChorus = 0;
    chorusAgora = receita (som).chorus;
}

void SomArpejo::larga()
{
    for (auto& v : vozes)
        if (v.ativa)
        {
            v.estado = 2;
            v.abafa = true;
        }
}

void SomArpejo::ajusta (int s, float t)
{
    som = juce::jlimit (0, numSons - 1, s);
    tom = juce::jlimit (0.0f, 10.0f, t);
    const auto& r = receita (som);
    cAtaque = (float) (1.0 / (juce::jmax (1.0e-4f, r.ataque) * rate));
    cDecai = coefDe (r.decaimento, rate);
    cLargar = coefDe (r.largar, rate);
    cAbafa = coefDe (0.03f, rate);
    cFiltroDecai = coefDe (r.filtroDecai, rate);
}

void SomArpejo::nota (int notaMidi, float ganho, int duracao)
{
    if (som == baixo)
        notaMidi -= 12;
    // Uma voz livre; sem nenhuma, a mais antiga (em rotação).
    int escolhida = -1;
    for (int k = 0; k < numVozes && escolhida < 0; ++k)
        if (! vozes[(size_t) ((proxima + k) % numVozes)].ativa)
            escolhida = (proxima + k) % numVozes;
    if (escolhida < 0)
        escolhida = proxima;
    proxima = (escolhida + 1) % numVozes;

    auto& v = vozes[(size_t) escolhida];
    const double hz = 440.0 * std::pow (2.0, (notaMidi - 69) / 12.0);
    v.nota = notaMidi;
    v.dt = juce::jmin (0.45, hz / rate);
    // Fases diferentes em cada voz do Pad (soam como osciladores livres), as outras a zero.
    for (size_t k = 0; k < v.fase.size(); ++k)
        v.fase[k] = som == pad ? std::fmod (0.137 * (double) (k * 7 + escolhida * 3), 1.0) : 0.0;
    v.faseMod = 0.0;
    v.ganho = ganho;
    v.segurar = juce::jmax (1, duracao);
    v.estado = 0;
    v.abafa = false;
    v.env = 0.0f;
    v.envFiltro = 1.0f;
    v.contaCoef = 0;
    if (! v.ativa)
        v.s = {};
    // As notas alternam entre a esquerda e a direita (o mono fica igual: (E + D) / 2 = a voz).
    const float p = (ladoAlterna++ & 1) ? 0.3f : -0.3f;
    v.panE = 1.0f - p;
    v.panD = 1.0f + p;

    if (som == pluck)
    {
        // Karplus-Strong: a linha cheia de ruído filtrado pelo Tom; o filtro do laço também pelo Tom.
        const float brilho = 0.15f + 0.085f * tom;   // 0,15 a 1
        v.brilhoKs = 0.25f + 0.07f * tom;           // o filtro do laço (0,25 a 0,95)
        const double periodo = rate / hz;
        // O atraso do filtro de um polo nas frequências baixas: (1 - c) / c amostras.
        v.atraso = (float) juce::jlimit (2.0, (double) v.linha.size() - 3.0, periodo - (1.0 - v.brilhoKs) / v.brilhoKs);
        v.perdaKs = (float) std::pow (0.001, 1.0 / (2.5 * hz));   // ~2,5 s até -60 dB
        v.ruido = 22222u + (juce::uint32) escolhida * 7919u + (juce::uint32) notaMidi;
        float y = 0.0f;
        const int n = juce::jmin ((int) v.linha.size(), (int) std::ceil (periodo) + 2);
        std::fill (v.linha.begin(), v.linha.end(), 0.0f);
        for (int i = 0; i < n; ++i)
        {
            y += brilho * (branco (v.ruido) - y);
            v.linha[(size_t) i] = y;
        }
        v.escreve = n;
        v.lpKs = 0.0f;
    }
    if (! v.ativa)
        ++vozesAtivas;
    v.ativa = true;
}

float SomArpejo::filtra (Voz& v, float x, float k)
{
    // Ladder de 4 polos, TPT/ZDF (V. Zavalishin): a realimentação resolve-se sem atraso de uma amostra;
    // a saturação à entrada dá o carácter e segura a ressonância.
    const float G = v.G, g1 = 1.0f / (1.0f + v.g);
    const float S = (G * G * G * v.s[0] + G * G * v.s[1] + G * v.s[2] + v.s[3]) * g1;
    float u = (x - k * S) / (1.0f + k * G * G * G * G);
    u = std::tanh (u);
    for (auto& s : v.s)
    {
        const float vv = (u - s) * G;
        const float y = vv + s;
        s = y + vv;
        u = y;
    }
    return u * (1.0f + 0.5f * k);
}

float SomArpejo::tocaVoz (Voz& v)
{
    const auto& r = receita (som);
    // Envelope do volume.
    if (v.estado == 0)
    {
        v.env += cAtaque;
        if (v.env >= 1.0f)
        {
            v.env = 1.0f;
            v.estado = 1;
        }
    }
    else if (v.estado == 1)
        v.env = r.sustentacao + (v.env - r.sustentacao) * cDecai;
    else
        v.env *= v.abafa ? cAbafa : cLargar;
    if (v.estado < 2 && --v.segurar <= 0)
        v.estado = 2;
    v.envFiltro *= cFiltroDecai;

    const double dt = v.dt;
    float x = 0.0f;
    switch (som)
    {
        case pluck:
        {
            const int n = (int) v.linha.size();
            float ler = (float) v.escreve - v.atraso;
            while (ler < 0.0f)
                ler += (float) n;
            const int i0 = (int) ler;
            const float fr = ler - (float) i0;
            const float a = v.linha[(size_t) (i0 % n)], b = v.linha[(size_t) ((i0 + 1) % n)];
            x = a + fr * (b - a);
            v.lpKs += v.brilhoKs * (x - v.lpKs);
            // Ao largar, a corda abafa depressa.
            const float perda = v.estado == 2 ? v.perdaKs * 0.995f : v.perdaKs;
            v.linha[(size_t) (v.escreve % n)] = v.lpKs * perda;
            v.escreve = (v.escreve + 1) % n;
            break;
        }
        case quadrada:
            x = 0.5f * ondaQuadrada (v.fase[0], dt);
            anda (v.fase[0], dt);
            break;
        case serra:
        {
            const double d1 = dt * 1.0040524, d2 = dt / 1.0040524;   // +-7 cents
            x = 0.4f * (ondaSerra (v.fase[0], d1) + ondaSerra (v.fase[1], d2));
            anda (v.fase[0], d1);
            anda (v.fase[1], d2);
            break;
        }
        case sino:
        {
            // FM de 2 operadores (razão 3,5): o índice desce com o envelope do filtro (o brilho apaga-se).
            const float indice = (0.8f + 0.25f * tom) * v.envFiltro;
            x = 0.7f * (float) std::sin (doisPi * v.fase[0] + indice * std::sin (doisPi * v.faseMod))
              + 0.2f * (float) std::sin (doisPi * v.fase[1]);
            anda (v.fase[0], dt);
            anda (v.fase[1], dt * 2.0);
            anda (v.faseMod, juce::jmin (0.45, dt * 3.5));
            break;
        }
        case pad:
        {
            for (int k = 0; k < 7; ++k)
            {
                const double dk = dt * (1.0 + 0.12 * desafinaPad[k]);
                x += pesoPad[k] * ondaSerra (v.fase[(size_t) k], dk);
                anda (v.fase[(size_t) k], dk);
            }
            x *= 0.2f;
            break;
        }
        case baixo:
            x = 0.45f * ondaQuadrada (v.fase[0], dt) + 0.35f * ondaQuadrada (v.fase[1], dt * 0.5);
            anda (v.fase[0], dt);
            anda (v.fase[1], dt * 0.5);
            break;
        case orgao:
        {
            // Registos de órgão: 16', 8', 5 1/3', 4' e 2'.
            static constexpr double razao[5] { 0.5, 1.0, 1.5, 2.0, 4.0 };
            static constexpr float peso[5] { 0.6f, 1.0f, 0.45f, 0.5f, 0.25f };
            for (int k = 0; k < 5; ++k)
            {
                const double dk = dt * razao[k];
                if (dk < 0.45)
                    x += peso[k] * (float) std::sin (doisPi * v.fase[(size_t) k]);
                anda (v.fase[(size_t) k], juce::jmin (0.45, dk));
            }
            x *= 0.3f;
            // O Tom: menos registos agudos com o Tom baixo.
            break;
        }
        default:   // lead
        {
            const double d1 = dt * 1.0028922, d2 = dt / 1.0028922;   // +-5 cents
            x = 0.35f * (ondaSerra (v.fase[0], d1) + ondaSerra (v.fase[1], d2)) + 0.2f * ondaQuadrada (v.fase[2], dt * 0.5);
            anda (v.fase[0], d1);
            anda (v.fase[1], d2);
            anda (v.fase[2], dt * 0.5);
            break;
        }
    }

    if (r.filtroNota > 0.0f)
    {
        if (--v.contaCoef <= 0)
        {
            v.contaCoef = 16;
            const double hz = v.dt * rate;
            const double fc = juce::jlimit (30.0, rate * 0.45,
                hz * r.filtroNota * std::pow (2.0, (tom - 5.0f) * 0.5f + r.filtroEnv * v.envFiltro));
            v.g = (float) std::tan (juce::MathConstants<double>::pi * fc / rate);
            v.G = v.g / (1.0f + v.g);
        }
        x = filtra (v, x, 3.6f * r.ressonancia);
    }
    else if (som == orgao || som == sino)
    {
        // Sem filtro de envelope: o Tom é um passa-baixo fixo de um polo (como o «Tom» de antes).
        const float c = 1.0f - (float) std::exp (-doisPi * 300.0 * std::pow (40.0, tom / 10.0) / rate);
        v.s[0] += c * (x - v.s[0]);
        x = v.s[0];
    }

    if (v.estado == 2 && v.env < 1.0e-4f)
    {
        v.ativa = false;
        --vozesAtivas;
    }
    return x * v.env * v.ganho * r.ganho;
}

void SomArpejo::tick (float& l, float& r)
{
    l = r = 0.0f;
    if (vozesAtivas > 0)
        for (auto& v : vozes)
            if (v.ativa)
            {
                const float x = tocaVoz (v);
                l += x * v.panE;
                r += x * v.panD;
            }

    // Chorus de conjunto: duas linhas moduladas em oposição, uma para cada lado.
    const float alvo = receita (som).chorus;
    chorusAgora += 0.0005f * (alvo - chorusAgora);
    if (vozesAtivas > 0)
        restoChorus = (int) chorusLinha.size();
    else if (restoChorus > 0)
        --restoChorus;
    if (chorusAgora < 1.0e-3f || chorusLinha.empty())
        return;
    const int n = (int) chorusLinha.size();
    chorusLinha[(size_t) chorusPos] = 0.5f * (l + r);
    chorusFase += chorusPasso;
    if (chorusFase >= 1.0)
        chorusFase -= 1.0;
    const float lfo = (float) std::sin (doisPi * chorusFase);
    auto le = [&] (float ms)
    {
        float p = (float) chorusPos - ms * 0.001f * (float) rate;
        while (p < 0.0f)
            p += (float) n;
        const int i0 = (int) p;
        const float fr = p - (float) i0;
        const float a = chorusLinha[(size_t) (i0 % n)], b = chorusLinha[(size_t) ((i0 + 1) % n)];
        return a + fr * (b - a);
    };
    const float c1 = le (7.0f + 2.5f * lfo), c2 = le (7.0f - 2.5f * lfo);
    chorusPos = (chorusPos + 1) % n;
    l = l * (1.0f - 0.3f * chorusAgora) + 0.7f * chorusAgora * c1;
    r = r * (1.0f - 0.3f * chorusAgora) + 0.7f * chorusAgora * c2;
}
}
