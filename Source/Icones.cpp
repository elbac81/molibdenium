#include "Icones.h"
#include <map>
#include <vector>

namespace stage
{
namespace
{
    // Uma parte de um ícone: um caminho de SVG (a traço) ou um círculo cheio; alfa = a opacidade.
    struct Parte
    {
        const char* caminho;    // nullptr: é um círculo
        float cx, cy, r;        // o círculo (cheio)
        float alfa;
    };
    using Icone = std::vector<Parte>;

    const std::map<juce::String, Icone>& icones()
    {
        static const std::map<juce::String, Icone> lista {
            { "COMPRESSOR", { { "M3 12h7M7 9l3 3-3 3M21 12h-7M17 9l-3 3 3 3", 0, 0, 0, 1.0f }, { "M12 5v14", 0, 0, 0, 0.45f } } },
            { "OCTAVER",    { { "M3 8q2.25-6 4.5 0t4.5 0 4.5 0 4.5 0", 0, 0, 0, 1.0f }, { "M3 17q4.5-8 9 0t9 0", 0, 0, 0, 1.0f } } },
            { "OVERDRIVE",  { { "M2.5 12l3-6h4.5l4 12h4.5l3-6", 0, 0, 0, 1.0f } } },
            { "PEDAL NAM",  { { "M5 3.5h14a2 2 0 0 1 2 2v13a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-13a2 2 0 0 1 2-2z", 0, 0, 0, 0.6f }, { "M6 12h2.2l1.8-4 3.2 8 2-4H18", 0, 0, 0, 1.0f } } },
            { "BOOST",      { { "M12 18V5M7 10l5-5 5 5M6 20.5h12", 0, 0, 0, 1.0f } } },
            { "EQ",         { { "M6 4v16M12 4v16M18 4v16", 0, 0, 0, 0.5f }, { nullptr, 6, 9, 2.2f, 1.0f }, { nullptr, 12, 15, 2.2f, 1.0f }, { nullptr, 18, 7.5f, 2.2f, 1.0f } } },
            { "CHORUS",     { { "M3 9.5q3-6 6 0t6 0 6 0", 0, 0, 0, 1.0f }, { "M3 16q3-6 6 0t6 0 6 0", 0, 0, 0, 0.6f } } },
            { "TREMOLO",    { { "M2.5 12l2-2 2 5 2-9 2 13 2-13 2 9 2-5 2 2 1 0", 0, 0, 0, 1.0f } } },
            { "DELAY",      { { "M4.5 4.5v15M10 7v10M15 9.2v5.6M19.5 10.8v2.4", 0, 0, 0, 1.0f } } },
            { "REVERB",     { { "M6.5 8.5a5 5 0 0 1 0 7M11 5.5a9.5 9.5 0 0 1 0 13M15.5 3a13.5 13.5 0 0 1 0 18", 0, 0, 0, 1.0f }, { nullptr, 3.6f, 12, 1.3f, 1.0f } } },
            // Os que a maquete não tinha, no mesmo estilo.
            { "FUZZ",         { { "M2.5 16l3.2-9 3.1 9 3.2-9 3.1 9 3.2-9 3.2 9", 0, 0, 0, 1.0f } } },
            { "AUTO-WAH",     { { "M3 17h4q3 0 5-9 2 9 5 9h4", 0, 0, 0, 1.0f }, { "M12 4v2.5", 0, 0, 0, 0.5f } } },
            { "PITCH",        { { "M8 19V5M4.5 8.5L8 5l3.5 3.5M16 5v14M12.5 15.5L16 19l3.5-3.5", 0, 0, 0, 1.0f } } },
            { "PARAM EQ",     { { "M3 16h4.5c2.2 0 2.7-8 4.5-8s2.3 8 4.5 8H21", 0, 0, 0, 1.0f }, { "M3 20h18", 0, 0, 0, 0.45f } } },
            { "PHASER",       { { "M3 12q2.25-7 4.5 0t4.5 0 4.5 0 4.5 0", 0, 0, 0, 1.0f }, { "M7.5 5v2.5M16.5 16.5V19", 0, 0, 0, 0.55f } } },
            { "UNIVIBE",      { { "M12 4a8 8 0 0 1 8 8M12 20a8 8 0 0 1-8-8", 0, 0, 0, 1.0f }, { nullptr, 12, 12, 2.6f, 1.0f } } },
            { "FLANGER",      { { "M3 9q4.5-7 9 0t9 0", 0, 0, 0, 1.0f }, { "M3 15q4.5 7 9 0t9 0", 0, 0, 0, 0.6f } } },
            { "SLICER",       { { "M4.5 6v10M8.5 6v10M15.5 6v10M19.5 6v10", 0, 0, 0, 1.0f }, { "M3 19.5h18", 0, 0, 0, 0.45f } } },
            { "SINTETIZADOR", { { "M3 16V8h6v8h6V8h6v8", 0, 0, 0, 1.0f } } },
            { "ARPEJO",       { { "M3 18.5h4v-4h4.5v-4H16v-4h5", 0, 0, 0, 1.0f } } },
            { "LOOPER",       { { "M17 3.5l3 3-3 3M20 6.5H8a4 4 0 0 0-4 4v1.5M7 20.5l-3-3 3-3M4 17.5h12a4 4 0 0 0 4-4V12", 0, 0, 0, 1.0f } } },
        };
        return lista;
    }

    void pinta (juce::Graphics& g, const Icone& icone, juce::Rectangle<float> caixa, juce::Colour cor)
    {
        const float s = juce::jmin (caixa.getWidth(), caixa.getHeight()) / 24.0f;
        const auto t = juce::AffineTransform::scale (s).translated (caixa.getCentreX() - 12.0f * s, caixa.getCentreY() - 12.0f * s);
        const juce::PathStrokeType traco (juce::jmax (1.2f, 1.7f * s), juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        for (const auto& p : icone)
        {
            g.setColour (cor.withMultipliedAlpha (p.alfa));
            if (p.caminho != nullptr)
            {
                auto caminho = juce::Drawable::parseSVGPath (p.caminho);
                caminho.applyTransform (t);
                g.strokePath (caminho, traco);
            }
            else
            {
                juce::Path bola;
                bola.addEllipse (p.cx - p.r, p.cy - p.r, 2.0f * p.r, 2.0f * p.r);
                bola.applyTransform (t);
                g.fillPath (bola);
            }
        }
    }
}

void desenhaIcone (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> caixa, juce::Colour cor)
{
    const auto& l = icones();
    const auto it = l.find (id);
    if (it != l.end())
    {
        pinta (g, it->second, caixa, cor);
        return;
    }
    static const Icone outro { { "M12 4a8 8 0 1 0 0 16a8 8 0 1 0 0-16", 0, 0, 0, 1.0f }, { nullptr, 12, 12, 2.0f, 1.0f } };
    pinta (g, outro, caixa, cor);
}

void desenhaIconeColuna (juce::Graphics& g, juce::Rectangle<float> caixa, juce::Colour cor)
{
    const float s = juce::jmin (caixa.getWidth(), caixa.getHeight()) / 24.0f;
    const auto t = juce::AffineTransform::scale (s).translated (caixa.getCentreX() - 12.0f * s, caixa.getCentreY() - 12.0f * s);
    juce::Path p;
    p.addRoundedRectangle (3.5f, 3.5f, 17.0f, 17.0f, 2.5f);
    p.addEllipse (7.4f, 7.4f, 9.2f, 9.2f);
    p.applyTransform (t);
    g.setColour (cor);
    g.strokePath (p, juce::PathStrokeType (juce::jmax (1.1f, 1.6f * s)));
    juce::Path meio;
    meio.addEllipse (10.7f, 10.7f, 2.6f, 2.6f);
    meio.applyTransform (t);
    g.strokePath (meio, juce::PathStrokeType (juce::jmax (1.1f, 1.6f * s)));
}
}
