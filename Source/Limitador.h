#pragma once

#include <algorithm>
#include <cmath>

// (v1.16) O limitador de saída. Até à v1.15 a proteção era só um corte suave fixo acima de 0,9: um patch 1 dB alto de mais já saía
// com distorção a -37 dB, e 3 dB acima a -17 dB, com aliasing nas notas agudas (medido com um seno, 27/12/2026). Agora, antes do
// corte, o volume baixa quando o som fica acima do teto mais do que uns milissegundos: uma nota que se segura sai limpa, ao nível
// do teto. Os picos curtos (o ataque de uma palhetada) continuam a ser arredondados pelo corte, que é o que menos se ouve neles, e
// o volume não anda para baixo e para cima a cada palhetada.
//
// Sem olhar para a frente: não junta atraso. O nível que conta sobe com 4 ms (um pico de 1 ou 2 ms não chega ao teto), segura-se
// 25 ms (o período de uma nota grave cabe lá: o volume não treme dentro de cada ciclo) e desce com 250 ms. Abaixo do teto não mexe
// em nada: o som sai igual, amostra a amostra.
namespace fx
{
    class LimitadorSaida
    {
    public:
        static constexpr float teto = 0.89f;          // logo abaixo do joelho do corte (0,9)
        static constexpr double ataqueMs = 4.0, seguraMs = 25.0, largaMs = 250.0;
        static constexpr float quaseOPico = 0.98f, acima = 1.1f;

        void prepare (double sampleRate)
        {
            kAtaque = 1.0f - (float) std::exp (-1.0 / (ataqueMs * 0.001 * sampleRate));
            kLarga = (float) std::exp (-1.0 / (largaMs * 0.001 * sampleRate));
            amostrasSegura = (int) std::lround (seguraMs * 0.001 * sampleRate);
            reset();
        }

        void reset() { ganho = 1.0f; pico = 0.0f; segura = 0; }

        // O ganho de agora (1 = não está a mexer).
        float ganhoAtual() const { return ganho; }

        // Um ou dois canais (dir pode ser nullptr), com o mesmo ganho nos dois. Devolve se baixou o volume neste bloco.
        bool process (float* esq, float* dir, int n)
        {
            bool mexeu = false;
            for (int i = 0; i < n; ++i)
            {
                float a = std::abs (esq[i]);
                if (dir != nullptr)
                    a = std::max (a, std::abs (dir[i]));
                if (! std::isfinite (a))
                    a = 0.0f;   // (o corte a seguir trata do que não é número)
                if (a > pico)
                {
                    // O pico sobe aos poucos (não salta): um estalo ou o ataque de uma palhetada, com 1 ou 2 ms, não chega a baixar o
                    // volume (fica para o corte). O alvo um pouco acima do som faz com que chegue mesmo lá, sem nunca o passar.
                    pico = std::min (a, pico + kAtaque * (a * acima - pico));
                    segura = amostrasSegura;
                }
                else if (a >= pico * quaseOPico)
                    segura = amostrasSegura;   // um pico quase igual (o mesmo seno apanhado noutro ponto) segura sem mexer no ganho
                else if (segura > 0)
                    --segura;
                else
                {
                    pico = std::max (a, pico * kLarga);
                    if (pico < 1.0e-9f)
                        pico = 0.0f;
                }
                ganho = pico > teto ? teto / pico : 1.0f;
                if (ganho < 1.0f)
                {
                    esq[i] *= ganho;
                    if (dir != nullptr)
                        dir[i] *= ganho;
                    mexeu = true;
                }
            }
            return mexeu;
        }

    private:
        float kAtaque = 0.01f, kLarga = 0.999f, ganho = 1.0f, pico = 0.0f;
        int amostrasSegura = 1200, segura = 0;
    };
}
