#include "Biblioteca.h"
#include "BinaryData_nomes.h"
#include "Lingua.h"
#include "NamModel.h"
#include "PastaUtilizador.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#include <memory>
#include <string_view>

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

    Cabine escolhaEm (const juce::StringPairArray& escolhas, const juce::File& modelo, bool& escolhida)
    {
        const auto valor = escolhas[modelo.getFileName()];
        escolhida = valor == "incluida" || valor == "precisa";
        return valor == "incluida" ? Cabine::incluida : valor == "precisa" ? Cabine::precisa : Cabine::desconhecida;
    }

    // O fim do valor JSON que começa em p[i] ('{' ou '['): o índice a seguir ao fecho, ou 0 se
    // o valor não fecha dentro dos n bytes (só se leu o início do ficheiro). Salta o que está
    // dentro de aspas.
    size_t fimDoValor (const char* p, size_t n, size_t i)
    {
        int nivel = 0;
        for (; i < n; ++i)
        {
            const char c = p[i];
            if (c == '"')
            {
                for (++i; i < n && p[i] != '"'; ++i)
                    if (p[i] == '\\')
                        ++i;
            }
            else if (c == '{' || c == '[')
                ++nivel;
            else if ((c == '}' || c == ']') && --nivel == 0)
                return i + 1;
        }
        return 0;
    }

    bool espaco (char c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }

    // O que se leu das chaves de cima de um .nam.
    struct Cabecalho
    {
        bool objeto = false;        // começa por '{'
        bool completo = false;      // chegou ao fim do objeto de cima
        bool arquitetura = false, pesos = false, metadados = false;
        juce::String nomeArquitetura;   // "WaveNet", "SlimmableContainer"... (vazio se não é uma cadeia)
        juce::var meta;
    };

    // A cadeia entre aspas que começa em p[k] (sem escapes: os nomes das arquiteturas não os têm);
    // vazia se não é uma cadeia ou não acaba dentro do que se leu.
    juce::String cadeiaEm (const char* p, size_t n, size_t k)
    {
        if (k >= n || p[k] != '"')
            return {};
        for (size_t fim = k + 1; fim < n && fim < k + 200; ++fim)
            if (p[fim] == '"')
                return juce::String::fromUTF8 (p + k + 1, (int) (fim - k - 1));
            else if (p[fim] == '\\')
                return {};
        return {};
    }

    // Lê de um .nam (ou do início dele) só as chaves de cima e o objeto "metadata", sem fazer o
    // parse dos pesos: um modelo tem centenas de KB de números e a biblioteca pode ter milhares.
    Cabecalho leCabecalho (const char* p, size_t n)
    {
        Cabecalho c;
        size_t i = 0;
        if (n >= 3 && (unsigned char) p[0] == 0xef && (unsigned char) p[1] == 0xbb && (unsigned char) p[2] == 0xbf)
            i = 3;   // BOM do UTF-8
        while (i < n && espaco (p[i]))
            ++i;
        if (i >= n || p[i] != '{')
            return c;
        c.objeto = true;

        int nivel = 0;
        bool chave = false;   // no objeto de cima, a próxima cadeia é uma chave
        while (i < n)
        {
            const char ch = p[i];
            if (ch == '"')
            {
                size_t fim = i + 1;
                for (; fim < n && p[fim] != '"'; ++fim)
                    if (p[fim] == '\\')
                        ++fim;
                if (fim >= n)
                    return c;   // a cadeia continua para lá do que se leu
                if (nivel == 1 && chave)
                {
                    const auto nome = juce::String::fromUTF8 (p + i + 1, (int) (fim - i - 1));
                    size_t k = fim + 1;
                    while (k < n && espaco (p[k]))
                        ++k;
                    if (k < n && p[k] == ':')
                    {
                        for (++k; k < n && espaco (p[k]);)
                            ++k;
                        chave = false;
                        if (nome == "architecture")
                        {
                            c.arquitetura = true;
                            c.nomeArquitetura = cadeiaEm (p, n, k);
                        }
                        else if (nome == "weights")
                            c.pesos = true;
                        else if (nome == "metadata" && k < n && p[k] == '{')
                        {
                            const auto ate = fimDoValor (p, n, k);
                            if (ate == 0)
                                return c;   // os metadados continuam para lá do que se leu
                            c.meta = juce::JSON::parse (juce::String::fromUTF8 (p + k, (int) (ate - k)));
                            c.metadados = true;
                            i = ate;
                            continue;
                        }
                        i = k;
                        continue;
                    }
                }
                i = fim + 1;
                continue;
            }
            if (ch == '{' || ch == '[')
            {
                ++nivel;
                chave = ch == '{' && nivel == 1;
            }
            else if (ch == '}' || ch == ']')
            {
                if (--nivel == 0)
                {
                    c.completo = true;   // o fim do objeto de cima
                    break;
                }
            }
            else if (ch == ',' && nivel == 1)
                chave = true;
            ++i;
        }
        return c;
    }

    // A última chave 'nome' (entre aspas, seguida de ':') de um bocado do ficheiro; npos se não há.
    size_t ultimaChave (std::string_view bocado, std::string_view nome)
    {
        for (auto i = bocado.rfind (nome); i != std::string_view::npos; i = i == 0 ? std::string_view::npos : bocado.rfind (nome, i - 1))
        {
            auto k = i + nome.size();
            while (k < bocado.size() && espaco (bocado[k]))
                ++k;
            if (k < bocado.size() && bocado[k] == ':')
            {
                for (++k; k < bocado.size() && espaco (bocado[k]);)
                    ++k;
                return k;   // o início do valor
            }
        }
        return std::string_view::npos;
    }

    // Os metadados e a arquitetura no fim do ficheiro: há exportadores que os põem depois dos
    // pesos. Os "metadata" dos submodelos estão lá atrás, dentro de "config"; o último do fim é o
    // de cima.
    void leCauda (const char* p, size_t n, Cabecalho& c)
    {
        const std::string_view bocado (p, n);
        if (! c.arquitetura)
            if (const auto k = ultimaChave (bocado, "\"architecture\""); k != std::string_view::npos)
            {
                c.arquitetura = true;
                c.nomeArquitetura = cadeiaEm (p, n, k);
            }
        if (const auto k = ultimaChave (bocado, "\"metadata\""); k != std::string_view::npos && k < n && p[k] == '{')
            if (const auto ate = fimDoValor (p, n, k); ate != 0)
            {
                c.meta = juce::JSON::parse (juce::String::fromUTF8 (p + k, (int) (ate - k)));
                c.metadados = true;
            }
    }

    // Os metadados vêm no início (os do treinador oficial, nos primeiros centos de bytes) ou no
    // fim: lê-se só um bocado de cada lado. Se não estiverem lá, lê-se o ficheiro todo.
    constexpr int bocadoDoFicheiro = 16 * 1024;

    // Os metadados do modelo (sem a escolha do utilizador), da cache ou do ficheiro.
    bool leMetadados (const juce::File& ficheiro, Modelo& modelo, juce::String& erro)
    {
        if (! ficheiro.existsAsFile())
        {
            erro = lingua::T ("O ficheiro não existe.");
            return false;
        }

        const auto data = ficheiro.getLastModificationTime();
        const auto tamanho = ficheiro.getSize();
        {
            const juce::ScopedLock trinco (trincoCache);
            const auto it = cache().find (ficheiro.getFullPathName());
            if (it != cache().end() && it->second.data == data && it->second.tamanho == tamanho)
            {
                modelo = it->second.modelo;
                return true;
            }
        }

        juce::FileInputStream entrada (ficheiro);
        if (! entrada.openedOk())
        {
            erro = lingua::T ("Não deu para ler o ficheiro.");
            return false;
        }
        juce::MemoryBlock dados;
        entrada.readIntoMemoryBlock (dados, bocadoDoFicheiro);
        auto c = leCabecalho (static_cast<const char*> (dados.getData()), dados.getSize());
        // Com a arquitetura e os metadados (no início ou no fim), chega: os pesos confirmam-se ao
        // carregar o modelo (e ao importá-lo). Sem eles, lê-se tudo e tem de ter arquitetura e pesos.
        bool valido = c.objeto && c.arquitetura && c.metadados && ! c.completo;
        if (c.objeto && ! c.completo && ! valido)
        {
            const auto total = entrada.getTotalLength();
            if (entrada.setPosition (juce::jmax ((juce::int64) dados.getSize(), total - bocadoDoFicheiro)))
            {
                juce::MemoryBlock fim;
                entrada.readIntoMemoryBlock (fim, bocadoDoFicheiro);
                leCauda (static_cast<const char*> (fim.getData()), fim.getSize(), c);
                valido = c.arquitetura && c.metadados;
            }
        }
        if (! valido)
        {
            if (c.objeto && ! c.completo && tamanho <= 200 * 1024 * 1024)   // um .nam enorme não se lê todo (é lixo)
            {
                dados.reset();
                ficheiro.loadFileAsData (dados);
                c = leCabecalho (static_cast<const char*> (dados.getData()), dados.getSize());
            }
            valido = c.objeto && c.arquitetura && c.pesos;
        }
        if (! valido)
        {
            erro = lingua::T ("Não é um modelo NAM (falta a arquitetura ou os pesos).");
            return false;
        }
        const auto& meta = c.meta;

        modelo = {};
        modelo.ficheiro = ficheiro;
        modelo.nome = texto (meta, "name");
        if (modelo.nome.isEmpty())
            modelo.nome = ficheiro.getFileNameWithoutExtension();
        modelo.nomeOriginal = modelo.nome;
        modelo.tipo = texto (meta, "gear_type");
        modelo.tom = texto (meta, "tone_type");

        juce::StringArray partes;
        // A marca e o modelo do equipamento; muitos ficheiros repetem a marca no modelo (ou põem o
        // nome todo nos dois), e então fica só um.
        const auto marca = texto (meta, "gear_make").trim(), equipamentoModelo = texto (meta, "gear_model").trim();
        const auto equipamento = marca.isEmpty() || equipamentoModelo.containsIgnoreCase (marca) ? equipamentoModelo
                               : equipamentoModelo.isEmpty() || marca.containsIgnoreCase (equipamentoModelo) ? marca
                               : marca + " " + equipamentoModelo;
        modelo.equipamento = equipamento;
        if (equipamento.isNotEmpty() && ! equipamento.equalsIgnoreCase (modelo.nome))
            partes.add (equipamento);
        if (const auto tom = tomEmPortugues (texto (meta, "tone_type")); tom.isNotEmpty())
            partes.add (tom);
        if (const auto autor = texto (meta, "modeled_by"); autor.isNotEmpty())
            partes.add ("por " + autor);
        modelo.detalhe = partes.joinIntoString (juce::String::fromUTF8 (" · "));

        // A qualidade da captura, se o treinador a gravou (metadata.training.validation_esr).
        if (const auto treino = meta.getProperty ("training", {}); treino.isObject())
            if (const auto esr = treino.getProperty ("validation_esr", {}); esr.isDouble() || esr.isInt() || esr.isInt64())
                if (const double v = (double) esr; std::isfinite (v) && v >= 0.0)
                    modelo.esr = v;
        modelo.a2 = c.nomeArquitetura == "SlimmableContainer";
        if (const auto nivel = meta.getProperty ("input_level_dbu", {}); nivel.isDouble() || nivel.isInt() || nivel.isInt64())
            if (const double v = (double) nivel; std::isfinite (v) && v > -40.0 && v < 60.0)
                modelo.nivelEntrada = v;

        const juce::ScopedLock trinco (trincoCache);
        cache()[ficheiro.getFullPathName()] = { data, tamanho, modelo };
        return true;
    }

    void aplicaEscolha (Modelo& modelo, const juce::StringPairArray& escolhas)
    {
        modelo.cabine = escolhaEm (escolhas, modelo.ficheiro, modelo.escolhida);
        if (! modelo.escolhida)
            modelo.cabine = cabineDoTipo (modelo.tipo);
    }

    // Ordem natural, pasta a pasta (e não pelo caminho todo: "Fender" antes de "Fender 2/...").
    int comparaPastas (const juce::StringArray& a, const juce::StringArray& b)
    {
        for (int k = 0; k < juce::jmin (a.size(), b.size()); ++k)
            if (const int c = a[k].compareNatural (b[k]); c != 0)
                return c;
        return a.size() - b.size();
    }
}

int notaCaptura (double esr)
{
    if (! std::isfinite (esr))
        return -1;
    return esr < 0.01 ? 0 : esr < 0.035 ? 1 : esr < 0.1 ? 2 : esr < 0.3 ? 3 : 4;
}

juce::String qualidadeCaptura (double esr)
{
    static const char* const nomes[] = { "captura ótima", "captura boa", "captura razoável", "captura fraca", "captura má" };
    const int nota = notaCaptura (esr);
    if (nota < 0)
        return {};
    // Três casas (quatro abaixo de 0,01, onde ficam os bons), com vírgula em português.
    auto numero = juce::String (esr, esr < 0.01 ? 4 : 3);
    if (lingua::atual() == lingua::Lingua::pt)
        numero = numero.replaceCharacter ('.', ',');
    return lingua::T (nomes[nota]) + " (ESR " + numero + ")";
}

juce::File pastaNam() { return pastaUtilizador().getChildFile ("NAM"); }
juce::File pastaIr()  { return pastaUtilizador().getChildFile ("IR"); }

juce::File pastaModelosDeOrigem()
{
    const auto aoLado = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                            .getParentDirectory().getChildFile ("Modelos");
    if (aoLado.isDirectory())
        return aoLado;
   #if JUCE_WINDOWS
    const auto instalado = juce::File::getSpecialLocation (juce::File::windowsLocalAppData)
                               .getChildFile ("Programs").getChildFile ("Tonedraw").getChildFile ("Modelos");
    if (instalado.isDirectory())
        return instalado;
   #elif JUCE_MAC
    // No Mac o instalar.sh deixa-os em ~/Library/Application Support/Tonedraw/Modelos (serve à aplicação e aos plugins).
    const auto instalado = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                               .getChildFile ("Application Support").getChildFile ("Tonedraw").getChildFile ("Modelos");
    if (instalado.isDirectory())
        return instalado;
   #endif
    return {};
}

namespace { void esqueceNomesDe (const juce::File&); }   // (com os nomes, mais abaixo)

int juntaModelosDeOrigem (const juce::File& origem, const juce::File& paraNam, const juce::File& paraIr)
{
    const auto marca = paraNam.getChildFile (".modelos-de-origem");
    // Os nomes sem marcas (v1.02) acompanham sempre o programa, também em quem já tinha os modelos.
    const std::pair<const char*, juce::File> partes[] = { { "NAM", paraNam }, { "IR", paraIr } };
    for (const auto& [parte, pasta] : partes)
        if (const auto nomes = origem.getChildFile (parte).getChildFile (".nomes-de-origem"); nomes.existsAsFile())
        {
            const auto para = pasta.getChildFile (".nomes-de-origem");
            if (! para.existsAsFile() || para.loadFileAsString() != nomes.loadFileAsString())
            {
                pasta.createDirectory();
                nomes.copyFileTo (para);
                esqueceNomesDe (para);
            }
        }
    if (! origem.isDirectory() || marca.existsAsFile())
        return 0;
    int copiados = 0;
    for (const auto& [nome, para] : partes)
    {
        const auto de = origem.getChildFile (nome);
        if (! de.isDirectory())
            continue;
        for (const auto& e : juce::RangedDirectoryIterator (de, true, "*", juce::File::findFiles))
        {
            const auto& f = e.getFile();
            if (f.getFileName().startsWithChar ('.'))
                continue;
            const auto destino = para.getChildFile (f.getRelativePathFrom (de));
            if (destino.exists())
                continue;
            destino.getParentDirectory().createDirectory();
            if (f.copyFileTo (destino))
                ++copiados;
        }
    }
    if (const auto creditos = origem.getChildFile ("CREDITOS.txt"); creditos.existsAsFile())
        creditos.copyFileTo (paraNam.getChildFile ("Tone3000 (livres)").getChildFile ("CREDITOS.txt"));
    paraNam.createDirectory();
    marca.replaceWithText ("Modelos que vieram com o Tonedraw copiados para aqui. Apague este ficheiro para os voltar a copiar.\n");
    return copiados;
}

bool eModeloNam (const juce::File& f) { return f.hasFileExtension ("nam"); }
bool eIr (const juce::File& f)        { return f.hasFileExtension ("wav;aif;aiff;flac"); }

Cabine cabineDoTipo (const juce::String& gearType)
{
    // Os tipos do treinador oficial do NAM. "studio" (equipamento de estúdio) não diz nada
    // sobre a cabine: fica por saber.
    const auto t = gearType.trim().toLowerCase();
    if (t == "amp_cab" || t == "amp_pedal_cab")
        return Cabine::incluida;
    if (t == "amp" || t == "pedal_amp" || t == "amp_pedal" || t == "preamp")
        return Cabine::precisa;
    if (t == "pedal")
        return Cabine::pedal;
    return Cabine::desconhecida;
}

bool leNam (const juce::File& ficheiro, Modelo& modelo, juce::String& erro)
{
    if (! leMetadados (ficheiro, modelo, erro))
        return false;
    // A escolha do utilizador lê-se sempre (pode ter mudado desde a última leitura).
    modelo.ficheiro = ficheiro;
    aplicaEscolha (modelo, leEscolhas (ficheiro.getParentDirectory()));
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

juce::StringArray subpastas (const juce::File& ficheiro, const juce::File& raiz)
{
    juce::StringArray partes;
    if (! ficheiro.isAChildOf (raiz))
        return partes;
    for (auto p = ficheiro.getParentDirectory(); p != raiz && p.isAChildOf (raiz); p = p.getParentDirectory())
        partes.insert (0, p.getFileName());
    return partes;
}

double nivelTipico (const std::vector<Modelo>& modelos)
{
    std::vector<double> niveis;
    for (const auto& m : modelos)
        if (std::isfinite (m.nivelEntrada))
            niveis.push_back (m.nivelEntrada);
    if (niveis.empty())
        return std::numeric_limits<double>::quiet_NaN();
    std::sort (niveis.begin(), niveis.end());
    const size_t k = niveis.size() / 2;
    return niveis.size() % 2 == 1 ? niveis[k] : 0.5 * (niveis[k - 1] + niveis[k]);
}

std::vector<Modelo> modelosNam (const juce::File& pasta)
{
    std::vector<Modelo> lista;
    std::map<juce::String, juce::StringPairArray> escolhas;   // o ".cabines" de cada pasta, lido uma vez
    for (const auto& f : pasta.findChildFiles (juce::File::findFiles, true, "*.nam"))
    {
        Modelo m;
        juce::String erro;
        if (! leMetadados (f, m, erro))
            continue;
        m.ficheiro = f;
        const auto mae = f.getParentDirectory();
        auto it = escolhas.find (mae.getFullPathName());
        if (it == escolhas.end())
            it = escolhas.emplace (mae.getFullPathName(), leEscolhas (mae)).first;
        aplicaEscolha (m, it->second);
        m.pastas = subpastas (f, pasta);
        lista.push_back (m);
    }
    aplicaNomes (pasta, lista);   // (antes de ordenar: pelo nome que se vê)
    std::sort (lista.begin(), lista.end(), [] (const Modelo& a, const Modelo& b)
    {
        if (const int c = comparaPastas (a.pastas, b.pastas); c != 0)
            return c < 0;
        return a.nome.compareNatural (b.nome) < 0;
    });
    aplicaCategorias (pasta, lista);
    return lista;
}

std::vector<juce::File> irs (const juce::File& pasta)
{
    struct Vista { juce::StringArray pastas; juce::String nome; juce::File f; };   // (a ordem é a do que se vê)
    std::vector<Vista> comPastas;
    for (const auto& f : pasta.findChildFiles (juce::File::findFiles, true, "*"))
        if (eIr (f))
            comPastas.push_back ({ pastasParaMostrar (f, pasta), nomeParaMostrar (pasta, f), f });
    std::sort (comPastas.begin(), comPastas.end(), [] (const auto& a, const auto& b)
    {
        if (const int c = comparaPastas (a.pastas, b.pastas); c != 0)
            return c < 0;
        return a.nome.compareNatural (b.nome) < 0;
    });
    std::vector<juce::File> lista;
    for (const auto& v : comPastas)
        lista.push_back (v.f);
    return lista;
}

juce::File importa (const juce::File& origem, const juce::File& pasta, juce::String& erro)
{
    if (! origem.existsAsFile())
    {
        erro = lingua::T ("O ficheiro não existe.");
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
        if (leitor == nullptr || leitor->lengthInSamples <= 0 || leitor->numChannels == 0
            || ! (leitor->sampleRate >= 4000.0 && leitor->sampleRate <= 768000.0))   // estragado
        {
            erro = lingua::T ("Não deu para ler o áudio da IR.");
            return {};
        }
        const double segundos = (double) leitor->lengthInSamples / juce::jmax (1.0, leitor->sampleRate);
        if (segundos > duracaoMaximaIr)
        {
            erro = lingua::T ("Não parece uma IR de coluna: tem {s} s (uma IR tem menos de 2 s).")
                       .replace ("{s}", juce::String (segundos, 1));
            return {};
        }
    }
    else
    {
        erro = lingua::T ("Só se importam modelos NAM (.nam) e IR de cabine (.wav, .aif, .flac).");
        return {};
    }

    if (origem.isAChildOf (pasta))
        return origem;   // já está na biblioteca (no topo ou numa subpasta)
    if (! pasta.createDirectory())
    {
        erro = lingua::T ("Não deu para criar a pasta {pasta}").replace ("{pasta}", pasta.getFullPathName());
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
        erro = lingua::T ("Não deu para copiar para {pasta}").replace ("{pasta}", pasta.getFullPathName());
        return {};
    }
    return destino;
}

// --- Favoritos, últimos usados e pesquisa ---

juce::Array<juce::File> leLista (const juce::File& pasta, const juce::String& nome)
{
    juce::Array<juce::File> modelos;
    juce::StringArray linhas;
    linhas.addLines (pasta.getChildFile (nome).loadFileAsString());
    for (auto linha : linhas)
    {
        linha = linha.trim();
        if (linha.isEmpty())
            continue;
        const auto f = juce::File::isAbsolutePath (linha) ? juce::File (linha) : pasta.getChildFile (linha);
        if (f.existsAsFile() && ! modelos.contains (f))
            modelos.add (f);
    }
    return modelos;
}

bool gravaLista (const juce::File& pasta, const juce::String& nome, const juce::Array<juce::File>& modelos)
{
    juce::StringArray linhas;
    for (const auto& f : modelos)
        linhas.add (f.isAChildOf (pasta) ? f.getRelativePathFrom (pasta).replaceCharacter ('\\', '/') : f.getFullPathName());
    return pasta.createDirectory() && pasta.getChildFile (nome).replaceWithText (linhas.joinIntoString ("\n") + "\n");
}

void juntaRecente (const juce::File& pasta, const juce::File& modelo)
{
    auto recentes = leLista (pasta, ".recentes");
    recentes.removeFirstMatchingValue (modelo);
    recentes.insert (0, modelo);
    while (recentes.size() > maximoRecentes)
        recentes.removeLast();
    gravaLista (pasta, ".recentes", recentes);
}

namespace
{
    // Minúsculas e sem acentos, para "Clássico" e "classico" serem o mesmo.
    juce::String simples (const juce::String& texto)
    {
        static const juce::String com = juce::String::fromUTF8 ("áàâãäéèêëíìîïóòôõöúùûüçñ");
        static const juce::String sem ("aaaaaeeeeiiiiooooouuuucn");
        auto t = texto.toLowerCase();
        for (int i = 0; i < com.length(); ++i)
            t = t.replaceCharacter (com[i], sem[i]);
        return t;
    }
}

bool procura (const Modelo& modelo, const juce::String& texto)
{
    juce::StringArray palavras;
    palavras.addTokens (simples (texto), " ", "\"");
    palavras.removeEmptyStrings();
    if (palavras.isEmpty())
        return false;
    // A categoria também se procura, nas duas línguas ("limpo", "clean", "lead"...).
    const auto categoria = modelo.categoria == Categoria::limpo ? "limpo clean"
                         : modelo.categoria == Categoria::distorcido ? "distorcido distorted lead" : "crunch";
    const auto onde = simples (modelo.nome + " " + modelo.pastas.joinIntoString (" ") + " " + modelo.detalhe + " "
                               + modelo.ficheiro.getFileNameWithoutExtension() + " " + categoria);
    for (const auto& p : palavras)
        if (! onde.contains (p))
            return false;
    return true;
}

bool procuraIr (const juce::File& ir, const juce::StringArray& pastas, const juce::String& texto, const juce::String& nome)
{
    juce::StringArray palavras;
    palavras.addTokens (simples (texto), " ", "\"");
    palavras.removeEmptyStrings();
    if (palavras.isEmpty())
        return false;
    const auto onde = simples (nome + " " + ir.getFileNameWithoutExtension() + " " + pastas.joinIntoString (" "));
    for (const auto& p : palavras)
        if (! onde.contains (p))
            return false;
    return true;
}

// --- Categorias (limpo, crunch, distorcido) ---

namespace
{
    const juce::String ficheiroCategorias = ".categorias";

    // As palavras do texto, em minúsculas, separadas por um espaço e com um espaço em cada ponta
    // (" lynx50 cl ch1 hi one dime "): procura-se " cl " para não apanhar "clássico".
    juce::String palavrasDe (const juce::String& texto)
    {
        juce::String r = " ";
        bool espacoAntes = true;
        for (auto c : simples (texto))
        {
            if (juce::CharacterFunctions::isLetterOrDigit (c) || c == '+')
            {
                r += c;
                espacoAntes = false;
            }
            else if (! espacoAntes)
            {
                r += ' ';
                espacoAntes = true;
            }
        }
        return espacoAntes ? r : r + " ";
    }

    bool temPalavra (const juce::String& p, const char* const* lista)
    {
        for (; *lista != nullptr; ++lista)
            if (p.contains (juce::String (" ") + *lista + " "))
                return true;
        return false;
    }

    bool temBocado (const juce::String& p, const char* const* lista)
    {
        for (; *lista != nullptr; ++lista)
            if (p.contains (*lista))
                return true;
        return false;
    }

    // O ganho escrito no nome ("G1", "G10", "gain 6"): de 0 a 10; -1 se não há.
    int ganhoNoNome (const juce::String& p)
    {
        juce::StringArray palavras;
        palavras.addTokens (p, " ", {});
        palavras.removeEmptyStrings();
        for (int i = 0; i < palavras.size(); ++i)
        {
            const auto& w = palavras[i];
            // "G12" é um altifalante (Celestion), não um ganho: só até 10.
            if (w.length() >= 2 && w.length() <= 3 && w[0] == 'g' && w.substring (1).containsOnly ("0123456789")
                && w.substring (1).getIntValue() <= 10)
                return w.substring (1).getIntValue();
            if (w == "gain" && i + 1 < palavras.size() && palavras[i + 1].containsOnly ("0123456789")
                && palavras[i + 1].length() <= 2 && palavras[i + 1].getIntValue() <= 10)
                return palavras[i + 1].getIntValue();
        }
        return -1;
    }

    Categoria categoriaDaChave (const juce::String& chave)
    {
        const auto c = chave.trim().toLowerCase();
        return c == "limpo" ? Categoria::limpo : c == "crunch" ? Categoria::crunch
             : c == "distorcido" ? Categoria::distorcido : Categoria::automatica;
    }

    juce::String caminhoNaBiblioteca (const juce::File& pasta, const juce::File& modelo)
    {
        return modelo.isAChildOf (pasta) ? modelo.getRelativePathFrom (pasta).replaceCharacter ('\\', '/')
                                         : modelo.getFullPathName();
    }

    // As linhas do ".categorias": caminho -> categoria (ordem do ficheiro).
    juce::StringPairArray leCategorias (const juce::File& pasta)
    {
        juce::StringPairArray escolhas (false);
        juce::StringArray linhas;
        linhas.addLines (pasta.getChildFile (ficheiroCategorias).loadFileAsString());
        for (const auto& linha : linhas)
            if (linha.containsChar ('\t'))
                if (const auto c = categoriaDaChave (linha.fromLastOccurrenceOf ("\t", false, false)); c != Categoria::automatica)
                    escolhas.set (linha.upToLastOccurrenceOf ("\t", false, false), chaveCategoria (c));
        return escolhas;
    }
}

Categoria categoriaAutomatica (const juce::String& tom, const juce::String& texto)
{
    // 1. O que o ficheiro diz.
    const auto t = tom.trim().toLowerCase();
    if (t == "clean")
        return Categoria::limpo;
    if (t == "crunch")
        return Categoria::crunch;
    if (t == "overdrive" || t == "hi_gain" || t == "fuzz")
        return Categoria::distorcido;
    // As etiquetas do Tone3000 (21/12/2026: os modelos do instalador trazem-nas no "tone_type").
    if (t == "high-gain" || t == "high_gain" || t == "metal" || t == "djent" || t == "distortion" || t == "fuzzy")
        return Categoria::distorcido;
    if (t == "breakup" || t == "blues")
        return Categoria::crunch;

    // 2. Palavras no texto.
    const auto p = palavrasDe (texto);
    static const char* const limpoPalavra[] = { "clean", "cln", "cl", "klean", "norm", "normal", "twin", nullptr };
    static const char* const limpoBocado[]  = { "clean", "klean", "twin", " bright off ", nullptr };
    static const char* const crunchPalavra[] = { "edge", "jtm", "plexi", nullptr };
    static const char* const crunchBocado[]  = { "crunch", "breakup", "break up", "plexi", " low gain ", " lo gain ", nullptr };
    static const char* const distPalavra[] = { "lead", "crush", "metal", "overdrive", "od", "fuzz", "djent", nullptr };
    static const char* const distBocado[]  = { " high gain ", " hi gain ", " higain ", "highgain", "sphere of pain", "metal", "overdrive", nullptr };
    static const char* const fracoDist[]   = { "gain", "rhythm", "rhy", "drive", nullptr };   // só sem palavras de limpo

    // O ganho escrito no nome manda ("Bright Off - G1" limpo, "G2" crunch, "G10" distorcido).
    if (const int g = ganhoNoNome (p); g >= 0)
        return g <= 1 ? Categoria::limpo : g <= 7 ? Categoria::crunch : Categoria::distorcido;
    if (temPalavra (p, distPalavra) || temBocado (p, distBocado))
        return Categoria::distorcido;
    if (temPalavra (p, crunchPalavra) || temBocado (p, crunchBocado))   // "CLEAN Rock-Crunch": crunch
        return Categoria::crunch;
    const bool limpo = temPalavra (p, limpoPalavra) || temBocado (p, limpoBocado);
    if (limpo)
    {
        // O canal limpo com a entrada "Hi" ("Ch1-Hi"): já parte.
        static const char* const alto[] = { "hi", "high", nullptr };
        return temPalavra (p, alto) ? Categoria::crunch : Categoria::limpo;
    }
    if (temPalavra (p, fracoDist))
        return Categoria::distorcido;

    // 3. Sem pistas.
    return Categoria::crunch;
}

Categoria categoriaAutomatica (const Modelo& m)
{
    return categoriaAutomatica (m.tom, m.nome + " " + m.equipamento + " " + m.pastas.joinIntoString (" ") + " "
                                           + m.ficheiro.getFileNameWithoutExtension());
}

bool ePedal (const Modelo& m)
{
    if (m.tipo.equalsIgnoreCase ("pedal"))
        return true;
    for (const auto& p : m.pastas)
        if (p.equalsIgnoreCase ("pedais") || p.equalsIgnoreCase ("pedals") || p.equalsIgnoreCase ("pedal"))
            return true;
    return false;
}

bool eOutboard (const Modelo& m)
{
    if (m.tipo.equalsIgnoreCase ("studio") || m.tipo.equalsIgnoreCase ("outboard"))
        return true;
    for (const auto& p : m.pastas)
        if (p.equalsIgnoreCase ("outboard") || p.equalsIgnoreCase ("studio") || p.equalsIgnoreCase (juce::String::fromUTF8 ("estúdio")) || p.equalsIgnoreCase ("estudio"))
            return true;
    return false;
}

juce::String chaveCategoria (Categoria c)
{
    return c == Categoria::limpo ? "limpo" : c == Categoria::crunch ? "crunch" : c == Categoria::distorcido ? "distorcido" : "";
}

juce::String nomeCategoria (Categoria c)
{
    // Os nomes dos canais do amp (21/12/2026, com os filtros por botão da lista): iguais nas duas línguas.
    return c == Categoria::limpo ? juce::String ("Clean") : c == Categoria::crunch ? juce::String ("Crunch")
         : c == Categoria::distorcido ? juce::String ("Lead") : lingua::T ("Automático");
}

bool escolheCategoria (const juce::File& pasta, const juce::File& modelo, Categoria categoria)
{
    auto escolhas = leCategorias (pasta);
    const auto caminho = caminhoNaBiblioteca (pasta, modelo);
    escolhas.remove (juce::StringRef (caminho));
    if (categoria != Categoria::automatica)
        escolhas.set (caminho, chaveCategoria (categoria));

    juce::StringArray linhas;
    for (const auto& c : escolhas.getAllKeys())
        linhas.add (c + "\t" + escolhas[c]);
    const auto ficheiro = pasta.getChildFile (ficheiroCategorias);
    if (linhas.isEmpty())
        return ! ficheiro.exists() || ficheiro.deleteFile();
    return pasta.createDirectory() && ficheiro.replaceWithText (linhas.joinIntoString ("\n") + "\n");
}

void aplicaCategorias (const juce::File& pasta, std::vector<Modelo>& modelos)
{
    const auto escolhas = leCategorias (pasta);
    for (auto& m : modelos)
    {
        const auto c = categoriaDaChave (escolhas[caminhoNaBiblioteca (pasta, m.ficheiro)]);
        m.categoriaEscolhida = c != Categoria::automatica;
        m.categoria = m.categoriaEscolhida ? c : categoriaAutomatica (m);
    }
}

// --- Os nomes que o utilizador deu ---

namespace
{
    const juce::String ficheiroNomes = ".nomes";

    // Os nomes sem marcas do que vem com o programa (v1.02): ".nomes-de-origem", no mesmo formato (as
    // pastas acabam em "/"), escrito pelo modelos-livres.py e copiado pelo juntaModelosDeOrigem.
    // Valem quando o utilizador não deu outro nome.
    const juce::String ficheiroNomesDeOrigem = ".nomes-de-origem";

    // Os dois ficheiros leem-se muitas vezes (cada linha das listas, o modelo do canal): ficam em
    // memória enquanto não mudam no disco.
    using Nomes = std::map<juce::String, juce::String>;
    struct NomesLidos { juce::Time quando; juce::int64 tamanho = -1; std::shared_ptr<const Nomes> nomes; juce::uint32 visto = 0; };
    struct MemoriaNomes { juce::CriticalSection trinco; std::map<juce::String, NomesLidos> lidos; };
    MemoriaNomes& memoriaNomes()
    {
        static MemoriaNomes m;
        return m;
    }

    Nomes separaNomes (const juce::String& texto)
    {
        Nomes nomes;
        juce::StringArray linhas;
        linhas.addLines (texto);
        for (const auto& linha : linhas)
            if (linha.containsChar ('\t'))
                if (const auto n = linha.fromLastOccurrenceOf ("\t", false, false).trim(); n.isNotEmpty())
                    nomes[linha.upToLastOccurrenceOf ("\t", false, false)] = n;
        return nomes;
    }

    std::shared_ptr<const Nomes> leNomesDe (const juce::File& f)
    {
        auto& memoria = memoriaNomes();
        const juce::ScopedLock l (memoria.trinco);
        auto& lido = memoria.lidos[f.getFullPathName()];
        const auto agora = juce::Time::getMillisecondCounter();
        if (lido.nomes != nullptr && agora - lido.visto < 500)   // (o ecrã pergunta 20 vezes por segundo: o disco, só duas)
            return lido.nomes;
        lido.visto = agora;
        const auto quando = f.getLastModificationTime();
        const auto tamanho = f.existsAsFile() ? f.getSize() : (juce::int64) -1;
        if (lido.nomes == nullptr || lido.quando != quando || lido.tamanho != tamanho)
        {
            auto nomes = std::make_shared<Nomes>();
            if (tamanho >= 0)
                *nomes = separaNomes (f.loadFileAsString());
            lido = { quando, tamanho, nomes, agora };
        }
        return lido.nomes;
    }

    // Depois de o programa o escrever (a data do ficheiro só anda de segundo a segundo nalguns discos).
    void esqueceNomesDe (const juce::File& f)
    {
        auto& memoria = memoriaNomes();
        const juce::ScopedLock l (memoria.trinco);
        memoria.lidos.erase (f.getFullPathName());
    }

    std::shared_ptr<const Nomes> leNomes (const juce::File& pasta)         { return leNomesDe (pasta.getChildFile (ficheiroNomes)); }
    std::shared_ptr<const Nomes> leNomesDeOrigem (const juce::File& pasta) { return leNomesDe (pasta.getChildFile (ficheiroNomesDeOrigem)); }

    // Os mesmos nomes, dentro do programa (v1.05): o ficheiro vem com o instalador, e quem atualizava pelo próprio programa
    // ficava sem ele e via as marcas. O ficheiro, se houver, passa à frente.
    const Nomes& nomesDoPrograma()
    {
        static const Nomes nomes = separaNomes (juce::String::fromUTF8 (nomesdeorigem::NomesDeOrigem_txt, nomesdeorigem::NomesDeOrigem_txtSize));
        return nomes;
    }

    juce::String procuraNome (const Nomes& nomes, const juce::String& caminho)
    {
        const auto it = nomes.find (caminho);
        return it != nomes.end() ? it->second : juce::String();
    }

    juce::String procuraNomeDeOrigem (const Nomes& doFicheiro, const juce::String& caminho)
    {
        const auto n = procuraNome (doFicheiro, caminho);
        return n.isNotEmpty() ? n : procuraNome (nomesDoPrograma(), caminho);
    }

    // As pastas com os nomes sem marcas.
    void pastasSemMarcas (juce::StringArray& pastas, const Nomes& deOrigem)
    {
        juce::String ate;
        for (auto& p : pastas)
        {
            ate << p << "/";
            if (const auto n = procuraNomeDeOrigem (deOrigem, ate); n.isNotEmpty())
                p = n;
        }
    }
}

juce::String nomeDeOrigem (const juce::File& pasta, const juce::File& modelo)
{
    return procuraNomeDeOrigem (*leNomesDeOrigem (pasta), caminhoNaBiblioteca (pasta, modelo));
}

juce::File modeloPorOmissao (const std::vector<Modelo>& modelos, Categoria categoria, const juce::File& pasta)
{
    // Os escolhidos (amp e coluna juntos, não precisam de IR): um limpo, um crunch, um de ganho alto.
    const char* escolhidos[] { "Tone3000 (livres)/Amplificador e coluna/Two Rock Studio Signature + OX Box 2x12 Two Rock Cab (V2)/All 5s Traditional.nam",
                               "Tone3000 (livres)/Amplificador e coluna/Marshall jubilee 2555x/Marshall Jubilee.nam",
                               "Tone3000 (livres)/Amplificador e coluna/Engl Powerball II/Engle_Powerball_II.nam" };
    const int k = categoria == Categoria::limpo ? 0 : categoria == Categoria::crunch ? 1 : 2;
    for (const auto& m : modelos)
        if (caminhoNaBiblioteca (pasta, m.ficheiro) == escolhidos[k] && ! ePedal (m))
            return m.ficheiro;

    const Modelo* melhor = nullptr;
    auto pontos = [categoria] (const Modelo& m)
    {
        return (m.categoria == categoria ? 4 : 0) + (m.cabine == Cabine::incluida ? 2 : 0) + (std::isfinite (m.esr) ? 1 : 0);
    };
    for (const auto& m : modelos)
    {
        if (ePedal (m))
            continue;
        if (melhor == nullptr || pontos (m) > pontos (*melhor)
            || (pontos (m) == pontos (*melhor) && std::isfinite (m.esr) && m.esr < melhor->esr))
            melhor = &m;
    }
    return melhor != nullptr ? melhor->ficheiro : juce::File();
}

bool escolheNome (const juce::File& pasta, const juce::File& modelo, const juce::String& nome)
{
    auto nomes = *leNomes (pasta);
    const auto caminho = caminhoNaBiblioteca (pasta, modelo);
    nomes.erase (caminho);
    // (sem tabs nem mudanças de linha, que estragavam o ficheiro)
    const auto limpo = nome.replaceCharacters ("\t\r\n", "   ").trim();
    Modelo m;
    juce::String erro;
    const auto deOrigem = nomeDeOrigem (pasta, modelo);
    const bool igual = deOrigem.isNotEmpty() ? limpo == deOrigem
                     : eModeloNam (modelo) ? leNam (modelo, m, erro) && limpo == m.nomeOriginal
                                           : limpo == modelo.getFileNameWithoutExtension();   // (uma IR)
    if (limpo.isNotEmpty() && ! igual)
        nomes[caminho] = limpo;

    juce::StringArray linhas;
    for (const auto& [c, n] : nomes)
        linhas.add (c + "\t" + n);
    const auto ficheiro = pasta.getChildFile (ficheiroNomes);
    const juce::ScopeGuard esquece { [&ficheiro] { esqueceNomesDe (ficheiro); } };
    if (linhas.isEmpty())
        return ! ficheiro.exists() || ficheiro.deleteFile();
    return pasta.createDirectory() && ficheiro.replaceWithText (linhas.joinIntoString ("\n") + "\n");
}

juce::String nomeProprio (const juce::File& pasta, const juce::File& modelo)
{
    const auto n = procuraNome (*leNomes (pasta), caminhoNaBiblioteca (pasta, modelo));
    return n.isNotEmpty() ? n : nomeDeOrigem (pasta, modelo);
}

juce::String nomeParaMostrar (const juce::File& pasta, const juce::File& ficheiro)
{
    if (ficheiro == juce::File())
        return {};
    const auto n = nomeProprio (pasta, ficheiro);
    return n.isNotEmpty() ? n : ficheiro.getFileNameWithoutExtension();
}

juce::String nomeDoModelo (const juce::File& pasta, const juce::File& modelo)
{
    if (const auto n = nomeProprio (pasta, modelo); n.isNotEmpty())
        return n;
    Modelo m;
    juce::String erro;
    return leNam (modelo, m, erro) && m.nome.isNotEmpty() ? m.nome : modelo.getFileNameWithoutExtension();
}

juce::StringArray pastasParaMostrar (const juce::File& ficheiro, const juce::File& raiz)
{
    auto pastas = subpastas (ficheiro, raiz);
    pastasSemMarcas (pastas, *leNomesDeOrigem (raiz));
    return pastas;
}

void aplicaNomes (const juce::File& pasta, std::vector<Modelo>& modelos)
{
    const auto nomes = leNomes (pasta);
    const auto deOrigem = leNomesDeOrigem (pasta);
    for (auto& m : modelos)
    {
        if (m.nomeOriginal.isEmpty())
            m.nomeOriginal = m.nome;
        const auto caminho = caminhoNaBiblioteca (pasta, m.ficheiro);
        if (const auto o = procuraNomeDeOrigem (*deOrigem, caminho); o.isNotEmpty())
        {
            // Um modelo que veio com o programa: o nome sem marcas passa a ser o original, e o
            // equipamento dos metadados (a marca) sai do detalhe; as pastas dos tones também mudam.
            m.nomeOriginal = o;
            if (m.equipamento.isNotEmpty() && m.detalhe.startsWith (m.equipamento))
                m.detalhe = m.detalhe.substring (m.equipamento.length()).trimCharactersAtStart (juce::String::fromUTF8 (" ·"));
            pastasSemMarcas (m.pastas, *deOrigem);
        }
        const auto n = procuraNome (*nomes, caminho);
        m.nome = n.isNotEmpty() ? n : m.nomeOriginal;
    }
}
}
