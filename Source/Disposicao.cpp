#include "Disposicao.h"
#include "PastaUtilizador.h"

namespace disposicao
{
const std::vector<Ambiente>& ambientes()
{
    // As cores de cada um estão no Palco (ambiente::todos()), pela mesma ordem.
    static const std::vector<Ambiente> lista {
        { "ambar",   "Escuro âmbar" },
        { "grafite", "Grafite azul" },
        { "creme",   "Creme e cobre" },
    };
    return lista;
}

bool ambienteExiste (const juce::String& id)
{
    for (const auto& a : ambientes())
        if (id == a.id)
            return true;
    return false;
}

juce::var Disposicao::paraVar() const
{
    auto* raiz = new juce::DynamicObject();
    raiz->setProperty ("versao", 4);
    raiz->setProperty ("ambiente", ambiente);
    raiz->setProperty ("poupanca", poupanca);
    raiz->setProperty ("poupancaSugerida", poupancaSugerida);
    return juce::var (raiz);
}

Disposicao Disposicao::deVar (const juce::var& v)
{
    Disposicao d;
    if (! v.isObject())
        return d;
    // Os ficheiros de antes (versão 3 e anteriores: filas, temas, estilos) só dão a poupança.
    const auto amb = v.getProperty ("ambiente", "ambar").toString();
    d.ambiente = ambienteExiste (amb) ? amb : juce::String ("ambar");
    d.poupanca = (bool) v.getProperty ("poupanca", false);
    d.poupancaSugerida = (bool) v.getProperty ("poupancaSugerida", false);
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

juce::File ficheiro()
{
    return pastaUtilizador().getChildFile ("Palco.json");
}
}
