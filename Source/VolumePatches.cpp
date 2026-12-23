#include "VolumePatches.h"

#include "PluginProcessor.h"
#include "VolumeNam.h"

namespace volumepatches
{
namespace
{
    constexpr float masterMin = -40.0f, masterMax = 12.0f;   // a gama do parâmetro "master"
    constexpr float folga = 12.0f;                           // mede-se 12 dB abaixo, para a proteção da saída não entrar
    constexpr size_t indiceMaster = 4;                       // em BactoneProcessor::channelKnobIds
    constexpr int amostras = 256;

    juce::XmlElement* paramDoXml (juce::XmlElement& x, const char* id)
    {
        for (auto* f : x.getChildIterator())
            if (f->getStringAttribute ("id") == id)
                return f;
        return nullptr;
    }

    // Os Master do patch: o do canal que toca (o parâmetro) e os guardados dos três canais.
    template <typename F>
    void cadaMaster (juce::XmlElement& x, F&& f)
    {
        auto* p = paramDoXml (x, "master");
        if (p == nullptr)
        {
            p = x.createNewChildElement ("PARAM");
            p->setAttribute ("id", "master");
            p->setAttribute ("value", 0.0);
        }
        p->setAttribute ("value", (double) f ((float) p->getDoubleAttribute ("value")));
        for (int c = 0; c < 3; ++c)
        {
            const auto nome = BactoneProcessor::knobsProperty (c);
            auto v = juce::StringArray::fromTokens (x.getStringAttribute (nome), " ", "");
            if (v.size() != (int) BactoneProcessor::channelKnobIds.size())
                continue;   // (o formato de antes da v0.23 não se mexe; um patch é sempre mais novo)
            v.set ((int) indiceMaster, juce::String (f (v[(int) indiceMaster].getFloatValue()), 3));
            x.setAttribute (nome, v.joinIntoString (" "));
        }
    }
}

juce::File ultimaDi (const juce::File& pasta)
{
    juce::File melhor;
    for (const auto& f : pasta.findChildFiles (juce::File::findFiles, false, "*DI.wav"))   // (o nome começa pela data)
        if (melhor == juce::File() || f.getFileName().compareNatural (melhor.getFileName()) > 0)
            melhor = f;
    return melhor;
}

std::vector<float> leGuitarra (const juce::File& f, double taxa)
{
    juce::AudioFormatManager formatos;
    formatos.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> r (f.existsAsFile() ? formatos.createReaderFor (f) : nullptr);
    if (r == nullptr || r->sampleRate < 8000.0 || taxa <= 0.0)
        return {};
    const int n = (int) juce::jmin (r->lengthInSamples, (juce::int64) (r->sampleRate * 300.0));   // (até 5 minutos)
    if (n < (int) (2.0 * r->sampleRate))
        return {};
    juce::AudioBuffer<float> b (1, n);
    if (! r->read (&b, 0, n, 0, true, false))
        return {};
    std::vector<float> x (b.getReadPointer (0), b.getReadPointer (0) + n);
    const double todo = volumenam::mede (x, r->sampleRate, false);
    if (todo < -70.0)
        return {};
    // De segundo em segundo, o bocado de 6 s que soa mais como a gravação toda (sem apanhar uma pausa nem só a parte mais forte).
    const size_t tamanho = juce::jmin ((size_t) (6.0 * r->sampleRate), x.size()), passo = (size_t) r->sampleRate;
    size_t melhor = 0;
    double menor = 1.0e9;
    for (size_t de = 0; de + tamanho <= x.size(); de += passo)
    {
        const std::vector<float> pedaco (x.begin() + (std::ptrdiff_t) de, x.begin() + (std::ptrdiff_t) (de + tamanho));
        if (const double d = std::abs (volumenam::mede (pedaco, r->sampleRate, false) - todo); d < menor - 0.1)
        {
            menor = d;
            melhor = de;
        }
    }
    std::vector<float> y (x.begin() + (std::ptrdiff_t) melhor, x.begin() + (std::ptrdiff_t) (melhor + tamanho));
    if (std::abs (r->sampleRate - taxa) > 0.5)
    {
        const double razao = r->sampleRate / taxa;
        std::vector<float> outra ((size_t) ((double) y.size() / razao) - 8);
        juce::LagrangeInterpolator().process (razao, y.data(), outra.data(), (int) outra.size());
        y = std::move (outra);
    }
    return y;
}

Medidor::Medidor (BactoneProcessor& dono, const juce::File& di) : p (std::make_unique<BactoneProcessor>())
{
    if (dono.getSampleRate() > 0.0)
        taxa = dono.getSampleRate();
    p->presets.setFolder (dono.presets.getFolder());
    juce::MemoryBlock estado;   // o que não vem no patch (a calibração da entrada, a qualidade...) é o de agora
    dono.getStateInformation (estado);
    p->setStateInformation (estado.getData(), (int) estado.getSize());
    p->setNamNivelTipico (dono.getNamNivelTipico());
    p->setPlayConfigDetails (1, 2, taxa, amostras);
    p->prepareToPlay (taxa, amostras);
    // A guitarra de medida está ao nível do modelo já com o Drive de origem; à entrada do programa são mais 2,4 dB.
    guitarra = leGuitarra (di, taxa);
    if (guitarra.empty())
    {
        guitarra = volumenam::guitarra (taxa);
        const float g = juce::Decibels::decibelsToGain (2.4f);
        for (auto& v : guitarra)
            v *= g;
    }
    aquece = juce::jmin ((int) guitarra.size(), (int) (2.0 * taxa));
    bloco.setSize (2, amostras);
    for (int i = 0; i < num; ++i)
        if (dono.patchFile (i).existsAsFile())
            fila.push_back (i);
    total = fila.size();
}

Medidor::~Medidor() = default;

float Medidor::progresso() const
{
    if (total == 0)
        return 1.0f;
    const float neste = fila.empty() ? 0.0f : (float) juce::jmax (0, feitas) / (float) ((size_t) aquece + guitarra.size());
    return ((float) (total - fila.size()) + neste) / (float) total;
}

void Medidor::comeca()
{
    const int lugar = fila.front();
    auto& m = resultado[(size_t) lugar];
    m = {};
    if (auto x = juce::XmlDocument::parse (p->patchFile (lugar)))
    {
        m.masterMenor = masterMax;
        m.masterMaior = masterMin;
        cadaMaster (*x, [&m] (float v)
        {
            m.masterMenor = juce::jmin (m.masterMenor, v);
            m.masterMaior = juce::jmax (m.masterMaior, v);
            return v;
        });
    }
    p->loadPatch (lugar);
    auto poe = [this] (const char* id, float v)
    {
        if (auto* q = p->params.getParameter (id))
            q->setValueNotifyingHost (q->convertTo0to1 (v));
    };
    poe ("tuner_on", 0.0f);
    poe ("met_on", 0.0f);
    poe ("saida", -folga);
    for (auto& s : saida)
        s.clear();
    feitas = 0;
    chamadoEm = juce::Time::getMillisecondCounter();
}

bool Medidor::passo (double ms)
{
    const double fim = juce::Time::getMillisecondCounterHiRes() + ms;
    juce::MidiBuffer midi;
    const int umaVez = (int) guitarra.size();
    while (! fila.empty() && juce::Time::getMillisecondCounterHiRes() < fim)
    {
        if (feitas < 0)
        {
            comeca();
            continue;
        }
        // Os últimos 2 s da guitarra enchem o delay e o reverb e dão tempo à IR (prepara-se noutra thread); depois mede-se uma volta.
        if (feitas >= aquece && saida[0].empty() && juce::Time::getMillisecondCounter() - chamadoEm < 400)
            return false;
        const bool aMedir = feitas >= aquece;
        for (int i = 0; i < amostras; ++i)
            bloco.setSample (0, i, guitarra[(size_t) ((feitas + i + umaVez - aquece) % umaVez)]);
        bloco.clear (1, 0, amostras);
        p->processBlock (bloco, midi);
        midi.clear();
        if (aMedir)
            for (int c = 0; c < 2; ++c)
                saida[(size_t) c].insert (saida[(size_t) c].end(), bloco.getReadPointer (c), bloco.getReadPointer (c) + amostras);
        feitas += amostras;
        if ((int) saida[0].size() >= umaVez)
        {
            double soma = 0.0;
            for (const auto& s : saida)
                soma += 0.5 * std::pow (10.0, volumenam::mede (s, taxa, false) / 10.0);
            auto& m = resultado[(size_t) fila.front()];
            m.medido = true;
            m.db = soma > 1.0e-19 ? 10.0 * std::log10 (soma) + (double) folga : -200.0;
            fila.erase (fila.begin());
            feitas = -1;
        }
    }
    return fila.empty();
}

double alvo (const Medidas& ms, const Conta& conta)
{
    std::vector<double> v;
    for (int i = 0; i < num; ++i)
        if (conta[(size_t) i] && ms[(size_t) i].soa())
            v.push_back (ms[(size_t) i].db);
    if (v.empty())
        return -200.0;
    std::sort (v.begin(), v.end());
    const size_t n = v.size();
    double a = n % 2 == 1 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
    for (int i = 0; i < num; ++i)   // o mais baixo pode já não ter Master para subir até lá
        if (const auto& m = ms[(size_t) i]; conta[(size_t) i] && m.soa())
            a = juce::jmin (a, m.db + (double) juce::jmax (0.0f, masterMax - m.masterMaior));
    return a;
}

std::array<float, num> acertos (const Medidas& ms, const Conta& conta)
{
    std::array<float, num> r {};
    const double a = alvo (ms, conta);
    for (int i = 0; i < num; ++i)
        if (const auto& m = ms[(size_t) i]; conta[(size_t) i] && m.soa())
            r[(size_t) i] = juce::jlimit (juce::jmin (0.0f, masterMin - m.masterMenor), juce::jmax (0.0f, masterMax - m.masterMaior),
                                          (float) juce::roundToInt ((a - m.db) * 10.0) / 10.0f);
    return r;
}

std::vector<Copia> aplica (BactoneProcessor& p, const std::array<float, num>& db)
{
    std::vector<Copia> copias;
    // O patch que toca, se não se mexeu nele, volta a chamar-se já com o volume novo.
    const int atual = p.isPresetModified() ? -1 : p.getPatchAtual();
    for (int i = 0; i < num; ++i)
    {
        const float d = db[(size_t) i];
        const auto f = p.patchFile (i);
        auto x = d != 0.0f ? juce::XmlDocument::parse (f) : nullptr;
        if (x == nullptr)
            continue;
        Copia c { i, f.loadFileAsString(), {} };
        cadaMaster (*x, [d] (float v) { return juce::jlimit (masterMin, masterMax, v + d); });
        if (! x->writeTo (f))
            continue;
        c.depois = f.loadFileAsString();
        copias.push_back (std::move (c));
        if (i == atual)
            p.loadPatch (i);
    }
    p.patchesMudaram();
    return copias;
}

void repoe (BactoneProcessor& p, const std::vector<Copia>& copias)
{
    const int atual = p.isPresetModified() ? -1 : p.getPatchAtual();
    for (const auto& c : copias)
        if (const auto f = p.patchFile (c.lugar); f.existsAsFile() && f.loadFileAsString() == c.depois && f.replaceWithText (c.antes) && c.lugar == atual)
            p.loadPatch (c.lugar);
    p.patchesMudaram();
}
}
