// A DLL do motor NAM com AVX2 (Tonedraw-NAM-AVX2.dll): o NeuralAmpModelerCore compilado com
// /arch:AVX2 /fp:fast, à parte do programa. Ver NamMotor.h (porquê numa DLL) e NamMotorApi.h (a
// fronteira, só em C). O programa só a carrega num processador com AVX2 e FMA.

#include "NamMotorApi.h"
#include "NamMotorImpl.h"

#include <cstring>

namespace
{
    nam::DSP* dsp (void* modelo) { return static_cast<nam::DSP*> (modelo); }

    void* carrega (const wchar_t* ficheiro, double tamanho, char* erro, int tamanhoDoErro)
    {
        std::string razao;
        auto modelo = carregaDsp (std::filesystem::path (ficheiro), razao, tamanho);
        if (modelo == nullptr && erro != nullptr && tamanhoDoErro > 0)
            strncpy_s (erro, (size_t) tamanhoDoErro, razao.c_str(), _TRUNCATE);
        return modelo.release();
    }

    void apaga (void* modelo) { delete dsp (modelo); }
    int temLoudness (void* modelo) { return dsp (modelo)->HasLoudness() ? 1 : 0; }
    double loudness (void* modelo) { return dsp (modelo)->GetLoudness(); }
    int temNivelDeEntrada (void* modelo) { return dsp (modelo)->HasInputLevel() ? 1 : 0; }
    double nivelDeEntrada (void* modelo) { return dsp (modelo)->GetInputLevel(); }
    double taxaEsperada (void* modelo) { return dsp (modelo)->GetExpectedSampleRate(); }
    int qualquerTaxa (void* modelo) { return dsp (modelo)->SupportsArbitrarySampleRate() ? 1 : 0; }

    void reset (void* modelo, double taxa, int blocoMaximo)
    {
        try { dsp (modelo)->Reset (taxa, blocoMaximo); }
        catch (...) {}   // nenhuma exceção atravessa a fronteira em C
    }

    void process (void* modelo, float* entrada, float* saida, int numAmostras)
    {
        dsp (modelo)->process (&entrada, &saida, numAmostras);
    }

    const TonedrawNamApi api {
        TONEDRAW_NAM_API_VERSAO,
        &carrega, &apaga, &temLoudness, &loudness, &temNivelDeEntrada, &nivelDeEntrada,
        &taxaEsperada, &qualquerTaxa, &reset, &process,
    };
}

extern "C" __declspec (dllexport) const TonedrawNamApi* tonedraw_nam_api (int versao)
{
    return versao == TONEDRAW_NAM_API_VERSAO ? &api : nullptr;
}
