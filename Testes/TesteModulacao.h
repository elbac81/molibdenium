#pragma once

// (v1.23) Os testes do que entrou no Chorus (Ensemble, filtros íngremes, Corte de graves), no Univibe (o corte de cada andar), no Tremolo
// (Simetria e Dinâmica) e no Reverb (Modulação e Graves). Inclui-se no Teste.cpp depois do TesteLuxo.h; BactoneTeste --modulacao corre só estes.

#include "../Source/Pedais.h"
#include "../Source/Reverb.h"

static void testaModulacao (double sr, int bloco)
{
    using namespace testeLuxo;
    auto tom = [&] (double hz, float amp, double s) { return testeBoost::seno (sr, hz, s, amp); };

    // 1. Chorus.
    {
        struct Vozes { Vec e, d; };
        auto corre = [&] (const Vec& x, int modo, float corte, float prof = 0.35f, float cor = 0.0f)
        {
            fx::ChorusLargo c;
            c.prepare (sr);
            Vozes v { Vec (x.size()), Vec (x.size()) };
            for (int pos = 0; pos < (int) x.size(); pos += bloco)
                c.process (x.data() + pos, v.e.data() + pos, v.d.data() + pos, juce::jmin (bloco, (int) x.size() - pos), 0.8f, prof, false, cor, modo, corte);
            return v;
        };
        auto rmsDb = [&] (const Vec& v) { double s = 0.0; const size_t de = (size_t) (0.5 * sr); for (size_t i = de; i < v.size(); ++i) s += (double) v[i] * v[i]; return 10.0 * std::log10 (s / (double) (v.size() - de) + 1.0e-30); };
        using C = fx::ChorusLargo;
        const auto grave = tom (80.0, 0.2f, 3.0), medio = tom (2000.0, 0.2f, 3.0), agudo = tom (12000.0, 0.2f, 3.0);
        const float o = C::corteDeOrigem;
        double tira[2], corta[2];
        int k = 0;
        for (int modo : { (int) C::analogico, (int) C::ensemble })
        {
            tira[k] = rmsDb (corre (agudo, modo, o).e) - rmsDb (corre (medio, modo, o).e);
            corta[k++] = rmsDb (corre (grave, modo, 800.0f).e) - rmsDb (corre (grave, modo, 40.0f).e);
        }
        const auto ens = corre (medio, C::ensemble, o);
        double iguais = 0.0;
        for (size_t i = 0; i < ens.e.size(); ++i)
            iguais = juce::jmax (iguais, (double) std::abs (ens.e[i] - ens.d[i]));
        const auto louco = corre (tom (110.0, 1.0f, 3.0), C::ensemble, 40.0f, 1.0f, 1.0f);
        float pico = 0.0f;
        for (float v : louco.e)
            pico = juce::jmax (pico, std::isfinite (v) ? std::abs (v) : 100.0f);
        std::printf ("      Chorus, 12 kHz contra 2 kHz: Analógico %.0f dB, Ensemble %.0f dB; 80 Hz com o Corte a 800 contra 40 Hz: %.0f e %.0f dB; Ensemble no máximo: pico %.2f\n",
                     tira[0], tira[1], corta[0], corta[1], pico);
        verifica (tira[0] < -18.0 && tira[1] < -18.0 && corta[0] < -10.0 && corta[1] < -10.0 && iguais > 0.05 && pico < 4.0f,
                  "chorus (v1.23): o Analógico e o Ensemble têm os filtros íngremes, o Corte de graves tira o fundo das vozes e o Ensemble abre sem rebentar");
        verifica (corre (medio, C::largo, o).e == [&] { fx::ChorusLargo c; c.prepare (sr); Vozes v { Vec (medio.size()), Vec (medio.size()) };
                      for (int pos = 0; pos < (int) medio.size(); pos += bloco) c.process (medio.data() + pos, v.e.data() + pos, v.d.data() + pos, juce::jmin (bloco, (int) medio.size() - pos), 0.8f, 0.35f, false);
                      return v.e; }(), "chorus (v1.23): com o Corte de graves no sítio de origem o Largo é o de sempre");
    }

    // 2. O corte de cada andar do Univibe: direito com pouco sinal, mais de um lado do que do outro com força, e só com a Cor.
    {
        const float declive = fx::Univibe::cortaAndar (1.0e-3f) / 1.0e-3f, cima = fx::Univibe::cortaAndar (0.4f), baixo = -fx::Univibe::cortaAndar (-0.4f);
        std::printf ("      Univibe, corte do andar: declive %.3f; 0,4 sai %.3f para cima e %.3f para baixo\n", declive, cima, baixo);
        verifica (std::abs (declive - 1.0f) < 0.01f && fx::Univibe::cortaAndar (0.0f) == 0.0f && cima < 0.4f && baixo > cima * 1.1f,
                  "univibe (v1.23): cada andar corta mais de um lado do que do outro, e com pouco sinal é direito");
    }

    // 3. Tremolo.
    {
        auto corre = [&] (Vec x, int onda, float sim, float din)
        {
            fx::Tremolo t;
            t.prepare (sr);
            for (int pos = 0; pos < (int) x.size(); pos += bloco)
                t.process (x.data() + pos, nullptr, juce::jmin (bloco, (int) x.size() - pos), true, 2.0f, 1.0f, onda, fx::Tremolo::normal, sim, din);
            return x;
        };
        const Vec um ((size_t) (sr * 3.0), 0.1f);
        auto emCima = [&] (float sim)   // que parte de duas voltas a quadrada passa em cima
        {
            const auto y = corre (um, fx::Tremolo::quadrada, sim, 0.0f);
            const auto fim = y.end() - (int) sr;
            const float p = *std::max_element (fim, y.end());
            return (double) std::count_if (fim, y.end(), [p] (float v) { return v > 0.5f * p; }) / sr;
        };
        const double a20 = emCima (0.2f), a50 = emCima (0.5f), a80 = emCima (0.8f);
        // A Dinâmica: uma nota forte e depois a mesma 24 dB abaixo; quanto treme cada uma (de cima a baixo), com dois volumes.
        auto treme = [&] (float volume, float din, double de)
        {
            auto x = tom (440.0, volume, 4.0);
            for (size_t i = (size_t) (2.0 * sr); i < x.size(); ++i)
                x[i] *= 0.063f;
            const auto y = corre (x, fx::Tremolo::suave, 0.5f, din);
            double alto = 0.0, fundo = 1.0e9;
            const int j = (int) (0.02 * sr);
            for (int i = (int) (de * sr); i + j < (int) ((de + 0.5) * sr); i += j)
            {
                double p = 0.0;
                for (int q = i; q < i + j; ++q)
                    p = juce::jmax (p, (double) std::abs (y[(size_t) q]));
                alto = juce::jmax (alto, p);
                fundo = juce::jmin (fundo, p);
            }
            return db (alto / fundo);
        };
        const double forte = treme (0.5f, 1.0f, 1.2), fraca = treme (0.5f, 1.0f, 2.8), forteBaixo = treme (0.05f, 1.0f, 1.2), sempre = treme (0.5f, 0.0f, 1.2);
        std::printf ("      Tremolo, quadrada em cima com a Simetria a 20/50/80: %.0f %.0f %.0f %%; Dinâmica a 100: a nota forte treme %.1f dB, a fraca %.1f dB, a forte 20 dB mais baixa %.1f dB (sem ela %.1f dB)\n",
                     100.0 * a20, 100.0 * a50, 100.0 * a80, forte, fraca, forteBaixo, sempre);
        verifica (std::abs (a20 - 0.2) < 0.03 && std::abs (a50 - 0.5) < 0.03 && std::abs (a80 - 0.8) < 0.03, "tremolo (v1.23): a Simetria estica um lado da volta");
        verifica (forte < 1.5 && fraca > 12.0 && std::abs (forteBaixo - forte) < 1.0 && sempre > 12.0,
                  "tremolo (v1.23): com a Dinâmica o tremer recolhe na palhetada forte e volta quando a nota se apaga, com qualquer volume do amp");
    }

    // 4. Reverb: os Graves mudam a duração do fundo da cauda (e não a dos médios); a Modulação a 0 deixa a cauda parada; o Hold não cresce.
    {
        using R = fx::ReverbAlgoritmico;
        auto corre = [&] (const Vec& x, int modo, float graves, float mod, bool hold = false)
        {
            R r;
            r.prepare (sr, bloco);
            R::Ajustes a;
            a.modo = modo;
            a.graves = graves;
            a.modulacao = mod;
            Vec y (x.size());
            for (int pos = 0; pos < (int) x.size(); pos += bloco)
            {
                a.hold = hold && pos > (int) (0.5 * sr);
                r.process (x.data() + pos, nullptr, y.data() + pos, nullptr, juce::jmin (bloco, (int) x.size() - pos), a);
            }
            return y;
        };
        auto queda = [&] (int modo, float graves, double hz)   // quanto a cauda cai entre 0,3 e 1,1 s depois de a nota parar
        {
            Vec x ((size_t) (sr * 3.0), 0.0f);
            juce::Random al (5);
            float s1 = 0.0f, s2 = 0.0f;   // ruído à volta do tom (um tom só calha nos vales da sala)
            const float w = (float) (juce::MathConstants<double>::twoPi * hz / sr), q = 0.35f;
            for (int i = 0; i < (int) sr; ++i)
            {
                const float hp = 0.3f * (al.nextFloat() * 2.0f - 1.0f) - q * s1 - s2;
                s1 += w * hp; s2 += w * s1;
                x[(size_t) i] = s1;
            }
            const auto y = corre (x, modo, graves, 0.5f);
            auto e = [&] (double de)
            {
                double s = 0.0; float b1 = 0.0f, b2 = 0.0f;
                for (int i = (int) ((de - 0.1) * sr); i < (int) ((de + 0.3) * sr); ++i)
                {
                    const float hp = y[(size_t) i] - q * b1 - b2;
                    b1 += w * hp; b2 += w * b1;
                    if (i > (int) (de * sr)) s += (double) b1 * b1;
                }
                return 10.0 * std::log10 (s + 1.0e-30);
            };
            return e (1.3) - e (2.1);
        };
        bool bem = true;
        for (int modo : { (int) R::modoHall, (int) R::modoPlate, (int) R::modoCatedral })
        {
            const double f0 = queda (modo, 0.0f, 90.0), f5 = queda (modo, 0.5f, 90.0), f10 = queda (modo, 1.0f, 90.0), m0 = queda (modo, 0.0f, 1500.0), m10 = queda (modo, 1.0f, 1500.0);
            std::printf ("      Reverb (modo %d), queda da cauda em 0,8 s: a 90 Hz com os Graves a 0/50/100: %.0f %.0f %.0f dB; a 1,5 kHz a 0/100: %.0f %.0f dB\n", modo, f0, f5, f10, m0, m10);
            bem = bem && f0 > 1.3 * f5 && f10 < 0.8 * f5 && std::abs (m0 - m10) < 0.2 * m0 + 1.0;
        }
        verifica (bem, "reverb (v1.23): os Graves encurtam e alongam o fundo da cauda, e os médios ficam");

        // Dois estalidos iguais, com 1,9 s entre eles: parada, a cauda sai igual; a ondular, não.
        auto difere = [&] (float mod)
        {
            Vec x ((size_t) (sr * 24.0), 0.0f);
            const int passo = (int) (12.0 * sr), um = (int) (0.3 * sr);   // (a 1.ª cauda já acabou quando entra a 2.ª)
            x[(size_t) um] = x[(size_t) (um + passo)] = 1.0f;
            const auto y = corre (x, R::modoHall, 0.5f, mod);
            double dif = 0.0, tudo = 1.0e-30;
            for (int i = um; i < um + (int) (1.5 * sr); ++i)
            {
                dif += juce::square ((double) y[(size_t) i] - y[(size_t) (i + passo)]);
                tudo += juce::square ((double) y[(size_t) i]);
            }
            return 10.0 * std::log10 (dif / tudo + 1.0e-30);
        };
        const double parada = difere (0.0f), ondula = difere (1.0f);
        Vec seg ((size_t) (sr * 20.0), 0.0f);
        rajada (seg, sr, 110.0, 0.3f, 0.0, 0.5);
        const auto h = corre (seg, R::modoPlate, 1.0f, 1.0f, true);
        auto e = [&] (double de) { double s = 0.0; for (int i = (int) (de * sr); i < (int) ((de + 1.0) * sr); ++i) s += (double) h[(size_t) i] * h[(size_t) i]; return 10.0 * std::log10 (s + 1.0e-30); };
        const double cresce = e (18.0) - e (2.0);
        std::printf ("      Reverb, duas caudas iguais diferem: Modulação a 0 %.0f dB, a 100 %.0f dB; Hold com os Graves a fundo, 16 s depois %+.2f dB\n", parada, ondula, cresce);
        verifica (parada < -60.0 && ondula > -12.0 && std::abs (cresce) < 1.0,
                  "reverb (v1.23): a Modulação a 0 deixa a cauda parada e a 100 fá-la ondular, e o Hold não cresce com os Graves a fundo");
    }
}
