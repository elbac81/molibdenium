#include "NamModel.h"

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/container.h"
#include "NAM/convnet.h"
#include "NAM/linear.h"
#include "NAM/lstm.h"
#include "NAM/sequential.h"
#include "NAM/wavenet/model.h"

#include <cmath>

namespace
{
    constexpr double referenceLoudnessDb = -18.0;

    // Cada arquitetura do NAM regista-se com um objeto estático no seu próprio .cpp. Numa
    // biblioteca estática, o linker deita fora os .cpp que ninguém referencia, e o registo
    // perde-se ("No config parser registered for architecture"). Referenciar aqui as funções
    // create_config obriga o linker a incluí-los.
    using CreateConfig = std::unique_ptr<nam::ModelConfig> (*) (const nlohmann::json&, double);
    [[maybe_unused]] volatile CreateConfig architectures[] = {
        &nam::wavenet::create_config,
        &nam::linear::create_config,
        &nam::convnet::create_config,
        &nam::lstm::create_config,
        &nam::container::create_config,
        &nam::sequential::create_config,
    };
}

NamModel::~NamModel() = default;

std::unique_ptr<NamModel> NamModel::load (const juce::File& file, double sampleRate, int maxBlockSize, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = juce::String::fromUTF8 ("O ficheiro não existe.");
        return nullptr;
    }

    std::unique_ptr<NamModel> model (new NamModel());
    model->file = file;

    try
    {
        model->dsp = nam::get_dsp (std::filesystem::path (file.getFullPathName().toWideCharPointer()));
    }
    catch (const std::exception& e)
    {
        error = juce::String::fromUTF8 ("Modelo inválido: ") + juce::String::fromUTF8 (e.what());
        return nullptr;
    }
    catch (...)
    {
        error = juce::String::fromUTF8 ("Modelo inválido.");
        return nullptr;
    }

    if (model->dsp == nullptr)
    {
        error = juce::String::fromUTF8 ("Modelo inválido.");
        return nullptr;
    }

    if (model->dsp->HasLoudness())
        model->outputNormalisation = (float) std::pow (10.0, (referenceLoudnessDb - model->dsp->GetLoudness()) / 20.0);
    if (model->dsp->HasInputLevel() && std::isfinite (model->dsp->GetInputLevel()))
        model->inputLevel = model->dsp->GetInputLevel();

    model->prepare (sampleRate, maxBlockSize);
    return model;
}

void NamModel::prepare (double sampleRate, int maxBlockSize)
{
    const int maxBlock = juce::jmax (1, maxBlockSize);

    // Os modelos que não dizem a taxa foram treinados a 48 kHz (o plugin oficial assume o mesmo).
    const double expected = getExpectedSampleRate();
    const double trained = expected > 0.0 ? expected : 48000.0;
    resampling = ! dsp->SupportsArbitrarySampleRate() && std::abs (trained - sampleRate) >= 0.5;
    modelRate = resampling ? trained : sampleRate;

    if (resampling)
    {
        roundTrip.prepare (sampleRate, modelRate, maxBlock);
        modelBlock = roundTrip.getMaxInnerBlock();
    }
    else
        modelBlock = maxBlock;

    input.assign ((size_t) modelBlock, 0.0f);
    dsp->Reset (modelRate, modelBlock);   // também "aquece" o modelo, para não arrancar com ruído
}

double NamModel::getExpectedSampleRate() const
{
    return dsp->GetExpectedSampleRate();
}

void NamModel::process (float* data, int numSamples)
{
    if (resampling)
        roundTrip.process (data, numSamples, [this] (float* x, int n) { runModel (x, n); });
    else
        runModel (data, numSamples);
}

void NamModel::runModel (float* data, int numSamples)
{
    // Em pedaços de no máximo modelBlock amostras, que é o que o modelo preparou.
    for (int offset = 0; offset < numSamples; offset += modelBlock)
    {
        const int n = juce::jmin (modelBlock, numSamples - offset);
        std::copy (data + offset, data + offset + n, input.begin());

        float* in = input.data();
        float* out = data + offset;
        dsp->process (&in, &out, n);

        for (int i = 0; i < n; ++i)
            out[i] *= outputNormalisation;
    }
}
