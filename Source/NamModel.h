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
class NamModel
{
public:
    ~NamModel();

    // Devolve nullptr e preenche 'error' se o ficheiro não for um modelo válido.
    static std::unique_ptr<NamModel> load (const juce::File& file, double sampleRate, int maxBlockSize, juce::String& error);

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
    int getLatencySamples() const { return resampling ? roundTrip.getLatency() : 0; }

    // Ganho linear para a saída ficar com a loudness de referência (-18 dB), como no plugin oficial.
    float getOutputNormalisation() const { return outputNormalisation; }

    // O nível de entrada com que o modelo foi captado ("input_level_dbu" dos metadados): os dBu
    // que davam 0 dBFS na placa de quem o fez. NaN se o ficheiro não diz.
    double getInputLevel() const { return inputLevel; }

    // Se corre no motor AVX2 (numa DLL, nos processadores que o têm; ver NamMotor.h).
    bool usesAvx2() const;

private:
    NamModel() = default;
    void runModel (float* data, int numSamples);   // à taxa do modelo

    std::unique_ptr<nam_motor::Modelo> dsp;
    juce::File file;
    std::vector<float> input;
    int modelBlock = 0;
    float outputNormalisation = 1.0f;
    double inputLevel = std::numeric_limits<double>::quiet_NaN();
    double modelRate = 48000.0;
    bool resampling = false;
    resample::RoundTrip roundTrip;
};
