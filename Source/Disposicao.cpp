#include "Disposicao.h"
#include "PastaUtilizador.h"

namespace disposicao
{
const juce::StringArray& Disposicao::ids()
{
    static const juce::StringArray todos {
        "CLEAN", "CRUNCH", "LEAD", "CABINE",
        "COMPRESSOR", "OCTAVER", "FUZZ", "BOOST", "DELAY",
        "REVERB", "CHORUS", "SINTETIZADOR", "ARPEJO", "LOOPER",
        "GATE", "TAP", "AFINADOR", "OUTPUT", "EQ"
    };
    return todos;
}

Disposicao Disposicao::porOmissao()
{
    Disposicao d;
    // Os canais mais altos e a cabine um pouco mais estreita, como antes de haver o modo Editar.
    d.filas.push_back ({ 1.45f, { { "CLEAN" }, { "CRUNCH" }, { "LEAD" }, { "CABINE", 0.78f } } });
    const auto& todos = ids();
    for (int fila = 0; fila < 3; ++fila)
    {
        Fila f;
        for (int i = 0; i < 5; ++i)
            f.mosaicos.push_back ({ todos[4 + fila * 5 + i] });
        d.filas.push_back (f);
    }
    return d;
}

juce::var Disposicao::paraVar() const
{
    auto* raiz = new juce::DynamicObject();
    raiz->setProperty ("versao", 1);
    raiz->setProperty ("tema", tema);
    juce::Array<juce::var> listaFilas;
    for (const auto& f : filas)
    {
        auto* fila = new juce::DynamicObject();
        fila->setProperty ("altura", f.altura);
        juce::Array<juce::var> lista;
        for (const auto& m : f.mosaicos)
        {
            auto* mosaico = new juce::DynamicObject();
            mosaico->setProperty ("id", m.id);
            mosaico->setProperty ("largura", m.largura);
            if (m.cor.isNotEmpty())
                mosaico->setProperty ("cor", m.cor);
            lista.add (juce::var (mosaico));
        }
        fila->setProperty ("mosaicos", lista);
        listaFilas.add (juce::var (fila));
    }
    raiz->setProperty ("filas", listaFilas);
    juce::Array<juce::var> lista;
    for (const auto& id : escondidos)
        lista.add (id);
    raiz->setProperty ("escondidos", lista);
    return juce::var (raiz);
}

Disposicao Disposicao::deVar (const juce::var& v)
{
    auto d = porOmissao();
    const auto* filasVar = v.getProperty ("filas", {}).getArray();
    if (! v.isObject() || filasVar == nullptr)
        return d;

    d.filas.clear();
    d.tema = v.getProperty ("tema", "escuro").toString();
    for (const auto& filaVar : *filasVar)
    {
        Fila f;
        f.altura = (float) (double) filaVar.getProperty ("altura", 1.0);
        if (const auto* mosaicos = filaVar.getProperty ("mosaicos", {}).getArray())
            for (const auto& m : *mosaicos)
                f.mosaicos.push_back ({ m.getProperty ("id", {}).toString(),
                                        (float) (double) m.getProperty ("largura", 1.0),
                                        m.getProperty ("cor", {}).toString() });
        d.filas.push_back (f);
    }
    if (const auto* lista = v.getProperty ("escondidos", {}).getArray())
        for (const auto& id : *lista)
            d.escondidos.add (id.toString());
    d.arruma();
    return d;
}

Disposicao Disposicao::le (const juce::File& f)
{
    if (! f.existsAsFile())
        return porOmissao();
    return deVar (juce::JSON::parse (f));
}

bool Disposicao::grava (const juce::File& f) const
{
    return f.getParentDirectory().createDirectory() && f.replaceWithText (juce::JSON::toString (paraVar()));
}

void Disposicao::arruma()
{
    const auto& todos = ids();
    juce::StringArray vistos;
    for (auto& f : filas)
    {
        std::vector<Mosaico> bons;
        for (auto& m : f.mosaicos)
            if (todos.contains (m.id) && ! vistos.contains (m.id))
            {
                vistos.add (m.id);
                if (! std::isfinite (m.largura))
                    m.largura = 1.0f;
                m.largura = juce::jlimit (larguraMinima, larguraMaxima, m.largura);
                if (corDe (m.cor).isTransparent())
                    m.cor = {};
                bons.push_back (m);
            }
        f.mosaicos = bons;
        if (! std::isfinite (f.altura))
            f.altura = 1.0f;
        f.altura = juce::jlimit (alturaMinima, alturaMaxima, f.altura);
    }
    filas.erase (std::remove_if (filas.begin(), filas.end(), [] (const Fila& f) { return f.mosaicos.empty(); }), filas.end());

    juce::StringArray esconder;
    for (const auto& id : escondidos)
        if (todos.contains (id) && ! vistos.contains (id) && ! esconder.contains (id))
            esconder.add (id);
    escondidos = esconder;

    // Os que não estão em lado nenhum (mosaicos novos de uma versão nova) vão para a última fila.
    for (const auto& id : todos)
        if (! vistos.contains (id) && ! escondidos.contains (id))
        {
            if (filas.empty())
                filas.push_back ({});
            filas.back().mosaicos.push_back ({ id });
        }

    bool temaConhecido = false;
    for (const auto& t : temas())
        temaConhecido = temaConhecido || tema == t.id;
    if (! temaConhecido)
        tema = "escuro";
}

Mosaico* Disposicao::procura (const juce::String& id)
{
    for (auto& f : filas)
        for (auto& m : f.mosaicos)
            if (m.id == id)
                return &m;
    return nullptr;
}

bool Disposicao::visivel (const juce::String& id) const
{
    for (const auto& f : filas)
        for (const auto& m : f.mosaicos)
            if (m.id == id)
                return true;
    return false;
}

bool Disposicao::move (const juce::String& id, int fila, int posicao)
{
    if (! ids().contains (id) || fila < 0 || fila > (int) filas.size())
        return false;

    // Tira-o de onde está (de uma fila ou dos escondidos), lembrando a largura e a cor.
    Mosaico mosaico { id };
    for (int f = 0; f < (int) filas.size(); ++f)
    {
        auto& lista = filas[(size_t) f].mosaicos;
        for (int i = 0; i < (int) lista.size(); ++i)
            if (lista[(size_t) i].id == id)
            {
                mosaico = lista[(size_t) i];
                lista.erase (lista.begin() + i);
                if (f == fila && i < posicao)
                    --posicao;   // na mesma fila, os de depois andaram uma casa
                break;
            }
    }
    escondidos.removeString (id);

    if (fila == (int) filas.size())
        filas.push_back ({});
    auto& destino = filas[(size_t) fila].mosaicos;
    posicao = juce::jlimit (0, (int) destino.size(), posicao);
    destino.insert (destino.begin() + posicao, mosaico);

    // Filas que ficaram vazias desaparecem.
    filas.erase (std::remove_if (filas.begin(), filas.end(), [] (const Fila& f) { return f.mosaicos.empty(); }), filas.end());
    return true;
}

bool Disposicao::esconde (const juce::String& id)
{
    if (! visivel (id))
        return false;
    for (auto& f : filas)
        f.mosaicos.erase (std::remove_if (f.mosaicos.begin(), f.mosaicos.end(), [&] (const Mosaico& m) { return m.id == id; }),
                          f.mosaicos.end());
    filas.erase (std::remove_if (filas.begin(), filas.end(), [] (const Fila& f) { return f.mosaicos.empty(); }), filas.end());
    escondidos.addIfNotAlreadyThere (id);
    return true;
}

const std::vector<Cor>& paleta()
{
    static const std::vector<Cor> cores {
        { "azul",     "Azul",     0xff1f6feb },
        { "laranja",  "Laranja",  0xffd4540a },
        { "vermelho", "Vermelho", 0xffd2283a },
        { "verde",    "Verde",    0xff37d283 },
        { "amarelo",  "Amarelo",  0xffffd23f },
        { "roxo",     "Roxo",     0xff8a5cf6 },
        { "rosa",     "Rosa",     0xffe8579b },
        { "ciano",    "Ciano",    0xff22c3d6 },
        { "branco",   "Branco",   0xffeef1f4 },
        { "cinzento", "Cinzento", 0xff7d8894 },
    };
    return cores;
}

juce::Colour corDe (const juce::String& id)
{
    for (const auto& c : paleta())
        if (id == c.id)
            return juce::Colour (c.argb);
    return juce::Colours::transparentBlack;
}

const std::vector<Tema>& temas()
{
    static const std::vector<Tema> lista {
        { "escuro",    "Escuro" },
        { "claro",     "Claro" },
        { "contraste", "Alto contraste" },
    };
    return lista;
}

juce::File ficheiro()
{
    return pastaUtilizador().getChildFile ("Palco.json");
}
}
