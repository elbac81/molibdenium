#pragma once

#include <juce_core/juce_core.h>
#include <memory>

// O motor dos modelos NAM: o NeuralAmpModelerCore, compilado de duas maneiras.
//   - normal: dentro do programa, corre em qualquer PC de 64 bits;
//   - AVX2: numa DLL à parte (Tonedraw-NAM-AVX2.dll, ao lado do programa e dentro do VST3),
//     compilada com /arch:AVX2 /fp:fast. Gasta 30 a 40% menos CPU nos modelos A2 e cerca de 45%
//     menos nos A1, com o mesmo som (diferença abaixo de -100 dB). Só se usa num processador com
//     AVX2 e FMA (quase todos desde 2013-2015) e se a DLL estiver lá; senão, o normal.
// Num só binário não dava: o linker junta as funções inline (do Eigen e da biblioteca padrão) das
// duas compilações, e uma delas, compilada com AVX2, podia correr num PC sem AVX2 e rebentar.
// Para obrigar ao motor normal (por exemplo, para despistar um problema): a variável de ambiente
// TONEDRAW_NAM_MOTOR=normal.
namespace nam_motor
{
    enum class Motor { automatico, normal, avx2 };

    class Modelo
    {
    public:
        virtual ~Modelo() = default;
        virtual Motor motor() const = 0;
        virtual bool temLoudness() const = 0;
        virtual double loudness() const = 0;
        virtual bool temNivelDeEntrada() const = 0;
        virtual double nivelDeEntrada() const = 0;
        virtual double taxaEsperada() const = 0;
        virtual bool qualquerTaxa() const = 0;
        virtual void reset (double taxa, int blocoMaximo) = 0;              // fora da thread de áudio
        virtual void process (float* entrada, float* saida, int numAmostras) = 0;   // tempo real
    };

    // nullptr e a razão em 'erro' se o ficheiro não for um modelo válido. Com Motor::avx2 sem AVX2
    // (ou sem a DLL), carrega no normal: ver Modelo::motor(). 'tamanho' (v0.65): o dos modelos A2,
    // que trazem o Lite e o Full no mesmo ficheiro; 0 = o Lite, 1 = o Full. Os outros não mudam.
    std::unique_ptr<Modelo> carrega (const juce::File& ficheiro, juce::String& erro, Motor preferido = Motor::automatico,
                                     double tamanho = 1.0);

    bool processadorTemAvx2();   // AVX2, FMA e o resto do /arch:AVX2, e o Windows a guardar os registos de 256 bits
    bool dllAvx2Pronta();        // o processador tem AVX2 e a DLL carregou, na versão certa
}
