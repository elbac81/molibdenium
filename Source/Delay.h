#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "Adaa.h"
#include <array>
#include <vector>

// O delay (v0.62, «vamos trabalhar num delay em condições»): um só, em estéreo, em vez das cinco
// vozes de antes. O modelo é uma fita a passar por uma cabeça de gravação e uma de leitura, a uma
// distância fixa (o princípio dos ecos de fita de velocidade variável: Arnardottir, Abel e Smith,
// AES 2008; Zavalishin e Parker, DAFx 2018):
//   - o Tempo é a velocidade do motor (tempo = distância / velocidade), que tem inércia;
//   - com cada amostra gravada guarda-se a fita que passou nesse instante; a cabeça de leitura anda
//     pela fita, não pelo relógio. Por isso o que se ouve sai à razão v(agora) / v(quando se gravou):
//     mudar o Tempo faz as repetições que já lá estão subir ou descer de tom durante uma volta, e as
//     oscilações da fita (wow e flutter) contam duas vezes, a gravar e a ler, como numa máquina;
//   - lê-se com interpolação de Lagrange de 3.ª ordem (a linear de antes escurecia a cada passagem).
// A Fita (0 a 100 %) é o carácter: a 0 a máquina é perfeita (um delay digital limpo); a subir vêm as
// oscilações da velocidade (uma lenta, quase periódica; uma rápida, que segue a rotação do motor; e
// uma deriva ao acaso), a saturação a gravar (tanh com anti-aliasing por antiderivada, Adaa.h) e a
// perda de agudos nas cabeças.
// Estéreo: duas pistas na mesma fita. As repetições passam sempre de uma pista para a outra e a
// Largura diz quão longe do meio cai cada uma (0 = ao meio, 100 = ping-pong); a potência é a mesma
// em qualquer Largura. Em mono, uma pista só.
// No laço: corte de graves e de agudos (a 1.ª repetição já sai filtrada), Difusão, ducking e um
// limitador suave a gravar (as Repetições vão até 110 %). Desligar corta só a entrada: a cauda
// acaba sozinha (com as Repetições presas a 80 %, para acabar mesmo).
namespace fx
{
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

    class Delay
    {
    public:
        static constexpr float graveDesligado = 20.0f, agudoDesligado = 20000.0f;
        static constexpr float agudoOrigem = 4000.0f, graveOrigem = 100.0f;
        static constexpr float fitaOrigem = 0.35f, larguraOrigem = 0.5f;
        static constexpr double maxSegundos = 2.0;
        static constexpr float repeticoesDesligado = 0.8f;   // o teto das Repetições com o pedal desligado

        struct Ajustes
        {
            float tempoMs = 380.0f;
            float repeticoes = 0.35f;             // 0 a 1,1
            float mistura = 0.25f;                // 0 a 1
            float fita = fitaOrigem;              // 0 a 1 (0 = limpo)
            float corteGraves = graveOrigem;      // Hz; no mínimo, desligado
            float corteAgudos = agudoOrigem;      // Hz; no máximo, desligado
            float ducking = 0.0f;                 // 0 a 1
            float difusao = 0.0f;                 // 0 a 1
            float largura = larguraOrigem;        // 0 a 1 (só em estéreo)
            bool entra = true;                    // o pedal ligado: a guitarra entra na fita
        };

        void prepare (double sampleRate);
        void reset();
        // Uma vez por bloco.
        void ajusta (const Ajustes&);
        // Junta as repetições ao som. 'dir' nulo: mono. Não reserva memória.
        void processa (float* esq, float* dir, int numAmostras);
        // Sem entrada e com a cauda acabada: não há nada para fazer (o processa sai logo).
        bool parado() const { return dormir; }
        // O tempo a que o motor vai agora (ms), para os testes e para o ecrã.
        float tempoAgoraMs() const { return velMotor > 0.0f ? 1000.0f / (velMotor * (float) rate) : 0.0f; }

        static float poloAgudos (float hz, double sampleRate)
        {
            return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sampleRate);
        }

    private:
        // Uma pista da fita: o som gravado e a fita que passou em cada amostra; e a cabeça de leitura.
        struct Pista
        {
            std::vector<float> som, vel;
            juce::uint32 idx = 0;      // a amostra gravada atrás da cabeça de leitura
            double frac = 0.0;         // e quanto já andou para a seguinte (0 a 1)
            double divida = 0.0;       // fita por andar (a cabeça não salta mais de 'maxPassos' por amostra)
            float velAntes = 0.0f;     // a fita que passou desde a amostra anterior
            float lpD = 0.0f, lp1 = 0.0f, lp2 = 0.0f, hpX = 0.0f, hpY = 0.0f;
            bool hpLigado = false;
            adaa::FirstOrder sat;
        };
        static constexpr int maxPassos = 24;

        float le (Pista&);
        float filtra (Pista&, float lido);
        void grava (Pista&, float x, float vel);
        float passaAlto (Pista&, float x);
        float ganhoDucking (float seco);
        void assenta();   // tudo no valor pedido, sem deslizar (ao preparar e ao acordar)

        double rate = 48000.0;
        Ajustes aj;
        std::array<Pista, 2> pistas;
        std::array<DifusorDelay, 2> difusores;
        juce::uint32 escreve = 0, mascara = 0;
        // O motor e as oscilações da fita.
        float velAlvo = 0.0f, velMotor = 0.0f, kMotor = 0.0f;
        double faseWow = 0.0, faseFlutter = 0.0, wWow = 0.0, wFlutter = 0.0;
        float ruidoWow = 0.0f, ruidoDeriva = 0.0f, ruidoLados = 0.0f, kRuido = 0.0f, kRuidoLento = 0.0f;
        float normRuido = 1.0f, normRuidoLento = 1.0f;
        juce::uint32 semente = 22222u;
        // O que desliza de bloco para bloco.
        float kSuave = 0.0f;
        float fitaAgora = 0.0f, misturaAgora = 0.0f, fbAgora = 0.0f, entraAgora = 0.0f, difAgora = 0.0f;
        float panA = 1.0f, panB = 1.0f, panAAlvo = 1.0f, panBAlvo = 1.0f, fbAlvo = 0.0f;
        // Os filtros do laço.
        float poloD = 0.5f, poloF = 0.5f, hpA = 1.0f, hpCorte = 0.0f;
        bool comAgudos = true;
        // Ducking.
        float envolvente = 0.0f, kAtaque = 0.0f, kLargar = 0.0f;
        // Dormir quando a cauda acaba.
        bool dormir = true;
        juce::int64 silencio = 0;
    };
}
