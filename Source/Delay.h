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
//   - com cada amostra gravada guarda-se o comprimento de fita que já passou pela cabeça de gravação
//     (a coordenada da fita, em vírgula fixa: não acumula erro); a cabeça de leitura está sempre uma
//     distância atrás, e procura-se onde isso calha (v0.63: a conta exata do artigo de 2018, por
//     bisseção; antes andava-se bocado a bocado, com um teto de 24 por amostra). Por isso o que se
//     ouve sai à razão v(agora) / v(quando se gravou): mudar o Tempo faz as repetições que já lá
//     estão subir ou descer de tom durante uma volta, e as oscilações da fita (wow e flutter) contam
//     duas vezes, a gravar e a ler, como numa máquina;
//   - lê-se com interpolação de Lagrange de 3.ª ordem (a linear de antes escurecia a cada passagem);
//     com a fita a passar mais depressa do que quando se gravou (o Tempo a encurtar), lê-se com um
//     núcleo esticado pela razão das velocidades, para os agudos não se dobrarem (v0.63).
// A Fita (0 a 100 %) é o carácter: a 0 a máquina é perfeita (um delay digital limpo); a subir vêm as
// oscilações da velocidade, a saturação a gravar (tanh com anti-aliasing por antiderivada, Adaa.h),
// a perda de agudos nas cabeças e um pouco de corpo nos graves. Desde a v0.63 (escolhas do
// utilizador, depois de ler Chowdhury, DAFx 2019):
//   - a perda de agudos depende da velocidade da fita, como numa máquina (o que conta é o
//     comprimento de onda gravado): Tempos compridos = fita devagar = repetições mais escuras;
//   - a oscilação rápida (flutter) tem a forma medida numa máquina de bobinas (três harmónicos da
//     rotação) e a lenta (wow) é um vaivém que nunca se repete igual (um cosseno cujo ritmo deriva,
//     mais ruído lento);
//   - o realce dos graves da cabeça de leitura (60 a 120 Hz, conforme a velocidade) entra só no som
//     que sai, não no que volta à fita: enche as repetições sem as pôr a crescer no laço.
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
        static constexpr double maxSegundos = 4.0;   // (v1.12; antes 2 s)
        // (v1.12) O tipo: a Fita de sempre; o Analógico (uma linha de baldes: sem as oscilações da fita, e as repetições escurecem com o
        // Tempo, porque o relógio anda mais devagar — 3,3 kHz aos 300 ms, 1,7 kHz aos 600 ms; o botão Fita fica a ser a saturação); o Digital
        // (limpo, qualquer que seja o botão Fita). O Reverso é outra máquina (DelayReverso).
        enum Tipo { tipoFita = 0, tipoAnalogico = 1, tipoDigital = 2, tipoReverso = 3 };
        static double corteAnalogico (double tempoS) { return juce::jlimit (1500.0, 8000.0, 1000.0 / juce::jmax (0.01, tempoS)); }
        static constexpr float repeticoesDesligado = 0.8f;   // o teto das Repetições com o pedal desligado
        // O Tempo a que a perda de agudos e o realce dos graves são os de referência (a velocidade
        // «normal» da fita); mais comprido = fita mais devagar = mais escuro.
        static constexpr double tempoReferencia = 0.38;
        // A perda de agudos das cabeças (Hz, dois polos) com esta Fita e este Tempo (s).
        static double cortePerda (float fita, double tempoS, double sampleRate);
        // O realce dos graves: a frequência (Hz) com este Tempo e o ganho no pico (dB) com esta Fita.
        static double realceHz (double tempoS);
        static float realceDb (float fita);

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
            int tipo = tipoFita;
        };

        void prepare (double sampleRate);
        void reset();
        // Uma vez por bloco.
        void ajusta (const Ajustes&);
        // Junta as repetições ao som. 'dir' nulo: mono. Não reserva memória.
        void processa (float* esq, float* dir, int numAmostras);
        // Sem entrada e com a cauda acabada: não há nada para fazer (o processa sai logo).
        bool parado() const { return dormir; }
        // (v0.84) Esquece o que está na fita: fica a dormir e o próximo 'ajusta' com o pedal ligado
        // acorda-o vazio (a troca de preset passa a cauda para outra instância).
        void adormece() { dormir = true; }
        // O tempo a que o motor vai agora (ms), para os testes e para o ecrã.
        float tempoAgoraMs() const { return velMotor > 0.0f ? 1000.0f / (velMotor * (float) rate) : 0.0f; }

        static float poloAgudos (float hz, double sampleRate)
        {
            return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sampleRate);
        }

    private:
        // Uma pista da fita: o som gravado e a coordenada da fita em cada amostra (quanta fita tinha
        // passado pela cabeça de gravação); e a cabeça de leitura.
        struct Pista
        {
            std::vector<float> som;
            std::vector<juce::uint64> pos;
            juce::uint64 posAgora = 0;   // a coordenada da fita na cabeça de gravação
            double resto = 0.0;          // o que sobra do arredondamento, para a soma não derivar
            juce::uint32 idx = 0;        // a última amostra gravada que já passou pela cabeça de leitura
            float lpD = 0.0f, lp1 = 0.0f, lp2 = 0.0f, hpX = 0.0f, hpY = 0.0f;
            float bp1 = 0.0f, bp2 = 0.0f;   // o realce dos graves (um passa-banda de variáveis de estado)
            bool hpLigado = false;
            adaa::FirstOrder sat;
        };
        // A distância entre as cabeças (1) em vírgula fixa: 2^44 por unidade (as contas dão a volta
        // sem erro; cabem mais de 500 mil unidades de fita entre duas amostras comparadas).
        static constexpr juce::uint64 umaFita = (juce::uint64) 1 << 44;
        // Ler mais depressa do que se gravou: a partir de 5 % entra o núcleo esticado, até 16 vezes.
        static constexpr double rapidoDe = 1.05, rapidoTudo = 1.5, rapidoMax = 16.0;

        float le (Pista&, double vel);
        float filtra (Pista&, float lido);
        float realce (Pista&, float x);
        void grava (Pista&, float x);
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
        double faseWow = 0.0, wWow = 0.0;
        double flutC = 1.0, flutS = 0.0, flutCosD = 1.0, flutSinD = 0.0;   // a rotação do motor (um oscilador)
        float ruidoWow = 0.0f, ruidoDeriva = 0.0f, ruidoLados = 0.0f, kRuido = 0.0f, kRuidoLento = 0.0f;
        float normRuido = 1.0f, normRuidoLento = 1.0f;
        juce::uint32 semente = 22222u;
        // O que desliza de bloco para bloco.
        float kSuave = 0.0f;
        float fitaAgora = 0.0f, misturaAgora = 0.0f, fbAgora = 0.0f, entraAgora = 0.0f, difAgora = 0.0f;
        float panA = 1.0f, panB = 1.0f, panAAlvo = 1.0f, panBAlvo = 1.0f, fbAlvo = 0.0f;
        // O realce dos graves (só no som que sai).
        float analogAgora = 0.0f, analogAlvo = 0.0f;   // 1 no Analógico (desliza)
        float realceAgora = 0.0f, realceAlvo = 0.0f, bpA1 = 0.0f, bpA2 = 0.0f, bpG = 0.0f, bpK = 1.0f;
        // Os filtros do laço.
        float poloD = 0.5f, poloF = 0.5f, hpA = 1.0f, hpCorte = 0.0f;
        bool comAgudos = true;
        // Ducking.
        float envolvente = 0.0f, kAtaque = 0.0f, kLargar = 0.0f, duckAgora = 0.0f, kDuck = 1.0f;
        // Dormir quando a cauda acaba.
        bool dormir = true;
        juce::int64 silencio = 0;
    };

    // (v1.12) O delay ao contrário: o que se tocou volta de trás para a frente, aos bocados do tamanho do Tempo. Duas cabeças leem para
    // trás, desencontradas meio bocado, cada uma com uma janela que fecha nas pontas (somadas dão sempre 1): não há estalos nas
    // emendas. As Repetições voltam a entrar (cada volta vira o som outra vez). Em estéreo, um por lado.
    class DelayReverso
    {
    public:
        void prepare (double sampleRate);
        void reset();
        void ajusta (float tempoMs, float repeticoes, float mistura, float corteAgudos, bool entra);
        void processa (float* esq, float* dir, int numAmostras);
        bool parado() const { return dormir; }
        static constexpr double maxBocado = 2.0;   // s

    private:
        double rate = 48000.0, fase = 0.0;
        std::array<std::vector<float>, 2> som;
        std::array<float, 2> lp {};
        juce::uint32 escreve = 0, mascara = 0;
        float nAlvo = 1.0f, nAgora = 1.0f, fbAlvo = 0.0f, fbAgora = 0.0f, misturaAlvo = 0.0f, misturaAgora = 0.0f, entraAlvo = 0.0f, entraAgora = 0.0f;
        float polo = 1.0f, kSuave = 0.0f;
        bool dormir = true;
        juce::int64 silencio = 0;
    };
}
