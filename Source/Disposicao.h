#pragma once

#include <juce_graphics/juce_graphics.h>
#include <vector>

// As preferências do ecrã (v0.36, ecrã novo): o ambiente de cores, os estilos de potenciómetro (v0.37),
// o aspeto do amp e da coluna (v0.38) e a poupança de CPU. Uma só para
// o programa, em Documentos\Tonedraw\Palco.json. (Até à v0.35 guardava também a disposição dos
// mosaicos, os estilos e os temas, que saíram com o ecrã novo: um ficheiro antigo lê-se na mesma e
// só fica a poupança.) Os pedais que estão em cada fila são do som e vão no estado e nos presets
// (ver BactoneProcessor::getNaFila).
namespace disposicao
{
    // Os ambientes de cores (o utilizador não mexe em cores soltas: escolhe um destes).
    struct Ambiente { const char* id; const char* nome; };
    const std::vector<Ambiente>& ambientes();   // v0.88: "grafite" (o de origem); v0.83: "carvao", "aluminio", "oled"
    bool ambienteExiste (const juce::String& id);
    // O fundo do ecrã (v0.83): liso ou uma das fotografias, sempre escurecida a 80 %.
    struct Fundo { const char* id; const char* nome; };
    const std::vector<Fundo>& fundos();   // "liso", "madeira", "metal"
    bool fundoExiste (const juce::String& id);

    // Os estilos de potenciómetro (v0.37), pela ordem de stage::EstiloPot: o clássico e os seis.
    struct EstiloPot { const char* id; const char* nome; };
    const std::vector<EstiloPot>& estilosPot();
    int indiceDoEstiloPot (const juce::String& id);   // -1 se não existe

    // O aspeto do amp e da coluna (v0.38): «Ler ao longe» (o de origem: faixa escura, o canal e os
    // botões grandes, a coluna numa etiqueta) ou o clássico (os dois cartões da v0.36).
    struct VistaAmp { const char* id; const char* nome; };
    const std::vector<VistaAmp>& vistasAmp();   // "longe" (o de origem), "classico"
    int indiceDaVistaAmp (const juce::String& id);   // -1 se não existe

    struct Disposicao
    {
        juce::String ambiente = "grafite";   // v0.88: sempre o Grafite (antes o Carvão)
        juce::String fundo = "liso";      // v0.83 (ver fundos); v0.85 sempre madeira; v0.88 sempre liso
        // v0.37: o estilo dos botões; v0.69 a v0.87 sempre «Arco e ponteiro»; v0.88: «aparelho» (o de
        // origem) ou «arco» (o anel com o número dentro), o mesmo no amp e nos pedais.
        juce::String potAmp = "aparelho", potPedais = "aparelho";
        juce::String vistaAmp = "longe";   // v0.38: "longe" ou "classico" (ver vistasAmp)
        bool poupanca = false;           // v0.34: a poupança de CPU (ver BactoneProcessor::setPoupanca)
        // v1.29: as gavetas com os parâmetros simples ou todos (pedido do utilizador: «simple parameters, full parameters», universal e em cada
        // pedal). simplesExcecoes: os pedais ao contrário do universal.
        bool simples = false;
        juce::StringArray simplesExcecoes;
        bool dicas = true;               // v1.16: as dicas ao parar o rato num botão (pedido do utilizador: poder desligá-las)
        juce::String guitarraDaMedida;   // v1.08: a DI com que se mede o volume dos patches (vazio: a do Tonedraw)
        juce::String youtube;            // v1.08: a última página do separador YOUTUBE
        bool poupancaSugerida = false;   // já se sugeriu ligá-la (com o CPU alto): não se volta a perguntar
        bool ladoRecolhido = false;      // v0.67: o painel do lado (presets, NAM, IR) recolhido

        static Disposicao porOmissao() { return {}; }

        // Lê de um ficheiro (o que não se ler, ou não existir, fica como por omissão).
        static Disposicao le (const juce::File&);
        bool grava (const juce::File&) const;
        juce::var paraVar() const;
        static Disposicao deVar (const juce::var&);
    };

    juce::File ficheiro();   // Documentos\Tonedraw\Palco.json
}
