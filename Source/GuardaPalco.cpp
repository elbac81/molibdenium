#include "GuardaPalco.h"

namespace guarda
{
using Gestor = juce::AudioDeviceManager;

Placa::Placa (Gestor& gestor, int in, int out) : dm (gestor), entradas (in), saidas (out)
{
    midiLigado = [this] (const juce::String& id) { return dm.isMidiInputDeviceEnabled (id); };
    midiLiga = [this] (const juce::String& id, bool sim) { dm.setMidiInputDeviceEnabled (id, sim); };
    dm.addAudioCallback (this);

    // Ao abrir: a placa escolhida da última vez pode não estar ligada, e o JUCE abriu a do PC no lugar dela.
    if (const auto xml = dm.createStateXml())
    {
        Escolha antes;
        antes.tipo = xml->getStringAttribute ("deviceType");
        auto& s = antes.setup;
        s.outputDeviceName = xml->getStringAttribute ("audioOutputDeviceName", xml->getStringAttribute ("audioDeviceName"));
        s.inputDeviceName = xml->getStringAttribute ("audioInputDeviceName", xml->getStringAttribute ("audioDeviceName"));
        s.sampleRate = xml->getDoubleAttribute ("audioDeviceRate", 0.0);
        s.bufferSize = xml->getIntAttribute ("audioDeviceBufferSize", 0);
        s.useDefaultInputChannels = ! xml->hasAttribute ("audioDeviceInChans");
        s.useDefaultOutputChannels = ! xml->hasAttribute ("audioDeviceOutChans");
        s.inputChannels.parseString (xml->getStringAttribute ("audioDeviceInChans", "11"), 2);
        s.outputChannels.parseString (xml->getStringAttribute ("audioDeviceOutChans", "11"), 2);
        antes.valida = s.outputDeviceName.isNotEmpty() || s.inputDeviceName.isNotEmpty();
        const auto agora = dm.getAudioDeviceSetup();
        if (antes.valida && (aberta() == nullptr || agora.outputDeviceName != s.outputDeviceName || agora.inputDeviceName != s.inputDeviceName))
        {
            escolha = antes;
            perde (juce::Time::getMillisecondCounterHiRes());
            return;
        }
    }
    if (aberta() != nullptr)
        adota();
}

Placa::~Placa()
{
    dm.removeAudioCallback (this);
}

void Placa::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* saida, int numSaidas, int n,
                                              const juce::AudioIODeviceCallbackContext&)
{
    // Só conta os blocos: o gestor soma o que aqui sair ao som do programa, por isso sai silêncio.
    for (int c = 0; c < numSaidas; ++c)
        if (saida[c] != nullptr)
            juce::FloatVectorOperations::clear (saida[c], n);
    blocos.fetch_add (1, std::memory_order_relaxed);
}

juce::AudioIODevice* Placa::aberta() const
{
    auto* d = dm.getCurrentAudioDevice();
    return d != nullptr && d->isOpen() ? d : nullptr;
}

juce::AudioIODeviceType* Placa::tipoDe (const juce::String& nome) const
{
    for (auto* t : dm.getAvailableDeviceTypes())
        if (t->getTypeName() == nome)
            return t;
    return nullptr;
}

bool Placa::presente (const Escolha& e) const
{
    auto* t = tipoDe (e.tipo);
    if (t == nullptr)
        return false;
    const auto& s = e.setup;
    return (s.outputDeviceName.isEmpty() || t->getDeviceNames (false).contains (s.outputDeviceName))
        && (s.inputDeviceName.isEmpty() || t->getDeviceNames (true).contains (s.inputDeviceName));
}

std::set<juce::String> Placa::nomesDoSistema (bool procura) const
{
    std::set<juce::String> nomes;
    for (auto* t : dm.getAvailableDeviceTypes())
        if (t->getTypeName() != "ASIO")
        {
            if (procura)
                t->scanForDevices();
            for (const bool entrada : { false, true })
                for (const auto& n : t->getDeviceNames (entrada))
                    nomes.insert (n);
            break;   // chega um tipo: os outros mostram as mesmas placas
        }
    return nomes;
}

juce::String Placa::getNome() const
{
    return escolha.setup.outputDeviceName.isNotEmpty() ? escolha.setup.outputDeviceName : escolha.setup.inputDeviceName;
}

void Placa::muda (Estado e)
{
    estado = e;
    if (onMuda != nullptr)
        onMuda();
}

void Placa::adota()
{
    escolha.tipo = dm.getCurrentAudioDeviceType();
    escolha.setup = dm.getAudioDeviceSetup();
    escolha.valida = true;
    mexeuEm = fechadaEm = -1.0;
}

void Placa::perde (double agora)
{
    nomesVistos = nomesDoSistema (false);
    dm.closeAudioDevice();   // nem a placa do PC fica aberta
    proximaVista = agora;
    ultimaTentativa = -1.0e9;   // tenta-se logo uma vez: pode ter sido só um soluço
    muda (Estado::perdida);
}

bool Placa::tenta (double agora)
{
    ultimaTentativa = agora;
    // Pelo XML, como no arranque: abre só esta placa (sem passar pela de origem) e, se não der, o que fica para
    // guardar ao fechar o programa continua a ser esta escolha. Sem os MIDI: tratam-se à parte.
    juce::XmlElement xml ("DEVICESETUP");
    const auto& s = escolha.setup;
    xml.setAttribute ("deviceType", escolha.tipo);
    xml.setAttribute ("audioOutputDeviceName", s.outputDeviceName);
    xml.setAttribute ("audioInputDeviceName", s.inputDeviceName);
    if (s.sampleRate > 0.0)
        xml.setAttribute ("audioDeviceRate", s.sampleRate);
    if (s.bufferSize > 0)
        xml.setAttribute ("audioDeviceBufferSize", s.bufferSize);
    if (! s.useDefaultInputChannels)
        xml.setAttribute ("audioDeviceInChans", s.inputChannels.toString (2));
    if (! s.useDefaultOutputChannels)
        xml.setAttribute ("audioDeviceOutChans", s.outputChannels.toString (2));
    dm.closeAudioDevice();
    const auto erro = dm.initialise (entradas, saidas, &xml, false);
    return erro.isEmpty() && aberta() != nullptr;
}

void Placa::trataMidi (double agora, bool jaAgora)
{
    if (! jaAgora && agora < proximoMidi)
        return;
    proximoMidi = agora + 2000.0;
    std::set<juce::String> ha;
    for (const auto& d : midiQueHa())
        ha.insert (d.identifier);
    // Os que saíram: fecham-se (senão, ao voltarem, o JUCE julga-os abertos e ficam mudos) e lembra-se se estavam ligados.
    for (auto& [id, m] : midi)
        if (m.presente && ha.count (id) == 0)
        {
            if (! jaAgora)
                m.ligado = midiLigado (id);
            m.presente = false;
            if (midiLigado (id))
                midiLiga (id, false);
        }
    for (const auto& id : ha)
    {
        const auto i = midi.find (id);
        if (i == midi.end())
        {
            // Novo: liga-se uma vez (o JUCE não liga nenhum de origem); quem o desligar nas definições fica com ele desligado.
            midi[id] = {};
            if (! midiLigado (id))
                midiLiga (id, true);
            continue;
        }
        auto& m = i->second;
        if (! m.presente || jaAgora)   // voltou (ou a placa reabriu, e o gestor fechou-os todos)
        {
            m.presente = true;
            if (m.ligado && ! midiLigado (id))
                midiLiga (id, true);
        }
        else
            m.ligado = midiLigado (id);
    }
}

void Placa::tique (double agora)
{
    if (estado == Estado::perdida)
    {
        if (aberta() != nullptr)
        {
            // Escolheu-se outra placa nas definições.
            adota();
            trataMidi (agora, true);
            muda (Estado::boa);
            return;
        }
        if (agora < proximaVista)
            return;
        proximaVista = agora + 1000.0;
        const auto nomes = nomesDoSistema (true);
        bool vale = false;
        if (eAsio())
        {
            for (const auto& n : nomes)
                if (nomesVistos.count (n) == 0)
                    insisteAte = agora + 20000.0;   // apareceu uma placa: o controlador dela pode demorar a abrir
            vale = agora < insisteAte || agora - ultimaTentativa >= entreAsioMs;
        }
        else
        {
            if (auto* t = tipoDe (escolha.tipo))
                t->scanForDevices();
            vale = presente (escolha);
        }
        nomesVistos = nomes;
        if (! vale)
            return;
        if (tenta (agora))
        {
            voltouEm = agora;
            mexeuEm = fechadaEm = -1.0;
            trataMidi (agora, true);
            muda (Estado::voltou);
        }
        else
            proximaVista = agora + 2000.0;   // apareceu mas ainda não abre: o controlador está a arrancar
        return;
    }

    if (auto* d = aberta())
    {
        fechadaEm = -1.0;
        const auto s = dm.getAudioDeviceSetup();
        if (! escolha.valida || dm.getCurrentAudioDeviceType() != escolha.tipo || s != escolha.setup)
        {
            const bool outra = escolha.valida && (dm.getCurrentAudioDeviceType() != escolha.tipo || s.outputDeviceName != escolha.setup.outputDeviceName
                                                  || s.inputDeviceName != escolha.setup.inputDeviceName);
            if (outra && ! presente (escolha))
            {
                perde (agora);   // foi o JUCE que trocou, porque a nossa desapareceu
                return;
            }
            adota();
            if (onMuda != nullptr)
                onMuda();
        }
        const auto n = blocos.load (std::memory_order_relaxed);
        if (n != blocosVistos || mexeuEm < 0.0 || ! d->isPlaying())
        {
            blocosVistos = n;
            mexeuEm = agora;
        }
        else if (agora - mexeuEm > semSomMs)
        {
            perde (agora);
            return;
        }
    }
    else if (escolha.valida)
    {
        const auto s = dm.getAudioDeviceSetup();
        if (dm.getCurrentAudioDevice() == nullptr && s.outputDeviceName.isEmpty() && s.inputDeviceName.isEmpty() && presente (escolha))
            escolha.valida = false;   // escolheu-se «nenhuma» nas definições
        else if (fechadaEm < 0.0)
            fechadaEm = agora;
        else if (agora - fechadaEm > 1000.0)
        {
            perde (agora);
            return;
        }
    }
    trataMidi (agora, false);
    if (estado == Estado::voltou && agora - voltouEm > 4000.0)
        muda (Estado::boa);
}

void Estado::tique (double agora)
{
    if (agora < proxima || assinatura == nullptr || grava == nullptr)
        return;
    proxima = agora + cadaMs;
    juce::MemoryBlock esta;
    assinatura (esta);
    if (temUltima && esta == ultima)
        return;
    if (temUltima)   // a primeira é o que acabou de se abrir: já está no disco
    {
        grava();
        ++gravados;
    }
    ultima.swapWith (esta);
    temUltima = true;
}
}
