#include "NamModel.h"
#include "Lingua.h"
#include "NamMotor.h"

#include <array>
#include <cmath>

namespace
{
    constexpr double referenceLoudnessDb = -18.0;
}

NamModel::~NamModel() = default;

std::unique_ptr<NamModel> NamModel::load (const juce::File& file, double sampleRate, int maxBlockSize, juce::String& error,
                                          int oversampling, bool lite)
{
    if (! file.existsAsFile())
    {
        error = lingua::T ("O ficheiro não existe.");
        return nullptr;
    }

    std::unique_ptr<NamModel> model (new NamModel());
    model->file = file;
    const double tamanho = lite ? 0.0 : 1.0;   // nos A2: o Lite ou o Full
    model->dsp = nam_motor::carrega (file, error, nam_motor::Motor::automatico, tamanho);   // o AVX2, se o PC o tiver (ver NamMotor.h)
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

    // As outras fases: o mesmo ficheiro, no mesmo motor (o som tem de ser igual nas M cópias).
    model->fases = model->dsp->qualquerTaxa() ? 1 : (oversampling >= 4 ? 4 : oversampling >= 2 ? 2 : 1);
    for (int k = 1; k < model->fases; ++k)
    {
        juce::String erroCopia;
        auto copia = nam_motor::carrega (file, erroCopia, model->dsp->motor(), tamanho);
        if (copia == nullptr)
        {
            model->fases = 1;   // não devia acontecer (o ficheiro já carregou uma vez): fica a 1x
            model->copias.clear();
            break;
        }
        model->copias.push_back (std::move (copia));
    }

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
    modelRate = dsp->qualquerTaxa() ? sampleRate : trained;

    // A taxa interna: a do modelo vezes as fases. Só se reamostra se não for a do programa (um
    // modelo de 48 kHz a 2x num programa a 96 kHz corre as duas fases sem filtros).
    const double interna = modelRate * fases;
    resampling = std::abs (interna - sampleRate) >= 0.5;
    int bloco = maxBlock;
    if (resampling)
    {
        roundTrip.prepare (sampleRate, interna, maxBlock);
        bloco = roundTrip.getMaxInnerBlock();
    }

    // Cada fase recebe no máximo uma em cada 'fases' amostras de um pedaço (e mais uma).
    modelBlock = fases > 1 ? bloco / fases + 1 : bloco;
    input.assign ((size_t) modelBlock, 0.0f);
    faseEntrada.assign ((size_t) fases, std::vector<float> ((size_t) modelBlock, 0.0f));
    faseSaida.assign ((size_t) fases, std::vector<float> ((size_t) modelBlock, 0.0f));
    faseAtual = 0;
    dsp->reset (modelRate, modelBlock);   // também "aquece" o modelo, para não arrancar com ruído
    for (auto& copia : copias)
        copia->reset (modelRate, modelBlock);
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
    // Em pedaços de no máximo modelBlock amostras (por fase), que é o que o modelo preparou.
    const int pedaco = fases > 1 ? (modelBlock - 1) * fases : modelBlock;
    for (int offset = 0; offset < numSamples; offset += pedaco)
    {
        const int n = juce::jmin (pedaco, numSamples - offset);
        float* out = data + offset;
        if (fases == 1)
        {
            std::copy (data + offset, data + offset + n, input.begin());
            dsp->process (input.data(), out, n);
        }
        else
        {
            // Cada amostra vai para a cópia da sua fase; as saídas voltam a entrelaçar-se.
            std::array<int, 4> conta {};
            for (int i = 0, k = faseAtual; i < n; ++i, k = (k + 1 == fases ? 0 : k + 1))
                faseEntrada[(size_t) k][(size_t) conta[(size_t) k]++] = out[i];
            for (int k = 0; k < fases; ++k)
                if (conta[(size_t) k] > 0)
                    (k == 0 ? dsp : copias[(size_t) (k - 1)])->process (faseEntrada[(size_t) k].data(), faseSaida[(size_t) k].data(), conta[(size_t) k]);
            conta.fill (0);
            for (int i = 0, k = faseAtual; i < n; ++i, k = (k + 1 == fases ? 0 : k + 1))
                out[i] = faseSaida[(size_t) k][(size_t) conta[(size_t) k]++];
            faseAtual = (faseAtual + n) % fases;
        }

        // Um modelo com pesos muito grandes (ou que diverge) pode dar infinitos ou NaN: um só
        // valor desses estragava o resto da cadeia (o delay e o reverb guardam-no). Fica silêncio.
        for (int i = 0; i < n; ++i)
        {
            const float y = out[i] * outputNormalisation;
            out[i] = std::isfinite (y) ? y : 0.0f;
        }
    }
}
