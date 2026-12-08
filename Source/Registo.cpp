#include "Registo.h"
#include "PastaUtilizador.h"

namespace registo
{
namespace
{
    juce::CriticalSection trinco;
    juce::File destino;
    bool aEscrever = false;

    void apanhaErro (void*)
    {
        // O programa rebentou: fica escrito onde (o que der; a esta altura nada é garantido).
        escreve ("O PROGRAMA REBENTOU. Pilha:\n" + juce::SystemStats::getStackBacktrace());
    }
}

juce::File ficheiro()
{
    const juce::ScopedLock l (trinco);
    return destino != juce::File() ? destino : pastaUtilizador().getChildFile ("registo.txt");
}

void liga()
{
    {
        const juce::ScopedLock l (trinco);
        aEscrever = true;
    }
    juce::SystemStats::setApplicationCrashHandler (apanhaErro);
}

void ligaEm (const juce::File& f)
{
    const juce::ScopedLock l (trinco);
    destino = f;
    aEscrever = true;
}

void desliga()
{
    const juce::ScopedLock l (trinco);
    aEscrever = false;
    destino = juce::File();
}

bool ligado()
{
    const juce::ScopedLock l (trinco);
    return aEscrever;
}

void escreve (const juce::String& linha)
{
    const juce::ScopedLock l (trinco);
    if (! aEscrever)
        return;
    const auto f = destino != juce::File() ? destino : pastaUtilizador().getChildFile ("registo.txt");
    if (f.getSize() > tamanhoMaximo)
    {
        // Fica a metade mais recente, a começar numa linha inteira.
        const auto tudo = f.loadFileAsString();
        const auto meio = tudo.substring (tudo.length() / 2);
        f.replaceWithText (meio.fromFirstOccurrenceOf ("\n", false, false));
    }
    f.getParentDirectory().createDirectory();
    f.appendText (juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H:%M:%S") + "  " + linha + "\n");
}
}

namespace atualizacao
{
Publicada le (const juce::String& texto)
{
    Publicada p;
    for (const auto& linha : juce::StringArray::fromLines (texto))
    {
        const auto chave = linha.upToFirstOccurrenceOf ("=", false, false).trim();
        const auto valor = linha.fromFirstOccurrenceOf ("=", false, false).trim();
        if (chave == "numero")      p.numero = valor.containsOnly ("0123456789") ? valor.getIntValue() : 0;
        else if (chave == "versao") p.versao = valor.substring (0, 20);
        else if (chave == "commit") p.commit = valor.substring (0, 12);
        else if (chave == "sha256") p.sha256 = valor.length() == 64 && valor.toLowerCase().containsOnly ("0123456789abcdef") ? valor.toLowerCase() : juce::String();
    }
    return p;
}

bool haNova (int meu, const Publicada& ultima)
{
    return meu > 0 && ultima.numero > meu;
}

int meuNumero()
{
   #ifdef TONEDRAW_NUMERO
    return TONEDRAW_NUMERO;
   #else
    return 0;
   #endif
}

bool versaoMaior (const juce::String& a, const juce::String& b)
{
    const auto pa = juce::StringArray::fromTokens (a.retainCharacters ("0123456789."), ".", {});
    const auto pb = juce::StringArray::fromTokens (b.retainCharacters ("0123456789."), ".", {});
    for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
    {
        const int na = pa[i].getIntValue(), nb = pb[i].getIntValue();
        if (na != nb)
            return na > nb;
    }
    return false;
}

juce::String minhaVersao()
{
   #ifdef JucePlugin_VersionString
    return JucePlugin_VersionString;
   #else
    return {};
   #endif
}

void Verifica::run()
{
    if (meuNumero() > 0 || aMao.load())
    {
        const auto resposta = juce::URL (endereco).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                                          .withConnectionTimeoutMs (8000)
                                                                          .withNumRedirectsToFollow (3));
        if (resposta != nullptr && ! threadShouldExit())
        {
            const auto ultima = le (resposta->readString().substring (0, 600));
            lida = ultima;
            nova = atualizacao::haNova (meuNumero(), ultima)
                   || (meuNumero() == 0 && ultima.numero > 0 && minhaVersao().isNotEmpty() && versaoMaior (ultima.versao, minhaVersao()));
            if (nova.load())
                registo::escreve ("Ha uma versao nova publicada: n. " + juce::String (ultima.numero) + " (esta e a n. " + juce::String (meuNumero()) + ").");
        }
    }
    acabou = true;
}
}
