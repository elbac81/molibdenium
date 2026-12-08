#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Adaa.h"
#include <array>

// As vozes do delay (v0.27; na v0.50 ficou só a Digital, e na v0.57 voltaram as outras, com mais
// duas, a pedido do utilizador: «adiciona mais modos»). A linha de atraso continua a do processador;
// aqui fica o que muda de voz para voz, amostra a amostra:
//   - Digital: a de sempre (um polo nos agudos no laço). Com os valores de origem, igual à de antes,
//     amostra a amostra.
//   - Fita: wow (~0,55 Hz) e flutter (~6,3 Hz) com uma parte aleatória, saturação suave a gravar
//     (tanh com anti-aliasing por antiderivada, Adaa.h), perda de agudos em cada repetição e o tempo
//     a deslizar como um motor (mudar o tempo faz deslizar a afinação).
//   - Analógico: um modelo simplificado de uma linha de "balde" (BBD), inspirado em Holters e Parker
//     (DAFx 2018): filtros passa-baixo de entrada e de saída que seguem o relógio da linha (mais tempo,
//     relógio mais lento, repetições mais escuras), saturação leve e uma modulação lenta.
//   - Modulado: a Digital com as repetições a ondular devagar (~0,9 Hz), como um chorus nelas; a
//     Idade é a profundidade.
//   - Reverso: as repetições tocam ao contrário. Lê-se no processador (duas cabeças a andar para trás,
//     meio grão desfasadas, com janelas de Hann: ver BactoneProcessor::leReverso); aqui é a Digital.
// Em todas: corte de graves e de agudos no laço, ducking (as repetições baixam enquanto se toca) e
// um limitador suave a gravar, para as repetições acima de 100 % ficarem presas.
namespace fx
{
    class DelayVoz
    {
    public:
        enum Voz { digital = 0, fita = 1, analogico = 2, modulado = 3, reverso = 4 };
        static constexpr int numVozes = 5;
        static constexpr float graveDesligado = 20.0f, agudoDesligado = 20000.0f;
        static constexpr float agudoOrigem = 4000.0f;

        struct Ajustes
        {
            int voz = digital;
            float corteGraves = graveDesligado;   // Hz; no mínimo, desligado
            float corteAgudos = agudoOrigem;      // Hz; no máximo, desligado
            float idade = 0.3f;                   // 0 a 1 (fita e analógico; no Modulado, a profundidade)
            float ducking = 0.0f;                 // 0 a 1
            float repeticoes = 0.35f;             // 0 a 1,1
        };
        struct Leitura { float mistura, retorno; };

        void prepare (double sampleRate);
        void reset();
        // Uma vez por bloco, com o tempo (amostras) que o processador quer.
        void ajusta (const Ajustes&, float tempoAmostras);
        int voz() const { return aj.voz; }

        // Amostra a amostra: o tempo a ler (na Digital é o mesmo), o que se lê (para a mistura e para
        // o laço, antes das repetições), o que se grava e o ganho das repetições (ducking).
        float tempo (float t, float maxAmostras);
        Leitura le (int canal, float wet);
        float grava (int canal, float x);
        float ganhoDucking (float seco);

        // O polo dos agudos da voz Digital (o mesmo cálculo de sempre).
        static float poloAgudos (float hz, double sampleRate)
        {
            return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sampleRate);
        }

    private:
        struct Biquad
        {
            float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f, z1 = 0.0f, z2 = 0.0f;
            float process (float x)
            {
                const float y = b0 * x + z1;
                z1 = b1 * x - a1 * y + z2;
                z2 = b2 * x - a2 * y;
                return y;
            }
            void passaBaixo (double hz, double rate);
        };
        // As três vozes correm sempre no laço (são baratas): trocar de voz cruza as duas em 30 ms, sem
        // filtros a começar do zero. A saturação (a parte cara) só corre na voz que soa.
        struct Canal
        {
            float lpD = 0.0f, lp1 = 0.0f, lp2 = 0.0f, hpX = 0.0f, hpY = 0.0f;
            bool hpLigado = false;
            Biquad bbdEntrada, bbdSaida;
            adaa::FirstOrder satFita, satBbd;
        };

        float passaAlto (Canal&, float x);
        float mistura (float porVoz0, float porVoz1, float porVoz2) const;

        double rate = 48000.0;
        Ajustes aj;
        std::array<Canal, 2> canais;
        float poloD = 0.5f, poloF = 0.5f;   // agudos (um polo) da Digital e da Fita
        bool comAgudos = true;
        float hpA = 1.0f;                   // passa-alto (um polo); hpCorte 0 = desligado
        float hpCorte = 0.0f;
        float driveFita = 1.0f, driveBbd = 1.0f;
        float bbdHz = -1.0f;
        int vozAntiga = digital, cruzar = 0, cruzarTotal = 1440;
        // O tempo que desliza (fita e analógico) e a modulação (as fundas deslizam, sem saltos).
        float tempoLento = -1.0f, kLento = 0.0f, kFundo = 0.0f;
        bool deslizarDigital = false;   // voltou à Digital vinda da Fita ou do Analógico: o tempo desliza até ao dela
        double faseWow = 0.0, faseFlutter = 0.0, wWow = 0.0, wFlutter = 0.0;
        float wowAmostras = 0.0f, flutterAmostras = 0.0f, aleatorioAmostras = 0.0f;
        float wowAgora = 0.0f, flutterAgora = 0.0f, aleatorioAgora = 0.0f;
        float ruido = 0.0f, kRuido = 0.0f;
        juce::uint32 semente = 22222u;
        // Ducking
        float envolvente = 0.0f, kAtaque = 0.0f, kLargar = 0.0f;
    };

    // A Difusão do delay (v0.58, «o delay é desinteressante»): 4 passa-tudos de Schroeder (5 a 24 ms,
    // g 0,65) em cada repetição, misturados com ela (até 70 %). Como está no laço, cada repetição passa
    // por eles mais uma vez e vai-se desfazendo numa cauda; o ataque continua no tempo (a parte direta
    // e o termo instantâneo dos passa-tudos). Nunca ganha (|(1 - a) + a H| <= 1): o laço fica estável.
    // A 0 não corre (o som de antes, amostra a amostra). 'lado' muda os atrasos (esquerda e direita).
    class DifusorDelay
    {
    public:
        void prepare (double sampleRate, int lado);
        void reset();
        float process (float x, float quanto)
        {
            if (quanto <= 0.0f)
                return x;
            float y = x;
            for (auto& a : ap)
            {
                const float v = a.buf[(size_t) a.pos];
                const float u = y + g * v;
                a.buf[(size_t) a.pos] = u;
                if (++a.pos >= a.n)
                    a.pos = 0;
                y = v - g * u;
            }
            return x + misturaMax * quanto * (y - x);
        }
        static constexpr float g = 0.65f, misturaMax = 0.7f;

    private:
        struct PassaTudo { std::vector<float> buf; int n = 1, pos = 0; };
        std::array<PassaTudo, 4> ap;
    };
}
