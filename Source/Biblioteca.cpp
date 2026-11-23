#include "Biblioteca.h"
#include "NamModel.h"
#include "PastaUtilizador.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <map>

namespace biblioteca
{
namespace
{
    const juce::String ficheiroEscolhas = ".cabines";

    // Os metadados lidos, por ficheiro: um .nam tem centenas de KB e a lista abre-se muitas
    // vezes. Volta a ler-se se o ficheiro mudar (data ou tamanho).
    struct Lido { juce::Time data; juce::int64 tamanho = 0; Modelo modelo; };
    juce::CriticalSection trincoCache;
    std::map<juce::String, Lido>& cache()
    {
        static std::map<juce::String, Lido> c;
        return c;
    }

    juce::String texto (const juce::var& objeto, const char* chave)
    {
        const auto v = objeto.getProperty (chave, {});
        return v.isString() ? v.toString().trim() : juce::String();
    }

    juce::String tomEmPortugues (const juce::String& tom)
    {
        if (tom == "clean")     return "limpo";
        if (tom == "crunch")    return "crunch";
        if (tom == "overdrive") return "overdrive";
        if (tom == "hi_gain")   return "high gain";
        if (tom == "fuzz")      return "fuzz";
        return tom;
    }

    juce::StringPairArray leEscolhas (const juce::File& pasta)
    {
        juce::StringPairArray escolhas (false);   // os nomes dos ficheiros distinguem maiúsculas no Mac
        juce::StringArray linhas;
        linhas.addLines (pasta.getChildFile (ficheiroEscolhas).loadFileAsString());
        for (const auto& linha : linhas)
            if (linha.containsChar ('\t'))
                escolhas.set (linha.fromFirstOccurrenceOf ("\t", false, false),
                              linha.upToFirstOccurrenceOf ("\t", false, false));
        return escolhas;
    }

    Cabine escolhaDe (const juce::File& modelo, bool& escolhida)
    {
        const auto valor = leEscolhas (modelo.getParentDirectory())[modelo.getFileName()];
        escolhida = valor == "incluida" || valor == "precisa";
        return valor == "incluida" ? Cabine::incluida : valor == "precisa" ? Cabine::precisa : Cabine::desconhecida;
    }
}

juce::File pastaNam() { return pastaUtilizador().getChildFile ("NAM"); }
juce::File pastaIr()  { return pastaUtilizador().getChildFile ("IR"); }

bool eModeloNam (const juce::File& f) { return f.hasFileExtension ("nam"); }
bool eIr (const juce::File& f)        { return f.hasFileExtension ("wav;aif;aiff;flac"); }

Cabine cabineDoTipo (const juce::String& gearType)
{
    // Os tipos do treinador oficial do NAM. "studio" (equipamento de estúdio) não diz nada
    // sobre a cabine: fica por saber.
    const auto t = gearType.trim().toLowerCase();
    if (t == "amp_cab" || t == "amp_pedal_cab")
        return Cabine::incluida;
    if (t == "amp" || t == "pedal_amp" || t == "amp_pedal" || t == "preamp" || t == "pedal")
        return Cabine::precisa;
    return Cabine::desconhecida;
}

bool leNam (const juce::File& ficheiro, Modelo& modelo, juce::String& erro)
{
    if (! ficheiro.existsAsFile())
    {
        erro = juce::String::fromUTF8 ("O ficheiro não existe.");
        return false;
    }

    const auto data = ficheiro.getLastModificationTime();
    const auto tamanho = ficheiro.getSize();
    bool emCache = false;
    {
        const juce::ScopedLock trinco (trincoCache);
        const auto it = cache().find (ficheiro.getFullPathName());
        if (it != cache().end() && it->second.data == data && it->second.tamanho == tamanho)
        {
            modelo = it->second.modelo;
            emCache = true;
        }
    }

    if (! emCache)
    {
        const auto json = juce::JSON::parse (ficheiro);
        if (! json.isObject() || ! json.hasProperty ("architecture") || ! json.hasProperty ("weights"))
        {
            erro = juce::String::fromUTF8 ("Não é um modelo NAM (falta a arquitetura ou os pesos).");
            return false;
        }

        modelo = {};
        modelo.ficheiro = ficheiro;
        const auto meta = json.getProperty ("metadata", {});
        modelo.nome = texto (meta, "name");
        if (modelo.nome.isEmpty())
            modelo.nome = ficheiro.getFileNameWithoutExtension();
        modelo.tipo = texto (meta, "gear_type");

        juce::StringArray partes;
        const auto equipamento = (texto (meta, "gear_make") + " " + texto (meta, "gear_model")).trim();
        if (equipamento.isNotEmpty() && ! equipamento.equalsIgnoreCase (modelo.nome))
            partes.add (equipamento);
        if (const auto tom = tomEmPortugues (texto (meta, "tone_type")); tom.isNotEmpty())
            partes.add (tom);
        if (const auto autor = texto (meta, "modeled_by"); autor.isNotEmpty())
            partes.add ("por " + autor);
        modelo.detalhe = partes.joinIntoString (juce::String::fromUTF8 (" · "));

        const juce::ScopedLock trinco (trincoCache);
        cache()[ficheiro.getFullPathName()] = { data, tamanho, modelo };
    }

    // A escolha do utilizador lê-se sempre (pode ter mudado desde a última leitura).
    modelo.ficheiro = ficheiro;
    modelo.cabine = escolhaDe (ficheiro, modelo.escolhida);
    if (! modelo.escolhida)
        modelo.cabine = cabineDoTipo (modelo.tipo);
    return true;
}

Cabine cabineDe (const juce::File& modelo)
{
    Modelo m;
    juce::String erro;
    return leNam (modelo, m, erro) ? m.cabine : Cabine::desconhecida;
}

bool escolheCabine (const juce::File& modelo, Cabine cabine)
{
    const auto pasta = modelo.getParentDirectory();
    auto escolhas = leEscolhas (pasta);
    escolhas.remove (juce::StringRef (modelo.getFileName()));
    if (cabine != Cabine::desconhecida)
        escolhas.set (modelo.getFileName(), cabine == Cabine::incluida ? "incluida" : "precisa");

    juce::StringArray linhas;
    for (const auto& nome : escolhas.getAllKeys())
        linhas.add (escolhas[nome] + "\t" + nome);
    const auto ficheiro = pasta.getChildFile (ficheiroEscolhas);
    if (linhas.isEmpty())
        return ! ficheiro.exists() || ficheiro.deleteFile();
    return ficheiro.replaceWithText (linhas.joinIntoString ("\n"));
}

std::vector<Modelo> modelosNam (const juce::File& pasta)
{
    std::vector<Modelo> lista;
    for (const auto& f : pasta.findChildFiles (juce::File::findFiles, false, "*.nam"))
    {
        Modelo m;
        juce::String erro;
        if (leNam (f, m, erro))
            lista.push_back (m);
    }
    std::sort (lista.begin(), lista.end(), [] (const Modelo& a, const Modelo& b) { return a.nome.compareNatural (b.nome) < 0; });
    return lista;
}

std::vector<juce::File> irs (const juce::File& pasta)
{
    std::vector<juce::File> lista;
    for (const auto& f : pasta.findChildFiles (juce::File::findFiles, false, "*"))
        if (eIr (f))
            lista.push_back (f);
    std::sort (lista.begin(), lista.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    return lista;
}

juce::File importa (const juce::File& origem, const juce::File& pasta, juce::String& erro)
{
    if (! origem.existsAsFile())
    {
        erro = juce::String::fromUTF8 ("O ficheiro não existe.");
        return {};
    }
    if (eModeloNam (origem))
    {
        Modelo m;
        if (! leNam (origem, m, erro))
            return {};
        // Que o motor o carregue mesmo: uma arquitetura que não conhece não entra na lista.
        if (NamModel::load (origem, 48000.0, 256, erro) == nullptr)
            return {};
    }
    else if (eIr (origem))
    {
        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (origem));
        if (leitor == nullptr || leitor->lengthInSamples <= 0)
        {
            erro = juce::String::fromUTF8 ("Não deu para ler o áudio da IR.");
            return {};
        }
        const double segundos = (double) leitor->lengthInSamples / juce::jmax (1.0, leitor->sampleRate);
        if (segundos > duracaoMaximaIr)
        {
            erro = juce::String::fromUTF8 ("Não parece uma IR de coluna: tem ") + juce::String (segundos, 1)
                   + juce::String::fromUTF8 (" s (uma IR tem menos de 2 s).");
            return {};
        }
    }
    else
    {
        erro = juce::String::fromUTF8 ("Só se importam modelos NAM (.nam) e IR de cabine (.wav, .aif, .flac).");
        return {};
    }

    if (origem.getParentDirectory() == pasta)
        return origem;
    if (! pasta.createDirectory())
    {
        erro = juce::String::fromUTF8 ("Não deu para criar a pasta ") + pasta.getFullPathName();
        return {};
    }

    auto destino = pasta.getChildFile (origem.getFileName());
    for (int n = 2; destino.existsAsFile(); ++n)
    {
        if (destino.hasIdenticalContentTo (origem))
            return destino;   // já lá estava
        destino = pasta.getChildFile (origem.getFileNameWithoutExtension() + " (" + juce::String (n) + ")"
                                      + origem.getFileExtension());
    }
    if (! origem.copyFileTo (destino))
    {
        erro = juce::String::fromUTF8 ("Não deu para copiar para ") + pasta.getFullPathName();
        return {};
    }
    return destino;
}
}
