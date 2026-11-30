#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

// "Ligar a guitarra" (v0.29, só no programa): a lista da primeira vez, por cima do Palco. Sete
// passos, com ✓ verde à medida que ficam feitos: ligar a placa, escolhê-la, o nível da entrada,
// medir o ruído (v0.30: acerta o gate e o filtro de zumbido), ouvir-se, a latência e escolher um som. Abre-se sozinha na primeira vez (ou sem placa, ou com
// a entrada em silêncio) e com o botão «Ligar a guitarra» do cabeçalho.
namespace stage
{
    class PrimeiraVez : public juce::Component,
                        private juce::Timer
    {
    public:
        // A placa de som de agora (o editor sabe-o pelo StandalonePluginHolder).
        struct Placa
        {
            bool escolhida = false;     // há uma placa aberta
            juce::String nome, tipo;    // "Focusrite USB ASIO", "ASIO"...
            bool haAsio = false;        // o tipo ASIO existe neste PC (com algum controlador)
            int entradas = 0, saidas = 0;
            double latenciaMs = 0.0;    // entrada + saída, com os buffers
            int bloco = 0;              // amostras por bloco
        };

        // De onde vem o que a lista mostra e o que os botões fazem (o Palco liga-os).
        struct Fontes
        {
            std::function<Placa()> placa;
            std::function<float()> entradaDb;        // o pico da entrada há pouco (dBFS)
            std::function<bool()> entradaClip;       // a entrada chegou perto de 0 dBFS
            std::function<bool()> temModelo;         // algum canal tem um modelo NAM
            std::function<int()> modelosNaBiblioteca;
            std::function<int()> irsNaBiblioteca;
            std::function<void()> medeRuido;          // ouve 2 s sem tocar (o gate e o zumbido acertam-se sozinhos)
            std::function<int()> estadoDoRuido;       // 0 por medir, 1 a medir, 2 medido
            std::function<float()> ruidoDb;           // o último ruído medido (dBFS)
            std::function<void()> abrePlaca, tocaTeste, abreLista, abreTone3000;
        };

        explicit PrimeiraVez (Fontes);
        ~PrimeiraVez() override;

        std::function<void()> onFeito;        // «Feito»
        std::function<void()> onNaoMostrar;   // «Não mostrar outra vez»

        static constexpr int numPassos = 7;
        enum Passo { ligar = 0, escolher, nivel, ruido, ouvir, latencia, som };
        bool feito (int passo) const { return passo >= 0 && passo < numPassos && feitos[(size_t) passo]; }
        // O que diz a linha do nível da entrada: 0 sem som, 1 baixo, 2 a cortar, 3 bom.
        int estadoDaEntrada() const { return entrada; }
        juce::String ajuda (int passo) const;   // a frase de ajuda de cada passo, na língua de agora
        void atualiza();                        // lê tudo outra vez (o relógio faz isto 10 vezes por segundo)
        void ouco() { ouve = true; atualiza(); }   // o «Ouço bem»
        juce::Button* botao (int passo, int qual);   // para os testes (0 ou 1; nullptr se não há)

        void paint (juce::Graphics&) override;
        void resized() override;
        using juce::Component::keyPressed;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        class Botao : public juce::Button
        {
        public:
            Botao (const juce::String& t, bool principal) : juce::Button (t), cheio (principal) {}
            void paintButton (juce::Graphics&, bool highlighted, bool down) override;
            bool cheio;
        };

        void timerCallback() override { atualiza(); }
        juce::Rectangle<int> cartao() const;
        std::vector<juce::Rectangle<int>> linhas() const;   // a zona de cada passo
        bool bibliotecaVazia() const;

        Fontes fontes;
        Placa placa;
        std::array<bool, numPassos> feitos {};
        int entrada = 0, estadoRuido = 0;
        float picoDb = -100.0f;           // o pico com uma queda lenta (o nível mostrado)
        bool ouve = false, nivelBom = false, vazia = false;
        int tique = 0;
        std::array<std::array<std::unique_ptr<Botao>, 2>, numPassos> botoes;
        Botao feitoBotao { "Feito", true }, naoMostrar { juce::String::fromUTF8 ("Não mostrar outra vez"), false };
    };
}
