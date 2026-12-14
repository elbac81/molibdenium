#include "PluginEditor.h"
#include "Registo.h"
#include "Lingua.h"

using lingua::T;
#include <juce_audio_utils/juce_audio_utils.h>   // o que a janela do programa do JUCE precisa (placa de som, leitor)
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

BactoneEditor::BactoneEditor (BactoneProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);
    proc.presets.createFactoryPresetsIfEmpty();

    stageView = std::make_unique<stage::StageView> (proc, [this] (const juce::String& id, juce::Component* c) { showMidiMenu (id, c); });
    stageView->onRecord = [this] { toggleRecording(); };
    // No programa (não no plugin), o botão "Placa de som" abre as definições de áudio do JUCE: as
    // mesmas do "Options" da barra de título, que é pequeno e fica escondido no canto.
    if (juce::JUCEApplicationBase::isStandaloneApp())
    {
        // O registo (Documentos\Tonedraw\registo.txt) e a procura de uma versão nova: só no programa.
        registo::liga();
        registo::escreve ("Arranque: Tonedraw " + stage::versaoDoPrograma() + ", n. " + juce::String (atualizacao::meuNumero())
                          + ", " + juce::SystemStats::getOperatingSystemName());
        stageView->verificaVersao.comeca();
        // A atualização sem sair do programa: o script instala depois de ele fechar (Atualizar.h).
        stageView->instalaAtualizacao = [] (const atualizacao::Publicada& pub, const juce::File& pastaNova)
        {
            const auto i = atualizacao::instalacaoDeste (pub.versao, pastaNova, pastaNova.getParentDirectory().getParentDirectory());
            const auto r = atualizacao::preparaELanca (i);
            if (r.wasOk())
                // Fecha como ao sair (o JUCE guarda o estado); o script espera por isso.
                juce::MessageManager::callAsync ([] { if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
            return r;
        };
        // O que a última atualização deixou escrito (depois de a janela aparecer).
        juce::Component::SafePointer<stage::StageView> palco (stageView.get());
        juce::MessageManager::callAsync ([palco] { if (palco != nullptr) palco->mostraResultadoDaAtualizacao (atualizacao::ficheiroDoResultado()); });
    }
    if (juce::JUCEApplicationBase::isStandaloneApp())
        stageView->deviceLatency = []
        {
            // A latência que a placa diz ter, à entrada e à saída (inclui os buffers).
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                if (auto* placa = holder->deviceManager.getCurrentAudioDevice())
                    return placa->getInputLatencyInSamples() + placa->getOutputLatencyInSamples();
            return 0;
        };
    if (juce::JUCEApplicationBase::isStandaloneApp())
        stageView->estadoDaPlaca = []
        {
            // Para a lista "Ligar a guitarra": a placa aberta, o tipo, os canais e a latência.
            stage::PrimeiraVez::Placa placa;
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
            {
                auto& dm = holder->deviceManager;
                for (auto* tipo : dm.getAvailableDeviceTypes())
                    if (tipo->getTypeName() == "ASIO")
                        placa.haAsio = ! tipo->getDeviceNames (true).isEmpty();
                if (auto* d = dm.getCurrentAudioDevice(); d != nullptr && d->isOpen())
                {
                    placa.escolhida = true;
                    placa.nome = d->getName();
                    placa.tipo = d->getTypeName();
                    placa.entradas = d->getActiveInputChannels().countNumberOfSetBits();
                    placa.saidas = d->getActiveOutputChannels().countNumberOfSetBits();
                    placa.bloco = d->getCurrentBufferSizeSamples();
                    const double taxa = d->getCurrentSampleRate();
                    if (taxa > 0.0)
                        placa.latenciaMs = 1000.0 * (d->getInputLatencyInSamples() + d->getOutputLatencyInSamples()) / taxa;
                }
            }
            return placa;
        };
    if (juce::JUCEApplicationBase::isStandaloneApp())
        stageView->entradasMidi = []
        {
            int n = 0;
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                for (const auto& d : juce::MidiInput::getAvailableDevices())
                    n += holder->deviceManager.isMidiInputDeviceEnabled (d.identifier) ? 1 : 0;
            return n;
        };
    if (juce::JUCEApplicationBase::isStandaloneApp())
        stageView->setAudioSettingsAction ([]
        {
            if (auto* holder = juce::StandalonePluginHolder::getInstance())
                holder->showAudioSettingsDialog();
        });
    // v0.80: o que estava no «Options» da barra do título (guardar, carregar, voltar ao de origem)
    // passa para o botão Opções da barra de baixo; o da barra do título esconde-se (timerCallback).
    if (juce::JUCEApplicationBase::isStandaloneApp())
    {
        stageView->guardaEstado = [] { if (auto* h = juce::StandalonePluginHolder::getInstance()) h->askUserToSaveState(); };
        stageView->carregaEstado = [] { if (auto* h = juce::StandalonePluginHolder::getInstance()) h->askUserToLoadState(); };
        stageView->repoeEstado = [this]
        {
            // (apaga este editor: fora do menu, depois de ele fechar)
            juce::Component::SafePointer<juce::Component> janela (getTopLevelComponent());
            juce::MessageManager::callAsync ([janela]
            {
                if (auto* w = dynamic_cast<juce::StandaloneFilterWindow*> (janela.getComponent()))
                    w->resetToDefaultState();
            });
        };
    }
    addAndMakeVisible (*stageView);

    // O ecrã novo foi desenhado a 1600 x 940; cabe no ecrã (os portáteis têm pouca altura) e a
    // janela pode ser redimensionada (até 1100 x 700 continua fácil de usar).
    int width = 1600, height = 940;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        width = juce::jlimit (1100, 1600, display->userArea.getWidth() - 40);
        height = juce::jlimit (700, 940, display->userArea.getHeight() - 70);
    }
    setResizable (true, true);
    setResizeLimits (1000, 660, 2400, 1400);
    setSize (width, height);

    timerCallback();
    startTimerHz (20);
}

BactoneEditor::~BactoneEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BactoneEditor::resized()
{
    stageView->setBounds (getLocalBounds());
}

void BactoneEditor::showMidiMenu (const juce::String& paramId, juce::Component* target)
{
    auto* param = proc.params.getParameter (paramId);
    if (param == nullptr)
        return;

    const bool learningThis = proc.getMidiLearnTarget() == paramId;
    const auto midi = proc.describeMidiFor (paramId);
    juce::PopupMenu menu;
    // O nome na língua de agora (o do anfitrião fica na língua com que o programa abriu).
    auto nome = BactoneProcessor::parameterName (paramId);
    if (nome.isEmpty())
        nome = param->getName (40);
    menu.addSectionHeader (nome + (midi.isEmpty() ? juce::String() : "  (" + midi.joinIntoString (", ") + ")"));
    if (learningThis)
        menu.addItem (2, T ("Cancelar o MIDI learn"));
    else
        menu.addItem (1, param->isDiscrete() ? T ("MIDI learn: carrega num botão ou pad do controlador")
                                             : T ("MIDI learn: roda um botão ou mexe num fader do controlador"));
    if (! midi.isEmpty())
        menu.addItem (3, T ("Esquecer o MIDI deste controlo"));
    if (proc.hasLearnedMidi())
        menu.addItem (4, T ("Esquecer todo o MIDI aprendido"));

    menu.setLookAndFeel (&stageView->getMenuLook());   // com as cores do tema do Palco
    juce::Component::SafePointer<BactoneEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                        [safe, paramId] (int result)
                        {
                            if (safe == nullptr)
                                return;
                            auto& p = safe->proc;
                            switch (result)
                            {
                                case 1: p.startMidiLearn (paramId); break;
                                case 2: p.cancelMidiLearn(); break;
                                case 3: p.forgetMidiFor (paramId); break;
                                case 4: p.forgetAllMidi(); break;
                                default: break;
                            }
                            safe->timerCallback();
                        });
}

void BactoneEditor::timerCallback()
{
    // (v0.59) No programa, o JUCE não liga nenhuma entrada MIDI de origem: o MIDI learn e os
    // controladores não recebiam nada. Liga cada controlador que aparece (uma vez: se alguém o
    // desligar nas definições de áudio, fica desligado). De 2 em 2 s.
    if (juce::JUCEApplicationBase::isStandaloneApp() && juce::Time::getMillisecondCounter() >= proximaVistaMidi)
    {
        proximaVistaMidi = juce::Time::getMillisecondCounter() + 2000;
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            for (const auto& d : juce::MidiInput::getAvailableDevices())
                if (! midiVistos.contains (d.identifier))
                {
                    midiVistos.add (d.identifier);
                    if (! holder->deviceManager.isMidiInputDeviceEnabled (d.identifier))
                        holder->deviceManager.setMidiInputDeviceEnabled (d.identifier, true);
                }
    }
    // v0.80: o botão «Options» da barra do título do programa sai (está nas Opções do Palco).
    if (! opcoesDoTituloEscondidas && juce::JUCEApplicationBase::isStandaloneApp())
        if (auto* janela = dynamic_cast<juce::StandaloneFilterWindow*> (getTopLevelComponent()))
            for (auto* c : janela->getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "Options")
                {
                    b->setVisible (false);
                    opcoesDoTituloEscondidas = true;
                }
    // A poupança de CPU: o Palco atualiza-se a metade do ritmo (o CPU da interface também conta
    // num portátil). O afinador e os medidores ficam a 10 por segundo.
    if (const int r = proc.getPoupanca() ? 10 : 20; r != ritmo)
    {
        ritmo = r;
        startTimerHz (ritmo);
    }

    // Os parâmetros com MIDI aprendido levam um ponto azul no Palco.
    juce::StringArray learned;
    if (proc.hasLearnedMidi())
        for (auto* param : proc.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (param))
                if (! proc.describeMidiFor (withId->paramID).isEmpty())
                    learned.add (withId->paramID);

    // O afinador lê sempre a nota (pedido do utilizador, v0.30); ligá-lo só silencia a saída.
    const auto reading = proc.readTuner();

    juce::String recordText;
    if (proc.recorder.isRecording())
    {
        const int s = (int) proc.recorder.getSeconds();
        recordText << T ("A GRAVAR DI") << " " << s / 60 << ":" << juce::String (s % 60).paddedLeft ('0', 2);
    }
    else if (lastRecording.isNotEmpty())
        recordText << T ("GRAVADO:") << " " << lastRecording.upToFirstOccurrenceOf (" (", false, false);
    stageView->refresh (reading, proc.getMidiLearnTarget(), learned, recordText);
    checkHeldKeys();   // também aqui: uma tecla largada com a janela sem foco não fica presa

    // Desfazer: cada gesto (do clique ao largar o rato) é uma transação.
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        proc.undoManager.beginNewTransaction();
}

void BactoneEditor::toggleRecording()
{
    if (proc.recorder.isRecording())
    {
        proc.recorder.stop();
        const auto sep = juce::File::getSeparatorString();   // "\" no Windows, "/" no Mac
        lastRecording = proc.recorder.getLastDiFile().getFileName() + " (" + T ("Documentos") + sep + "Tonedraw" + sep + "Gravacoes)";
        return;
    }
    juce::String error;
    if (! proc.startRecording (error))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                T ("Não deu para gravar"), error, "OK", this);
}

bool BactoneEditor::keyStateChanged (bool)
{
    checkHeldKeys();
    return false;
}

void BactoneEditor::checkHeldKeys()
{
    stageView->checkHeldKeys ([] (int code)
    {
        // A tecla da fila de cima ou a do teclado numérico.
        return juce::KeyPress::isKeyCurrentlyDown (code) || juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::numberPad0 + (code - '0'));
    });
}

bool BactoneEditor::keyPressed (const juce::KeyPress& key)
{
    if (stageView->handleKey (key))
        return true;   // atalhos do Palco
    const bool ctrl = key.getModifiers().isCommandDown();
    // Ctrl+S: gravar o patch (a caixa com o nome sugerido). Só chega aqui com o foco na janela: no
    // plugin, o anfitrião fica com o seu Ctrl+S quando a janela do Tonedraw não tem o foco.
    if (ctrl && (key.getKeyCode() == 'S' || key.getKeyCode() == 's') && ! key.getModifiers().isShiftDown())
    {
        stageView->abreGravar();
        return true;
    }
    if (ctrl && key.getKeyCode() == 'Z' && ! key.getModifiers().isShiftDown())
    {
        proc.undoManager.undo();
        return true;
    }
    if (ctrl && (key.getKeyCode() == 'Y' || (key.getKeyCode() == 'Z' && key.getModifiers().isShiftDown())))
    {
        proc.undoManager.redo();
        return true;
    }
    return false;
}
