#pragma once

// (v1.23) Os modos do Compressor: Ótico, FET, Clássico e Bandas. O Limpo é o fx::Compressor de sempre e não passa por aqui.
// Não são cópias de aparelhos: são as quatro famílias de compressor, cada uma com o que a faz soar como soa. As fontes estão em
// docs/dsp/10-compressor-v1.23.md.

#include "Pedais.h"

namespace fx
{
    class MotorCompressor
    {
    public:
        enum Modo { limpo = 0, otico = 1, fet = 2, classico = 3, bandas = 4, numModos = 5 };
        struct Botoes { float sustain = 5.0f, nivel = 5.0f, ataqueMs = 5.0f, libertacaoMs = 150.0f, mistura = 1.0f, filtroHz = 20.0f, racio = 0.0f; };

        void prepare (double sampleRate)
        {
            rate = sampleRate;
            bypass.prepare (sampleRate);
            for (auto* s : { &sustainNow, &misturaNow, &racioNow, &nivelNow })
                s->reset (sampleRate, 0.05);
            for (int b = 0; b < 3; ++b)
                picos[(size_t) b].janela = juce::jmax (1, juce::roundToInt ((b == 0 ? 0.0085 : b == 1 ? 0.004 : 0.002) * sampleRate));
            corte[0].poe (corteGraves, sampleRate);
            corte[1].poe (corteAgudos, sampleRate);
            compensa.poe (corteAgudos, sampleRate);
            dcCoef = (float) std::exp (-juce::MathConstants<double>::twoPi * 12.0 / sampleRate);
            agudosCoef = 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * 3000.0 / sampleRate);
            gravesCoef = 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * 90.0 / sampleRate);
            reset();
        }

        void reset()
        {
            for (auto& p : picos)
                p.agora = p.antes = 0.0f, p.conta = 0;
            for (auto& r : reducao)
                r = 0.0f;
            envDb.fill (-120.0f);
            armadilha = memoria = cansaco = dc = passaAgudos = passaGraves = hp1 = hp2 = 0.0f;
            for (auto& c : corte)
                c.limpa();
            compensa.limpa();
            novo = true;
        }

        bool isActive() const { return bypass.isActive(); }
        float getReducaoDb() const { return maior; }

        // A curva: abaixo do limiar nada, acima a razão, com um joelho de 'joelho' dB.
        static float curva (float nivelDb, float limiar, float racio, float joelho)
        {
            const float acima = nivelDb - limiar, m = 1.0f - 1.0f / racio;
            if (acima <= -0.5f * joelho)
                return 0.0f;
            if (acima >= 0.5f * joelho)
                return m * acima;
            const float k = acima + 0.5f * joelho;
            return m * k * k / (2.0f * joelho);
        }

        static float limiarDe (int modo, float s) { return -10.0f - 3.5f * s + (modo == classico ? -3.0f : 0.0f); }
        static float racioDe (int modo, float s, float fixo)
        {
            if (fixo > 1.0f)
                return fixo;
            return modo == otico ? 2.5f + 0.35f * s : modo == fet ? 4.0f + 0.8f * s : modo == classico ? 6.0f + 0.8f * s : 2.0f + 0.6f * s;
        }
        static float joelhoDe (int modo) { return modo == otico ? 14.0f : modo == fet ? 4.0f : 8.0f; }
        // O que se sobe para uma guitarra normal ficar ao mesmo volume (acertado com a guitarra sintética e a DI de referência).
        static float compensacaoDb (int modo, float s, float fixo)
        {
            const float acerto[numModos] { 0.0f, -0.4f, 0.4f, 0.6f, -0.5f };
            return curva (-20.5f, limiarDe (modo, s), racioDe (modo, s, fixo), joelhoDe (modo)) + acerto[modo];
        }

        void process (float* d, int n, bool on, int modo, const Botoes& b)
        {
            bypass.setOn (on);
            maior = 0.0f;
            if (! bypass.isActive())
            {
                novo = true;
                return;
            }
            if (novo)
            {
                reset();
                novo = false;
                sustainNow.setCurrentAndTargetValue (b.sustain);
                misturaNow.setCurrentAndTargetValue (b.mistura);
                racioNow.setCurrentAndTargetValue (b.racio > 1.0f ? b.racio : racioDe (modo, b.sustain, 0.0f));
                nivelNow.setCurrentAndTargetValue (nivelDe (b));
            }
            sustainNow.setTargetValue (juce::jlimit (0.0f, 10.0f, b.sustain));
            misturaNow.setTargetValue (juce::jlimit (0.0f, 1.0f, b.mistura));
            racioNow.setTargetValue (racioDe (modo, b.sustain, b.racio));
            nivelNow.setTargetValue (nivelDe (b));

            const float hg = std::tan (juce::MathConstants<float>::pi * juce::jlimit (20.0f, 1000.0f, b.filtroHz) / (float) rate);
            const float ha1 = 1.0f / (1.0f + hg * (hg + 1.41421356f)), ha2 = hg * ha1, ha3 = hg * ha2;
            const bool filtra = b.filtroHz > Compressor::filtroDesligado;

            // Os tempos: os botões à volta do que é natural em cada família (com os botões na origem, 5 e 150 ms).
            const float at = juce::jlimit (0.1f, 1000.0f, b.ataqueMs), li = juce::jlimit (1.0f, 5000.0f, b.libertacaoMs);
            const float sobe = coef (modo == otico ? 2.0f * at : modo == fet ? 0.06f * at : 1.6f * at);
            const float desce = coef (modo == fet ? 0.7f * li : modo == classico ? 2.4f * li : li);
            // O ótico: metade da redução larga-se em 60 ms; o resto é a armadilha a esvaziar.
            const float solta = coef (0.4f * li), enche = coef (900.0f), lembra = coef (4000.0f);
            const float passoDt = 1000.0f / (float) rate;
            const float cansa = coef (1200.0f);

            float s = sustainNow.getCurrentValue(), fixo = racioNow.getCurrentValue();
            float limiar = limiarDe (modo, s) + acertoDoPico, sobeGanho = ganho (compensacaoDb (modo, s, fixo));
            const float joelho = joelhoDe (modo);
            for (int i = 0; i < n; ++i)
            {
                const float x = d[i];
                if (sustainNow.isSmoothing() || racioNow.isSmoothing())
                {
                    s = sustainNow.getNextValue();
                    fixo = racioNow.getNextValue();
                    limiar = limiarDe (modo, s) + acertoDoPico;
                    sobeGanho = ganho (compensacaoDb (modo, s, fixo));
                }
                float det = x;
                if (filtra)
                {
                    const float v3 = x - hp2, v1 = ha1 * hp1 + ha2 * v3, v2 = hp2 + ha2 * hp1 + ha3 * v3;
                    hp1 = 2.0f * v1 - hp1;
                    hp2 = 2.0f * v2 - hp2;
                    det = x - 1.41421356f * v1 - v2;
                }
                float wet = 0.0f, seco = x;
                if (modo == bandas)
                {
                    // Três faixas (Linkwitz-Riley de 4.ª ordem: somadas dão o som inteiro, só com a fase rodada).
                    float baixo, resto, medio, alto;
                    corte[0].parte (x, baixo, resto);
                    corte[1].parte (resto, medio, alto);
                    baixo = compensa.roda (baixo);
                    seco = baixo + medio + alto;
                    const float faixa[3] { baixo, medio, alto };
                    float quer[3], total = 0.0f;
                    for (int f = 0; f < 3; ++f)
                    {
                        const float nivel = emDb (picos[(size_t) f].ouve (faixa[f])) + normal[f];
                        auto& e = envDb[(size_t) f];
                        e += (nivel > e ? sobe : desce) * (nivel - e);
                        e = juce::jmax (e, limiar - joelho);   // (a subir do silêncio, o ataque demorava muitas vezes o que diz o botão)
                        quer[f] = curva (e, limiar, fixo, joelho);
                        total += quer[f] / 3.0f;
                    }
                    // Um quarto é de todas: as faixas não se separam e o timbre não anda às voltas.
                    for (int f = 0; f < 3; ++f)
                    {
                        const float r = 0.75f * quer[f] + 0.25f * total;
                        wet += faixa[f] * ganho (-r);
                        maior = juce::jmin (maior, -r);
                    }
                    wet *= sobeGanho;
                }
                else
                {
                    const float nivel = emDb (picos[0].ouve (det));
                    float r = reducao[0];
                    if (modo == otico)
                    {
                        // A célula ótica: a luz sobe a redução devagar; ao apagar-se, metade larga-se logo e a outra fica presa na
                        // armadilha, que enche enquanto se comprime e esvazia em 0,5 a 5 s, conforme o tempo que esteve à luz.
                        const float luz = curva (nivel, limiar, fixo, joelho);
                        const float alvo = juce::jmax (luz, 0.5f * armadilha);
                        r += (alvo > r ? sobe : solta) * (alvo - r);
                        memoria += lembra * (luz - memoria);
                        const float esvazia = passoDt / (li / 150.0f * (500.0f + 4500.0f * juce::jmin (1.0f, memoria / 14.0f)));
                        armadilha += (luz > armadilha ? enche : juce::jmin (0.5f, esvazia)) * (luz - armadilha);
                    }
                    else
                    {
                        // Agarrado há muito tempo, o FET larga até três vezes mais devagar: apanha o pico sem bombear nas notas longas.
                        const float larga = modo == fet ? desce / (1.0f + 2.0f * juce::jmin (1.0f, cansaco / 12.0f)) : desce;
                        auto& e = envDb[0];
                        e += (nivel > e ? sobe : larga) * (nivel - e);
                        e = juce::jmax (e, limiar - joelho);
                        r = curva (e, limiar, fixo, joelho);
                        cansaco += cansa * (r - cansaco);
                    }
                    reducao[0] = r;
                    maior = juce::jmin (maior, -r);
                    wet = x * ganho (-r) * sobeGanho;
                    if (modo == otico)
                    {
                        // A válvula à saída: um pouco de 2.º harmónico.
                        const float q = wet * wet, par = 0.10f * q / (1.0f + q);
                        dc = par + dcCoef * (dc - par);
                        wet += par - dc;
                    }
                    else if (modo == fet)
                    {
                        // O transístor distorce mais quanto mais aperta (3.º harmónico).
                        const float k = 0.7f + 1.5f * juce::jmin (1.0f, r / 20.0f);
                        wet = std::tanh (k * wet) / k;
                    }
                    else
                    {
                        // O Clássico: o ataque da palheta passa e arredonda no amplificador do pedal; menos graves fundos e agudos mais macios.
                        constexpr float k = 1.5f;
                        wet = std::tanh (k * wet) / k;
                        passaAgudos += agudosCoef * (wet - passaAgudos);
                        wet = passaAgudos + 0.62f * (wet - passaAgudos);
                        passaGraves += gravesCoef * (wet - passaGraves);
                        wet -= 0.35f * passaGraves;
                    }
                }
                const float mx = misturaNow.getNextValue();
                wet = nivelNow.getNextValue() * (mx * wet) + (1.0f - mx) * seco;
                const float m = bypass.next();
                d[i] = x + m * (wet - x);
            }
        }

    private:
        static constexpr float acertoDoPico = 7.0f;   // (como no Compressor)
        static constexpr float corteGraves = 220.0f, corteAgudos = 1800.0f;
        // Quanto cada faixa de uma guitarra normal fica abaixo do som todo: soma-se, para as três chegarem ao limiar ao mesmo tempo.
        static constexpr float normal[3] { 11.0f, 2.0f, 17.0f };
        static float emDb (float v) { return 6.0205999f * std::log2 (juce::jmax (1.0e-6f, v)); }
        static float ganho (float db) { return std::exp2 (db * 0.16609640f); }
        float coef (float ms) const { return 1.0f - (float) std::exp (-1000.0 / (juce::jmax (0.005, (double) ms) * rate)); }
        static float nivelDe (const Botoes& b) { return ganho ((juce::jlimit (0.0f, 10.0f, b.nivel) - 5.0f) * Compressor::dbPorNivel); }

        struct Pico   // o maior de cada bocado, guardado no seguinte (meia onda da corda mais grave: o ganho não treme dentro da onda)
        {
            float agora = 0.0f, antes = 0.0f;
            int conta = 0, janela = 408;
            float ouve (float v)
            {
                agora = juce::jmax (agora, std::abs (v));
                const float r = juce::jmax (agora, antes);
                if (++conta >= janela)
                {
                    conta = 0;
                    antes = agora;
                    agora = 0.0f;
                }
                return r;
            }
        };
        struct Svf
        {
            float s1 = 0.0f, s2 = 0.0f;
            void corre (float x, float a1, float a2, float a3, float& bp, float& lp)
            {
                const float v3 = x - s2;
                bp = a1 * s1 + a2 * v3;
                lp = s2 + a2 * s1 + a3 * v3;
                s1 = 2.0f * bp - s1;
                s2 = 2.0f * lp - s2;
            }
        };
        struct Corte   // Linkwitz-Riley de 4.ª ordem
        {
            float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
            Svf um, baixo2, alto2;
            void poe (float hz, double sr)
            {
                const float g = (float) std::tan (juce::MathConstants<double>::pi * hz / sr);
                a1 = 1.0f / (1.0f + g * (g + 1.41421356f));
                a2 = g * a1;
                a3 = g * a2;
            }
            void limpa() { um = baixo2 = alto2 = {}; }
            void parte (float x, float& lp, float& hp)
            {
                float bp, l, b2, l2;
                um.corre (x, a1, a2, a3, bp, l);
                const float h = x - 1.41421356f * bp - l;
                baixo2.corre (l, a1, a2, a3, b2, lp);
                alto2.corre (h, a1, a2, a3, b2, l2);
                hp = h - 1.41421356f * b2 - l2;
            }
            float roda (float x)   // a fase que as outras duas faixas ganham no segundo corte
            {
                float bp, l;
                um.corre (x, a1, a2, a3, bp, l);
                return x - 2.0f * 1.41421356f * bp;
            }
        };

        double rate = 48000.0;
        Bypass bypass;
        juce::SmoothedValue<float> sustainNow, misturaNow, racioNow, nivelNow;
        std::array<Pico, 3> picos;
        std::array<float, 3> envDb { -120.0f, -120.0f, -120.0f }, reducao {};
        Corte corte[2], compensa;
        float armadilha = 0.0f, memoria = 0.0f, cansaco = 0.0f, dc = 0.0f, dcCoef = 0.0f, hp1 = 0.0f, hp2 = 0.0f;
        float passaAgudos = 0.0f, passaGraves = 0.0f, agudosCoef = 0.0f, gravesCoef = 0.0f, maior = 0.0f;
        bool novo = true;
    };

    // O Limpo e os modos, com uma passagem de 40 ms ao trocar. No Limpo, sem trocas, é o Compressor de sempre, amostra a amostra.
    class CompressorComModos
    {
    public:
        void prepare (double sampleRate, int maxBloco)
        {
            limpo.prepare (sampleRate);
            for (auto& m : motores)
                m.prepare (sampleRate);
            passo = (float) (1.0 / (0.04 * sampleRate));
            antigo.assign ((size_t) juce::jmax (1, maxBloco), 0.0f);
            qual = velho = modoAgora = modoVelho = 0;
            passa = 1.0f;
        }

        void process (float* d, int n, bool on, int modo, const MotorCompressor::Botoes& b)
        {
            while (n > (int) antigo.size())
            {
                process (d, (int) antigo.size(), on, modo, b);
                d += antigo.size();
                n -= (int) antigo.size();
            }
            modo = juce::jlimit (0, MotorCompressor::numModos - 1, modo);
            const bool parado = ! on && ! (qual == 0 ? soaLimpo : motores[qual - 1].isActive());
            if (modo != modoAgora && passa >= 1.0f)
            {
                velho = qual;
                modoVelho = modoAgora;
                modoAgora = modo;
                qual = modo == 0 ? 0 : velho == 1 ? 2 : 1;
                if (qual > 0)
                    motores[qual - 1].reset();
                else
                    limpo.reset();
                passa = parado ? 1.0f : 0.0f;
            }
            if (passa >= 1.0f)
            {
                corre (qual, modoAgora, d, n, on, b);
                return;
            }
            std::copy (d, d + n, antigo.begin());
            corre (qual, modoAgora, d, n, on, b);
            const float redNova = reducaoDb;
            corre (velho, modoVelho, antigo.data(), n, on, b);
            reducaoDb = redNova;
            for (int i = 0; i < n; ++i)
            {
                const float p = passa * passa * (3.0f - 2.0f * passa);
                d[i] = p * d[i] + (1.0f - p) * antigo[(size_t) i];
                passa = juce::jmin (1.0f, passa + passo);
            }
        }

        float getGainReductionDb() const { return vista.load(); }

    private:
        void corre (int q, int modo, float* d, int n, bool on, const MotorCompressor::Botoes& b)
        {
            if (q == 0)
            {
                limpo.process (d, n, on, b.sustain, b.nivel, b.ataqueMs, b.libertacaoMs, b.mistura, b.filtroHz, b.racio);
                reducaoDb = limpo.getGainReductionDb();
                soaLimpo = on;
            }
            else
            {
                motores[q - 1].process (d, n, on, modo, b);
                reducaoDb = motores[q - 1].getReducaoDb();
            }
            vista = reducaoDb;
        }

        Compressor limpo;
        MotorCompressor motores[2];
        std::vector<float> antigo;
        int qual = 0, velho = 0, modoAgora = 0, modoVelho = 0;
        float passa = 1.0f, passo = 0.001f, reducaoDb = 0.0f;
        bool soaLimpo = false;
        std::atomic<float> vista { 0.0f };
    };
}
