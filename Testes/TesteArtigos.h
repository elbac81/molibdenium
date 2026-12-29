#pragma once

// (v1.23) Os testes do que veio dos artigos: o Phaser Clássico (Eichas e outros, DAFx-14) e o sem fim (Esqueda e outros, DAFx-15), a Supersaw
// (Szabo, 2010) e o filtro de 24 dB do Sintetizador; e o Ataque e a Desafinação do Octaver, o Meu padrão do Slicer e o Looper.
// Inclui-se no Teste.cpp depois do TesteModulacao.h; BactoneTeste --artigos corre só estes.

#include "../Source/Looper.h"
#include "../Source/Pedais.h"
#include "../Source/Sintetizador.h"

static void testaArtigos (double sr, int bloco)
{
    using namespace testeLuxo;
    auto tom = [&] (double hz, float amp, double s) { return testeBoost::seno (sr, hz, s, amp); };
    auto ruidoBranco = [&] (double s, int semente)
    {
        juce::Random al (semente);
        Vec x ((size_t) (s * sr));
        for (auto& v : x) v = 0.2f * (al.nextFloat() * 2.0f - 1.0f);
        return x;
    };
    // O espetro (potência) de uma janela, em 4096 bandas.
    constexpr int ordem = 13, nFft = 1 << ordem;
    auto espetro = [&] (const Vec& x, int de)
    {
        juce::dsp::FFT fft (ordem);
        std::vector<float> d ((size_t) (2 * nFft), 0.0f);
        for (int i = 0; i < nFft; ++i)
            d[(size_t) i] = x[(size_t) (de + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / nFft));
        fft.performFrequencyOnlyForwardTransform (d.data());
        std::vector<double> e ((size_t) (nFft / 2));
        for (size_t i = 0; i < e.size(); ++i) e[i] = (double) d[i] * d[i];
        return e;
    };
    // A saída contra a entrada à volta de um instante, em dB, por bandas de 1/12 de oitava a partir dos 100 Hz.
    constexpr int numBandas = 80;
    auto hzDa = [] (int b) { return 100.0 * std::exp2 (b / 12.0); };
    auto resposta = [&] (const Vec& x, const Vec& y, double t, int janelas)
    {
        std::vector<double> ex ((size_t) numBandas, 1.0e-30), ey = ex;
        for (int j = 0; j < janelas; ++j)
        {
            const int de = juce::jlimit (0, (int) x.size() - nFft, (int) (t * sr) - nFft / 2 + (j - janelas / 2) * nFft / 4);
            const auto a = espetro (x, de), b = espetro (y, de);
            for (int k = 0; k < numBandas; ++k)
                for (int i = (int) (hzDa (k) / 1.03 * nFft / sr); i <= (int) (hzDa (k) * 1.03 * nFft / sr); ++i)
                {
                    ex[(size_t) k] += a[(size_t) i];
                    ey[(size_t) k] += b[(size_t) i];
                }
        }
        for (size_t k = 0; k < ex.size(); ++k) ex[k] = 10.0 * std::log10 (ey[k] / ex[k]);
        return ex;
    };
    auto rms = [&] (const Vec& v, double de, double ate) { double s = 0.0; const int a = (int) (de * sr), b = (int) (ate * sr); for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / (b - a)); };
    auto dB = [] (double v) { return 20.0 * std::log10 (v + 1.0e-12); };
    auto salto = [&] (const Vec& v, int de, int ate) { double m = 0.0; for (int i = juce::jmax (2, de); i < ate; ++i) m = juce::jmax (m, (double) std::abs (v[(size_t) i] - 2.0f * v[(size_t) i - 1] + v[(size_t) i - 2])); return m; };

    // 1. Phaser.
    {
        using P = fx::Phaser;
        auto corre = [&] (Vec x, int modo, float hz, float prof, float fb, int andares, float cor = 0.0f)
        {
            P p;
            p.prepare (sr);
            for (int pos = 0; pos < (int) x.size(); pos += bloco)
                p.process (x.data() + pos, nullptr, juce::jmin (bloco, (int) x.size() - pos), true, hz, prof, fb, andares, 600.0f, 0.0f, cor, modo);
            return x;
        };
        const auto x = ruidoBranco (12.0, 3);
        const auto y = corre (x, P::classico, 0.1f, 1.0f, 0.0f, 4);
        auto valeDeCima = [&] (double t, double de, double ate)
        {
            const auto r = resposta (x, y, t, 5);
            int m = -1;
            for (int k = 0; k < numBandas; ++k)
                if (hzDa (k) > de && hzDa (k) < ate && (m < 0 || r[(size_t) k] < r[(size_t) m])) m = k;
            return hzDa (m);
        };
        // (o artigo: o vale de cima anda entre ~0,5 e ~2,9 kHz; a subida dura 45 % da volta. Aos 10 s a volta de 10 s recomeça.)
        const double alto = valeDeCima (4.5, 1500.0, 6000.0), baixo = valeDeCima (10.0, 300.0, 1500.0), meio = valeDeCima (2.25, 800.0, 6000.0);
        std::printf ("      Phaser Clássico, o vale de cima: %.0f Hz no fundo da volta, %.0f a meio da subida, %.0f Hz no cimo\n", baixo, meio, alto);
        verifica (alto > 2600.0 && alto < 3150.0 && baixo > 430.0 && baixo < 620.0 && meio > 1550.0 && P::voltaClassica (0.45f) > 0.999f && P::voltaClassica (0.7f) > 0.3f,
                  "phaser (v1.23): o Clássico varre como o pedal medido (o vale de cima de ~0,5 a ~2,9 kHz, em hertz e não em oitavas)");

        // Sem fim: ao fim de um décimo de volta os vales subiram (ou desceram) um décimo do espaço entre eles; ao fim de uma volta está tudo igual.
        bool anda = true, igual = true;
        double passoMedido[2] {};
        for (int modo : { (int) P::sobeSemFim, (int) P::desceSemFim })
        {
            const auto z = corre (x, modo, 0.2f, 1.0f, 0.3f, 4);
            const auto a = resposta (x, z, 3.0, 5), b = resposta (x, z, 4.0, 5), volta = resposta (x, z, 8.0, 5);   // (a volta dura 5 s; 1 s é um quinto)
            const double espaco = 7.5 * 12.0 / 4.0;   // em bandas de 1/12
            double melhor = -1.0e9;
            int desloca = 0;
            for (int d = -10; d <= 10; ++d)
            {
                double c = 0.0;
                for (int k = 15; k < 65; ++k) c += a[(size_t) k] * b[(size_t) (k + d)];
                if (c > melhor) { melhor = c; desloca = d; }
            }
            const double esperado = (modo == P::sobeSemFim ? 1.0 : -1.0) * espaco / 5.0;
            passoMedido[modo == P::sobeSemFim ? 0 : 1] = desloca;
            anda = anda && std::abs (desloca - esperado) < 1.6;
            for (int k = 5; k < 75; ++k) igual = igual && std::abs (a[(size_t) k] - volta[(size_t) k]) < 3.0;
        }
        // O recomeço de cada volta não se ouve: um tom grave, sem agudos novos em cinco voltas depressa.
        const auto g = corre (tom (110.0, 0.3f, 5.0), P::sobeSemFim, 1.0f, 1.0f, 0.5f, 6);
        const double puro = salto (tom (110.0, 0.3f, 1.0), 0, (int) sr), maior = salto (g, (int) (0.5 * sr), (int) (4.9 * sr));
        std::printf ("      Phaser sem fim: num quinto de volta os vales andam %+.0f e %+.0f doze-avos de oitava; maior canto num tom grave %.2f vezes o do tom\n", passoMedido[0], passoMedido[1], maior / puro);
        verifica (anda && igual && maior < 6.0 * puro, "phaser (v1.23): no sem fim os vales andam sempre para o mesmo lado, e cada volta liga à seguinte sem se ouvir");

        const auto v = corre (tom (440.0, 0.3f, 4.0), P::vibrato, 1.0f, 0.7f, 0.0f, 4);
        double mn = 1.0e9, mx = 0.0;
        for (double t = 1.0; t < 3.5; t += 0.05) { const double e = rms (v, t, t + 0.05); mn = juce::jmin (mn, e); mx = juce::jmax (mx, e); }
        std::printf ("      Phaser, volume: Vibrato oscila %.1f dB (contra a entrada %+.1f dB)", dB (mx / mn), dB (mx / 0.2121));
        bool volumes = true;
        const auto frase = ruidoBranco (6.0, 9);
        for (int modo = 0; modo < 5; ++modo)
        {
            const double d = dB (rms (corre (frase, modo, 0.5f, 0.7f, 0.3f, 4, 0.5f), 1.0, 6.0) / rms (frase, 1.0, 6.0));
            std::printf ("%s%+.1f", modo == 0 ? "; ruído, por modo: " : " ", d);
            volumes = volumes && std::abs (d) < 3.0;
        }
        std::printf (" dB\n");
        verifica (dB (mx / mn) < 1.0 && volumes, "phaser (v1.23): o Vibrato não mexe no volume, e os modos ficam perto do som direto");
    }

    // 2. Slicer: o Meu padrão, com os volumes de cada passo.
    {
        fx::Slicer s;
        s.prepare (sr);
        fx::Slicer::Niveis n {};
        for (size_t i = 0; i < n.size(); ++i) n[i] = i % 4 == 0 ? 1.0f : i % 4 == 1 ? 0.5f : i % 4 == 2 ? 0.2f : 0.0f;
        s.setMeu (n);
        Vec x ((size_t) (sr * 2.0), 0.3f);
        for (int pos = 0; pos < (int) x.size(); pos += bloco)
            s.process (x.data() + pos, nullptr, juce::jmin (bloco, (int) x.size() - pos), true, 8.0, fx::Slicer::meu, 1.0f, 3.0f);
        auto passo = [&] (int k) { return (double) x[(size_t) ((k + 0.7) * sr / 8.0)]; };
        std::printf ("      Slicer, Meu padrão: cheio 1, meio %.3f, baixo %.3f, mudo %.3f\n", passo (5) / passo (4), passo (6) / passo (4), passo (7) / passo (4));
        verifica (std::abs (passo (5) / passo (4) - 0.5) < 0.01 && std::abs (passo (6) / passo (4) - 0.2) < 0.01 && std::abs (passo (7)) < 1.0e-4,
                  "slicer (v1.23): no Meu padrão cada passo soa com o seu volume");
    }

    // 3. Sintetizador.
    {
        using G = synth::GuitarSynth;
        auto corre = [&] (G::Wave onda, float detune, bool polos, float filtro, float reso, double hz = 220.0, float env = 0.0f)
        {
            G s;
            s.prepare (sr);
            G::Settings a;
            a.wave = onda; a.detune = detune; a.quatroPolos = polos; a.filter = filtro; a.resonance = reso; a.envelope = env;
            const auto x = tom (hz, 0.3f, 3.0);
            Vec y (x.size());
            for (int pos = 0; pos < (int) x.size(); pos += bloco)
                s.process (x.data() + pos, y.data() + pos, juce::jmin (bloco, (int) x.size() - pos), a);
            return y;
        };
        auto harmonico = [&] (const Vec& y, double hz) { const auto e = espetro (y, (int) sr); double m = 0.0; const int c = juce::roundToInt (hz * nFft / sr); for (int i = c - 4; i <= c + 4; ++i) m += e[(size_t) i]; return 10.0 * std::log10 (m + 1.0e-30); };
        // O filtro: uma serra com o corte a 500 Hz; do 5.º harmónico (1100) para o 20.º (4400) são duas oitavas.
        const float corte = 10.0f * std::log (500.0f / 80.0f) / std::log (100.0f);
        const auto dois = corre (G::Wave::saw, 0.0f, false, corte, 3.0f), quatro = corre (G::Wave::saw, 0.0f, true, corte, 3.0f);
        const double cai2 = harmonico (dois, 1100.0) - harmonico (dois, 4400.0) - 12.04, cai4 = harmonico (quatro, 1100.0) - harmonico (quatro, 4400.0) - 12.04;
        double pico = 0.0;
        for (double hz : { 82.4, 330.0, 1000.0 })
            for (float f : { 0.0f, 5.0f, 10.0f })
                for (float v : corre (G::Wave::square, 0.5f, true, f, 10.0f, hz, 10.0f))
                    pico = juce::jmax (pico, std::isfinite (v) ? (double) std::abs (v) : 1.0e9);
        const double volFiltro = dB (rms (quatro, 1.0, 3.0) / rms (dois, 1.0, 3.0));
        std::printf ("      Sintetizador, filtro: em duas oitavas cai %.0f dB com 12 dB e %.0f dB com 24 dB (volume %+.1f dB); com a Ressonância toda o pico é %.2f\n", cai2, cai4, volFiltro, pico);
        verifica (cai2 > 18.0 && cai2 < 32.0 && cai4 > cai2 + 14.0 && pico < 3.0 && std::abs (volFiltro) < 5.0, "sintetizador (v1.23): o filtro de 24 dB corta o dobro e a Ressonância não rebenta");
        // A Desafinação: as duas vozes batem (o volume vai e vem); a Supersaw abre com o botão e soa ao volume da serra.
        auto bate = [&] (const Vec& y) { double mn = 1.0e9, mx = 0.0; for (double t = 0.8; t < 2.9; t += 0.02) { const double e = rms (y, t, t + 0.02); mn = juce::jmin (mn, e); mx = juce::jmax (mx, e); } return dB (mx / mn); };
        const auto serra = corre (G::Wave::saw, 0.0f, false, 10.0f, 0.0f), larga = corre (G::Wave::saw, 0.6f, false, 10.0f, 0.0f), quad = corre (G::Wave::square, 0.6f, false, 10.0f, 0.0f);
        const auto super0 = corre (G::Wave::supersaw, 0.0f, false, 10.0f, 0.0f), super1 = corre (G::Wave::supersaw, 1.0f, false, 10.0f, 0.0f);
        auto largura = [&] (const Vec& y) { const auto e = espetro (y, (int) sr); double m0 = 0.0, m2 = 0.0; for (int i = (int) (400.0 * nFft / sr); i < (int) (480.0 * nFft / sr); ++i) { const double h = i * sr / nFft - 440.0; m0 += e[(size_t) i]; m2 += h * h * e[(size_t) i]; } return std::sqrt (m2 / m0); };
        const double volSuper = dB (rms (super0, 1.0, 3.0) / rms (serra, 1.0, 3.0)), volSuper1 = dB (rms (super1, 1.0, 3.0) / rms (serra, 1.0, 3.0));
        std::printf ("      Sintetizador, Desafinação: a serra só oscila %.1f dB, com ela %.1f, a quadrada %.1f; Supersaw %+.1f e %+.1f dB contra a serra, o 2.º harmónico abre %.1f e %.1f Hz (a serra %.1f)\n",
                     bate (serra), bate (larga), bate (quad), volSuper, volSuper1, largura (super0), largura (super1), largura (serra));
        verifica (bate (serra) < 1.0 && bate (larga) > 4.0 && bate (quad) > 4.0 && std::abs (volSuper) < 2.5 && std::abs (volSuper1) < 2.5 && largura (super1) > 2.0 * largura (super0) && bate (super0) > 2.0,
                  "sintetizador (v1.23): a Desafinação junta uma segunda voz a bater, e a Supersaw abre com ela ao volume da serra");
    }

    // 4. Octaver: o Ataque e a Desafinação.
    {
        auto corre = [&] (float ataque, float cents)
        {
            fx::Octaver o;
            o.prepare (sr);
            fx::Octaver::Vozes v;
            v.abaixo = true; v.nivelAbaixo = 1.0f; v.direto = 0.0f; v.modo = fx::Octaver::Mode::moderno; v.ataque = ataque; v.desafina = cents;
            Vec x ((size_t) (sr * 6.0), 0.0f);
            for (int nota = 0; nota < 2; ++nota)
                for (int i = 0; i < (int) (2.9 * sr); ++i)
                    x[(size_t) ((0.1 + 3.0 * nota) * sr) + (size_t) i] = 0.3f * (float) (std::exp (-0.4 * i / sr) * std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr));
            for (int pos = 0; pos < (int) x.size(); pos += bloco)
                o.process (x.data() + pos, juce::jmin (bloco, (int) x.size() - pos), v);
            return x;
        };
        const auto logo = corre (0.0f, 0.0f), devagar = corre (0.6f, 0.0f), grossa = corre (0.0f, 10.0f);
        const double cedo = dB (rms (devagar, 3.2, 3.25) / rms (logo, 3.2, 3.25)), tarde = dB (rms (devagar, 4.0, 4.2) / rms (logo, 4.0, 4.2));
        double mn = 1.0e9, mx = -1.0e9;
        for (double t = 0.5; t < 2.8; t += 0.02) { const double r = dB (rms (grossa, t, t + 0.04) / rms (logo, t, t + 0.04)); mn = juce::jmin (mn, r); mx = juce::jmax (mx, r); }
        std::printf ("      Octaver: com o Ataque a 600 ms a 2.ª nota está a %.0f dB aos 0,1 s e a %+.1f dB ao fim de 0,9 s; a 10 cents as duas vozes vão de %+.1f a %+.1f dB\n", cedo, tarde, mn, mx);
        verifica (cedo < -12.0 && std::abs (tarde) < 0.5, "octaver (v1.23): com o Ataque as oitavas crescem a cada nota");
        verifica (mx > 1.5 && mx < 3.6 && mn < -5.0, "octaver (v1.23): a Desafinação põe uma segunda voz a bater com a primeira");
    }

    // 5. Looper.
    {
        using L = loop::Looper;
        const int um = (int) sr;
        auto passa = [&] (L& l, Vec x)
        {
            for (int pos = 0; pos < (int) x.size(); pos += 240)
                l.process (x.data() + pos, juce::jmin (240, (int) x.size() - pos), 1.0f);
            return x;
        };
        const Vec calado ((size_t) um, 0.0f);
        auto grava = [&] (L& l, const Vec& x) { l.prepare (sr, 4.0); l.press(); passa (l, x); l.press(); };
        auto nivelEm = [&] (const Vec& x, double hz) { double a = 0.0, b = 0.0; const int de = um / 10, n = um * 8 / 10; for (int i = de; i < de + n; ++i) { const double w = juce::MathConstants<double>::twoPi * hz * i / sr; a += x[(size_t) i] * std::cos (w); b += x[(size_t) i] * std::sin (w); } return 2.0 * std::sqrt (a * a + b * b) / n; };

        // A emenda: um tom que não acaba no mesmo sítio onde começou, a dar a volta sem buraco nem canto.
        {
            L l;
            const auto x = tom (220.37, 0.3f, 1.0);
            l.prepare (sr, 4.0);
            l.press();
            passa (l, x);
            l.press();
            Vec segue ((size_t) um);   // (quem toca continua a tocar depois de fechar)
            for (int i = 0; i < um; ++i) segue[(size_t) i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.37 * (um + i) / sr);
            passa (l, segue);
            Vec duas = passa (l, calado);
            const auto outra = passa (l, calado);
            duas.insert (duas.end(), outra.begin(), outra.end());
            double fundo = 1.0e9;
            const int j = (int) (sr / 220.37);
            for (int i = um - 600; i < um + 600; i += 40) { double p = 0.0; for (int q = i; q < i + j; ++q) p = juce::jmax (p, (double) std::abs (duas[(size_t) q])); fundo = juce::jmin (fundo, p); }
            const double canto = salto (duas, um - 600, um + 600) / salto (x, 2, um);
            std::printf ("      Looper, a volta: o som desce até %.0f %% do pico (antes ia a zero), e o maior canto é %.1f vezes o do tom\n", 100.0 * fundo / 0.3, canto);
            verifica (fundo > 0.15 && canto < 8.0, "looper (v1.23): a volta emenda sem buraco");
        }
        // Três camadas, desfeitas uma a uma e refeitas; e a memória cheia esquece a mais antiga.
        {
            L l;
            grava (l, tom (200.0, 0.2f, 1.0));
            passa (l, calado);
            for (double hz : { 300.0, 400.0, 500.0 }) { l.press(); passa (l, tom (hz, 0.1f, 1.0)); l.press(); passa (l, calado); }
            auto soam = [&] { const auto y = passa (l, calado); int s = 0; for (double hz : { 300.0, 400.0, 500.0 }) s = 10 * s + (nivelEm (y, hz) > 0.05 ? 1 : 0); return nivelEm (y, 200.0) > 0.15 ? s : -1; };
            const int tudo = soam();
            l.undo(); const int d1 = soam();
            l.undo(); const int d2 = soam();
            l.undo(); const int d3 = soam();
            const bool fim = ! l.canUndo() && l.canRedo() && l.getLayers() == 1;
            l.redo(); const int r1 = soam();
            l.redo(); const int r2 = soam();
            for (double hz : { 600.0, 700.0, 800.0, 900.0, 1000.0 }) { l.press(); passa (l, tom (hz, 0.05f, 1.0)); l.press(); passa (l, calado); }
            int quantas = 0;
            while (l.canUndo() && quantas < 20) { l.undo(); passa (l, calado); ++quantas; }
            const auto resto = passa (l, calado);
            std::printf ("      Looper, camadas: %d; desfeitas %d %d %d; refeitas %d %d; com 4 s de memória desfazem-se %d de 7\n", tudo, d1, d2, d3, r1, r2, quantas);
            verifica (tudo == 111 && d1 == 110 && d2 == 100 && d3 == 0 && fim && r1 == 100 && r2 == 110, "looper (v1.23): desfaz várias camadas, uma a uma, e refá-las");
            verifica (quantas >= 3 && quantas <= 4 && nivelEm (resto, 200.0) > 0.15 && nivelEm (resto, 1000.0) < 0.01, "looper (v1.23): sem memória para mais, só as camadas mais antigas deixam de se desfazer");
        }
        // Ao contrário, o desgaste, desvanecer.
        {
            L l;
            Vec rampa ((size_t) um);
            for (int i = 0; i < um; ++i) rampa[(size_t) i] = 0.5f * (float) i / (float) um;
            grava (l, rampa);
            passa (l, calado);
            l.setAoContrario (true);
            const auto y = passa (l, calado);
            const bool desce = y[(size_t) (um / 4)] > y[(size_t) (um / 2)] + 0.1f && y[(size_t) (um / 2)] > y[(size_t) (3 * um / 4)] + 0.1f;
            L q;
            grava (q, tom (200.0, 0.2f, 1.0));
            passa (q, calado);
            q.setDesgaste (0.5f);
            passa (q, calado);
            q.press(); passa (q, tom (300.0, 0.1f, 1.0)); q.press(); passa (q, calado);
            const auto z = passa (q, calado);
            const double velha = nivelEm (z, 200.0), nova = nivelEm (z, 300.0);
            q.undo(); passa (q, calado);
            const double reposta = nivelEm (passa (q, calado), 200.0);
            q.setSaida (0.5f);
            q.stop();
            const auto sai = passa (q, calado);
            const double meio = dB (rms (sai, 0.2, 0.3) / 0.1414), fim = dB (rms (sai, 0.6, 1.0) / 0.1414);
            std::printf ("      Looper: ao contrário %s; com o Desgaste a 50 a antiga fica a %.3f de 0,2 e a nova a %.3f de 0,1 (desfeita, %.3f); a desvanecer %.0f dB a meio e %.0f no fim\n", desce ? "desce" : "não desce", velha, nova, reposta, meio, fim);
            verifica (desce, "looper (v1.23): ao contrário toca de trás para a frente");
            verifica (std::abs (velha - 0.1) < 0.01 && std::abs (nova - 0.1) < 0.01 && std::abs (reposta - 0.2) < 0.01, "looper (v1.23): o Desgaste baixa as camadas antigas ao sobrepor, e desfaz-se");
            verifica (meio < -6.0 && meio > -20.0 && fim < -90.0 && q.getState() == L::State::stopped, "looper (v1.23): a parar, desvanece no tempo pedido e pára");
        }
        // Parar e apagar a meio do som não estala; e o loop vai e volta por um ficheiro.
        {
            double pior = 0.0;
            for (int apaga = 0; apaga < 2; ++apaga)
            {
                L l;
                grava (l, tom (110.0, 0.3f, 1.0));
                passa (l, Vec ((size_t) (um + 4800 + 100), 0.0f));
                Vec antes = passa (l, Vec (480, 0.0f));
                apaga ? l.clear() : l.stop();
                const auto depois = passa (l, Vec (4800, 0.0f));
                antes.insert (antes.end(), depois.begin(), depois.end());
                pior = juce::jmax (pior, salto (antes, 0, (int) antes.size()));
            }
            const double puro = salto (tom (110.0, 0.3f, 1.0), 0, um);
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteLoop");
            pasta.createDirectory();
            juce::AudioBuffer<float> som (2, um);
            for (int i = 0; i < um; ++i) { som.setSample (0, i, 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * 200.0 * i / sr)); som.setSample (1, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 300.0 * i / sr)); }
            juce::AudioBuffer<float> outro (2, 44100), lido;
            for (int i = 0; i < 44100; ++i) { outro.setSample (0, i, 0.4f * (float) std::sin (juce::MathConstants<double>::twoPi * 200.0 * i / 44100.0)); outro.setSample (1, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 300.0 * i / 44100.0)); }
            gravaWav (pasta.getChildFile ("a.wav"), outro, 44100.0);
            juce::String erro;
            juce::AudioBuffer<float> io (2, bloco);
            juce::MidiBuffer midi;
            const bool abriu = p.abreLoop (pasta.getChildFile ("a.wav"), erro);
            io.clear(); p.processBlock (io, midi);
            const bool guardou = p.guardaLoop (pasta.getChildFile ("b.wav"), erro) && p.abreLoop (pasta.getChildFile ("b.wav"), erro);
            if (! guardou) std::printf ("      (%s)\n", erro.toRawUTF8());
            io.clear(); p.processBlock (io, midi);
            const bool leu = p.looper.guarda (lido) && lido.getNumSamples() == um;
            double erroMax = 0.0;
            for (int i = 0; leu && i < um; ++i) erroMax = juce::jmax (erroMax, (double) std::abs (lido.getSample (0, i) - som.getSample (0, i)), (double) std::abs (lido.getSample (1, i) - som.getSample (1, i)));
            const bool recusa = ! p.abreLoop (pasta.getChildFile ("nao-existe.wav"), erro) && erro.isNotEmpty();
            pasta.deleteRecursively();
            std::printf ("      Looper: parar e apagar, maior canto %.1f vezes o do tom; um ficheiro de 44,1 kHz aberto, guardado e aberto outra vez difere %.5f\n", pior / puro, erroMax);
            verifica (pior < 20.0 * puro,   // (a rampa de 10 ms já faz ~10; um corte seco faz milhares)
                      "looper (v1.23): parar e apagar a meio do som não estala");
            verifica (abriu && guardou && leu && erroMax < 0.012   /* meia amostra de acerto */ && recusa, "looper (v1.23): o loop guarda-se num ficheiro e volta a abrir, também de outra taxa");
        }
    }
}
