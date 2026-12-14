#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <vector>

// O som do arpejador (v0.84): um sintetizador polifónico em estéreo, escrito de raiz com técnicas
// publicadas (ver docs/dsp/05-sintetizador-arpejador.md):
//   - osciladores com PolyBLEP (V. Välimäki e A. Huovilainen, 2007); o Pad junta 7 dentes de serra
//     com a desafinação espaçada como no «supersaw» medido por A. Szabo (KTH, 2010);
//   - filtro passa-baixo de 4 polos («ladder») pelo método TPT/ZDF de V. Zavalishin («The Art of VA
//     Filter Design»), com saturação à entrada e um envelope próprio;
//   - Pluck por Karplus-Strong (1983) com as extensões de Jaffe e Smith (1983): uma linha de atraso
//     com um filtro no laço;
//   - Sino por modulação de frequência (2 operadores), Órgão por soma de sinusoides;
//   - envelope ADSR de volume em cada voz, as notas abertas pelo estéreo e um chorus de conjunto
//     (duas linhas de atraso moduladas, em oposição) no fim.
// Não reserva memória depois do prepare.
namespace arp
{
    class SomArpejo
    {
    public:
        // Os sons. Os quatro primeiros têm o número de antes (os presets continuam a abrir o mesmo som).
        enum Som { pluck = 0, quadrada = 1, serra = 2, sino = 3, pad = 4, baixo = 5, orgao = 6, lead = 7 };
        static constexpr int numSons = 8;
        static constexpr int numVozes = 8;

        void prepare (double sampleRate);
        void reset();
        void larga();   // abafa todas as notas em ~30 ms (ao desligar o arpejador)
        // Uma vez por bloco: o som e o Tom (0..10, o brilho).
        void ajusta (int som, float tom);
        // Uma nota MIDI com este ganho, a soar 'duracao' amostras antes de largar.
        void nota (int notaMidi, float ganho, int duracao);
        // Uma amostra (soma nada: devolve o som da amostra em l e r).
        void tick (float& l, float& r);
        // Há alguma voz a soar (ou o chorus ainda a esvaziar)?
        bool aSoar() const { return vozesAtivas > 0 || restoChorus > 0; }

    private:
        struct Receita
        {
            float ataque, decaimento, sustentacao, largar;   // s, s, 0..1, s
            float filtroNota;      // o corte a quantas vezes a frequência da nota (com o Tom a meio)
            float filtroEnv;       // quantas oitavas o envelope do filtro abre
            float filtroDecai;     // s
            float ressonancia;     // 0..1
            float chorus;          // 0..1
            float ganho;
        };
        static const Receita& receita (int som);

        struct Voz
        {
            bool ativa = false;
            int nota = 0;
            double dt = 0.0;               // passo da fase (ciclos por amostra)
            std::array<double, 7> fase {};
            double faseMod = 0.0;
            float ganho = 1.0f;
            int segurar = 0;               // amostras até largar
            int estado = 0;                // 0 ataque, 1 decaimento/sustentação, 2 a largar
            bool abafa = false;            // a largar depressa (o arpejador desligou-se)
            float env = 0.0f, envFiltro = 0.0f;
            float panE = 1.0f, panD = 1.0f;
            std::array<float, 4> s {};     // os estados do filtro
            float g = 0.0f, G = 0.0f;      // coeficientes do filtro (a cada 16 amostras)
            int contaCoef = 0;
            // Karplus-Strong.
            std::vector<float> linha;
            int escreve = 0;
            float atraso = 100.0f, lpKs = 0.0f, perdaKs = 0.996f, brilhoKs = 0.5f;
            juce::uint32 ruido = 1;
        };

        float tocaVoz (Voz& v);
        float filtra (Voz& v, float x, float k);

        double rate = 48000.0;
        int som = 0;
        float tom = 6.0f;
        std::array<Voz, numVozes> vozes;
        int proxima = 0, vozesAtivas = 0, ladoAlterna = 0;
        // Coeficientes da receita no rate atual.
        float cAtaque = 0.0f, cDecai = 0.0f, cLargar = 0.0f, cFiltroDecai = 0.0f, cAbafa = 0.0f;

        // Chorus de conjunto.
        std::vector<float> chorusLinha;
        int chorusPos = 0, restoChorus = 0;
        double chorusFase = 0.0, chorusPasso = 0.0;
        float chorusAgora = 0.0f;
    };
}
