#include "Disposicao.h"
#include "PastaUtilizador.h"
#include <algorithm>

namespace disposicao
{
const std::vector<Zona>& zonas()
{
    // De cima para baixo: o amp e a coluna, os pedais antes do amp e os do loop (ligados ao amp por
    // cabos, logo por baixo dele), o sintetizador e o arpejo e, em baixo, as ferramentas.
    static const std::vector<Zona> lista {
        { "amp",    "AMP E COLUNA",     2.6f,  { "AMP", "EQ" } },   // o amp desenhado e, ao lado, o EQ (v0.24: deixou de ser um pedal do loop)
        { "frente", "PEDAIS EM FRENTE", 1.0f,  { "COMPRESSOR", "OCTAVER", "FUZZ", "OVERDRIVE", "BOOST", "PHASER", "UNIVIBE", "AUTO-WAH", "PITCH" } },
        { "loop",   "PEDAIS NO LOOP",   1.0f,  { "PARAM EQ", "CHORUS", "TREMOLO", "FLANGER", "SLICER", "DELAY", "REVERB" } },   // o EQ paramétrico é o primeiro do loop (v0.25)
        { "synth",  "SYNTH E LOOPER",   1.0f,  { "SINTETIZADOR", "ARPEJO", "LOOPER" } },   // o Looper veio das tools
        { "tools",  "TOOLS",            1.0f,  { "TAP", "AFINADOR", "OUTPUT" } },          // o Gate passou a botão do amp
    };
    return lista;
}

bool foraDaFilaPorOmissao (const juce::String& mosaico)
{
    // Cada fila de pedais tem 4 lugares (pedido do utilizador, 28/11/2026: "4 slots em frente do
    // amp e 4 no loop, o utilizador escolhe"). De origem ficam o compressor, o fuzz, o overdrive e
    // o boost em frente, e o chorus, o delay e o reverb no loop (o EQ passou para a linha do amp e
    // deixou um lugar livre); estes nascem fora da fila e junta-os quem os quiser, com o "+ PEDAL".
    // Os da v0.25 (Univibe e EQ paramétrico) e os da v0.34 (Auto-wah, Pitch, Flanger e Slicer)
    // também: a disposição de origem não muda.
    return mosaico == "PHASER" || mosaico == "OCTAVER" || mosaico == "TREMOLO" || mosaico == "UNIVIBE" || mosaico == "PARAM EQ"
           || mosaico == "AUTO-WAH" || mosaico == "PITCH" || mosaico == "FLANGER" || mosaico == "SLICER";
}

juce::String zonaDe (const juce::String& mosaico)
{
    for (const auto& z : zonas())
        for (auto* m : z.mosaicos)
            if (mosaico == m)
                return z.id;
    return {};
}

bool mudaDeFila (const juce::String& mosaico)
{
    const auto z = zonaDe (mosaico);
    return (z == "frente" || z == "loop") && mosaico != "DELAY" && mosaico != "REVERB";
}

bool zonaPermitida (const juce::String& mosaico, const juce::String& zona)
{
    const auto z = zonaDe (mosaico);
    if (z.isEmpty())
        return false;
    return zona == z || (mudaDeFila (mosaico) && (zona == "frente" || zona == "loop"));
}

juce::String nomeDaZona (const juce::String& zona)
{
    for (const auto& z : zonas())
        if (zona == z.id)
            return juce::String::fromUTF8 (z.nome);
    return {};
}

int ordemDaZona (const juce::String& zona)
{
    const auto& lista = zonas();
    for (size_t i = 0; i < lista.size(); ++i)
        if (zona == lista[i].id)
            return (int) i;
    return -1;
}

const juce::StringArray& Disposicao::ids()
{
    static const juce::StringArray todos = []
    {
        juce::StringArray lista;
        for (const auto& z : zonas())
            for (auto* m : z.mosaicos)
                lista.add (m);
        return lista;
    }();
    return todos;
}

Disposicao Disposicao::porOmissao()
{
    Disposicao d;
    for (const auto& z : zonas())
    {
        Fila f;
        f.zona = z.id;
        f.altura = z.altura;
        for (auto* m : z.mosaicos)
        {
            if (foraDaFilaPorOmissao (m))
                d.escondidos.add (m);
            else
                f.mosaicos.push_back ({ m, 1.0f });
        }
        d.filas.push_back (f);
    }
    return d;
}

juce::var Disposicao::paraVar() const
{
    auto* raiz = new juce::DynamicObject();
    raiz->setProperty ("versao", 3);
    raiz->setProperty ("tema", tema);
    raiz->setProperty ("estilo", estilo);
    raiz->setProperty ("poupanca", poupanca);
    raiz->setProperty ("poupancaSugerida", poupancaSugerida);
    juce::Array<juce::var> listaFilas;
    for (const auto& f : filas)
    {
        auto* fila = new juce::DynamicObject();
        fila->setProperty ("zona", f.zona);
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
    d.estilo = v.getProperty ("estilo", "classico").toString();   // os ficheiros de antes não o têm
    d.poupanca = (bool) v.getProperty ("poupanca", false);
    d.poupancaSugerida = (bool) v.getProperty ("poupancaSugerida", false);
    for (const auto& filaVar : *filasVar)
    {
        Fila f;
        f.zona = filaVar.getProperty ("zona", {}).toString();   // vazio nos ficheiros de antes das zonas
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
    // Até à versão 2 o EQ era um pedal do loop e podia tirar-se da fila (voltava com o "+ PEDAL").
    // Agora vive na linha do amp: quem o tinha tirado volta a vê-lo (só se esconde no modo Editar).
    if ((int) v.getProperty ("versao", 0) < 3)
        d.escondidos.removeString ("EQ");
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

int Disposicao::ultimaFila (const juce::String& zona) const
{
    for (int i = (int) filas.size() - 1; i >= 0; --i)
        if (filas[(size_t) i].zona == zona)
            return i;
    return (int) filas.size();
}

void Disposicao::poeNaZona (const Mosaico& m)
{
    const auto zona = zonaDe (m.id);
    const int f = ultimaFila (zona);
    if (f == (int) filas.size())
    {
        Fila nova;
        nova.zona = zona;
        for (const auto& z : zonas())
            if (zona == z.id)
                nova.altura = z.altura;
        filas.push_back (nova);
    }
    // No lugar que lhe cabe pela ordem de sempre (um pedal novo entra no meio da cadeia, onde soa).
    juce::StringArray ordem;
    for (const auto& z : zonas())
        if (zona == z.id)
            for (auto* id : z.mosaicos)
                ordem.add (id);
    auto& lista = filas[(size_t) f].mosaicos;
    const int meu = ordem.indexOf (m.id);
    auto onde = std::find_if (lista.begin(), lista.end(), [&] (const Mosaico& outro) { return ordem.indexOf (outro.id) > meu; });
    lista.insert (onde, m);
}

void Disposicao::ordena()
{
    std::stable_sort (filas.begin(), filas.end(), [] (const Fila& a, const Fila& b)
                      { return ordemDaZona (a.zona) < ordemDaZona (b.zona); });
}

void Disposicao::arruma()
{
    if (! estiloExiste (estilo))
        estilo = "classico";

    // A zona de cada fila: a que diz, se existir; senão a do primeiro mosaico conhecido.
    for (auto& f : filas)
        if (ordemDaZona (f.zona) < 0)
        {
            f.zona = {};
            for (const auto& m : f.mosaicos)
                if (const auto z = zonaDe (m.id); z.isNotEmpty())
                {
                    f.zona = z;
                    break;
                }
        }

    // Sem desconhecidos nem repetidos; os que estão numa fila de outra zona mudam-se para a sua.
    juce::StringArray vistos;
    std::vector<Mosaico> foraDaZona;
    for (auto& f : filas)
    {
        std::vector<Mosaico> bons;
        for (auto m : f.mosaicos)
        {
            const auto zona = zonaDe (m.id);
            if (zona.isEmpty() || vistos.contains (m.id))
                continue;
            vistos.add (m.id);
            if (! std::isfinite (m.largura))
                m.largura = 1.0f;
            m.largura = juce::jlimit (larguraMinima, larguraMaxima, m.largura);
            if (corDe (m.cor).isTransparent())
                m.cor = {};
            if (zonaPermitida (m.id, f.zona))
                bons.push_back (m);
            else
                foraDaZona.push_back (m);
        }
        f.mosaicos = bons;
        if (! std::isfinite (f.altura))
            f.altura = 1.0f;
        f.altura = juce::jlimit (alturaMinima, alturaMaxima, f.altura);
    }
    filas.erase (std::remove_if (filas.begin(), filas.end(), [] (const Fila& f) { return f.mosaicos.empty(); }), filas.end());
    ordena();
    for (const auto& m : foraDaZona)
        poeNaZona (m);

    juce::StringArray esconder;
    for (const auto& id : escondidos)
        if (zonaDe (id).isNotEmpty() && ! vistos.contains (id) && ! esconder.contains (id))
            esconder.add (id);
    escondidos = esconder;

    // Os que não estão em lado nenhum (mosaicos novos de uma versão nova) vão para a sua zona; os
    // que nascem fora da fila (ver foraDaFilaPorOmissao) ficam à espera do "+ PEDAL".
    for (const auto& id : ids())
        if (! vistos.contains (id) && ! escondidos.contains (id))
        {
            if (foraDaFilaPorOmissao (id))
                escondidos.add (id);
            else
                poeNaZona ({ id });
        }
    ordena();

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

juce::String Disposicao::zonaAtual (const juce::String& id) const
{
    for (const auto& f : filas)
        for (const auto& m : f.mosaicos)
            if (m.id == id)
                return f.zona;
    return {};
}

bool Disposicao::move (const juce::String& id, int fila, int posicao, const juce::String& zonaNova)
{
    auto zona = zonaDe (id);
    if (zona.isEmpty() || fila < 0 || fila > (int) filas.size())
        return false;
    if (fila < (int) filas.size() && ! zonaPermitida (id, filas[(size_t) fila].zona))
        return false;   // cada mosaico fica na sua zona (os pedais que mudam de fila, nas duas de pedais)
    if (zonaNova.isNotEmpty() && zonaPermitida (id, zonaNova))
        zona = zonaNova;
    else if (const auto agora = zonaAtual (id); agora.isNotEmpty())
        zona = agora;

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
    {
        // Fila nova da zona; a ordenação põe-na depois das outras da mesma zona.
        Fila nova;
        nova.zona = zona;
        for (const auto& z : zonas())
            if (zona == z.id)
                nova.altura = z.altura;
        filas.push_back (nova);
    }
    auto& destino = filas[(size_t) fila].mosaicos;
    posicao = juce::jlimit (0, (int) destino.size(), posicao);
    destino.insert (destino.begin() + posicao, mosaico);

    // Filas que ficaram vazias desaparecem.
    filas.erase (std::remove_if (filas.begin(), filas.end(), [] (const Fila& f) { return f.mosaicos.empty(); }), filas.end());
    ordena();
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

const std::vector<Estilo>& estilos()
{
    static const std::vector<Estilo> lista {
        { "classico",  "Clássico (amp ao lado)" },
        { "cadeia",    "Cadeia numa linha" },
        { "pedaleira", "Pedaleira" },
    };
    return lista;
}

bool estiloExiste (const juce::String& id)
{
    for (const auto& e : estilos())
        if (id == e.id)
            return true;
    return false;
}

const std::vector<Tema>& temas()
{
    static const std::vector<Tema> lista {
        { "escuro",    "Escuro" },
        { "claro",     "Claro" },
        { "contraste", "Alto contraste" },
        // v0.33: mais temas para escolher enquanto se toca (as cores estão em tema::todas(), no Palco).
        { "quente",    "Escuro quente" },
        { "bege",      "Bege" },
        { "noite",     "Azul-noite" },
        { "pedaleira", "Pedaleira a sério" },
        { "estudio",   "Estúdio claro" },
        { "rack",      "Rack" },
        { "madeira",   "Creme e madeira" },
        { "neon",      "Neon" },
        { "militar",   "Verde militar" },
        { "surf",      "Azul surf" },
        { "ardosia",   "Ardósia nórdica" },
        { "setenta",   "Laranja anos 70" },
    };
    return lista;
}

juce::File ficheiro()
{
    return pastaUtilizador().getChildFile ("Palco.json");
}
}
