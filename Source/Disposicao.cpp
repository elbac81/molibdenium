#include "Disposicao.h"
#include "PastaUtilizador.h"

namespace disposicao
{
const std::vector<Ambiente>& ambientes()
{
    // As cores de cada um estão no Palco (ambiente::todos()), pela mesma ordem.
    static const std::vector<Ambiente> lista {
        // v0.66 (o redesenho R1) trouxe quatro; a v0.69 deixou só o Carvão; a v0.83 (pedido do
        // utilizador, 14/12/2026) três, escolhidos nas Opções.
        // v0.88 (escolha do utilizador, 16/12/2026): o Grafite, o único que o programa usa.
        { "grafite",  "Grafite" },
        { "claro",    "Grafite claro" },   // v0.89: o esquema claro, nas Opções
        { "palco",    "Palco" },           // v0.90: só o Live mode (maquete D5); não está nas Opções
        { "carvao",   "Carvão" },
        { "aluminio", "Alumínio" },
        { "oled",     "OLED" },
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
        { "aparelho", "Botão de aparelho" },   // v0.88: o de origem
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

const std::vector<Fundo>& fundos()
{
    // (v0.83) As fotografias são do utilizador; ele decide quais ficam (sem carregar outras).
    static const std::vector<Fundo> lista {
        { "liso",    "Liso" },
        { "madeira", "Madeira" },
        { "metal",   "Metal escovado" },
    };
    return lista;
}

bool fundoExiste (const juce::String& id)
{
    for (const auto& f : fundos())
        if (id == f.id)
            return true;
    return false;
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
    raiz->setProperty ("fundo", fundo);
    raiz->setProperty ("potAmp", potAmp);
    raiz->setProperty ("potPedais", potPedais);
    raiz->setProperty ("botao", potPedais == "arco" ? "anel" : "aparelho");   // v0.88: o que conta ao ler
    raiz->setProperty ("vistaAmp", vistaAmp);
    raiz->setProperty ("poupanca", poupanca);
    raiz->setProperty ("dicas", dicas);
    raiz->setProperty ("parametros", simples ? "simples" : "completos");
    raiz->setProperty ("parametrosAoContrario", simplesExcecoes.joinIntoString (","));
    raiz->setProperty ("qualidadeSugerida", poupancaSugerida);
    raiz->setProperty ("guitarraDaMedida", guitarraDaMedida);
    raiz->setProperty ("youtube", youtube);
    raiz->setProperty ("ladoRecolhido", ladoRecolhido);
    raiz->setProperty ("esquema", ambiente == "claro" ? "claro" : "escuro");   // v0.89: o que conta ao ler
    return juce::var (raiz);
}

Disposicao Disposicao::deVar (const juce::var& v)
{
    Disposicao d;
    if (! v.isObject())
        return d;
    // Os ficheiros de antes (versão 3 e anteriores: filas, temas, estilos) só dão a poupança.
    // v0.69 (pedido do utilizador, 12/12/2026): o menu Layout deixou de ter o ambiente, os estilos
    // dos potenciómetros e o aspeto do amp. O que estiver gravado já não conta: fica sempre
    // «Arco e ponteiro» no amp e nos pedais, e o amp «ao longe» (a cara C1).
    // v0.83: o esquema de cores e o fundo voltaram (nas Opções).
    // v0.85 (pedido do utilizador, 15/12/2026: «não quero mais que seja configurável»): sempre Carvão
    // e o fundo de madeira; o que estiver gravado já não conta.
    // v0.88 (escolha do utilizador, 16/12/2026): sempre o Grafite com o fundo liso. Os botões
    // rotativos são o de aparelho (o de origem) ou o anel com o número («arco»), nas Opções.
    // v0.89 (escolha do utilizador, 17/12/2026): o esquema escuro (o de origem) ou o claro, nas Opções;
    // lê-se de "esquema", novo (o "ambiente" dos ficheiros de antes não conta).
    // v1.14 (pedido do utilizador, 27/12/2026): o claro deixou de se poder escolher; fica sempre o escuro.
    d.ambiente = "grafite";
    d.fundo = "liso";
    // (lê-se de "botao", novo: o "potAmp" dos ficheiros de antes da v0.69 pode dizer "arco", que era outro desenho)
    d.potAmp = d.potPedais = v.getProperty ("botao", "aparelho").toString() == "anel" ? "arco" : "aparelho";
    d.vistaAmp = "longe";
    d.poupanca = (bool) v.getProperty ("poupanca", false);
    d.dicas = (bool) v.getProperty ("dicas", true);
    d.simples = v.getProperty ("parametros", "completos").toString() == "simples";
    d.simplesExcecoes.addTokens (v.getProperty ("parametrosAoContrario", "").toString(), ",", "");
    d.simplesExcecoes.removeEmptyStrings();
    d.poupancaSugerida = (bool) v.getProperty ("qualidadeSugerida", false);
    d.guitarraDaMedida = v.getProperty ("guitarraDaMedida", "").toString();
    d.youtube = v.getProperty ("youtube", "").toString();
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
