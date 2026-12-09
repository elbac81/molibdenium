#pragma once

// A fronteira entre o programa e a DLL do motor NAM com AVX2 (ver NamMotor.h). Só C: a DLL tem o
// seu próprio runtime do Visual C++ (/MT), por isso nada de objetos de C++, exceções nem memória
// a passar de um lado para o outro. Um modelo é um ponteiro opaco, criado e apagado pela DLL.
extern "C"
{
    struct TonedrawNamApi
    {
        int versao;
        // nullptr se o ficheiro não for um modelo válido; a razão fica em 'erro' (UTF-8).
        // 'tamanho': o dos modelos A2, de 0 (o Lite) a 1 (o Full); os outros não mudam (versão 2).
        void* (*carrega) (const wchar_t* ficheiro, double tamanho, char* erro, int tamanhoDoErro);
        void (*apaga) (void* modelo);
        int (*temLoudness) (void* modelo);
        double (*loudness) (void* modelo);
        int (*temNivelDeEntrada) (void* modelo);
        double (*nivelDeEntrada) (void* modelo);
        double (*taxaEsperada) (void* modelo);
        int (*qualquerTaxa) (void* modelo);
        void (*reset) (void* modelo, double taxa, int blocoMaximo);
        void (*process) (void* modelo, float* entrada, float* saida, int numAmostras);
    };

    // A única função que a DLL exporta: devolve nullptr se não souber falar esta versão.
    typedef const TonedrawNamApi* (*TonedrawNamApiFn) (int versao);
}

// 2 (v0.65): o carrega leva o tamanho dos modelos A2. Uma DLL antiga não fala a 2 e fica o motor
// normal (as duas vão sempre juntas no zip e na atualização).
#define TONEDRAW_NAM_API_VERSAO 2
#define TONEDRAW_NAM_API_FUNCAO "tonedraw_nam_api"
