#pragma once

#include "Lingua.h"

// Ajuda dentro do programa (v0.34): o texto do «?» de cada painel AJUSTAR e a descrição de cada
// botão (aparece ao passar o rato por cima). Todos os textos estão em Ajuda.cpp, em português e
// em inglês, ligados pela chave do painel ("OVERDRIVE", "CLEAN"...) ou pelo id do parâmetro.
// Só a interface os pede (reservam memória).
namespace ajuda
{
    // O texto de um painel (2 a 5 frases): para que serve o efeito. Vazio se não houver.
    juce::String painel (const juce::String& chave, lingua::Lingua);
    juce::String painel (const juce::String& chave);   // na língua em uso

    // O que faz um botão (uma ou duas frases). Vazio se não houver.
    juce::String parametro (const juce::String& id, lingua::Lingua);
    juce::String parametro (const juce::String& id);   // na língua em uso
}
