#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Os ícones a traço dos pedais (v0.88, o aspeto «Grafite com cores»): desenhos numa caixa de 24 x 24,
// de traço redondo, um por pedal. Os nove primeiros são os da maquete final
// (docs/ui/estudo-aspeto-2026-12); os outros foram feitos no mesmo estilo.
namespace stage
{
    // Desenha o ícone do pedal 'id' (o id do PedalPill: "COMPRESSOR", "DELAY"...) dentro de 'caixa',
    // na cor dada. Um id sem ícone leva um círculo com um ponto.
    void desenhaIcone (juce::Graphics&, const juce::String& id, juce::Rectangle<float> caixa, juce::Colour cor);
    // O altifalante da linha de cada canal na Coluna.
    void desenhaIconeColuna (juce::Graphics&, juce::Rectangle<float> caixa, juce::Colour cor);
}
