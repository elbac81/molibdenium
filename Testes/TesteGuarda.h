#pragma once

// O que corre mal em palco (v1.05; Source/GuardaPalco.h): uma placa de som falsa que se desliga e volta, à maneira do
// Windows (WASAPI: sai da lista e o JUCE troca-a pela do PC) e do ASIO (fica na lista, mas deixa de pedir som), os
// controladores MIDI que se soltam, e o estado guardado enquanto se toca. O relógio é o do teste: não se espera por nada.

#include "../Source/GuardaPalco.h"

namespace testeGuarda
{
    struct Sistema   // as placas ligadas ao «PC»
    {
        juce::StringArray entradas { "Microfone do PC", "Entrada USB" }, saidas { "Colunas do PC", "Saida USB" };
        bool asioLigado = true, asioAceita = true;
        int abertasDoPc = 0, tentativasAsio = 0;
    };

    struct Placa : juce::AudioIODevice
    {
        Placa (Sistema& s, const juce::String& tipo, const juce::String& saida, const juce::String& entrada)
            : AudioIODevice (saida.isNotEmpty() ? saida : entrada, tipo), sis (s), doPc (saida.contains ("PC") || entrada.contains ("PC")) {}
        ~Placa() override { close(); }
        juce::StringArray getOutputChannelNames() override { return { "1", "2" }; }
        juce::StringArray getInputChannelNames() override { return { "1", "2" }; }
        juce::Array<double> getAvailableSampleRates() override { return { 44100.0, 48000.0 }; }
        juce::Array<int> getAvailableBufferSizes() override { return { 64, 128, 256 }; }
        int getDefaultBufferSize() override { return 128; }
        juce::String open (const juce::BigInteger& in, const juce::BigInteger& out, double r, int b) override
        {
            if (getTypeName() == "ASIO")
            {
                ++sis.tentativasAsio;
                if (! sis.asioLigado || ! sis.asioAceita)
                    return "o controlador nao abre";
            }
            ins = in; outs = out; rate = r; bloco = b; aberta = true;
            if (doPc) ++sis.abertasDoPc;
            return {};
        }
        void close() override { stop(); aberta = false; }
        bool isOpen() override { return aberta; }
        void start (juce::AudioIODeviceCallback* c) override { if (c != nullptr) c->audioDeviceAboutToStart (this); cb = c; }
        void stop() override { if (auto* c = std::exchange (cb, nullptr)) c->audioDeviceStopped(); }
        bool isPlaying() override { return cb != nullptr; }
        juce::String getLastError() override { return {}; }
        int getCurrentBufferSizeSamples() override { return bloco; }
        double getCurrentSampleRate() override { return rate; }
        int getCurrentBitDepth() override { return 24; }
        juce::BigInteger getActiveOutputChannels() const override { return outs; }
        juce::BigInteger getActiveInputChannels() const override { return ins; }
        int getOutputLatencyInSamples() override { return 0; }
        int getInputLatencyInSamples() override { return 0; }
        // Um bloco de som, como o controlador o pede. Devolve o pico do que saiu.
        float toca()
        {
            if (cb == nullptr || (getTypeName() == "ASIO" && ! sis.asioLigado))
                return 0.0f;
            juce::AudioBuffer<float> in (2, bloco), out (2, bloco);
            for (int c = 0; c < 2; ++c)
                juce::FloatVectorOperations::fill (in.getWritePointer (c), 0.1f, bloco), juce::FloatVectorOperations::fill (out.getWritePointer (c), 9.0f, bloco);
            cb->audioDeviceIOCallbackWithContext (in.getArrayOfReadPointers(), ins.countNumberOfSetBits(), out.getArrayOfWritePointers(),
                                                  outs.countNumberOfSetBits(), bloco, {});
            return out.getMagnitude (0, 0, bloco);
        }
        Sistema& sis;
        const bool doPc;
        juce::AudioIODeviceCallback* cb = nullptr;
        juce::BigInteger ins, outs;
        double rate = 0.0;
        int bloco = 0;
        bool aberta = false;
    };

    struct Tipo : juce::AudioIODeviceType
    {
        Tipo (Sistema& s, const juce::String& nome) : AudioIODeviceType (nome), sis (s) {}
        void scanForDevices() override
        {
            entradas = getTypeName() == "ASIO" ? juce::StringArray ("USB ASIO") : sis.entradas;
            saidas = getTypeName() == "ASIO" ? juce::StringArray ("USB ASIO") : sis.saidas;   // o ASIO lista-a sempre
        }
        juce::StringArray getDeviceNames (bool e) const override { return e ? entradas : saidas; }
        int getDefaultDeviceIndex (bool) const override { return 0; }
        int getIndexOfDevice (juce::AudioIODevice* d, bool e) const override { return getDeviceNames (e).indexOf (d->getName()); }
        bool hasSeparateInputsAndOutputs() const override { return getTypeName() != "ASIO"; }
        juce::AudioIODevice* createDevice (const juce::String& o, const juce::String& i) override { return new Placa (sis, getTypeName(), o, i); }
        void avisa() { scanForDevices(); callDeviceChangeListeners(); }   // como o Windows, quando a lista muda
        Sistema& sis;
        juce::StringArray entradas, saidas;
    };

    struct Gestor : juce::AudioDeviceManager
    {
        explicit Gestor (Sistema& s) : sis (s) {}
        void createAudioDeviceTypes (juce::OwnedArray<juce::AudioIODeviceType>& l) override
        {
            l.add (windows = new Tipo (sis, "Windows Audio"));
            l.add (new Tipo (sis, "ASIO"));
        }
        Placa* placa() { return dynamic_cast<Placa*> (getCurrentAudioDevice()); }
        juce::String abre (const juce::String& tipo, const juce::String& saida, const juce::String& entrada)
        {
            juce::XmlElement x ("DEVICESETUP");
            x.setAttribute ("deviceType", tipo);
            x.setAttribute ("audioOutputDeviceName", saida);
            x.setAttribute ("audioInputDeviceName", entrada);
            x.setAttribute ("audioDeviceRate", 48000.0);
            x.setAttribute ("audioDeviceBufferSize", 64);
            return initialise (2, 2, &x, true);
        }
        Sistema& sis;
        Tipo* windows = nullptr;
    };

    // O «programa»: passa a entrada para a saída.
    struct Programa : juce::AudioIODeviceCallback
    {
        void audioDeviceIOCallbackWithContext (const float* const* in, int nIn, float* const* out, int nOut, int n, const juce::AudioIODeviceCallbackContext&) override
        {
            for (int c = 0; c < nOut; ++c)
                juce::FloatVectorOperations::copy (out[c], in[juce::jmin (c, nIn - 1)], n);
        }
        void audioDeviceAboutToStart (juce::AudioIODevice*) override { ++arranques; }
        void audioDeviceStopped() override {}
        int arranques = 0;
    };

    void testes (const juce::File& pasta)
    {
        using E = guarda::Placa::Estado;
        auto igual = [] (float a, float b) { return std::abs (a - b) < 1.0e-6f; };
        auto guardada = [] (Gestor& g) { const auto x = g.createStateXml(); return x != nullptr ? x->getStringAttribute ("audioOutputDeviceName") : juce::String(); };

        // 1. Como o Windows: a placa sai da lista e o JUCE troca-a pela do PC.
        {
            Sistema s;
            Gestor g (s);
            Programa prog;
            g.addAudioCallback (&prog);
            g.abre ("Windows Audio", "Saida USB", "Entrada USB");
            guarda::Placa guarda (g, 2, 2);
            guarda.midiQueHa = [] { return juce::Array<juce::MidiDeviceInfo>(); };
            std::vector<E> estados;
            guarda.onMuda = [&] { estados.push_back (guarda.getEstado()); };
            double t = 0.0;
            float pico = 0.0f;
            auto passa = [&] (double ms) { for (double fim = t + ms; t < fim; t += 100.0) { pico = g.placa() != nullptr ? g.placa()->toca() : 0.0f; if ((int) (t / 100.0) % 5 == 0) guarda.tique (t); } };
            passa (5000.0);
            const bool antes = guarda.getEstado() == E::boa && estados.empty() && igual (pico, 0.1f) && s.abertasDoPc == 0;
            s.entradas.removeString ("Entrada USB");
            s.saidas.removeString ("Saida USB");
            g.windows->avisa();
            const bool juceTroca = g.placa() != nullptr && g.placa()->doPc;   // é isto que se quer evitar
            passa (600.0);
            const bool calada = guarda.getEstado() == E::perdida && g.placa() == nullptr && guarda.getNome() == "Saida USB";
            const int doPc = s.abertasDoPc;
            passa (30000.0);
            const bool espera = guarda.getEstado() == E::perdida && g.placa() == nullptr && s.abertasDoPc == doPc && guardada (g) == "Saida USB";
            s.entradas.add ("Entrada USB");
            s.saidas.add ("Saida USB");
            passa (1600.0);
            const bool volta = guarda.getEstado() == E::voltou && g.placa() != nullptr && g.placa()->getName() == "Saida USB" && igual (pico, 0.1f)
                               && g.placa()->bloco == 64 && igual ((float) g.placa()->rate, 48000.0f);
            passa (6000.0);
            const bool fim = guarda.getEstado() == E::boa && estados == std::vector<E> { E::perdida, E::voltou, E::boa } && guardada (g) == "Saida USB";
            std::printf ("      Placa (Windows): antes %d, o JUCE trocava %d, calada %d, espera %d, volta %d, fim %d\n", (int) antes, (int) juceTroca,
                         (int) calada, (int) espera, (int) volta, (int) fim);
            verifica (antes && juceTroca && calada && espera && volta && fim,
                      "placa que se desliga: não passa para o microfone e as colunas do PC, e volta sozinha com a mesma configuração");

            // Escolher outra placa enquanto falta: fica essa. E escolhê-la com a outra ligada não é uma avaria.
            s.entradas.removeString ("Entrada USB");
            s.saidas.removeString ("Saida USB");
            g.windows->avisa();
            passa (600.0);
            const bool falta = guarda.getEstado() == E::perdida;
            g.abre ("Windows Audio", "Colunas do PC", "Microfone do PC");
            passa (3000.0);
            const bool outra = guarda.getEstado() == E::boa && g.placa() != nullptr && g.placa()->doPc && guarda.getNome() == "Colunas do PC";
            s.entradas.add ("Entrada USB");
            s.saidas.add ("Saida USB");
            g.windows->avisa();
            passa (3000.0);
            const bool naoRouba = guarda.getEstado() == E::boa && g.placa()->doPc;
            g.abre ("Windows Audio", "Saida USB", "Entrada USB");
            passa (3000.0);
            const bool troca = guarda.getEstado() == E::boa && guarda.getNome() == "Saida USB";
            verifica (falta && outra && naoRouba && troca, "placa que se desliga: a que se escolher no lugar dela fica, e trocar de placa nas definições não é uma avaria");
            g.removeAudioCallback (&prog);
        }

        // 2. Como o ASIO: continua na lista e «aberta», mas deixa de pedir som; e os controladores às vezes não abrem à primeira.
        {
            Sistema s;
            Gestor g (s);
            Programa prog;
            g.addAudioCallback (&prog);
            g.abre ("ASIO", "USB ASIO", "USB ASIO");
            guarda::Placa guarda (g, 2, 2);
            guarda.midiQueHa = [] { return juce::Array<juce::MidiDeviceInfo>(); };
            double t = 0.0;
            float pico = 0.0f;
            auto passa = [&] (double ms) { for (double fim = t + ms; t < fim; t += 100.0) { pico = g.placa() != nullptr ? g.placa()->toca() : 0.0f; if ((int) (t / 100.0) % 5 == 0) guarda.tique (t); } };
            passa (4000.0);
            const bool antes = guarda.getEstado() == E::boa && igual (pico, 0.1f);
            s.asioLigado = false;
            s.entradas.removeString ("Entrada USB");
            s.saidas.removeString ("Saida USB");
            passa (2000.0);
            const bool aindaNao = guarda.getEstado() == E::boa;
            passa (1500.0);
            const bool perdeu = guarda.getEstado() == E::perdida && s.abertasDoPc == 0;
            const int tentativas = s.tentativasAsio;
            passa (60000.0);
            const int porMinuto = s.tentativasAsio - tentativas;
            s.asioLigado = true;       // o cabo volta: o Windows mostra-a logo, o ASIO ainda não abre
            s.asioAceita = false;
            s.entradas.add ("Entrada USB");
            s.saidas.add ("Saida USB");
            passa (1500.0);
            const bool tentou = s.tentativasAsio > tentativas + porMinuto && guarda.getEstado() == E::perdida;
            s.asioAceita = true;
            passa (11000.0);
            const bool volta = guarda.getEstado() == E::boa && g.placa() != nullptr && igual (pico, 0.1f) && s.abertasDoPc == 0 && guardada (g) == "USB ASIO";
            std::printf ("      Placa (ASIO): antes %d, espera um pouco %d, perde %d, %d tentativas por minuto, tenta ao aparecer %d, volta %d\n",
                         (int) antes, (int) aindaNao, (int) perdeu, porMinuto, (int) tentou, (int) volta);
            verifica (antes && aindaNao && perdeu && porMinuto >= 4 && porMinuto <= 8 && tentou && volta,
                      "placa ASIO que deixa de pedir som: conta como desligada, tenta-se quando aparece uma placa nova e de vez em quando, e volta");
            g.removeAudioCallback (&prog);
        }

        // 3. Já não estava ligada ao abrir o programa; e fechar com ela a faltar não a esquece.
        {
            Sistema s;
            s.entradas.removeString ("Entrada USB");
            s.saidas.removeString ("Saida USB");
            Gestor g (s);
            g.abre ("Windows Audio", "Saida USB", "Entrada USB");
            const bool juceTroca = g.placa() != nullptr && g.placa()->doPc;
            guarda::Placa guarda (g, 2, 2);
            guarda.midiQueHa = [] { return juce::Array<juce::MidiDeviceInfo>(); };
            const bool falta = guarda.getEstado() == E::perdida && g.placa() == nullptr;
            const double t = juce::Time::getMillisecondCounterHiRes();
            guarda.tique (t + 10.0);
            const bool guardou = guardada (g) == "Saida USB";
            s.entradas.add ("Entrada USB");
            s.saidas.add ("Saida USB");
            guarda.tique (t + 2000.0);
            verifica (juceTroca && falta && guardou && guarda.getEstado() == E::voltou, "placa que não estava ligada ao abrir: avisa, não abre a do PC, e entra quando se liga");
        }

        // 4. Um controlador MIDI que se solta e volta liga-se outra vez; o que se desligou nas definições fica desligado.
        {
            Sistema s;
            Gestor g (s);
            Programa prog;
            g.addAudioCallback (&prog);
            g.abre ("Windows Audio", "Saida USB", "Entrada USB");
            guarda::Placa guarda (g, 2, 2);
            const juce::Array<juce::MidiDeviceInfo> osDois { juce::MidiDeviceInfo ("Pedaleira", "ped"), juce::MidiDeviceInfo ("Teclado", "tec") };
            auto ha = osDois;
            std::set<juce::String> ligados;
            int ligou = 0;
            guarda.midiQueHa = [&] { return ha; };
            guarda.midiLigado = [&] (const juce::String& id) { return ligados.count (id) > 0; };
            guarda.midiLiga = [&] (const juce::String& id, bool sim) { if (sim) { ligados.insert (id); ++ligou; } else ligados.erase (id); };
            double t = 0.0;
            auto passa = [&] (double ms) { for (double fim = t + ms; t < fim; t += 500.0) { if (g.placa() != nullptr) g.placa()->toca(); guarda.tique (t); } };
            passa (3000.0);
            const bool novos = ligados.size() == 2 && ligou == 2;
            ligados.erase ("tec");
            passa (5000.0);
            const bool fica = ligados == std::set<juce::String> { "ped" };
            ha.clear();
            passa (3000.0);
            const bool fechou = ligados.empty();
            ha = osDois;
            passa (3000.0);
            const bool voltou = ligados == std::set<juce::String> { "ped" } && ligou == 3;
            // Caem os dois ao mesmo tempo (o mesmo hub USB) e voltam.
            ha.clear();
            s.entradas.removeString ("Entrada USB");
            s.saidas.removeString ("Saida USB");
            g.windows->avisa();
            passa (3000.0);
            ligados.clear();   // o gestor fecha-os ao reabrir a placa
            ha = osDois;
            s.entradas.add ("Entrada USB");
            s.saidas.add ("Saida USB");
            passa (8000.0);
            const bool hub = guarda.getEstado() == E::boa && ligados == std::set<juce::String> { "ped" };
            std::printf ("      MIDI: novos %d, desligado fica %d, fecha %d, volta %d, com o hub %d\n", (int) novos, (int) fica, (int) fechou, (int) voltou, (int) hub);
            verifica (novos && fica && fechou && voltou && hub, "controlador MIDI que se solta: volta a funcionar quando se liga outra vez, e o que se desligou nas definições fica desligado");
            g.removeAudioCallback (&prog);
        }

        // 5. O estado guardado a tocar: só quando muda, e um programa novo abre-o igual.
        {
            pasta.deleteRecursively();
            pasta.createDirectory();
            const auto ficheiro = pasta.getChildFile ("Tonedraw.settings");
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, 48000.0, 128);
            p.prepareToPlay (48000.0, 128);
            juce::PropertiesFile::Options op;
            op.millisecondsBeforeSaving = -1;
            juce::PropertiesFile defs (ficheiro, op);
            guarda::Estado guarda;
            guarda.assinatura = [&] (juce::MemoryBlock& m) { p.assinaturaDoEstado (m); };
            guarda.grava = [&] { juce::MemoryBlock m; p.getStateInformation (m); defs.setValue ("filterState", m.toBase64Encoding()); defs.saveIfNeeded(); };
            juce::AudioBuffer<float> buf (2, 128);
            juce::MidiBuffer midi;
            std::mt19937 gerador (3);
            std::normal_distribution<float> ruido (0.0f, 1.0e-3f);
            double t = 0.0;
            auto toca = [&] (double s) { for (double fim = t + s * 1000.0; t < fim; t += 128.0 / 48.0) { for (int i = 0; i < 128; ++i) buf.setSample (0, i, ruido (gerador)); p.processBlock (buf, midi); guarda.tique (t); } };
            toca (12.0);
            const int parado = guarda.getGravados();   // a tocar sem mexer em nada (só o piso de ruído muda)
            liga (p, "gain", 7.5f);
            liga (p, "od_on", 1.0f);
            toca (6.0);
            const int mexido = guarda.getGravados();
            toca (12.0);
            const int depois = guarda.getGravados();
            // «Faltou a luz»: outro programa abre o que ficou no disco.
            juce::PropertiesFile lidas (ficheiro, op);
            juce::MemoryBlock m;
            const bool leu = m.fromBase64Encoding (lidas.getValue ("filterState")) && m.getSize() > 0;
            BactoneProcessor q;
            if (leu)
                q.setStateInformation (m.getData(), (int) m.getSize());
            const bool igualAo = leu && igual (q.params.getRawParameterValue ("gain")->load(), 7.5f) && q.params.getRawParameterValue ("od_on")->load() > 0.5f;
            const auto antes = juce::Time::getMillisecondCounterHiRes();
            juce::MemoryBlock lixo;
            for (int i = 0; i < 20; ++i)
                p.assinaturaDoEstado (lixo);
            const double ms = (juce::Time::getMillisecondCounterHiRes() - antes) / 20.0;
            std::printf ("      Estado guardado: sem mexer %d, depois de mexer %d, a seguir %d; ver se mudou custa %.2f ms de 5 em 5 s\n", parado, mexido, depois, ms);
            verifica (parado == 0 && mexido == 1 && depois == 1 && igualAo, "estado guardado a tocar: só se escreve quando muda, e abre igual depois de o PC ir abaixo");
            pasta.deleteRecursively();
        }

        // 6. O looper: a placa que volta com a mesma taxa não apaga o loop (fica parado); com outra taxa, sim.
        {
            loop::Looper l;
            l.prepare (48000.0, 60.0);
            std::vector<float> b (480, 0.2f);
            auto corre = [&] (int n) { float pico = 0.0f; for (int i = 0; i < n; ++i) { std::fill (b.begin(), b.end(), i >= 0 ? 0.2f : 0.0f); l.process (b.data(), 480, 1.0f); for (float v : b) pico = juce::jmax (pico, std::abs (v)); } return pico; };
            l.press(); corre (100);
            l.press(); corre (20);
            const bool tocava = l.getState() == loop::Looper::State::playing;
            const double dura = l.getLengthSeconds();
            l.prepare (48000.0, 60.0);
            const float parado = corre (5);
            const bool ficou = l.getState() == loop::Looper::State::stopped && std::abs (l.getLengthSeconds() - dura) < 1.0e-6 && parado < 0.21f;
            l.press();
            const float outra = corre (10);
            const bool toca = l.getState() == loop::Looper::State::playing && outra > 0.35f;
            l.prepare (44100.0, 60.0);
            corre (1);
            verifica (tocava && ficou && toca && l.getState() == loop::Looper::State::empty, "looper: o loop não se perde quando a placa volta (fica parado, e o botão toca-o)");
        }

        // 7. O aviso cabe em todos os tamanhos e nas duas línguas.
        {
            juce::StringArray falhasAviso;
            for (const auto l : { lingua::Lingua::pt, lingua::Lingua::en })
                for (const int w : { 660, 780, 1000 })
                    for (const bool voltou : { false, true })
                    {
                        lingua::fixa (l);
                        stage::AvisoPlaca a;
                        a.setBounds (0, 0, w, w < 700 ? 64 : 84);
                        a.set (voltou, "Altifalantes (Focusrite USB Audio)");
                        for (const auto& f : a.cortados())
                            falhasAviso.add (juce::String (w) + " " + lingua::codigo (l) + ": " + f);
                        if (a.getEscolher().isVisible() == voltou || (! voltou && ! a.getLocalBounds().contains (a.getEscolher().getBounds())))
                            falhasAviso.add (juce::String (w) + ": o botão");
                    }
            lingua::fixa (lingua::Lingua::pt);
            for (const auto& f : falhasAviso)
                std::printf ("      Aviso da placa: %s\n", f.toRawUTF8());
            verifica (falhasAviso.isEmpty(), "aviso da placa: o texto e o «Escolher outra» cabem, em português e em inglês");
        }
    }
}
