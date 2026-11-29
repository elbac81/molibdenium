#include "NamModel.h"
#include "Lingua.h"
#include "NamMotor.h"

#include <cmath>

namespace
{
    constexpr double referenceLoudnessDb = -18.0;
}

NamModel::~NamModel() = default;

std::unique_ptr<NamModel> NamModel::load (const juce::File& file, double sampleRate, int maxBlockSize, juce::String& error)
{
    if (! file.existsAsFile())
    {
        error = lingua::T ("O ficheiro não existe.");
        return nullptr;
    }

    std::unique_ptr<NamModel> model (new NamModel());
    model->file = file;
    model->dsp = nam_motor::carrega (file, error);   // o motor AVX2, se o PC o tiver (ver NamMotor.h)
    if (model->dsp == nullptr)
    {
        // O motor diz "Modelo inválido." ou "Modelo inválido: <razão da biblioteca, em inglês>".
        const auto invalido = juce::String::fromUTF8 ("Modelo inválido");
        if (error.isEmpty() || error == invalido + ".")
            error = lingua::T ("Modelo inválido.");
        else if (error.startsWith (invalido + ": "))
            error = lingua::T ("Modelo inválido: {razao}").replace ("{razao}", error.fromFirstOccurrenceOf (": ", false, false));
        return nullptr;
    }

    if (model->dsp->temLoudness())
        model->outputNormalisation = (float) std::pow (10.0, (referenceLoudnessDb - model->dsp->loudness()) / 20.0);
    if (model->dsp->temNivelDeEntrada() && std::isfinite (model->dsp->nivelDeEntrada()))
        model->inputLevel = model->dsp->nivelDeEntrada();

    model->prepare (sampleRate, maxBlockSize);
    return model;
}

bool NamModel::usesAvx2() const
{
    return dsp->motor() == nam_motor::Motor::avx2;
}

void NamModel::prepare (double sampleRate, int maxBlockSize)
{
    const int maxBlock = juce::jmax (1, maxBlockSize);

    // Os modelos que não dizem a taxa foram treinados a 48 kHz (o plugin oficial assume o mesmo).
    const double expected = getExpectedSampleRate();
    const double trained = expected > 0.0 ? expected : 48000.0;
    resampling = ! dsp->qualquerTaxa() && std::abs (trained - sampleRate) >= 0.5;
    modelRate = resampling ? trained : sampleRate;

    if (resampling)
    {
        roundTrip.prepare (sampleRate, modelRate, maxBlock);
        modelBlock = roundTrip.getMaxInnerBlock();
    }
    else
        modelBlock = maxBlock;

    input.assign ((size_t) modelBlock, 0.0f);
    dsp->reset (modelRate, modelBlock);   // também "aquece" o modelo, para não arrancar com ruído
}

double NamModel::getExpectedSampleRate() const
{
    return dsp->taxaEsperada();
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

        float* out = data + offset;
        dsp->process (input.data(), out, n);

        // Um modelo com pesos muito grandes (ou que diverge) pode dar infinitos ou NaN: um só
        // valor desses estragava o resto da cadeia (o delay e o reverb guardam-no). Fica silêncio.
        for (int i = 0; i < n; ++i)
        {
            const float y = out[i] * outputNormalisation;
            out[i] = std::isfinite (y) ? y : 0.0f;
        }
    }
}
