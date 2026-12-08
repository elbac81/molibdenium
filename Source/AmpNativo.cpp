#include "AmpNativo.h"

namespace ampnativo
{
    // --- O triodo (12AX7) ---

    double correnteKoren (double egk, double epk)
    {
        // N. Koren, "Improved VT models for Spice simulations" (1996): os parâmetros publicados do 12AX7.
        constexpr double mu = 100.0, ex = 1.4, kg1 = 1060.0, kp = 600.0, kvb = 300.0;
        if (epk <= 0.0)
            return 0.0;
        const double arg = kp * (1.0 / mu + egk / std::sqrt (kvb + epk * epk));
        const double e1 = epk / kp * (arg > 30.0 ? arg : std::log1p (std::exp (arg)));
        return e1 > 0.0 ? 2.0 * std::pow (e1, ex) / kg1 : 0.0;
    }

    namespace
    {
        // A corrente de grelha (lei de Child-Langmuir, com o potencial de contacto de ~0,2 V).
        constexpr double kGrelha = 2.0e-4, contacto = 0.2;
        double correnteGrelha (double vgk) { return vgk > -contacto ? kGrelha * std::pow (vgk + contacto, 1.5) : 0.0; }

        // A corrente de placa com a grelha a vg (em relação à massa), contra a reta de carga. A função
        // ip - Koren(...) cresce com ip: basta a bissecção.
        double correntePlaca (const Triodo& t, double vg, double vk0)
        {
            double lo = 0.0, hi = t.bMais / (t.rp + (t.desacoplado ? 0.0 : t.rk));
            for (int k = 0; k < 64; ++k)
            {
                const double ip = 0.5 * (lo + hi);
                const double vk = t.desacoplado ? vk0 : ip * t.rk;
                const double epk = t.bMais - ip * t.rp - vk;
                if (ip - correnteKoren (vg - vk, epk) > 0.0)
                    hi = ip;
                else
                    lo = ip;
            }
            return 0.5 * (lo + hi);
        }
    }

    Curva fazCurva (const Triodo& t, double xMax, int pontos)
    {
        // O repouso: a grelha à massa, o cátodo onde a corrente o põe.
        Triodo semCondensador = t;
        semCondensador.desacoplado = false;
        const double ip0 = correntePlaca (semCondensador, 0.0, 0.0);
        const double vk0 = ip0 * t.rk;
        const double ep0 = t.bMais - ip0 * t.rp;

        Curva c;
        c.n = juce::jmax (3, pontos);
        c.xMin = -xMax;
        c.h = 2.0 * xMax / (c.n - 1);
        c.inv = 1.0 / c.h;
        c.f.resize ((size_t) c.n);
        c.ig.resize ((size_t) c.n);
        for (int i = 0; i < c.n; ++i)
        {
            const double x = c.xMin + i * c.h;
            // A grelha: x menos o que cai na resistência que a alimenta quando há corrente de grelha.
            double vg = x;
            if (x > vk0 - contacto)
            {
                double lo = vk0 - contacto, hi = x;
                for (int k = 0; k < 60; ++k)
                {
                    const double m = 0.5 * (lo + hi);
                    if (m + t.rs * correnteGrelha (m - vk0) - x > 0.0)
                        hi = m;
                    else
                        lo = m;
                }
                vg = 0.5 * (lo + hi);
            }
            const double ip = correntePlaca (t, vg, vk0);
            c.f[(size_t) i] = (t.bMais - ip * t.rp) - ep0;
            c.ig[(size_t) i] = correnteGrelha (vg - vk0);
        }
        c.integra();
        return c;
    }

    void Curva::integra()
    {
        // As antiderivadas exatas da interpolação linear: trapézios (e a cúbica por troços).
        Curva& c = *this;
        F.assign ((size_t) n, 0.0);
        G.assign ((size_t) n, 0.0);
        F2.assign ((size_t) n, 0.0);
        if (ig.size() != (size_t) n)
            ig.assign ((size_t) n, 0.0);
        for (int i = 1; i < c.n; ++i)
        {
            c.F[(size_t) i] = c.F[(size_t) (i - 1)] + 0.5 * c.h * (c.f[(size_t) (i - 1)] + c.f[(size_t) i]);
            c.G[(size_t) i] = c.G[(size_t) (i - 1)] + 0.5 * c.h * (c.ig[(size_t) (i - 1)] + c.ig[(size_t) i]);
            // A 2.ª antiderivada (cúbica por troços): F2(x0 + t) = F2 + F t + f0 t²/2 + d t³/6.
            const double f0 = c.f[(size_t) (i - 1)], d = (c.f[(size_t) i] - f0) * c.inv;
            c.F2[(size_t) i] = c.F2[(size_t) (i - 1)] + c.F[(size_t) (i - 1)] * c.h + f0 * c.h * c.h / 2.0 + d * c.h * c.h * c.h / 6.0;
        }
    }

    Curva fazCurvaDe (double (*fn) (double, double, double), double p1, double p2, double xMax, int pontos)
    {
        Curva c;
        c.n = juce::jmax (3, pontos);
        c.xMin = -xMax;
        c.h = 2.0 * xMax / (c.n - 1);
        c.inv = 1.0 / c.h;
        c.f.resize ((size_t) c.n);
        for (int i = 0; i < c.n; ++i)
            c.f[(size_t) i] = fn (c.xMin + i * c.h, p1, p2);
        c.integra();
        return c;
    }

    double Curva::valor (double x) const
    {
        const double p = (x - xMin) * inv;
        if (p <= 0.0)
            return f.front() + (f[1] - f[0]) * p;
        if (p >= n - 1)
            return f.back() + (f[(size_t) (n - 1)] - f[(size_t) (n - 2)]) * (p - (n - 1));
        const int i = (int) p;
        const double u = p - i;
        return f[(size_t) i] + u * (f[(size_t) (i + 1)] - f[(size_t) i]);
    }

    double Curva::primitiva (double x) const
    {
        const double p = (x - xMin) * inv;
        if (p <= 0.0)
        {
            // Fora da tabela, a curva continua em linha reta (com a inclinação da ponta).
            const double d = (f[1] - f[0]) * inv, dx = x - xMin;
            return F.front() + f.front() * dx + 0.5 * d * dx * dx;
        }
        if (p >= n - 1)
        {
            const double d = (f[(size_t) (n - 1)] - f[(size_t) (n - 2)]) * inv, dx = x - (xMin + (n - 1) * h);
            return F.back() + f.back() * dx + 0.5 * d * dx * dx;
        }
        const int i = (int) p;
        const double u = p - i;
        const double f0 = f[(size_t) i], f1 = f[(size_t) (i + 1)];
        return F[(size_t) i] + h * u * (f0 + 0.5 * u * (f1 - f0));
    }

    double Curva::grelha (double x) const
    {
        const double p = (x - xMin) * inv;
        if (p <= 0.0)
            return ig.front();
        if (p >= n - 1)
            return ig.back();
        const int i = (int) p;
        const double u = p - i;
        return ig[(size_t) i] + u * (ig[(size_t) (i + 1)] - ig[(size_t) i]);
    }

    void Curva::primitivas (double x, double& p1, double& p2, double& pg) const
    {
        double p = (x - xMin) * inv;
        int i;
        if (p <= 0.0)
            i = 0;
        else if (p >= n - 1)
            i = n - 2;
        else
            i = (int) p;
        // Dentro do troço i (ou a continuar o da ponta, em linha reta, fora da tabela).
        const double t = x - (xMin + i * h);
        const double f0 = f[(size_t) i], d = (f[(size_t) (i + 1)] - f0) * inv;
        const double F0 = F[(size_t) i];
        p1 = F0 + t * (f0 + 0.5 * d * t);
        p2 = F2[(size_t) i] + t * (F0 + t * (0.5 * f0 + d * t / 6.0));
        if (p <= 0.0)
            pg = G.front() + ig.front() * (x - xMin);
        else if (p >= n - 1)
            pg = G.back() + ig.back() * (x - (xMin + (n - 1) * h));
        else
        {
            const double u = p - i, g0 = ig[(size_t) i], g1 = ig[(size_t) (i + 1)];
            pg = G[(size_t) i] + h * u * (g0 + 0.5 * u * (g1 - g0));
        }
    }

    double Curva::ganho() const
    {
        return (valor (0.01) - valor (-0.01)) / 0.02;
    }

    namespace
    {
        // As curvas dos andares, feitas uma vez (o arranque estático é seguro entre threads).
        // O andar de potência push-pull: as duas metades somadas, com a distorção de cruzamento (perto
        // do zero uma das válvulas já quase não conduz e a outra ainda não pegou: o ganho cai num
        // bocadinho, mais com o bias frio) e uma assimetria pequena (válvulas desemparelhadas).
        //   g(v) = v - k w tanh(v / w)   (k: quanto o ganho cai no cruzamento; w: a largura)
        //   P(v) = tanh(g(v) + a) - tanh(a)
        double pushPull (double v, double k, double a)
        {
            constexpr double w = 0.04;
            const double g = v - k * w * std::tanh (v / w);
            return std::tanh (g + a) - std::tanh (a);
        }
        double pushPullClean (double v, double, double) { return pushPull (v, 0.06, 0.05); }
        double pushPullCrunch (double v, double, double) { return pushPull (v, 0.1, 0.12); }
        double pushPullLead (double v, double, double) { return pushPull (v, 0.1, 0.08); }

        // Os tipos de andar de potência (v0.45), com outras curvas. Britânico: o joelho mais macio (a
        // sigmoide algébrica), que começa a comprimir mais cedo; americano: o joelho duro (limpo até
        // perto do teto); classe A pequeno: uma válvula só (sem cruzamento), assimétrica: o 2.º harmónico.
        double sigmoideSuave (double x) { return x / std::sqrt (1.0 + x * x); }
        double sigmoideDura (double x) { const double x2 = x * x; return x / std::sqrt (std::sqrt (1.0 + x2 * x2)); }
        double pushPullBritanico (double v, double, double)
        {
            constexpr double w = 0.04, k = 0.08, a = 0.08;
            const double g = v - k * w * std::tanh (v / w);
            return sigmoideSuave (g + a) - sigmoideSuave (a);
        }
        double pushPullAmericano (double v, double, double)
        {
            constexpr double w = 0.04, k = 0.05, a = 0.03;
            const double g = v - k * w * std::tanh (v / w);
            return sigmoideDura (g + a) - sigmoideDura (a);
        }
        double classeA (double v, double, double)
        {
            // O ponto de repouso a meio da reta de carga, desviado: corta mais cedo para um lado.
            constexpr double a = 0.45;
            const double t = std::tanh (a);
            return (std::tanh (v + a) - t) / (1.0 - t * t);
        }

        // O seguidor de cátodo (v0.45), entre o último triodo do pré e o tone stack (Crunch e Lead): segue a
        // placa do andar de antes (está ligado a ela sem condensador) com ganho ~1, até a placa subir para
        // o corte. Aí o cátodo já não a acompanha (a válvula fica sem tensão entre a placa e o cátodo), a
        // corrente de grelha carrega a placa de antes e os picos positivos comprimem, macios, a partir
        // de vPos; do lado negativo só muito perto do fim (vNeg). Volts em relação ao repouso.
        double seguidorDeCatodo (double x, double vPos, double vNeg)
        {
            const double r = x / (x >= 0.0 ? vPos : vNeg), r2 = r * r;
            return x / std::sqrt (std::sqrt (1.0 + r2 * r2));
        }

        struct Curvas
        {
            Curva quente, media, fria;
            Curva pp[3], ppTipo[3], seguidor;
            Curvas()
            {
                ppTipo[0] = fazCurvaDe (pushPullBritanico, 0.0, 0.0, 8.0, 8193);
                ppTipo[1] = fazCurvaDe (pushPullAmericano, 0.0, 0.0, 8.0, 8193);
                ppTipo[2] = fazCurvaDe (classeA, 0.0, 0.0, 8.0, 8193);
                seguidor = fazCurvaDe (seguidorDeCatodo, 55.0, 220.0, 400.0, 8193);
                pp[0] = fazCurvaDe (pushPullClean, 0.0, 0.0, 8.0, 8193);
                pp[1] = fazCurvaDe (pushPullCrunch, 0.0, 0.0, 8.0, 8193);
                pp[2] = fazCurvaDe (pushPullLead, 0.0, 0.0, 8.0, 8193);
                // A: o andar de sempre (1,5 kΩ no cátodo, desacoplado): ganho ~60.
                quente = fazCurva ({ 250.0, 100.0e3, 1.5e3, true, 68.0e3 });
                // B: mais frio (2,7 kΩ), satura mais cedo do lado negativo: mais assimétrico.
                media = fazCurva ({ 280.0, 100.0e3, 2.7e3, true, 68.0e3 });
                // C: o "clipper" frio dos amps de muito ganho (10 kΩ sem condensador): ganho ~8,
                // muito assimétrico (corta cedo para o lado do corte).
                fria = fazCurva ({ 250.0, 100.0e3, 10.0e3, false, 100.0e3 });
            }
        };
        const Curvas& curvas()
        {
            static const Curvas c;
            return c;
        }

        double umPolo (double hz, double fs) { return hz <= 0.0 ? 0.0 : 1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / fs); }

        // Os componentes do tone stack de cada canal (topologia de três potenciómetros, a mais comum).
        const Componentes toneDe[Amp::numCanais] = {
            { 250.0e3, 250.0e3, 10.0e3, 100.0e3, 250.0e-12, 100.0e-9, 47.0e-9 },   // Clean: médios cavados, brilho
            { 220.0e3, 1.0e6, 22.0e3, 33.0e3, 470.0e-12, 22.0e-9, 22.0e-9 },       // Crunch: graves e médios cheios
            { 220.0e3, 1.0e6, 20.0e3, 47.0e3, 330.0e-12, 68.0e-9, 68.0e-9 },       // Lead (v0.46): médios cavados nos 250-500 Hz, graves cheios
        };
        // As variações B (ver Amp::Amp).
        const Componentes toneB[Amp::numCanais] = {
            { 220.0e3, 1.0e6, 22.0e3, 33.0e3, 470.0e-12, 22.0e-9, 22.0e-9 },       // Clean B: médios à frente
            { 220.0e3, 1.0e6, 47.0e3, 33.0e3, 470.0e-12, 22.0e-9, 22.0e-9 },       // Crunch B: ainda mais médios
            { 250.0e3, 1.0e6, 25.0e3, 56.0e3, 250.0e-12, 20.0e-9, 20.0e-9 },       // Lead B: médios um pouco cavados, graves cheios
        };
        const Componentes& toneDoCanal (int canal, int variante)
        {
            const int c = juce::jlimit (0, Amp::numCanais - 1, canal);
            return variante == 1 ? toneB[c] : toneDe[c];
        }

        // Os tipos de andar de potência (v0.45), em relação ao do canal: quanto o pré o empurra (entra),
        // a realimentação, o sag, a saturação do transformador, a impedância de saída sem realimentação
        // e a voz (um pico/vale largo antes das válvulas: o inversor de fase e o transformador de cada um).
        struct TipoPotencia { double entra, nfb, sag, trB, zo, vozHz, vozQ, vozDb; };
        const TipoPotencia tiposPotencia[Amp::numTiposPotencia] = {
            { 1.0, 1.0, 1.0, 1.0, 1.0, 0.0, 1.0, 0.0 },         // o do canal
            { 1.6, 0.7, 1.1, 1.0, 1.0, 1000.0, 0.7, 2.5 },      // britânico: parte cedo, médios à frente
            { 0.55, 1.3, 0.7, 0.5, 0.75, 450.0, 0.8, -1.5 },    // americano: folga, graves firmes
            { 1.9, 0.25, 1.4, 1.5, 1.3, 2200.0, 0.9, 1.5 },     // classe A pequeno: comprime cedo
        };
        // O nível de cada tipo (canal, variação), para soar ao volume do do canal com o Drive a 4 (medido).
        const double nivelTipo[Amp::numTiposPotencia - 1][Amp::numCanais][Amp::numVariantes] = {   // dB
            { { -4.82, -3.15 }, { -3.44, -2.33 }, { -0.79, -3.44 } },   // britânico (dB)
            { { 5.53, 4.95 }, { 5.16, 4.51 }, { 1.94, 5.30 } },        // americano
            { { -6.39, -5.09 }, { -5.05, -4.11 }, { -2.16, -5.26 } },  // classe A pequeno
        };

        // Os potenciómetros: agudos e médios lineares; graves de curva logarítmica (como nos amps).
        double potGraves (float botao) { const double x = juce::jlimit (0.0, 1.0, botao / 10.0); return x <= 0.0 ? 0.0 : std::exp (3.4 * (x - 1.0)); }
        double potLinear (float botao) { return juce::jlimit (0.0, 1.0, botao / 10.0); }
        // O Drive: o potenciómetro de volume entre os andares, de curva logarítmica ("A", 10 % a meio).
        double potDriveA (double t) { return 0.003 + 0.997 * (std::pow (81.0, t) - 1.0) / 80.0; }
        // Abaixo de 4 (v0.43) a curva não desce até quase cortar: com o Drive a 0 o volume ficava
        // 17 a 22 dB abaixo do de 4 (um buraco no início do botão); agora fica 2 a 5 dB abaixo. De 0 a 4
        // é uma cúbica de Hermite em log(a), de driveMin até à curva A (sem degrau), com inclinações
        // 0,8 e 1,5 vezes a média do troço nas pontas: sempre a subir (Fritsch e Carlson: cabem no
        // círculo de raio 3). De 4 para cima a curva é a mesma de sempre (os presets soam igual).
        constexpr double driveJoelho = 0.4, driveMin = 0.028;
        double potDrive (float botao)
        {
            const double t = juce::jlimit (0.0, 1.0, botao / 10.0);
            if (t >= driveJoelho)
                return potDriveA (t);
            const double l0 = std::log (driveMin), l1 = std::log (potDriveA (driveJoelho)), delta = l1 - l0;
            const double m0 = 0.8 * delta, m1 = 1.5 * delta;
            const double u = t / driveJoelho, u2 = u * u, u3 = u2 * u;
            return std::exp ((2.0 * u3 - 3.0 * u2 + 1.0) * l0 + (u3 - 2.0 * u2 + u) * m0 + (-2.0 * u3 + 3.0 * u2) * l1 + (u3 - u2) * m1);
        }
    }

    double posicaoDrive (float botao) { return potDrive (botao); }

    // --- O tone stack (Yeh e Smith, DAFx 2006) ---

    void bilinear3 (const double b[4], const double a[4], double fs, double B[4], double A[4])
    {
        // Transformação bilinear (s = c (1 - z^-1) / (1 + z^-1)), sem pré-distorção, normalizada por A[0].
        const double c = 2.0 * fs, c2 = c * c, c3 = c2 * c;
        static constexpr double P[4][4] = { { 1, 3, 3, 1 }, { 1, 1, -1, -1 }, { 1, -1, -1, 1 }, { 1, -3, 3, -1 } };
        const double ck[4] = { 1.0, c, c2, c3 };
        double Bt[4] {}, At[4] {};
        for (int k = 0; k < 4; ++k)
            for (int j = 0; j < 4; ++j)
            {
                Bt[j] += b[k] * ck[k] * P[k][j];
                At[j] += a[k] * ck[k] * P[k][j];
            }
        for (int j = 0; j < 4; ++j)
        {
            B[j] = Bt[j] / At[0];
            A[j] = At[j] / At[0];
        }
    }

    void cargaAnalogica (const Carga& k, double b[4], double a[4])
    {
        // O altifalante, com Re = 1: a ressonância (R, L e C em paralelo: o pico de impedância nos
        // graves), a bobina (L com uma resistência em paralelo: a impedância sobe nos agudos e para) e
        // a resistência da bobina. A tensão nele, com a impedância de saída do andar sem realimentação
        // (Zo, alta num pentodo): H = Z / (Z + Zo), normalizada a 1 kHz.
        const double wr = juce::MathConstants<double>::twoPi * k.ressHz, le = 1.0 / (juce::MathConstants<double>::twoPi * k.bobinaHz);
        const double B[3] = { 1.0, 1.0 / (k.q * wr), 1.0 / (wr * wr) };   // 1 + s/(Q wr) + s²/wr²
        const double E[2] = { k.teto, le };                                // Rl + s Le
        double N[4] {}, D[4] {};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 2; ++j)
            {
                D[i + j] += E[j] * B[i];   // (Rl + s Le) B
                N[i + j] += E[j] * B[i];   // Re (Rl + s Le) B
            }
        for (int i = 0; i < 3; ++i)
            N[i + 1] += le * k.teto * B[i];             // + s Le Rl B
        for (int j = 0; j < 2; ++j)
            N[j + 1] += k.pico / (k.q * wr) * E[j];     // + R s/(Q wr) (Rl + s Le)
        for (int i = 0; i < 4; ++i)
        {
            b[i] = N[i];
            a[i] = N[i] + k.zo * D[i];
        }
        const std::complex<double> s (0.0, juce::MathConstants<double>::twoPi * 1000.0);
        const auto h = (((b[3] * s + b[2]) * s + b[1]) * s + b[0]) / (((a[3] * s + a[2]) * s + a[1]) * s + a[0]);
        const double g = 1.0 / std::abs (h);
        for (int i = 0; i < 4; ++i)
            b[i] *= g;
    }

    void toneAnalogico (const Componentes& c, double t, double m, double l, double b[4], double a[4])
    {
        const double R1 = c.r1, R2 = c.r2, R3 = c.r3, R4 = c.r4, C1 = c.c1, C2 = c.c2, C3 = c.c3;
        b[0] = 0.0;
        b[1] = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        b[2] = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
             + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
             + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
        b[3] = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
             - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
             + m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
             + t * C1 * C2 * C3 * R1 * R3 * R4 - t * m * C1 * C2 * C3 * R1 * R3 * R4
             + t * l * C1 * C2 * C3 * R1 * R2 * R4;
        a[0] = 1.0;
        a[1] = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        a[2] = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
             - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
             + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
        a[3] = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
             - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
             + m * (C1 * C2 * C3 * R3 * R3 * R4 + C1 * C2 * C3 * R1 * R3 * R3 - C1 * C2 * C3 * R1 * R3 * R4)
             + l * C1 * C2 * C3 * R1 * R2 * R4 + C1 * C2 * C3 * R1 * R3 * R4;
    }

    double respostaTone (int canal, float graves, float medios, float agudos, double hz, int variante)
    {
        double b[4], a[4];
        toneAnalogico (toneDoCanal (canal, variante), potLinear (agudos), potLinear (medios), potGraves (graves), b, a);
        const std::complex<double> s (0.0, juce::MathConstants<double>::twoPi * hz);
        const auto num = ((b[3] * s + b[2]) * s + b[1]) * s + b[0];
        const auto den = ((a[3] * s + a[2]) * s + a[1]) * s + a[0];
        return 20.0 * std::log10 (std::abs (num / den) + 1.0e-30);
    }

    // --- Um andar de pré-amplificação ---

    void Amp::Andar::coeficientes (double taxa)
    {
        kHp = umPolo (hpHz, taxa);
        kAperto = umPolo (apertoHz, taxa);
        kCat = umPolo (catHz, taxa);
        kMiller = umPolo (millerHz, taxa);
    }

    void Amp::Andar::limpa()
    {
        vc = cat = miller = aperto = 0.0;
        ax = ax2 = 0.0;
        aG = aF2 = aD1 = 0.0;
        if (curva != nullptr)
        {
            double p1;
            curva->primitivas (0.0, p1, aF2, aG);
            aD1 = p1;
        }
    }

    double Amp::Andar::processa (double u)
    {
        u *= entrada;
        if (apertoHz > 0.0)
        {
            // O condensador pequeno em série (com o divisor): os graves ficam de fora antes da grelha.
            aperto += kAperto * (u - aperto);
            u -= aperto;
        }
        // O condensador de acoplamento: a grelha vê u menos o que ele guarda (passa-altos). A corrente
        // de grelha também o carrega: nos picos positivos a polarização desce e o andar "fecha"
        // (bias shift), e volta devagar pela resistência de grelha.
        const double x = u - vc;
        double xc = x;
        if (catPerda > 0.0)
        {
            // Cátodo mal desacoplado: abaixo de catHz o andar dá menos ganho (os graves apertam).
            cat += kCat * (x - cat);
            xc = x - catPerda * cat;
        }
        // A curva com anti-aliasing por antiderivada de 2.ª ordem (Bilbao, Esqueda, Parker e Välimäki,
        // "Antiderivative antialiasing for memoryless nonlinearities", IEEE SPL 2017): a média de f
        // pesada por um triângulo de duas amostras, com a 2.ª antiderivada da tabela. Corta bastante
        // mais do que a de 1.ª ordem nos andares que cortam a direito (o Lead) e junta uma amostra de
        // atraso (à taxa de dentro). Perto de um passo nulo, a fórmula perde precisão: vale a média.
        // Onde a curva é quase reta, isto é a média das três últimas entradas, (1, 1, 1) / 3: tira
        // agudos (-0,8 dB aos 16 kHz a 4x) e à taxa de fora apaga os 16 kHz (fs / 3). Por isso o andar
        // que corre à taxa de fora (na poupança de CPU, o 1.º, quase linear) lê a tabela direto.
        double Fx, F2x, Gx;
        curva->primitivas (xc, Fx, F2x, Gx);
        const double dx = xc - ax;
        const double d1 = std::abs (dx) > 1.0e-4 ? (F2x - aF2) / dx : curva->primitiva (0.5 * (xc + ax));
        const double d2 = xc - ax2;
        const double y = direto ? curva->valor (xc)
                                : std::abs (d2) > 1.0e-4 ? 2.0 * (d1 - aD1) / d2 : curva->valor (0.25 * (xc + 2.0 * ax + ax2));
        // A corrente de grelha, com a de 1.ª ordem: também é uma curva que dobra a direito, e o que ela
        // carrega no condensador entra no andar.
        const double ig = std::abs (dx) > 1.0e-7 ? (Gx - aG) / dx : curva->grelha (0.5 * (xc + ax));
        aD1 = d1;
        ax2 = ax;
        aF2 = F2x;
        ax = xc;
        aG = Gx;
        vc += kHp * (x + bloqueio * ig);
        // A capacidade de Miller (e as de fios): passa-baixo à saída.
        miller += kMiller * (y - miller);
        return miller;
    }

    void Amp::andarSozinho (const AndarSolto& s, double taxa, double* io, int n)
    {
        const Curva curva = fazCurva (s.triodo);
        Andar a;
        a.curva = &curva;
        a.entrada = s.entrada;
        a.hpHz = s.hpHz;
        a.bloqueio = s.bloqueio;
        a.millerHz = s.millerHz;
        a.coeficientes (taxa);
        a.limpa();
        for (int i = 0; i < n; ++i)
            io[i] = a.processa (io[i]);
    }

    // --- O amp ---

    Amp::Amp (int c, int v) : canal (juce::jlimit (0, numCanais - 1, c)), variante (juce::jlimit (0, numVariantes - 1, v))
    {
        const auto& cv = curvas();
        tone = toneDoCanal (canal, variante);
        auto andar = [] (const Curva& curva, double entrada, double hp, double bloqueio, double catHz, double catPerda, double miller)
        {
            Andar a;
            a.curva = &curva;
            a.entrada = entrada;
            a.hpHz = hp;
            a.bloqueio = bloqueio;
            a.catHz = catHz;
            a.catPerda = catPerda;
            a.millerHz = miller;
            return a;
        };
        if (canal == clean && variante == 1)
        {
            // Clean B, «médio»: o tone stack com os médios à frente, o 2.º andar sem o divisor (mais
            // ganho) e menos realimentação: parte mais cedo e com mais corpo, como os combos de dois
            // andares mais pequenos.
            numAndares = 2;
            andares[0] = andar (cv.quente, 1.0, 12.0, 1.0e6, 0.0, 0.0, 18000.0);
            andares[1] = andar (cv.media, 0.55, 25.0, 1.0e6, 0.0, 0.0, 12000.0);
            andares[1].apertoHz = 70.0;
            andarDoTone = 0;
            andarDoDrive = 0;
            brilhoTau = 1.0e6 * 100.0e-12;
            compensacao = 0.2;
            potGanho = 1.0 / 50.0;
            carga = { 95.0, 2.2, 3.0, 1300.0, 2.0, 1.6 };
            trB = 0.8;
            nfb = 0.3;
            sag = 0.55;
            presHz = 3000.0;
            ressHz = 95.0;
            ressQ = 0.9;
            presMax = 0.8;
            ressMax = 0.7;
            nivel = 0.69 * std::pow (10.0, -1.5 / 20.0);   // v0.55: -1,5 dB (o limitador da saída)
            topoDb = 3.0;   // v0.52: o Clean ganha menos no fim do Drive (já é o mais alto)
            // v0.55: do Drive 4 ao 10 subia 5 dB; fica metade (o limitador da saída comia o ataque).
            static const double subidaCleanB[7] = { 0.0, 2.29, 4.09, 5.01, 5.28, 5.19, 4.97 };
            subidaDb = subidaCleanB;
            subidaFica = 0.5;
            chiadoMax = 3.02e-05;
            zumbidoMax = 0.000234;
        }
        else if (canal == crunch && variante == 1)
        {
            // Crunch B, «apertado»: três andares (mais ganho), os graves cortados antes do 2.º (um
            // condensador pequeno em série) e o tone stack com mais médios: rock mais moderno.
            numAndares = 3;
            andares[0] = andar (cv.media, 1.0, 10.0, 1.0e6, 300.0, 0.55, 18000.0);
            andares[1] = andar (cv.media, 1.0, 20.0, 1.0e6, 400.0, 0.4, 8000.0);
            andares[2] = andar (cv.quente, 0.05, 30.0, 1.0e6, 0.0, 0.0, 7000.0);
            andares[1].apertoHz = 120.0;
            andarDoTone = 2;
            andarDoDrive = 0;
            brilhoTau = 1.0e6 * 120.0e-12;
            compensacao = 0.0;
            potGanho = 1.0 / 55.0;
            carga = { 90.0, 2.5, 3.0, 1300.0, 2.0, 1.6 };
            trB = 0.8;
            nfb = 0.4;
            sag = 0.45;
            presHz = 2800.0;
            ressHz = 90.0;
            ressQ = 1.0;
            presMax = 0.85;
            ressMax = 0.7;
            nivel = 0.53 * 1.0789 * std::pow (10.0, (2.0 - 3.0) / 20.0);   // v0.45: o seguidor de cátodo come 0,66 dB; v0.52: +2 dB; v0.55: -3 dB
            // v0.55: o 2.º e o 3.º andar ao dobro (2x -> 4x na poupança, 4x -> 8x de origem): o aliasing
            // com notas agudas desceu 7 a 10 dB.
            duros2 = { 1, 2 };
            duros4 = { 1, 2 };
            chiadoMax = 1.13e-05;
            zumbidoMax = 0.000563;
        }
        else if (canal == lead && variante == 1)
        {
            // Lead B, «vintage»: três andares quentes com os graves todos (cátodos desacoplados, sem
            // condensadores pequenos em série), Miller mais baixo, pouca realimentação e mais sag:
            // menos ganho, mais solto e redondo.
            numAndares = 3;
            andares[0] = andar (cv.quente, 1.0, 10.0, 1.0e6, 0.0, 0.0, 14000.0);
            andares[1] = andar (cv.quente, 0.35, 10.0, 1.0e6, 0.0, 0.0, 7000.0);
            andares[2] = andar (cv.quente, 0.08, 15.0, 1.0e6, 0.0, 0.0, 5000.0);
            andares[1].apertoHz = 100.0;
            andares[2].apertoHz = 50.0;
            andarDoTone = 2;
            andarDoDrive = 0;
            brilhoTau = 0.0;
            compensacao = 0.1;
            potGanho = 1.0 / 55.0;
            carga = { 85.0, 2.0, 3.5, 1200.0, 2.0, 2.0 };
            trB = 1.0;
            nfb = 0.25;
            sag = 0.6;
            presHz = 2500.0;
            ressHz = 85.0;
            ressQ = 0.9;
            presMax = 0.85;
            ressMax = 1.0;   // v0.52: mais graves com a Ressonância (era 0,8)
            topoDb = 4.0;    // v0.52: +4 dB no fim do Drive
            duros2 = { 1, 2 };   // v0.52: com mais ganho, na poupança de CPU o V2 vai a 4x (o aliasing); v0.55: e o V3
            duros4 = { 1, 2 };   // v0.55: de origem os dois a 8x
            nivel = 0.788 * 1.0902 * std::pow (10.0, 2.0 / 20.0);   // v0.45: o seguidor de cátodo come 0,75 dB; v0.52: +2 dB
            chiadoMax = 1.78e-05;
            zumbidoMax = 0.000269;
        }
        else if (canal == clean)
        {
            // Dois andares: V1 -> tone stack -> volume (Drive) -> V2 -> potência.
            // Muita folga: limpo até se tocar forte com o Drive a meio.
            numAndares = 2;
            andares[0] = andar (cv.quente, 1.0, 10.0, 1.0e6, 0.0, 0.0, 22000.0);
            andares[1] = andar (cv.quente, 0.5, 20.0, 1.0e6, 0.0, 0.0, 16000.0);
            andarDoTone = 0;
            andarDoDrive = 0;
            // Sem condensador de brilho (v0.46): com o Drive a 4 subia 9 a 12 dB acima dos 3 kHz, muito
            // mais do que um combo limpo de referência (docs/dsp/05-amp-nativo.md). O Clean B fica com ele.
            brilhoTau = 0.0;
            compensacao = 0.3;
            potGanho = 1.0 / 75.0;
            carga = { 100.0, 2.0, 2.5, 1500.0, 2.0, 1.0 };
            trB = 0.5;
            nfb = 0.6;
            sag = 0.35;
            presHz = 3500.0;
            ressHz = 100.0;
            ressQ = 0.9;
            presMax = 0.8;
            ressMax = 0.6;
            nivel = 0.77 * 3.05 * std::pow (10.0, -1.5 / 20.0);   // v0.46: sem o brilho, 9,7 dB a menos; v0.55: -1,5 dB (o limitador da saída)
            topoDb = 3.0;   // v0.52: o Clean ganha menos no fim do Drive (já é o mais alto)
            // v0.54: do Drive 5 ao 10 subia 11,7 dB (com a resposta à palhetada); ficavam 30 %. v0.55: do 4 ao 10
            // sobe 14,8 dB; fica 17 % (2,5 dB): no 10 ia parar ao limitador da saída, que lhe comia o ataque.
            static const double subidaCleanA[7] = { 0.0, 3.14, 6.74, 10.06, 12.70, 14.35, 14.82 };
            subidaDb = subidaCleanA;
            subidaFica = 0.17;
            chiadoMax = 3.59e-05 / 3.05 * 1.41 * 2.0;   // o mesmo ruído à saída de antes; v0.54: +3 dB e v0.55: +6 dB (a subidaDb e o nível baixam-no)
            zumbidoMax = 0.000168 / 3.05;
        }
        else if (canal == crunch)
        {
            // Dois andares em cascata com o Drive no meio, o tone stack depois: rock clássico. O primeiro
            // tem o cátodo mal desacoplado (graves mais secos); o segundo, desde a v0.46, desacoplado (os
            // graves e o corpo de um Plexi de referência).
            numAndares = 2;
            andares[0] = andar (cv.media, 1.0, 10.0, 1.0e6, 150.0, 0.55, 20000.0);   // v0.52: o cátodo a 150 Hz (era 250): mais corpo
            andares[1] = andar (cv.media, 1.0, 30.0, 1.0e6, 0.0, 0.0, 12000.0);
            andarDoTone = 1;
            andarDoDrive = 0;
            // Sem condensador de brilho (v0.46; o Crunch B fica com ele): com o Drive a 4 era 10 dB mais
            // brilhante acima dos 4 kHz do que um Plexi de referência. A compensação maior segura o volume
            // com o Drive a 0 (no máximo 5 dB abaixo do de 4).
            brilhoTau = 0.0;
            compensacao = 0.2;
            potGanho = 1.0 / 55.0;
            carga = { 90.0, 2.5, 3.5, 1200.0, 2.0, 1.8 };
            trB = 1.0;
            nfb = 0.3;
            sag = 0.4;   // v0.52: era 0,7 (comprimia muito: pouca folga)
            presHz = 2500.0;
            ressHz = 90.0;
            ressQ = 0.9;
            presMax = 0.85;
            ressMax = 1.0;   // v0.52: mais graves com a Ressonância (era 0,7)
            nivel = 0.75 * 1.0268 * std::pow (10.0, (2.0 - 3.0) / 20.0);   // v0.45: o seguidor de cátodo come 0,23 dB; v0.52: +2 dB; v0.55: -3 dB
            // v0.55: do Drive 4 ao 10 subia 4,9 dB; fica metade (o limitador da saída comia o ataque).
            static const double subidaCrunchA[7] = { 0.0, 1.87, 3.39, 4.14, 4.56, 4.92, 4.92 };
            subidaDb = subidaCrunchA;
            subidaFica = 0.5;
            // v0.55: o V2 ao dobro (2x -> 4x na poupança, 4x -> 8x de origem): com notas agudas o aliasing
            // desceu 10 a 13 dB.
            duros2 = { 1, -1 };
            duros4 = { 1, -1 };
            chiadoMax = 1.95e-05;
            zumbidoMax = 0.000292;
        }
        else
        {
            // Quatro andares: V1 brilhante e apertado -> Drive -> V2 frio (corta assimétrico) -> V3 -> V4
            // -> tone stack quase plano. Muito ganho, graves apertados (condensadores pequenos em série
            // antes de V2 e V3). Os divisores antes de V3 e V4 deixam o andar que satura primeiro perto
            // do joelho com o volume da guitarra a -20 dB: limpa um pouco ao baixá-lo e continua a
            // comprimir com ele todo (sustain).
            numAndares = 4;
            // v0.52 (mais corpo com o ganho alto): o cátodo de V1 a 600 Hz (era 700; mais baixo o Lead já não
            // limpava com o volume da guitarra) e o Miller de V2-V4
            // mais baixo (era 10, 7 e 6 kHz): os agudos crescem menos com o Drive.
            andares[0] = andar (cv.quente, 1.0, 10.0, 1.0e6, 600.0, 0.55, 16000.0);
            andares[1] = andar (cv.fria, 1.0, 12.0, 470.0e3, 0.0, 0.0, 6000.0);
            andares[2] = andar (cv.quente, 0.13, 20.0, 470.0e3, 300.0, 0.3, 5500.0);
            andares[3] = andar (cv.quente, 0.075, 40.0, 1.0e6, 0.0, 0.0, 4500.0);
            // Blocking: os acoplamentos de V2 e V3 são os de sempre (12 e 20 Hz: 13 e 8 ms), e é a
            // corrente de grelha a carregá-los que desloca o bias depois de um ataque forte; os graves
            // cortam-se antes, nos condensadores pequenos (que não carregam).
            andares[1].apertoHz = 60.0;   // v0.46: 150 e 80 Hz cortavam graves a mais; v0.52: 60 e 35 (eram 100 e 50)
            andares[2].apertoHz = 35.0;
            duros2 = { 1, -1 };   // v0.52: com mais ganho, na poupança de CPU o andar frio vai a 4x (o aliasing)
            duros4 = { 1, -1 };   // v0.55: e de origem a 8x (aos 7,7 e 9 kHz o aliasing desceu de -71 para -78 dB)
            topoDb = 4.0;    // v0.52: o Lead já tem muito ganho: +4 dB no fim do Drive
            andarDoTone = 3;
            andarDoDrive = 0;
            brilhoTau = 0.0;
            compensacao = 0.1;
            potGanho = 5.5 / 60.0;   // v0.46: o tone stack cavado perde mais; o andar de potência é empurrado como antes
            carga = { 85.0, 2.5, 3.5, 1500.0, 2.0, 1.6 };
            trB = 0.8;
            nfb = 0.5;
            sag = 0.3;
            presHz = 3000.0;
            ressHz = 85.0;
            ressQ = 1.1;
            presMax = 0.85;
            ressMax = 1.1;   // v0.52: mais graves com a Ressonância (era 0,8)
            nivel = 0.41 * 1.0977 * 0.55 * std::pow (10.0, 2.0 / 20.0);   // v0.45: o seguidor come 0,81 dB; v0.46: o potGanho maior; v0.52: +2 dB
            chiadoMax = 1e-05 / 2.0;
            zumbidoMax = 0.000519;
        }

        // A polaridade: cada andar inverte; no fim, a saída anda com a entrada (a troca com um NAM ou
        // com o som direto não cancela durante o crossfade).
        double g = 1.0;
        for (int i = 0; i < numAndares; ++i)
            g *= andares[(size_t) i].curva->ganho();
        sinal = g < 0.0 ? -1.0 : 1.0;
        pp = &cv.pp[canal];
        if (canal != clean)
            seguidor.curva = &cv.seguidor;
        for (auto& d : dobros)
            d.desenha();
    }

    void Amp::prepare (double sampleRate, int maxBlockSize)
    {
        rate = sampleRate;
        const int maximo = juce::jmax (1, maxBlockSize);
        os2.initProcessing ((size_t) maximo);
        os4.initProcessing ((size_t) maximo);
        kDc = umPolo (8.0, rate);
        gateBloco.assign ((size_t) maximo, 1.0f);
        atqBloco.assign ((size_t) maximo, 1.0f);
        estaloBloco.assign ((size_t) maximo, 0.0f);
        kHf = std::exp (-juce::MathConstants<double>::twoPi * 1500.0 / rate);
        // A resposta à palhetada: o envelope rápido (0,3 ms a subir, 12 ms a descer), o lento (30 e
        // 150 ms), o ganho (1 ms a subir, 45 ms a descer) e um passa-altos a 80 Hz no que se ouve.
        auto tau = [this] (double s) { return umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * s), rate); };
        kAtqRa = tau (0.0003);
        kAtqRq = tau (0.012);
        kAtqLa = tau (0.030);
        kAtqLq = tau (0.150);
        kAtqGa = tau (0.001);
        kAtqGq = tau (0.045);
        kAtqEq = tau (0.015);   // o estalo acaba mais depressa
        kAtqHp = std::exp (-juce::MathConstants<double>::twoPi * 80.0 / rate);
        kBoostGraves = umPolo (720.0, rate);
        kBoostAgudos = umPolo (6500.0, rate);
        kRampa = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.01), rate);
        kGateEnv = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.03), rate);
        kGateAbre = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.001), rate);
        kGateFecha = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.08), rate);
        gateRetencao = juce::roundToInt (0.05 * rate);
        fatorAtual = 0;
        configura (fator (false));
        reset();
    }

    void Amp::configura (int fatorNovo)
    {
        fatorAtual = fatorNovo;
        fs = rate * fatorNovo;
        // Na poupança de CPU (2x) o 1.º andar (quase linear) e o que vem logo a seguir a ele (o
        // potenciómetro do Drive com o condensador de brilho e, no Clean, o tone stack) correm à taxa
        // de fora, antes de sobreamostrar; só os andares que distorcem a sério e a potência vão a 2x.
        foraAte = (fatorNovo == 2 && ! soPot && v1Fora) ? 0 : -1;
        // E o andar que mais desloca a polarização (a corrente de grelha a carregar o acoplamento) vai a
        // 4x mesmo assim (v0.45): a 2x a malha dele dobrava harmónicas altas para baixo (-51 dB).
        dobrados = soPot ? std::array<int, 2> { -1, -1 } : (fatorNovo == 2 ? duros2 : duros4);
        for (int k = 0; k < numAndares; ++k)
        {
            andares[(size_t) k].coeficientes (k <= foraAte ? rate : (k == dobrados[0] || k == dobrados[1]) ? 2.0 * fs : fs);
            andares[(size_t) k].direto = k <= foraAte;
        }
        taxaTone = andarDoTone <= foraAte ? rate : fs;
        taxaBrilho = andarDoDrive <= foraAte ? rate : fs;
        kSuaveFora = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.03), rate);
        potFade = 0;
        potFadeTotal = juce::jmax (1, juce::roundToInt (0.04 * fs));
        ajustaPotencia (pots[(size_t) potAtiva], tipoPot, retif);
        kSuave = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.03), fs);
        humRc = std::cos (juce::MathConstants<double>::twoPi * 50.0 / fs);
        humRs = std::sin (juce::MathConstants<double>::twoPi * 50.0 / fs);
        tFeito = -1.0;   // os coeficientes do tone stack voltam a fazer-se a esta taxa
    }

    void Amp::ajustaPotencia (Potencia& p, int tipo, int ret) const
    {
        // O do canal com o tipo por cima (o 0 multiplica tudo por 1: fica igual) e o retificador: a
        // válvula cede mais (o dobro do sag), mais depressa (3 ms em vez de 8: o ataque mais macio) e
        // recupera devagar (350 ms em vez de 150), como a resistência interna dela com o condensador.
        const auto& t = tiposPotencia[(size_t) juce::jlimit (0, numTiposPotencia - 1, tipo)];
        const bool valvula = ret == 1;
        p.nfb = nfb * t.nfb;
        p.sag = sag * t.sag * (valvula ? 2.0 : 1.0);
        p.kAtaque = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * (valvula ? 0.003 : 0.008)), fs);
        p.kQueda = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * (valvula ? 0.35 : 0.15)), fs);
        p.kPres = umPolo (presHz, fs);
        p.svfG = std::tan (juce::MathConstants<double>::pi * ressHz / fs);
        p.svfK = 1.0 / ressQ;
        p.kSaida = umPolo (11000.0, fs);
        p.kPsi = juce::MathConstants<double>::twoPi * 100.0 / fs;
        p.trW = trW;
        p.trB = trB * t.trB;
        p.entra = t.entra;
        p.sai = tipo <= 0 ? 1.0 : std::pow (10.0, nivelTipo[tipo - 1][canal][variante] / 20.0);
        Carga k = carga;
        k.zo *= t.zo;
        double b[4], a[4];
        cargaAnalogica (k, b, a);
        bilinear3 (b, a, fs, p.lb, p.la);
        p.pp = tipo <= 0 ? pp : &curvas().ppTipo[tipo - 1];
        p.comVoz = tipo > 0 && t.vozDb != 0.0;
        if (p.comVoz)
        {
            // Um pico (RBJ) à taxa de dentro.
            const double A = std::pow (10.0, t.vozDb / 40.0), w = juce::MathConstants<double>::twoPi * t.vozHz / fs;
            const double al = std::sin (w) / (2.0 * t.vozQ), a0 = 1.0 + al / A;
            p.vb[0] = (1.0 + al * A) / a0;
            p.vb[1] = -2.0 * std::cos (w) / a0;
            p.vb[2] = (1.0 - al * A) / a0;
            p.va[0] = 1.0;
            p.va[1] = p.vb[1];
            p.va[2] = (1.0 - al / A) / a0;
        }
    }

    void Amp::Potencia::limpa()
    {
        yAnt = env = presLp = svf1 = svf2 = saidaLp = 0.0;
        pax = pax2 = placaAnt = psi = 0.0;
        lz[0] = lz[1] = lz[2] = 0.0;
        vz[0] = vz[1] = 0.0;
        double g;
        pp->primitivas (0.0, paD1, paF2, g);
    }

    void Amp::Potencia::refazAdaa()
    {
        // Os valores guardados das antiderivadas eram da curva de antes: refazem-se com as mesmas entradas.
        double p1a, p2a, p1b, p2b, g;
        pp->primitivas (pax, p1a, p2a, g);
        pp->primitivas (pax2, p1b, p2b, g);
        paF2 = p2a;
        paD1 = std::abs (pax - pax2) > 1.0e-5 ? (p2a - p2b) / (pax - pax2) : pp->primitiva (0.5 * (pax + pax2));
    }

    void Amp::Seguidor::limpa()
    {
        x1 = x2 = e1 = 0.0;
        f1 = curva != nullptr ? curva->primitiva (0.0) : 0.0;
    }

    double Amp::Seguidor::processa (double x)
    {
        // Anti-aliasing de 1.ª ordem (a curva é suave: chega) com uma pré-ênfase de 3 pontos que desfaz o
        // que ele tira aos agudos (a média de 2 amostras, cos (w / 2): 1 + w² / 8 nos dois). Sem ela, na
        // poupança (2x) a oitava dos 16 kHz caía mais 1 dB; o de 2.ª ordem tirava 2 dB e gastava ~25 us.
        const double e = 1.25 * x1 - 0.125 * (x + x2);
        x2 = x1;
        x1 = x;
        const double f = curva->primitiva (e), d = e - e1;
        const double y = std::abs (d) > 1.0e-4 ? (f - f1) / d : curva->valor (0.5 * (e + e1));
        e1 = e;
        f1 = f;
        return y;
    }

    void Amp::Dobro::desenha()
    {
        // Os do 2.º andar de 2x da sobreamostragem do JUCE com a qualidade máxima (subir: largura de
        // transição 0,10 e -80 dB; descer: 0,12 e -65 dB). Feitos uma vez (a FilterDesign reserva memória).
        struct Coefs { std::array<double, 8> s {}, d {}; int ns = 0, nd = 0, ms = 0, md = 0; };
        static const Coefs c = []
        {
            Coefs r;
            auto copia = [] (const juce::dsp::FilterDesign<double>::IIRPolyphaseAllpassStructure& e, std::array<double, 8>& v, int& n, int& m)
            {
                n = 0;
                for (int i = 0; i < e.directPath.size() && n < 8; ++i)
                    v[(size_t) n++] = e.directPath.getObjectPointer (i)->coefficients[0];
                m = n;
                for (int i = 1; i < e.delayedPath.size() && n < 8; ++i)
                    v[(size_t) n++] = e.delayedPath.getObjectPointer (i)->coefficients[0];
            };
            copia (juce::dsp::FilterDesign<double>::designIIRLowpassHalfBandPolyphaseAllpassMethod (0.10, -80.0), r.s, r.ns, r.ms);
            copia (juce::dsp::FilterDesign<double>::designIIRLowpassHalfBandPolyphaseAllpassMethod (0.12, -65.0), r.d, r.nd, r.md);
            return r;
        }();
        cs = c.s;
        cd = c.d;
        ns = c.ns;
        nd = c.nd;
        ms = c.ms;
        md = c.md;
    }

    void Amp::Dobro::limpa()
    {
        zs.fill (0.0);
        zd.fill (0.0);
        atrasoDesce = 0.0;
    }

    double Amp::andaA4x (Andar& a, double u, Dobro& d)
    {
        // Sobe a 2x (os dois caminhos de passa-tudo dão as duas amostras), corre o andar duas vezes e
        // desce (a média do caminho direto com o atrasado de antes), como a Oversampling do JUCE.
        auto passaTudo = [] (const std::array<double, 8>& c, std::array<double, 8>& z, int de, int ate, double x)
        {
            for (int n = de; n < ate; ++n)
            {
                const double o = c[(size_t) n] * x + z[(size_t) n];
                z[(size_t) n] = x - c[(size_t) n] * o;
                x = o;
            }
            return x;
        };
        const double s0 = passaTudo (d.cs, d.zs, 0, d.ms, u);
        const double s1 = passaTudo (d.cs, d.zs, d.ms, d.ns, u);
        const double y0 = a.processa (s0);
        const double y1 = a.processa (s1);
        const double direto = passaTudo (d.cd, d.zd, 0, d.md, y0);
        const double atrasado = passaTudo (d.cd, d.zd, d.md, d.nd, y1);
        const double y = (d.atrasoDesce + direto) * 0.5;
        d.atrasoDesce = atrasado;
        return y;
    }

    void Amp::reset()
    {
        for (auto& a : andares)
            if (a.curva != nullptr)
                a.limpa();
        os2.reset();
        os4.reset();
        brilhoZ = 0.0;
        potFade = 0;
        for (auto& p : pots)
            if (p.pp != nullptr)
                p.limpa();
        seguidor.limpa();
        for (auto& d : dobros)
            d.limpa();
        tz[0] = tz[1] = tz[2] = 0.0;
        dcX = dcY = 0.0;
        primeiroBoost = true;
        chiadoAgora = zumbidoAgora = 0.0;
        boostMix = 0.0;
        boostLp = boostTopo = 0.0;
        gateEnv = 0.0;
        gateGanho = 1.0;
        atqR = atqL = atqHp = atqHpX = 0.0;
        atqG = 1.0;
        atqAlvo = 1.0;
        atqE = hfX = hfY = 0.0;
        gateAberto = false;
        gateCauda = false;
        gateRetem = 0;
        humC = 1.0;
        humS = 0.0;
        primeiro = true;
    }

    double Amp::andaDe (int k0, int k1, double y)
    {
        for (int k = k0; k <= k1; ++k)
        {
            y = k == dobrados[0] ? andaA4x (andares[(size_t) k], y, dobros[0])
              : k == dobrados[1] ? andaA4x (andares[(size_t) k], y, dobros[1]) : andares[(size_t) k].processa (y);
            if (k == andarDoTone)
            {
                if (seguidor.curva != nullptr && comSeguidor)
                    y = seguidor.processa (y);
                y = processaTone (y);
            }
            if (k == andarDoDrive)
            {
                // O potenciómetro do Drive (a fração 'a' dele vai à massa) com o condensador de
                // brilho por cima da parte de cima, R (1 - a): os agudos passam por ele. H(s) =
                // (a + s T) / (1 + s T), T = R C a (1 - a): 'a' nos graves e 1 nos agudos, a subir
                // a partir de 1 / (2 pi R C (1 - a)). Com o Drive baixo, muitos mais agudos; a 10, nada.
                // Bilinear, com os coeficientes a seguir o Drive (alisado) em cada amostra.
                if (brilhoTau > 0.0)
                {
                    const double g = 2.0 * taxaBrilho * brilhoTau * aAgora * (1.0 - aAgora), inv = 1.0 / (1.0 + g);
                    const double saida = (aAgora + g) * inv * y + brilhoZ;
                    brilhoZ = (aAgora - g) * inv * y - (1.0 - g) * inv * saida;
                    y = saida;
                }
                else
                    y *= aAgora;
            }
        }
        return y;
    }

    int Amp::getLatency (bool leve) const
    {
        const auto& o = leve ? os2 : os4;
        return juce::roundToInt (o.getLatencyInSamples());
    }

    void Amp::atualizaTone()
    {
        if (std::abs (tAgora - tFeito) < 1.0e-5 && std::abs (mAgora - mFeito) < 1.0e-5 && std::abs (lAgora - lFeito) < 1.0e-5)
            return;
        tFeito = tAgora;
        mFeito = mAgora;
        lFeito = lAgora;
        double b[4], a[4];
        toneAnalogico (tone, tAgora, mAgora, lAgora, b, a);
        // À taxa sobreamostrada o tone stack (que mexe abaixo dos 10 kHz) quase não se desvia.
        bilinear3 (b, a, taxaTone, tb, ta);
    }

    double Amp::processaTone (double x)
    {
        // Forma direta II transposta.
        const double y = tb[0] * x + tz[0];
        tz[0] = tb[1] * x - ta[1] * y + tz[1];
        tz[1] = tb[2] * x - ta[2] * y + tz[2];
        tz[2] = tb[3] * x - ta[3] * y;
        return y;
    }

    double Amp::Potencia::processa (double x, double presAgora, double ressAgora)
    {
        // O tipo: o pré empurra mais ou menos, e a voz antes das válvulas.
        x *= entra;
        if (comVoz)
        {
            const double v = vb[0] * x + vz[0];
            vz[0] = vb[1] * x - va[1] * v + vz[1];
            vz[1] = vb[2] * x - va[2] * v;
            x = v;
        }
        // A realimentação negativa sai do secundário, da tensão no altifalante (uma amostra atrás, à
        // taxa de dentro). A Presença tira-lhe os agudos (passa-altos), a Ressonância a zona dos 90 Hz
        // (passa-banda): aí há menos realimentação, o amp dá mais ganho e a impedância de saída sobe,
        // e a tensão no altifalante segue a impedância dele (o pico da ressonância e a subida nos agudos).
        presLp += kPres * (yAnt - presLp);
        const double agudos = yAnt - presLp;
        const double a1 = 1.0 / (1.0 + svfG * (svfG + svfK)), a2 = svfG * a1, a3 = svfG * a2;
        const double v3 = yAnt - svf2;
        const double v1 = a1 * svf1 + a2 * v3;
        const double v2 = svf2 + a2 * svf1 + a3 * v3;
        svf1 = 2.0 * v1 - svf1;
        svf2 = 2.0 * v2 - svf2;
        const double fb = yAnt - presAgora * agudos - ressAgora * svfK * v1;
        const double u = (1.0 + nfb) * x - nfb * fb;

        // A fonte cede com a corrente (a média do que sai): menos folga, a curva corta mais cedo e
        // o som comprime ("sag"). Ataque de 8 ms, recuperação de 150 ms.
        const double e = std::abs (placaAnt);
        env += (e > env ? kAtaque : kQueda) * (e - env);
        const double folga = 1.0 / (1.0 + sag * env);

        // Push-pull com o cruzamento (a tabela da curva), com anti-aliasing por antiderivada de 2.ª
        // ordem, como os triodos (o atraso de uma amostra a mais na realimentação, a 4x, não se ouve).
        const double v = u / folga;
        double Fv, F2v, Gv;
        pp->primitivas (v, Fv, F2v, Gv);
        const double dv = v - pax;
        const double d1 = std::abs (dv) > 1.0e-5 ? (F2v - paF2) / dv : pp->primitiva (0.5 * (v + pax));
        const double d2 = v - pax2;
        const double y = std::abs (d2) > 1.0e-5 ? 2.0 * (d1 - paD1) / d2 : pp->valor (0.25 * (v + 2.0 * pax + pax2));
        paD1 = d1;
        pax2 = pax;
        paF2 = F2v;
        pax = v;
        placaAnt = y * folga;

        // O transformador de saída: o fluxo no núcleo é a integral da tensão (psi, em unidades de
        // tensão a 100 Hz). A corrente de magnetização (que satura, cúbica) cai na impedância da fonte:
        // perdem-se os graves (abaixo de ~15 Hz sempre; mais com muito nível e quanto mais grave a
        // nota, porque o fluxo cresce com 1/f) e aparecem harmónicos ímpares nos graves.
        const double psiLim = juce::jlimit (-4.0, 4.0, psi);
        const double primario = placaAnt - trW * (psiLim + trB * psiLim * psiLim * psiLim);
        psi += kPsi * primario;

        // A carga do altifalante e, ainda dentro da realimentação, os agudos que o transformador perde.
        const double ys = lb[0] * primario + lz[0];
        lz[0] = lb[1] * primario - la[1] * ys + lz[1];
        lz[1] = lb[2] * primario - la[2] * ys + lz[2];
        lz[2] = lb[3] * primario - la[3] * ys;
        saidaLp += kSaida * (ys - saidaLp);
        yAnt = saidaLp;
        return yAnt * sai;
    }

    double Amp::potencia (double x)
    {
        // A troca de tipo ou de retificador a tocar: os dois andares correm 40 ms e cruzam-se.
        auto& a = pots[(size_t) potAtiva];
        if (potFade == 0)
            return a.processa (x, presAgora, ressAgora);
        auto& b = pots[(size_t) (1 - potAtiva)];
        const double ya = a.processa (x, presAgora, ressAgora), yb = b.processa (x, presAgora, ressAgora);
        const double t = 1.0 - (double) potFade / (double) potFadeTotal;
        const double g = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * t);
        if (--potFade == 0)
            potAtiva = 1 - potAtiva;
        return g * yb + (1.0 - g) * ya;
    }

    void Amp::process (float* d, int n, const Botoes& bt, bool leve)
    {
        if (n <= 0)
            return;
        const int f = fator (leve);
        if (f != fatorAtual)
        {
            configura (f);
            os2.reset();
            os4.reset();
        }

        // O tipo de andar de potência e o retificador: no arranque já certos; a tocar, com cruzamento.
        const int tipoAlvo = juce::jlimit (0, numTiposPotencia - 1, bt.tipoPotencia);
        const int retAlvo = juce::jlimit (0, numRetificadores - 1, bt.retificador);
        if ((tipoAlvo != tipoPot || retAlvo != retif) && (primeiro || potFade == 0))
        {
            tipoPot = tipoAlvo;
            retif = retAlvo;
            if (primeiro)
            {
                ajustaPotencia (pots[(size_t) potAtiva], tipoPot, retif);
                pots[(size_t) potAtiva].limpa();
            }
            else
            {
                auto& b = pots[(size_t) (1 - potAtiva)];
                b = pots[(size_t) potAtiva];
                ajustaPotencia (b, tipoPot, retif);
                b.refazAdaa();
                potFade = potFadeTotal;
            }
        }

        // Os alvos dos botões; à taxa de dentro deslizam (30 ms).
        const double aAlvo = potDrive (bt.drive);
        double compAlvo = std::pow (aAlvo, -compensacao);
        if (subidaDb != nullptr && bt.drive > 4.0f)
        {
            const double pos = juce::jlimit (0.0, 6.0, (double) bt.drive - 4.0);
            const int k = juce::jmin (5, (int) pos);
            const double sobe = subidaDb[k] + (pos - k) * (subidaDb[k + 1] - subidaDb[k]);
            compAlvo *= std::pow (10.0, -(1.0 - subidaFica) * sobe / 20.0);
        }
        const double presAlvo = presMax * juce::jlimit (0.0, 1.0, bt.presenca / 10.0);
        const double ressAlvo = ressMax * juce::jlimit (0.0, 1.0, bt.ressonancia / 10.0);
        const double potAlvo = std::pow (10.0, (juce::jlimit (0.0f, 10.0f, bt.potencia) - 5.0) * 0.12) * potGanho;
        const double tAlvo = potLinear (bt.agudos), mAlvo = potLinear (bt.medios), lAlvo = potGraves (bt.graves);
        // O ruído: 3 dB por passo, nada a 0. O chiado entra na grelha do 1.º andar (volts; com a mesma
        // densidade na banda audível a 4x e a 2x); o zumbido à entrada do andar de potência.
        auto ruido = [] (float botao, double maximo) { return botao <= 0.0f ? 0.0 : maximo * std::pow (10.0, (juce::jmin (10.0f, botao) - 10.0) * 0.15); };
        const double chiadoAlvo = ruido (bt.chiado, chiadoMax * std::sqrt (foraAte >= 0 ? 1.0 : (double) f));
        const double zumbidoAlvo = ruido (bt.zumbido, zumbidoMax);
        if (primeiro)
        {
            aAgora = aAlvo;
            compAgora = compAlvo;
            presAgora = presAlvo;
            ressAgora = ressAlvo;
            potAgora = potAlvo;
            tAgora = tAlvo;
            mAgora = mAlvo;
            lAgora = lAlvo;
            chiadoAgora = chiadoAlvo;
            zumbidoAgora = zumbidoAlvo;
            topoAgora = std::pow (10.0, topoDb * juce::jlimit (0.0, 1.0, (bt.drive - 5.0) / 5.0) / 20.0);
            primeiro = false;
        }

        // O boost, à frente de tudo (é linear: corre à taxa de fora). Liga e desliga em 10 ms.
        // Os médios a +boostDb: a 1,5 kHz o filtro dá 0,88 (corta 1 dB), e o ganho compensa-o.
        const double boostAlvo = bt.boost ? 1.0 : 0.0;
        const double g = std::pow (10.0, juce::jlimit (0.0f, 12.0f, bt.boostDb) / 20.0) / 0.88;
        if (primeiroBoost)
        {
            boostMix = boostAlvo;
            boostG = g;
            primeiroBoost = false;
        }
        if (boostAlvo > 0.0 || boostMix > 0.0)
        {
            for (int i = 0; i < n; ++i)
            {
                boostMix += kRampa * (boostAlvo - boostMix);
                boostG += kRampa * (g - boostG);
                const double x = d[i];
                boostLp += kBoostGraves * (x - boostLp);
                const double medios = (x - boostLp) + 0.2 * boostLp;   // os graves a -14 dB
                boostTopo += kBoostAgudos * (medios - boostTopo);       // e os agudos de cima a cair
                d[i] = (float) (x + boostMix * (boostG * boostTopo - x));
            }
            if (boostAlvo == 0.0 && boostMix < 1.0e-4)
                boostMix = 0.0;
        }
        else
        {
            // Desligado, os filtros continuam a ouvir a guitarra (duas contas por amostra): ao ligar
            // não arrancam do zero, o que dava um estalo (um degrau na inclinação do sinal).
            for (int i = 0; i < n; ++i)
            {
                const double x = d[i];
                boostLp += kBoostGraves * (x - boostLp);
                boostTopo += kBoostAgudos * (((x - boostLp) + 0.2 * boostLp) - boostTopo);
            }
            boostG = g;
        }

        // O gate do Lead: ouve a guitarra (antes do boost não importa: decide pelo envelope dela).
        const bool comGate = canal == lead && bt.gate;
        bool aplicaGate = false;
        if (comGate || gateGanho < 1.0)
        {
            aplicaGate = true;
            const double abre = std::pow (10.0, juce::jlimit (-100.0f, 0.0f, bt.gateLimiarDb) / 20.0), fecha = abre * 0.5;
            for (int i = 0; i < n; ++i)
            {
                const double e = std::abs ((double) d[i]);
                gateEnv = e > gateEnv ? e : gateEnv + kGateEnv * (e - gateEnv);
                if (! comGate || gateEnv > abre)
                {
                    gateAberto = true;
                    gateRetem = gateRetencao;
                }
                else if (gateAberto)
                {
                    // Entre os dois limiares fica como está; abaixo do de fecho, conta a retenção.
                    if (gateEnv >= fecha)
                        gateRetem = gateRetencao;
                    else if (--gateRetem <= 0)
                    {
                        gateAberto = false;
                        gateCauda = true;
                    }
                }
                // v0.55: a cauda da nota (depois de o gate ter estado aberto) não se corta de uma vez: abaixo do
                // limiar de fecho o ganho desce com o quadrado do nível (expansão 1:3) e só fecha de todo 20 dB
                // abaixo dele. Com o Drive alto a saída da nota ainda estava a -30 dB quando o gate fechava
                // em 80 ms (7 dB por 50 ms); entre notas fecha como antes.
                double alvo = gateAberto ? 1.0 : 0.0;
                if (! gateAberto && gateCauda)
                {
                    const double r = juce::jmin (1.0, gateEnv / fecha);
                    if (r < 0.1)
                        gateCauda = false;
                    else
                        alvo = r * r;
                }
                gateGanho += (alvo > gateGanho ? kGateAbre : kGateFecha) * (alvo - gateGanho);
                gateBloco[(size_t) i] = (float) gateGanho;
            }
            if (! comGate && gateGanho > 0.9999)
                gateGanho = 1.0;
        }

        // O ganho a mais no fim do Drive: depois do gate (que ouve a guitarra) e antes de tudo o resto.
        if (! soPot)
        {
            const double t = juce::jlimit (0.0, 1.0, (bt.drive - 5.0) / 5.0);
            const double topoAlvo = std::pow (10.0, topoDb * t / 20.0);
            if (topoAlvo != 1.0 || topoAgora != 1.0)
                for (int i = 0; i < n; ++i)
                {
                    topoAgora += kRampa * (topoAlvo - topoAgora);
                    d[i] = (float) ((double) d[i] * topoAgora);
                }
            if (std::abs (topoAgora - topoAlvo) < 1.0e-6)
                topoAgora = topoAlvo;
        }

        // A resposta à palhetada (v0.54): o ganho de cada amostra, para depois da potência. Pelo Drive: nada
        // até ao 4 (o de origem: os presets soam igual), tudo do 9 para cima.
        const double pesoAtq = soPot ? 0.0 : juce::jlimit (0.0, 1.0, (bt.drive - 4.0) / 5.0);
        // v0.59 (o utilizador: «o amp nativo precisa de mais ataque na palhetada»): no Crunch e no Lead o pré
        // já come o golpe com o ganho baixo (Lead A no Drive 3: 2,5 dB, a guitarra tem 8,5), por isso aí o
        // golpe e o estalo começam no Drive 1 e estão todos no 7, e a nota desce um pouco mais (o golpe a
        // mais não sobe o volume). O toque (forte contra fraco) fica pelo Drive.
        const double pesoGolpe = soPot ? 0.0 : canal == clean ? pesoAtq : juce::jlimit (0.0, 1.0, (bt.drive - 1.0) / 6.0);
        const double compDb = canal == clean ? compAtqDb : compAtqDb + 1.5;
        const double atqDb = atqMaxDb * pesoGolpe;
        const double expK = expMax * pesoAtq;
        const bool aplicaAtq = atqDb > 0.0 || expK > 0.0 || atqG != 1.0;
        if (aplicaAtq)
        {
            double atqEAlvo = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double x = d[i];
                atqHp = kAtqHp * (atqHp + x - atqHpX);
                atqHpX = x;
                const double e = std::abs (atqHp);
                atqR += (e > atqR ? kAtqRa : kAtqRq) * (e - atqR);
                atqL += (e > atqL ? kAtqLa : kAtqLq) * (e - atqL);
                // O alvo de 16 em 16 amostras (0,33 ms a 48 kHz; os logaritmos são o que custa, e na poupança
                // de CPU este bocado pesa tanto como a 4x); o ganho desliza à mesma, 1 ms a subir.
                if ((i & 15) == 0)
                {
                    // Compensação: a nota fica um pouco abaixo (o golpe tem lugar sem subir o pico de tudo e
                    // sem ir parar ao limitador da saída).
                    double alvoDb = -compDb * pesoGolpe;
                    atqEAlvo = 0.0;
                    if (atqR > 1.0e-5)
                    {
                        const double rDb = 20.0 * std::log10 (atqR), lDb = 20.0 * std::log10 (atqL + 1.0e-9);
                        // O golpe: quanto o rápido passa o lento (até 12 dB), mais com a palheta forte.
                        const double golpe = juce::jlimit (0.0, 12.0, rDb - lDb) / 12.0;
                        const double forca = juce::jlimit (0.0, 1.0, (rDb + 40.0) / 34.0);
                        // A nota: mais alta quando se palheta mais forte (0 dB com a guitarra a -18 dBFS).
                        alvoDb += atqDb * golpe * forca + expK * juce::jlimit (-14.0, 10.0, lDb + 18.0);
                        // O estalo só no golpe a sério: nas notas paradas o envelope rápido já anda uns dB acima
                        // do lento (a ondulação), e sem esta folga os agudos ficavam sempre um pouco acima.
                        atqEAlvo = juce::jlimit (0.0, 1.0, (rDb - lDb - 3.0) / 9.0) * forca;
                    }
                    atqAlvo = std::pow (10.0, juce::jlimit (-3.0, 9.0, alvoDb) / 20.0);
                }
                const double alvo = atqAlvo;
                atqG += (alvo > atqG ? kAtqGa : kAtqGq) * (alvo - atqG);
                atqBloco[(size_t) i] = (float) atqG;
                atqE += (atqEAlvo > atqE ? kAtqGa : kAtqEq) * (atqEAlvo - atqE);
                estaloBloco[(size_t) i] = (float) (estaloMax * pesoGolpe * atqE);
            }
            if (atqDb == 0.0 && expK == 0.0 && std::abs (atqG - 1.0) < 1.0e-4)
                atqG = 1.0;
        }

        if (foraAte >= 0 && ! soPot)
        {
            // Os andares de fora (só na poupança de CPU), à taxa de fora; saem em volts. O chiado entra
            // aqui (à taxa de fora: a mesma densidade na banda audível) e desliza como lá dentro.
            const double kToneFora = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.03), rate / 32.0);
            for (int pos = 0; pos < n; pos += 32)
            {
                if (andarDoTone <= foraAte)
                {
                    tAgora += kToneFora * (tAlvo - tAgora);
                    mAgora += kToneFora * (mAlvo - mAgora);
                    lAgora += kToneFora * (lAlvo - lAgora);
                    atualizaTone();
                }
                chiadoAgora += kToneFora * (chiadoAlvo - chiadoAgora);
                if (chiadoAlvo == 0.0 && chiadoAgora < 1.0e-3 * chiadoMax)
                    chiadoAgora = 0.0;
                const int fim = juce::jmin (n, pos + 32);
                for (int i = pos; i < fim; ++i)
                {
                    aAgora += kSuaveFora * (aAlvo - aAgora);
                    double y = (double) d[i] * voltsPorUnidade;
                    if (chiadoAgora > 0.0)
                    {
                        semente ^= semente << 13;
                        semente ^= semente >> 17;
                        semente ^= semente << 5;
                        y += chiadoAgora * 1.7320508 * ((double) semente * (2.0 / 4294967295.0) - 1.0);
                    }
                    d[i] = (float) andaDe (0, foraAte, y);
                }
            }
        }

        auto& os = osDe (leve);
        float* canais[] = { d };
        juce::dsp::AudioBlock<float> bloco (canais, 1, (size_t) n);
        auto cima = os.processSamplesUp (bloco);
        float* u = cima.getChannelPointer (0);
        const int m = (int) cima.getNumSamples();
        const double kTone = umPolo (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.03), fs / 32.0);

        for (int pos = 0; pos < m; pos += 32)
        {
            // O tone stack refaz os coeficientes de 32 em 32 amostras (só se os botões mexeram).
            if (andarDoTone > foraAte)
            {
                tAgora += kTone * (tAlvo - tAgora);
                mAgora += kTone * (mAlvo - mAgora);
                lAgora += kTone * (lAlvo - lAgora);
                atualizaTone();
            }
            // O ruído desliza de 32 em 32 amostras e, a chegar a zero, fica zero (sem contas).
            if (foraAte < 0)
            {
                chiadoAgora += kTone * (chiadoAlvo - chiadoAgora);
                if (chiadoAlvo == 0.0 && chiadoAgora < 1.0e-3 * chiadoMax)
                    chiadoAgora = 0.0;
            }
            zumbidoAgora += kTone * (zumbidoAlvo - zumbidoAgora);
            if (zumbidoAlvo == 0.0 && zumbidoAgora < 1.0e-3 * zumbidoMax)
                zumbidoAgora = 0.0;
            if (zumbidoAgora > 0.0)
            {
                // O oscilador por rotação perde a norma devagar: acerta-se aqui.
                const double r = 1.5 - 0.5 * (humC * humC + humS * humS);
                humC *= r;
                humS *= r;
            }

            const int fim = juce::jmin (m, pos + 32);
            for (int i = pos; i < fim; ++i)
            {
                if (andarDoDrive > foraAte)
                    aAgora += kSuave * (aAlvo - aAgora);
                compAgora += kSuave * (compAlvo - compAgora);
                presAgora += kSuave * (presAlvo - presAgora);
                ressAgora += kSuave * (ressAlvo - ressAgora);
                potAgora += kSuave * (potAlvo - potAgora);

                if (soPot)
                {
                    u[i] = (float) potencia ((double) u[i]);
                    continue;
                }
                double y = foraAte < 0 ? (double) u[i] * voltsPorUnidade : (double) u[i];
                if (foraAte < 0 && chiadoAgora > 0.0)
                {
                    // Ruído branco (xorshift), uniforme: o desvio-padrão é chiadoAgora.
                    semente ^= semente << 13;
                    semente ^= semente >> 17;
                    semente ^= semente << 5;
                    y += chiadoAgora * 1.7320508 * ((double) semente * (2.0 / 4294967295.0) - 1.0);
                }
                y = andaDe (foraAte + 1, numAndares - 1, y);
                y *= potAgora;
                if (aplicaGate)
                    y *= gateBloco[(size_t) juce::jmin (n - 1, i / f)];
                if (zumbidoAgora > 0.0)
                {
                    // A ondulação da fonte: 100 Hz (retificação de onda completa) e 50 Hz, com os
                    // harmónicos ímpares de um zumbido de massa (os cossenos múltiplos por Chebyshev).
                    const double c = humC, c2 = c * c;
                    const double t2 = 2.0 * c2 - 1.0, t3 = (4.0 * c2 - 3.0) * c, t4 = 2.0 * t2 * t2 - 1.0;
                    const double t6 = 2.0 * t3 * t3 - 1.0;
                    y += zumbidoAgora * (0.5 * c + t2 + 0.35 * t3 + 0.3 * t4 + 0.12 * t6);
                    const double cn = humC * humRc - humS * humRs;
                    humS = humS * humRc + humC * humRs;
                    humC = cn;
                }
                y = potencia (y);
                // Depois da potência: antes dela a saturação voltava a cortar o golpe.
                if (aplicaAtq)
                    y *= atqBloco[(size_t) juce::jmin (n - 1, i / f)];
                u[i] = (float) (y * nivel * compAgora * sinal);
            }
        }
        os.processSamplesDown (bloco);

        // O estalo da palheta (v0.54): os agudos do golpe sobem (passa-altos de um polo a 1,5 kHz).
        if (aplicaAtq)
            for (int i = 0; i < n; ++i)
            {
                const double x = d[i];
                hfY = kHf * (hfY + x - hfX);
                hfX = x;
                d[i] = (float) (x + estaloBloco[(size_t) i] * hfY);
            }

        // Sem parte contínua (a assimetria das válvulas faz alguma): passa-altos a 8 Hz.
        for (int i = 0; i < n; ++i)
        {
            const double x = d[i];
            dcY += kDc * (x - dcY);
            const double y = x - dcY;
            d[i] = std::isfinite (y) ? (float) y : 0.0f;
        }
        juce::ignoreUnused (dcX);
    }
}

