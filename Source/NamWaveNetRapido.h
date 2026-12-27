#pragma once

#include <atomic>

// Ver NamWaveNetRapido.cpp. Verdadeiro: os modelos que se carregarem a seguir usam o código de origem do NAM (só para
// comparar, nos testes).
namespace tonedraw
{
    extern std::atomic<bool> namDeOrigem;
    // Há motor rápido nesta máquina? (x86 com SSE2 ou AVX2; nos Macs com chip Apple não: corre o código de origem.)
    bool namRapidoExiste();
}
