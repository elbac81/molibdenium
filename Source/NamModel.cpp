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

    model->prepare (sampleRate, maxBlockSize);
    return model;
}

void NamModel::prepare (double sampleRate, int maxBlockSize)
{
    maxBlock = juce::jmax (1, maxBlockSize);
    input.assign ((size_t) maxBlock, 0.0f);
    dsp->Reset (sampleRate, maxBlock);   // também "aquece" o modelo, para não arrancar com ruído
}

double NamModel::getExpectedSampleRate() const
{
    return dsp->GetExpectedSampleRate();
}

bool NamModel::sampleRateMatches (double sampleRate) const
{
    const double expected = getExpectedSampleRate();
    return expected <= 0.0 || dsp->SupportsArbitrarySampleRate() || std::abs (expected - sampleRate) < 1.0;
}

void NamModel::process (float* data, int numSamples)
{
    // Em pedaços de no máximo maxBlock amostras, que é o que o modelo preparou.
    for (int offset = 0; offset < numSamples; offset += maxBlock)
    {
        const int n = juce::jmin (maxBlock, numSamples - offset);
        std::copy (data + offset, data + offset + n, input.begin());

        float* in = input.data();
        float* out = data + offset;
        dsp->process (&in, &out, n);

        for (int i = 0; i < n; ++i)
            out[i] *= outputNormalisation;
    }
}
