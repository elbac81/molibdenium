#include "NamMotor.h"
#include "NamMotorApi.h"
#include "NamMotorImpl.h"

#if JUCE_WINDOWS && (defined (_M_X64) || defined (_M_AMD64))
 #include <intrin.h>
 #define TONEDRAW_X64_WINDOWS 1
#endif

namespace nam_motor
{
namespace
{
    // O motor normal: o NeuralAmpModelerCore compilado com o programa.
    class ModeloNormal final : public Modelo
    {
    public:
        explicit ModeloNormal (std::unique_ptr<nam::DSP> d) : dsp (std::move (d)) {}
        Motor motor() const override { return Motor::normal; }
        bool temLoudness() const override { return dsp->HasLoudness(); }
        double loudness() const override { return dsp->GetLoudness(); }
        bool temNivelDeEntrada() const override { return dsp->HasInputLevel(); }
        double nivelDeEntrada() const override { return dsp->GetInputLevel(); }
        double taxaEsperada() const override { return dsp->GetExpectedSampleRate(); }
        bool qualquerTaxa() const override { return dsp->SupportsArbitrarySampleRate(); }
        void reset (double taxa, int blocoMaximo) override { dsp->Reset (taxa, blocoMaximo); }
        void process (float* entrada, float* saida, int numAmostras) override { dsp->process (&entrada, &saida, numAmostras); }

    private:
        std::unique_ptr<nam::DSP> dsp;
    };

    // O motor AVX2: o mesmo código, na DLL, atrás da fronteira em C.
    class ModeloAvx2 final : public Modelo
    {
    public:
        ModeloAvx2 (const TonedrawNamApi& a, void* m) : api (a), modelo (m) {}
        ~ModeloAvx2() override { api.apaga (modelo); }
        Motor motor() const override { return Motor::avx2; }
        bool temLoudness() const override { return api.temLoudness (modelo) != 0; }
        double loudness() const override { return api.loudness (modelo); }
        bool temNivelDeEntrada() const override { return api.temNivelDeEntrada (modelo) != 0; }
        double nivelDeEntrada() const override { return api.nivelDeEntrada (modelo); }
        double taxaEsperada() const override { return api.taxaEsperada (modelo); }
        bool qualquerTaxa() const override { return api.qualquerTaxa (modelo) != 0; }
        void reset (double taxa, int blocoMaximo) override { api.reset (modelo, taxa, blocoMaximo); }
        void process (float* entrada, float* saida, int numAmostras) override { api.process (modelo, entrada, saida, numAmostras); }

    private:
        const TonedrawNamApi& api;
        void* modelo;
    };

    const TonedrawNamApi* apiAvx2()
    {
       #if TONEDRAW_X64_WINDOWS && defined (TONEDRAW_NAM_AVX2_DLL)
        static const TonedrawNamApi* const api = []() -> const TonedrawNamApi*
        {
            if (! processadorTemAvx2())
                return nullptr;
            // Ao lado do programa, ou do .vst3 dentro do pacote do plugin (no plugin, o
            // currentExecutableFile do JUCE é o próprio .vst3, não o programa de gravação).
            const auto dll = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile (TONEDRAW_NAM_AVX2_DLL);
            if (! dll.existsAsFile())
                return nullptr;
            // Nunca se fecha: um modelo pode viver até ao fim do programa.
            auto* biblioteca = new juce::DynamicLibrary();
            if (biblioteca->open (dll.getFullPathName()))
                if (auto funcao = (TonedrawNamApiFn) biblioteca->getFunction (TONEDRAW_NAM_API_FUNCAO))
                    if (const auto* a = funcao (TONEDRAW_NAM_API_VERSAO))
                        return a;
            delete biblioteca;
            return nullptr;
        }();
        return api;
       #else
        return nullptr;
       #endif
    }
}

bool processadorTemAvx2()
{
   #if TONEDRAW_X64_WINDOWS
    int r[4];
    __cpuid (r, 0);
    if (r[0] < 7)
        return false;
    __cpuid (r, 1);
    const auto ecx1 = (unsigned) r[2];
    const bool fma = ecx1 & (1u << 12), movbe = ecx1 & (1u << 22), osxsave = ecx1 & (1u << 27),
               avx = ecx1 & (1u << 28), f16c = ecx1 & (1u << 29);
    if (! (fma && movbe && osxsave && avx && f16c))
        return false;
    if ((_xgetbv (0) & 6) != 6)
        return false;   // o Windows não guarda os registos YMM: não se pode usar AVX
    __cpuidex (r, 7, 0);
    const auto ebx7 = (unsigned) r[1];
    const bool bmi1 = ebx7 & (1u << 3), avx2 = ebx7 & (1u << 5), bmi2 = ebx7 & (1u << 8);
    __cpuid (r, (int) 0x80000001);
    const bool lzcnt = ((unsigned) r[2]) & (1u << 5);
    // O /arch:AVX2 do MSVC pode usar também FMA, F16C, MOVBE, BMI1/2 e LZCNT: todos os
    // processadores com AVX2 os têm, mas uma máquina virtual pode esconder algum.
    return avx2 && bmi1 && bmi2 && lzcnt;
   #else
    return false;
   #endif
}

bool dllAvx2Pronta()
{
    return apiAvx2() != nullptr;
}

std::unique_ptr<Modelo> carrega (const juce::File& ficheiro, juce::String& erro, Motor preferido, double tamanho)
{
    if (preferido == Motor::automatico)
        preferido = juce::SystemStats::getEnvironmentVariable ("TONEDRAW_NAM_MOTOR", {}).trim().equalsIgnoreCase ("normal")
                        ? Motor::normal : Motor::avx2;

    const std::filesystem::path caminho (ficheiro.getFullPathName().toWideCharPointer());
   #if TONEDRAW_X64_WINDOWS
    if (preferido == Motor::avx2)
    {
        if (const auto* api = apiAvx2())
        {
            char razao[512] = {};
            if (void* modelo = api->carrega (caminho.c_str(), tamanho, razao, (int) sizeof (razao)))
                return std::make_unique<ModeloAvx2> (*api, modelo);
            erro = juce::String::fromUTF8 (razao);   // o ficheiro não serve: o motor normal diria o mesmo
            return nullptr;
        }
    }
   #else
    juce::ignoreUnused (preferido);
   #endif

    std::string razao;
    auto dsp = carregaDsp (caminho, razao, tamanho);
    if (dsp == nullptr)
    {
        erro = juce::String::fromUTF8 (razao.c_str());
        return nullptr;
    }
    return std::make_unique<ModeloNormal> (std::move (dsp));
}
}
