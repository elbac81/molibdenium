#pragma once

#include <juce_core/juce_core.h>

// Pasta do utilizador em Documentos (presets, gravações, MIDI aprendido).
// O produto chamou-se Bactone e depois Guitar for Idiots; desde a v0.19 chama-se Molibdenium.
// Na primeira vez, copia a pasta "Guitar for Idiots" para a nova (a antiga fica, por segurança).
inline juce::File pastaUtilizador()
{
    const auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    const auto pasta = docs.getChildFile ("Molibdenium");
    const auto antiga = docs.getChildFile ("Guitar for Idiots");
    if (! pasta.exists() && antiga.isDirectory())
        antiga.copyDirectoryTo (pasta);
    return pasta;
}
