#pragma once

// A régua do amp nativo: o passo 0 do plano de docs/dsp/pesquisa-amps.md (ver docs/dsp/08-regua-amp.md).
// Corre à mão, não entra nos testes normais (só as contas têm testes rápidos, em testaReguaAmp):
//
//   BactoneTeste --amp-regua [--nam modelo.nam] [--rapido] [--saida relatorio.md]
//     1. A entrada em volts e em dBu (com um NAM que traga 'input_level_dbu': o ganho a dar-lhe para os
//        dois verem o mesmo sinal físico).
//     2. Um andar de triodo do amp (a tabela e os filtros de Source/AmpNativo.cpp) contra uma referência
//        de circuito: o mesmo andar resolvido nó a nó, pelo método de Newton em cada amostra, a 768 kHz,
//        com o que o amp não tem (o condensador de cátodo a carregar, as capacidades da válvula dentro
//        do circuito, uma válvula medida). O erro é o ESR (erro a dividir pelo sinal), como no treino do
//        NAM, simples e com pré-ênfase.
//     3. Rajadas: quanto o amp encolhe durante uma nota forte e quanto demora a voltar depois dela.
//     4. O fator de crista (pico contra RMS) da frase da guitarra sintética, com o Drive de 0 a 10.
//     5. Com --nam: o mesmo no modelo, e o ESR do nativo contra ele.
//
//   BactoneTeste --regua-despeja pasta
//     A referência de circuito de três casos fixos (um CSV cada, a 768 kHz), para a
//     conferir com um simulador de circuitos a sério (Testes/referencia/confere-spice.py, com o ngspice).
//
// Inclui-se no Teste.cpp depois do ComparaAmp.h (usa as contas e as opções dele).

#include "../Source/AmpNativo.h"
#include "GuitarraSintetica.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace reguaAmp
{
    using Vec = std::vector<float>;
    using VecD = std::vector<double>;
    using AN = ampnativo::Amp;
    using comparaAmp::U;
    constexpr double taxa = 48000.0;
    constexpr int fatorAmp = 4, fatorRef = 16;   // o andar do amp a 192 kHz (a taxa de dentro), a referência a 768 kHz
    constexpr double pi2 = juce::MathConstants<double>::twoPi;

    inline double db10 (double p) { return 10.0 * std::log10 (std::max (1.0e-30, p)); }
    inline double db20 (double g) { return 20.0 * std::log10 (std::max (1.0e-15, g)); }

    // --- A entrada: volts e dBu ---

    // 0 dBu são 0,7746 V eficazes. Os dBu de um seno com 'v' volts de pico.
    inline double dbuDeVoltsDePico (double v) { return db20 (v / std::sqrt (2.0) / 0.7745966692414834); }
    // Os dBu de um seno com os picos a 0 dBFS, pela calibração do amp nativo (Amp::voltsPorUnidade).
    inline double dbuDoNativo() { return dbuDeVoltsDePico (AN::voltsPorUnidade); }
    // Um NAM diz a quantos dBu corresponde 0 dBFS na captura ('input_level_dbu'). O ganho (dB) a dar-lhe
    // à entrada para ver a mesma guitarra, em volts, que o amp nativo vê.
    inline double ganhoParaNam (double dbuDoNam) { return dbuDoNativo() - dbuDoNam; }
    // Lê 'input_level_dbu' dos metadados de um .nam (false se o ficheiro não o traz).
    inline bool nivelDoNam (const juce::File& f, double& dbu)
    {
        const auto v = juce::JSON::parse (f);
        const auto nivel = v["metadata"]["input_level_dbu"];
        if (! (nivel.isDouble() || nivel.isInt() || nivel.isInt64()))
            return false;
        dbu = (double) nivel;
        return true;
    }

    // --- O ESR (error-to-signal ratio): a energia do erro a dividir pela do alvo ---

    template <typename V>
    double esr (const V& alvo, const V& y, size_t ini, size_t fim)
    {
        double erro = 0.0, sinal = 0.0;
        fim = std::min (fim, std::min (alvo.size(), y.size()));
        for (size_t i = ini; i < fim; ++i)
        {
            const double d = (double) alvo[i] - (double) y[i];
            erro += d * d;
            sinal += (double) alvo[i] * (double) alvo[i];
        }
        return erro / std::max (1.0e-30, sinal);
    }
    // A pré-ênfase do treino das redes de amps: y[n] = x[n] - 0,95 x[n-1] (pesa os agudos, onde o ouvido
    // dá pelo erro e a energia é pouca).
    template <typename V>
    V comPreEnfase (const V& x, double coef = 0.95)
    {
        V y (x.size());
        double ant = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            y[i] = (typename V::value_type) ((double) x[i] - coef * ant);
            ant = (double) x[i];
        }
        return y;
    }
    // O ganho g que torna |alvo - g y| o mais pequeno possível.
    template <typename V>
    double ganhoMelhor (const V& alvo, const V& y, size_t ini, size_t fim)
    {
        double ay = 0.0, yy = 0.0;
        fim = std::min (fim, std::min (alvo.size(), y.size()));
        for (size_t i = ini; i < fim; ++i)
        {
            ay += (double) alvo[i] * (double) y[i];
            yy += (double) y[i] * (double) y[i];
        }
        return ay / std::max (1.0e-30, yy);
    }

    // O nível (dB) da componente de 'hz' em dois ciclos centrados em t, com janela de Hann: só o seno (um
    // salto de contínua e o que os filtros deixam a soar depois de uma nota forte ficam de fora).
    template <typename V>
    double nivelDoSeno (const V& y, double hz, double t, double fs = 48000.0)
    {
        const int centro = (int) std::lround (t * fs), meio = (int) std::lround (fs / hz);
        double re = 0.0, im = 0.0, soma = 0.0;
        for (int k = -meio; k < meio; ++k)
        {
            const int i = centro + k;
            if (i < 0 || i >= (int) y.size())
                continue;
            const double w = 0.5 + 0.5 * std::cos (0.5 * pi2 * (double) k / (double) meio);
            const double fase = pi2 * hz * (double) i / fs;
            re += w * (double) y[(size_t) i] * std::cos (fase);
            im += w * (double) y[(size_t) i] * std::sin (fase);
            soma += w;
        }
        return db20 (2.0 * std::sqrt (re * re + im * im) / std::max (1.0e-30, soma));
    }
    // Um passa-altos de 1.ª ordem (o condensador de acoplamento que vem a seguir a uma placa).
    inline VecD semContinua (const VecD& x, double hz = 20.0, double fs = 48000.0)
    {
        VecD y (x.size());
        const double k = 1.0 - std::exp (-pi2 * hz / fs);
        double z = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            z += k * (x[i] - z);
            y[i] = x[i] - z;
        }
        return y;
    }

    // --- Para 48 kHz: um passa-baixo de fase linear (sinc com janela de Kaiser) e uma amostra em cada 'fator' ---

    inline double bessel0 (double x)
    {
        double soma = 1.0, termo = 1.0;
        for (int k = 1; k < 80; ++k)
        {
            termo *= (x / (2.0 * k)) * (x / (2.0 * k));
            soma += termo;
            if (termo < 1.0e-17 * soma)
                break;
        }
        return soma;
    }
    // 'taps' ímpar; o corte em fração da taxa; ganho 1 em contínua.
    inline VecD kaiserSinc (int taps, double corte, double beta = 9.0)
    {
        VecD h ((size_t) taps);
        const int c = (taps - 1) / 2;
        double soma = 0.0;
        for (int i = 0; i < taps; ++i)
        {
            const double t = (double) (i - c);
            const double s = i == c ? 2.0 * corte : std::sin (pi2 * corte * t) / (0.5 * pi2 * t);
            const double r = t / (double) c;
            h[(size_t) i] = s * bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (beta);
            soma += h[(size_t) i];
        }
        for (auto& v : h)
            v /= soma;
        return h;
    }
    // Corte a 21 kHz, o filtro centrado (sem atraso). 'adianta': o atraso conhecido de quem se mede, em
    // amostras à taxa de cima (tira-se).
    inline VecD para48k (const VecD& x, int fator, int adianta = 0)
    {
        const int taps = 48 * fator + 1;   // 24 amostras a 48 kHz para cada lado
        const auto h = kaiserSinc (taps, 21000.0 / (taxa * fator));
        const int c = (taps - 1) / 2, n = (int) x.size();
        VecD y ((size_t) (n / fator));
        for (int j = 0; j < (int) y.size(); ++j)
        {
            const int centro = j * fator + adianta;
            const int k0 = std::max (0, centro - c), k1 = std::min (n - 1, centro + c);
            double s = 0.0;
            for (int k = k0; k <= k1; ++k)
                s += h[(size_t) (centro + c - k)] * x[(size_t) k];
            y[(size_t) j] = s;
        }
        return y;
    }

    // --- A referência de circuito de um andar de triodo ---
    //
    //   entrada ──Cc──(a)──Rs──(g)        B+ ──Rp──(p) ── saída
    //                  │         válvula: Ia (placa→cátodo), Ig (grelha→cátodo)
    //                  Rg                  (k) ── Rk ║ Ck ── massa
    //                  │                   Cgp entre a grelha e a placa, Cgk entre a grelha e o cátodo
    //                massa
    //
    // As válvulas: 0 a do amp (corrente de placa de Koren, corrente de grelha de Child-Langmuir, com as
    // constantes de Source/AmpNativo.cpp); 1 a 3 o triodo de K. Dempwolf e U. Zölzer («A physically-motivated
    // triode model for circuit simulations», DAFx 2011), com os três conjuntos de parâmetros de 12AX7
    // medidas que estão no AudioTK (BSD): Ik = G (ln(1 + e^(C (Vak/mu + Vgk))) / C)^gama,
    // Ig = Ig0 + Gg (ln(1 + e^(Cg Vgk)) / Cg)^xi, Ia = Ik - Ig.
    constexpr int numValvulas = 4;
    inline const char* nomeDaValvula (int v)
    {
        static const char* const nomes[numValvulas] = { "Koren + Child-Langmuir (a do amp)", "Dempwolf 1", "Dempwolf 2", "Dempwolf 3" };
        return nomes[juce::jlimit (0, numValvulas - 1, v)];
    }
    inline void correntes (int valvula, double vgk, double vak, double& ia, double& ig)
    {
        if (valvula <= 0)
        {
            constexpr double kGrelha = 2.0e-4, contacto = 0.2;
            ig = vgk > -contacto ? kGrelha * std::pow (vgk + contacto, 1.5) : 0.0;
            ia = ampnativo::correnteKoren (vgk, vak);
            return;
        }
        struct P { double G, mu, gama, C, Gg, xi, Cg, Ig0; };
        static const P ps[3] = {
            { 1.371e-3, 83.9, 1.349, 4.56, 3.263e-4, 1.156, 11.99, 3.917e-8 },
            { 2.242e-3, 103.2, 1.26, 3.40, 6.177e-4, 1.314, 9.901, 8.025e-8 },
            { 2.173e-3, 100.2, 1.28, 3.19, 5.911e-4, 1.358, 11.76, 4.527e-8 },
        };
        const auto& p = ps[std::min (2, valvula - 1)];
        auto lnExp = [] (double a) { return a > 30.0 ? a : std::log1p (std::exp (a)); };
        const double ik = p.G * std::pow (lnExp (p.C * (vak / p.mu + vgk)) / p.C, p.gama);
        ig = p.Ig0 + p.Gg * std::pow (lnExp (p.Cg * vgk) / p.Cg, p.xi);
        ia = ik - ig;
    }

    struct Circuito
    {
        double bMais = 250.0, rp = 100.0e3, rk = 1.5e3;
        double ck = 22.0e-6;   // o condensador do cátodo; 0: não há; < 0: o cátodo parado no repouso (o desacoplamento ideal do amp)
        double rs = 68.0e3, rg = 1.0e6, cc = 15.9e-9;
        double cgp = 0.0, cgk = 0.0;   // as capacidades da válvula (o efeito de Miller dentro do circuito); 0: sem elas
        int valvula = 0;
        // Como a tabela do amp faz as contas (Source/AmpNativo.cpp, fazCurva): a corrente de grelha contra
        // o cátodo em repouso, e sem passar pela resistência do cátodo. Num andar com o cátodo parado é o
        // mesmo; num sem condensador (o «frio») o cátodo sobe com a grelha e não é. Só para diagnóstico.
        bool grelhaNoRepouso = false;
    };
    // As capacidades de uma 12AX7 com o casquilho e os fios (as da tabela do Guitarix): grelha-placa e grelha-cátodo.
    constexpr double cgpTipica = 2.4e-12, cgkTipica = 2.3e-12;

    struct Solucao
    {
        VecD placa;                 // a placa em relação ao repouso (volts)
        double vp0 = 0.0, vk0 = 0.0, vkMin = 0.0, vkMax = 0.0;
        int iterMax = 0;
        bool convergiu = true;
    };

    // J d = -F, eliminação de Gauss com pivô parcial. false se a matriz for singular.
    inline bool resolve4 (double J[4][4], const double F[4], double d[4])
    {
        double m[4][5];
        for (int i = 0; i < 4; ++i)
        {
            for (int j = 0; j < 4; ++j)
                m[i][j] = J[i][j];
            m[i][4] = -F[i];
        }
        for (int c = 0; c < 4; ++c)
        {
            int p = c;
            for (int i = c + 1; i < 4; ++i)
                if (std::abs (m[i][c]) > std::abs (m[p][c]))
                    p = i;
            if (std::abs (m[p][c]) < 1.0e-300)
                return false;
            if (p != c)
                for (int j = 0; j < 5; ++j)
                    std::swap (m[p][j], m[c][j]);
            for (int i = c + 1; i < 4; ++i)
            {
                const double f = m[i][c] / m[c][c];
                for (int j = c; j < 5; ++j)
                    m[i][j] -= f * m[c][j];
            }
        }
        for (int i = 3; i >= 0; --i)
        {
            double s = m[i][4];
            for (int j = i + 1; j < 4; ++j)
                s -= m[i][j] * d[j];
            d[i] = s / m[i][i];
        }
        return true;
    }

    // Resolve o circuito amostra a amostra: a regra dos trapézios nos condensadores e o método de Newton
    // nas quatro tensões (a, grelha, cátodo, placa), a partir do ponto de repouso.
    inline Solucao resolve (const Circuito& c, const VecD& vin, double fs)
    {
        Solucao s;
        double va = 0.0, vg = 0.0, vk = 1.0, vp = 0.6 * c.bMais;
        double vinAnt = 0.0, vaAnt = 0.0, vgAnt = 0.0, vkAnt = 0.0, vpAnt = 0.0;
        double iCc = 0.0, iGp = 0.0, iGk = 0.0, iCk = 0.0;   // as correntes dos condensadores no passo anterior
        double gCc = 0.0, gGp = 0.0, gGk = 0.0, gCk = 0.0;   // 2C/T; 0: em contínua (os condensadores abertos)
        bool catodoFixo = false;
        double vkFixo = 0.0, vkRepouso = 0.0;
        bool grelhaSolta = false;   // 'grelhaNoRepouso', depois de achado o repouso

        auto passo = [&] (double v)
        {
            int it = 1;
            for (; it <= 80; ++it)
            {
                const double vgk = vg - vk, vak = vp - vk;
                double ia, ig, ia2, ig2, ia3, ig3;
                correntes (c.valvula, vgk, vak, ia, ig);
                constexpr double hg = 1.0e-6, ha = 1.0e-4;
                correntes (c.valvula, vgk + hg, vak, ia2, ig2);
                correntes (c.valvula, vgk, vak + ha, ia3, ig3);
                const double dIaG = (ia2 - ia) / hg, dIaA = (ia3 - ia) / ha;
                double dIgG = (ig2 - ig) / hg;
                // A grelha «solta» do cátodo: a corrente dela só depende da grelha e não entra no cátodo.
                const double noCatodo = grelhaSolta ? 0.0 : 1.0;
                if (grelhaSolta)
                {
                    double nada, igMais;
                    correntes (c.valvula, vg - vkRepouso, vak, nada, ig);
                    correntes (c.valvula, vg - vkRepouso + hg, vak, nada, igMais);
                    dIgG = (igMais - ig) / hg;
                }
                const double icc = gCc * ((v - va) - (vinAnt - vaAnt)) - iCc;
                const double igp = gGp * ((vg - vp) - (vgAnt - vpAnt)) - iGp;
                const double igk = gGk * ((vg - vk) - (vgAnt - vkAnt)) - iGk;
                const double ick = gCk * (vk - vkAnt) - iCk;
                const double F[4] = { icc - va / c.rg - (va - vg) / c.rs,
                                      (va - vg) / c.rs - ig - igp - igk,
                                      catodoFixo ? vk - vkFixo : ia + noCatodo * ig + igk - vk / c.rk - ick,
                                      (c.bMais - vp) / c.rp + igp - ia };
                double J[4][4] = {
                    { -gCc - 1.0 / c.rg - 1.0 / c.rs, 1.0 / c.rs, 0.0, 0.0 },
                    { 1.0 / c.rs, -1.0 / c.rs - dIgG - gGp - gGk, noCatodo * dIgG + gGk, gGp },
                    { 0.0, dIaG + noCatodo * dIgG + gGk, -dIaG - dIaA - noCatodo * dIgG - gGk - 1.0 / c.rk - gCk, dIaA },
                    { 0.0, gGp - dIaG, dIaG + dIaA, -1.0 / c.rp - gGp - dIaA },
                };
                if (catodoFixo)
                {
                    J[2][0] = J[2][1] = J[2][3] = 0.0;
                    J[2][2] = 1.0;
                }
                double d[4];
                if (! resolve4 (J, F, d))
                {
                    s.convergiu = false;
                    break;
                }
                // Passos presos (a grelha e o cátodo a 1 V, a placa e o nó de entrada a 40 V), na mesma direção.
                const double maximo[4] = { 40.0, 1.0, 1.0, 40.0 };
                double escala = 1.0;
                bool preso = false;
                for (int i = 0; i < 4; ++i)
                    if (std::abs (d[i]) > maximo[i])
                    {
                        escala = std::min (escala, maximo[i] / std::abs (d[i]));
                        preso = true;
                    }
                va += escala * d[0];
                vg += escala * d[1];
                vk += escala * d[2];
                vp += escala * d[3];
                if (! preso && std::max (std::max (std::abs (d[0]), std::abs (d[1])), std::max (std::abs (d[2]), std::abs (d[3]))) < 1.0e-9)
                    break;
            }
            if (it > 80)
                s.convergiu = false;
            // O que os condensadores levam para o passo seguinte.
            iCc = gCc * ((v - va) - (vinAnt - vaAnt)) - iCc;
            iGp = gGp * ((vg - vp) - (vgAnt - vpAnt)) - iGp;
            iGk = gGk * ((vg - vk) - (vgAnt - vkAnt)) - iGk;
            iCk = gCk * (vk - vkAnt) - iCk;
            vinAnt = v;
            vaAnt = va;
            vgAnt = vg;
            vkAnt = vk;
            vpAnt = vp;
            return it;
        };

        passo (0.0);   // o repouso (em contínua)
        s.vp0 = vp;
        s.vk0 = s.vkMin = s.vkMax = vk;
        iCc = iGp = iGk = iCk = 0.0;
        gCc = 2.0 * c.cc * fs;
        gGp = 2.0 * c.cgp * fs;
        gGk = 2.0 * c.cgk * fs;
        gCk = c.ck > 0.0 ? 2.0 * c.ck * fs : 0.0;
        catodoFixo = c.ck < 0.0;
        vkFixo = vkRepouso = vk;
        grelhaSolta = c.grelhaNoRepouso;

        s.placa.resize (vin.size());
        for (size_t i = 0; i < vin.size(); ++i)
        {
            s.iterMax = std::max (s.iterMax, passo (vin[i]));
            s.placa[i] = vp - s.vp0;
            s.vkMin = std::min (s.vkMin, vk);
            s.vkMax = std::max (s.vkMax, vk);
        }
        return s;
    }

    // O circuito que corresponde a um andar do amp: o condensador de acoplamento vem do passa-altos e da
    // resistência de fuga; 'ck' e as capacidades da válvula são à escolha (ver Circuito).
    inline Circuito circuitoDe (const AN::AndarSolto& a, double ck, bool millerNoCircuito, int valvula)
    {
        Circuito c;
        c.bMais = a.triodo.bMais;
        c.rp = a.triodo.rp;
        c.rk = a.triodo.rk;
        c.rs = a.triodo.rs;
        c.rg = a.bloqueio;
        c.cc = 1.0 / (pi2 * a.hpHz * a.bloqueio);
        c.ck = a.triodo.desacoplado ? ck : 0.0;
        c.cgp = millerNoCircuito ? cgpTipica : 0.0;
        c.cgk = millerNoCircuito ? cgkTipica : 0.0;
        c.valvula = valvula;
        return c;
    }

    // --- Os sinais (funções do tempo, para amostrar às duas taxas) ---

    using Sinal = std::function<double (double)>;
    inline VecD amostra (const Sinal& s, double duracao, double fs)
    {
        VecD x ((size_t) (duracao * fs));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = s ((double) i / fs);
        return x;
    }
    // De 0 a 1 entre t0 e t0 + rampa (cosseno levantado).
    inline double subida (double t, double t0, double rampa)
    {
        const double u = (t - t0) / rampa;
        return u <= 0.0 ? 0.0 : u >= 1.0 ? 1.0 : 0.5 - 0.5 * std::cos (0.5 * pi2 * u);
    }
    // Um seno que entra em 5 ms.
    inline Sinal senoDe (double hz, double pico)
    {
        return [hz, pico] (double t) { return pico * subida (t, 0.0, 0.005) * std::sin (pi2 * hz * t); };
    }
    // Um seno fraco com um bocado forte no meio (de t0 a t1), com 1 ms nas mudanças.
    inline Sinal rajadaDe (double hz, double fraco, double forte, double t0, double t1)
    {
        return [=] (double t)
        {
            const double a = fraco + (forte - fraco) * (subida (t, t0, 0.001) - subida (t, t1, 0.001));
            return a * subida (t, 0.0, 0.005) * std::sin (pi2 * hz * t);
        };
    }

    // --- O andar do amp contra a referência ---

    inline VecD andarDoAmp (const AN::AndarSolto& a, VecD vin)
    {
        AN::andarSozinho (a, taxa * fatorAmp, vin.data(), (int) vin.size());
        return vin;
    }

    struct ErroAndar
    {
        double esrDb = 0.0, esrPreDb = 0.0;   // 10 log10 do ESR, simples e com pré-ênfase
        double nivelDb = 0.0;                 // o nível do amp contra o da referência
        double catodo = 0.0;                  // quanto o cátodo da referência se mexeu (volts, pico a pico)
        double agudosDb = 0.0;                // os agudos do amp contra os da referência (o nível com pré-ênfase)
        bool convergiu = true;
    };
    // O que se mede: de 'desde' a 'ate' (segundos; 'ate' 0: até ao fim). 'millerNaReferencia': a referência
    // leva à saída o mesmo passa-baixo de Miller do andar do amp (para medir só o resto). 'acertaGanho': o
    // amp com o ganho que mais o aproxima da referência (para comparar a forma com outra válvula, não o nível).
    struct Medida
    {
        double duracao = 0.35, desde = 0.2, ate = 0.0;
        bool millerNaReferencia = true, acertaGanho = false;
    };

    // O corte do passa-baixo que as capacidades da válvula fazem com pouco sinal: a de entrada
    // (Cgk + Cgp (1 + ganho), o efeito de Miller) contra as resistências que alimentam a grelha.
    inline double millerEquivalenteHz (const Circuito& c, double ganho)
    {
        const double cEntrada = c.cgk + c.cgp * (1.0 + std::abs (ganho));
        const double r = c.rs * c.rg / (c.rs + c.rg);
        return 1.0 / (pi2 * r * cEntrada);
    }
    // As duas saídas a 48 kHz (a referência e o andar do amp), para as medir às fatias.
    struct ParDeSaidas { VecD ref, amp; double catodo = 0.0; bool convergiu = true; };
    inline ParDeSaidas saidasDoAndar (const AN::AndarSolto& a, const Circuito& c, const Sinal& sinal, double duracao, bool millerNaReferencia)
    {
        const double fsRef = taxa * fatorRef, fsAmp = taxa * fatorAmp;
        auto sol = resolve (c, amostra (sinal, duracao, fsRef), fsRef);
        if (millerNaReferencia)
        {
            const double k = 1.0 - std::exp (-pi2 * a.millerHz / fsRef);
            double z = 0.0;
            for (auto& v : sol.placa)
            {
                z += k * (v - z);
                v = z;
            }
        }
        ParDeSaidas p;
        // As duas passam pelo mesmo passa-altos de 20 Hz: é o que o andar seguinte vê (o condensador de
        // acoplamento), e um desvio lento da contínua não se ouve.
        p.ref = semContinua (para48k (sol.placa, fatorRef));
        // O anti-aliasing de 2.ª ordem do andar do amp atrasa uma amostra à taxa de dentro.
        p.amp = semContinua (para48k (andarDoAmp (a, amostra (sinal, duracao, fsAmp)), fatorAmp, 1));
        p.catodo = sol.vkMax - sol.vkMin;
        p.convergiu = sol.convergiu;
        return p;
    }
    inline ErroAndar erroEntre (const ParDeSaidas& p, double desde, double ate, bool acertaGanho)
    {
        const size_t ultimo = std::min (p.ref.size(), p.amp.size()) - 30;
        const size_t ini = (size_t) (desde * taxa), fim = ate > 0.0 ? std::min (ultimo, (size_t) (ate * taxa)) : ultimo;
        auto y = p.amp;
        double pr = 0.0, py = 0.0;
        for (size_t i = ini; i < fim; ++i)
        {
            pr += p.ref[i] * p.ref[i];
            py += y[i] * y[i];
        }
        if (acertaGanho)
        {
            const double g = ganhoMelhor (p.ref, y, ini, fim);
            for (auto& v : y)
                v *= g;
        }
        ErroAndar e;
        e.esrDb = db10 (esr (p.ref, y, ini, fim));
        const auto refPre = comPreEnfase (p.ref), ampPre = comPreEnfase (y);
        e.esrPreDb = db10 (esr (refPre, ampPre, ini, fim));
        double ar = 0.0, ay = 0.0;
        for (size_t i = ini; i < fim; ++i)
        {
            ar += refPre[i] * refPre[i];
            ay += ampPre[i] * ampPre[i];
        }
        e.agudosDb = db10 (ay / std::max (1.0e-30, ar));
        e.nivelDb = db10 (py / std::max (1.0e-30, pr));
        e.catodo = p.catodo;
        e.convergiu = p.convergiu;
        return e;
    }
    inline ErroAndar comparaAndar (const AN::AndarSolto& a, const Circuito& c, const Sinal& sinal, const Medida& m = {})
    {
        return erroEntre (saidasDoAndar (a, c, sinal, m.duracao, m.millerNaReferencia), m.desde, m.ate, m.acertaGanho);
    }

    // Os três tipos de andar do amp (Source/AmpNativo.cpp, 'Curvas').
    struct TipoAndar { const char* nome; ampnativo::Triodo triodo; };
    inline const std::array<TipoAndar, 3>& tiposDeAndar()
    {
        static const std::array<TipoAndar, 3> t { {
            { "quente", { 250.0, 100.0e3, 1.5e3, true, 68.0e3 } },
            { "médio", { 280.0, 100.0e3, 2.7e3, true, 68.0e3 } },
            { "frio", { 250.0, 100.0e3, 10.0e3, false, 100.0e3 } },
        } };
        return t;
    }

    // --- O amp inteiro: rajadas e fator de crista ---

    constexpr double rajadaHz = 240.0;   // 200 amostras por ciclo a 48 kHz
    constexpr double rajadaIni = 0.8, rajadaFim = 1.3, rajadaTotal = 2.3;
    // 0,8 s a -30 dBFS, 0,5 s a -6 dBFS e 1 s a -30 dBFS (as mudanças nos zeros do seno).
    inline Vec sinalDaRajada()
    {
        Vec x ((size_t) (rajadaTotal * taxa));
        const float fraco = (float) juce::Decibels::decibelsToGain (-30.0), forte = (float) juce::Decibels::decibelsToGain (-6.0);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / taxa;
            x[i] = (t >= rajadaIni && t < rajadaFim ? forte : fraco) * (float) std::sin (pi2 * rajadaHz * t);
        }
        return x;
    }
    // O nível (dB) do seno da rajada à volta de t.
    inline double nivelEm (const Vec& y, double t) { return nivelDoSeno (y, rajadaHz, t); }
    struct Rajada
    {
        double atq5 = 0.0, atq50 = 0.0;                  // a nota forte 5 e 50 ms depois de entrar, contra o fim dela (dB)
        double rec5 = 0.0, rec50 = 0.0, rec500 = 0.0;    // o seno fraco 5, 50 e 500 ms depois da nota forte, contra antes dela (dB)
        double ganhoForte = 0.0;                         // o ganho da nota forte (no fim) contra o do seno fraco: a compressão (dB)
    };
    inline Rajada medeRajada (const Vec& y)
    {
        Rajada r;
        const double forte = nivelEm (y, rajadaFim - 0.05), fraco = nivelEm (y, rajadaIni - 0.1);
        r.atq5 = nivelEm (y, rajadaIni + 0.005) - forte;
        r.atq50 = nivelEm (y, rajadaIni + 0.05) - forte;
        r.rec5 = nivelEm (y, rajadaFim + 0.005) - fraco;
        r.rec50 = nivelEm (y, rajadaFim + 0.05) - fraco;
        r.rec500 = nivelEm (y, rajadaFim + 0.5) - fraco;
        r.ganhoForte = (forte - fraco) - 24.0;
        return r;
    }

    struct Crista { double pico = 0.0, rms = 0.0, crista = 0.0; };   // dBFS, dBFS, dB
    // O pico contra o RMS das partes que soam: janelas de 100 ms, só as que ficam a menos de 20 dB da mais forte.
    inline Crista medeCrista (const Vec& y)
    {
        const size_t janela = (size_t) (0.1 * taxa);
        double pico = 0.0, maior = 0.0;
        std::vector<double> pot;
        for (size_t i = 0; i + janela <= y.size(); i += janela)
        {
            double p = 0.0;
            for (size_t k = i; k < i + janela; ++k)
                p += (double) y[k] * (double) y[k];
            pot.push_back (p / (double) janela);
            maior = std::max (maior, pot.back());
        }
        for (auto v : y)
            pico = std::max (pico, (double) std::abs (v));
        double soma = 0.0;
        int n = 0;
        for (auto p : pot)
            if (p >= maior * 0.01)
            {
                soma += p;
                ++n;
            }
        Crista c;
        c.pico = db20 (pico);
        c.rms = db10 (soma / std::max (1, n));
        c.crista = c.pico - c.rms;
        return c;
    }

    inline Vec fraseDaGuitarra()
    {
        const auto b = sintetica::frase (taxa);
        return Vec (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    }

    // O ESR do nativo contra um NAM com o mesmo sinal: procura-se o atraso (até 48 amostras para cada lado,
    // pela correlação) e o ganho que mais os aproximam.
    struct ErroNam { double esrDb = 0.0, esrPreDb = 0.0, ganhoDb = 0.0; int atraso = 0; };
    inline ErroNam contraNam (const Vec& nam, const Vec& nativo)
    {
        const int n = (int) std::min (nam.size(), nativo.size()), margem = 48;
        int melhor = 0;
        double maior = -1.0e300;
        for (int d = -margem; d <= margem; ++d)
        {
            double s = 0.0;
            for (int i = margem; i < n - margem; i += 2)
                s += (double) nam[(size_t) i] * (double) nativo[(size_t) (i + d)];
            if (std::abs (s) > maior)
            {
                maior = std::abs (s);
                melhor = d;
            }
        }
        Vec y ((size_t) n, 0.0f);
        for (int i = margem; i < n - margem; ++i)
            y[(size_t) i] = nativo[(size_t) (i + melhor)];
        const size_t ini = (size_t) margem, fim = (size_t) (n - margem);
        const double g = ganhoMelhor (nam, y, ini, fim);
        for (auto& v : y)
            v = (float) (g * v);
        ErroNam e;
        e.atraso = melhor;
        e.ganhoDb = db20 (std::abs (g));
        e.esrDb = db10 (esr (nam, y, ini, fim));
        e.esrPreDb = db10 (esr (comPreEnfase (nam), comPreEnfase (y), ini, fim));
        return e;
    }

    // --- O relatório ---

    inline juce::String n1 (double v) { return juce::String (v, 1); }
    inline juce::String s1 (double v) { return (v >= 0.05 ? "+" : "") + juce::String (v, 1); }

    inline int mostra (int argc, char** argv)
    {
        using comparaAmp::valorDe;
        using comparaAmp::temOpcao;
        const bool rapido = temOpcao (argc, argv, "--rapido");
        juce::String md;
        auto diz = [&md] (const juce::String& t)
        {
            md << t;
            std::printf ("%s", t.toRawUTF8());
            std::fflush (stdout);
        };

        diz (U ("# Régua do amp nativo (Tonedraw ") + JucePlugin_VersionString + ")\n\n");

        // 1. A entrada.
        diz (U ("## Entrada\n\n"));
        diz (U ("- 0 dBFS são ") + juce::String (AN::voltsPorUnidade, 2) + U (" V de pico na grelha do 1.º andar: um seno com os picos a 0 dBFS são ")
             + s1 (dbuDoNativo()) + U (" dBu.\n"));
        std::unique_ptr<NamModel> modelo;
        juce::File ficheiroNam;
        double ganhoNam = 0.0;
        if (valorDe (argc, argv, "--nam").isNotEmpty())
        {
            ficheiroNam = comparaAmp::ficheiroDe (valorDe (argc, argv, "--nam"));
            juce::String erro;
            modelo = NamModel::load (ficheiroNam, taxa, comparaAmp::bloco, erro);
            if (modelo == nullptr)
            {
                std::printf ("Não deu para abrir o modelo %s: %s\n", ficheiroNam.getFullPathName().toRawUTF8(), erro.toRawUTF8());
                return 1;
            }
            double dbu = 0.0;
            if (nivelDoNam (ficheiroNam, dbu))
            {
                ganhoNam = ganhoParaNam (dbu);
                diz (U ("- O modelo `") + ficheiroNam.getFileName() + U ("` diz que 0 dBFS foram ") + s1 (dbu)
                     + U (" dBu na captura: para os dois verem a mesma guitarra dá-se-lhe ") + s1 (ganhoNam)
                     + U (" dB à entrada (é o que se usa aqui; no `--compara-nam`, `--ganho-nam ") + juce::String (ganhoNam, 1) + U ("`).\n"));
            }
            else
                diz (U ("- O modelo `") + ficheiroNam.getFileName() + U ("` não diz o nível da captura (`input_level_dbu`): entra como está.\n"));
        }
        diz ("\n");

        // 2. Um andar contra a referência de circuito.
        diz (U ("## Um andar de triodo contra a referência de circuito\n\n"));
        diz (U ("ESR em dB (10 log10 do erro a dividir pelo sinal; -20 dB = 0,01, o melhor degrau do treino do NAM; entre parênteses, com pré-ênfase). "
                "Seno de 220 Hz, medido depois de 0,2 s, sem a contínua (as duas saídas por um passa-altos de 20 Hz, como as vê o andar seguinte).\n\n"
                "- «Igual»: a referência com o que o amp assume (o cátodo parado nos andares com condensador; o Miller à saída): mede só as contas.\n"
                "- «Ck 22 µF»: o condensador do cátodo a carregar, e quanto o cátodo se mexe.\n"
                "- «Miller»: as capacidades da válvula dentro do circuito, contra o passa-baixo fixo do amp posto no corte que elas dão com pouco sinal.\n"
                "- «Dempwolf»: uma 12AX7 medida em vez da de Koren, com o ganho acertado (compara a forma, não o nível).\n\n"));
        diz (U ("| Andar | Pico à entrada | Igual | Ck 22 µF | Cátodo mexe | Miller | Dempwolf 1 | Dempwolf 2 | Dempwolf 3 |\n"
                "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n"));
        const std::vector<double> picos = rapido ? std::vector<double> { 0.1, 3.0, 30.0 } : std::vector<double> { 0.1, 0.3, 1.0, 3.0, 10.0, 30.0 };
        auto celula = [] (const ErroAndar& e)
        {
            return n1 (e.esrDb) + " (" + n1 (e.esrPreDb) + ")" + (e.convergiu ? "" : " !");
        };
        const juce::String semNada (U ("—"));
        // O andar do amp com o passa-baixo de Miller no corte que as capacidades dão com pouco sinal.
        auto comMillerEquivalente = [] (AN::AndarSolto a)
        {
            a.millerHz = millerEquivalenteHz (circuitoDe (a, -1.0, true, 0), ampnativo::fazCurva (a.triodo).ganho());
            return a;
        };
        Medida semMiller, comGanho;
        semMiller.millerNaReferencia = false;
        comGanho.acertaGanho = true;
        for (const auto& tipo : tiposDeAndar())
        {
            AN::AndarSolto a;
            a.triodo = tipo.triodo;
            const bool temCk = a.triodo.desacoplado;
            for (double pico : picos)
            {
                const auto sinal = senoDe (220.0, pico);
                const auto comCk = comparaAndar (a, circuitoDe (a, 22.0e-6, false, 0), sinal);
                juce::String linha;
                linha << "| " << U (tipo.nome) << " | " << juce::String (pico, 1) << " V | " << celula (comparaAndar (a, circuitoDe (a, -1.0, false, 0), sinal)) << " | "
                      << (temCk ? celula (comCk) : semNada) << " | " << (temCk ? juce::String (comCk.catodo, 2) + " V" : semNada) << " | "
                      << celula (comparaAndar (comMillerEquivalente (a), circuitoDe (a, -1.0, true, 0), sinal, semMiller));
                for (int v = 1; v < numValvulas; ++v)
                    linha << " | " << (rapido && v > 1 ? semNada : celula (comparaAndar (a, circuitoDe (a, -1.0, false, v), sinal, comGanho)));
                diz (linha + " |\n");
            }
        }
        {
            // O andar frio: a tabela do amp faz a corrente de grelha contra o cátodo em repouso.
            AN::AndarSolto a;
            a.triodo = tiposDeAndar()[2].triodo;
            auto c = circuitoDe (a, -1.0, false, 0);
            c.grelhaNoRepouso = true;
            juce::String linha (U ("\nO andar frio (sem condensador no cátodo) contra a referência com a corrente de grelha feita como na tabela do amp "
                                   "(contra o cátodo em repouso, em vez do cátodo que sobe com a grelha):"));
            for (double pico : { 3.0, 10.0, 30.0 })
                linha << " " << juce::String (pico, 0) << " V: " << n1 (comparaAndar (a, c, senoDe (220.0, pico)).esrDb) << " dB;";
            diz (linha.dropLastCharacters (1) + ".\n");
        }
        {
            // O Miller: para que lado é a diferença (os agudos do amp contra os do circuito).
            AN::AndarSolto a;
            a.triodo = tiposDeAndar()[0].triodo;
            juce::String linha (U ("\nO Miller no andar quente, os agudos do andar do amp contra os do circuito (o nível com pré-ênfase; negativo: o amp mais escuro):"));
            for (double pico : { 1.0, 3.0, 10.0, 30.0 })
                linha << " " << juce::String (pico, 0) << " V: " << s1 (comparaAndar (comMillerEquivalente (a), circuitoDe (a, -1.0, true, 0), senoDe (220.0, pico), semMiller).agudosDb) << " dB;";
            diz (linha.dropLastCharacters (1) + ".\n");
        }
        diz (U ("\nRajada (seno de 220 Hz a 0,3 V, com 0,15 s a 20 V no meio): o que o andar guarda de uma nota para a seguinte. "
                "«ESR»: durante a nota forte e depois dela (até 0,25 s depois). «Volta»: o seno fraco 10, 30, 60 e 150 ms depois da nota forte, "
                "contra antes dela, no andar do amp / na referência (-90: calado).\n\n"
                "| Andar | Referência | ESR durante | ESR depois | Volta 10 ms | 30 ms | 60 ms | 150 ms |\n| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |\n"));
        for (const auto& tipo : tiposDeAndar())
        {
            AN::AndarSolto a;
            a.triodo = tipo.triodo;
            const double t0 = 0.1, t1 = 0.25;
            const auto sinal = rajadaDe (220.0, 0.3, 20.0, t0, t1);
            auto linha = [&] (const char* nome, const ParDeSaidas& p, bool ganho)
            {
                juce::String l = juce::String ("| ") + U (tipo.nome) + " | " + U (nome) + " | " + celula (erroEntre (p, t0, t1, ganho)) + " | " + celula (erroEntre (p, t1, 0.0, ganho));
                const double antesAmp = nivelDoSeno (p.amp, 220.0, t0 - 0.03), antesRef = nivelDoSeno (p.ref, 220.0, t0 - 0.03);
                for (double dt : { 0.01, 0.03, 0.06, 0.15 })
                    l << " | " << s1 (std::max (-90.0, nivelDoSeno (p.amp, 220.0, t1 + dt) - antesAmp)) << " / " << s1 (std::max (-90.0, nivelDoSeno (p.ref, 220.0, t1 + dt) - antesRef));
                diz (l + " |\n");
            };
            linha ("igual", saidasDoAndar (a, circuitoDe (a, -1.0, false, 0), sinal, 0.5, true), false);
            if (a.triodo.desacoplado)
                linha ("Ck 22 µF", saidasDoAndar (a, circuitoDe (a, 22.0e-6, false, 0), sinal, 0.5, true), false);
            linha ("Miller", saidasDoAndar (comMillerEquivalente (a), circuitoDe (a, -1.0, true, 0), sinal, 0.5, false), false);
            if (! rapido)
                linha ("Dempwolf 1", saidasDoAndar (a, circuitoDe (a, -1.0, false, 1), sinal, 0.5, true), true);
        }
        diz ("\n");

        // 3. Rajadas no amp inteiro.
        diz (U ("## Rajadas (o amp inteiro)\n\n"));
        diz (U ("Seno de 240 Hz a -30 dBFS com 0,5 s a -6 dBFS no meio. «Ataque»: o nível 5 e 50 ms depois de a nota forte entrar, contra o fim dela "
                "(positivo: o princípio sai mais alto e depois o amp encolhe). «Volta»: o seno fraco 5, 50 e 500 ms depois da nota forte, contra antes dela "
                "(negativo: o amp ainda está encolhido). «Compressão»: o ganho da nota forte (no fim dela) contra o do seno fraco. "
                "Mede-se só a componente de 240 Hz.\n\n"));
        diz (U ("| Canal | Drive | Compressão | Ataque 5 ms | 50 ms | Volta 5 ms | 50 ms | 500 ms |\n| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |\n"));
        const auto xRajada = sinalDaRajada();
        static const char* const letras[] = { "A", "B" };
        for (int canal = 0; canal < AN::numCanais; ++canal)
            for (int var = 0; var < AN::numVariantes; ++var)
            {
                AN amp (canal, var);
                amp.prepare (taxa, comparaAmp::bloco);
                for (float drive : { 4.0f, 7.0f, 10.0f })
                {
                    AN::Botoes b;
                    b.drive = drive;
                    const auto r = medeRajada (comparaAmp::corre (amp, xRajada, b));
                    diz (juce::String ("| ") + comparaAmp::nomesCanais[canal] + " " + letras[var] + " | " + juce::String ((int) drive) + " | " + s1 (r.ganhoForte) + " | " + s1 (r.atq5) + " | " + s1 (r.atq50)
                         + " | " + s1 (r.rec5) + " | " + s1 (r.rec50) + " | " + s1 (r.rec500) + " |\n");
                }
            }
        if (modelo != nullptr)
        {
            const auto r = medeRajada (comparaAmp::correNam (*modelo, xRajada, ganhoNam));
            diz (juce::String (U ("| NAM | — | ")) + s1 (r.ganhoForte) + " | " + s1 (r.atq5) + " | " + s1 (r.atq50) + " | " + s1 (r.rec5) + " | " + s1 (r.rec50) + " | " + s1 (r.rec500) + " |\n");
        }
        diz ("\n");

        // 4. O fator de crista.
        diz (U ("## Fator de crista (a frase da guitarra sintética, picos a -6 dBFS)\n\n"));
        const auto frase = fraseDaGuitarra();
        const auto cDi = medeCrista (frase);
        diz (U ("A guitarra sozinha: pico ") + n1 (cDi.pico) + U (" dBFS, crista ") + n1 (cDi.crista)
             + U (" dB. Em cada célula: crista (dB) / pico à saída do amp (dBFS, antes do Master e do limitador).\n\n"));
        diz (U ("| Canal | D0 | D2 | D4 | D6 | D8 | D10 |\n| --- | ---: | ---: | ---: | ---: | ---: | ---: |\n"));
        for (int canal = 0; canal < AN::numCanais; ++canal)
            for (int var = 0; var < AN::numVariantes; ++var)
            {
                AN amp (canal, var);
                amp.prepare (taxa, comparaAmp::bloco);
                juce::String linha = juce::String ("| ") + comparaAmp::nomesCanais[canal] + " " + letras[var];
                for (float drive : { 0.0f, 2.0f, 4.0f, 6.0f, 8.0f, 10.0f })
                {
                    AN::Botoes b;
                    b.drive = drive;
                    const auto c = medeCrista (comparaAmp::corre (amp, frase, b));
                    linha << " | " << n1 (c.crista) << " / " << s1 (c.pico);
                }
                diz (linha + " |\n");
            }
        if (modelo != nullptr)
        {
            const auto yNam = comparaAmp::correNam (*modelo, frase, ganhoNam);
            const auto c = medeCrista (yNam);
            diz (U ("\nO modelo NAM com a mesma frase: crista ") + n1 (c.crista) + U (" dB, pico ") + s1 (c.pico) + U (" dBFS.\n\n"));

            // 5. O ESR do nativo contra o NAM.
            diz (U ("## ESR do amp nativo contra o modelo (a mesma frase, com o melhor atraso e o melhor ganho)\n\n"));
            diz (U ("| Canal | Drive | ESR (dB) | Com pré-ênfase | Ganho | Atraso |\n| --- | ---: | ---: | ---: | ---: | ---: |\n"));
            for (int canal = 0; canal < AN::numCanais; ++canal)
            {
                AN amp (canal, 0);
                amp.prepare (taxa, comparaAmp::bloco);
                for (float drive : { 4.0f, 7.0f, 10.0f })
                {
                    AN::Botoes b;
                    b.drive = drive;
                    const auto e = contraNam (yNam, comparaAmp::corre (amp, frase, b));
                    diz (juce::String ("| ") + comparaAmp::nomesCanais[canal] + " A | " + juce::String ((int) drive) + " | " + n1 (e.esrDb) + " | " + n1 (e.esrPreDb)
                         + " | " + s1 (e.ganhoDb) + " dB | " + juce::String (e.atraso) + " |\n");
                }
            }
        }
        diz ("\n");

        if (valorDe (argc, argv, "--saida").isNotEmpty())
        {
            const auto f = comparaAmp::ficheiroDe (valorDe (argc, argv, "--saida"));
            f.getParentDirectory().createDirectory();
            f.replaceWithText (md, false, false, "\n");
            std::printf ("Relatório: %s\n", f.getFullPathName().toRawUTF8());
        }
        return 0;
    }

    // Os casos para conferir com um simulador de circuitos (Testes/referencia/confere-spice.py, com o
    // ngspice): um CSV por caso, a 768 kHz. A 1.ª linha diz o circuito e o sinal; depois, por linha:
    // tempo (s), entrada (V), placa em relação ao repouso (V).
    inline int despeja (const juce::File& pasta)
    {
        struct Caso { const char* nome; int andar; double ck; const char* sinal; Sinal fn; double duracao; };
        const Caso casos[] = {
            { "quente-seno", 0, 22.0e-6, "seno:220:10", senoDe (220.0, 10.0), 0.08 },
            { "frio-seno", 2, 0.0, "seno:220:3", senoDe (220.0, 3.0), 0.08 },
            { "quente-rajada", 0, 22.0e-6, "rajada:220:0.3:20:0.1:0.25", rajadaDe (220.0, 0.3, 20.0, 0.1, 0.25), 0.4 },
        };
        pasta.createDirectory();
        const double fs = taxa * fatorRef;
        bool tudoBem = true;
        for (const auto& caso : casos)
        {
            AN::AndarSolto a;
            a.triodo = tiposDeAndar()[(size_t) caso.andar].triodo;
            const auto c = circuitoDe (a, caso.ck, false, 0);
            const auto vin = amostra (caso.fn, caso.duracao, fs);
            const auto sol = resolve (c, vin, fs);
            const auto destino = pasta.getChildFile (juce::String (caso.nome) + ".csv");
            std::string texto;
            texto.reserve (vin.size() * 44 + 400);
            char linha[400];
            std::snprintf (linha, sizeof (linha), "# bMais=%.9g rp=%.9g rk=%.9g ck=%.9g rs=%.9g rg=%.9g cc=%.9g fs=%.9g duracao=%.9g vp0=%.9g vk0=%.9g sinal=%s\n",
                           c.bMais, c.rp, c.rk, c.ck, c.rs, c.rg, c.cc, fs, caso.duracao, sol.vp0, sol.vk0, caso.sinal);
            texto += linha;
            for (size_t i = 0; i < vin.size(); ++i)
            {
                std::snprintf (linha, sizeof (linha), "%.10g,%.10g,%.10g\n", (double) i / fs, vin[i], sol.placa[i]);
                texto += linha;
            }
            if (! destino.replaceWithData (texto.data(), texto.size()))
            {
                std::printf ("Não deu para escrever %s\n", destino.getFullPathName().toRawUTF8());
                return 1;
            }
            std::printf ("%s: repouso da placa %.3f V e do cátodo %.4f V; %d iterações no pior passo%s\n",
                         caso.nome, sol.vp0, sol.vk0, sol.iterMax, sol.convergiu ? "" : " (não convergiu!)");
            tudoBem = tudoBem && sol.convergiu;
        }
        return tudoBem ? 0 : 1;
    }
}

static void testaReguaAmp()
{
    using namespace reguaAmp;
    {
        VecD a (4800), meio (4800);
        for (size_t i = 0; i < a.size(); ++i)
        {
            a[i] = std::sin (pi2 * 1000.0 * (double) i / taxa);
            meio[i] = 0.5 * a[i];
        }
        verifica (esr (a, a, 0, a.size()) < 1.0e-20 && std::abs (esr (a, meio, 0, a.size()) - 0.25) < 1.0e-9
                      && std::abs (ganhoMelhor (a, meio, 0, a.size()) - 2.0) < 1.0e-9,
                  "régua: o ESR de um sinal contra si próprio é 0, contra metade é 0,25, e o melhor ganho é 2");
        // A pré-ênfase: o mesmo erro pesa mais se for nos agudos.
        VecD grave (4800), agudo (4800);
        for (size_t i = 0; i < a.size(); ++i)
        {
            grave[i] = a[i] + 0.01 * std::sin (pi2 * 200.0 * (double) i / taxa);
            agudo[i] = a[i] + 0.01 * std::sin (pi2 * 8000.0 * (double) i / taxa);
        }
        const double eg = esr (comPreEnfase (a), comPreEnfase (grave), 1, a.size()), ea = esr (comPreEnfase (a), comPreEnfase (agudo), 1, a.size());
        verifica (std::abs (db10 (esr (a, grave, 0, a.size())) - db10 (esr (a, agudo, 0, a.size()))) < 0.1 && db10 (ea) > db10 (eg) + 20.0,
                  "régua: com a pré-ênfase um erro nos 8 kHz pesa mais de 20 dB acima do mesmo erro nos 200 Hz");
    }
    {
        verifica (std::abs (dbuDoNativo() - 5.23) < 0.01 && std::abs (ganhoParaNam (12.5) + 7.27) < 0.01 && std::abs (dbuDeVoltsDePico (0.7745966692 * std::sqrt (2.0))) < 1.0e-6,
                  "régua: 0 dBFS no amp nativo são +5,2 dBu, e um NAM capturado a +12,5 dBu leva -7,3 dB");
        const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("regua-nivel.nam");
        f.replaceWithText ("{\"version\":\"0.5.4\",\"metadata\":{\"input_level_dbu\":12.5,\"loudness\":-18.0},\"architecture\":\"WaveNet\"}");
        const auto semNivel = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("regua-sem-nivel.nam");
        semNivel.replaceWithText ("{\"version\":\"0.5.4\",\"metadata\":{\"loudness\":-18.0}}");
        double dbu = 0.0, outro = 0.0;
        verifica (nivelDoNam (f, dbu) && std::abs (dbu - 12.5) < 1.0e-9 && ! nivelDoNam (semNivel, outro),
                  "régua: lê o nível de entrada (dBu) dos metadados de um NAM e diz quando o ficheiro não o traz");
        f.deleteFile();
        semNivel.deleteFile();
    }
    {
        // Para 48 kHz: um seno de 1 kHz passa igual e um de 30 kHz (que dobraria para os 18 kHz) fica de fora.
        const double fs = taxa * fatorRef;
        VecD x1 ((size_t) (0.05 * fs)), x30 (x1.size());
        for (size_t i = 0; i < x1.size(); ++i)
        {
            x1[i] = std::sin (pi2 * 1000.0 * (double) i / fs);
            x30[i] = std::sin (pi2 * 30000.0 * (double) i / fs);
        }
        const auto y1 = para48k (x1, fatorRef), y30 = para48k (x30, fatorRef);
        double erro = 0.0, resto = 0.0;
        for (size_t j = 100; j + 100 < y1.size(); ++j)
        {
            erro = std::max (erro, std::abs (y1[j] - std::sin (pi2 * 1000.0 * (double) j / taxa)));
            resto = std::max (resto, std::abs (y30[j]));
        }
        std::printf ("      Régua, para 48 kHz: erro num seno de 1 kHz %.1f dB, o que sobra de 30 kHz %.1f dB\n", db20 (erro), db20 (resto));
        verifica (erro < 1.0e-4 && resto < 1.0e-3, "régua: a descida para 48 kHz não mexe em 1 kHz (-80 dB) e tira os 30 kHz (-60 dB)");
    }
    {
        // A referência: o repouso e o ganho com pouco sinal são os da tabela do amp.
        AN::AndarSolto a;
        a.triodo = tiposDeAndar()[0].triodo;
        const auto curva = ampnativo::fazCurva (a.triodo);
        const double fs = taxa * fatorRef;
        const auto vin = amostra (senoDe (1000.0, 0.05), 0.06, fs);
        const auto sol = resolve (circuitoDe (a, -1.0, false, 0), vin, fs);
        double pico = 0.0;
        for (size_t i = sol.placa.size() / 2; i < sol.placa.size(); ++i)
            pico = std::max (pico, std::abs (sol.placa[i]));
        const double ganhoRef = db20 (pico / 0.05), ganhoTabela = db20 (std::abs (curva.ganho()));
        std::printf ("      Régua, andar quente: repouso da placa %.1f V, do cátodo %.2f V; ganho com pouco sinal %.2f dB (tabela %.2f dB); %d iterações\n",
                     sol.vp0, sol.vk0, ganhoRef, ganhoTabela, sol.iterMax);
        verifica (sol.convergiu && std::abs (ganhoRef - ganhoTabela) < 0.15 && sol.vp0 > 100.0 && sol.vp0 < 200.0 && sol.vk0 > 0.8 && sol.vk0 < 2.0,
                  "régua: a referência de circuito dá o repouso e o ganho de pouco sinal da tabela do amp (a menos de 0,15 dB)");

        // Com o que o amp assume (cátodo parado, Miller à saída), o andar do amp é a referência: as contas estão certas.
        reguaAmp::Medida curta;
        curta.duracao = 0.12;
        curta.desde = 0.06;
        const auto pouco = comparaAndar (a, circuitoDe (a, -1.0, false, 0), senoDe (220.0, 1.0), curta);
        const auto muito = comparaAndar (a, circuitoDe (a, -1.0, false, 0), senoDe (220.0, 10.0), curta);
        std::printf ("      Régua, andar do amp contra a referência igual: ESR %.1f dB com 1 V e %.1f dB com 10 V (nível %+.2f e %+.2f dB)\n",
                     pouco.esrDb, muito.esrDb, pouco.nivelDb, muito.nivelDb);
        verifica (pouco.convergiu && muito.convergiu && pouco.esrDb < -40.0 && muito.esrDb < -25.0,
                  "régua: o andar do amp segue a referência com as mesmas hipóteses (ESR abaixo de -40 dB com 1 V e de -25 dB com 10 V)");

        // O que o amp não tem: com o condensador do cátodo a carregar, o cátodo mexe-se com uma nota forte.
        const auto comCk = comparaAndar (a, circuitoDe (a, 22.0e-6, false, 0), senoDe (220.0, 10.0), curta);
        std::printf ("      Régua, com o condensador de cátodo de 22 uF: ESR %.1f dB com 10 V, o cátodo mexe %.2f V\n", comCk.esrDb, comCk.catodo);
        verifica (comCk.convergiu && comCk.catodo > 0.05 && comCk.esrDb > muito.esrDb,
                  "régua: com o condensador do cátodo a carregar o cátodo mexe-se e o erro do amp cresce");
    }
    {
        // As rajadas e a crista, em sinais de que se sabe a resposta.
        const auto x = sinalDaRajada();
        const auto fio = medeRajada (x);
        auto encolhe = x;
        for (size_t i = 0; i < encolhe.size(); ++i)
        {
            const double t = (double) i / taxa;
            if (t >= rajadaIni && t < rajadaFim)
                encolhe[i] *= (float) (0.5 + 0.5 * std::exp (-(t - rajadaIni) / 0.02));     // começa inteira e cai para metade
            else if (t >= rajadaFim)
                encolhe[i] *= (float) (1.0 - 0.5 * std::exp (-(t - rajadaFim) / 0.1));      // fica a metade e volta
        }
        const auto r = medeRajada (encolhe);
        std::printf ("      Régua, rajada de um amp que encolhe para metade: ataque %+.1f / %+.1f dB, volta %+.1f / %+.1f / %+.1f dB\n",
                     r.atq5, r.atq50, r.rec5, r.rec50, r.rec500);
        verifica (std::abs (fio.atq5) < 0.05 && std::abs (fio.rec5) < 0.05 && std::abs (fio.rec500) < 0.05
                      && r.atq5 > 4.0 && r.atq5 < 6.1 && r.atq50 > 0.3 && r.atq50 < 1.0 && r.rec5 < -5.0 && r.rec50 < -2.5 && r.rec50 > -4.5 && std::abs (r.rec500) < 0.1,
                  "régua: a rajada dá 0 num fio e vê um amp que encolhe 6 dB em 20 ms e volta em 100 ms");
        Vec seno ((size_t) taxa);
        for (size_t i = 0; i < seno.size(); ++i)
            seno[i] = 0.5f * (float) std::sin (pi2 * 440.0 * (double) i / taxa);
        const auto c = medeCrista (seno);
        verifica (std::abs (c.crista - 3.01) < 0.02 && std::abs (c.pico + 6.02) < 0.02,
                  "régua: a crista de um seno é 3 dB e o pico é o dele");
    }
}
