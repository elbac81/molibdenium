#pragma once

#include <juce_core/juce_core.h>
#include <limits>
#include <memory>
#include <vector>

#include "Reamostrador.h"

namespace nam_motor { class Modelo; }

// Um modelo NAM (Neural Amp Modeler) carregado de um ficheiro .nam.
// Carregar e preparar fora da thread de áudio; process() é seguro em tempo real.
//
// O modelo corre sempre à taxa com que foi treinado (quase sempre 48 kHz). Se o programa
// trabalha a outra taxa, o som é reamostrado para lá e de volta (como no plugin oficial),
// com uma latência pequena e fixa: getLatencySamples().
//
// Sobreamostragem (v0.64, a «Qualidade»): com fator M (2 ou 4), o som é levado a M vezes a taxa
// do modelo e corre em M cópias dele, cada uma numa das fases (as amostras M*n + k). É o mesmo
// que correr a rede a M vezes a taxa com todos os atrasos multiplicados por M: os harmónicos e
// a resposta ficam iguais, mas as distorções das não-linearidades só dobram acima de M vezes o
// Nyquist do modelo, e o filtro da volta tira-as. Medido com o A1 e o A2: menos aliasing nas notas
// agudas com ganho alto, o dobro (ou 4x) do CPU e ~0,8 ms a 48 kHz. Os modelos "Linear" não
// distorcem: ficam a 1x.
class NamModel
{
public:
    ~NamModel();

    // Devolve nullptr e preenche 'error' se o ficheiro não for um modelo válido. 'lite' (v0.65):
    // nos modelos A2, que trazem o Lite e o Full no mesmo ficheiro, toca o Lite (menos CPU).
    static std::unique_ptr<NamModel> load (const juce::File& file, double sampleRate, int maxBlockSize, juce::String& error,
                                           int oversampling = 1, bool lite = false, int tetoAuto = 4, bool amp = true);

    // (v1.03) O que se mede em cada modelo (o volume e a distorção) fica guardado, para só demorar da primeira vez.
    // O modelo reconhece-se pelo conteúdo, esteja onde estiver. Só conta a primeira chamada (a dos testes vem antes
    // da do programa; com um File vazio, as medidas ficam só em memória); 'recomeca' esquece tudo e lê o novo.
    static void guardaMedidasEm (const juce::File& ficheiro, bool recomeca = false);

    // A partir de que distorção a Qualidade automática usa 4x (ver medeDistorcao).
    static constexpr double distorcaoMuitoGanho = 0.5;
    // (v1.23) O que o modelo gasta neste PC, medido ao carregar: a parte de um núcleo (0 a 1) a 1x, com o tamanho pedido.
    double getCusto() const { return custo; }
    // Quantas vezes o Full de um A2 gasta mais do que o Lite (medido com o nosso motor: 4,5 % contra 0,87 %).
    static constexpr double fullSobreLite = 5.2;
    // Para os testes: >= 0 usa este custo (o do Full a 1x) em vez de medir o PC, que muda de máquina para máquina.
    static std::atomic<double> custoDeTeste;
    // A distorção medida ao carregar (0 a 1; 0 nos "Linear"). Ver medeDistorcao.
    double getDistorcao() const { return distorcao; }
    // O que falta (dB) ao som deste modelo com o Corpo a 50, para ficar ao volume de sem ele.
    float getCorpoDb() const { return corpoDb; }

    void prepare (double sampleRate, int maxBlockSize);
    void process (float* data, int numSamples);   // mono, no próprio buffer, à taxa do prepare

    juce::File getFile() const { return file; }
    juce::String getName() const { return file.getFileNameWithoutExtension(); }

    // Taxa de amostragem com que o modelo foi treinado; <= 0 se o ficheiro não diz.
    double getExpectedSampleRate() const;
    // Taxa a que o modelo corre: a do treino (48 kHz se o ficheiro não diz), ou a do programa
    // nos modelos que se adaptam a qualquer taxa (os "Linear", que são só uma resposta a impulso).
    double getModelSampleRate() const { return modelRate; }
    bool isResampling() const { return resampling; }
    int getOversampling() const { return fases; }   // 1, 2 ou 4 (os "Linear" ficam sempre a 1)
    int getLatencySamples() const { return resampling ? roundTrip.getLatency() : 0; }

    // Ganho linear da saída. Num amp (v1.03) é o que põe uma guitarra sempre ao mesmo volume (volumeDeReferenciaDb,
    // ver VolumeNam.h); num pedal, ou se não der para medir, o da loudness do ficheiro (-18 dB), como no plugin oficial.
    float getOutputNormalisation() const { return outputNormalisation; }

    // O nível de entrada com que o modelo foi captado ("input_level_dbu" dos metadados): os dBu
    // que davam 0 dBFS na placa de quem o fez. NaN se o ficheiro não diz.
    double getInputLevel() const { return inputLevel; }

    // Se corre no motor AVX2 (numa DLL, nos processadores que o têm; ver NamMotor.h).
    bool usesAvx2() const;

private:
    NamModel() = default;
    void runModel (float* data, int numSamples);
    static double medeDistorcao (nam_motor::Modelo& m);
    static double medeCusto (nam_motor::Modelo& m, int bloco);
    double custo = 0.0;
    static double medeVolume (nam_motor::Modelo& m, double& corpo);   // dB, ou -200 se não der
    float corpoDb = 0.0f;
    double distorcao = 0.0;   // à taxa interna (a do modelo vezes 'fases')

    std::unique_ptr<nam_motor::Modelo> dsp;
    std::vector<std::unique_ptr<nam_motor::Modelo>> copias;   // as fases 1 a fases-1 (a 0 é o dsp)
    std::vector<std::vector<float>> faseEntrada, faseSaida;
    int fases = 1, faseAtual = 0;
    juce::File file;
    std::vector<float> input;
    int modelBlock = 0;
    float outputNormalisation = 1.0f;
    double inputLevel = std::numeric_limits<double>::quiet_NaN();
    double modelRate = 48000.0;
    bool resampling = false;
    resample::RoundTrip roundTrip;
};
