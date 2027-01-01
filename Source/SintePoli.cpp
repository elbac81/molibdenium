#include "SintePoli.h"

namespace synth
{
namespace
{
    constexpr float piF = juce::MathConstants<float>::pi;
    float canto (double t, double dt)   // o canto do PolyBLEP
    {
        if (t < dt)
        {
            const float x = (float) (t / dt);
            return x + x - x * x - 1.0f;
        }
        if (t > 1.0 - dt)
        {
            const float x = (float) ((t - 1.0) / dt);
            return x * x + x + x + 1.0f;
        }
        return 0.0f;
    }
    float serra (double t, double dt) { return (float) (2.0 * t - 1.0) - canto (t, dt); }
    void anda (double& f, double dt)
    {
        f += dt;
        if (f >= 1.0)
            f -= 1.0;
    }
    // sin (2 pi fase), por um polinómio (erro abaixo de -80 dB): há dezenas por amostra.
    float seno (double fase)
    {
        float x = (float) (fase - std::floor (fase)) - 0.5f;   // -0,5 a 0,5: -sin (2 pi x)
        if (x > 0.25f)
            x = 0.5f - x;
        else if (x < -0.25f)
            x = -0.5f - x;
        const float y = 2.0f * piF * x, y2 = y * y;
        return -y * (1.0f - y2 * (0.16666667f - y2 * (0.0083333333f - y2 * 0.00019300f)));
    }
    // A tangente hiperbólica, por uma fração (certa a 2 % até 3, e 1 daí para cima).
    float dobra (float x)
    {
        x = juce::jlimit (-3.0f, 3.0f, x);
        return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
    }
    // As mesmas, sem saltos nem divisões, para o compilador as fazer quatro de cada vez.
    float senoF (float fase)   // fase >= 0
    {
        const float x = fase - (float) (int) fase - 0.5f, y = 0.25f - std::abs (std::abs (x) - 0.25f), z = 2.0f * piF * (x < 0.0f ? -y : y), z2 = z * z;
        return -z * (1.0f - z2 * (0.16666667f - z2 * (0.0083333333f - z2 * 0.00019300f)));
    }
    float dobraF (float x)   // x - 4/27 x^3, até 1,5: sobe até 1 e fica
    {
        x = juce::jlimit (-1.5f, 1.5f, x);
        return x * (1.0f - 0.14814815f * x * x);
    }
    constexpr int fatia = 16;
    // n amostras de uma serra com PolyBLEP, a partir da fase f; devolve a fase seguinte.
    // (as contas são sempre das 16, para o compilador as fazer quatro a quatro; só contam as n primeiras)
    float serraF (float f, float dt, int n, float* y)
    {
        const float inv = 1.0f / dt;
        float t[fatia];
        for (int i = 0; i < fatia; ++i)
        {
            const float v = f + dt * (float) (i + 1);
            t[i] = v - (float) (int) v;
        }
        for (int i = 0; i < fatia; ++i)
        {
            const float m1 = juce::jmax (0.0f, 1.0f - t[i] * inv), m2 = juce::jmax (0.0f, 1.0f - (1.0f - t[i]) * inv);
            y[i] = 2.0f * t[i] - 1.0f + m1 * m1 - m2 * m2;
        }
        return t[n - 1];
    }
    // O filtro de estado: a passa-banda (com ganho 1 no centro) e a passa-alto.
    float estado (float* s, float x, float g, float k, bool alto)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k)), v3 = x - s[1], v1 = a1 * s[0] + g * a1 * v3, v2 = s[1] + g * v1;
        s[0] = 2.0f * v1 - s[0];
        s[1] = 2.0f * v2 - s[1];
        return alto ? x - k * v1 - v2 : k * v1;
    }
    // As vogais (os três primeiros formantes, em Hz, e o volume de cada um): a, é, i, ó, u.
    constexpr float vogais[5][3] { { 730.0f, 1090.0f, 2440.0f }, { 530.0f, 1840.0f, 2480.0f }, { 300.0f, 2200.0f, 2900.0f }, { 570.0f, 840.0f, 2410.0f }, { 320.0f, 870.0f, 2240.0f } };
    constexpr float volumes[5][3] { { 1.0f, 0.55f, 0.16f }, { 1.0f, 0.40f, 0.20f }, { 1.0f, 0.28f, 0.22f }, { 1.0f, 0.45f, 0.10f }, { 1.0f, 0.22f, 0.07f } };
    // Os registos do órgão: 16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'.
    constexpr float pes[9] { 0.5f, 1.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 8.0f };
    constexpr float registos[4][9] { { 0.9f, 0.8f, 1.0f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.12f },     // jazz
                                     { 0.8f, 0.6f, 1.0f, 0.9f, 0.6f, 0.7f, 0.35f, 0.4f, 0.6f },       // cheio
                                     { 0.6f, 0.0f, 1.0f, 0.9f, 0.35f, 0.75f, 0.12f, 0.3f, 0.5f },     // igreja
                                     { 0.0f, 0.0f, 1.0f, 0.35f, 0.0f, 0.15f, 0.0f, 0.0f, 0.0f } };    // flautas
    // Por degrau de poupança: os osciladores por camada e as vozes (nunca menos de seis: uma por corda).
    constexpr int tetoUni[3] { 7, 3, 2 }, vozesQueCabem[3] { 8, 7, 6 };
    constexpr const char* categorias[SintePoli::numCategorias] { "Pads", "Cordas", "Teclas", "Sinos", "Leads", "Metais", "Baixos" };
}

const std::vector<SintePoli::Receita>& SintePoli::receitas()
{
    using C = Camada;
    static const std::vector<Receita> lista = []
    {
        std::vector<Receita> l;
        auto junta = [&l] (const char* nome, int categoria, float ganho) -> Receita& { l.push_back ({}); auto& r = l.back(); r.nome = nome; r.categoria = categoria; r.ganho = ganho; return r; };
        // As camadas de partida; cada som muda o que precisa.
        auto serrasDe = [] (int uni, float abre, float corte, float env, float a, float d, float s, float r) { C c; c.osc = serras; c.uni = uni; c.abre = abre; c.corte = corte; c.env = env; c.a = a; c.d = d; c.s = s; c.r = r; return c; };
        auto pulsoDe = [&] (int uni, float abre, float largura, float anda_, float corte, float env, float a, float d, float s, float r) { C c = serrasDe (uni, abre, corte, env, a, d, s, r); c.osc = pulso; c.p1 = largura; c.p2 = anda_; return c; };
        auto fmDe = [] (float razao, float indice, float queda, float a, float d, float s, float r) { C c; c.osc = fm2; c.p1 = razao; c.p2 = indice; c.p3 = queda; c.a = a; c.d = d; c.s = s; c.r = r; c.filtro = aberto; c.vel = 0.5f; return c; };
        auto cordaDe = [] (float brilho, float dura, float r) { C c; c.osc = corda; c.p1 = brilho; c.p2 = dura; c.a = 0.001f; c.d = 8.0f; c.s = 0.9f; c.r = r; c.filtro = aberto; c.vel = 0.6f; return c; };

        // --- Pads ---
        {
            auto& r = junta ("Vapor", 0, 0.36f);
            r.a = pulsoDe (2, 9.0f, 0.5f, 0.32f, 950.0f, 1.8f, 0.05f, 2.0f, 0.85f, 0.9f);
            r.a.sub = 0.35f; r.a.reso = 0.28f; r.a.fa = 0.05f; r.a.fd = 1.4f; r.a.fs = 0.35f; r.a.lfoHz = 0.35f; r.a.lfoFiltro = 0.25f; r.a.lfoEntra = 0.1f;
            r.b = serrasDe (3, 12.0f, 1500.0f, 0.8f, 0.25f, 2.0f, 0.9f, 1.1f); r.b.nivel = 0.55f;
            r.chorus = 0.85f; r.espaco = 0.40f; r.satura = 0.15f;
        }
        {
            auto& r = junta ("Aurora", 0, 0.50f);
            r.a = serrasDe (7, 22.0f, 1700.0f, 1.0f, 0.35f, 2.5f, 0.9f, 1.6f); r.a.fa = 0.9f; r.a.fd = 3.0f; r.a.fs = 0.6f; r.a.lfoHz = 0.13f; r.a.lfoFiltro = 0.4f; r.a.lfoEntra = 0.1f;
            r.b = fmDe (3.0f, 1.1f, 1.2f, 0.25f, 3.0f, 0.4f, 2.0f); r.b.semitons = 12.0f; r.b.nivel = 0.28f;
            r.conjunto = 0.5f; r.espaco = 0.65f; r.tamanho = 0.91f; r.eco = 0.18f; r.ecoS = 0.42f;
        }
        {
            auto& r = junta ("Veludo", 0, 0.45f);
            r.a = serrasDe (3, 10.0f, 520.0f, 0.9f, 0.18f, 2.0f, 0.9f, 1.0f); r.a.fa = 0.3f; r.a.fd = 2.0f; r.a.fs = 0.5f; r.a.reso = 0.12f; r.a.forca = 1.4f; r.a.sub = 0.3f;
            r.b.osc = triangulo; r.b.nivel = 0.6f; r.b.a = 0.15f; r.b.s = 0.95f; r.b.r = 1.0f; r.b.filtro = aberto; r.b.semitons = 12.0f; r.b.uni = 2; r.b.abre = 6.0f; r.b.nivel = 0.22f;
            r.conjunto = 0.6f; r.espaco = 0.40f; r.satura = 0.25f;
        }
        {
            auto& r = junta ("Vidro", 0, 0.38f);
            r.a = fmDe (2.0f, 0.9f, 3.0f, 0.22f, 3.0f, 0.75f, 1.6f); r.a.uni = 2; r.a.abre = 9.0f; r.a.lfoHz = 0.21f; r.a.lfoVolume = 0.12f;
            r.b = pulsoDe (2, 7.0f, 0.25f, 0.18f, 3200.0f, 0.4f, 0.5f, 3.0f, 0.8f, 1.6f); r.b.nivel = 0.32f; r.b.filtro = banda; r.b.reso = 0.35f;
            r.chorus = 0.7f; r.espaco = 0.6f; r.tamanho = 0.90f;
        }
        {
            auto& r = junta ("Coro", 0, 0.63f);
            r.a.osc = voz; r.a.uni = 4; r.a.abre = 13.0f; r.a.p1 = 3.0f; r.a.p2 = 0.0f; r.a.a = 0.14f; r.a.d = 2.0f; r.a.s = 0.95f; r.a.r = 0.7f; r.a.lfoTom = 9.0f; r.a.lfoEntra = 0.5f; r.a.ruido = 0.05f; r.a.filtro = aberto;
            r.b.osc = voz; r.b.uni = 3; r.b.abre = 9.0f; r.b.p1 = 4.0f; r.b.p2 = 4.0f; r.b.semitons = 12.0f; r.b.nivel = 0.35f; r.b.a = 0.3f; r.b.s = 0.9f; r.b.r = 0.9f; r.b.lfoTom = 7.0f; r.b.lfoHz = 4.7f; r.b.filtro = aberto;
            r.conjunto = 0.45f; r.espaco = 0.6f; r.tamanho = 0.90f;
        }
        {
            auto& r = junta ("Nebulosa", 0, 0.64f);
            r.a = serrasDe (5, 26.0f, 800.0f, 1.6f, 0.7f, 4.0f, 0.9f, 2.2f); r.a.fa = 2.2f; r.a.fd = 4.0f; r.a.fs = 0.5f; r.a.reso = 0.35f; r.a.lfoHz = 0.09f; r.a.lfoFiltro = 0.7f; r.a.lfoEntra = 0.1f;
            r.b.osc = sopro; r.b.nivel = 0.25f; r.b.a = 1.0f; r.b.s = 0.8f; r.b.r = 2.0f; r.b.filtro = banda; r.b.corte = 1400.0f; r.b.segue = 1.0f; r.b.reso = 0.85f;
            r.phaser = 0.75f; r.espaco = 0.75f; r.tamanho = 0.93f; r.eco = 0.22f; r.ecoS = 0.5f;
        }
        {
            auto& r = junta ("Catedral", 0, 0.58f);
            r.a.osc = orgao; r.a.p1 = 3.0f; r.a.a = 0.12f; r.a.s = 1.0f; r.a.r = 0.8f; r.a.filtro = aberto; r.a.vel = 0.1f; r.a.uni = 1;
            r.b.osc = voz; r.b.uni = 4; r.b.abre = 12.0f; r.b.p1 = 0.0f; r.b.p2 = 3.0f; r.b.nivel = 0.6f; r.b.a = 0.4f; r.b.s = 0.95f; r.b.r = 1.4f; r.b.lfoTom = 6.0f; r.b.filtro = aberto;
            r.conjunto = 0.3f; r.espaco = 0.9f; r.tamanho = 0.945f;
        }
        {
            auto& r = junta ("Marés", 0, 0.53f);
            r.a = serrasDe (4, 16.0f, 600.0f, 0.6f, 0.12f, 3.0f, 0.95f, 1.2f); r.a.reso = 0.45f; r.a.lfoHz = 0.42f; r.a.lfoFiltro = 1.5f; r.a.lfoEntra = 0.05f;
            r.b = pulsoDe (2, 11.0f, 0.4f, 0.2f, 1800.0f, 0.3f, 0.3f, 3.0f, 0.9f, 1.2f); r.b.nivel = 0.35f; r.b.semitons = 12.0f; r.b.lfoHz = 0.42f; r.b.lfoVolume = 0.5f; r.b.lfoEntra = 0.05f;
            r.chorus = 0.6f; r.espaco = 0.55f; r.eco = 0.2f; r.ecoS = 0.375f;
        }
        // --- Cordas ---
        {
            auto& r = junta ("Orquestra", 1, 0.51f);
            r.a = serrasDe (6, 15.0f, 2600.0f, 0.5f, 0.13f, 2.0f, 0.92f, 0.45f); r.a.fa = 0.2f; r.a.fd = 2.0f; r.a.fs = 0.6f; r.a.lfoTom = 9.0f; r.a.lfoHz = 5.4f; r.a.lfoEntra = 0.5f; r.a.ruido = 0.012f; r.a.velFiltro = 1.0f;
            r.b = serrasDe (3, 9.0f, 1500.0f, 0.4f, 0.20f, 2.0f, 0.9f, 0.6f); r.b.semitons = -12.0f; r.b.nivel = 0.35f; r.b.lfoTom = 6.0f; r.b.lfoHz = 4.8f;
            r.conjunto = 0.55f; r.espaco = 0.5f; r.tamanho = 0.88f;
        }
        {
            auto& r = junta ("Câmara", 1, 0.51f);
            r.a = serrasDe (3, 8.0f, 3200.0f, 0.7f, 0.045f, 1.5f, 0.85f, 0.22f); r.a.fa = 0.05f; r.a.fd = 0.8f; r.a.fs = 0.5f; r.a.lfoTom = 12.0f; r.a.lfoHz = 5.8f; r.a.lfoEntra = 0.35f; r.a.ruido = 0.02f; r.a.velFiltro = 1.2f; r.a.reso = 0.05f;
            r.conjunto = 0.25f; r.espaco = 0.32f; r.tamanho = 0.80f;
        }
        {
            auto& r = junta ("Máquina de cordas", 1, 0.40f);
            r.a = serrasDe (1, 0.0f, 5200.0f, 0.0f, 0.07f, 2.0f, 1.0f, 0.55f); r.a.vel = 0.1f; r.a.velFiltro = 0.1f; r.a.segue = 0.2f;
            r.b = serrasDe (1, 0.0f, 6500.0f, 0.0f, 0.07f, 2.0f, 1.0f, 0.55f); r.b.semitons = 12.0f; r.b.nivel = 0.7f; r.b.vel = 0.1f; r.b.segue = 0.2f;
            r.conjunto = 1.0f; r.phaser = 0.35f; r.espaco = 0.3f;
        }
        {
            auto& r = junta ("Arcos escuros", 1, 0.54f);
            r.a = serrasDe (5, 12.0f, 850.0f, 0.7f, 0.25f, 2.0f, 0.95f, 0.8f); r.a.fa = 0.5f; r.a.fd = 3.0f; r.a.fs = 0.7f; r.a.lfoTom = 7.0f; r.a.lfoHz = 4.9f; r.a.forca = 1.2f;
            r.b = serrasDe (2, 6.0f, 500.0f, 0.4f, 0.35f, 2.0f, 0.95f, 0.9f); r.b.semitons = -12.0f; r.b.nivel = 0.5f;
            r.conjunto = 0.4f; r.espaco = 0.6f; r.tamanho = 0.90f;
        }
        {
            auto& r = junta ("Pizzicato", 1, 1.39f);
            r.a = cordaDe (0.35f, 0.5f, 0.25f); r.a.uni = 1;
            r.b = serrasDe (3, 9.0f, 900.0f, 2.2f, 0.003f, 0.22f, 0.0f, 0.15f); r.b.nivel = 0.45f; r.b.fd = 0.09f; r.b.fs = 0.0f;
            r.espaco = 0.45f; r.tamanho = 0.86f;
        }
        {
            auto& r = junta ("Harpa", 1, 0.84f);
            r.a = cordaDe (0.55f, 2.6f, 1.4f);
            r.b.osc = ondaSeno; r.b.nivel = 0.25f; r.b.a = 0.002f; r.b.d = 0.9f; r.b.s = 0.0f; r.b.r = 0.6f; r.b.filtro = aberto; r.b.semitons = 12.0f;
            r.espaco = 0.55f; r.tamanho = 0.89f;
        }
        // --- Teclas ---
        {
            auto& r = junta ("Piano elétrico", 2, 0.39f);
            r.a = fmDe (1.0f, 0.75f, 0.9f, 0.001f, 3.2f, 0.12f, 0.35f); r.a.velFiltro = 1.3f; r.a.lfoVolume = 0.0f;
            r.b = fmDe (14.0f, 0.55f, 0.06f, 0.001f, 0.35f, 0.0f, 0.2f); r.b.nivel = 0.14f; r.b.velFiltro = 1.5f;   // o martelo na haste
            r.chorus = 0.3f; r.espaco = 0.25f; r.satura = 0.45f; r.tamanho = 0.80f;
        }
        {
            auto& r = junta ("Piano digital", 2, 0.54f);
            r.a = fmDe (1.0f, 0.5f, 1.4f, 0.001f, 2.8f, 0.12f, 0.5f); r.a.uni = 2; r.a.abre = 5.0f;
            r.b.osc = fm4; r.b.p1 = 14.0f; r.b.p2 = 0.9f; r.b.p3 = 0.45f; r.b.a = 0.001f; r.b.d = 1.3f; r.b.s = 0.05f; r.b.r = 0.4f; r.b.nivel = 0.45f; r.b.filtro = aberto; r.b.vel = 0.6f; r.b.velFiltro = 1.2f;
            r.chorus = 0.75f; r.espaco = 0.35f;
        }
        {
            auto& r = junta ("Clavinete", 2, 0.65f);
            r.a = pulsoDe (1, 0.0f, 0.18f, 0.0f, 1900.0f, 2.0f, 0.001f, 1.1f, 0.05f, 0.06f); r.a.fd = 0.16f; r.a.fs = 0.15f; r.a.reso = 0.35f; r.a.velFiltro = 1.6f; r.a.segue = 0.4f; r.a.forca = 1.5f;
            r.b = cordaDe (0.9f, 0.9f, 0.06f); r.b.nivel = 0.5f;
            r.satura = 0.35f; r.espaco = 0.12f; r.tamanho = 0.75f;
        }
        {
            auto& r = junta ("Órgão de jazz", 2, 0.43f);
            r.a.osc = orgao; r.a.p1 = 0.0f; r.a.a = 0.004f; r.a.d = 0.3f; r.a.s = 1.0f; r.a.r = 0.05f; r.a.filtro = aberto; r.a.vel = 0.1f; r.a.ruido = 0.0f;
            r.b.osc = ondaSeno; r.b.semitons = 24.0f; r.b.nivel = 0.35f; r.b.a = 0.001f; r.b.d = 0.18f; r.b.s = 0.0f; r.b.r = 0.05f; r.b.filtro = aberto; r.b.vel = 0.1f;   // a percussão
            r.rotor = 0.8f; r.satura = 0.35f; r.espaco = 0.22f;
        }
        {
            auto& r = junta ("Órgão de rock", 2, 0.28f);
            r.a.osc = orgao; r.a.p1 = 1.0f; r.a.a = 0.004f; r.a.s = 1.0f; r.a.r = 0.05f; r.a.filtro = aberto; r.a.vel = 0.1f;
            r.rotor = 1.0f; r.satura = 1.0f; r.espaco = 0.22f;
        }
        {
            auto& r = junta ("Órgão de igreja", 2, 0.28f);
            r.a.osc = orgao; r.a.p1 = 2.0f; r.a.a = 0.05f; r.a.s = 1.0f; r.a.r = 0.22f; r.a.filtro = aberto; r.a.vel = 0.0f; r.a.ruido = 0.02f;
            r.b.osc = orgao; r.b.p1 = 2.0f; r.b.semitons = 0.06f; r.b.nivel = 0.7f; r.b.a = 0.07f; r.b.s = 1.0f; r.b.r = 0.25f; r.b.filtro = aberto; r.b.vel = 0.0f;
            r.espaco = 0.95f; r.tamanho = 0.945f;
        }
        {
            auto& r = junta ("Cravo", 2, 1.18f);
            r.a = cordaDe (0.97f, 1.6f, 0.12f);
            r.b = cordaDe (0.97f, 1.1f, 0.12f); r.b.semitons = 12.0f; r.b.nivel = 0.5f;
            r.espaco = 0.3f; r.tamanho = 0.82f;
        }
        {
            auto& r = junta ("Polissíntese", 2, 0.57f);
            r.a = serrasDe (2, 10.0f, 1100.0f, 2.6f, 0.002f, 1.2f, 0.55f, 0.35f); r.a.fd = 0.35f; r.a.fs = 0.2f; r.a.reso = 0.25f; r.a.velFiltro = 1.2f; r.a.forca = 1.2f;
            r.b = pulsoDe (2, 8.0f, 0.45f, 0.15f, 1400.0f, 2.0f, 0.002f, 0.8f, 0.4f, 0.35f); r.b.semitons = -12.0f; r.b.nivel = 0.5f; r.b.fd = 0.25f;
            r.chorus = 0.8f; r.espaco = 0.28f; r.satura = 0.2f;
        }
        // --- Sinos ---
        {
            auto& r = junta ("Cristal", 3, 0.36f);
            r.a = fmDe (7.0f, 0.6f, 0.5f, 0.002f, 2.6f, 0.15f, 1.6f); r.a.semitons = 12.0f;
            r.b = serrasDe (4, 14.0f, 2600.0f, 0.2f, 0.35f, 2.0f, 0.8f, 1.6f); r.b.nivel = 0.16f;
            r.conjunto = 0.5f; r.espaco = 0.65f; r.tamanho = 0.91f; r.eco = 0.2f; r.ecoS = 0.31f;
        }
        {
            auto& r = junta ("Sinos", 3, 0.25f);
            r.a = fmDe (3.5f, 1.7f, 2.2f, 0.001f, 4.5f, 0.0f, 2.5f);
            r.b = fmDe (1.41f, 1.0f, 1.4f, 0.001f, 3.0f, 0.0f, 2.0f); r.b.semitons = 12.0f; r.b.nivel = 0.4f;
            r.espaco = 0.7f; r.tamanho = 0.92f;
        }
        {
            auto& r = junta ("Caixa de música", 3, 0.43f);
            r.a = fmDe (5.4f, 0.55f, 0.12f, 0.001f, 1.3f, 0.0f, 0.9f); r.a.semitons = 24.0f;
            r.b.osc = ondaSeno; r.b.semitons = 12.0f; r.b.nivel = 0.4f; r.b.a = 0.001f; r.b.d = 1.1f; r.b.s = 0.0f; r.b.r = 0.8f; r.b.filtro = aberto;
            r.espaco = 0.5f; r.tamanho = 0.86f;
        }
        {
            auto& r = junta ("Vibrafone", 3, 0.61f);
            r.a = fmDe (4.0f, 0.45f, 0.18f, 0.001f, 3.6f, 0.0f, 0.9f); r.a.semitons = 12.0f; r.a.lfoHz = 4.6f; r.a.lfoVolume = 0.5f; r.a.lfoEntra = 0.02f;
            r.espaco = 0.4f; r.tamanho = 0.86f;
        }
        {
            auto& r = junta ("Kalimba", 3, 0.62f);
            r.a = fmDe (6.2f, 0.5f, 0.05f, 0.001f, 0.8f, 0.0f, 0.4f); r.a.semitons = 12.0f;
            r.b = cordaDe (0.25f, 0.6f, 0.3f); r.b.nivel = 0.5f; r.b.semitons = 12.0f;
            r.espaco = 0.32f; r.eco = 0.18f; r.ecoS = 0.28f;
        }
        {
            auto& r = junta ("Constelação", 3, 0.36f);
            r.a = fmDe (2.0f, 1.3f, 0.7f, 0.001f, 1.6f, 0.1f, 1.4f); r.a.semitons = 12.0f; r.a.uni = 2; r.a.abre = 8.0f;
            r.b = serrasDe (6, 24.0f, 1300.0f, 0.8f, 0.5f, 3.0f, 0.9f, 2.0f); r.b.nivel = 0.38f; r.b.fa = 1.0f;
            r.eco = 0.42f; r.ecoS = 0.375f; r.espaco = 0.7f; r.tamanho = 0.92f;
        }
        // --- Leads ---
        {
            auto& r = junta ("Lead clássico", 4, 0.50f);
            r.a = serrasDe (2, 7.0f, 1500.0f, 1.8f, 0.004f, 1.0f, 0.95f, 0.14f); r.a.fd = 0.5f; r.a.fs = 0.45f; r.a.reso = 0.32f; r.a.forca = 1.8f; r.a.lfoTom = 11.0f; r.a.lfoEntra = 0.5f; r.a.sub = 0.2f; r.a.largo = 0.3f;
            r.b = pulsoDe (1, 0.0f, 0.5f, 0.1f, 1800.0f, 1.5f, 0.004f, 1.0f, 0.95f, 0.14f); r.b.nivel = 0.45f; r.b.lfoTom = 11.0f; r.b.semitons = 0.05f;
            r.quais = 2; r.desliza = 0.04f; r.eco = 0.2f; r.ecoS = 0.33f; r.espaco = 0.28f; r.satura = 0.35f;
        }
        {
            auto& r = junta ("Lead de sync", 4, 0.44f);
            r.a.osc = sync; r.a.p1 = 1.6f; r.a.p2 = 2.6f; r.a.a = 0.003f; r.a.s = 0.95f; r.a.r = 0.12f; r.a.corte = 5200.0f; r.a.fd = 0.7f; r.a.fs = 0.25f; r.a.forca = 1.3f; r.a.lfoTom = 9.0f; r.a.velFiltro = 1.0f; r.a.uni = 1;
            r.b = serrasDe (2, 9.0f, 2200.0f, 0.8f, 0.004f, 1.0f, 0.9f, 0.12f); r.b.nivel = 0.4f; r.b.lfoTom = 9.0f;
            r.quais = 2; r.desliza = 0.03f; r.satura = 0.6f; r.eco = 0.22f; r.ecoS = 0.29f; r.espaco = 0.25f;
        }
        {
            auto& r = junta ("Muralha", 4, 0.32f);
            r.a = serrasDe (7, 34.0f, 5600.0f, 0.8f, 0.006f, 2.0f, 0.95f, 0.35f); r.a.sub = 0.25f; r.a.largo = 1.0f;
            r.b = serrasDe (5, 28.0f, 7000.0f, 0.5f, 0.006f, 2.0f, 0.95f, 0.35f); r.b.semitons = 12.0f; r.b.nivel = 0.35f; r.b.largo = 1.0f;
            r.chorus = 0.25f; r.espaco = 0.38f; r.tamanho = 0.88f; r.eco = 0.12f; r.ecoS = 0.375f; r.satura = 0.3f;
        }
        {
            auto& r = junta ("Theremin", 4, 0.49f);
            r.a.osc = ondaSeno; r.a.a = 0.06f; r.a.s = 1.0f; r.a.r = 0.2f; r.a.filtro = aberto; r.a.lfoTom = 28.0f; r.a.lfoHz = 5.9f; r.a.lfoEntra = 0.25f; r.a.lfoVolume = 0.08f;
            r.b.osc = voz; r.b.p1 = 3.0f; r.b.p2 = 3.0f; r.b.nivel = 0.35f; r.b.a = 0.08f; r.b.s = 1.0f; r.b.r = 0.2f; r.b.filtro = aberto; r.b.lfoTom = 28.0f; r.b.lfoHz = 5.9f; r.b.lfoEntra = 0.25f;
            r.quais = 2; r.desliza = 0.09f; r.espaco = 0.5f; r.tamanho = 0.89f;
        }
        {
            auto& r = junta ("Flauta", 4, 0.66f);
            r.a.osc = triangulo; r.a.a = 0.045f; r.a.d = 0.6f; r.a.s = 0.85f; r.a.r = 0.12f; r.a.ruido = 0.10f; r.a.corte = 2400.0f; r.a.segue = 0.8f; r.a.env = 0.6f; r.a.fa = 0.03f; r.a.fd = 0.2f; r.a.fs = 0.4f; r.a.lfoTom = 8.0f; r.a.lfoVolume = 0.14f; r.a.lfoHz = 5.1f; r.a.lfoEntra = 0.6f;
            r.b.osc = sopro; r.b.nivel = 0.35f; r.b.a = 0.01f; r.b.d = 0.12f; r.b.s = 0.12f; r.b.r = 0.1f; r.b.filtro = banda; r.b.corte = 1900.0f; r.b.segue = 0.9f; r.b.reso = 0.55f;
            r.quais = 2; r.desliza = 0.02f; r.espaco = 0.45f; r.tamanho = 0.88f;
        }
        {
            auto& r = junta ("Lead ácido", 4, 0.72f);
            r.a = serrasDe (1, 0.0f, 520.0f, 3.2f, 0.002f, 0.8f, 0.8f, 0.08f); r.a.fd = 0.22f; r.a.fs = 0.12f; r.a.reso = 0.78f; r.a.forca = 2.4f; r.a.velFiltro = 1.6f; r.a.segue = 0.4f;
            r.quais = 2; r.desliza = 0.05f; r.satura = 0.8f; r.eco = 0.25f; r.ecoS = 0.28f; r.espaco = 0.15f;
        }
        {
            auto& r = junta ("Fala", 4, 0.83f);
            r.a.osc = voz; r.a.uni = 2; r.a.abre = 6.0f; r.a.p1 = 4.0f; r.a.p2 = 0.0f; r.a.p3 = 0.35f; r.a.a = 0.01f; r.a.s = 0.95f; r.a.r = 0.12f; r.a.filtro = aberto; r.a.lfoTom = 10.0f; r.a.vel = 0.5f;
            r.quais = 2; r.desliza = 0.04f; r.satura = 0.7f; r.eco = 0.18f; r.ecoS = 0.33f; r.espaco = 0.25f;
        }
        {
            auto& r = junta ("Consola", 4, 0.39f);
            r.a = pulsoDe (1, 0.0f, 0.25f, 0.0f, 9000.0f, 0.0f, 0.001f, 0.5f, 0.7f, 0.05f); r.a.filtro = aberto; r.a.lfoTom = 14.0f; r.a.lfoHz = 6.5f; r.a.lfoEntra = 0.3f;
            r.b = pulsoDe (1, 0.0f, 0.5f, 0.0f, 9000.0f, 0.0f, 0.001f, 0.12f, 0.0f, 0.05f); r.b.filtro = aberto; r.b.semitons = 12.0f; r.b.nivel = 0.6f;
            r.eco = 0.22f; r.ecoS = 0.25f; r.espaco = 0.08f;
        }
        // --- Metais ---
        {
            auto& r = junta ("Metais dos 80", 5, 0.45f);
            r.a = serrasDe (3, 13.0f, 750.0f, 2.7f, 0.025f, 1.2f, 0.85f, 0.2f); r.a.fa = 0.055f; r.a.fd = 0.55f; r.a.fs = 0.4f; r.a.reso = 0.14f; r.a.forca = 1.4f; r.a.velFiltro = 1.3f; r.a.lfoTom = 5.0f;
            r.b = serrasDe (2, 9.0f, 900.0f, 2.4f, 0.03f, 1.0f, 0.8f, 0.2f); r.b.semitons = 12.0f; r.b.nivel = 0.4f; r.b.fa = 0.07f; r.b.fd = 0.4f; r.b.fs = 0.3f;
            r.chorus = 0.55f; r.espaco = 0.34f; r.satura = 0.3f;
        }
        {
            auto& r = junta ("Secção de metais", 5, 0.47f);
            r.a = serrasDe (3, 9.0f, 600.0f, 2.9f, 0.035f, 0.8f, 0.8f, 0.12f); r.a.fa = 0.08f; r.a.fd = 0.35f; r.a.fs = 0.5f; r.a.reso = 0.08f; r.a.forca = 1.7f; r.a.velFiltro = 1.8f; r.a.vel = 0.6f; r.a.lfoTom = 6.0f; r.a.lfoEntra = 0.7f; r.a.ruido = 0.015f;
            r.satura = 0.4f; r.espaco = 0.35f; r.tamanho = 0.82f; r.conjunto = 0.15f;
        }
        {
            auto& r = junta ("Trompas", 5, 0.48f);
            r.a = serrasDe (2, 6.0f, 480.0f, 1.8f, 0.07f, 1.2f, 0.9f, 0.3f); r.a.fa = 0.12f; r.a.fd = 1.0f; r.a.fs = 0.55f; r.a.forca = 1.3f; r.a.velFiltro = 1.2f; r.a.lfoTom = 4.0f;
            r.b.osc = triangulo; r.b.nivel = 0.5f; r.b.a = 0.06f; r.b.s = 0.95f; r.b.r = 0.3f; r.b.filtro = aberto;
            r.conjunto = 0.3f; r.espaco = 0.55f; r.tamanho = 0.90f;
        }
        {
            auto& r = junta ("Harmónio", 5, 0.46f);
            r.a = pulsoDe (2, 7.0f, 0.3f, 0.04f, 2600.0f, 0.2f, 0.05f, 1.0f, 0.95f, 0.12f); r.a.filtro = banda; r.a.reso = 0.05f; r.a.lfoVolume = 0.08f; r.a.lfoHz = 5.0f; r.a.nivel = 1.3f;
            r.b = serrasDe (2, 11.0f, 2400.0f, 0.1f, 0.05f, 1.0f, 0.95f, 0.12f); r.b.nivel = 0.5f;
            r.espaco = 0.2f; r.conjunto = 0.15f;
        }
        // --- Baixos ---
        {
            auto& r = junta ("Baixo analógico", 6, 0.91f);
            r.a = serrasDe (2, 5.0f, 480.0f, 2.4f, 0.002f, 0.9f, 0.8f, 0.09f); r.a.fd = 0.28f; r.a.fs = 0.18f; r.a.reso = 0.32f; r.a.forca = 2.2f; r.a.sub = 0.8f; r.a.velFiltro = 1.3f; r.a.largo = 0.2f;
            r.quais = 1; r.transpoe = 0.5f; r.espaco = 0.0f; r.satura = 0.4f;
        }
        {
            auto& r = junta ("Baixo profundo", 6, 0.49f);
            r.a.osc = ondaSeno; r.a.a = 0.004f; r.a.d = 2.0f; r.a.s = 0.9f; r.a.r = 0.12f; r.a.filtro = aberto; r.a.sub = 0.0f;
            r.b.osc = triangulo; r.b.semitons = 12.0f; r.b.nivel = 0.35f; r.b.a = 0.002f; r.b.d = 0.35f; r.b.s = 0.25f; r.b.r = 0.1f; r.b.filtro = aberto;
            r.quais = 1; r.transpoe = 0.5f; r.espaco = 0.0f; r.satura = 0.7f;
        }
        {
            auto& r = junta ("Baixo ácido", 6, 0.82f);
            r.a = pulsoDe (1, 0.0f, 0.5f, 0.0f, 300.0f, 3.4f, 0.002f, 0.6f, 0.7f, 0.07f); r.a.fd = 0.2f; r.a.fs = 0.1f; r.a.reso = 0.80f; r.a.forca = 2.2f; r.a.velFiltro = 1.8f;
            r.quais = 1; r.transpoe = 0.5f; r.desliza = 0.04f; r.espaco = 0.0f; r.satura = 0.8f;
        }
        {
            auto& r = junta ("Baixo FM", 6, 0.78f);
            r.a = fmDe (1.0f, 2.2f, 0.18f, 0.001f, 1.2f, 0.45f, 0.09f); r.a.velFiltro = 1.4f;
            r.b = fmDe (2.0f, 1.2f, 0.07f, 0.001f, 0.4f, 0.1f, 0.08f); r.b.nivel = 0.4f;
            r.quais = 1; r.transpoe = 0.5f; r.espaco = 0.0f; r.satura = 0.4f;
        }
        {
            auto& r = junta ("Baixo rasgado", 6, 0.51f);
            r.a = serrasDe (5, 26.0f, 900.0f, 0.6f, 0.004f, 1.0f, 0.95f, 0.12f); r.a.reso = 0.2f; r.a.forca = 2.6f; r.a.lfoHz = 0.3f; r.a.lfoFiltro = 0.6f; r.a.lfoEntra = 0.05f; r.a.largo = 0.8f;
            r.b.osc = ondaSeno; r.b.nivel = 0.7f; r.b.a = 0.004f; r.b.s = 1.0f; r.b.r = 0.12f; r.b.filtro = aberto;
            r.quais = 1; r.transpoe = 0.5f; r.espaco = 0.05f; r.satura = 1.0f; r.phaser = 0.2f;
        }
        {
            auto& r = junta ("Baixo de dedos", 6, 1.65f);
            r.a = cordaDe (0.30f, 1.6f, 0.12f);
            r.b.osc = ondaSeno; r.b.nivel = 0.45f; r.b.a = 0.003f; r.b.d = 1.2f; r.b.s = 0.3f; r.b.r = 0.1f; r.b.filtro = aberto;
            r.quais = 1; r.transpoe = 0.5f; r.espaco = 0.05f; r.satura = 0.3f;
        }
        return l;
    }();
    return lista;
}

int SintePoli::numSons() { return (int) receitas().size(); }
const char* SintePoli::nomeDoSom (int som) { return receitas()[(size_t) juce::jlimit (0, numSons() - 1, som)].nome; }
int SintePoli::categoriaDoSom (int som) { return receitas()[(size_t) juce::jlimit (0, numSons() - 1, som)].categoria; }
const char* SintePoli::nomeDaCategoria (int c) { return categorias[juce::jlimit (0, numCategorias - 1, c)]; }

float SintePoli::corteDaTaxa (float k) const
{
    // O que conta numa volta (a corda, o eco, o espaço) é quanto o filtro tira a cada frequência: nos graves e médios isso vai com
    // (1 - k) / k², vezes o quadrado da taxa. Resolve-se o k que dá o mesmo a esta taxa.
    if (rate == 48000.0)
        return k;
    const double a = (1.0 - (double) k) / ((double) k * (double) k) * (rate / 48000.0) * (rate / 48000.0);
    return a < 1.0e-9 ? 1.0f : (float) ((std::sqrt (1.0 + 4.0 * a) - 1.0) / (2.0 * a));
}

float SintePoli::suaveDaTaxa (float k) const
{
    return rate == 48000.0 ? k : (float) (1.0 - std::pow (1.0 - (double) k, 48000.0 / rate));
}

float SintePoli::caiDaTaxa (float g) const
{
    return rate == 48000.0 ? g : (float) std::pow ((double) g, 48000.0 / rate);
}

float SintePoli::acaso()
{
    sorte = sorte * 1664525u + 1013904223u;
    return (float) (juce::int32) sorte * 4.656612873e-10f;   // -1 a 1
}

void SintePoli::prepare (double sampleRate, bool tocadoAMao)
{
    rate = sampleRate;
    aMao = tocadoAMao;
    receitas();
    if (! aMao)
        ouvido.prepare (sampleRate);
    linha.assign ((size_t) (0.03 * sampleRate) + 8, 0.0f);
    ecoE.assign ((size_t) (0.7 * sampleRate) + 8, 0.0f);
    ecoD.assign (ecoE.size(), 0.0f);
    const int atrasos[] { 1433, 1777, 2131, 2537, 2939, 3457, 3911, 4519 };
    daTaxa = {};
    daTaxa.rotor = corteDaTaxa (0.09f);
    daTaxa.ecoSuave = suaveDaTaxa (0.0005f);
    daTaxa.ecoLp = corteDaTaxa (0.35f);
    daTaxa.espacoSuave = suaveDaTaxa (0.0005f);
    daTaxa.redeLp = corteDaTaxa (0.42f);
    daTaxa.redeHp = suaveDaTaxa (0.006f);
    daTaxa.geral = suaveDaTaxa (0.0015f);
    daTaxa.geralCai = caiDaTaxa (0.99998f);
    daTaxa.caudaCai = caiDaTaxa (0.9998f);
    daTaxa.saltoCai = caiDaTaxa (0.97f);
    daTaxa.altura = suaveDaTaxa (0.1f);
    daTaxa.largura = suaveDaTaxa (0.3f);
    daTaxa.ruido = sampleRate == 48000.0 ? 1.0f : (float) std::sqrt (sampleRate / 48000.0);
    daTaxa.mod = sampleRate == 48000.0 ? 1.0f : (float) (sampleRate / 48000.0);
    phaserDe = -1.0f;
    for (size_t i = 0; i < rede.size(); ++i)   // (com a folga que a ondulação pede a esta taxa)
        rede[i].assign ((size_t) (atrasos[i] * sampleRate / 48000.0) + (size_t) std::ceil (64.0 * juce::jmax (1.0, sampleRate / 48000.0)), 0.0f);
    const int difusores[] { 211, 331, 557, 797 };
    for (size_t i = 0; i < difusa.size(); ++i)
        difusa[i].assign ((size_t) (difusores[i] * sampleRate / 48000.0), 0.0f);
    // (v1.27) A linha da corda chega aos 15 Hz: um som de baixo na oitava de baixo vai aos 18 Hz no Ré grave, e com a linha só até aos 30 Hz a
    // leitura saía dela (lia memória que não era dela). Abaixo dos 15 Hz a nota fica nos 15: o 'acerta' prende o atraso. As notas que já
    // cabiam dão a volta no comprimento de sempre (cordaCurta), para soarem como soavam, amostra a amostra.
    cordaCurta = (int) (sampleRate / 30.0) + 8;
    cordaTamanho = (int) (sampleRate / 15.0) + 8;
    cordas.assign ((size_t) (cordaTamanho * numVozes * 2), 0.0f);
    reset();
}

void SintePoli::reset()
{
    if (! aMao)
        ouvido.reset();
    numPedidas = 0;
    cauda = 0.0f;
    for (auto& v : vozes)
        v = {};
    falta.fill (0);
    desde.fill (1000);
    ligada.fill (false);
    for (auto* v : { &linha, &ecoE, &ecoD, &cordas })
        std::fill (v->begin(), v->end(), 0.0f);
    for (auto& r : rede)
        std::fill (r.begin(), r.end(), 0.0f);
    for (auto& r : difusa)
        std::fill (r.begin(), r.end(), 0.0f);
    redePos.fill (0);
    difusaPos.fill (0);
    redeLp.fill (0.0f);
    redeHp.fill (0.0f);
    phaserS.fill (0.0f);
    linhaPos = ecoPos = 0;
    guitarraEnv = geral = geralAlvo = dcE = dcD = phaserFbE = phaserFbD = rotorLp = ecoLpE = ecoLpD = 0.0f;
    somGanho = 1.0f;
    naFatia = 0;
    haNotas = false;
    quantas = 0;
}

void SintePoli::ataca (Voz& v, const Receita& r, bool deNovo, float vel)
{
    // Uma nota a começar (ou a mesma corda outra vez): os envelopes recomeçam de onde vão, para não estalar.
    v.idade = 0;
    v.vel = vel;
    const Camada* camadas[] { &r.a, &r.b };
    for (int q = 0; q < 2; ++q)
    {
        auto& c = v.c[(size_t) q];
        const auto& m = *camadas[q];
        c.etapa = c.etapaF = 0;
        c.envM = 1.0f;
        c.indice.fill (-1.0f);
        c.razao = 0.0f;
        c.lfo = 0.25;
        c.volume = m.nivel * (1.0f - m.vel + m.vel * v.vel);
        if (! deNovo)
            for (auto& f : c.fase)
                f = 0.5f + 0.4999f * acaso();
        if (m.osc == corda)
        {
            // Dedilhar: um período de ruído, mais escuro com menos força, com o pente do sítio onde se toca.
            float* l = cordas.data() + ((&v - vozes.data()) * 2 + q) * cordaTamanho;
            const double hz = v.alvo * std::exp2 (m.semitons / 12.0);
            const int n = juce::jlimit (8, cordaTamanho - 4, (int) (rate / hz));
            c.anel = n + n / 8 + 16 < cordaCurta ? cordaCurta : cordaTamanho;   // (com folga para a nota descer um tom)
            const float escuro = corteDaTaxa (juce::jlimit (0.03f, 0.95f, m.p1 * m.p1 * (0.55f + 0.45f * v.vel) * juce::jmin (1.0f, 0.45f + (float) hz / 500.0f)));
            float lp = 0.0f, lp2 = 0.0f, media = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                lp += escuro * (acaso() - lp);
                lp2 += escuro * (lp - lp2);
                l[i] = lp2;
                media += lp2 / (float) n;
            }
            const int onde = juce::jmax (1, (int) (0.18f * (float) n));
            float maior = 1.0e-6f;
            for (int i = n - 1; i >= 0; --i)
            {
                l[i] = (l[i] - media) - 0.7f * (l[(i + n - onde) % n] - media);
                maior = juce::jmax (maior, std::abs (l[i]));
            }
            for (int i = 0; i < n; ++i)
                l[i] *= 0.9f / maior;
            for (int i = n; i < c.anel; ++i)
                l[i] = 0.0f;
            c.escreve = n;
            c.lpC = 0.0f;
            c.cola = deNovo;
            v.hz = v.alvo;   // uma corda dedilhada de novo já está na nota: a deslizar, a leitura saltava
        }
    }
}

SintePoli::Voz* SintePoli::vozLivre (const std::array<bool, numVozes>& ocupada, int cabem)
{
    Voz* v = nullptr;
    float menos = 10.0f;
    for (auto& w : vozes)
    {
        const float peso = ! w.viva ? 0.0f : (w.solta ? 1.0f : 3.0f) + juce::jmax (w.c[0].env, w.c[1].env) * w.nivel;
        if (&w - vozes.data() < cabem && ! ocupada[(size_t) (&w - vozes.data())] && peso < menos)
        {
            menos = peso;
            v = &w;
        }
    }
    return v;
}

void SintePoli::nota (int notaMidi, float forca, int duracao)
{
    if (numPedidas < (int) pedidas.size())
        pedidas[(size_t) numPedidas++] = { juce::jlimit (0, 127, notaMidi), juce::jmax (1, duracao), juce::jlimit (0.05f, 1.0f, forca) };
}

void SintePoli::larga()
{
    numPedidas = 0;
    for (auto& v : vozes)
        v.solta = v.abafa = true;
}

bool SintePoli::aSoar() const
{
    if (numPedidas > 0 || cauda > 1.0e-5f)
        return true;
    for (const auto& v : vozes)
        if (v.viva)
            return true;
    return false;
}

void SintePoli::tocaPedidas (const Receita& r, const Ajustes& a)
{
    const int leve = juce::jlimit (0, 2, a.leve), cabem = vozesQueCabem[leve];
    for (int q = 0; q < numPedidas; ++q)
    {
        const auto& p = pedidas[(size_t) q];
        const float hz = 440.0f * std::exp2 ((float) (p.nota - 69) / 12.0f) * r.transpoe * std::exp2 ((float) a.oitava);
        Voz* v = nullptr;
        for (auto& w : vozes)   // a mesma nota outra vez, ou um som de uma nota só: é a mesma voz
            if (v == nullptr && w.viva && ! w.abafa && (r.quais != 0 || w.nota == p.nota))
                v = &w;
        const bool deNovo = v != nullptr;
        if (! deNovo)
        {
            v = vozLivre ({}, cabem);
            const auto antes = *v;
            *v = {};
            v->tetoUni = tetoUni[leve];
            v->hz = hz;
            v->deriva = 1.6f * acaso();
            v->pan = r.quais == 0 ? 0.6f * std::sin (1.7f * (float) (p.nota - 45)) : 0.0f;
            if (antes.viva)   // roubada: continua do volume em que ia
                for (size_t c = 0; c < 2; ++c)
                {
                    v->c[c].env = antes.c[c].env;
                    v->c[c].volumeSoa = antes.c[c].volumeSoa;
                    v->c[c].esq = antes.c[c].esq;
                    v->c[c].dir = antes.c[c].dir;
                }
        }
        v->viva = true;
        v->solta = false;
        v->nota = p.nota;
        v->alvo = hz;
        v->segura = p.duracao;
        v->forca = 0.55f + 0.73f * p.forca;   // (um acento, mais forte e mais aberto)
        if (! deNovo)
            v->nivel = v->forca;
        v->maisCurto = juce::jmax (0.004f, 0.3f * (float) p.duracao / (float) rate);   // um pad entra a tempo, mesmo numa nota curta
        ataca (*v, r, deNovo, p.forca);
    }
    numPedidas = 0;
}

void SintePoli::atribui (const Receita& r, const Ajustes& a)
{
    const auto& soa = ouvido.aSoar();
    const auto& novo = ouvido.aComecar();
    constexpr int n = OuvidoCordas::numNotas;
    // (o Toque estica ou encolhe a diferença entre uma palhetada fraca e uma forte, à volta de uma média)
    const float forcaCrua = juce::jlimit (0.15f, 1.0f, std::pow (6.0f * guitarraEnv, 0.5f));
    const float forcaDaPalheta = juce::jlimit (0.05f, 1.3f, 0.62f + (forcaCrua - 0.62f) * 0.2f * a.toque);
    const bool calado = guitarraEnv < 0.0012f;
    const int passo = juce::jlimit (0, 2, a.leve) == 2 ? 2 : 1;   // (as tramas que passaram desde a última vez)
    // Que notas estão ligadas (com histerese), e quais acabaram de ser tocadas.
    std::array<bool, n> tocada {};
    for (int i = 0; i < n; ++i)
    {
        const auto k = (size_t) i;
        desde[k] = juce::jmin (1000, desde[k] + passo);
        if (! ligada[k] && ! calado && (soa[k] > 0.8f || (novo[k] > 0.7f && soa[k] > 0.6f)))
        {
            ligada[k] = tocada[k] = true;
            desde[k] = falta[k] = 0;
        }
        else if (ligada[k])
        {
            falta[k] = soa[k] > 0.3f && ! calado ? 0 : falta[k] + passo;
            if (falta[k] >= 4)
                ligada[k] = false;
            else if (novo[k] > 0.6f && desde[k] > 6)   // a mesma corda outra vez
            {
                tocada[k] = true;
                desde[k] = 0;
            }
        }
    }
    std::array<bool, n> quer = ligada;
    if (r.quais != 0)
    {
        int qual = -1;
        float melhor = 0.0f;
        for (int i = 0; i < n; ++i)
            if (ligada[(size_t) i])
            {
                const float f = ouvido.forca (i);
                if (qual < 0 || (r.quais == 2 && f > melhor))
                {
                    qual = i;
                    melhor = f;
                }
            }
        quer.fill (false);
        if (qual >= 0)
            quer[(size_t) qual] = true;
    }
    float maior = 1.0e-6f;
    for (int i = 0; i < n; ++i)
        if (quer[(size_t) i])
            maior = juce::jmax (maior, ouvido.forca (i));
    const int leve = juce::jlimit (0, 2, a.leve), cabem = vozesQueCabem[leve];
    const float vezes = r.transpoe * std::exp2 ((float) a.oitava);
    std::array<bool, numVozes> servida {};
    auto daNota = [&] (int i) { for (auto& v : vozes) if (v.viva && ! v.solta && v.nota == i) return &v; return (Voz*) nullptr; };
    for (int i = 0; i < n; ++i)
    {
        const auto k = (size_t) i;
        if (! quer[k])
            continue;
        const float f = ouvido.frequencia (i), certa = 440.0f * std::exp2 ((float) (OuvidoCordas::notaMin + i - 69) / 12.0f);
        const float alvo = juce::jlimit (0.92f, 1.087f, f / certa) * certa * vezes;
        Voz* v = daNota (i);
        if (v == nullptr)
        {
            // Um bend ou um ligado passa a voz para a nota ao lado; nos sons de uma nota só, é sempre a mesma voz.
            for (auto& w : vozes)
                if (v == nullptr && w.viva && ! w.solta && ! quer[(size_t) juce::jlimit (0, n - 1, w.nota)]
                    && (r.quais != 0 || (std::abs (w.nota - i) <= 2 && novo[k] < 0.4f)))
                    v = &w;
            if (v != nullptr)
            {
                v->nota = i;
                v->alvo = alvo;
                if (tocada[k])
                    ataca (*v, r, true, forcaDaPalheta);
            }
        }
        else if (tocada[k])
        {
            v->alvo = alvo;
            ataca (*v, r, true, forcaDaPalheta);
        }
        if (v == nullptr)
        {
            v = vozLivre (servida, cabem);
            if (v == nullptr)
                continue;
            // Uma voz roubada continua do volume em que ia (nada de estalos).
            const bool roubada = v->viva;
            const auto antes = *v;
            *v = {};
            v->viva = true;
            v->tetoUni = tetoUni[leve];
            v->nota = i;
            v->hz = v->alvo = alvo;
            v->deriva = 1.6f * acaso();   // cada voz com a sua afinação, como nos analógicos
            v->pan = r.quais == 0 ? 0.5f * std::sin (1.7f * (float) (i - 7)) : 0.0f;   // as notas de um acorde abrem-se
            if (roubada)
            {
                v->nivel = antes.nivel;
                for (size_t q = 0; q < 2; ++q)
                {
                    v->c[q].env = antes.c[q].env;
                    v->c[q].volumeSoa = antes.c[q].volumeSoa;
                    v->c[q].esq = antes.c[q].esq;
                    v->c[q].dir = antes.c[q].dir;
                }
            }
            ataca (*v, r, roubada, forcaDaPalheta);
        }
        servida[(size_t) (v - vozes.data())] = true;
        v->solta = false;
        v->alvo = alvo;
        const float forca = ouvido.forca (i);
        v->pico = juce::jmax (forca, v->pico * 0.995f);
        v->corda = juce::jlimit (0.05f, 1.0f, forca / juce::jmax (1.0e-6f, v->pico));
        v->forca = std::pow (forca / maior, 0.3f);
    }
    int conta = 0;
    for (size_t i = 0; i < vozes.size(); ++i)
    {
        if (vozes[i].viva && ! servida[i])
            vozes[i].solta = true;
        conta += vozes[i].viva && ! vozes[i].solta ? 1 : 0;
    }
    quantas = conta;
}

void SintePoli::acerta (Voz& v, VozCamada& c, const Camada& m, const Ajustes& a)
{
    // De 16 em 16 amostras: as frequências, o estéreo e os filtros.
    const float T = (float) (1.0 / rate);
    c.lfo += 16.0 * m.lfoHz / rate;
    const float quando = juce::jmin (1.0f, (float) v.idade * 16.0f * T / juce::jmax (0.02f, m.lfoEntra)), onda = quando * quando * seno (c.lfo);
    // (v1.27) O Crescer: a nota abre-se em ~2 s, com um pouco de vibrato.
    const float florido = a.cresce > 0.0f ? 0.1f * a.cresce * (1.0f - std::exp (-(float) v.idade * 16.0f * T / 1.2f)) : 0.0f;
    const float base = v.hz * std::exp2 (m.semitons / 12.0f + ((m.lfoTom + 9.0f * florido) * onda + v.deriva) / 1200.0f);
    const int uni = juce::jlimit (1, v.tetoUni, m.uni);
    for (int j = 0; j < uni; ++j)
    {
        const float u = uni > 1 ? 2.0f * (float) j / (float) (uni - 1) - 1.0f : 0.0f;
        c.dt[(size_t) j] = juce::jmin (0.45f, base * std::exp2 (m.abre * u * (0.7f + 0.3f * std::abs (u)) / 1200.0f) * T);
        // (os lugares são outros que não a ordem da afinação, mas a soma fica sempre ao meio)
        const int lugar = (uni & 1) != 0 ? 2 * j % uni : (2 * j < uni ? 2 * j : 2 * j - uni + 1);
        const float onde = uni > 1 ? 2.0f * (float) lugar / (float) (uni - 1) - 1.0f : 0.0f;
        const float p = juce::jlimit (-1.0f, 1.0f, m.largo * onde + v.pan), th = 0.25f * piF * (1.0f + p);
        c.pe[(size_t) j] = std::cos (th);
        c.pd[(size_t) j] = std::sin (th);
    }
    // (acima do meio, o Toque abre e fecha também o filtro com a força)
    const float doToque = juce::jmax (0.0f, a.toque - 5.0f) * 0.4f * (v.vel - 0.62f);
    const float brilho = (a.brilho - 5.0f) * 0.45f + 1.8f * florido + doToque;
    if (m.filtro != aberto)
    {
        const float oitavas = brilho + m.env * c.envF * (1.0f - 0.45f * juce::jmin (1.0f, m.velFiltro)) + m.velFiltro * (v.vel - 0.6f) * 1.2f * (0.3f + 0.7f * c.envF) + m.lfoFiltro * onda;
        const float corte = m.corte * std::exp2 (oitavas) * std::pow (v.hz / 220.0f, m.segue);
        c.g = std::tan (piF * juce::jlimit (30.0f, 0.42f * (float) rate, corte) * T);
        c.G = c.g / (1.0f + c.g);
        c.k = 3.95f * m.reso;
        c.inv = 1.0f / (1.0f + c.k * c.G * c.G * c.G * c.G);
    }
    if (m.osc == voz)
    {
        // A vogal anda de uma para a outra: com o tempo (p3) ou devagar com a ondulação.
        const float t = m.p3 > 0.0f ? juce::jmin (1.0f, (float) v.idade * 16.0f * T / m.p3) : 0.5f + 0.5f * seno (0.05 * c.lfo + 0.75);
        const auto &de = vogais[juce::jlimit (0, 4, (int) m.p1)], &ate = vogais[juce::jlimit (0, 4, (int) m.p2)];
        for (size_t f = 0; f < 3; ++f)
            c.gForm[f] = std::tan (piF * juce::jmin (0.4f * (float) rate, (de[f] + t * (ate[f] - de[f])) * std::exp2 (0.35f * brilho) * std::pow (juce::jmax (1.0f, v.hz / 330.0f), 0.35f)) * T);
    }
    if (m.osc == corda)
    {
        const float fecha = corteDaTaxa (0.35f + 0.6f * m.p1);   // (o passa-baixo da volta também atrasa: desconta-se, para ficar afinada)
        c.atraso = juce::jlimit (2.0f, (float) ((c.anel > 0 ? c.anel : cordaCurta) - 2), (float) (rate / base) - (1.0f - fecha) / fecha);   // (nunca mais do que a linha)
        c.perda = std::pow (0.001f, 1.0f / juce::jmax (1.0f, base * juce::jmax (0.05f, m.p2 * std::pow (220.0f / v.hz, 0.35f) * (v.solta ? 0.25f * std::exp2 (0.6f * (a.larga - 5.0f)) : 1.0f))));
    }
    c.volume = m.nivel * (1.0f - m.vel + m.vel * v.vel) * (1.0f + m.lfoVolume * (onda - quando)) * (1.0f + 0.35f * florido);
    c.florido = florido + 0.55f * doToque;
}

bool SintePoli::tocaCamada (Voz& v, int qual, const Camada& m, const Ajustes& a, int n, float* e, float* d)
{
    auto& c = v.c[(size_t) qual];
    const float T = (float) n / (float) rate;
    // Os envelopes andam de fatia em fatia, a direito dentro dela.
    auto envelope = [T] (float& x, int& etapa, float ataque, float decai, float sustem)
    {
        if (etapa == 0)
        {
            x = 1.25f - (1.25f - x) * std::exp (-1.6f * T / ataque);
            if (x >= 1.0f)
            {
                x = 1.0f;
                etapa = 1;
            }
        }
        else
            x = sustem + (x - sustem) * std::exp (-3.0f * T / decai);
    };
    const float antes = c.env * c.volumeSoa;
    if (v.solta)
        c.env *= std::exp (-4.0f * T / (v.abafa ? 0.03f : m.r * std::exp2 ((a.larga - 5.0f) * 0.6f)));
    else
        envelope (c.env, c.etapa, juce::jmin (v.maisCurto, m.a + 1.5f * (a.ataque * 0.1f) * (a.ataque * 0.1f)), m.d, m.s);
    if (c.env < 2.0e-4f && (v.solta || c.etapa == 1))
        return ! v.solta;
    envelope (c.envF, c.etapaF, juce::jmin (v.maisCurto, m.fa), m.fd, m.fs);
    c.envM *= std::exp (-3.0f * T / juce::jmax (0.01f, m.p3));
    c.volumeSoa += (1.0f - std::exp (-T * 600.0f)) * (c.volume - c.volumeSoa);
    const float depois = c.env * c.volumeSoa, passo = (depois - antes) / (float) n;

    float l[fatia] {}, r[fatia] {}, y[fatia] {};
    const int uni = juce::jlimit (1, v.tetoUni, m.uni);
    auto poe = [&] (size_t k) { const float pe = c.pe[k], pd = c.pd[k]; for (int i = 0; i < fatia; ++i) { l[i] += y[i] * pe; r[i] += y[i] * pd; } };
    auto roda = [n] (float& f, float dt) { f += dt * (float) n; f -= (float) (int) f; };
    switch (m.osc)
    {
        case serras:
            for (size_t j = 0; j < (size_t) uni; ++j)
            {
                c.fase[j] = serraF (c.fase[j], c.dt[j], n, y);
                poe (j);
            }
            break;
        case pulso:
            for (size_t j = 0; j < (size_t) uni; ++j)
            {
                // Duas serras desencontradas; a largura anda devagar.
                const float largura = juce::jlimit (0.05f, 0.95f, m.p1 + m.p2 * seno (0.17 * c.lfo + 0.31 * (double) j + v.pan));
                c.largura[j] = c.largura[j] <= 0.0f ? largura : c.largura[j] + daTaxa.largura * (largura - c.largura[j]);
                float z[fatia] {};   // (com menos de uma fatia, o resto conta-se a zero em vez de lixo)
                float outra = c.fase[j] + c.largura[j];
                serraF (outra - (float) (int) outra, c.dt[j], n, z);
                c.fase[j] = serraF (c.fase[j], c.dt[j], n, y);
                const float dc = 2.0f * c.largura[j] - 1.0f;
                for (int i = 0; i < fatia; ++i)
                    y[i] = 0.8f * (y[i] - z[i] + dc);
                poe (j);
            }
            break;
        case triangulo:
            for (size_t j = 0; j < (size_t) uni; ++j)
            {
                // (as três primeiras parcelas chegam: soa redondo e não faz aliasing)
                const float f = c.fase[j], dt = c.dt[j], quinta = dt < 0.08f ? 0.04f : 0.0f;
                for (int i = 0; i < fatia; ++i)
                {
                    const float t = f + dt * (float) i;
                    y[i] = 1.05f * (senoF (t) - 0.1111f * senoF (3.0f * t) + quinta * senoF (5.0f * t));
                }
                roda (c.fase[j], dt);
                poe (j);
            }
            break;
        case ondaSeno:
            for (int i = 0; i < fatia; ++i)
                y[i] = 1.1f * senoF (c.fase[0] + c.dt[0] * (float) i);
            roda (c.fase[0], c.dt[0]);
            poe (0);
            break;
        case sync:
        {
            // Uma serra que a de baixo obriga a recomeçar; as duas esquinas arredondam-se.
            const float razao = juce::jlimit (1.0f, 8.0f, m.p1 + m.p2 * c.envF * (0.4f + 0.6f * v.vel)), dt = c.dt[0], dt2 = juce::jmin (0.45f, dt * razao);
            c.razao = c.razao <= 0.0f ? razao : c.razao;
            const float passoR = (razao - c.razao) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                c.razao += passoR;
                c.fase[0] += dt;
                if (c.fase[0] >= 1.0f)
                    c.fase[0] -= 1.0f;
                const float f = c.fase[0] * c.razao, dentro = f - std::floor (f), salto = c.razao - std::floor (c.razao);
                float z = 2.0f * dentro - 1.0f;
                if (c.fase[0] > dt && c.fase[0] < 1.0f - dt)
                    z -= canto (dentro, dt2);
                z -= (salto > 0.0f ? salto : 1.0f) * canto (c.fase[0], dt);
                y[i] = z;
            }
            poe (0);
            break;
        }
        case fm2:
            for (size_t j = 0; j < (size_t) juce::jmin (2, uni); ++j)
            {
                auto& mod = j == 0 ? c.m1 : c.m2;
                const float dtM = juce::jmin (0.45f, m.p1 * c.dt[j]);
                const float indice = 0.31831f * m.p2 * std::exp2 ((a.brilho - 5.0f) * 0.35f + 1.2f * c.florido) * (0.25f + 0.75f * c.envM) * (1.0f - 0.5f * juce::jmin (1.0f, m.velFiltro) + 0.7f * m.velFiltro * v.vel)
                                     * juce::jmin (1.0f, 0.12f / juce::jmax (0.001f, dtM));
                const float de = c.indice[j] < 0.0f ? indice : c.indice[j], sobe = (indice - de) / (float) n;
                c.indice[j] = indice;
                for (int i = 0; i < fatia; ++i)
                    y[i] = 1.05f * senoF (8.0f + c.fase[j] + c.dt[j] * (float) i + (de + sobe * (float) i) * senoF (mod + dtM * (float) i));
                roda (c.fase[j], c.dt[j]);
                roda (mod, dtM);
                poe (j);
            }
            break;
        case fm4:
        {
            // Dois pares: o corpo (1:1) e o brilho (razão alta), com o segundo a cair depressa.
            const float dtM = juce::jmin (0.45f, m.p1 * c.dt[0]), dt2 = c.dt[0] * 1.0007f, corpo = 0.2f * c.env;
            const float indice = 0.32f * m.p2 * std::exp2 ((a.brilho - 5.0f) * 0.35f + 1.2f * c.florido) * c.envM * (0.4f + 0.9f * v.vel) * juce::jmin (1.0f, 0.12f / juce::jmax (0.001f, dtM));
            const float de = c.indice[0] < 0.0f ? indice : c.indice[0], sobe = (indice - de) / (float) n;
            c.indice[0] = indice;
            for (int i = 0; i < fatia; ++i)
            {
                const float t = (float) i, f2 = c.m2 + dt2 * t;
                y[i] = 0.6f * senoF (4.0f + c.fase[0] + c.dt[0] * t + (de + sobe * t) * senoF (c.m1 + dtM * t)) + 0.6f * senoF (4.0f + f2 + corpo * senoF (f2));
            }
            roda (c.fase[0], c.dt[0]);
            roda (c.m1, dtM);
            roda (c.m2, dt2);
            poe (0);
            break;
        }
        case orgao:
        {
            const auto& registo = registos[juce::jlimit (0, 3, (int) m.p1)];
            const float hz = c.dt[0] * (float) rate, dt = c.dt[0];
            for (int h = 0; h < 9; ++h)
                if (const float vol = 0.36f * registo[h]; vol > 0.0f && hz * pes[h] < 9000.0f)
                    for (int i = 0; i < fatia; ++i)
                        y[i] += vol * senoF (2.0f * c.faseSub * pes[h] + dt * pes[h] * (float) i);
            c.faseSub += 0.5f * dt * (float) n;
            c.faseSub -= (float) (int) c.faseSub;
            poe (0);
            break;
        }
        case corda:
        {
            float* linhaC = cordas.data() + ((&v - vozes.data()) * 2 + qual) * cordaTamanho;
            const int anel = c.anel > 0 ? c.anel : cordaCurta;   // (um som trocado a meio da nota ainda não dedilhou)
            if (c.escreve >= anel)
                c.escreve = 0;
            const float fecha = corteDaTaxa (0.35f + 0.6f * m.p1);
            for (int i = 0; i < n; ++i)
            {
                float p = (float) c.escreve - c.atraso;
                if (p < 0.0f)
                    p += (float) anel;
                const int q = juce::jmin (anel - 1, (int) p), k = q + 1 < anel ? q + 1 : 0;
                const float x = linhaC[q] + (p - (float) q) * (linhaC[k] - linhaC[q]);
                c.lpC += fecha * (x - c.lpC);
                linhaC[c.escreve] = c.perda * c.lpC;
                if (++c.escreve >= anel)
                    c.escreve = 0;
                float sai = 1.5f * x;
                if (c.cola)
                {
                    c.cola = false;
                    c.salto = c.ultimo - sai;
                }
                sai += c.salto;
                c.salto *= daTaxa.saltoCai;
                y[i] = c.ultimo = sai;
            }
            poe (0);
            break;
        }
        case voz:
        {
            float fe[fatia] {}, fd[fatia] {};
            for (size_t j = 0; j < (size_t) uni; ++j)
            {
                c.fase[j] = serraF (c.fase[j], c.dt[j], n, y);
                for (int i = 0; i < n; ++i)
                {
                    fe[i] += y[i] * c.pe[j];
                    fd[i] += y[i] * c.pd[j];
                }
            }
            if (m.ruido > 0.0f)
                for (int i = 0; i < n; ++i)
                {
                    const float s = m.ruido * daTaxa.ruido * acaso();
                    fe[i] += s;
                    fd[i] += s;
                }
            const auto& vol = volumes[juce::jlimit (0, 4, (int) m.p1)];
            for (int lado = 0; lado < 2; ++lado)
            {
                const float* x = lado == 0 ? fe : fd;
                float* sai = lado == 0 ? l : r;
                for (int i = 0; i < n; ++i)
                    sai[i] = 0.10f * x[i];
                for (size_t f = 0; f < 3; ++f)
                {
                    auto& s = c.formantes[(size_t) lado * 3 + f];
                    const float g = c.gForm[f], kk = f == 0 ? 0.16f : 0.10f, a1 = 1.0f / (1.0f + g * (g + kk)), quanto = vol[f] * (f == 0 ? 0.33f : 0.44f);
                    float s0 = s[0], s1 = s[1];
                    for (int i = 0; i < n; ++i)
                    {
                        const float v3 = x[i] - s1, v1 = a1 * s0 + g * a1 * v3, v2 = s1 + g * v1;
                        s0 = 2.0f * v1 - s0;
                        s1 = 2.0f * v2 - s1;
                        sai[i] += quanto * v1;
                    }
                    s = { s0, s1 };
                }
            }
            break;
        }
        case sopro:
            for (int i = 0; i < n; ++i)
                y[i] = 1.2f * daTaxa.ruido * acaso();
            poe (0);
            break;
        case nada:
            break;
    }
    const float junto = uni > 1 && m.osc != fm4 ? 1.0f / std::sqrt ((float) uni) : 1.0f;
    if (m.sub > 0.0f)
    {
        const float dt = 0.5f * c.dt[(size_t) (uni / 2)], q = 0.6f * m.sub / junto;
        float z[fatia];
        const float outra = c.faseSub + 0.5f;
        serraF (outra - (float) (int) outra, dt, n, z);
        c.faseSub = serraF (c.faseSub, dt, n, y);
        for (int i = 0; i < n; ++i)
        {
            l[i] += q * (y[i] - z[i]);
            r[i] += q * (y[i] - z[i]);
        }
    }
    if (m.ruido > 0.0f && m.osc != voz)
        for (int i = 0; i < n; ++i)
        {
            const float s = m.ruido * daTaxa.ruido * acaso() / junto;
            l[i] += s;
            r[i] += s;
        }
    if (m.filtro == escada)
    {
        // A escada: quatro passa-baixos em fila com a realimentação resolvida sem atraso; a entrada dobra. Os dois lados ao mesmo tempo.
        const float G = c.G, G2 = G * G, G3 = G2 * G, H = 1.0f - G, k = c.k, entra = 0.62f * m.forca * junto * (1.0f + 0.6f * k), sai = junto / (0.62f * m.forca * junto), inv = c.inv;
        float s0[2] { c.esq[0], c.dir[0] }, s1[2] { c.esq[1], c.dir[1] }, s2[2] { c.esq[2], c.dir[2] }, s3[2] { c.esq[3], c.dir[3] };
        for (int i = 0; i < n; ++i)
        {
            float x[2] { l[i], r[i] };
            for (int q = 0; q < 2; ++q)
            {
                float u = dobraF ((x[q] * entra - k * H * (G3 * s0[q] + G2 * s1[q] + G * s2[q] + s3[q])) * inv);
                float w = (u - s0[q]) * G;
                u = w + s0[q];
                s0[q] = u + w;
                w = (u - s1[q]) * G;
                u = w + s1[q];
                s1[q] = u + w;
                w = (u - s2[q]) * G;
                u = w + s2[q];
                s2[q] = u + w;
                w = (u - s3[q]) * G;
                u = w + s3[q];
                s3[q] = u + w;
                x[q] = u * sai;
            }
            l[i] = x[0];
            r[i] = x[1];
        }
        c.esq = { s0[0], s1[0], s2[0], s3[0] };
        c.dir = { s0[1], s1[1], s2[1], s3[1] };
    }
    else
    {
        if (m.filtro != aberto)
        {
            const float k = 2.0f - 1.85f * m.reso;
            for (int i = 0; i < n; ++i)
            {
                l[i] = estado (c.esq.data(), l[i], c.g, k, m.filtro == alto) * 1.4f;
                r[i] = estado (c.dir.data(), r[i], c.g, k, m.filtro == alto) * 1.4f;
            }
        }
        for (int i = 0; i < n; ++i)
        {
            l[i] *= junto;
            r[i] *= junto;
        }
    }
    for (int i = 0; i < n; ++i)
    {
        const float volume = antes + passo * (float) (i + 1);
        e[i] += volume * l[i];
        d[i] += volume * r[i];
    }
    return true;
}

float SintePoli::le (const std::vector<float>& x, int pos, float atraso)
{
    const int n = (int) x.size();
    float p = (float) pos - atraso;
    if (p < 0.0f)
        p += (float) n;
    const int i = juce::jlimit (0, n - 1, (int) p), j = i + 1 < n ? i + 1 : 0;
    return x[(size_t) i] + (p - (float) i) * (x[(size_t) j] - x[(size_t) i]);
}

void SintePoli::efeitos (const Receita& r, const Ajustes& a, float& e, float& d)
{
    const float sr = (float) rate;
    if (r.satura > 0.0f)
    {
        // Válvula suave, com o volume mais ou menos no sítio.
        const float g = 1.0f + 3.0f * r.satura, v = 1.0f / (1.0f + 1.4f * r.satura);
        e = v * dobra (g * e);
        d = v * dobra (g * d);
    }
    if (r.phaser > 0.0f)
    {
        // Seis passa-tudo por lado, com um pouco de realimentação; os lados andam desencontrados.
        anda (phaserFase, 0.22 / rate);
        if ((linhaPos & 15) == 0)
            phaserA = 0.5f + 0.5f * seno (phaserFase);
        if (phaserDe != phaserA)
        {
            // (v1.27) Os coeficientes só quando o phaserA muda, e com o corte no mesmo sítio em Hz a qualquer taxa.
            phaserDe = phaserA;
            for (int lado = 0; lado < 2; ++lado)
            {
                const float t = lado == 0 ? phaserA : 1.0f - phaserA;
                float w = 0.0262f + 0.23f * t * t;
                if (rate != 48000.0)
                    w = (float) std::tan (std::atan ((double) w) * 48000.0 / rate);
                phaserC[(size_t) lado] = (1.0f - w) / (1.0f + w);
            }
        }
        for (int lado = 0; lado < 2; ++lado)
        {
            const float c = phaserC[(size_t) lado];
            float& x = lado == 0 ? e : d;
            float& fb = lado == 0 ? phaserFbE : phaserFbD;
            float y = x + 0.45f * r.phaser * fb;
            for (int k = 0; k < 6; ++k)
            {
                auto& s = phaserS[(size_t) (lado * 6 + k)];
                const float s2 = -c * y + s;
                s = y + c * s2;
                y = s2;
            }
            fb = y;
            x = x * (1.0f - 0.4f * r.phaser) + 0.5f * r.phaser * y;
        }
    }
    linha[(size_t) linhaPos] = 0.5f * (e + d);
    if (r.conjunto > 0.0f)
    {
        // Três leituras a 120 graus, com uma ondulação lenta e outra rápida: as máquinas de cordas.
        anda (lento, 0.62 / rate);
        anda (rapido, 5.9 / rate);
        float t[3];
        for (int i = 0; i < 3; ++i)
            t[i] = le (linha, linhaPos, sr * (0.0085f + 0.0019f * seno (lento + i / 3.0) + 0.00022f * seno (rapido + i / 3.0)));
        const float c = r.conjunto;
        e = e * (1.0f - 0.35f * c) + 0.62f * c * (t[0] + 0.35f * t[1]);
        d = d * (1.0f - 0.35f * c) + 0.62f * c * (t[2] + 0.35f * t[1]);
    }
    if (r.chorus > 0.0f)
    {
        // Duas leituras em oposição, em triângulo: o chorus dos sintetizadores do princípio dos anos 80.
        anda (chorusFase, 0.52 / rate);
        const float t = (float) (chorusFase < 0.5 ? 4.0 * chorusFase - 1.0 : 3.0 - 4.0 * chorusFase);
        const float x = le (linha, linhaPos, sr * (0.0036f + 0.0017f * t)), y = le (linha, linhaPos, sr * (0.0036f - 0.0017f * t));
        e = (e + 0.8f * r.chorus * x) / (1.0f + 0.35f * r.chorus);
        d = (d + 0.8f * r.chorus * y) / (1.0f + 0.35f * r.chorus);
    }
    if (r.rotor > 0.0f)
    {
        // O altifalante a rodar: a corneta (agudos) depressa, o tambor (graves) mais devagar; muda a altura e o volume em cada ouvido.
        anda (rotorFase, 6.4 / rate);
        anda (graveFase, 5.6 / rate);
        const float s = seno (rotorFase), sg = seno (graveFase), m = r.rotor;
        rotorLp += daTaxa.rotor * (0.5f * (e + d) - rotorLp);
        const float hE = le (linha, linhaPos, sr * (0.0022f + 0.00042f * m * s)), hD = le (linha, linhaPos, sr * (0.0022f - 0.00042f * m * s));
        const float grave = rotorLp * (1.0f + 0.18f * m * sg);
        e = (hE - 0.7f * rotorLp) * (1.0f - 0.34f * m * s) + 0.7f * grave;
        d = (hD - 0.7f * rotorLp) * (1.0f + 0.34f * m * s) + 0.7f * grave;
    }
    linhaPos = linhaPos + 1 < (int) linha.size() ? linhaPos + 1 : 0;

    // O eco, de um lado para o outro. O Espaço da gaveta leva-o consigo.
    const float espaco = a.espaco * 0.2f;
    ecoNow += daTaxa.ecoSuave * (juce::jmin (0.6f, r.eco * espaco) - ecoNow);
    if (ecoNow > 1.0e-4f)
    {
        const float atraso = juce::jmin ((float) ecoE.size() - 4.0f, sr * r.ecoS), x = le (ecoE, ecoPos, atraso), y = le (ecoD, ecoPos, atraso);
        ecoLpE += daTaxa.ecoLp * (x - ecoLpE);
        ecoLpD += daTaxa.ecoLp * (y - ecoLpD);
        ecoE[(size_t) ecoPos] = 0.5f * (e + d) + 0.42f * ecoLpD;
        ecoD[(size_t) ecoPos] = 0.9f * ecoLpE;
        e += ecoNow * x;
        d += ecoNow * y;
    }
    else
        ecoE[(size_t) ecoPos] = ecoD[(size_t) ecoPos] = 0.0f;
    ecoPos = ecoPos + 1 < (int) ecoE.size() ? ecoPos + 1 : 0;

    // O espaço: difunde-se primeiro (quatro passa-tudo) e depois anda na rede.
    const float quer = juce::jmin (1.2f, r.espaco * espaco + (a.espaco > 5.0f ? 0.05f * (a.espaco - 5.0f) : 0.0f));
    espacoNow += daTaxa.espacoSuave * (quer - espacoNow);
    if (faltaMod-- <= 0)
    {
        faltaMod = 31;
        static constexpr double hz[] { 0.31, 0.43, 0.57, 0.71 };
        for (size_t i = 0; i < 4; ++i)
        {
            anda (redeFase[i], 32.0 * hz[i] / rate);
            redeMod[i] = 9.0f + 7.0f * seno (redeFase[i]);
        }
    }
    float x = 0.5f * (e + d);
    for (size_t i = 0; i < difusa.size(); ++i)
    {
        auto& l = difusa[i];
        auto& p = difusaPos[i];
        const float g = 0.62f, s = l[(size_t) p], v = x - g * s;
        l[(size_t) p] = v;
        x = s + g * v;
        if (++p >= (int) l.size())
            p = 0;
    }
    float y[8];
    for (size_t i = 0; i < 8; ++i)
    {
        const int n = (int) rede[i].size();
        const float s = i < 4 ? le (rede[i], redePos[i], (float) n - 40.0f * daTaxa.mod + redeMod[i] * daTaxa.mod) : rede[i][(size_t) redePos[i]];
        redeLp[i] += daTaxa.redeLp * (s - redeLp[i]);
        redeHp[i] += daTaxa.redeHp * (redeLp[i] - redeHp[i]);
        y[i] = redeLp[i] - redeHp[i];
    }
    for (int s = 1; s < 8; s *= 2)
        for (int i = 0; i < 8; i += 2 * s)
            for (int j = i; j < i + s; ++j)
            {
                const float u = y[j], w = y[j + s];
                y[j] = (u + w) * 0.70710678f;
                y[j + s] = (u - w) * 0.70710678f;
            }
    const float lado = 0.35f * (e - d);
    for (size_t i = 0; i < 8; ++i)
    {
        rede[i][(size_t) redePos[i]] = r.tamanho * y[i] + 0.33f * (x + ((i & 1) != 0 ? -lado : lado)) + 1.0e-20f;
        if (++redePos[i] >= (int) rede[i].size())
            redePos[i] = 0;
    }
    e += espacoNow * 0.62f * (y[0] + y[2] - y[5] + y[7]);
    d += espacoNow * 0.62f * (y[1] + y[3] - y[4] - y[6]);
}

// (v1.28) O acerto de cada som para ficarem todos ao mesmo volume (dB, pela ordem da lista): medido com as quatro gravações do utilizador e uns
// acordes sintéticos, o Synth sozinho, no volume pesado para o ouvido (K). Os pads ficam, em média, onde estavam. Não passa dos 3 dB: os baixos
// tocam uma nota só, e o que num solo sobra, num acorde falta.
static constexpr float acertoDb[] { -0.4f, 0.4f, 0.4f, -0.2f, -0.1f, 0.1f, 0.0f, -0.2f, 0.2f, 0.1f, -0.1f, 0.3f, -1.0f, -0.9f, -0.2f, -0.6f, -0.7f, -0.1f, -0.9f, -0.2f, -0.7f, -0.5f,
                                    -0.1f, 0.1f, -0.7f, 0.2f, -0.8f, -0.8f, -0.3f, -0.4f, 0.2f, -0.4f, -0.2f, -0.3f, -1.7f, 0.3f, -0.2f, 0.1f, -0.4f, -0.2f, -0.8f, -1.0f, -0.6f, -0.6f, -1.1f, -3.0f };

void SintePoli::process (const float* guitarra, float* esquerda, float* direita, int total, const Ajustes& a)
{
    const float passoSom = (float) (1.0 / (0.008 * rate)), kDc = (float) (juce::MathConstants<double>::twoPi * 18.0 / rate), sobe = (float) (1.0 - std::exp (-1.0 / (0.001 * rate))), desce = (float) (1.0 - std::exp (-1.0 / (0.04 * rate)));
    const auto& lista = receitas();
    ouvido.setMetade (a.leve >= 2);
    if (aMao && somAgora != a.som && std::none_of (vozes.begin(), vozes.end(), [] (const Voz& v) { return v.viva; }))
        somAgora = a.som;   // nada a soar: muda já, para não comer a primeira nota
    for (int feito = 0; feito < total;)
    {
        // As fatias são sempre as mesmas, seja qual for o tamanho do bloco do anfitrião: o que muda, muda no princípio de cada uma.
        const int n = juce::jmin (fatia - naFatia, total - feito);
        const int qual = juce::jlimit (0, (int) lista.size() - 1, somAgora);
        const auto& r = lista[(size_t) qual];
        const float acerto = a.igual ? std::pow (10.0f, 0.05f * acertoDb[qual]) : 1.0f;
        if (naFatia == 0)
        {
            if (aMao)
            {
                geralAlvo = geral = 1.0f;
                for (auto& v : vozes)
                    if (v.viva && ! v.solta && (v.segura -= fatia) <= 0)
                        v.solta = true;
                if (numPedidas > 0 && somAgora == a.som)
                    tocaPedidas (r, a);
            }
            if (haNotas)
            {
                haNotas = false;
                atribui (r, a);
                geralAlvo = std::pow (juce::jlimit (1.0e-5f, 1.0f, 5.0f * guitarraEnv), 0.4f);
            }
            for (auto& v : vozes)
                if (v.viva)
                {
                    // A altura segue a corda (ou desliza, nos sons de uma nota só).
                    v.hz *= std::pow (v.alvo / v.hz, r.desliza > 0.0f ? 1.0f - std::exp (-(float) fatia / (r.desliza * (float) rate)) : daTaxa.altura);
                    v.idade = juce::jmin (v.idade + 1, 1 << 20);
                    acerta (v, v.c[0], r.a, a);
                    if (r.b.osc != nada)
                        acerta (v, v.c[1], r.b, a);
                }
        }
        float e[fatia] {}, d[fatia] {};
        for (auto& v : vozes)
        {
            if (! v.viva)
                continue;
            float ve[fatia] {}, vd[fatia] {};
            bool soa = tocaCamada (v, 0, r.a, a, n, ve, vd);
            if (r.b.osc != nada)
                soa = tocaCamada (v, 1, r.b, a, n, ve, vd) || soa;
            if (! soa)
                v.viva = false;
            const float alvo = v.forca * (a.sustentacao + (1.0f - a.sustentacao) * v.corda), antes = v.nivel;
            v.nivel += (1.0f - std::exp (-220.0f * (float) n / (float) rate)) * (alvo - v.nivel);
            const float passo = (v.nivel - antes) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                const float g = antes + passo * (float) (i + 1);
                e[i] += ve[i] * g;
                d[i] += vd[i] * g;
            }
        }
        for (int i = 0; i < n; ++i)
        {
            if (! aMao)
            {
                const float x = guitarra[feito + i], ax = std::abs (x);
                guitarraEnv += (ax > guitarraEnv ? sobe : desce) * (ax - guitarraEnv);
                haNotas = ouvido.push (x) || haNotas;
            }
            if (somAgora != a.som)
            {
                somGanho -= passoSom;
                if (somGanho <= 0.0f)
                    somGanho = 0.0f;
            }
            else if (somGanho < 1.0f)
                somGanho = juce::jmin (1.0f, somGanho + passoSom);
            geral += daTaxa.geral * (juce::jmax (geralAlvo, geral * (a.sustentacao > 0.5f ? daTaxa.geralCai : 0.0f)) - geral);
            // (as ondas de pulso têm uma componente contínua: tira-se)
            dcE += kDc * (e[i] - dcE);
            dcD += kDc * (d[i] - dcD);
            const float volume = 0.27f * r.ganho * geral;
            float ee = (e[i] - dcE) * volume, dd = (d[i] - dcD) * volume;
            efeitos (r, a, ee, dd);
            cauda = juce::jmax (cauda * daTaxa.caudaCai, std::abs (ee) + std::abs (dd));
            esquerda[feito + i] = somGanho * acerto * ee;
            direita[feito + i] = somGanho * acerto * dd;
        }
        naFatia = (naFatia + n) % fatia;
        feito += n;
        if (somAgora != a.som && somGanho <= 0.0f && naFatia == 0)
        {
            somAgora = a.som;
            for (auto& v : vozes)
                v = {};
        }
    }
}
}
