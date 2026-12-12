#include "Disposicao.h"
#include "PastaUtilizador.h"

namespace disposicao
{
const std::vector<Ambiente>& ambientes()
{
    // As cores de cada um estão no Palco (ambiente::todos()), pela mesma ordem.
    static const std::vector<Ambiente> lista {
        // v0.66 (o redesenho R1) trouxe quatro; desde a v0.69 fica só o Carvão (pedido do utilizador,
        // 12/12/2026), e o menu Layout deixou de os oferecer.
        { "carvao",   "Carvão" },
    };
    return lista;
}

const std::vector<EstiloPot>& estilosPot()
{
    static const std::vector<EstiloPot> lista {
        { "classico", "Clássico" },
        { "arco",     "Arco de valor" },
        { "led",      "Anel de LED" },
        { "plano",    "Plano minimalista" },
        { "ponteiro", "Arco e ponteiro" },
        { "neon",     "Neon" },
        { "metal",    "Metal escovado" },
    };
    return lista;
}

const std::vector<VistaAmp>& vistasAmp()
{
    static const std::vector<VistaAmp> lista {
        { "longe",    "Ler ao longe" },
        { "classico", "Clássico" },
    };
    return lista;
}

int indiceDaVistaAmp (const juce::String& id)
{
    const auto& l = vistasAmp();
    for (size_t i = 0; i < l.size(); ++i)
        if (id == l[i].id)
            return (int) i;
    return -1;
}

int indiceDoEstiloPot (const juce::String& id)
{
    const auto& l = estilosPot();
    for (size_t i = 0; i < l.size(); ++i)
        if (id == l[i].id)
            return (int) i;
    return -1;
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
    raiz->setProperty ("potAmp", potAmp);
    raiz->setProperty ("potPedais", potPedais);
    raiz->setProperty ("vistaAmp", vistaAmp);
    raiz->setProperty ("poupanca", poupanca);
    raiz->setProperty ("poupancaSugerida", poupancaSugerida);
    raiz->setProperty ("ladoRecolhido", ladoRecolhido);
    return juce::var (raiz);
}

Disposicao Disposicao::deVar (const juce::var& v)
{
    Disposicao d;
    if (! v.isObject())
        return d;
    // Os ficheiros de antes (versão 3 e anteriores: filas, temas, estilos) só dão a poupança.
    // v0.69 (pedido do utilizador, 12/12/2026): o menu Layout deixou de ter o ambiente, os estilos
    // dos potenciómetros e o aspeto do amp. O que estiver gravado já não conta: fica sempre o
    // Carvão, «Arco e ponteiro» no amp e nos pedais, e o amp «ao longe» (a cara C1).
    d.ambiente = "carvao";
    d.potAmp = d.potPedais = "ponteiro";
    d.vistaAmp = "longe";
    d.poupanca = (bool) v.getProperty ("poupanca", false);
    d.poupancaSugerida = (bool) v.getProperty ("poupancaSugerida", false);
    d.ladoRecolhido = (bool) v.getProperty ("ladoRecolhido", false);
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
