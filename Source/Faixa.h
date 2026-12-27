#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

// (v1.14, pedido do utilizador, 26/12/2026: «põe também backing tracks… que permita ao utilizador meter para lá as músicas dele e
// treinar com elas e fazer a mistura da mesma maneira que faz com o YouTube») O leitor das backing tracks: um ficheiro de som (WAV, AIFF,
// FLAC, OGG ou MP3) lido para a memória e tocado por cima da guitarra, à saída, com o volume da Track. Repete um bocado (A–B) e abranda
// (75 % ou 50 %) sem mudar o tom.
//
// (v1.15) Mudar o tom (até seis meios-tons para cima ou para baixo) sem mudar a velocidade: o WSOLA estica ou encolhe o tempo pelo
// fator do tom e o acerto de taxa lê mais depressa ou mais devagar pelo mesmo fator. Com o tom a zero é o caminho de sempre.
//
// Abrandar: WSOLA (Verhelst e Roelands, 1993; público). Janelas de 40 ms sobrepostas a metade; cada janela nova procura-se até 12 ms à
// volta de onde devia cair, no sítio em que mais se parece com a continuação natural da anterior. À velocidade normal a janela cai na
// continuação e o que sai é o ficheiro tal e qual. Os saltos (o fim do A–B, ir para outro sítio) saem cruzados em 20 ms pela mesma via.
namespace faixa
{
    constexpr double maxMinutos = 15.0;
    constexpr int numPicos = 1200;
    constexpr int maxTom = 6;         // meios-tons, para cada lado

    // Uma faixa lida (não muda depois de feita).
    struct Som
    {
        juce::AudioBuffer<float> dados;   // 2 canais, à taxa do ficheiro
        double taxa = 44100.0;
        juce::String nome;
        juce::File ficheiro;
        std::vector<float> picos;         // o maior valor de cada bocado, para o desenho (numPicos)
        double segundos() const { return taxa > 0.0 ? (double) dados.getNumSamples() / taxa : 0.0; }
    };

    // Os ficheiros que se leem (as extensões, com o ponto e em minúsculas).
    juce::StringArray extensoes();
    bool eFaixa (const juce::File&);
    // Lê o ficheiro inteiro (na thread de quem chama: pode demorar um segundo ou dois). Sem som: nullptr e 'erro' diz porquê.
    std::shared_ptr<const Som> le (const juce::File&, juce::String& erro);

    class Leitor
    {
    public:
        struct Estado
        {
            bool ha = false, toca = false;
            int repete = 0;             // 0: não há; 1: marcado o princípio; 2: a repetir
            double a = 0.0, b = 0.0, pos = 0.0, dura = 0.0;   // segundos
            float velocidade = 100.0f;  // %
            int tom = 0;                // meios-tons
            juce::String titulo;
        };

        ~Leitor();
        void prepare (double sampleRate);

        // --- Da interface (ou dos testes) ---
        void poe (std::shared_ptr<const Som>);   // troca a faixa: para e volta ao princípio (nullptr: sem faixa)
        std::shared_ptr<const Som> som() const { return atual; }
        void toca (bool sim);
        void vaiPara (double segundos);
        // Como no YouTube: um toque marca o princípio (onde vai), outro marca o fim e fica a repetir, outro tira.
        void repete();
        void marca (double a, double b);         // o bocado, direto (b <= a: tira)
        void setVelocidade (float percentagem);  // 100, 75 ou 50 (aceita de 25 a 100)
        void setVolume (float zeroACem);
        void setTom (int meiosTons);             // de -maxTom a +maxTom; a velocidade fica a que está
        static double fatorDoTom (int meiosTons) { return std::pow (2.0, (double) juce::jlimit (-maxTom, maxTom, meiosTons) / 12.0); }
        Estado estado() const;
        static float ganhoDoVolume (float zeroACem) { const float v = juce::jlimit (0.0f, 100.0f, zeroACem) * 0.01f; return v * v; }

        // --- Da thread de áudio: soma a faixa ao que lá está (não reserva memória) ---
        void processa (float* esq, float* dir, int numSamples);

    private:
        void adota();                       // a faixa nova, se a houver (thread de áudio)
        void grao();                        // faz mais um salto de síntese para a fila
        float amostra (const Som&, int canal, juce::int64 i) const;

        double taxaSaida = 48000.0;
        // A faixa: a interface guarda as que já passaram até a thread de áudio as largar.
        std::shared_ptr<const Som> atual;
        std::vector<std::shared_ptr<const Som>> antigas;
        std::atomic<const Som*> paraAudio { nullptr };
        std::atomic<int> geracao { 0 }, geracaoVista { 0 };
        int geracaoAudio = 0;
        const Som* somAudio = nullptr;

        std::atomic<bool> pedeToca { false };
        std::atomic<double> pedePos { -1.0 };            // segundos; -1: nada
        std::atomic<double> marcaA { -1.0 }, marcaB { -1.0 };   // segundos; b < 0: sem repetição
        std::atomic<float> velocidade { 100.0f }, volume { 50.0f };
        std::atomic<int> tom { 0 };
        std::atomic<double> posVista { 0.0 };
        std::atomic<bool> tocaVisto { false };

        // WSOLA (à taxa do ficheiro).
        int N = 1764, Hs = 882, procura = 529;
        double pa = 0.0;                 // onde devia cair a janela seguinte
        juce::int64 ultimo = 0;          // onde caiu a última
        bool primeiro = true;
        std::vector<float> janela, cauda[2], fila[2];
        int filaLida = 0, filaHa = 0;
        // O acerto de taxa (Hermite de 4 pontos) e as rampas.
        double fracao = 0.0;
        float hist[2][4] {};
        float ganhoAgora = 0.0f, tocaAgora = 0.0f;
        bool aTocar = false;
    };
}
