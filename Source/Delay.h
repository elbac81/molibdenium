#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

// O delay do pedal Promnesia (v0.50: só o Digital). A linha de atraso continua a do processador;
// aqui fica o que se faz amostra a amostra: repetições cada vez mais escuras (um polo nos agudos no
// laço), corte de graves no laço, ducking (as repetições baixam enquanto se toca) e um limitador
// suave a gravar, para as repetições acima de 100 % ficarem presas. Até à v0.49 havia também as
// vozes Fita e Analógico (com a Idade): estão no histórico do Git.
namespace fx
{
    class DelayVoz
    {
    public:
        static constexpr float graveDesligado = 20.0f, agudoDesligado = 20000.0f;
        static constexpr float agudoOrigem = 4000.0f;

        struct Ajustes
        {
            float corteGraves = graveDesligado;   // Hz; no mínimo, desligado
            float corteAgudos = agudoOrigem;      // Hz; no máximo, desligado
            float ducking = 0.0f;                 // 0 a 1
            float repeticoes = 0.35f;             // 0 a 1,1
        };
        struct Leitura { float mistura, retorno; };

        void prepare (double sampleRate);
        void reset();
        // Uma vez por bloco.
        void ajusta (const Ajustes&);

        // Amostra a amostra: o que se lê (para a mistura e para o laço, antes das repetições), o que
        // se grava e o ganho das repetições (ducking).
        Leitura le (int canal, float wet);
        float grava (float x);
        float ganhoDucking (float seco);

        // O polo dos agudos (o mesmo cálculo de sempre).
        static float poloAgudos (float hz, double sampleRate)
        {
            return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sampleRate);
        }

    private:
        struct Canal
        {
            float lpD = 0.0f, hpX = 0.0f, hpY = 0.0f;
            bool hpLigado = false;
        };

        float passaAlto (Canal&, float x);

        double rate = 48000.0;
        Ajustes aj;
        std::array<Canal, 2> canais;
        float poloD = 0.5f;                 // agudos (um polo)
        bool comAgudos = true;
        float hpA = 1.0f;                   // passa-alto (um polo); hpCorte 0 = desligado
        float hpCorte = 0.0f;
        // Ducking
        float envolvente = 0.0f, kAtaque = 0.0f, kLargar = 0.0f;
    };
}
