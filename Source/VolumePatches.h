#pragma once

#include <array>
#include <memory>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

class BactoneProcessor;

// Os patches ao mesmo volume (v1.07). Mede-se o volume de cada patch como se ouve, com os pedais, o amp, a coluna e os
// efeitos: outro processador, sem placa de som, chama o patch e toca a guitarra de medida (a do VolumeNam.h). O acerto vai
// para o Master do patch, nos três canais por igual, e o resto do som não muda.
namespace volumepatches
{
    constexpr int num = 8;                  // os lugares (BactoneProcessor::numPatches)
    constexpr double semSom = -190.0;       // daqui para baixo não há som que se meça

    struct Medida
    {
        bool medido = false;
        double db = -200.0;                 // o volume (ponderação K)
        float masterMenor = 0.0f, masterMaior = 0.0f;   // o Master mais baixo e o mais alto dos três canais
        bool soa() const { return medido && db > semSom; }
    };
    using Medidas = std::array<Medida, num>;
    using Conta = std::array<bool, num>;    // os que entram no acerto (os outros ficam como estão)

    // Mede aos bocados, na thread das mensagens: a janela chama passo() num relógio e não prende.
    class Medidor
    {
    public:
        // di: uma gravação da guitarra de quem toca (v1.08); vazia ou ilegível, a guitarra do Tonedraw.
        explicit Medidor (BactoneProcessor& dono, const juce::File& di = {});
        ~Medidor();
        bool passo (double ms);             // trabalha até 'ms'; true quando acabou
        bool acabou() const { return fila.empty(); }
        int lugarAgora() const { return fila.empty() ? -1 : fila.front(); }
        float progresso() const;            // 0 a 1
        const Medidas& medidas() const { return resultado; }

    private:
        void comeca();                      // chama o patch da frente da fila
        std::unique_ptr<BactoneProcessor> p;
        std::vector<int> fila;
        size_t total = 0;
        std::vector<float> guitarra;
        int aquece = 0;                     // o que se toca antes de medir (enche as caudas, assenta os botões)
        std::array<std::vector<float>, 2> saida;
        juce::AudioBuffer<float> bloco;
        double taxa = 48000.0;
        int feitas = -1;                    // amostras já tocadas neste patch (-1: por chamar)
        juce::uint32 chamadoEm = 0;
        Medidas resultado;
    };

    // Seis segundos representativos de uma gravação (os de volume mais perto do dela toda), à taxa pedida, com o nível a que
    // foi gravada. Vazio se não se lê, se é curta de mais (menos de 2 s) ou se não tem som.
    std::vector<float> leGuitarra (const juce::File&, double taxa);
    // A última DI que o Tonedraw gravou nesta pasta (Gravar DI).
    juce::File ultimaDi (const juce::File& pasta);

    // O volume a que ficam os que contam: o do meio (a mediana), se o Master de todos lá chegar.
    double alvo (const Medidas&, const Conta&);
    // Quanto somar ao Master de cada um (0 nos que não contam), às décimas.
    std::array<float, num> acertos (const Medidas&, const Conta&);

    // O que lá estava, para o Repor: só volta ao de antes o patch que ninguém gravou entretanto.
    struct Copia { int lugar = -1; juce::String antes, depois; };
    std::vector<Copia> aplica (BactoneProcessor&, const std::array<float, num>&);
    void repoe (BactoneProcessor&, const std::vector<Copia>&);
}
