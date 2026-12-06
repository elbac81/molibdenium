#pragma once

#include <juce_dsp/juce_dsp.h>
#include <vector>
#include "Afinador.h"

// Os motores do modo Moderno do Octaver (o modo Clássico, o divisor dos pedais analógicos, está em
// Pedais.h). Cada um recebe a guitarra e devolve só a oitava; a mistura com o som direto é feita
// pelo Octaver.
namespace fx
{
    // Natural (notas soltas): a guitarra é lida a meia velocidade numa linha de atraso, o que a
    // põe uma oitava abaixo (como uma fita a meia velocidade). Como a leitura fica para trás,
    // de vez em quando salta um período inteiro da nota para a frente, com uma transição suave:
    // como o salto é de um período exato, a forma de onda encaixa e o corte não se ouve.
    // Com a razão 2 (oitava acima) é ao contrário: a leitura vai ao dobro da velocidade, apanha a
    // escrita e salta para trás um número inteiro de períodos (pelo menos 8 ms), acertado pela
    // correlação entre as duas leituras (WSOLA: W. Verhelst e M. Roelands, 1993). O Octaver só a
    // usa assim (o modo Moderno, oitava acima); a meia velocidade ficou para quem a quiser.
    // (Pitch shifting por linha de atraso com cortes síncronos com a nota: K. Lent, "An
    // efficient method for pitch shifting digitally sampled sounds", Computer Music Journal, 1989.)
    // Atraso: de ~2 ms a cerca de um período e meio da nota (13 ms no Mi grave); acima, ~6 a 9 ms.
    // v0.34: serve também o Pitch (qualquer razão, de 1/4 a 4, e a mudar a tocar com setRatio).
    // Abaixo de 1 o salto para a frente também se acerta pela correlação, e é de pelo menos 5 ms;
    // acima de 2 a transição encurta e o salto para trás cresce, para a leitura nunca apanhar a
    // escrita a meio de uma transição. Com a razão 2 as contas são as de antes.
    class NaturalOctave
    {
    public:
        void prepare (double sampleRate, double ratio = 0.5);
        void reset();
        // Muda a razão a tocar (sem saltos: a leitura continua onde estava, a outra velocidade).
        void setRatio (double r) { ratio = juce::jlimit (0.2, 4.5, r); }
        double getRatio() const { return ratio; }
        float process (float x);
        // Com a nota dada por quem chama (0: não se sabe), sem o detetor próprio (poupa o YIN
        // quando o Octaver já tem um).
        float process (float x, float hz);
        float getTrackedHz() const { return pitch.getHz(); }

    private:
        float read (double position) const;
        // sentido -1: o troço parecido está para trás (o salto da oitava acima); +1: para a frente.
        double melhorSalto (double de, double alvo, double margem, double comprimento, int sentido = -1) const;

        double rate = 48000.0, ratio = 0.5;
        tuner::LivePitch pitch;
        std::vector<float> ring;
        juce::int64 written = 0;
        int mask = 0, minDelay = 96;
        double readPos = 0.0, nextPos = 0.0;
        bool fading = false;
        int fadePos = 0, fadeLength = 1;
    };

    // Oitava abaixo do modo Moderno (v0.31): um divisor "limpo", monofónico, sem atraso de análise.
    //   1. Um filtro de estado variável (SVF, Zavalishin) sintonizado um pouco abaixo da nota que o
    //      detetor ouve (0,75 x) dá duas saídas em quadratura: a passa-banda e a passa-baixo, que
    //      está sempre 90 graus atrás da outra, em qualquer frequência. As duas juntas são o sinal
    //      analítico z = a + jb da fundamental, sem o atraso de um par de passa-tudo (Hilbert IIR,
    //      ~3 ms no Mi grave). Um passa-baixo e um passa-alto suaves à volta tiram os harmónicos.
    //   2. A fase de z divide-se por 2 diretamente: z x (z / |z|)^(-1/2), com o sinal trocado a
    //      cada passagem da fase por pi (a < 0 e b a mudar de sinal), onde a oitava passa por zero:
    //      o flip-flop dos pedais analógicos, mas sem degrau. Nunca se mede a frequência.
    //   3. O volume é o da guitarra, com uma porta para o ruído e pela confiança (a fundamental
    //      filtrada perto do volume da guitarra); a "Cor" arredonda
    //      ou endurece a onda (de quase seno a quase quadrada). A oitava só tem harmónicos ímpares
    //      de f/2 (troca de sinal a cada período da nota): nunca cai em cima dos do som direto, e
    //      a mistura não come a fundamental de nenhuma nota.
    //   4. As duas oitavas abaixo: a mesma divisão aplicada à oitava (complexa).
    // O detetor só sintoniza o filtro: o som nunca espera por ele. Com o filtro abaixo da nota (até
    // metade dela) a divisão continua certa; acima de ~1,6 x a nota daria a nota original. Por isso
    // o filtro fica a 0,75 x da nota e, sem nota (silêncio, ataque), fica onde estava.
    // O período da nota contado de subida em subida (como nos pedais analógicos): a guitarra
    // sem graves de ruído e com um passa-baixo de 2.ª ordem; um disparador de Schmitt arma abaixo
    // de -20 % da envolvente e a passagem seguinte por zero, a subir, marca um período. Só vale
    // quando dois períodos seguidos concordam (5 %). Dá a nota em 2 a 3 períodos (o YIN do
    // LivePitch precisa de ~30 ms), mas engana-se mais (um 2.º harmónico forte dá o dobro).
    class PeriodoRapido
    {
    public:
        void prepare (double sampleRate);
        void reset();
        void push (float x);
        float getHz() const { return hz; }   // 0: não sabe (silêncio, ou períodos que não concordam)

    private:
        double rate = 48000.0;
        float hpState = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f, lp1 = 0.0f, lp2 = 0.0f, lpCoef = 0.0f;
        float env = 0.0f, envSobe = 0.0f, envDesce = 0.0f, anterior = 0.0f, hz = 0.0f;
        bool armado = false;
        int desde = 0, ultimo = 0, semNota = 0;
    };

    class OitavaGrave
    {
    public:
        void prepare (double sampleRate);
        void reset();
        // hz: a nota que o detetor ouve (0: não sabe). cor: a onda, de redonda (0) a quadrada (1);
        // 0,3 no Moderno, mais quadrada no Clássico. Devolve a oitava abaixo.
        float process (float x, float hz, float cor = 0.3f);

    private:
        struct Svf
        {
            float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.4142f, ic1 = 0.0f, ic2 = 0.0f;
            void set (double hz, double sr, double q);
            // Devolve a passa-baixo; 'bp' fica com a passa-banda (sem normalizar).
            float tick (float x, float& bp)
            {
                const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0f * v1 - ic1;
                ic2 = 2.0f * v2 - ic2;
                bp = v1;
                return v2;
            }
        };
        void sintoniza();

        double rate = 48000.0;
        float alvo = 70.0f, centro = 70.0f, passoCentro = 0.0f;   // o centro do filtro (Hz)
        int faltaSintonizar = 0;
        Svf antes, quadratura;
        float hp = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f;
        float bAnterior = 0.0f, sinal = 1.0f;
        float envolvente = 0.0f, fundamental = 0.0f, lpEntrada = 0.0f, lpEntradaCoef = 0.0f;
        float envSobe = 0.0f, envDesce = 0.0f, porta = 0.0f;
        float saida = 0.0f, saidaCoef = 0.0f;
    };
}
