#include "Coluna.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace coluna
{
namespace
{
    bool tamanhoValido (int p) { return p == 8 || p == 10 || p == 12 || p == 15; }
    bool contaValida (int n) { return n >= 1 && n <= 8; }
}

Altifalantes doTexto (const juce::String& texto)
{
    const auto t = texto.toLowerCase().replace (juce::String::fromUTF8 ("×"), "x");
    const int len = t.length();
    auto digito = [&] (int i) { return i >= 0 && i < len && juce::CharacterFunctions::isDigit (t[i]); };
    auto alnum = [&] (int i) { return i >= 0 && i < len && juce::CharacterFunctions::isLetterOrDigit (t[i]); };

    // «4x12», «2 x 12», «1x10», «8x10»: o número antes (não colado a outro dígito) e o tamanho depois.
    for (int i = 0; i < len; ++i)
    {
        if (! digito (i) || digito (i - 1) || digito (i + 1))
            continue;
        int j = i + 1;
        while (j < len && t[j] == ' ') ++j;
        if (j >= len || t[j] != 'x')
            continue;
        ++j;
        while (j < len && t[j] == ' ') ++j;
        int k = j;
        while (digito (k)) ++k;
        if (k == j || k - j > 2)
            continue;
        const int n = t[i] - '0', p = t.substring (j, k).getIntValue();
        if (contaValida (n) && tamanhoValido (p))
            return { n, p, true };
    }
    // «412», «212», «112», «410», «810», «115»: três dígitos sozinhos (sem letra nem dígito antes,
    // sem dígito depois), o primeiro é o número e os outros o tamanho.
    for (int i = 0; i + 2 < len; ++i)
    {
        if (alnum (i - 1) || ! digito (i) || ! digito (i + 1) || ! digito (i + 2) || digito (i + 3))
            continue;
        const int n = t[i] - '0', p = t.substring (i + 1, i + 3).getIntValue();
        if ((n == 1 || n == 2 || n == 4 || n == 8) && p != 8 && tamanhoValido (p))
            return { n, p, true };
    }
    return {};
}

Altifalantes daIr (const juce::File& f)
{
    if (f == juce::File())
        return {};
    if (const auto a = doTexto (f.getFileNameWithoutExtension()); a.sabido)
        return a;
    // As pastas (por exemplo «IR/4x12 V30/close.wav»).
    auto pasta = f.getParentDirectory();
    for (int i = 0; i < 2 && pasta != juce::File(); ++i, pasta = pasta.getParentDirectory())
        if (const auto a = doTexto (pasta.getFileName()); a.sabido)
            return a;
    // Os metadados do WAV (o que o programa que a fez lá escreveu).
    if (f.hasFileExtension ("wav;wave") && f.existsAsFile())
    {
        juce::WavAudioFormat wav;
        if (auto* in = f.createInputStream().release())
            if (std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (in, true)); r != nullptr)
                for (const auto& chave : r->metadataValues.getAllKeys())
                    if (const auto a = doTexto (r->metadataValues[chave]); a.sabido)
                        return a;
    }
    return {};
}

int desenhados (const Altifalantes& a)
{
    return a.n <= 1 ? 1 : a.n == 2 ? 2 : 4;
}

juce::String formato (const Altifalantes& a)
{
    return a.sabido ? juce::String (a.n) + "x" + juce::String (a.polegadas) : juce::String();
}
}
