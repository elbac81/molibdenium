#pragma once

#include <juce_core/juce_core.h>

// Quantos altifalantes tem a coluna de uma IR (v0.37, fase 3 do ecrã novo): o cartão da coluna
// desenha 1, 2 ou 4. Lê-se do nome do ficheiro (4x12, 2 x 12, 1x10, 412, 212, 112, 410...), e, se
// o nome nada disser, das pastas onde está (duas acima) e dos metadados do WAV (os textos do INFO
// e da descrição). Sem nenhuma pista: uma coluna 4x12 genérica.
namespace coluna
{
    struct Altifalantes
    {
        int n = 4;              // quantos tem a coluna (1 a 8)
        int polegadas = 12;     // o tamanho de cada um (8, 10, 12 ou 15)
        bool sabido = false;    // false: não havia pistas (a coluna genérica)
        bool operator== (const Altifalantes& o) const { return n == o.n && polegadas == o.polegadas && sabido == o.sabido; }
        bool operator!= (const Altifalantes& o) const { return ! (*this == o); }
    };

    // De um texto (o nome, uma pasta, um comentário). Sem padrão: sabido = false.
    Altifalantes doTexto (const juce::String&);
    // De um ficheiro de IR: o nome, depois as pastas, depois os metadados.
    Altifalantes daIr (const juce::File&);
    // Os que se desenham: 1, 2 ou 4 (3 e mais de 4 desenham-se como 4).
    int desenhados (const Altifalantes&);
    // «4x12» (vazio se não se sabe).
    juce::String formato (const Altifalantes&);
}
