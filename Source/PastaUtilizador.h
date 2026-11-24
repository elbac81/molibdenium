#pragma once

#include <juce_core/juce_core.h>

// Pasta do utilizador em Documentos (presets, gravações, MIDI aprendido).
// O produto chamou-se Bactone, Guitar for Idiots e Molibdenium; agora chama-se Tonedraw.
// Na primeira vez, copia a pasta com o nome mais recente que houver ("Molibdenium", senão
// "Guitar for Idiots") para a nova; a antiga fica, por segurança.
inline juce::File pastaUtilizador()
{
    const auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    const auto pasta = docs.getChildFile ("Tonedraw");
    if (! pasta.exists())
    {
        for (const char* antigo : { "Molibdenium", "Guitar for Idiots" })
        {
            const auto antiga = docs.getChildFile (antigo);
            if (antiga.isDirectory())
            {
                antiga.copyDirectoryTo (pasta);
                break;
            }
        }
    }
    return pasta;
}
