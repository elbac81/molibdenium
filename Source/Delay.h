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
        // (v1.22, «estuda a fundo o que o pessoal anda a fazer») O Analógico passa a ser um chip de baldes (BBD) com o que o rodeia num
        // pedal (Raffel e Smith, DAFx 2010; Holters e Parker, DAFx 2018; notas dos MN3005 e do compander NE570):
        //   - o relógio: um MN3005 tem 4096 baldes, e o atraso é baldes / (2 x relógio). Até aos 300 ms (o máximo de um pedal de um
        //     chip) o relógio vai de dezenas de kHz aos 6,8 kHz; para lá disso desce muito mais devagar, como nos pedais que vão
        //     juntando chips para chegar a mais de um segundo (4,8 kHz aos 1,2 s; 3,6 kHz aos 4 s);
        //   - os filtros são íngremes (24 dB/oitava antes do chip e outros 24 depois, em vez dos 12 de até à v1.21), por isso
        //     cada repetição sai mais escura do que a anterior. O corte é 3,2 kHz enquanto o relógio chega; com tempos mais
        //     compridos desce com ele, a um terço do relógio (a regra de quem desenha estes pedais é 0,3; com a Fita a fundo vai a
        //     0,45, como nos pedais que a esticam, e ouve-se o relógio): 2,4 kHz aos 300 ms, 2 kHz aos 600 ms, 1,7 kHz aos 1,2 s;
        //   - o chip guarda o som aos degraus, ao ritmo do relógio: nos tempos compridos ouve-se a sujidade que isso faz (entra com
        //     o botão Fita: toda a partir de um terço; a 0 o chip é perfeito);
        //   - o compander: antes do chip o som é comprimido para metade (em dB) e depois expandido para o dobro. O ruído do chip
        //     (mais com o botão Fita) fica por baixo das repetições e some com elas, e o que o chip satura sai dobrado (em dB) à
        //     saída: é isso que arredonda os ataques. O chip satura menos do que a fita (1 a 2 % a meio do botão, com a nota a -12 dBFS).
        // Tudo isto se faz ao gravar (a fita guarda o som já expandido), menos o filtro de depois do chip, que se faz ao ler.
        static double relogioAnalogico (double tempoS)
        {
            const double t = juce::jmax (0.001, tempoS);
            return t <= 0.3 ? 2048.0 / t : (2048.0 / 0.3) * std::pow (0.3 / t, 0.25);
        }
        static double corteAnalogico (double tempoS, float fita = fitaOrigem)
        {
            return juce::jmin (3200.0, (0.30 + 0.15 * (double) juce::jlimit (0.0f, 1.0f, fita)) * relogioAnalogico (tempoS));
        }
        // O ruído do chip, em relação ao máximo que ele aguenta (dB): 90 com a Fita a 0, 60 com ela a fundo (um MN3005 tem 75).
        static float ruidoAnalogicoDb (float fita) { return -90.0f + 30.0f * juce::jlimit (0.0f, 1.0f, fita); }
        static constexpr float refCompander = 0.637f;   // a média de um seno de amplitude 1: aí o compander não mexe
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
            // (v1.22, o «delay de luxo»)
            float modulacao = 0.0f;               // 0 a 1: quanto as repetições ondulam de tom (em qualquer tipo); a 0 não corre
            float modHz = modHzOrigem;            // o ritmo da ondulação (Hz)
            float cabeca2 = 0.0f;                 // a 2.ª cabeça: a que fração do Tempo lê (0 = não há)
            float cabeca2Nivel = 0.0f;            // 0 a 1 (em relação à 1.ª)
            bool hold = false;                    // segura o que está a soar: repete sem fim e a guitarra deixa de entrar
        };
        // (v1.22) A Modulação: um vaivém da velocidade (como o relógio de um analógico ou o motor de uma fita), por isso o que se
        // ouve é o tom das repetições a ondular; o som direto não mexe. A 100 % a velocidade vai e vem ±modFundo.
        static constexpr float modHzOrigem = 1.0f, modFundo = 0.010f;
        // (v1.22) Os padrões da 2.ª cabeça: a que fração do Tempo ela lê. Com o Tempo numa semínima, 3/4 é a colcheia pontuada
        // (o ritmo de dois delays, pontuada + semínima), 2/3 a tercina, 1/2 a colcheia; 0,618 é a proporção áurea (nunca cai em cima).
        static constexpr int numPadroes = 5;
        static float razaoDoPadrao (int padrao)
        {
            static constexpr float r[numPadroes] { 0.0f, 0.75f, 2.0f / 3.0f, 0.5f, 0.618034f };
            return r[(size_t) juce::jlimit (0, numPadroes - 1, padrao)];
        }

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
        void adormece()
        {
            if (! dormir)
                fitaLimpa = false;   // (o que lá estava limpa-se a dormir)
            dormir = true;
        }
        // (v1.27) A dormir: limpa um bocado da fita de cada vez (o 'processa' chama-o; quem não o chama a dormir, chama este). Com a fita
        // já limpa, acordar deixa de custar um bloco pesado (limpava-a toda de uma vez: 0,2 ms a 48 kHz, 1 ms a 192 kHz).
        void arruma();
        // O tempo a que o motor vai agora (ms), para os testes e para o ecrã.
        float tempoAgoraMs() const { return velMotor > 0.0f ? 1000.0f / (velMotor * (float) rate) : 0.0f; }

        static float poloAgudos (float hz, double sampleRate)
        {
            return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sampleRate);
        }

    private:
        // Uma pista da fita: o som gravado e a coordenada da fita em cada amostra (quanta fita tinha
        // passado pela cabeça de gravação); e a cabeça de leitura.
        // Os filtros do que uma cabeça lê (cada cabeça tem os seus).
        struct Tom
        {
            float lpD = 0.0f, lp1 = 0.0f, lp2 = 0.0f, hpX = 0.0f, hpY = 0.0f;
            bool hpLigado = false;
            float bb[4] { 0.0f, 0.0f, 0.0f, 0.0f };   // o filtro de depois do chip (Analógico): dois andares de 2.ª ordem
        };
        struct Pista
        {
            std::vector<float> som;
            std::vector<juce::uint64> pos;
            juce::uint64 posAgora = 0;   // a coordenada da fita na cabeça de gravação
            juce::uint64 passo = 0;      // quanto a fita andou nesta amostra
            double resto = 0.0;          // o que sobra do arredondamento, para a soma não derivar
            juce::uint32 idx = 0;        // a última amostra gravada que já passou pela cabeça de leitura
            juce::uint32 idx2 = 0;       // o mesmo para a 2.ª cabeça (v1.22)
            Tom tom, tom2;
            float bp1 = 0.0f, bp2 = 0.0f;   // o realce dos graves (um passa-banda de variáveis de estado)
            adaa::FirstOrder sat;
            // O Analógico (v1.22): as envolventes do compander, o filtro de antes do chip e o degrau que o chip guarda.
            float envComp = 0.0f, envExp = 0.0f, pre[4] { 0.0f, 0.0f, 0.0f, 0.0f }, balde = 0.0f, antesDoBalde = 0.0f;
        };
        // A distância entre as cabeças (1) em vírgula fixa: 2^44 por unidade (as contas dão a volta
        // sem erro; cabem mais de 500 mil unidades de fita entre duas amostras comparadas).
        static constexpr juce::uint64 umaFita = (juce::uint64) 1 << 44;
        // Ler mais depressa do que se gravou: a partir de 5 % entra o núcleo esticado, até 16 vezes.
        static constexpr double rapidoDe = 1.05, rapidoTudo = 1.5, rapidoMax = 16.0;

        void avanca (Pista&, double vel);
        float le (Pista&, juce::uint64 distancia, juce::uint32& idx);
        float filtra (Tom&, float lido);
        float realce (Pista&, float x);
        void grava (Pista&, float x);
        float passaAlto (Tom&, float x);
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
        float poloD = 0.5f, poloF = 0.5f, hpA = 1.0f, hpAlvo = 1.0f, hpCorte = 0.0f;
        bool comAgudos = true;
        // Ducking.
        float envolvente = 0.0f, kAtaque = 0.0f, kLargar = 0.0f, duckAgora = 0.0f, kDuck = 1.0f;
        // Dormir quando a cauda acaba.
        bool dormir = true;
        juce::int64 silencio = 0;
        bool fitaLimpa = true;      // (v1.27) a fita está a zeros
        size_t limpaAte = 0;        // até onde o 'arruma' já limpou
        // (v1.27) A dormir, com a fita limpa, o 'arruma' deixa também feita a tabela das posições para o tempo pedido (o resto do que o
        // acordar escrevia de uma vez). Vale enquanto o tempo não mudar.
        juce::uint64 tabelaPasso = 0, passoVisto = 0;
        juce::uint32 tabelaFeitas = 0;
        int passoParado = 0;
        bool tabelaPronta = false;
        // (v1.22) A Modulação, a 2.ª cabeça e o Hold.
        double faseMod = 0.0, wMod = 0.0;
        float modAgora = 0.0f;
        float cab2Razao = 0.0f, cab2Nivel = 0.0f;   // a fração a que a 2.ª cabeça está e o volume a que vai (desliza)
        juce::uint64 cab2Distancia = 0;
        float holdAgora = 0.0f;                     // 0 a 1 (desliza): a 1 o laço não perde nada
        // O Analógico: os dois andares de 2.ª ordem de cada filtro (o de antes do chip e o de depois são iguais), o relógio e o ruído.
        float bbG = 0.0f, bbA1[2] { 0.0f, 0.0f }, bbA2[2] { 0.0f, 0.0f };
        double faseRelogio = 0.0, passoRelogio = 1.0;
        bool tique = false;
        float tiqueQuanto = 0.0f, kCompander = 0.0f, ruidoChip = 0.0f;
        float passaBaixo2 (float* estado, int andar, float x)
        {
            const float v1 = bbA1[andar] * estado[0] + bbA2[andar] * (x - estado[1]);
            const float v2 = estado[1] + bbG * v1;
            estado[0] = 2.0f * v1 - estado[0];
            estado[1] = 2.0f * v2 - estado[1];
            return v2;
        }
        double velHold = 0.0;                       // a velocidade com o Hold: um número inteiro de amostras entre as cabeças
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
        void arruma();   // (v1.27) a dormir: limpa um bocado de cada vez, como o Delay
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
        bool limpo = true;
        size_t limpaAte = 0;
    };
}
