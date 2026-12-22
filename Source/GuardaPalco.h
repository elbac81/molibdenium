#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <functional>
#include <map>
#include <set>

// O que corre mal em palco (v1.05), só no programa: a placa de som que desaparece, o controlador MIDI que se
// solta e o PC que vai abaixo. A janela (PluginEditor) cria-os e dá-lhes o relógio; aqui não há interface.
namespace guarda
{
    // A placa de som e os controladores MIDI.
    //
    // Quando a placa desaparece, o JUCE abre sozinho a placa do PC (num portátil, o microfone para as colunas: apita)
    // e nunca mais volta à outra. Aqui fecha-se tudo, avisa-se, e volta-se a abrir a mesma placa, com a mesma
    // configuração, assim que ela aparecer. Também conta como perdida a placa que está aberta mas deixou de pedir som
    // (é o que se vê num ASIO sem o cabo, ou depois de o PC adormecer).
    class Placa : private juce::AudioIODeviceCallback
    {
    public:
        enum class Estado { boa, perdida, voltou };

        // entradas e saidas: as que o programa pede (como no arranque).
        Placa (juce::AudioDeviceManager&, int entradas, int saidas);
        ~Placa() override;

        // Na thread das mensagens, umas duas vezes por segundo. 'agora' em ms (o Time::getMillisecondCounterHiRes).
        void tique (double agora);

        Estado getEstado() const { return estado; }
        juce::String getNome() const;              // a placa que se quer («Scarlett 2i2»)
        std::function<void()> onMuda;              // mudou o estado, ou escolheu-se outra placa

        // Os controladores MIDI do sistema (trocam-se nos testes).
        std::function<juce::Array<juce::MidiDeviceInfo>()> midiQueHa = [] { return juce::MidiInput::getAvailableDevices(); };
        std::function<bool (const juce::String&)> midiLigado;
        std::function<void (const juce::String&, bool)> midiLiga;

        static constexpr double semSomMs = 2500.0;     // aberta e sem pedir som há mais do que isto: perdida
        static constexpr double entreAsioMs = 10000.0;  // um ASIO não diz se está ligado: tenta-se de vez em quando

    private:
        struct Escolha
        {
            juce::String tipo;
            juce::AudioDeviceManager::AudioDeviceSetup setup;
            bool valida = false;
        };
        juce::AudioIODevice* aberta() const;
        juce::AudioIODeviceType* tipoDe (const juce::String&) const;
        bool presente (const Escolha&) const;
        bool eAsio() const { return escolha.tipo == "ASIO"; }
        std::set<juce::String> nomesDoSistema (bool procura) const;   // para saber que apareceu uma placa nova
        void adota();
        void perde (double agora);
        bool tenta (double agora);
        void muda (Estado);
        void trataMidi (double agora, bool jaAgora);

        void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* saida, int numSaidas, int n,
                                               const juce::AudioIODeviceCallbackContext&) override;
        void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
        void audioDeviceStopped() override {}

        juce::AudioDeviceManager& dm;
        const int entradas, saidas;
        Escolha escolha;
        Estado estado = Estado::boa;
        std::atomic<juce::uint32> blocos { 0 };
        juce::uint32 blocosVistos = 0;
        double mexeuEm = -1.0, fechadaEm = -1.0, voltouEm = 0.0, proximaVista = 0.0, ultimaTentativa = -1.0e9, insisteAte = -1.0e9, proximoMidi = 0.0;
        std::set<juce::String> nomesVistos;
        struct Midi { bool ligado = true, presente = true; };
        std::map<juce::String, Midi> midi;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Placa)
    };

    // Guarda o estado enquanto se toca: de 5 em 5 s, se alguma coisa mudou. (o JUCE só o guarda ao fechar)
    class Estado
    {
    public:
        // assinatura: o estado sem o que muda sozinho (o piso de ruído); grava: escreve-o no disco.
        std::function<void (juce::MemoryBlock&)> assinatura;
        std::function<void()> grava;
        void tique (double agora);
        int getGravados() const { return gravados; }
        static constexpr double cadaMs = 5000.0;

    private:
        juce::MemoryBlock ultima;
        bool temUltima = false;
        double proxima = 0.0;
        int gravados = 0;
    };
}
