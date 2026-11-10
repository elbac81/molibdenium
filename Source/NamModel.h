#pragma once

#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

namespace nam { class DSP; }

// Um modelo NAM (Neural Amp Modeler) carregado de um ficheiro .nam.
// Carregar e preparar fora da thread de áudio; process() é seguro em tempo real.
class NamModel
{
public:
    ~NamModel();

    // Devolve nullptr e preenche 'error' se o ficheiro não for um modelo válido.
    static std::unique_ptr<NamModel> load (const juce::File& file, double sampleRate, int maxBlockSize, juce::String& error);

    void prepare (double sampleRate, int maxBlockSize);
    void process (float* data, int numSamples);   // mono, no próprio buffer

    juce::File getFile() const { return file; }
    juce::String getName() const { return file.getFileNameWithoutExtension(); }

    // Taxa de amostragem com que o modelo foi treinado (quase sempre 48 kHz); <= 0 se não diz.
    double getExpectedSampleRate() const;
    bool sampleRateMatches (double sampleRate) const;

    // Ganho linear para a saída ficar com a loudness de referência (-18 dB), como no plugin oficial.
    float getOutputNormalisation() const { return outputNormalisation; }

private:
    NamModel() = default;

    std::unique_ptr<nam::DSP> dsp;
    juce::File file;
    std::vector<float> input;
    int maxBlock = 0;
    float outputNormalisation = 1.0f;
};
