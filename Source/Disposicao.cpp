#include "Disposicao.h"
#include "PastaUtilizador.h"

namespace disposicao
{
const std::vector<Ambiente>& ambientes()
{
    // As cores de cada um estão no Palco (ambiente::todos()), pela mesma ordem.
    static const std::vector<Ambiente> lista {
        // v0.66 (o redesenho R1, 10/12/2026): os quatro escolhidos no canvas; o Carvão é o de origem.
        { "carvao",   "Carvão" },
        { "noite",    "Azul-noite" },
        { "mono",     "Monocromo" },
        { "aluminio", "Alumínio" },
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
    // Os ambientes de antes da v0.66 passam ao mais parecido dos novos.
    auto amb = v.getProperty ("ambiente", "carvao").toString();
    if (amb == "ambar") amb = "carvao";
    else if (amb == "grafite") amb = "noite";
    else if (amb == "creme") amb = "aluminio";
    d.ambiente = ambienteExiste (amb) ? amb : juce::String ("carvao");
    // Os estilos de potenciómetro (v0.37; sem eles, ou com um que não existe: o clássico).
    const auto potA = v.getProperty ("potAmp", "classico").toString(), potP = v.getProperty ("potPedais", "classico").toString();
    d.potAmp = indiceDoEstiloPot (potA) >= 0 ? potA : juce::String ("classico");
    d.potPedais = indiceDoEstiloPot (potP) >= 0 ? potP : juce::String ("classico");
    // O aspeto do amp (v0.38; sem ele, ou com um que não existe: o de origem, «ao longe»).
    const auto vista = v.getProperty ("vistaAmp", "longe").toString();
    d.vistaAmp = indiceDaVistaAmp (vista) >= 0 ? vista : juce::String ("longe");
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
