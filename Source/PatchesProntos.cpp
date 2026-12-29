#include "PatchesProntos.h"
#include "PluginProcessor.h"

namespace patches
{
std::unique_ptr<NamModel> ChaveNam::carrega() const
{
    juce::String erro;
    return NamModel::load (juce::File (caminho), taxa, bloco, erro, qualidade, lite, teto, amp);
}

ChaveNam Pedido::nam (const juce::File& f, bool amp) const
{
    // A captura do Overdrive corre sempre a 1x (ver loadCapturaOd).
    return { f.getFullPathName(), f.getLastModificationTime().toMilliseconds(), taxa, bloco, amp ? qualidade : 1, amp ? teto : 1, lite, amp };
}

ChaveIr Pedido::ir (const juce::File& f) const
{
    return { f.getFullPathName(), f.getLastModificationTime().toMilliseconds(), taxaIr, faseMinima };
}

Prontos::Prontos() : Thread ("Patches prontos") {}

Prontos::~Prontos()
{
    stopThread (10000);
}

void Prontos::liga (bool sim)
{
    ligado = sim;
    if (sim)
    {
        startThread (Priority::low);
        notify();
        return;
    }
    stopThread (10000);
    const juce::ScopedLock l (trinco);
    modelos.clear();
    irs.clear();
    queridos.clear();
    irsQueridas.clear();
}

void Prontos::pede (const Pedido& p)
{
    {
        const juce::ScopedLock l (trinco);
        pedido = p;
        haPedido = true;
    }
    notify();
}

bool Prontos::tem (const ChaveNam& c) const
{
    const juce::ScopedLock l (trinco);
    const auto i = modelos.find (c);
    return i != modelos.end() && ! i->second.empty();
}

std::unique_ptr<NamModel> Prontos::tira (const ChaveNam& c)
{
    std::unique_ptr<NamModel> m;
    {
        const juce::ScopedLock l (trinco);
        if (const auto i = modelos.find (c); i != modelos.end() && ! i->second.empty())
        {
            m = std::move (i->second.back());
            i->second.pop_back();
        }
    }
    if (m != nullptr)
        notify();
    return m;
}

void Prontos::poe (const ChaveNam& c, std::unique_ptr<NamModel> m)
{
    if (m == nullptr)
        return;
    const juce::ScopedLock l (trinco);
    modelos[c].push_back (std::move (m));
}

void Prontos::deitaFora()
{
    // Fora do trinco, que apagar um modelo demora.
    std::vector<std::unique_ptr<NamModel>> lixo;
    const juce::ScopedLock l (trinco);
    for (auto& [c, v] : modelos)
    {
        const auto q = queridos.find (c);
        const size_t fica = ligado.load() && q != queridos.end() ? (size_t) q->second : 0;
        while (v.size() > fica)
        {
            lixo.push_back (std::move (v.back()));
            v.pop_back();
        }
    }
}

bool Prontos::tiraIr (const ChaveIr& c, IrPronta& ir) const
{
    const juce::ScopedLock l (trinco);
    const auto i = irs.find (c);
    if (i == irs.end())
        return false;
    ir = i->second;
    return true;
}

void Prontos::poeIr (const ChaveIr& c, const IrPronta& ir)
{
    const juce::ScopedLock l (trinco);
    if (irsQueridas.count (c) > 0)
        irs[c] = ir;
}

int Prontos::quantos() const
{
    const juce::ScopedLock l (trinco);
    int n = 0;
    for (const auto& [c, v] : modelos)
        n += (int) v.size();
    return n;
}

bool Prontos::completo() const
{
    const juce::ScopedLock l (trinco);
    if (haPedido || aFazer)
        return false;
    for (const auto& [c, n] : queridos)
        if (const auto i = modelos.find (c); estragados.count (c) == 0 && (i == modelos.end() || (int) i->second.size() < n))
            return false;
    for (const auto& c : irsQueridas)
        if (irs.count (c) == 0 && irsEstragadas.count (c) == 0)
            return false;
    return true;
}

void Prontos::leOsPatches (const Pedido& p)
{
    std::map<ChaveNam, int> nams;
    std::set<ChaveIr> irsNovas;
    for (const auto& f : p.ficheiros)
        if (const auto xml = juce::XmlDocument::parse (f))
        {
            std::map<ChaveNam, int> deste;
            auto junta = [&] (const juce::String& caminho, bool amp)
            {
                if (const juce::File m (caminho); caminho.isNotEmpty() && m.existsAsFile())
                    ++deste[p.nam (m, amp)];
            };
            for (int a = 0; a < BactoneProcessor::numAmps; ++a)
            {
                junta (xml->getStringAttribute ("nam" + juce::String (a)), true);
                const auto ir = xml->getStringAttribute ("irPath" + juce::String (a), xml->getStringAttribute ("irPath"));
                if (const juce::File i (ir); ir.isNotEmpty() && i.existsAsFile())
                    irsNovas.insert (p.ir (i));
                if (const juce::File i (xml->getStringAttribute ("irB" + juce::String (a))); i.existsAsFile())   // (v1.23) o 2.º microfone
                    irsNovas.insert (p.ir (i));
            }
            junta (xml->getStringAttribute ("odCaptura"), false);
            for (const auto& [c, n] : deste)
                nams[c] = juce::jmax (nams[c], n);
        }
    {
        const juce::ScopedLock l (trinco);
        queridos = std::move (nams);
        irsQueridas = std::move (irsNovas);
        for (auto i = irs.begin(); i != irs.end();)
            i = irsQueridas.count (i->first) == 0 ? irs.erase (i) : std::next (i);
    }
    deitaFora();   // os que já não fazem falta
}

bool Prontos::fazUm()
{
    ChaveNam nam;
    ChaveIr ir;
    bool haNam = false, haIr = false;
    {
        const juce::ScopedLock l (trinco);
        for (const auto& [c, n] : queridos)
            if (const auto i = modelos.find (c); estragados.count (c) == 0 && (i == modelos.end() || (int) i->second.size() < n))
            {
                nam = c;
                haNam = true;
                break;
            }
        if (! haNam)
            for (const auto& c : irsQueridas)
                if (irs.count (c) == 0 && irsEstragadas.count (c) == 0)
                {
                    ir = c;
                    haIr = true;
                    break;
                }
        aFazer = haNam || haIr;
    }
    if (haNam)
    {
        auto m = nam.carrega();
        const juce::ScopedLock l (trinco);
        if (m == nullptr)
            estragados.insert (nam);
        else
            modelos[nam].push_back (std::move (m));   // (se entretanto deixou de fazer falta, sai na próxima leitura)
    }
    else if (haIr)
    {
        IrPronta pronta;
        const bool deu = BactoneProcessor::preparaIr (juce::File (ir.caminho), ir.taxa, ir.faseMinima, pronta);
        const juce::ScopedLock l (trinco);
        if (deu)
            irs[ir] = std::move (pronta);
        else
            irsEstragadas.insert (ir);
    }
    return haNam || haIr;
}

void Prontos::run()
{
    while (! threadShouldExit())
    {
        Pedido p;
        bool ler = false;
        {
            const juce::ScopedLock l (trinco);
            ler = std::exchange (haPedido, false);
            aFazer = aFazer || ler;
            if (ler)
                p = pedido;
        }
        if (ler)
            leOsPatches (p);
        if (! fazUm())
            wait (-1);
        else
            wait (5);   // um de cada vez, sem encher um núcleo de seguida
    }
}
}
