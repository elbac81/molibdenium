#pragma once

#include <juce_graphics/juce_graphics.h>
#include <vector>

// A disposição do Palco, que o utilizador muda no modo Editar: filas de mosaicos, cada fila com
// a sua altura e cada mosaico com a sua largura e a sua cor, os mosaicos escondidos e o tema.
// Uma só para o programa, em Documentos\Molibdenium\Palco.json.
namespace disposicao
{
    struct Mosaico
    {
        juce::String id;            // "CLEAN", "FUZZ", "OUTPUT"... (ver ids())
        float largura = 1.0f;       // relativa aos outros da mesma fila
        juce::String cor;           // um id da paleta ("azul"...); vazio: a cor de sempre
    };

    struct Fila
    {
        float altura = 1.0f;        // relativa às outras filas
        std::vector<Mosaico> mosaicos;
    };

    struct Disposicao
    {
        juce::String tema = "escuro";   // ver temas()
        std::vector<Fila> filas;
        juce::StringArray escondidos;

        // A disposição de sempre: os canais e a cabine em cima, três filas de cinco por baixo.
        static Disposicao porOmissao();

        // Todos os mosaicos que existem, pela ordem por omissão.
        static const juce::StringArray& ids();

        // Lê de um ficheiro (o que não se ler, ou não existir, fica como por omissão) e arruma.
        static Disposicao le (const juce::File&);
        bool grava (const juce::File&) const;
        juce::var paraVar() const;
        static Disposicao deVar (const juce::var&);

        // Tira os mosaicos desconhecidos e os repetidos, junta à última fila os que faltam (de uma
        // versão nova), tira as filas vazias e põe as larguras e alturas dentro dos limites.
        void arruma();

        Mosaico* procura (const juce::String& id);
        bool visivel (const juce::String& id) const;

        // Põe o mosaico na fila 'fila', antes do que está na posição 'posicao' (no fim, se for
        // maior). fila == filas.size(): numa fila nova, no fim. Também serve para mostrar um escondido.
        bool move (const juce::String& id, int fila, int posicao);
        bool esconde (const juce::String& id);
    };

    constexpr float larguraMinima = 0.3f, larguraMaxima = 5.0f;
    constexpr float alturaMinima = 0.4f, alturaMaxima = 4.0f;

    // Paleta para a cor de cada mosaico.
    struct Cor { const char* id; const char* nome; juce::uint32 argb; };
    const std::vector<Cor>& paleta();
    juce::Colour corDe (const juce::String& id);   // transparente se não é da paleta

    // Temas: "escuro", "claro" e "contraste".
    struct Tema { const char* id; const char* nome; };
    const std::vector<Tema>& temas();

    juce::File ficheiro();   // Documentos\Molibdenium\Palco.json
}
