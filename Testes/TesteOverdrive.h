#pragma once

// Testes do Overdrive da v0.40: a resposta ao volume da guitarra (com a entrada mais baixa, menos
// harmónicos), a Alimentação 9 V / 18 V e a Qualidade de origem (4x). Inclui-se no Teste.cpp
// (precisa de 'verifica', 'verificaTempo', 'liga' e 'processaFrase'); BactoneTeste --overdrive corre
// só estes, e BactoneTeste --od-dinamica só mostra as medidas.

#include "../Source/Pedais.h"
#include "GuitarraSintetica.h"

namespace testeOverdrive
{
    using OD = fx::Overdrive;
    using Vec = std::vector<float>;

    inline Vec seno (double sr, double hz, double segundos, float amp)
    {
        Vec x ((size_t) (sr * segundos));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        return x;
    }

    // Energia de uma frequência (Goertzel), a partir de 'inicio'.
    inline double energia (const Vec& x, size_t inicio, double hz, double sr)
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (size_t i = inicio; i < x.size(); ++i)
        {
            const double s0 = x[i] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        return s1 * s1 + s2 * s2 - c * s1 * s2;
    }

    // O pedal ligado com estes botões (Tom e Nível a 5), em blocos.
    inline Vec corre (const Vec& entrada, double sr, int bloco, int voz, float drive, int qualidade, const OD::Extras& e, float graves = 5.0f)
    {
        OD od;
        od.prepare (sr, bloco);
        auto x = entrada;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            od.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, drive, 5.0f, 5.0f, voz, graves, qualidade, e);
        return x;
    }

    // Distorção harmónica total (dB: harmónicos 2.º a 20.º contra a fundamental) de um seno de
    // 220 Hz com esta amplitude (0,5 = os picos da guitarra sintética, -6 dBFS: o volume todo).
    inline double thdDb (double sr, int bloco, int voz, float drive, float amplitude, const OD::Extras& e, int qualidade = 2)
    {
        constexpr double hz = 220.0;
        const auto y = corre (seno (sr, hz, 1.0, amplitude), sr, bloco, voz, drive, qualidade, e);
        const size_t inicio = y.size() / 2;
        const double f = energia (y, inicio, hz, sr);
        double h = 0.0;
        for (int k = 2; k <= 20 && k * hz < 0.45 * sr; ++k)
            h += energia (y, inicio, k * hz, sr);
        return 10.0 * std::log10 ((h + 1.0e-30) / (f + 1.0e-30));
    }

    inline OD::Extras extrasCom (int diodo, int alimentacao)
    {
        OD::Extras e;
        e.diodo = diodo;
        e.alimentacao = alimentacao;
        return e;
    }

    // A tabela: THD por voz (e díodo, nos modos de díodos), Drive e nível de entrada.
    inline void mostraDinamica (double sr, int bloco)
    {
        for (int alim = 0; alim < 2; ++alim)
        {
            std::printf ("Alimentação %s (THD em dB; entrada 0 / -6 / -12 / -20 / -30 dB do volume todo):\n", alim == 0 ? "9 V" : "18 V");
            for (int voz = 0; voz < OD::numVoices; ++voz)
                for (int d = 0; d < (OD::modoDiodos (voz) ? OD::numDiodos : 1); ++d)
                {
                    std::printf ("  voz %d díodo %d:", voz, d);
                    for (float drive : { 2.0f, 5.0f, 8.0f })
                    {
                        std::printf ("  D%.0f", drive);
                        for (double nivel : { 0.0, -6.0, -12.0, -20.0, -30.0 })
                            std::printf (" %6.1f", thdDb (sr, bloco, voz, drive, 0.5f * (float) juce::Decibels::decibelsToGain (nivel), extrasCom (d, alim)));
                    }
                    std::printf ("\n");
                }
        }
    }

    // Volume da frase (volume K) com o pedal ligado com estes parâmetros, contra o som sem pedal.
    inline double volumeProc (double sr, int bloco, const std::vector<std::pair<const char*, float>>& valores)
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        for (auto& [id, v] : valores)
            liga (p, id, v);
        p.prepareToPlay (sr, bloco);
        return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
    }
}

// --- v0.88: os modos de circuito (Clássico, Transparente, Apertado), o nível real, o ruído, o Corte de
// agudos e o Brilho. As tabelas de referência vêm do ngspice (docs/dsp/bancada-overdrive/tabelas.py).
namespace testeOverdrive
{
    // O ganho (dB, volts por volt) do circuito de uma voz numa frequência, com um seno pequeno
    // (0,1 mV): os dois sistemas a 4x, como no pedal com a Qualidade Normal. hz par (meio segundo
    // com um número inteiro de ciclos).
    inline double ganhoCircuitoDb (int voz, float drive, float tom, double hz, double sr)
    {
        fx::circuito::Rede a, b;
        const bool tr = voz == OD::transparente;
        if (tr)
            OD::redesTransparente (a, b, drive, tom, 5.0f, OD::tightOrigem);
        else
            OD::redesClassico (a, b, voz == OD::apertado, drive, tom, 5.0f, OD::tightOrigem);
        const double taxa = 4.0 * sr;
        fx::circuito::Andar<fx::Diodos> andarA, andarB;
        if (! andarA.atualiza (a, 1.0 / taxa) || ! andarB.atualiza (b, 1.0 / taxa))
            return -300.0;
        fx::Diodos d;
        d.configura (tr ? OD::germanio : OD::silicio, tr ? andarB.s.K : andarA.s.K);
        const int n = (int) taxa;
        constexpr double amp = 1.0e-4;
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double fase = juce::MathConstants<double>::twoPi * hz * (double) i / taxa, in = amp * std::sin (fase);
            double y[fx::circuito::maxSaidas] {}, o = 0.0;
            andarA.passo (&in, y, d);
            andarB.passo (y, &o, d);
            if (i >= n / 2)
            {
                re += o * std::sin (fase);
                im += o * std::cos (fase);
            }
        }
        return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / (double) (n / 2) / amp + 1.0e-30);
    }

    // O ganho do pedal (dB) numa frequência, com um seno pequeno (a direito), Nível 5.
    inline double ganhoPedalDb (double sr, int bloco, int voz, float drive, float tom, double hz, const OD::Extras& e, float amp = 0.0002f)
    {
        OD od;
        od.prepare (sr, bloco);
        auto x = seno (sr, hz, 1.0, amp);
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            od.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, drive, tom, 5.0f, voz, 5.0f, 2, e);
        const size_t inicio = x.size() / 2;
        return 10.0 * std::log10 (energia (x, inicio, hz, sr) / (0.25 * (double) amp * amp * (double) (x.size() - inicio) * (double) (x.size() - inicio)) + 1.0e-30);
    }

    // Ponderação A (IEC 61672) com filtros de 1.ª ordem pela transformação bilinear: dois passa-altos
    // a 20,6 Hz, um a 107,7 Hz, um a 737,9 Hz e dois passa-baixos a 12194 Hz. O ganho total não
    // interessa: só se comparam níveis.
    inline Vec pesoA (Vec x, double sr)
    {
        struct F { double hz; bool alto; };
        for (const F f : { F { 20.598997, true }, F { 20.598997, true }, F { 107.65265, true }, F { 737.86223, true }, F { 12194.217, false }, F { 12194.217, false } })
        {
            const double w = juce::MathConstants<double>::twoPi * f.hz, k = 2.0 * sr, a1 = (w - k) / (w + k);
            const double b0 = (f.alto ? k : w) / (w + k), b1 = f.alto ? -b0 : b0;
            double xa = 0.0, ya = 0.0;
            for (auto& v : x)
            {
                const double y = b0 * (double) v + b1 * xa - a1 * ya;
                xa = (double) v;
                ya = y;
                v = (float) y;
            }
        }
        return x;
    }
    inline double dbRms (const Vec& x, size_t inicio = 0)
    {
        double s = 0.0;
        for (size_t i = inicio; i < x.size(); ++i)
            s += (double) x[i] * x[i];
        return 10.0 * std::log10 (s / (double) juce::jmax ((size_t) 1, x.size() - inicio) + 1.0e-30);
    }
    // Ruído branco com este nível RMS (dBFS), sempre o mesmo.
    inline Vec ruidoBranco (double sr, double segundos, double dbfs)
    {
        juce::Random r (20261216);
        Vec x ((size_t) (sr * segundos));
        for (auto& v : x)
        {
            float s = 0.0f;
            for (int k = 0; k < 6; ++k)
                s += r.nextFloat() - 0.5f;
            v = s;
        }
        const float g = (float) std::pow (10.0, (dbfs - dbRms (x)) / 20.0);
        for (auto& v : x)
            v *= g;
        return x;
    }
}

static void testaOverdriveCircuitos (double sr, int bloco)
{
    using namespace testeOverdrive;
    std::printf ("\n--- v0.88: Overdrive, modos de circuito (Clássico, Transparente, Apertado), nível real e ruído ---\n");

    // 1. O motor de circuito sozinho: um RC (1 kOhm, 159,155 nF: 1 kHz) dá -3,01 dB a 1 kHz e
    // -20,04 dB a 10 kHz (o da regra do trapézio a 192 kHz fica a menos de 0,1 dB); um amp. op.
    // inversor de ganho 10 dá 20 dB; uma rede com um nó solto não se resolve.
    {
        using namespace fx::circuito;
        auto ganho = [&] (const Rede& rede, double hz)
        {
            Andar<fx::Diodos> andar;
            const double taxa = 4.0 * sr;
            if (! andar.atualiza (rede, 1.0 / taxa))
                return -300.0;
            fx::Diodos d;
            double re = 0.0, im = 0.0;
            const int n = (int) taxa;
            for (int i = 0; i < n; ++i)
            {
                const double fase = juce::MathConstants<double>::twoPi * hz * (double) i / taxa, in = std::sin (fase);
                double y[maxSaidas] {};
                andar.passo (&in, y, d);
                if (i >= n / 2) { re += y[0] * std::sin (fase); im += y[0] * std::cos (fase); }
            }
            return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / (double) (n / 2) + 1.0e-30);
        };
        Rede rc;
        { const int in = rc.no(), o = rc.no(); rc.fonte (in); rc.r (in, o, 1.0e3); rc.c (o, 0, 159.155e-9); rc.saida (o); }
        Rede inv;
        { const int in = inv.no(), m = inv.no(), o = inv.no(); inv.fonte (in); inv.r (in, m, 1.0e3); inv.r (m, o, 10.0e3); inv.ampop (0, m, o); inv.saida (o); }
        Rede solta;
        { const int in = solta.no(), o = solta.no(), perdido = solta.no(); solta.fonte (in); solta.r (in, o, 1.0e3); solta.saida (perdido); }
        Sistema sis;
        const double g1k = ganho (rc, 1000.0), g10k = ganho (rc, 10000.0), gInv = ganho (inv, 1000.0);
        std::printf ("      Motor de circuito: RC de 1 kHz dá %.2f dB a 1 kHz e %.2f dB a 10 kHz; inversor de ganho 10: %.2f dB\n", g1k, g10k, gInv);
        verifica (std::abs (g1k + 3.01) < 0.05 && std::abs (g10k + 20.04) < 0.1 && std::abs (gInv - 20.0) < 0.01 && ! sis.monta (solta, 1.0 / sr),
                  "circuito: o motor resolve um RC e um amp. op. inversor como a teoria, e recusa uma rede com um nó solto");
        const double w25 = OD::curvaW (0.25), w50 = OD::curvaW (0.5), w75 = OD::curvaW (0.75);
        verifica (std::abs (w25 - 0.1) < 0.001 && std::abs (w50 - 0.5) < 1.0e-9 && std::abs (w75 - 0.9) < 0.001 && OD::curvaW (0.0) == 0.0 && OD::curvaW (1.0) == 1.0,
                  "circuito: o potenciómetro de Tom do Clássico tem a curva W (10 % a um quarto, 50 % a meio, 90 % a três quartos)");
    }

    // 2. A resposta de sinal pequeno de cada circuito contra o ngspice (ganho em dB, volts por
    // volt, a 100, 300, 720, 1500, 3000 e 6000 Hz; ±1 dB), em cinco pontos do Drive e do Tom.
    {
        struct Ref { int voz; float drive, tom; double db[6]; };
        static constexpr double hz[6] = { 100.0, 300.0, 720.0, 1500.0, 3000.0, 6000.0 };
        static const Ref tabela[] = {
            { OD::classico, 0.0f, 5.0f, { 5.24, 12.59, 15.77, 13.91, 9.33, 3.66 } },
            { OD::classico, 5.0f, 0.0f, { 9.59, 16.23, 16.77, 13.64, 9.66, 5.70 } },
            { OD::classico, 5.0f, 5.0f, { 9.81, 17.99, 21.27, 19.43, 14.82, 8.98 } },
            { OD::classico, 5.0f, 10.0f, { 9.98, 18.95, 24.71, 26.71, 25.70, 21.99 } },
            { OD::classico, 10.0f, 5.0f, { 23.40, 31.95, 35.25, 33.11, 27.33, 18.71 } },
            { OD::apertado, 0.0f, 5.0f, { -5.75, 2.09, 6.31, 6.60, 3.68, -1.25 } },
            { OD::apertado, 5.0f, 0.0f, { -2.92, 7.63, 9.95, 7.47, 4.03, 1.24 } },
            { OD::apertado, 5.0f, 5.0f, { -2.76, 9.02, 14.56, 15.13, 12.27, 7.34 } },
            { OD::apertado, 5.0f, 10.0f, { -2.62, 10.01, 18.23, 22.69, 23.30, 20.39 } },
            { OD::apertado, 10.0f, 5.0f, { 11.20, 24.97, 30.79, 31.35, 28.17, 22.09 } },
            { OD::transparente, 0.0f, 5.0f, { 13.80, 13.72, 13.51, 14.26, 13.96, 11.64 } },
            { OD::transparente, 5.0f, 0.0f, { 17.48, 21.39, 21.37, 16.20, 8.44, -0.38 } },
            { OD::transparente, 5.0f, 5.0f, { 17.64, 22.69, 25.91, 24.04, 17.96, 9.69 } },
            { OD::transparente, 5.0f, 10.0f, { 17.80, 23.87, 29.88, 31.79, 29.22, 23.03 } },
            { OD::transparente, 10.0f, 5.0f, { 28.28, 39.23, 47.08, 45.98, 38.20, 27.35 } } };
        double pior = 0.0;
        juce::String onde;
        for (const auto& r : tabela)
            for (int k = 0; k < 6; ++k)
            {
                const double erro = std::abs (ganhoCircuitoDb (r.voz, r.drive, r.tom, hz[k], sr) - r.db[k]);
                if (erro > pior)
                {
                    pior = erro;
                    onde = BactoneProcessor::odVoiceNames[r.voz] + " Drive " + juce::String (r.drive, 0) + " Tom " + juce::String (r.tom, 0) + ", " + juce::String (hz[k], 0) + " Hz";
                }
            }
        std::printf ("      Circuitos contra o ngspice, resposta de sinal pequeno (15 pontos, 6 frequências): maior diferença %.2f dB (%s)\n", pior, onde.toRawUTF8());
        verifica (pior < 1.0, "circuito: a resposta do Clássico, do Apertado e do Transparente bate com o circuito de referência (±1 dB)");

        // E o pedal inteiro (sobreamostragem, volts, Nível) tem a mesma forma: 3 kHz e 100 Hz contra
        // 720 Hz, com o Drive e o Tom a 5.
        double piorPedal = 0.0;
        for (int voz : { (int) OD::classico, (int) OD::apertado, (int) OD::transparente })
        {
            const auto& r = tabela[voz == OD::classico ? 2 : voz == OD::apertado ? 7 : 12];
            const double g720 = ganhoPedalDb (sr, bloco, voz, 5.0f, 5.0f, 720.0, {});
            piorPedal = juce::jmax (piorPedal, std::abs ((ganhoPedalDb (sr, bloco, voz, 5.0f, 5.0f, 3000.0, {}) - g720) - (r.db[4] - r.db[2])),
                                    std::abs ((ganhoPedalDb (sr, bloco, voz, 5.0f, 5.0f, 100.0, {}) - g720) - (r.db[0] - r.db[2])));
        }
        std::printf ("      Pedal contra o ngspice, 100 Hz e 3 kHz em relação a 720 Hz (Drive 5, Tom 5): maior diferença %.2f dB\n", piorPedal);
        verifica (piorPedal < 1.0, "circuito: o pedal inteiro (sobreamostragem, volts, Nível) tem a forma do circuito de referência (±1 dB)");
    }

    // 3. A distorção de um Lá (220 Hz) contra o ngspice: harmónicos 2.º a 20.º com o seno a 2,18 V,
    // 0,55 V e 0,22 V (0,5, 0,125 e 0,05 da escala numa placa de 12 dBu), Drive 5 e 10 (±2 dB).
    {
        struct Ref { int voz; float drive; double thd[3]; };
        static const Ref tabela[] = {
            { OD::classico, 5.0f, { -23.7, -16.8, -15.9 } },
            { OD::classico, 10.0f, { -23.6, -16.2, -14.0 } },
            { OD::apertado, 5.0f, { -20.9, -18.0, -27.0 } },
            { OD::apertado, 10.0f, { -20.0, -13.6, -12.4 } },
            { OD::transparente, 5.0f, { -20.2, -17.9, -22.4 } },
            { OD::transparente, 10.0f, { -17.3, -11.4, -13.6 } } };
        static constexpr float amp[3] = { 0.5f, 0.125f, 0.05f };
        double pior = 0.0;
        for (const auto& r : tabela)
            for (int k = 0; k < 3; ++k)
                pior = juce::jmax (pior, std::abs (thdDb (sr, bloco, r.voz, r.drive, amp[k], extrasCom (OD::silicio, 0)) - r.thd[k]));
        std::printf ("      Circuitos contra o ngspice, distorção de um Lá (3 níveis, Drive 5 e 10): maior diferença %.2f dB\n", pior);
        verifica (pior < 2.0, "circuito: a distorção do Clássico, do Apertado e do Transparente bate com o circuito de referência (±2 dB)");
    }

    // 4. O Apertado contra o Clássico (Drive 5, Tom 5): menos graves (100 Hz contra 1,5 kHz, 6 dB ou
    // mais abaixo), mais aberto em cima (6 kHz contra 1,5 kHz) e menos ganho com o Drive no máximo.
    {
        auto g = [&] (int voz, float drive, double f) { return ganhoCircuitoDb (voz, drive, 5.0f, f, sr); };
        const double gravesC = g (OD::classico, 5.0f, 100.0) - g (OD::classico, 5.0f, 1500.0), gravesA = g (OD::apertado, 5.0f, 100.0) - g (OD::apertado, 5.0f, 1500.0);
        const double agudosC = g (OD::classico, 5.0f, 6000.0) - g (OD::classico, 5.0f, 1500.0), agudosA = g (OD::apertado, 5.0f, 6000.0) - g (OD::apertado, 5.0f, 1500.0);
        const double maxC = g (OD::classico, 10.0f, 720.0), maxA = g (OD::apertado, 10.0f, 720.0);
        std::printf ("      Apertado contra Clássico: 100 Hz (contra 1,5 kHz) %.1f / %.1f dB; 6 kHz %.1f / %.1f dB; ganho no máximo %.1f / %.1f dB\n",
                     gravesA, gravesC, agudosA, agudosC, maxA, maxC);
        verifica (gravesA < gravesC - 6.0 && agudosA > agudosC + 1.5 && maxA < maxC - 3.0,
                  "overdrive: o Apertado corta os graves (também no som limpo), é mais aberto em cima e tem menos ganho do que o Clássico");
    }

    // 5. O nível real: os volts da escala toda vêm da placa (12 dBu: 4,36 V). Numa placa mais
    // sensível (1 V na escala toda) a mesma amostra chega mais fraca aos díodos: com o seno forte o
    // Clássico tem muito mais harmónicos (o limpo que passa por cima pesa menos). O ganho de sinal
    // pequeno não muda com a placa (o que entra multiplicado sai dividido).
    {
        OD::Extras fraca;
        fraca.voltsFS = 1.0f;
        const double thd12 = thdDb (sr, bloco, OD::classico, 5.0f, 0.5f, {}), thd1 = thdDb (sr, bloco, OD::classico, 5.0f, 0.5f, fraca);
        const double g12 = ganhoPedalDb (sr, bloco, OD::classico, 5.0f, 5.0f, 720.0, {}, 0.00002f), g1 = ganhoPedalDb (sr, bloco, OD::classico, 5.0f, 5.0f, 720.0, fraca, 0.00002f);
        std::printf ("      Nível real: Clássico com o seno forte, placa de 12 dBu %.1f dB de THD, placa de 1 V %.1f dB; ganho de sinal pequeno %.2f / %.2f dB\n", thd12, thd1, g12, g1);
        verifica (std::abs (OD::voltsDeDbu (12.0) - OD::voltsOrigem) < 0.001f && std::abs (OD::voltsDeDbu (0.0) - 1.0954f) < 0.001f
                  && thd1 > thd12 + 5.0 && std::abs (g12 - g1) < 0.05,
                  "overdrive: os modos de circuito veem a guitarra em volts (a placa da calibração): placa mais sensível, guitarra mais fraca nos díodos");
    }

    // 6. O ruído: quanto cada voz piora a relação sinal/ruído (ponderação A). A guitarra sintética a
    // tocar e, à parte, ruído branco a -93 dBFS (o piso de um humbucker numa placa normal), cada um
    // pelo pedal (Tom 5, Nível 5); a relação à saída contra a da entrada. Cada voz tem o seu teto por
    // Drive (2,5, 5, 7,5 e 10): o que mede hoje e 1,5 dB de folga. Uma mudança que faça um modo
    // chiar mais falha aqui.
    {
        auto frase = sintetica::frase (sr);
        const Vec guitarra (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());
        const Vec ruido = ruidoBranco (sr, 2.0, -93.0);
        const size_t meio = ruido.size() / 2;
        const double snrEntrada = dbRms (pesoA (guitarra, sr)) - dbRms (pesoA (ruido, sr), meio);
        static constexpr float drives[4] = { 2.5f, 5.0f, 7.5f, 10.0f };
        static constexpr double teto[OD::numVoices][4] = { { 2.4, 5.8, 11.0, 17.2 },      // Suave
                                                           { -0.3, 3.1, 8.2, 14.4 },      // Médios
                                                           { 3.7, 6.1, 10.1, 26.6 },      // Transparente
                                                           { 9.2, 12.8, 18.6, 25.5 },     // Clássico
                                                           { 6.0, 10.3, 16.4, 22.9 },     // Corte duro
                                                           { 2.9, 7.6, 14.7, 22.6 },      // Apertado
                                                           // v0.91: as distorções têm muito mais ganho com pouco sinal
                                                           // (o Rato já tem 35 dB no Drive 2,5); o chiado trata-o o gate
                                                           // e o Corte de agudos.
                                                           { 24.7, 35.2, 42.2, 46.4 },    // Rato
                                                           { 21.4, 25.0, 31.0, 38.4 },    // Laranja
                                                           { 14.4, 21.1, 29.1, 37.4 },    // Setenta (germânio, o do modo)
                                                           { 0.5, 3.1, 8.2, 15.5 }, // Azul
                                                           { 0.8, 9.2, 17.5, 24.2 }, // Aberto
                                                           { 19.5, 26.4, 34.7, 43.1 }, // Discreto
                                                           { 7.3, 10.5, 16.2, 23.4 }, // Natural
                                                           { 0.7, 4.2, 10.4, 17.9 }, // Britânica
                                                           { 31.9, 38.0, 46.1, 54.8 } };   // Metal
        // (v0.91: os overdrives novos como os de antes; o Discreto e o Metal têm um andar fixo à frente)
        bool dentro = true, ruidoTabela = true;
        juce::String txt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            txt << BactoneProcessor::odVoiceNames[voz];
            for (int k = 0; k < 4; ++k)
            {
                const auto s = corre (guitarra, sr, bloco, voz, drives[k], 2, {}), n = corre (ruido, sr, bloco, voz, drives[k], 2, {});
                const double perda = snrEntrada - (dbRms (pesoA (s, sr)) - dbRms (pesoA (n, sr), meio));
                txt << " " << juce::String (perda, 1);
                dentro = dentro && perda < teto[voz][k];
                ruidoTabela = ruidoTabela && std::abs (OD::ruidoDb (voz, drives[k]) - juce::jmax (0.0, perda)) < 2.0;
            }
            txt << "  ";
        }
        std::printf ("      Overdrive, perda de sinal/ruído (dB, ponderação A; entrada %.1f dB) com o Drive a 2,5 / 5 / 7,5 / 10: %s\n", snrEntrada, txt.toRawUTF8());
        verifica (dentro, "ruído: nenhuma voz do overdrive levanta mais ruído do que o seu teto (por voz e Drive)");
        verifica (ruidoTabela, "ruído: o ruído que o painel mostra (Overdrive::ruidoDb) é o medido aqui (±2 dB)");
    }

    // 7. O Corte de agudos e o Brilho (no som do pedal): o corte a 4 kHz tira 10 dB ou mais aos
    // 8 kHz e não mexe nos 500 Hz; no fim do curso (12 kHz) está desligado, amostra a amostra. O
    // Brilho a 10 dá uns +6 dB aos 8 kHz e a 0 uns -6 dB. Mexer neles com o som a passar não estala.
    {
        OD::Extras corte, brilhoMais, brilhoMenos, fim;
        corte.corteAgudosHz = 4000.0f;
        brilhoMais.brilho = 10.0f;
        brilhoMenos.brilho = 0.0f;
        fim.corteAgudosHz = OD::corteAgudosDesligado;
        auto g = [&] (const OD::Extras& e, double f) { return ganhoPedalDb (sr, bloco, OD::suave, 0.0f, 10.0f, f, e); };
        const double c8 = g (corte, 8000.0) - g ({}, 8000.0), c500 = g (corte, 500.0) - g ({}, 500.0);
        const double b8 = g (brilhoMais, 8000.0) - g ({}, 8000.0), b500 = g (brilhoMais, 500.0) - g ({}, 500.0), m8 = g (brilhoMenos, 8000.0) - g ({}, 8000.0);
        const auto x = seno (sr, 220.0, 1.0, 0.2f);
        const auto semNada = corre (x, sr, bloco, OD::classico, 6.0f, 2, {}), noFim = corre (x, sr, bloco, OD::classico, 6.0f, 2, fim);
        float diferenca = 0.0f;
        for (size_t i = 0; i < semNada.size(); ++i)
            diferenca = juce::jmax (diferenca, std::abs (semNada[i] - noFim[i]));
        // a mexer: de 20 em 20 blocos, o corte entre desligado e 3 kHz e o Brilho entre 5 e 10
        auto salto = [&] (bool mexe)
        {
            OD od;
            od.prepare (sr, bloco);
            auto y = x;
            float maior = 0.0f, antes = 0.0f;
            int b = 0;
            for (size_t pos = 0; pos < y.size(); pos += (size_t) bloco, ++b)
            {
                OD::Extras e;
                if (mexe && (b / 20) % 2 == 1)
                {
                    e.corteAgudosHz = 3000.0f;
                    e.brilho = 10.0f;
                }
                const int k = (int) juce::jmin ((size_t) bloco, y.size() - pos);
                od.process (y.data() + pos, k, true, 6.0f, 5.0f, 5.0f, OD::classico, 5.0f, 2, e);
                for (int i = 0; i < k; ++i)
                {
                    if (pos + (size_t) i > (size_t) (sr * 0.2))
                        maior = juce::jmax (maior, std::abs (y[pos + (size_t) i] - antes));
                    antes = y[pos + (size_t) i];
                }
            }
            return maior;
        };
        const float parado = salto (false), aMexer = salto (true);
        std::printf ("      Corte de agudos a 4 kHz: %.1f dB aos 8 kHz, %.2f dB aos 500 Hz; Brilho a 10: %+.1f dB aos 8 kHz (%.2f aos 500 Hz), a 0: %+.1f dB; maior salto a mexer %.4f (parado %.4f)\n",
                     c8, c500, b8, b500, m8, aMexer, parado);
        verifica (c8 < -10.0 && std::abs (c500) < 0.3 && diferenca == 0.0f, "overdrive: o Corte de agudos tira os agudos do som do pedal, e no fim do curso está desligado (amostra a amostra)");
        verifica (b8 > 4.0 && b8 < 7.5 && m8 < -4.0 && m8 > -7.5 && std::abs (b500) < 0.6, "overdrive: o Brilho sobe ou baixa os agudos acima dos 3,5 kHz (±6 dB)");
        verifica (aMexer < parado * 1.5f + 0.01f, "overdrive: mexer no Corte de agudos e no Brilho com o som a passar não estala");
    }

    // 8. Os modos de circuito aguentam tudo: ruído muito forte (8 V), os botões todos a mexer de
    // bloco em bloco, os quatro díodos, as duas alimentações e todas as qualidades.
    {
        juce::Random r (88);
        bool valido = true;
        float pico = 0.0f;
        for (int voz : { (int) OD::classico, (int) OD::apertado, (int) OD::transparente })
            for (int q = 0; q < OD::numQualidades; ++q)
            {
                OD od;
                od.prepare (sr, bloco);
                Vec x ((size_t) (sr * 0.5));
                for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                {
                    const int k = (int) juce::jmin ((size_t) bloco, x.size() - pos);
                    for (int i = 0; i < k; ++i)
                        x[pos + (size_t) i] = (r.nextFloat() * 2.0f - 1.0f) * 2.0f;
                    OD::Extras e;
                    e.diodo = r.nextInt (OD::numDiodos);
                    e.alimentacao = r.nextInt (2);
                    e.apertoHz = 100.0f + r.nextFloat() * 1400.0f;
                    e.medios = r.nextFloat() * 10.0f;
                    e.corteAgudosHz = 3000.0f + r.nextFloat() * 9000.0f;
                    e.brilho = r.nextFloat() * 10.0f;
                    od.process (x.data() + pos, k, true, r.nextFloat() * 10.0f, r.nextFloat() * 10.0f, 5.0f, voz, r.nextFloat() * 10.0f, q, e);
                    for (int i = 0; i < k; ++i)
                    {
                        valido = valido && std::isfinite (x[pos + (size_t) i]);
                        pico = juce::jmax (pico, std::abs (x[pos + (size_t) i]));
                    }
                }
            }
        std::printf ("      Modos de circuito com ruído de 8 V e tudo a mexer: pico %.2f\n", pico);
        verifica (valido && pico < 60.0f, "overdrive: os modos de circuito aguentam ruído muito forte com os botões todos a mexer, sem NaN nem rebentar");
    }
}

static void testaOverdrive (double sr, int bloco)
{
    using namespace testeOverdrive;
    std::printf ("\n--- v0.40: Overdrive (volume da guitarra, Alimentação, Qualidade de origem) ---\n");

    // 1. Baixar o volume da guitarra limpa o som: um seno de 220 Hz com os picos da guitarra
    // sintética (o volume todo) e 12 e 20 dB abaixo (o volume da guitarra a meio), Drive 5.
    {
        bool limpa20 = true, limpa12 = true, desce = true, limpaCircuito = true;
        juce::String txt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            const auto e = extrasCom (OD::silicio, 0);
            const double cheio = thdDb (sr, bloco, voz, 5.0f, 0.5f, e);
            const double m12 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-12.0f), e);
            const double m20 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-20.0f), e);
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (cheio, 1) << " / " << juce::String (m12, 1) << " / " << juce::String (m20, 1);
            if (OD::modoCircuito (voz))
            {
                // v0.88: os modos de circuito veem a guitarra em volts (uma placa de 12 dBu: o volume
                // todo deste seno são 2,2 V). Com a guitarra tão forte manda o som limpo que estes
                // circuitos deixam passar (poucos harmónicos); com ela a meio os díodos pesam mais
                // (o máximo dos harmónicos); e só com ela muito baixa (-46 dB: 11 mV) o som limpa.
                const double m46 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-46.0f), e);
                txt << " / " << juce::String (m46, 1) << " (-46 dB)  ";
                // (v0.91: as distorções não têm o som limpo ao lado: o máximo pode ser logo no volume todo.)
                limpaCircuito = limpaCircuito && m46 < juce::jmax (cheio, m12, m20) - 8.0 && (OD::modoNovo (voz) || juce::jmax (m12, m20) > cheio);
                continue;
            }
            txt << "  ";
            limpa20 = limpa20 && m20 < cheio - 8.0;
            desce = desce && m12 < cheio - 0.5 && m20 < m12;
            // Nos modos de díodos o corte fica no patamar até perto do joelho dos díodos (no
            // Clássico, além disso, o limpo somado pesa menos a -12 dB): aí os harmónicos só
            // começam a descer. As vozes de curva têm de descer pelo menos 3 dB.
            if (! OD::modoDiodos (voz))
                limpa12 = limpa12 && m12 < cheio - 3.0;
        }
        std::printf ("      Overdrive, THD de um Lá com o Drive a 5, volume todo / -12 dB / -20 dB (dB): %s\n", txt.toRawUTF8());
        verifica (limpa20, "overdrive: com o volume da guitarra a meio (-20 dB) as vozes de curva e o Corte duro limpam (THD 8 dB ou mais abaixo do volume todo)");
        verifica (limpa12 && desce, "overdrive: a -12 dB os harmónicos já descem (3 dB ou mais nas vozes de curva) e continuam a descer até aos -20 dB");
        verifica (limpaCircuito, "overdrive: os modos de circuito (em volts) têm o máximo dos harmónicos com a guitarra a meio e limpam com ela muito baixa (-46 dB: 8 dB ou mais abaixo do máximo)");
    }

    // 2. A Alimentação: a 18 V as vozes de curva comprimem menos (menos THD com o volume todo e a
    // meio); nos modos de díodos não muda nada (os díodos cortam muito abaixo das linhas).
    {
        bool menos = true, diodosIguais = true;
        juce::String txt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            const double a9 = thdDb (sr, bloco, voz, 5.0f, 0.5f, extrasCom (OD::silicio, 0));
            const double a18 = thdDb (sr, bloco, voz, 5.0f, 0.5f, extrasCom (OD::silicio, 1));
            const double b9 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-12.0f), extrasCom (OD::silicio, 0));
            const double b18 = thdDb (sr, bloco, voz, 5.0f, 0.5f * juce::Decibels::decibelsToGain (-12.0f), extrasCom (OD::silicio, 1));
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (a9, 1) << " -> " << juce::String (a18, 1)
                << " (-12 dB: " << juce::String (b9, 1) << " -> " << juce::String (b18, 1) << ")  ";
            // (v0.88: nos modos de circuito as linhas do amp. op. sobem, mas com este sinal quem corta
            // são os díodos, como no Corte duro.)
            // (v0.91: nas distorções o amp. op. bate nas linhas antes dos díodos, como nos circuitos: a 18 V
            // muda o som; não entram nesta conta.)
            if (OD::modoNovo (voz))
                continue;
            if (OD::modoDiodos (voz) || OD::modoCircuito (voz))
                diodosIguais = diodosIguais && std::abs (b18 - b9) < 0.05 && std::abs (a18 - a9) < 0.05;
            else
                menos = menos && a18 < a9 - 3.0 && b18 < b9 - 5.0;
        }
        std::printf ("      Overdrive, THD 9 V -> 18 V (Drive 5): %s\n", txt.toRawUTF8());
        verifica (menos, "overdrive: a 18 V as vozes de curva comprimem menos (3 dB menos de THD no volume todo, 5 dB a -12 dB)");
        verifica (diodosIguais, "overdrive: nos modos de díodos e de circuito a Alimentação não muda o som com a guitarra normal (os díodos cortam muito abaixo das linhas)");

        // O volume a 18 V fica perto do som sem pedal com qualquer Drive (±1,5 dB), como a 9 V.
        const double semPedal = volumeProc (sr, bloco, {});
        double pior = 0.0;
        juce::String vtxt;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            vtxt << BactoneProcessor::odVoiceNames[voz] << ":";
            for (const float drive : { 0.0f, 3.0f, 6.0f, 10.0f })
            {
                const double v = volumeProc (sr, bloco, { { "od_on", 1.0f }, { "od_voice", (float) voz }, { "od_drive", drive }, { "od_supply", 1.0f } }) - semPedal;
                vtxt << " " << juce::String (v, 1);
                pior = juce::jmax (pior, std::abs (v));
            }
            vtxt << "  ";
        }
        std::printf ("      Overdrive a 18 V, volume contra o som sem pedal (Drive 0, 3, 6, 10): %s\n", vtxt.toRawUTF8());
        verifica (pior < 1.5, "volumes: o overdrive a 18 V fica perto do volume sem pedal com qualquer Drive (±1,5 dB)");

        // Trocar a Alimentação com o som a passar não estala (sai e volta a entrar, como a voz).
        auto maiorSalto = [&] (bool troca)
        {
            OD o;
            o.prepare (sr, bloco);
            auto x = seno (sr, 220.0, 1.0, 0.1f);
            int b = 0;
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco, ++b)
                o.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), true, 5.0f, 5.0f, 5.0f, OD::suave, 5.0f, 2,
                           extrasCom (OD::silicio, troca ? (b / 8) % 2 : 0));
            float salto = 0.0f;
            for (size_t i = (size_t) (0.1 * sr) + 1; i < x.size(); ++i)
                salto = juce::jmax (salto, std::abs (x[i] - x[i - 1]));
            return salto;
        };
        const float sem = maiorSalto (false), com = maiorSalto (true);
        std::printf ("      Overdrive, maior salto a trocar de 9 V para 18 V e voltar %.4f (sem trocar %.4f)\n", com, sem);
        verifica (com < 3.0f * sem, "overdrive: trocar a Alimentação com o som a passar não estala");
    }

    // 3. A Qualidade de origem (Normal, 4x) contra a Leve (o 1x de antes): o aliasing de cada voz
    // com o Drive a 10 (senos de 3001 e 4567 Hz) e o CPU do pedal (a guitarra sintética, Drive 7).
    {
        auto frase = sintetica::frase (sr);
        std::vector<float> fr (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());
        bool baixa = true;
        double piorNormal = -300.0, piorCpu = 0.0, piorCpuDist = 0.0;
        juce::String txt, cpu;
        for (int voz = 0; voz < OD::numVoices; ++voz)
        {
            double db[2];
            for (int k = 0; k < 2; ++k)
            {
                const int valor = k == 0 ? OD::parametroLeve : 0;
                double pior = -300.0;
                for (double hz : { 3001.0, 4567.0 })
                    pior = juce::jmax (pior, aliasingDb ([=] (BactoneProcessor& p) { liga (p, "master", -20.0f); liga (p, "od_on", 1.0f); liga (p, "od_voice", (float) voz);
                                                                                    liga (p, "od_drive", 10.0f); liga (p, "od_quality", (float) valor); }, sr, hz, 0.3f, 40));
                db[k] = pior;
            }
            txt << BactoneProcessor::odVoiceNames[voz] << " " << juce::String (db[0], 1) << " -> " << juce::String (db[1], 1) << "  ";
            baixa = baixa && db[1] < db[0] - 10.0 && db[0] < -24.0;   // (v1.30: a Leve passou de 1x a 2x; aqui é o pior caso, Drive a 10 e notas de 3 e 4,5 kHz)
            piorNormal = juce::jmax (piorNormal, db[1]);

            cpu << BactoneProcessor::odVoiceNames[voz];
            for (int valor : { OD::parametroLeve, 0, 1, 2 })
            {
                OD od;
                od.prepare (sr, bloco);
                const int q = OD::qualidadeDoParametro (valor);
                auto x = fr;
                for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco)   // aquece
                    od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, 5.0f, q, {});
                // Três medidas, fica a menor: numa máquina partilhada (a do GitHub) uma interrupção
                // pode dobrar uma medida sozinha, e o que o pedal gasta é o mínimo.
                double us = 1.0e30;
                for (int rep = 0; rep < 3; ++rep)
                {
                    x = fr;
                    const auto inicio = juce::Time::getHighResolutionTicks();
                    int blocos = 0;
                    for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco, ++blocos)
                        od.process (x.data() + i, bloco, true, 7.0f, 6.0f, 5.0f, voz, 5.0f, q, {});
                    us = juce::jmin (us, juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6);
                }
                cpu << " " << juce::String (us, 1);
                if (valor == 0)
                    (OD::modoNovo (voz) ? piorCpuDist : piorCpu) = juce::jmax (OD::modoNovo (voz) ? piorCpuDist : piorCpu, us);
            }
            cpu << "  ";
        }
        std::printf ("      Overdrive, aliasing com o Drive a 10, Leve -> Normal (dB): %s\n", txt.toRawUTF8());
        std::printf ("      Overdrive, CPU por bloco de 256 (us), Leve / Normal / Alta / Máxima: %s\n", cpu.toRawUTF8());
        verifica (baixa && piorNormal < -50.0, "qualidade: a Normal (4x) tem menos aliasing do que a Leve em todas as vozes e fica abaixo de -50 dB, e a Leve (v1.30: 2x) abaixo de -24 no pior caso");
        verificaTempo (piorCpu < 300.0, "qualidade: a Normal (4x) gasta pouco (menos de 300 us por bloco de 256 em todas as vozes)");
        // v0.91: os modos novos calculam-se a 8x na Normal (ver stageCircuito). O limite é relativo aos
        // modos antigos (o mais caro deles), porque as máquinas do GitHub são mais lentas do que um PC:
        // no Linux o Discreto dá 2,8x o Transparente, no Windows do GitHub 3,1x (469 us). Teto absoluto:
        // 15 % do tempo real de um bloco de 256 a 48 kHz (800 us).
        verificaTempo (piorCpuDist < 3.5 * piorCpu && piorCpuDist < 800.0,
                       "qualidade: os modos novos (do Rato em diante) na Normal (8x) gastam menos de 3,5x os antigos e menos de 800 us por bloco de 256");
    }

    // 4. (v0.91) As opções dos modos novos: B3 (graves antes do corte), B4 (o tom à parte), B6 (o
    // ganho), B7 (a pilha fraca) e B8 (só os graves limpos). Cada uma muda o som, sem rebentar nem
    // saltar de volume (±4 dB do som sem a opção); os graves limpos deixam os graves iguais aos do som
    // de entrada e não mexem nos agudos.
    {
        auto frase = sintetica::frase (sr);
        const Vec g (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());
        auto rms = [] (const Vec& v) { double a = 0.0; for (size_t i = v.size() / 4; i < v.size(); ++i) a += (double) v[i] * v[i]; return std::sqrt (a / (double) (v.size() - v.size() / 4)); };
        auto db = [&] (const Vec& v) { return 20.0 * std::log10 (rms (v) + 1.0e-12); };
        auto difere = [&] (const Vec& a, const Vec& b) { double d = 0.0; for (size_t i = 0; i < a.size(); ++i) d = juce::jmax (d, (double) std::abs (a[i] - b[i])); return d; };
        bool valido = true, muda = true, volume = true;
        juce::String txt;
        for (int voz : { (int) OD::azul, (int) OD::rato, (int) OD::metal })
        {
            const auto base = corre (g, sr, bloco, voz, 6.0f, 2, {});
            const double vb = db (base);
            struct Op { const char* nome; OD::Extras e; bool neutro = false; };   // neutro: com o Tom a 5 não mexe
            std::vector<Op> ops;
            { OD::Extras e; e.graves = OD::gravesCheio; ops.push_back ({ "cheio", e }); }
            { OD::Extras e; e.graves = OD::gravesApertado; ops.push_back ({ "apertado", e }); }
            for (int t = 1; t < OD::numTipoTom; ++t) { OD::Extras e; e.tipoTom = t; ops.push_back ({ "tom", e, t == OD::tomInclinacao || t == OD::tomGraveAgudo }); }
            { OD::Extras e; e.tipoTom = OD::tomGraveAgudo; e.tomGraves = 9.0f; ops.push_back ({ "grave+", e }); }
            { OD::Extras e; e.ganho = OD::ganhoBaixo; ops.push_back ({ "ganho-", e }); }
            { OD::Extras e; e.ganho = OD::ganhoAlto; ops.push_back ({ "ganho+", e }); }
            { OD::Extras e; e.alimentacao = OD::alimPilhaFraca; ops.push_back ({ "pilha", e }); }
            { OD::Extras e; e.limpoHz = 200.0f; ops.push_back ({ "limpo", e }); }
            txt << BactoneProcessor::odVoiceNames[voz] << ":";
            for (const auto& op : ops)
            {
                const auto y = corre (g, sr, bloco, voz, 6.0f, 2, op.e);
                for (float v : y)
                    valido = valido && std::isfinite (v) && std::abs (v) < 20.0f;
                muda = muda && (op.neutro || difere (y, base) > 1.0e-3);
                const double dv = db (y) - vb;
                volume = volume && std::abs (dv) < 4.0;
                txt << " " << op.nome << " " << juce::String (dv, 1);
            }
            txt << "  ";
        }
        std::printf ("      Overdrive, opções novas (volume contra o modo sem a opção, dB): %s\n", txt.toRawUTF8());
        verifica (valido && muda && volume, "overdrive: as opções novas (graves, tom à parte, ganho, pilha fraca, graves limpos) mudam o som sem rebentar nem saltar de volume");

        // Os graves limpos: um seno de 60 Hz sai quase como entrou (o corte não lhe toca); um de 3 kHz
        // sai como sem a opção (com um pouco do limpo: o cruzamento é de 1.ª ordem).
        OD::Extras e; e.limpoHz = 300.0f;
        const auto s60 = seno (sr, 60.0, 1.0, 0.3f), s3k = seno (sr, 3000.0, 1.0, 0.1f);
        const auto y60 = corre (s60, sr, bloco, OD::metal, 8.0f, 2, e), y3k = corre (s3k, sr, bloco, OD::metal, 8.0f, 2, e);
        const auto b3k = corre (s3k, sr, bloco, OD::metal, 8.0f, 2, {});
        const double d60 = db (y60) - db (s60), d3k = db (y3k) - db (b3k);
        std::printf ("      Overdrive, graves limpos a 300 Hz (Metal, Drive 8): 60 Hz %.1f dB do limpo, 3 kHz %.1f dB do cortado\n", d60, d3k);
        verifica (std::abs (d60) < 1.5 && std::abs (d3k) < 2.0, "overdrive: os graves limpos deixam os graves como entram e os agudos como saem do corte");
    }

    // 5. (v0.91, a fase 4) As receitas (F1), a luz de corte e o ruído (F2), os dois andares (F3), o Solo
    // (F4) e igualar o volume (F6).
    {
        // F1: cada receita liga o pedal, põe os seus valores e dá som válido.
        bool receitas = BactoneProcessor::receitasOd().size() >= 12;
        juce::String rtxt;
        const double semPedal = volumeProc (sr, bloco, {});
        for (int i = 0; i < (int) BactoneProcessor::receitasOd().size(); ++i)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            p.aplicaReceitaOd (i);
            const auto& r = BactoneProcessor::receitasOd()[(size_t) i];
            for (const auto& [id, v] : r.valores)
                receitas = receitas && std::abs (p.params.getRawParameterValue (id)->load() - v) < 0.05f;
            receitas = receitas && p.params.getRawParameterValue ("od_on")->load() > 0.5f && lingua::em (lingua::Lingua::en, r.nome) == r.nomeEn;
            const auto y = processaFrase (p, sr, bloco);
            bool ok = true;
            for (int k = 0; k < y.getNumSamples(); ++k)
                ok = ok && std::isfinite (y.getSample (0, k)) && std::abs (y.getSample (0, k)) < 20.0f;
            // (o Nível e o Solo de cada receita: 2,4 dB por ponto do Nível acima de 5)
            double esperado = 0.0;
            for (const auto& [id, val] : r.valores)
                esperado += juce::String (id) == "od_level" ? (val - 5.0f) * 2.4f : juce::String (id) == "od_solo_db" ? val : 0.0f;
            const double v = sintetica::volumeK (y, 0, sr) - semPedal - esperado;
            receitas = receitas && ok && std::abs (v) < 4.0;
            rtxt << juce::String (v, 1) << " ";
        }
        std::printf ("      Overdrive, receitas: volume contra o esperado pelo Nível (dB): %s\n", rtxt.toRawUTF8());
        verifica (receitas, "overdrive: as receitas ligam o pedal, põem os seus valores (com o nome em inglês) e dão som válido com o volume que o Nível delas diz (±4 dB)");

        // F4: o Solo sobe o volume o que diz (6 dB), só com o pedal ligado.
        // (v1.16: com o Output 12 dB abaixo, para o Solo não bater no teto do limitador de saída, que agora baixa o volume em vez de cortar)
        const double base = volumeProc (sr, bloco, { { "od_on", 1.0f }, { "od_voice", (float) OD::classico }, { "saida", -12.0f } });
        const double solo = volumeProc (sr, bloco, { { "od_on", 1.0f }, { "od_voice", (float) OD::classico }, { "od_solo", 1.0f }, { "od_solo_db", 6.0f }, { "saida", -12.0f } });
        const double soloDesl = volumeProc (sr, bloco, { { "od_on", 0.0f }, { "od_solo", 1.0f }, { "od_solo_db", 6.0f } });
        std::printf ("      Overdrive, Solo a 6 dB: %+.2f dB (pedal desligado: %+.2f dB)\n", solo - base, soloDesl - semPedal);
        verifica (std::abs (solo - base - 6.0) < 0.3 && std::abs (soloDesl - semPedal) < 0.05, "overdrive: o Solo sobe o volume o que diz, e só com o pedal ligado");

        // F3: os dois andares: som válido em série e em paralelo, e o atraso que o anfitrião sabe acompanha.
        bool andares = true;
        juce::String atxt;
        for (int pilha = 0; pilha < 4; ++pilha)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            for (auto [id, v] : std::vector<std::pair<const char*, float>> { { "od_on", 1.0f }, { "od_voice", (float) OD::azul }, { "od_stack", (float) pilha },
                                                                              { "od_voice2", (float) OD::metal }, { "od_drive2", 8.0f }, { "od_quality", 1.0f } })
                liga (p, id, v);
            p.prepareToPlay (sr, bloco);
            const auto y = processaFrase (p, sr, bloco);
            for (int k = 0; k < y.getNumSamples(); ++k)
                andares = andares && std::isfinite (y.getSample (0, k)) && std::abs (y.getSample (0, k)) < 20.0f;
            const double v = sintetica::volumeK (y, 0, sr) - semPedal;
            atxt << pilha << ": " << juce::String (v, 1) << " dB, atraso " << p.getLatencySamples() << "  ";
            andares = andares && std::abs (v) < 6.0;
            if (pilha == 1)
                andares = andares && p.getLatencySamples() > 0;
            static int atrasoUm = 0;
            if (pilha == 0) atrasoUm = p.getLatencySamples();
            if (pilha == 1 || pilha == 2) andares = andares && p.getLatencySamples() > atrasoUm;
            if (pilha == 3) andares = andares && p.getLatencySamples() == atrasoUm;
        }
        std::printf ("      Overdrive, dois andares (Azul e Metal, Alta): %s\n", atxt.toRawUTF8());
        verifica (andares, "overdrive: os dois andares dão som válido perto do volume sem pedal, e o atraso soma em série e não em paralelo");

        // F6: com o Nível muito alto, igualar acerta-o para o volume ficar perto do som sem pedal.
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "od_on", 1.0f);
            liga (p, "od_voice", (float) OD::rato);
            liga (p, "od_level", 9.0f);
            p.prepareToPlay (sr, bloco);
            const double antes = sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr) - semPedal;
            p.igualarOd.pede();
            processaFrase (p, sr, bloco);
            const int estado = p.igualarOd.estado.load();
            p.applyPendingNow();
            const double depois = sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr) - semPedal;
            std::printf ("      Overdrive, igualar o volume: %+.1f dB -> %+.1f dB (Nível %.2f, estado %d -> %d)\n", antes, depois,
                         p.params.getRawParameterValue ("od_level")->load(), estado, p.igualarOd.estado.load());
            verifica (antes > 5.0 && std::abs (depois) < 1.5 && estado == 2 && p.igualarOd.estado.load() == 4,
                      "overdrive: igualar o volume mede com o som a passar e acerta o Nível para o volume do som sem pedal (±1,5 dB)");
        }

        // F2: a luz de corte acende a cortar a fundo e fica quase apagada com pouco ganho; o ruído do
        // ajuste sobe com o Drive.
        auto luz = [&] (int voz, float drive, float ganhoEntrada)
        {
            OD od;
            od.prepare (sr, bloco);
            auto frase = sintetica::frase (sr);
            frase.applyGain (ganhoEntrada);
            Vec x (frase.getReadPointer (0), frase.getReadPointer (0) + frase.getNumSamples());
            float maior = 0.0f;
            for (size_t pos = 0; pos + (size_t) bloco <= x.size(); pos += (size_t) bloco)
            {
                od.process (x.data() + pos, bloco, true, drive, 5.0f, 5.0f, voz, 5.0f, 2, {});
                maior = juce::jmax (maior, od.getLuzCorte());
            }
            return maior;
        };
        const float luzAlta = luz (OD::rato, 10.0f, 1.0f), luzBaixa = luz (OD::transparente, 0.0f, 0.05f);
        const bool ruidoSobe = OD::ruidoDb (OD::rato, 10.0f) > OD::ruidoDb (OD::rato, 2.5f) && OD::ruidoDb (OD::suave, 0.0f) < 1.0e-6f;
        std::printf ("      Overdrive, luz de corte: Rato a fundo %.2f, Transparente sem Drive e guitarra baixa %.2f; ruído do Rato 2,5 / 10: %.1f / %.1f dB\n",
                     luzAlta, luzBaixa, OD::ruidoDb (OD::rato, 2.5f), OD::ruidoDb (OD::rato, 10.0f));
        verifica (luzAlta > 0.6f && luzBaixa < 0.3f && ruidoSobe, "overdrive: a luz de corte acende a cortar e fica apagada com o som limpo; o ruído do ajuste sobe com o Drive");
    }

    testaOverdriveCircuitos (sr, bloco);
}
