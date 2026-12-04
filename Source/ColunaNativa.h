#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <vector>
#include "Coluna.h"

// A coluna nativa (sem IR): uma coluna de guitarra modelada no próprio programa, por canal, como
// alternativa à IR. Ver docs/dsp/07-coluna-nativa.md.
//
//   entrada → altifalante na caixa (filtros comuns) ─┬→ micro 1: atraso + vizinhos → filtros do micro → nível, fase ─┐
//                                                    ├→ micro 2 (e 3) ...                                            ├→ soma → ganho
//                                                    └→ sala (reflexões, e a onda de trás nas abertas) ──────────────┘
//
// Tudo são biquads e linhas de atraso (sem convolução): os coeficientes calculam-se fora da thread
// de áudio (desenha), passam por uma caixa sem trincos (Caixa) e a thread de áudio troca de
// desenho com um crossfade entre dois motores iguais (Coluna). Sem reservar memória no áudio.
namespace colunanativa
{
    constexpr int numTipos = 6;          // as colunas
    constexpr int numAltifalantes = 3;   // os tipos de altifalante
    constexpr int numTiposMicro = 3;     // dinâmico, condensador, fita
    constexpr int numMicros = 3;         // os micros de cada coluna (o 1.º está sempre ligado)

    enum Tipo { aberta1x12 = 0, aberta2x12, fechada2x12, fechada4x12, fechada4x10, pequena1x10 };
    enum TipoMicro { dinamico = 0, condensador, fita };

    struct Micro
    {
        bool ligado = false;
        int tipo = dinamico;
        float posicao = 0.3f;     // 0 = centro do cone (a tampa), 1 = borda
        float roda = 0.125f;      // onde fica à volta do cone (0 a 1; só para o desenho)
        float distancia = 1.0f;   // cm da grelha (0 a 30)
        float angulo = 0.0f;      // graus fora do eixo (0 a 90)
        float nivel = 0.0f;       // dB (-30 a +6)
        bool fase = false;        // polaridade invertida
        bool operator== (const Micro&) const;
    };

    struct Ajustes
    {
        bool ligada = false;      // false: a coluna do canal é a IR (o de antes)
        int tipo = fechada4x12;
        int altifalante = 0;      // 0 clássico de médios, 1 moderno, 2 vintage suave
        float sala = 0.0f;        // 0 a 1
        bool alinhar = false;     // tira os atrasos entre os micros (sem pente)
        // O breakup do altifalante (v0.45), 0 a 1: quão perto do limite dele o amp o põe (0,5 de origem:
        // com o volume normal não se ouve; 1: parte 12 dB mais cedo; 0: 12 dB mais tarde).
        float breakup = 0.5f;
        std::array<Micro, numMicros> micros;
        Ajustes();
        bool operator== (const Ajustes&) const;
        bool operator!= (const Ajustes& o) const { return ! (*this == o); }
        int microsLigados() const;
    };

    // As de origem de cada tipo (um dinâmico perto da tampa, a 1 cm).
    Ajustes deOrigem (int tipo);
    // Liga a coluna nativa: se nunca foi mexida, com a coluna sugerida para o canal (Clean 2x12
    // aberta, Crunch 2x12 fechada, Lead 4x12 fechada); senão com os ajustes que tinha.
    Ajustes liga (Ajustes, int canal);
    // Texto curto para o estado e os presets («v=1;l=1;t=3;a=0;s=0;al=0;m0=1,0,0.3,...»), e o
    // contrário (false se não for um texto destes; os valores fora dos limites ficam dentro).
    juce::String paraTexto (const Ajustes&);
    bool doTexto (const juce::String&, Ajustes&);

    // Os nomes (em português; a interface passa-os pelo T()).
    const char* nomeTipo (int);
    const char* nomeAltifalante (int);
    const char* nomeMicro (int);
    const char* nomeMicroCurto (int);
    // Os altifalantes que o cartão da coluna desenha.
    coluna::Altifalantes altifalantes (int tipo);

    // Um biquad (a0 = 1).
    struct Biquad { float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

    // Os coeficientes de um ajuste a uma taxa: só floats (passa pela Caixa como um vetor de floats).
    constexpr int numComuns = 10, numFiltrosMicro = 6, numVizinhos = 2, numSala = 7;
    struct DesenhoMicro
    {
        float ativo = 0, atraso = 0, ganho = 0;
        float vizAtraso[numVizinhos] {}, vizGanho[numVizinhos] {};
        float vizLp = 0;   // coeficiente do passa-baixo de 1 polo dos vizinhos
        Biquad filtros[numFiltrosMicro];
        float saida = 0;   // nível e fase
    };
    // O altifalante não linear (v0.45): os limiares (amplitude à entrada da coluna) do curso do cone nos
    // graves e do cone a partir-se, a assimetria e o aquecimento da bobina (a potência média, s).
    struct Breakup
    {
        float ativo = 0;          // 0: o altifalante é linear (sem contas)
        float kCurso = 0;         // passa-baixo de 1 polo: o curso do cone segue a tensão abaixo da ressonância
        float limCurso = 1, limCone = 1, assim = 0;
        float kCalor = 0, limCalor = 1, calor = 0;   // a potência média, o limiar e quanto comprime
    };
    struct Desenho
    {
        Biquad comuns[numComuns];
        Breakup breakup;
        DesenhoMicro micros[numMicros];
        float salaAtraso[numSala] {}, salaGanho[numSala] {};
        float salaLp = 0;
        float ganho = 1;
    };
    static_assert (sizeof (Desenho) % sizeof (float) == 0, "o desenho é só floats");
    constexpr int floatsDoDesenho = (int) (sizeof (Desenho) / sizeof (float));

    // O maior atraso que o desenho usa (s): o tamanho da linha de atraso.
    constexpr double atrasoMaximo = 0.03;

    // Calcula o desenho (fora da thread de áudio: reserva memória para medir a energia). O ganho
    // põe a energia da resposta a impulso em 'energiaAlvo' (a das IR; ver BactoneProcessor).
    Desenho desenha (const Ajustes&, double taxa, double energiaAlvo);

    // Um motor: os filtros e a linha de atraso de um desenho.
    class Motor
    {
    public:
        void prepara (double taxa);   // reserva a linha de atraso
        void limpa();
        void aplica (const Desenho& d) { des = d; }
        void copiaEstadoDe (const Motor&);   // os estados e a linha (do mesmo tamanho)
        void processa (float* dados, int n);
        const Desenho& desenho() const { return des; }

    private:
        Desenho des;
        float zc[numComuns][2] {};
        float zm[numMicros][numFiltrosMicro][2] {};
        float vizEstado[numMicros] {}, vizEstado2[numMicros] {};
        float cursoEstado = 0, calorEstado = 0;
        float salaEstado = 0;
        std::vector<float> linha;
        int mascara = 0, escrita = 0;
    };

    // A caixa entre quem desenha e a thread de áudio: uma sequência par/ímpar à volta de floats
    // atómicos (quem lê vê sempre um desenho inteiro, ou espera pelo bloco seguinte).
    class Caixa
    {
    public:
        void escreve (const Desenho&);   // um escritor de cada vez (o trinco é de quem chama)
        bool le (Desenho&);              // true se havia um desenho novo e inteiro

    private:
        std::array<std::atomic<float>, (size_t) floatsDoDesenho> valores {};
        std::atomic<juce::uint32> sequencia { 0 };
        juce::uint32 lida = 0;   // só quem lê
    };

    // A coluna de um canal na thread de áudio: dois motores e o crossfade entre eles.
    class Coluna
    {
    public:
        void prepara (double taxa, int maxBloco);
        void limpa();   // o canal recomeça (a troca de canal): o desenho seguinte entra sem crossfade
        // Leva um desenho novo da caixa (se houver) e processa o bloco.
        void processa (Caixa&, float* dados, int n);
        bool aTrocar() const { return fade > 0; }

    private:
        void comeca (const Desenho&);
        std::array<Motor, 2> motores;
        int ativo = 0, fade = 0, fadeTotal = 1;
        bool frio = true, temPendente = false;
        Desenho pendente;
        std::vector<float> outro;
    };
}
