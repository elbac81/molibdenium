#pragma once

// Testes dos pedais da v0.34: Flanger, Auto-wah, Pitch e Slicer. Cada um: desligado não mexe nem
// gasta, faz o que deve (medidas concretas), sem estalos, sem NaN, o volume com o pedal ligado a
// ±1 dB do desligado (guitarra sintética, volume K) e o CPU. Inclui-se no Teste.cpp (precisa de
// 'verifica', 'verificaTempo', 'liga' e 'processaDI'); BactoneTeste --pedais-novos corre só estes.

#include "../Source/Pedais.h"
#include "GuitarraSintetica.h"
#include "TesteOitava.h"

namespace pedaisNovos
{
    using Vec = std::vector<float>;

    inline void emBlocos (Vec& x, int bloco, const std::function<void (float*, int)>& f)
    {
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            f (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos));
    }
    inline bool finitos (const Vec& x) { return std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); }); }
    inline float pico (const Vec& x) { float p = 0.0f; for (float v : x) p = juce::jmax (p, std::abs (v)); return p; }
    inline Vec seno (double sr, double hz, double segundos, float amp)
    {
        Vec x ((size_t) (sr * segundos));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        return x;
    }
    inline Vec ruido (double sr, double segundos, float amp, int semente)
    {
        juce::Random r (semente);
        Vec x ((size_t) (sr * segundos));
        for (auto& v : x)
            v = amp * (r.nextFloat() * 2.0f - 1.0f);
        return x;
    }
    inline Vec frase (double sr)
    {
        const auto f = sintetica::frase (sr);
        return Vec (f.getReadPointer (0), f.getReadPointer (0) + f.getNumSamples());
    }
    inline double volume (const Vec& x, double sr)
    {
        juce::AudioBuffer<float> b (1, (int) x.size());
        b.copyFrom (0, 0, x.data(), (int) x.size());
        return sintetica::volumeK (b, 0, sr);
    }
    // O maior "salto" da 2.ª diferença (um estalo é uma dobra: a 2.ª diferença dispara).
    inline double dobra (const Vec& x, size_t de = 2)
    {
        double m = 0.0;
        for (size_t i = juce::jmax ((size_t) 2, de); i < x.size(); ++i)
            m = juce::jmax (m, (double) std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2]));
        return m;
    }
    // Amplitude de 'hz' num troço (componente com janela de Hann, normalizada).
    inline double amplitude (const Vec& y, int de, int ate, double sr, double hz)
    {
        return 4.0 * std::abs (testeOitava::componente (y, de, ate, sr, hz)) / (double) (ate - de);
    }
    // Frequência pelas passagens por zero a subir (com interpolação), num troço.
    inline double frequencia (const Vec& y, int de, int ate, double sr)
    {
        double primeira = -1.0, ultima = -1.0;
        int conta = 0;
        for (int i = de + 1; i < ate; ++i)
            if (y[(size_t) i - 1] < 0.0f && y[(size_t) i] >= 0.0f)
            {
                const double t = (double) (i - 1) + y[(size_t) i - 1] / (y[(size_t) i - 1] - y[(size_t) i]);
                if (primeira < 0.0)
                    primeira = t;
                else
                    ++conta;
                ultima = t;
            }
        return conta > 0 ? sr * conta / (ultima - primeira) : 0.0;
    }
    // Segundos de CPU de uma função.
    inline double tempo (const std::function<void()>& f)
    {
        const auto t0 = juce::Time::getHighResolutionTicks();
        f();
        return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    }
}

static void testaPedaisNovos (double sr, int bloco)
{
    using namespace pedaisNovos;
    std::printf ("\n--- v0.34: Flanger, Auto-wah, Pitch e Slicer ---\n");
    const auto fraseX = frase (sr);
    const double volDireto = volume (fraseX, sr);
    const double orcamento = (double) bloco / sr;   // o tempo de um bloco

    // ================= Flanger =================
    {
        auto corre = [&] (Vec x, bool on, float rate, float depth, float fb, float atraso, float mix)
        {
            fx::Flanger f;
            f.prepare (sr);
            emBlocos (x, bloco, [&] (float* d, int n) { f.process (d, nullptr, n, on, false, rate, depth, fb, atraso, mix); });
            return x;
        };
        // Desligado: igual, amostra a amostra.
        const auto x0 = fraseX;
        const bool igual = corre (x0, false, 0.3f, 0.7f, 0.5f, 1.0f, 0.5f) == x0;

        // O pente parado (Profundidade 0, atraso 1 ms, Mistura 50 %): sem realimentação, vale
        // fundo em 500 Hz e pico (+3 dB) em 1 kHz; com +90 % os picos ficam nos múltiplos de
        // 1 kHz; com -90 %, nos ímpares de 500 Hz.
        const int de = (int) (0.3 * sr), ate = (int) (1.0 * sr);
        auto ganho = [&] (double hz, float fb)
        {
            const auto y = corre (seno (sr, hz, 1.0, 0.2f), true, 0.3f, 0.0f, fb, 1.0f, 0.5f);
            return testeOitava::dB (amplitude (y, de, ate, sr, hz) / 0.2);
        };
        const double vale = ganho (500.0, 0.0f), picoDb = ganho (1000.0, 0.0f);
        const double pos1k = ganho (1000.0, 0.9f), pos500 = ganho (500.0, 0.9f);
        const double neg1k = ganho (1000.0, -0.9f), neg500 = ganho (500.0, -0.9f);
        std::printf ("      Flanger parado (1 ms): 500 Hz %+.1f dB, 1 kHz %+.1f dB; realim. +90 %%: 1 kHz %+.1f, 500 Hz %+.1f; "
                     "-90 %%: 1 kHz %+.1f, 500 Hz %+.1f\n", vale, picoDb, pos1k, pos500, neg1k, neg500);

        // A varrer (1 Hz, 70 %): um seno de 1 kHz sobe e desce (os vales passam por ele).
        const auto var = corre (seno (sr, 1000.0, 3.0, 0.2f), true, 1.0f, 0.7f, 0.5f, 1.0f, 0.5f);
        float minimo = 10.0f, maximo = 0.0f;
        for (size_t p = (size_t) sr; p + 480 <= var.size(); p += 480)
        {
            float m = 0.0f;
            for (size_t i = p; i < p + 480; ++i)
                m = juce::jmax (m, std::abs (var[i]));
            minimo = juce::jmin (minimo, m);
            maximo = juce::jmax (maximo, m);
        }
        // O atraso varre de 1 ms a 1 x 2^(4 x 0,7) = 7 ms, e nunca passa de 10 ms.
        const float dMin = fx::Flanger::delayAt (1.0f, 0.7f, 0.0), dMax = fx::Flanger::delayAt (1.0f, 0.7f, 0.5);
        const bool limite = fx::Flanger::delayAt (8.0f, 1.0f, 0.5) <= 10.0f;

        // Estéreo: a direita com o LFO 90 graus à frente faz um lado (L != R) a partir do meio.
        Vec meio = fraseX, lado (fraseX.size(), 0.0f), ladoMono (fraseX.size(), 0.0f);
        {
            fx::Flanger f, g;
            f.prepare (sr);
            g.prepare (sr);
            Vec meio2 = fraseX;
            for (size_t pos = 0; pos < meio.size(); pos += (size_t) bloco)
            {
                const int n = (int) juce::jmin ((size_t) bloco, meio.size() - pos);
                f.process (meio.data() + pos, lado.data() + pos, n, true, true, 0.5f, 0.7f, 0.5f, 1.0f, 0.5f);
                g.process (meio2.data() + pos, ladoMono.data() + pos, n, true, false, 0.5f, 0.7f, 0.5f, 1.0f, 0.5f);
            }
        }
        const double ladoDb = volume (lado, sr) - volume (meio, sr);
        const bool monoSemLado = pico (ladoMono) == 0.0f;

        // Volume (os valores de origem e os extremos da realimentação e da mistura), estalos ao
        // ligar e desligar e a mexer, e sem NaN com ruído forte e a realimentação no máximo.
        const double volOrigem = volume (corre (fraseX, true, 0.3f, 0.7f, 0.5f, 1.0f, 0.5f), sr) - volDireto;
        const double volFbMax = volume (corre (fraseX, true, 0.3f, 0.7f, 0.95f, 1.0f, 0.5f), sr) - volDireto;
        const double volFbNeg = volume (corre (fraseX, true, 0.3f, 0.7f, -0.95f, 1.0f, 0.5f), sr) - volDireto;
        const double volMix = volume (corre (fraseX, true, 0.3f, 0.7f, 0.5f, 1.0f, 1.0f), sr) - volDireto;
        // A dobra (2.ª diferença) de um seno de 220 Hz com o pedal a ligar e desligar de 40 em 40
        // blocos e o Atraso a mexer, contra a do mesmo seno com o pedal sempre ligado e parado.
        const Vec sx = seno (sr, 220.0, 3.0, 0.3f);
        Vec sy = sx;
        {
            fx::Flanger f;
            f.prepare (sr);
            int b = 0;
            emBlocos (sy, bloco, [&] (float* d, int n)
            {
                const bool on = (b / 40) % 2 == 0;
                const float atraso = 0.5f + 0.05f * (float) (b % 30);
                f.process (d, nullptr, n, on, false, 0.5f, 0.7f, 0.5f, atraso, 0.5f);
                ++b;
            });
        }
        const double dobraFl = dobra (sy, (size_t) (0.1 * sr)) / dobra (corre (sx, true, 0.5f, 0.7f, 0.5f, 1.0f, 0.5f), (size_t) (0.1 * sr));
        auto forte = ruido (sr, 2.0, 1.0f, 9);
        const auto fy = corre (forte, true, 5.0f, 1.0f, 0.95f, 0.1f, 1.0f);
        const bool semNaN = finitos (fy) && pico (fy) < 8.0f;

        // CPU: ligado (estéreo) e desligado.
        Vec cpu = ruido (sr, 10.0, 0.2f, 3), cpuL (cpu.size(), 0.0f);
        fx::Flanger fc;
        fc.prepare (sr);
        auto cpuDe = [&] (bool on)
        {
            return tempo ([&]
            {
                for (size_t pos = 0; pos < cpu.size(); pos += (size_t) bloco)
                    fc.process (cpu.data() + pos, cpuL.data() + pos, (int) juce::jmin ((size_t) bloco, cpu.size() - pos), on, true, 0.3f, 0.7f, 0.5f, 1.0f, 0.5f);
            }) / (cpu.size() / (double) bloco) / orcamento * 100.0;
        };
        const double cpuLigado = cpuDe (true);
        cpuDe (false);   // a rampa de desligar
        const double cpuDesligado = cpuDe (false);

        std::printf ("      Flanger: atraso %.2f a %.2f ms; a varrer, seno de 1 kHz entre %.3f e %.3f; lado estéreo %+.1f dB do meio\n",
                     dMin, dMax, minimo, maximo, ladoDb);
        std::printf ("      Flanger volume (dB contra o direto): origem %+.2f, realim. +95 %% %+.2f, -95 %% %+.2f, mistura 100 %% %+.2f; "
                     "dobra a ligar/mexer %.2f x a do pedal parado; CPU %.3f %% (desligado %.4f %%) de um bloco\n",
                     volOrigem, volFbMax, volFbNeg, volMix, dobraFl, cpuLigado, cpuDesligado);
        verifica (igual, "flanger: desligado não mexe no som");
        verifica (vale < -30.0 && std::abs (picoDb - 3.0) < 0.5, "flanger: o pente parado (1 ms) cava um vale em 500 Hz e dá +3 dB em 1 kHz");
        verifica (pos1k > pos500 + 15.0 && neg500 > neg1k + 6.0,
                  "flanger: a realimentação positiva afia os picos em 1 kHz (1/atraso), a negativa em 500 Hz (os ímpares)");
        verifica (std::abs (dMin - 1.0f) < 0.01f && std::abs (dMax - 6.96f) < 0.05f && limite && minimo < 0.3f * maximo,
                  "flanger: o atraso varre de 1 a 7 ms (70 %), nunca passa de 10 ms, e os vales andam");
        verifica (ladoDb > -20.0 && monoSemLado, "flanger: em estéreo faz o lado (L != R); em mono não mexe no lado");
        verifica (std::abs (volOrigem) <= 1.0 && std::abs (volFbMax) <= 1.5 && std::abs (volFbNeg) <= 1.5 && std::abs (volMix) <= 1.0,
                  "flanger: o volume ligado fica a ±1 dB do desligado (±1,5 com a realimentação no máximo)");
        verifica (dobraFl < 2.0, "flanger: ligar, desligar e mexer no Atraso a tocar não estala (dobra até 2 x a do pedal parado)");
        verifica (semNaN, "flanger: ruído ±1 com a realimentação a 95 % e o atraso mínimo: sem NaN nem a rebentar");
        verificaTempo (cpuLigado < 3.0 && cpuDesligado < 0.05 * cpuLigado, "flanger: menos de 3 % de um bloco; desligado não gasta nada");
    }

    // ================= Auto-wah =================
    {
        using A = fx::AutoWah;
        auto corre = [&] (Vec x, bool on, A::Ajustes a, float* hzFim = nullptr)
        {
            A w;
            w.prepare (sr);
            emBlocos (x, bloco, [&] (float* d, int n) { w.process (d, n, on, a); });
            if (hzFim != nullptr)
                *hzFim = w.getFrequenciaAgora();
            return x;
        };
        A::Ajustes origem;
        const bool igual = corre (fraseX, false, origem) == fraseX;

        // A frequência segue a palhetada: parada no silêncio, na base; com um seno forte, perto do
        // topo (base x 2^Alcance); a descer, ao contrário.
        float hzSilencio = 0.0f, hzForte = 0.0f, hzForteDesce = 0.0f, hzFraco = 0.0f;
        corre (Vec ((size_t) sr, 0.0f), true, origem, &hzSilencio);
        corre (seno (sr, 220.0, 1.0, 0.4f), true, origem, &hzForte);
        corre (seno (sr, 220.0, 1.0, 0.004f), true, origem, &hzFraco);
        A::Ajustes desce = origem;
        desce.desce = true;
        corre (seno (sr, 220.0, 1.0, 0.4f), true, desce, &hzForteDesce);
        const float topo = A::frequencia (1.0f, origem.baseHz, origem.alcance, false);

        // O som: o centro de massa do espetro de um ruído forte é bem mais agudo do que o de um
        // fraco (o filtro abre); com o passa-baixo, os agudos acima de 6 kHz quase desaparecem.
        auto centro = [&] (const Vec& y)
        {
            const auto s = testeOitava::espetro (y, (int) (0.5 * sr), (int) (1.5 * sr), sr);
            double soma = 0.0, pesos = 0.0;
            for (size_t k = 0; k < s.p.size(); ++k)
            {
                const double f = (double) k * s.hzPorBin;
                if (f < 50.0 || f > 10000.0)
                    continue;
                soma += f * s.p[k];
                pesos += s.p[k];
            }
            return soma / juce::jmax (pesos, 1.0e-30);
        };
        const double cForte = centro (corre (ruido (sr, 2.0, 0.5f, 4), true, origem));
        const double cFraco = centro (corre (ruido (sr, 2.0, 0.002f, 4), true, origem));
        A::Ajustes pb = origem;
        pb.tipo = A::passaBaixo;
        auto acima = [&] (const Vec& y)   // a energia acima de 6 kHz
        {
            const auto s = testeOitava::espetro (y, (int) (0.5 * sr), (int) (1.5 * sr), sr);
            double e = 0.0;
            for (size_t k = 0; k < s.p.size(); ++k)
                if ((double) k * s.hzPorBin > 6000.0)
                    e += s.p[k];
            return e;
        };
        const auto nForte = ruido (sr, 2.0, 0.5f, 4);
        const double acimaPB = acima (corre (nForte, true, pb)), acimaDireto = acima (nForte);

        // Volume (os dois tipos, a sensibilidade toda, um Q alto), estalos (ligar, trocar de tipo,
        // a seguir a frase) e sem NaN.
        const double volBP = volume (corre (fraseX, true, origem), sr) - volDireto;
        const double volLP = volume (corre (fraseX, true, pb), sr) - volDireto;
        A::Ajustes qAlto = origem;
        qAlto.q = 9.0f;
        const double volQ = volume (corre (fraseX, true, qAlto), sr) - volDireto;
        A::Ajustes sens = origem;
        sens.sensibilidade = 10.0f;
        const double volSens = volume (corre (fraseX, true, sens), sr) - volDireto;
        Vec sx = seno (sr, 220.0, 2.0, 0.3f), sy = sx;
        {
            A w;
            w.prepare (sr);
            int b = 0;
            emBlocos (sy, bloco, [&] (float* d, int n)
            {
                A::Ajustes a = origem;
                a.tipo = (b / 25) % 2;                // troca de tipo de 25 em 25 blocos
                w.process (d, n, (b / 60) % 2 == 0, a);   // e liga e desliga de 60 em 60
                ++b;
            });
        }
        // Uma nota de 220 Hz filtrada fica com outra forma, mas não pode dobrar muito mais do que
        // um seno de 220 Hz com o ganho máximo do passa-banda (≈ 2,8 x).
        const double dobraW = dobra (sy) / dobra (sx);
        const double estalosW = testeOitava::estalosAMais (corre (fraseX, true, origem), fraseX, (int) (0.05 * sr), (int) (5.8 * sr), sr);
        const auto ext = corre (ruido (sr, 2.0, 1.0f, 8), true, qAlto);
        const bool semNaN = finitos (ext) && pico (ext) < 20.0f;

        Vec cpu = ruido (sr, 10.0, 0.2f, 3);
        A wc;
        wc.prepare (sr);
        auto cpuDe = [&] (bool on)
        {
            return tempo ([&] { emBlocos (cpu, bloco, [&] (float* d, int n) { wc.process (d, n, on, origem); }); })
                   / (cpu.size() / (double) bloco) / orcamento * 100.0;
        };
        const double cpuLigado = cpuDe (true);
        cpuDe (false);
        const double cpuDesligado = cpuDe (false);

        std::printf ("      Auto-wah: frequência no silêncio %.0f Hz, fraco %.0f Hz, forte %.0f Hz (topo %.0f), a descer forte %.0f Hz; "
                     "centro do espetro: ruído forte %.0f Hz, fraco %.0f Hz; acima de 6 kHz: passa-baixo %+.1f dB do direto\n",
                     hzSilencio, hzFraco, hzForte, topo, hzForteDesce, cForte, cFraco, testeOitava::dBp (acimaPB / acimaDireto));
        std::printf ("      Auto-wah volume (dB contra o direto): passa-banda %+.2f, passa-baixo %+.2f, Q 9 %+.2f, sensibilidade 10 %+.2f; "
                     "dobra %.2f x a do seno, estalos a mais %+.1f dB; CPU %.3f %% (desligado %.4f %%)\n",
                     volBP, volLP, volQ, volSens, dobraW, estalosW, cpuLigado, cpuDesligado);
        // v1.08: o mesmo «uá» com qualquer guitarra. Notas dedilhadas de meio em meio segundo, 12 dB mais fracas a 12 dB mais
        // fortes: a mediana, nas notas depois dos primeiros 6 s, do que o filtro anda em cada uma (oitavas).
        {
            Vec notas;
            for (int k = 0; k < 24; ++k)
            {
                const auto d = testeOitava::dedilhada (sr, { k % 3 == 0 ? 110.0 : k % 3 == 1 ? 164.8 : 220.0 }, 0.5, 4.0, 0.0, k % 2 == 0 ? 0.25 : 0.4);
                notas.insert (notas.end(), d.x.begin(), d.x.end());
            }
            double menor = 99.0, maior = 0.0;
            juce::String txt;
            for (double db : { -12.0, 0.0, 12.0 })
                {
                    A w;
                    w.prepare (sr);
                    std::vector<double> anda;
                    double de = 1.0e9, ate = 0.0;
                    int feitas = 0;
                    Vec x = notas;
                    for (auto& v : x)
                        v *= (float) std::pow (10.0, db / 20.0);
                    emBlocos (x, 64, [&] (float* d, int n)
                    {
                        w.process (d, n, true, origem);
                        feitas += n;
                        de = juce::jmin (de, (double) w.getFrequenciaAgora());
                        ate = juce::jmax (ate, (double) w.getFrequenciaAgora());
                        if (feitas % (int) (0.5 * sr) < 64)
                        {
                            if (feitas > (int) (6.0 * sr))
                                anda.push_back (std::log2 (ate / de));
                            de = 1.0e9;
                            ate = 0.0;
                        }
                    });
                    const double m = testeOitava::mediana (anda);
                    txt << (db > 0 ? "+" : "") << juce::String (db, 0) << " dB: " << juce::String (m, 2) << " oitavas; ";
                    menor = juce::jmin (menor, m);
                    maior = juce::jmax (maior, m);
                }
            std::printf ("      Auto-wah, o que o filtro anda por nota: guitarra a %s\n", txt.toRawUTF8());
            verifica (menor > 0.8 && maior < 1.15 * menor, "auto-wah: o «uá» é o mesmo com uma guitarra fraca ou forte (-12 a +12 dB)");
            // Um boost de 12 dB antes do pedal que entra e sai de 2 em 2 s (a mudar de patch): 0,3 s depois de cada troca, o
            // filtro anda como sem ele.
            {
                auto segue = [&] (bool boost)
                {
                    A w;
                    w.prepare (sr);
                    std::vector<double> hz;
                    Vec x = notas;
                    int feitas = 0;
                    emBlocos (x, 64, [&] (float* d, int n)
                    {
                        w.ouveGuitarra (d, n);
                        const float g = boost && (feitas / (int) (2.0 * sr)) % 2 == 1 ? 4.0f : 1.0f;
                        for (int i = 0; i < n; ++i)
                            d[i] *= g;
                        w.process (d, n, true, origem);
                        const double t = std::fmod (feitas / sr, 2.0);
                        if (feitas > (int) (6.0 * sr) && t > 0.3)
                            hz.push_back (w.getFrequenciaAgora());
                        feitas += n;
                    });
                    return hz;
                };
                const auto sem = segue (false), com = segue (true);
                double soma = 0.0, pior = 0.0;
                for (size_t i = 0; i < sem.size() && i < com.size(); ++i)
                {
                    const double o = std::abs (std::log2 (com[i] / sem[i]));
                    soma += o;
                    pior = juce::jmax (pior, o);
                }
                soma /= (double) juce::jmax ((size_t) 1, sem.size());
                std::printf ("      Auto-wah com um boost de 12 dB a entrar e a sair antes dele: o filtro desvia-se %.2f oitavas (no pior ponto %.2f)\n", soma, pior);
                verifica (soma < 0.15 && pior < 0.8, "auto-wah: um boost antes, a mudar de patch, não prende o filtro");
            }
        }
        verifica (igual, "auto-wah: desligado não mexe no som");
        verifica (std::abs (hzSilencio - origem.baseHz) < 1.0f && hzForte > 0.8f * topo && hzFraco < 0.5f * hzForte
                  && std::abs (hzForteDesce - origem.baseHz) < 0.25f * origem.baseHz,
                  "auto-wah: a frequência fica na base em silêncio, sobe com a palhetada até perto do topo e, a descer, desce até à base");
        verifica (cForte > 2.0 * cFraco, "auto-wah: um ruído forte sai muito mais agudo do que um fraco (o filtro abre)");
        verifica (acimaPB < 0.01 * acimaDireto, "auto-wah: o passa-baixo tira os agudos acima de 6 kHz (mais de 20 dB)");
        verifica (std::abs (volBP) <= 1.0 && std::abs (volLP) <= 1.0 && std::abs (volQ) <= 1.5 && std::abs (volSens) <= 1.5,
                  "auto-wah: o volume ligado fica a ±1 dB do desligado nos dois tipos (±1,5 com Q 9 ou a sensibilidade toda)");
        verifica (dobraW < 6.0 && estalosW < 6.0, "auto-wah: ligar, desligar e trocar de tipo a tocar, e a frase, sem estalos");
        verifica (semNaN, "auto-wah: ruído ±1 com Q 9: sem NaN nem a rebentar");
        verificaTempo (cpuLigado < 3.0 && cpuDesligado < 0.05 * cpuLigado, "auto-wah: menos de 3 % de um bloco; desligado não gasta nada");
    }

    // ================= Pitch =================
    {
        using P = fx::PitchShifter;
        auto corre = [&] (Vec x, bool on, float semi, float cents, float mix)
        {
            P p;
            p.prepare (sr);
            emBlocos (x, bloco, [&] (float* d, int n) { p.process (d, n, on, semi, cents, mix); });
            return x;
        };
        const bool igual = corre (fraseX, false, 12.0f, 0.0f, 0.5f) == fraseX;

        // Nota solta (dente de serra que morre, como nas medidas do Octaver): só a voz. A impureza
        // (energia fora dos harmónicos da nota certa), o ataque e a recaída, e os estalos a mais.
        const int intervalos[] = { -24, -12, -7, -5, 3, 5, 7, 12, 24 };
        const double notas[] = { 110.0, 196.0, 329.6 };
        double piorImp = -200.0, piorImp24 = -200.0, piorAtaque = 0.0, piorRecai = 0.0, piorEstalos = -99.0;
        juce::String linha;
        for (int st : intervalos)
        {
            double imp = -200.0, at = 0.0, rec = 0.0, est = -99.0;
            for (double f : notas)
            {
                const auto s = testeOitava::dedilhada (sr, { f }, 1.6);
                const auto y = corre (s.x, true, (float) st, 0.0f, 1.0f);
                const double alvo = f * std::pow (2.0, st / 12.0);
                imp = juce::jmax (imp, testeOitava::impureza (y, s.inicio, sr, { alvo }));
                const auto a = testeOitava::ataque (y, s.inicio, sr);
                at = juce::jmax (at, a.ms);
                rec = juce::jmin (rec, a.recai);
                est = juce::jmax (est, testeOitava::estalosAMais (y, s.x, s.inicio + (int) (0.05 * sr), s.inicio + (int) (1.5 * sr), sr));
            }
            linha << (st > 0 ? "+" : "") << st << ": " << juce::String (imp, 1) << " dB, " << juce::String (at, 1) << " ms, "
                  << juce::String (rec, 1) << " dB, " << juce::String (est, 1) << " dB; ";
            (std::abs (st) == 24 ? piorImp24 : piorImp) = juce::jmax (std::abs (st) == 24 ? piorImp24 : piorImp, imp);
            piorAtaque = juce::jmax (piorAtaque, at);
            if (std::abs (st) < 24)
            {
                piorRecai = juce::jmin (piorRecai, rec);
                piorEstalos = juce::jmax (piorEstalos, est);
            }
        }
        std::printf ("      Pitch (impureza, ataque, recaída, estalos a mais; pior de 110/196/330 Hz): %s\n", linha.toRawUTF8());

        // A nota certa: um seno de 220 Hz com +7 sai a 329,6 Hz; com +10 cents (o "detune") sai a
        // 221,27 Hz, e com -10 a 218,7 Hz (pelas passagens por zero, de 0,5 s a 2 s).
        const int de = (int) (0.5 * sr), ate = (int) (2.0 * sr);
        const double f7 = frequencia (corre (seno (sr, 220.0, 2.0, 0.3f), true, 7.0f, 0.0f, 1.0f), de, ate, sr);
        const double fMais = frequencia (corre (seno (sr, 220.0, 2.0, 0.3f), true, 0.0f, 10.0f, 1.0f), de, ate, sr);
        const double fMenos = frequencia (corre (seno (sr, 220.0, 2.0, 0.3f), true, 0.0f, -10.0f, 1.0f), de, ate, sr);
        const double certo7 = 220.0 * std::pow (2.0, 7.0 / 12.0), certoMais = 220.0 * std::pow (2.0, 10.0 / 1200.0),
                     certoMenos = 220.0 * std::pow (2.0, -10.0 / 1200.0);

        // A latência da voz: o atraso de um seno de 1 kHz a 0 semitons e 0 cents (a voz sem salto),
        // e o tempo até o ataque chegar (já medido acima).
        Vec imp1 ((size_t) sr, 0.0f);
        imp1[(size_t) (0.1 * sr)] = 1.0f;
        const auto yImp = corre (imp1, true, 0.0f, 0.0f, 1.0f);
        int picoEm = 0;
        for (size_t i = 0; i < yImp.size(); ++i)
            if (std::abs (yImp[i]) > std::abs (yImp[(size_t) picoEm]))
                picoEm = (int) i;
        const double latenciaMs = 1000.0 * (picoEm - (int) (0.1 * sr)) / sr;

        // Volume (os valores de origem, a voz sozinha a -12 e +7), sem NaN e o CPU.
        const double volOrigem = volume (corre (fraseX, true, 12.0f, 0.0f, 0.5f), sr) - volDireto;
        const double volBaixo = volume (corre (fraseX, true, -12.0f, 0.0f, 1.0f), sr) - volDireto;
        const double volQuinta = volume (corre (fraseX, true, 7.0f, 0.0f, 1.0f), sr) - volDireto;
        // Ligar, desligar e mudar de intervalo a tocar (v1.08): uma nota sem agudos (110 Hz e dois harmónicos), só a voz; o que
        // aparecer acima de 3 kHz são estalos. (Com o dente de serra de antes, os degraus da própria nota escondiam-nos.)
        Vec limpa ((size_t) (3.4 * sr), 0.0f);
        for (size_t i = (size_t) (0.2 * sr); i < limpa.size(); ++i)
        {
            const double t = (double) i / sr - 0.2, w = juce::MathConstants<double>::twoPi * 110.0 * t;
            limpa[i] = (float) (0.25 * (std::sin (w) + 0.5 * std::sin (2.0 * w) + 0.25 * std::sin (3.0 * w)) * juce::jmin (1.0, t / 0.02));
        }
        double estalosLiga = -200.0;
        for (int desvio : { 0, 33, 51, 111 })
        {
            Vec y = limpa;
            P p;
            p.prepare (sr);
            int b = desvio;
            emBlocos (y, bloco, [&] (float* d, int n)
            {
                p.process (d, n, (b / 70) % 2 == 0, (float) ((b / 20) % 3) * 5.0f, 0.0f, 1.0f);   // liga, desliga e muda de intervalo
                ++b;
            });
            const auto h = testeOitava::passaAlto (y, sr, 3000.0);
            for (size_t i = (size_t) (0.35 * sr); i < h.size(); ++i)
                estalosLiga = juce::jmax (estalosLiga, 20.0 * std::log10 (std::abs ((double) h[i]) + 1.0e-10));
        }
        const auto ext = corre (ruido (sr, 2.0, 1.0f, 5), true, 24.0f, 50.0f, 1.0f);
        const auto ext2 = corre (ruido (sr, 2.0, 1.0f, 5), true, -24.0f, -50.0f, 1.0f);
        const bool semNaN = finitos (ext) && finitos (ext2) && pico (ext) < 4.0f && pico (ext2) < 4.0f;

        Vec cpu = frase (sr);
        cpu.insert (cpu.end(), fraseX.begin(), fraseX.end());
        P pc;
        pc.prepare (sr);
        auto cpuDe = [&] (bool on)
        {
            return tempo ([&] { emBlocos (cpu, bloco, [&] (float* d, int n) { pc.process (d, n, on, 7.0f, 0.0f, 0.5f); }); })
                   / (cpu.size() / (double) bloco) / orcamento * 100.0;
        };
        const double cpuLigado = cpuDe (true);
        cpuDe (false);
        const double cpuDesligado = cpuDe (false);

        std::printf ("      Pitch: +7 de 220 Hz -> %.2f Hz (certo %.2f); +10 cents -> %.2f (%.2f); -10 cents -> %.2f (%.2f); "
                     "atraso da voz sem salto %.1f ms\n", f7, certo7, fMais, certoMais, fMenos, certoMenos, latenciaMs);
        std::printf ("      Pitch volume (dB contra o direto): origem (+12, 50 %%) %+.2f, só a voz -12 %+.2f, +7 %+.2f; "
                     "estalos a ligar/mudar %.1f dBFS; CPU %.3f %% (desligado %.4f %%)\n",
                     volOrigem, volBaixo, volQuinta, estalosLiga, cpuLigado, cpuDesligado);
        verifica (igual, "pitch: desligado não mexe no som");
        verifica (piorImp < -18.0 && piorImp24 < -10.0,
                  "pitch: notas soltas de -12 a +12 semitons ficam limpas (impureza abaixo de -18 dB; -10 dB a ±24)");
        // v1.08: acordes. Um Mi e um Ré abertos e uma quinta grave: o que fica fora dos harmónicos das notas certas.
        {
            const std::vector<std::vector<double>> acordes { { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 }, { 146.83, 220.0, 293.66, 369.99 }, { 82.41, 123.47, 164.81 } };
            double pior = -200.0;
            juce::String txt;
            for (int st : { -12, -5, -1, 5, 7, 12 })
            {
                double p = -200.0;
                for (const auto& ac : acordes)
                {
                    const auto s = testeOitava::dedilhada (sr, ac, 1.6);
                    std::vector<double> alvos;
                    for (double f : ac)
                        alvos.push_back (f * std::pow (2.0, st / 12.0));
                    p = juce::jmax (p, testeOitava::impureza (corre (s.x, true, (float) st, 0.0f, 1.0f), s.inicio, sr, alvos));
                }
                txt << (st > 0 ? "+" : "") << st << ": " << juce::String (p, 1) << " dB; ";
                pior = juce::jmax (pior, p);
            }
            std::printf ("      Pitch com acordes (impureza, o pior de três): %s\n", txt.toRawUTF8());
            verifica (pior < -18.0, "pitch: os acordes também saem limpos (impureza abaixo de -18 dB, de -12 a +12)");
        }
        // Os menores (e um com a sétima) só se repetem ao fim de ~90 ms: é a VozDoAcorde que os toca, depois do ataque. Cada um com três fases à
        // sorte, porque uma só engana. E uma nota solta nunca lá chega.
        {
            struct { const char* nome; std::vector<double> f; } const acordes[] {
                { "Mi m", { 82.41, 123.47, 164.81, 196.0, 246.94, 329.63 } }, { "Lá m", { 110.0, 164.81, 220.0, 261.63, 329.63 } },
                { "Ré m", { 146.83, 220.0, 293.66, 349.23 } }, { "Sol", { 98.0, 123.47, 146.83, 196.0, 246.94, 392.0 } }, { "Lá 7", { 110.0, 164.81, 196.0, 277.18, 329.63 } } };
            double pior = -200.0;
            juce::String txt;
            for (const auto& ac : acordes)
            {
                txt << juce::String::fromUTF8 (ac.nome) << " ";
                for (int st : { -12, 7, 12 })
                {
                    double media = 0.0;
                    for (int semente = 1; semente <= 3; ++semente)
                    {
                        std::mt19937 fases ((unsigned) semente);
                        const auto s = testeOitava::dedilhada (sr, ac.f, 1.6, 0.6, 0.3, 0.4, &fases);
                        std::vector<double> alvos;
                        for (double f : ac.f)
                            alvos.push_back (f * std::pow (2.0, st / 12.0));
                        media += testeOitava::impureza (corre (s.x, true, (float) st, 0.0f, 1.0f), s.inicio, sr, alvos) / 3.0;
                    }
                    txt << juce::String (media, 1) << " ";
                    pior = juce::jmax (pior, media);
                }
            }
            std::printf ("      Pitch com acordes menores (impureza a -12, +7 e +12): %s\n", txt.toRawUTF8());
            verifica (pior < -13.0, "pitch: os acordes menores também saem limpos (impureza abaixo de -13 dB)");

            double parte = 0.0, parteAcorde = 1.0, maisLonga = 0.0, maisLongaNota = 0.0;
            for (double f : { 82.41, 110.0, 164.81, 220.0, 329.63, 659.26, 0.0 })   // 0: o Lá menor
                for (double razao : { 0.5, 1.5, 2.0 })
                {
                    std::mt19937 fases (2);
                    const auto s = f > 0.0 ? testeOitava::dedilhada (sr, { f }, 1.6) : testeOitava::dedilhada (sr, acordes[1].f, 1.6, 0.6, 0.3, 0.4, &fases);
                    fx::LeituraAcordes l;
                    l.prepare (sr, razao);
                    float maior = 0.0f;
                    for (size_t i = 0; i < s.x.size(); i += 64)
                    {
                        const auto t0 = juce::Time::getHighResolutionTicks();
                        for (size_t j = i; j < juce::jmin (i + 64, s.x.size()); ++j)
                            l.process (s.x[j]);
                        auto& longa = f == 0.0 ? maisLonga : maisLongaNota;
                        longa = juce::jmax (longa, 1000.0 * juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0));
                        maior = juce::jmax (maior, l.parteDoAcorde());
                    }
                    if (f > 0.0)
                        parte = juce::jmax (parte, (double) maior);
                    else
                        parteAcorde = juce::jmin (parteAcorde, (double) maior);
                }
            std::printf ("      Pitch, a voz do acorde: nas notas soltas %.2f, no Lá menor %.2f; o bloco de 64 mais demorado: %.2f ms (numa nota, %.2f)\n", parte, parteAcorde, maisLonga, maisLongaNota);
            verifica (parte <= 0.0 && parteAcorde > 0.99, "pitch: as notas soltas ficam na leitura rápida, e os acordes menores passam para a voz do acorde");
        }
        verifica (std::abs (f7 - certo7) < 0.5 && std::abs (fMais - certoMais) < 0.15 && std::abs (fMenos - certoMenos) < 0.15,
                  "pitch: a nota sai certa (+7 semitons, e ±10 cents na afinação fina)");
        // v0.95: a 2.ª voz (harmonizador). Um seno de 220 Hz com +7 e +12: sai o 329,6 e o 440 Hz, a potência fica
        // como a de uma voz só, e ligar/desligar a 2.ª voz a tocar não estala.
        {
            auto corre2 = [&] (Vec x, bool v2, float semi2, float semi, float mix)
            {
                P p;
                p.prepare (sr);
                p.segundaVoz (v2, semi2);
                emBlocos (x, bloco, [&] (float* d, int n) { p.process (d, n, true, semi, 0.0f, mix); });
                return x;
            };
            auto energiaEm = [&] (const Vec& v, double hz, double t0, double t1)
            {
                const double w = juce::MathConstants<double>::twoPi * hz / sr;
                double re = 0.0, im = 0.0;
                for (size_t i = (size_t) (t0 * sr); i < (size_t) (t1 * sr) && i < v.size(); ++i)
                {
                    re += v[i] * std::cos (w * (double) i);
                    im += v[i] * std::sin (w * (double) i);
                }
                return 10.0 * std::log10 (re * re + im * im + 1.0e-30);
            };
            const auto duas = corre2 (seno (sr, 220.0, 2.0, 0.3f), true, 12.0f, 7.0f, 1.0f);
            const auto uma = corre2 (seno (sr, 220.0, 2.0, 0.3f), false, 12.0f, 7.0f, 1.0f);
            const double e7 = energiaEm (duas, 329.63, 0.8, 1.8), e12 = energiaEm (duas, 440.0, 0.8, 1.8), eFora = energiaEm (duas, 280.0, 0.8, 1.8);
            const double e7so = energiaEm (uma, 329.63, 0.8, 1.8), e12so = energiaEm (uma, 440.0, 0.8, 1.8);
            const double volDuas = volume (corre2 (fraseX, true, 12.0f, 7.0f, 0.5f), sr), volUma = volume (corre2 (fraseX, false, 12.0f, 7.0f, 0.5f), sr);
            // Ligar a 2.ª voz a tocar (a meio de uma dedilhada) contra tê-la sempre ligada.
            const auto sx2 = testeOitava::dedilhada (sr, { 110.0 }, 3.0, 0.2).x;
            Vec sy2 = sx2;
            {
                P p;
                p.prepare (sr);
                int b = 0;
                emBlocos (sy2, bloco, [&] (float* d, int n) { p.segundaVoz ((b / 70) % 2 == 0, 12.0f); p.process (d, n, true, 5.0f, 0.0f, 0.5f); ++b; });
            }
            const double estalos2 = testeOitava::estalosAMais (sy2, corre2 (sx2, true, 12.0f, 5.0f, 0.5f), (int) (0.35 * sr), (int) (3.2 * sr), sr);
            std::printf ("      Pitch 2.ª voz (+7 e +12 de 220 Hz): 329,6 Hz %+.1f dB, 440 Hz %+.1f dB, 280 Hz (fora) %+.1f dB; com uma voz só 329,6 %+.1f dB e 440 %+.1f dB; "
                         "volume %+.2f dB contra uma voz; estalos ao ligar/desligar %+.1f dB\n", e7, e12, eFora, e7so, e12so, volDuas - volUma, estalos2);
            verifica (e7 > eFora + 25.0 && e12 > eFora + 25.0 && std::abs (e7 - e12) < 3.0 && e12so < e12 - 20.0 && e7so > e7 - 1.0 + 0.0 - 3.0,
                      "pitch: a 2.ª voz toca a outra nota ao mesmo tempo (as duas bem acima do resto, por igual) e desligada não deixa nada");
            verifica (std::abs (volDuas - volUma) < 1.5 && finitos (duas), "pitch: com duas vozes o volume fica a ±1,5 dB do de uma voz");
            verifica (estalos2 < 13.0, "pitch: ligar e desligar a 2.ª voz a tocar não estala");
        }
        verifica (piorAtaque < 25.0 && latenciaMs < 20.0, "pitch: a voz chega em menos de 25 ms e o atraso dela fica abaixo de 20 ms");
        // (A recaída das vozes acima é a do Octaver Moderno: nos primeiros ~15 ms de uma nota a
        // seguir ao silêncio a leitura ainda não tem um período de história para trás. Por ouvir.)
        verifica (piorRecai > -20.0 && piorEstalos < 13.0,
                  "pitch: sem buracos fundos (recaída acima de -20 dB) nem estalos nos saltos (menos de 13 dB a mais, até ±12)");
        verifica (std::abs (volOrigem) <= 1.0 && std::abs (volBaixo) <= 1.0 && std::abs (volQuinta) <= 1.0,
                  "pitch: o volume ligado fica a ±1 dB do desligado (mistura de origem e só a voz)");
        verifica (estalosLiga < -56.0, "pitch: ligar, desligar e mudar de intervalo a tocar não estala");
        verifica (semNaN, "pitch: ruído ±1 a +24 e -24 semitons: sem NaN nem a rebentar");
        verificaTempo (cpuLigado < 5.0 && cpuDesligado < 0.05 * cpuLigado, "pitch: menos de 5 % de um bloco; desligado não gasta nada");
    }

    // ================= Slicer =================
    {
        using S = fx::Slicer;
        // 120 BPM, 1/8: passos de 0,25 s (4 por segundo).
        auto corre = [&] (Vec x, bool on, double passoHz, int padrao, float depth, float suave)
        {
            S s;
            s.prepare (sr);
            emBlocos (x, bloco, [&] (float* d, int n) { s.process (d, nullptr, n, on, passoHz, padrao, depth, suave); });
            return x;
        };
        const bool igual = corre (fraseX, false, 4.0, 0, 1.0f, 3.0f) == fraseX;

        // O padrão: com uma entrada constante, o ganho a meio de cada passo é o do padrão (o acerto
        // de volume nos que soam, 0 nos que calam), em todos os padrões; a meia profundidade os
        // calados ficam a metade.
        bool padroes = true;
        juce::String desenho;
        for (int p = 0; p < S::numPadroes; ++p)
        {
            const auto y = corre (Vec ((size_t) (sr * 4.2), 0.5f), true, 4.0, p, 1.0f, 3.0f);
            const float g = S::ganhoMedio (p, 1.0f);
            for (int passo = 0; passo < 16; ++passo)
            {
                const float v = y[(size_t) ((passo + 0.5) * 0.25 * sr)] / 0.5f;
                const bool soa = S::padrao (p)[passo] == 'x';
                padroes = padroes && std::abs (v - (soa ? g : 0.0f)) < 0.01f;
                if (p == 1)
                    desenho << (v > 0.5f ? "x" : ".");
            }
        }
        const auto meia = corre (Vec ((size_t) (sr * 1.0), 0.5f), true, 4.0, 0, 0.5f, 3.0f);
        const float g05 = S::ganhoMedio (0, 0.5f);
        const bool meiaCerta = std::abs (meia[(size_t) (0.375 * sr)] / 0.5f - 0.5f * g05) < 0.01f;

        // As rampas: com a Suavidade a 3 ms, o ganho nunca muda mais do que uma rampa de cosseno de
        // 3 ms deixa (π/2 / 144 amostras x o acerto); com 0,5 ms, os cortes continuam sem saltos.
        const auto r3 = corre (Vec ((size_t) (sr * 2.0), 1.0f), true, 8.0, 0, 1.0f, 3.0f);
        const auto r05 = corre (Vec ((size_t) (sr * 2.0), 1.0f), true, 8.0, 0, 1.0f, 0.5f);
        auto maiorPasso = [] (const Vec& y) { double m = 0.0; for (size_t i = 1; i < y.size(); ++i) m = juce::jmax (m, (double) std::abs (y[i] - y[i - 1])); return m; };
        const double limite3 = 1.02 * juce::MathConstants<double>::halfPi / (0.003 * sr) * S::ganhoMedio (0, 1.0f);
        const double limite05 = 1.02 * juce::MathConstants<double>::halfPi / (0.0005 * sr) * S::ganhoMedio (0, 1.0f);
        const double passo3 = maiorPasso (r3), passo05 = maiorPasso (r05);

        // Volume com cada padrão (a 1/8 a 120 BPM), e a meia profundidade.
        double piorVol = 0.0;
        juce::String vols;
        for (int p = 0; p < S::numPadroes; ++p)
        {
            const double v = volume (corre (fraseX, true, 4.0, p, 1.0f, 3.0f), sr) - volDireto;
            vols << juce::String (v, 2) << " ";
            if (std::abs (v) > std::abs (piorVol))
                piorVol = v;
        }
        const double volMeia = volume (corre (fraseX, true, 4.0, 0, 0.5f, 3.0f), sr) - volDireto;
        const auto ext = corre (ruido (sr, 1.0, 1.0f, 6), true, 50.0, 5, 1.0f, 0.5f);
        const bool semNaN = finitos (ext);

        Vec cpu = ruido (sr, 10.0, 0.2f, 3), cpuL (cpu.size(), 0.1f);
        S sc;
        sc.prepare (sr);
        auto cpuDe = [&] (bool on)
        {
            return tempo ([&]
            {
                for (size_t pos = 0; pos < cpu.size(); pos += (size_t) bloco)
                    sc.process (cpu.data() + pos, cpuL.data() + pos, (int) juce::jmin ((size_t) bloco, cpu.size() - pos), on, 4.0, 2, 1.0f, 3.0f);
            }) / (cpu.size() / (double) bloco) / orcamento * 100.0;
        };
        const double cpuLigado = cpuDe (true);
        cpuDe (false);
        const double cpuDesligado = cpuDe (false);

        std::printf ("      Slicer: Galope à saída «%s»; maior passo do ganho %.4f (limite %.4f) com 3 ms, %.4f (%.4f) com 0,5 ms\n",
                     desenho.toRawUTF8(), passo3, limite3, passo05, limite05);
        std::printf ("      Slicer volume (dB contra o direto) por padrão: %s; meia profundidade %+.2f; CPU %.3f %% (desligado %.4f %%)\n",
                     vols.toRawUTF8(), volMeia, cpuLigado, cpuDesligado);
        // v1.08: uma nota depois de uma pausa, em 24 pontos diferentes do padrão. Os primeiros 80 ms dela contra os do som direto:
        // a recomeçar o padrão ouvem-se sempre; solto (como era), muitas caíam num passo calado.
        {
            auto conta = [&] (bool ouve, double& pior)
            {
                int perdidas = 0;
                pior = 99.0;
                for (int k = 0; k < 24; ++k)
                {
                    const double quando = 2.0 + k * 0.0437;
                    Vec x ((size_t) (3.6 * sr), 0.0f);
                    const auto nota = testeOitava::dedilhada (sr, { 146.8 }, 0.5, 0.6, 0.0, 0.3).x;
                    for (size_t i = 0; i < nota.size(); ++i)
                    {
                        x[i] += nota[i] * (i + 480 > nota.size() ? (float) (nota.size() - i) / 480.0f : 1.0f);
                        x[(size_t) (quando * sr) + i] += nota[i];
                    }
                    Vec y = x;
                    S s;
                    s.prepare (sr);
                    emBlocos (y, bloco, [&] (float* d, int n)
                    {
                        if (ouve)
                            s.ouveGuitarra (d, n, 0.115f);
                        s.process (d, nullptr, n, true, 4.0, 0, 1.0f, 3.0f);
                    });
                    double a = 0.0, b = 0.0;
                    for (size_t i = (size_t) (quando * sr); i < (size_t) ((quando + 0.08) * sr); ++i)
                    {
                        a += (double) y[i] * y[i];
                        b += (double) x[i] * x[i];
                    }
                    const double db = 10.0 * std::log10 (a / b + 1.0e-12);
                    pior = juce::jmin (pior, db);
                    perdidas += db < -6.0 ? 1 : 0;
                }
                return perdidas;
            };
            double piorOuve = 0.0, piorSolto = 0.0;
            const int ouve = conta (true, piorOuve), solto = conta (false, piorSolto);
            std::printf ("      Slicer, a 1.ª nota depois de uma pausa (24 pontos do padrão): a recomeçar, %d perdidas (a pior a %+.1f dB); solto, %d (%+.1f dB)\n",
                         ouve, piorOuve, solto, piorSolto);
            verifica (ouve == 0 && piorOuve > 0.0, "slicer: a primeira nota depois de uma pausa ouve-se sempre");
            // Preso ao compasso: o passo é o de fora em cada bloco, com um salto da música pelo meio.
            S s;
            s.prepare (sr);
            Vec um ((size_t) (4.0 * sr), 0.5f);
            bool certo = true;
            int feitas = 0;
            const float g = S::ganhoMedio (1, 1.0f);
            emBlocos (um, bloco, [&] (float* d, int n)
            {
                const double passo = feitas / sr * 4.0 + (feitas > (int) (2.0 * sr) ? 5.0 : 0.0);
                s.prende (passo);
                s.process (d, nullptr, n, true, 4.0, 1, 1.0f, 3.0f);
                const double dentro = passo - std::floor (passo);
                if (dentro > 0.3 && dentro < 0.7)
                    certo = certo && std::abs (d[0] / 0.5f - (S::padrao (1)[(int) passo % 16] == 'x' ? g : 0.0f)) < 0.01f;
                feitas += n;
            });
            verifica (certo, "slicer: preso ao compasso da DAW ou do metrónomo, o passo é sempre o da música");
        }
        verifica (igual, "slicer: desligado não mexe no som");
        verifica (padroes && meiaCerta, "slicer: a meio de cada passo o ganho é o do padrão, nos 6 padrões (e a meia profundidade, metade)");
        verifica (passo3 <= limite3 && passo05 <= limite05, "slicer: os cortes têm a rampa da Suavidade (sem saltos: sem estalos)");
        // (v1.13) Metade da compensação: a média fica até 3,5 dB abaixo do direto (era ±1 dB), para o ataque de cada nota, que desde a
        // v1.12 cai sempre num passo que soa, não sair 3 a 5 dB acima do som sem o pedal.
        verifica (piorVol <= 0.5 && piorVol >= -3.5 && std::abs (volMeia) <= 1.5, "slicer: o volume ligado fica entre -3,5 e +0,5 dB do desligado em todos os padrões");
        {
            float maior = 0.0f;
            for (int p = 0; p < S::numPadroes; ++p)
                maior = juce::jmax (maior, S::ganhoMedio (p, 1.0f));
            std::printf ("      Slicer: o ganho dos passos que soam vai até %+.1f dB (Alternado %+.1f dB)\n", 20.0f * std::log10 (maior), 20.0f * std::log10 (S::ganhoMedio (0, 1.0f)));
            verifica (maior < 1.42f && S::ganhoMedio (0, 1.0f) < 1.2f, "slicer (v1.13): os passos que soam não passam de +3 dB acima do som sem o pedal (+1,4 dB no Alternado)");
        }
        verifica (semNaN, "slicer: ruído ±1 a 50 passos por segundo: sem NaN");
        verificaTempo (cpuLigado < 2.0 && cpuDesligado < 0.05 * cpuLigado, "slicer: menos de 2 % de um bloco; desligado não gasta nada");
    }
    {
        // v0.96: Forma e Estéreo. Com uma entrada constante e o Alternado a 4 passos por segundo: no
        // Decaimento o início de um passo que soa fica bem acima do fim; no Crescendo ao contrário. O
        // volume de uma frase fica a ±1,5 dB do direto nas duas formas. Estéreo a 100 %: o 1.º passo
        // que soa vai para a direita e o 2.º para a esquerda; desligado, o lado fica a zero.
        using S = fx::Slicer;
        auto corre = [&] (Vec x, Vec* lado, int forma, float est)
        {
            S s;
            s.prepare (sr);
            for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
                s.process (x.data() + pos, lado != nullptr ? lado->data() + pos : nullptr, (int) juce::jmin ((size_t) bloco, x.size() - pos),
                           true, 4.0, 0, 1.0f, 3.0f, forma, est);
            return x;
        };
        const Vec um ((size_t) (sr * 2.0), 0.5f);
        auto inicioFim = [&] (const Vec& y, double& ini, double& fim)
        {
            // O 3.º passo (soa): 0,5 a 0,75 s; logo a seguir à rampa e mesmo antes do fim.
            ini = y[(size_t) ((0.5 + 0.012) * sr)];
            fim = y[(size_t) ((0.75 - 0.012) * sr)];
        };
        double di = 0, df = 0, ci = 0, cf = 0;
        inicioFim (corre (um, nullptr, S::decaimento, 0.0f), di, df);
        inicioFim (corre (um, nullptr, S::crescendo, 0.0f), ci, cf);
        const double volDec = volume (corre (fraseX, nullptr, S::decaimento, 0.0f), sr) - volDireto;
        const double volCre = volume (corre (fraseX, nullptr, S::crescendo, 0.0f), sr) - volDireto;

        Vec lado ((size_t) um.size(), 0.0f);
        const auto meio = corre (um, &lado, S::corte, 1.0f);
        auto lr = [&] (double t, float& l, float& r) { const size_t i = (size_t) (t * sr); l = meio[i] + lado[i]; r = meio[i] - lado[i]; };
        float l1, r1, l2, r2;
        lr (0.125, l1, r1);   // 1.º passo que soa (0 a 0,25 s)
        lr (0.625, l2, r2);   // 2.º passo que soa (0,5 a 0,75 s)
        Vec ladoZero ((size_t) um.size(), 0.0f);
        corre (um, &ladoZero, S::corte, 0.0f);
        bool ladoQuieto = true;
        for (const float v : ladoZero)
            ladoQuieto = ladoQuieto && v == 0.0f;
        bool finito = true;
        for (size_t i = 0; i < meio.size(); ++i)
            finito = finito && std::isfinite (meio[i]) && std::isfinite (lado[i]);
        std::printf ("      Slicer (v0.96): Decaimento início %.3f fim %.3f; Crescendo início %.3f fim %.3f; volume %+.2f / %+.2f dB; "
                     "Estéreo: 1.º passo L %.3f R %.3f, 2.º L %.3f R %.3f\n", di, df, ci, cf, volDec, volCre, l1, r1, l2, r2);
        verifica (di > 3.0 * df && cf > 3.0 * ci, "slicer (v0.96): o Decaimento morre ao longo do passo e o Crescendo nasce");
        verifica (volDec <= 0.5 && volDec >= -4.5 && volCre <= 0.5 && volCre >= -6.0, "slicer (v0.96; v1.13: metade da compensação): com as formas o volume fica até 6 dB abaixo do direto, nunca acima");
        verifica (r1 > 10.0f * std::abs (l1) && l2 > 10.0f * std::abs (r2) && ladoQuieto && finito,
                  "slicer (v0.96): no Estéreo os passos alternam entre a direita e a esquerda; a 0 não há lado");
    }

    // ================= No processador =================
    {
        // A tempo: com o metrónomo a 120 BPM, o Slicer a 1/4 abre e fecha de 0,5 em 0,5 s
        // (Alternado), e o Flanger a 1 compasso faz um ciclo em 2 s.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 0.0f);
        liga (p, "met_bpm", 120.0f);
        liga (p, "slicer_on", 1.0f);
        liga (p, "slicer_div", 0.0f);
        p.setPedalOrder (1, { "SLICER" });
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> di (1, (int) (3.0 * sr));
        for (int i = 0; i < di.getNumSamples(); ++i)
            di.setSample (0, i, 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * i / sr));
        const auto out = processaDI (p, di, bloco);
        // Os instantes em que o nível passa por metade (as subidas e as descidas).
        // (envolvente de ~4 ms, com histerese entre 30 % e 60 % do máximo)
        std::vector<float> env ((size_t) out.getNumSamples());
        float e = 0.0f, maxEnv = 1.0e-9f;
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            e += 0.005f * (std::abs (out.getSample (0, i)) - e);
            env[(size_t) i] = e;
            maxEnv = juce::jmax (maxEnv, e);
        }
        std::vector<double> cortes;
        bool alto = true;
        for (int i = (int) (0.05 * sr); i < out.getNumSamples(); ++i)
        {
            const bool agora = alto ? env[(size_t) i] > 0.3f * maxEnv : env[(size_t) i] > 0.6f * maxEnv;
            if (agora != alto)
                cortes.push_back (i / sr);
            alto = agora;
        }
        double piorIntervalo = 0.0;
        for (size_t k = 1; k < cortes.size(); ++k)
            piorIntervalo = juce::jmax (piorIntervalo, std::abs ((cortes[k] - cortes[k - 1]) - 0.5));
        std::printf ("      Slicer a 1/4 com o metrónomo a 120 BPM: %d cortes em 3 s, o pior intervalo afasta-se %.1f ms de 500 ms\n",
                     (int) cortes.size(), piorIntervalo * 1000.0);
        verifica (cortes.size() >= 4 && piorIntervalo < 0.015, "slicer: segue o andamento (1/4 a 120 BPM: um passo de 0,5 s)");
    }
    {
        // Os ids dos mosaicos na ordem do som: os novos no fim de cada cadeia, e trocam como os outros.
        BactoneProcessor p;
        const auto frente = p.getPedalOrder (0), loop = p.getPedalOrder (1);
        p.setPedalOrder (0, { "PITCH", "AUTO-WAH", "COMPRESSOR" });
        p.setPedalOrder (1, { "SLICER", "FLANGER" });
        // (v0.36: o Synth e o Arpeggiator na ordem, em frente; o Phaser e o Univibe no loop)
        const bool ok = frente.joinIntoString (",") == "COMPRESSOR,SINTETIZADOR,ARPEJO,OCTAVER,FUZZ,OVERDRIVE,PEDAL NAM,BOOST,AUTO-WAH,PITCH"
                        && loop.joinIntoString (",") == "PARAM EQ,PHASER,UNIVIBE,CHORUS,FLANGER,TREMOLO,SLICER"
                        && p.getPedalOrder (0).joinIntoString (",") == "PITCH,AUTO-WAH,COMPRESSOR,SINTETIZADOR,ARPEJO,OCTAVER,FUZZ,OVERDRIVE,PEDAL NAM,BOOST"
                        && p.getPedalOrder (1).joinIntoString (",") == "SLICER,FLANGER,PARAM EQ,PHASER,UNIVIBE,CHORUS,TREMOLO";
        verifica (ok, "pedais novos: estão na ordem de sempre (Auto-wah e Pitch em frente, Flanger e Slicer no loop) e mudam de ordem");
    }
    // ================= Tremolo: Modo (v0.97) =================
    {
        using T = fx::Tremolo;
        const int n = (int) (2.0 * sr);
        auto seno = [&] (double hz, float a) { std::vector<float> v ((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = a * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr); return v; };
        // Corre o tremolo em blocos; devolve o meio e o lado.
        auto corre = [&] (std::vector<float> m, std::vector<float> s, int modo, float depth, int trocaEm = -1, int modoDepois = 0)
        {
            T t; t.prepare (sr);
            for (int i = 0; i < n; i += bloco)
            {
                const int k = juce::jmin (bloco, n - i);
                t.process (m.data() + i, s.data() + i, k, true, 4.0f, depth, T::suave, (trocaEm >= 0 && i >= trocaEm) ? modoDepois : modo);
            }
            return std::make_pair (m, s);
        };
        // Envolvente (RMS em janelas de 25 ms) a partir de 0,2 s.
        auto envolvente = [&] (const std::vector<float>& v)
        {
            const int w = (int) (0.025 * sr);   // 11 ciclos do lá, 2,5 do de 100 Hz
            std::vector<double> e;
            for (int i = (int) (0.2 * sr); i + w <= n; i += w)
            {
                double a = 0; for (int j = 0; j < w; ++j) a += (double) v[(size_t) (i + j)] * v[(size_t) (i + j)];
                e.push_back (std::sqrt (a / w));
            }
            return e;
        };
        auto correlacao = [] (const std::vector<double>& a, const std::vector<double>& b)
        {
            double ma = 0, mb = 0; for (size_t i = 0; i < a.size(); ++i) { ma += a[i]; mb += b[i]; }
            ma /= (double) a.size(); mb /= (double) b.size();
            double sab = 0, saa = 0, sbb = 0;
            for (size_t i = 0; i < a.size(); ++i) { sab += (a[i] - ma) * (b[i] - mb); saa += (a[i] - ma) * (a[i] - ma); sbb += (b[i] - mb) * (b[i] - mb); }
            return sab / std::sqrt (saa * sbb + 1e-30);
        };
        auto potencia = [] (const std::vector<float>& v) { double a = 0; for (auto x : v) a += (double) x * x; return a / (double) v.size(); };
        const auto la = seno (440.0, 0.5f), zero = std::vector<float> ((size_t) n, 0.0f);

        // Normal: igual ao de sempre (sem o argumento do modo).
        auto m1 = la, s1 = la;
        { T t; t.prepare (sr); for (int i = 0; i < n; i += bloco) t.process (m1.data() + i, s1.data() + i, juce::jmin (bloco, n - i), true, 4.0f, 0.8f, T::suave); }
        const auto [mn, sn] = corre (la, la, T::normal, 0.8f);
        double difNormal = 0; for (int i = 0; i < n; ++i) difNormal = juce::jmax (difNormal, (double) std::abs (mn[(size_t) i] - m1[(size_t) i]) + std::abs (sn[(size_t) i] - s1[(size_t) i]));

        // Panorâmico com som mono: a esquerda e a direita em contrafase, o meio quase parado.
        const auto [mp, sp] = corre (la, zero, T::panoramico, 1.0f);
        std::vector<float> esq ((size_t) n), dir ((size_t) n);
        for (int i = 0; i < n; ++i) { esq[(size_t) i] = mp[(size_t) i] + sp[(size_t) i]; dir[(size_t) i] = mp[(size_t) i] - sp[(size_t) i]; }
        const double corLR = correlacao (envolvente (esq), envolvente (dir));
        const auto eMeio = envolvente (mp);
        const double meioMin = *std::min_element (eMeio.begin(), eMeio.end()), meioMax = *std::max_element (eMeio.begin(), eMeio.end());
        const auto [mnn, snn] = corre (la, zero, T::normal, 1.0f);
        const double volPan = 10.0 * std::log10 ((potencia (esq) + potencia (dir)) / (2.0 * potencia (mnn) + 1e-30));

        // Harmónico: os graves e os agudos sobem e descem ao contrário; sem profundidade, o som direto.
        const auto [mg, sg] = corre (seno (100.0, 0.5f), zero, T::harmonico, 1.0f);
        const auto [ma, sa] = corre (seno (3000.0, 0.5f), zero, T::harmonico, 1.0f);
        const double corGA = correlacao (envolvente (mg), envolvente (ma));
        const auto [md, sd] = corre (seno (1000.0, 0.5f), seno (300.0, 0.3f), T::harmonico, 0.0f);
        const auto ref1 = seno (1000.0, 0.5f), ref2 = seno (300.0, 0.3f);
        double difDireto = 0; for (int i = 0; i < n; ++i) difDireto = juce::jmax (difDireto, (double) std::abs (md[(size_t) i] - ref1[(size_t) i]) + std::abs (sd[(size_t) i] - ref2[(size_t) i]));

        // Trocar de modo a tocar: o maior salto da esquerda à volta da troca não passa o de o tremolo a tocar.
        const int troca = (int) (1.0 * sr) / bloco * bloco;
        auto saltoMax = [&] (const std::vector<float>& m, const std::vector<float>& s, int de, int ate)
        {
            double j = 0; for (int i = de + 1; i < ate; ++i) j = juce::jmax (j, (double) std::abs ((m[(size_t) i] + s[(size_t) i]) - (m[(size_t) i - 1] + s[(size_t) i - 1]))); return j;
        };
        const auto [mt, st] = corre (la, zero, T::normal, 1.0f, troca, T::harmonico);
        const double saltoTroca = saltoMax (mt, st, troca - 100, troca + (int) (0.05 * sr));
        const double saltoNormal = saltoMax (mt, st, (int) (0.3 * sr), troca - 100);

        std::printf ("      Tremolo Modo: Normal igual ao de sempre (dif. %.2g); Panorâmico corr. E/D %.2f, meio %.3f a %.3f, volume %+.2f dB;"
                     " Harmónico corr. graves/agudos %.2f, a zero %.2g do direto; salto na troca %.4f (a tocar %.4f)\n",
                     difNormal, corLR, meioMin, meioMax, volPan, corGA, difDireto, saltoTroca, saltoNormal);
        verifica (difNormal == 0.0, "tremolo: o modo Normal é o de sempre, amostra a amostra");
        verifica (corLR < -0.9 && meioMax - meioMin < 0.02 * meioMax && std::abs (volPan) <= 1.0,
                  "tremolo: Panorâmico põe a esquerda e a direita em contrafase, o meio não treme e o volume fica a ±1 dB");
        verifica (corGA < -0.9 && difDireto < 1e-4, "tremolo: Harmónico põe os graves e os agudos em contrafase e, sem profundidade, dá o som direto");
        verifica (saltoTroca <= 1.2 * saltoNormal, "tremolo: trocar de modo a tocar não estala");
    }

    // ================= Compressor: Filtro do detetor (v0.98) =================
    {
        using C = fx::Compressor;
        const int n = (int) (1.5 * sr);
        // Um mi grave forte (82 Hz) e um lá agudo mais baixo (880 Hz).
        std::vector<float> x ((size_t) n);
        for (int i = 0; i < n; ++i)
            x[(size_t) i] = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 82.0 * i / sr)
                            + 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 880.0 * i / sr);
        auto corre = [&] (float filtro, bool semArg)
        {
            auto y = x; C c; c.prepare (sr);
            for (int i = 0; i < n; i += bloco)
            {
                const int k = juce::jmin (bloco, n - i);
                if (semArg) c.process (y.data() + i, k, true, 8.0f, 5.0f);
                else        c.process (y.data() + i, k, true, 8.0f, 5.0f, C::defaultAttackMs, C::defaultReleaseMs, 1.0f, filtro);
            }
            return y;
        };
        // Amplitude de uma frequência no último meio segundo (Goertzel simples).
        auto amplitude = [&] (const std::vector<float>& v, double hz)
        {
            double re = 0, im = 0; const int de = n - (int) (0.5 * sr);
            for (int i = de; i < n; ++i) { const double w = juce::MathConstants<double>::twoPi * hz * i / sr; re += v[(size_t) i] * std::cos (w); im += v[(size_t) i] * std::sin (w); }
            return 2.0 * std::sqrt (re * re + im * im) / (n - de);
        };
        const auto antes = corre (20.0f, true), desligado = corre (20.0f, false), filtrado = corre (300.0f, false);
        double dif = 0; for (int i = 0; i < n; ++i) dif = juce::jmax (dif, (double) std::abs (antes[(size_t) i] - desligado[(size_t) i]));
        // A redução que o mi grave impõe ao lá: com o filtro a 300 Hz, o lá fica mais alto em relação à entrada.
        const double laSem = 20.0 * std::log10 (amplitude (desligado, 880.0) / 0.1), laCom = 20.0 * std::log10 (amplitude (filtrado, 880.0) / 0.1);
        // E o lá sozinho continua a ser comprimido com o filtro ligado.
        std::vector<float> so ((size_t) n);
        for (int i = 0; i < n; ++i) so[(size_t) i] = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 880.0 * i / sr);
        float reducaoSo = 0.0f;
        { C c; c.prepare (sr); for (int i = 0; i < n; i += bloco) { c.process (so.data() + i, juce::jmin (bloco, n - i), true, 8.0f, 5.0f, C::defaultAttackMs, C::defaultReleaseMs, 1.0f, 300.0f); reducaoSo = c.getGainReductionDb(); } }
        std::printf ("      Compressor Filtro: desligado igual ao de sempre (dif. %.2g); lá agudo com um mi grave forte %+.2f dB sem filtro, %+.2f dB com 300 Hz; lá sozinho com o filtro reduz %.1f dB\n",
                     dif, laSem, laCom, reducaoSo);
        verifica (dif == 0.0, "compressor: com o Filtro a 20 Hz o som é o de sempre, amostra a amostra");
        verifica (laCom - laSem > 3.0, "compressor: o Filtro tira os graves ao detetor (o mi grave deixa de baixar o lá agudo)");
        verifica (reducaoSo < -6.0f, "compressor: com o Filtro ligado as notas agudas continuam a ser comprimidas");
    }

    // ================= Auto-wah: Controlo LFO (v0.98) =================
    {
        using A = fx::AutoWah;
        const int n = (int) (2.0 * sr);
        std::vector<float> x ((size_t) n);
        for (int i = 0; i < n; ++i) x[(size_t) i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr);
        // Corre o pedal; guarda a frequência do filtro a cada bloco.
        auto corre = [&] (A::Ajustes a, std::vector<float>& hz, int trocaEm = -1)
        {
            auto y = x; A w; w.prepare (sr); hz.clear();
            for (int i = 0; i < n; i += bloco)
            {
                if (trocaEm >= 0 && i >= trocaEm) a.controlo = A::lfo;
                w.process (y.data() + i, juce::jmin (bloco, n - i), true, a);
                hz.push_back (w.getFrequenciaAgora());
            }
            return y;
        };
        std::vector<float> h1, h2, hl, ht;
        A::Ajustes base; base.lfoHz = 1.0f;
        A::Ajustes outro = base; outro.lfoHz = 7.0f;
        const auto p1 = corre (base, h1), p2 = corre (outro, h2);
        double dif = 0; for (int i = 0; i < n; ++i) dif = juce::jmax (dif, (double) std::abs (p1[(size_t) i] - p2[(size_t) i]));
        // Com o LFO a 2 Hz: o filtro vai da base ao topo do Alcance, 4 vezes em 2 s.
        A::Ajustes l = base; l.controlo = A::lfo; l.lfoHz = 2.0f;
        corre (l, hl);
        const float hMin = *std::min_element (hl.begin(), hl.end()), hMax = *std::max_element (hl.begin(), hl.end());
        const float meio = std::sqrt (base.baseHz * base.baseHz * std::exp2 (base.alcance));
        int subidas = 0; for (size_t k = 1; k < hl.size(); ++k) if (hl[k - 1] < meio && hl[k] >= meio) ++subidas;
        // Trocar da palhetada para o LFO a tocar: o maior salto da saída não passa o normal.
        const int troca = (int) (1.0 * sr) / bloco * bloco;
        const auto pt = corre (base, ht, troca);
        auto salto = [&] (int de, int ate) { double j = 0; for (int i = de + 1; i < ate; ++i) j = juce::jmax (j, (double) std::abs (pt[(size_t) i] - pt[(size_t) i - 1])); return j; };
        const double sTroca = salto (troca - 100, troca + (int) (0.06 * sr)), sAntes = salto ((int) (0.3 * sr), troca - 100);
        const double sDepois = salto (troca + (int) (0.06 * sr), n);
        std::printf ("      Auto-wah LFO: palhetada não muda com a Velocidade (dif. %.2g); LFO a 2 Hz de %.0f a %.0f Hz (base %.0f, topo %.0f), %d subidas em 2 s; salto na troca %.4f (antes %.4f, depois %.4f)\n",
                     dif, hMin, hMax, base.baseHz, base.baseHz * std::exp2 (base.alcance), subidas, sTroca, sAntes, sDepois);
        verifica (dif == 0.0, "auto-wah: com o Controlo na palhetada, o som é o de sempre (a Velocidade não mexe)");
        verifica (hMin < base.baseHz * 1.05f && hMax > base.baseHz * std::exp2 (base.alcance) * 0.95f && subidas >= 3 && subidas <= 5,
                  "auto-wah: com o LFO o filtro varre da base ao topo do Alcance, à Velocidade");
        verifica (sTroca <= 1.2 * juce::jmax (sAntes, sDepois), "auto-wah: trocar para o LFO a tocar não estala");
    }

}
