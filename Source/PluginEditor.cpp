#include "PluginEditor.h"

namespace
{
    using namespace look::colours;

    // As mesmas cores do painel de palco do Rabea: CLEAN azul, CRUNCH laranja, LEAD vermelho.
    const juce::Colour ampColours[] = { juce::Colour (0xff3d8bfd), brasa, juce::Colour (0xffe03a3a) };

    constexpr int headerHeight = 64;
    constexpr int rowTitleHeight = 22;
    constexpr int margin = 10;
    constexpr int compactRowHeight = 50;
    constexpr int rowGap = 6;
}

BactoneEditor::BactoneEditor (BactoneProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lookAndFeel);

    // Cabeçalho: presets
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this]
    {
        const auto name = presetBox.getText();
        if (presetBox.getSelectedId() > 0 && name != proc.presets.getCurrent())
            proc.presets.load (name);
    };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (deleteButton);
    for (auto* b : { &abButton, &undoButton, &redoButton })
        addAndMakeVisible (*b);
    abButton.setTooltip (juce::String::fromUTF8 ("Compara dois sons: guarda o atual e muda para o outro. Na primeira vez, o B começa igual ao A."));
    undoButton.setTooltip ("Desfaz a última mexida (Ctrl+Z)");
    redoButton.setTooltip ("Refaz (Ctrl+Y)");
    abButton.onClick = [this] { proc.switchAB(); abButton.setButtonText (proc.getABSlot() == 0 ? "Som A" : "Som B"); };
    undoButton.onClick = [this] { proc.undoManager.undo(); };
    redoButton.onClick = [this] { proc.undoManager.redo(); };
    setWantsKeyboardFocus (true);
    saveButton.onClick = [this] { savePresetDialog(); };
    deleteButton.onClick = [this]
    {
        const auto name = presetBox.getText();
        if (presetBox.getSelectedId() > 0 && proc.presets.remove (name))
            refreshPresetList();
    };

    proc.presets.createFactoryPresetsIfEmpty();
    refreshPresetList();

    // Cabine, modelo NAM e arpejador
    loadIrButton.onClick = [this] { chooseImpulseResponse(); };
    clearIrButton.onClick = [this] { proc.clearImpulseResponse(); };
    loadNamButton.onClick = [this] { chooseNamModel(); };
    clearNamButton.onClick = [this] { proc.clearNamModel (currentAmp()); };
    tapButton.onClick = [this] { proc.tapTempo(); };
    tapButton.setTooltip (juce::String::fromUTF8 ("Bate a tempo duas ou mais vezes: o arpejo segue esse andamento e basta tocar o acorde uma vez."));
    for (auto* l : { &irLabel, &namLabel, &arpLabel })
        l->setJustificationType (juce::Justification::centredLeft);

    exprSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    exprSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    exprSlider.setTextValueSuffix (" %");
    exprAttachment = std::make_unique<SliderAttachment> (proc.params, "expr", exprSlider);

    addRow ("PEDAIS", { { "gate_on", "Gate" }, { "gate_thresh", "Limiar" },
                        { "comp_on", "Comp." }, { "comp_sustain", "Sustain" }, { "comp_level", "Nível" },
                        { "oct_on", "Octaver" }, { "oct_mode", nullptr }, { "oct_level", "Oitava" }, { "oct_dry", "Direto" },
                        { "fuzz_on", "Fuzz" }, { "fuzz_drive", "Drive" }, { "fuzz_tone", "Tom" }, { "fuzz_level", "Nível" },
                        { "boost_on", "Boost" }, { "boost_level", "Nível" } });

    addRow ("AMP", { { "amp", nullptr }, { "per_channel", "Por canal" }, { "bright", "Bright" }, { "input", "Entrada" }, { "gain", "Gain" },
                     { "bass", "Graves" }, { "mid", "Médios" }, { "treble", "Agudos" }, { "presence", "Presença" },
                     { "depth", "Profund." }, { "master", "Master" } });

    addRow ("SINTETIZADOR E EQ GRÁFICO", { { "synth_on", "Sint." }, { "synth_wave", nullptr }, { "synth_pos", nullptr },
                              { "synth_mix", "Mistura" }, { "synth_filter", "Filtro" }, { "synth_reso", "Ressonância" },
                              { "synth_env", "Envelope" }, { "synth_attack", "Ataque" },
                              { "geq_on", "EQ" }, { "geq_80", "80" }, { "geq_240", "240" }, { "geq_750", "750" },
                              { "geq_2200", "2,2k" }, { "geq_6600", "6,6k" } });

    addRow ("MODELO NAM DO CANAL E CABINE", {}, true);
    addCustomControls ({ &loadNamButton, &namLabel, &clearNamButton }, &namLabel);
    addParamControls ({ { "cab", "Cabine" }, { "cab_type", nullptr } });
    addCustomControls ({ &loadIrButton, &irLabel, &clearIrButton }, &irLabel);

    addRow ("AFINADOR E PEDAL DE EXPRESSÃO (CC 11)", { { "tuner_on", "Afinador" }, { "tuner_tuning", nullptr },
                                                      { "tuner_ref", nullptr } }, true);
    addCustomControls ({ &tunerDisplay }, &tunerDisplay);
    addParamControls ({ { "expr_mode", nullptr }, { "expr_invert", "Inverter" } });
    addCustomControls ({ &exprSlider });

    addRow ("ARPEJADOR", { { "arp_on", "Arpejador" }, { "arp_pattern", nullptr }, { "arp_division", nullptr }, { "arp_attacks", nullptr }, { "arp_wave", nullptr },
                           { "arp_sync", "Tempo da DAW" } }, true);
    addCustomControls ({ &tapButton, &arpLabel }, &arpLabel);

    loopButton.onClick = [this] { proc.looper.press(); };
    loopStopButton.onClick = [this] { proc.looper.stop(); };
    loopClearButton.onClick = [this] { proc.looper.clear(); };
    loopUndoButton.onClick = [this] { proc.looper.undo(); };
    recordButton.onClick = [this] { toggleRecording(); };
    loopLabel.setJustificationType (juce::Justification::centredLeft);
    addRow ("LOOPER, METRÓNOMO E GRAVAÇÃO", { { "met_on", "Metrónomo" } }, true);
    addCustomControls ({ &loopButton, &loopStopButton, &loopClearButton, &loopUndoButton });
    addParamControls ({ { "loop_half", "Meia veloc." } });
    addCustomControls ({ &loopLabel, &recordButton }, &loopLabel);

    addRow ("EFEITOS", { { "chorus_on", "Chorus" }, { "chorus_rate", "Veloc." }, { "chorus_depth", "Profund." },
                         { "chorus_mix", "Mistura" },
                         { "delay_on", "Delay" }, { "delay_mode", nullptr }, { "delay_sync", nullptr }, { "delay_time", "Tempo" }, { "delay_fb", "Repet." },
                         { "delay_mix", "Mistura" }, { "reverb_on", "Reverb" }, { "reverb_type", nullptr }, { "reverb_size", "Tamanho" },
                         { "reverb_mix", "Mistura" }, { "arp_level", "Arpejo" }, { "loop_level", "Loop" },
                         { "met_level", "Metrón." }, { "met_bpm", "BPM" } });

    // Larguras nas filas compactas (o resto usa a largura do tipo de controlo).
    for (auto& row : rows)
        for (auto& c : row.controls)
        {
            const auto id = c->paramId;
            const int w = id == "tuner_on" ? 110 : id == "tuner_tuning" ? 140 : id == "tuner_ref" ? 112
                        : id == "expr_mode" ? 112 : id == "expr_invert" ? 104
                        : id == "met_on" ? 124 : id == "loop_half" ? 124 : id == "arp_attacks" ? 112
                        : id == "cab" ? 104 : id == "cab_type" ? 130 : 0;
            if (w > 0)
                c->comp->getProperties().set ("largura", w);
        }
    exprSlider.getProperties().set ("largura", 150);
    loopClearButton.getProperties().set ("largura", 110);
    loopUndoButton.getProperties().set ("largura", 140);

    // Cabe no ecrã (os portáteis têm pouca altura); a janela pode ser redimensionada.
    int height = 960;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        height = juce::jlimit (720, 960, display->userArea.getHeight() - 70);
    // O Palco é o único ecrã (desde a v0.18). A janela antiga de controlos já não se abre;
    // só a usam as capturas dos testes (--controlos).
    stageView = std::make_unique<stage::StageView> (proc, [this] (const juce::String& id, juce::Component* c) { showMidiMenu (id, c); });
    stageView->onRecord = [this] { toggleRecording(); };
    stageView->onSaveAs = [this] { savePresetDialog(); };
    addChildComponent (*stageView);
    stageButton.setTooltip (juce::String::fromUTF8 ("Volta ao ecrã de palco"));
    stageButton.onClick = [this] { setStageMode (true); };
    addAndMakeVisible (stageButton);

    setResizable (true, true);
    setResizeLimits (960, 720, 1800, 1300);
    setSize (1140, height);
    setStageMode (true);

    timerCallback();
    startTimerHz (20);
}

void BactoneEditor::setStageMode (bool palco)
{
    stageMode = palco;
    for (auto* child : getChildren())
        if (child != stageView.get() && child != &tooltipWindow)
            child->setVisible (! palco);
    stageView->setVisible (palco);
    if (palco)
        stageView->toFront (false);
    proc.params.state.setProperty ("vistaPalco", palco, nullptr);
    repaint();
}

BactoneEditor::~BactoneEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BactoneEditor::addRow (const char* title, std::initializer_list<std::pair<const char*, const char*>> items, bool compact)
{
    Row row;
    row.title = juce::String::fromUTF8 (title);
    row.compact = compact;
    rows.push_back (std::move (row));
    addParamControls (items);
}

void BactoneEditor::addParamControls (std::initializer_list<std::pair<const char*, const char*>> items)
{
    auto& row = rows.back();
    for (const auto& [id, labelText] : items)
    {
        auto c = std::make_unique<Control>();
        auto* param = proc.params.getParameter (id);
        jassert (param != nullptr);

        c->paramId = id;
        const juce::String paramId (id);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            auto box = std::make_unique<Learnable<juce::ComboBox>>();
            box->addItemList (choice->choices, 1);
            box->onRightClick = [this, paramId, b = box.get()] { showMidiMenu (paramId, b); };
            c->comboAttachment = std::make_unique<ComboBoxAttachment> (proc.params, id, *box);
            c->owned = std::move (box);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            auto button = std::make_unique<Learnable<juce::ToggleButton>> (labelText != nullptr ? juce::String::fromUTF8 (labelText)
                                                                                                 : param->getName (30));
            button->setColour (juce::ToggleButton::tickColourId, verde);
            button->onRightClick = [this, paramId, b = button.get()] { showMidiMenu (paramId, b); };
            c->buttonAttachment = std::make_unique<ButtonAttachment> (proc.params, id, *button);
            c->owned = std::move (button);
        }
        else
        {
            auto slider = std::make_unique<Learnable<juce::Slider>> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            slider->onRightClick = [this, paramId, s = slider.get()] { showMidiMenu (paramId, s); };
            slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
            slider->setColour (juce::Slider::rotarySliderFillColourId, brasa);
            slider->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

            c->label = std::make_unique<juce::Label> (juce::String(), juce::String::fromUTF8 (labelText));
            c->label->setJustificationType (juce::Justification::centred);
            c->label->setFont (juce::FontOptions (13.0f, juce::Font::bold));
            addAndMakeVisible (*c->label);

            c->sliderAttachment = std::make_unique<SliderAttachment> (proc.params, id, *slider);
            c->owned = std::move (slider);
        }

        c->comp = c->owned.get();
        addAndMakeVisible (*c->comp);
        row.controls.push_back (std::move (c));
    }
}

void BactoneEditor::addCustomControls (std::initializer_list<juce::Component*> components, juce::Component* fill)
{
    for (auto* c : components)
    {
        auto control = std::make_unique<Control>();
        control->comp = c;
        control->fill = c == fill;
        addAndMakeVisible (*c);
        rows.back().controls.push_back (std::move (control));
    }
}

int BactoneEditor::currentAmp() const
{
    return juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
}

void BactoneEditor::colourAmpKnobs (juce::Colour colour)
{
    for (auto& row : rows)
        if (row.title == "AMP")
            for (auto& c : row.controls)
                if (auto* s = dynamic_cast<juce::Slider*> (c->comp))
                    s->setColour (juce::Slider::rotarySliderFillColourId, colour);
}

void BactoneEditor::showMidiMenu (const juce::String& paramId, juce::Component* target)
{
    auto* param = proc.params.getParameter (paramId);
    if (param == nullptr)
        return;

    const bool learningThis = proc.getMidiLearnTarget() == paramId;
    const auto midi = proc.describeMidiFor (paramId);
    juce::PopupMenu menu;
    menu.addSectionHeader (param->getName (40) + (midi.isEmpty() ? juce::String() : "  (" + midi.joinIntoString (", ") + ")"));
    if (learningThis)
        menu.addItem (2, "Cancelar o MIDI learn");
    else
        menu.addItem (1, juce::String::fromUTF8 (param->isDiscrete()
                                                     ? "MIDI learn: carrega num botão ou pad do controlador"
                                                     : "MIDI learn: roda um botão ou mexe num fader do controlador"));
    if (! midi.isEmpty())
        menu.addItem (3, "Esquecer o MIDI deste controlo");
    if (proc.hasLearnedMidi())
        menu.addItem (4, "Esquecer todo o MIDI aprendido");

    if (stageView != nullptr)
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

void BactoneEditor::paintOverChildren (juce::Graphics& g)
{
    if (stageMode)
        return;
    // Marca nos controlos com MIDI aprendido; o que está à espera do MIDI learn pisca.
    const bool blink = (juce::Time::getMillisecondCounter() / 300) % 2 == 0;
    for (const auto& row : rows)
        for (const auto& c : row.controls)
        {
            if (c->paramId.isEmpty())
                continue;
            auto bounds = c->comp->getBounds();
            if (c->label != nullptr)
                bounds = bounds.getUnion (c->label->getBounds());

            if (c->paramId == shownLearn)
            {
                g.setColour (ambar.withAlpha (blink ? 0.95f : 0.4f));
                g.drawRoundedRectangle (bounds.toFloat().expanded (2.0f), 6.0f, 2.0f);
                g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
                g.drawText (juce::String::fromUTF8 ("MIDI LEARN: MEXE NO CONTROLADOR  (CLIQUE DIREITO PARA CANCELAR)"),
                            row.area.getX() + 12, row.area.getY() + 3, row.area.getWidth() - 24, rowTitleHeight - 4,
                            juce::Justification::centredRight);
            }
            else if (learnedIds.contains (c->paramId))
            {
                g.setColour (juce::Colour (0xff3d8bfd));
                g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (bounds.getTopRight().toFloat().translated (-5.0f, 5.0f)));
            }
        }
}

void BactoneEditor::timerCallback()
{
    // O canal e a IR podem mudar por MIDI ou por um preset: atualiza o que se vê.
    if (const int amp = currentAmp(); amp != shownAmp)
    {
        shownAmp = amp;
        colourAmpKnobs (ampColours[amp]);
        repaint();
    }

    const auto ir = proc.getImpulseResponseName();
    if (ir != shownIr)
    {
        shownIr = ir;
        irLabel.setText (ir.isEmpty() ? juce::String ("Sem IR: simulada") : "IR: " + ir,
                         juce::dontSendNotification);
        clearIrButton.setEnabled (ir.isNotEmpty());
    }

    const int ampNow = currentAmp();
    auto nam = proc.getNamModelName (ampNow);
    const auto ampName = BactoneProcessor::ampNames[ampNow];
    juce::String namText;
    if (nam.isEmpty())
        namText = ampName + juce::String::fromUTF8 (": amp interno");
    else
    {
        namText = ampName + ": " + nam;
        if (const double rate = proc.getNamResampleRate (ampNow); rate > 0.0)
            namText += juce::String::fromUTF8 ("  (o modelo corre a ")
                       + juce::String (rate / 1000.0, std::fmod (rate, 1000.0) == 0.0 ? 0 : 1).replace (".", ",")
                       + " kHz, reamostrado)";
    }
    if (namText != shownNam)
    {
        shownNam = namText;
        namLabel.setText (namText, juce::dontSendNotification);
        clearNamButton.setEnabled (nam.isNotEmpty());
    }

    if (const auto arpText = arpStatusText(); arpText != shownArp)
    {
        shownArp = arpText;
        arpLabel.setText (arpText, juce::dontSendNotification);
    }

    if (const auto loopText = loopStatusText(); loopText != shownLoop)
    {
        shownLoop = loopText;
        loopLabel.setText (loopText, juce::dontSendNotification);
    }

    // MIDI learn: o controlo à espera pisca; os que têm MIDI aprendido levam uma marca.
    {
        const auto learning = proc.getMidiLearnTarget();
        juce::StringArray ids;
        juce::String summary;
        for (auto& row : rows)
            for (auto& c : row.controls)
                if (c->paramId.isNotEmpty())
                    if (const auto midi = proc.describeMidiFor (c->paramId); ! midi.isEmpty())
                    {
                        ids.add (c->paramId);
                        summary << c->paramId << "=" << midi.joinIntoString (",") << ";";
                    }

        if (summary != learnedSummary)
            for (auto& row : rows)
                for (auto& c : row.controls)
                    if (auto* tip = dynamic_cast<juce::SettableTooltipClient*> (c->comp); tip != nullptr && c->paramId.isNotEmpty())
                    {
                        const auto midi = proc.describeMidiFor (c->paramId);
                        tip->setTooltip (juce::String::fromUTF8 (midi.isEmpty() ? "Clique direito: MIDI learn"
                                                                                : "MIDI: ") + midi.joinIntoString (", "));
                    }

        if (learning != shownLearn || summary != learnedSummary || learning.isNotEmpty())
        {
            shownLearn = learning;
            learnedSummary = summary;
            learnedIds = ids;
            repaint();
        }
    }

    const bool tunerOn = proc.params.getRawParameterValue ("tuner_on")->load() > 0.5f;
    const auto reading = tunerOn ? proc.readTuner() : tuner::Reading();
    tunerDisplay.setReading (reading, tunerOn);

    if (stageMode && stageView != nullptr)
    {
        juce::String recordText;
        if (proc.recorder.isRecording())
        {
            const int s = (int) proc.recorder.getSeconds();
            recordText << "A GRAVAR DI " << s / 60 << ":" << juce::String (s % 60).paddedLeft ('0', 2);
        }
        else if (lastRecording.isNotEmpty())
            recordText << "GRAVADO: " << lastRecording.upToFirstOccurrenceOf (" (", false, false);
        stageView->refresh (reading, proc.getMidiLearnTarget(), learnedIds, recordText);
    }

    if (proc.presets.getCurrent() != presetBox.getText())
        refreshPresetList();

    // Desfazer: cada gesto (do clique ao largar o rato) é uma transação.
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        proc.undoManager.beginNewTransaction();
    undoButton.setEnabled (proc.undoManager.canUndo());
    redoButton.setEnabled (proc.undoManager.canRedo());
    abButton.setButtonText (proc.getABSlot() == 0 ? "Som A" : "Som B");
}

juce::String BactoneEditor::arpStatusText() const
{
    using State = arp::Arpeggiator::State;
    using Source = arp::Arpeggiator::TempoSource;
    const auto s = proc.getArpStatus();
    const auto bpm = juce::String (juce::roundToInt (s.bpm)) + " BPM";
    const auto sourceText = s.source == Source::tap ? juce::String (" (Tap)")
                          : s.source == Source::host ? juce::String (" (DAW)") : juce::String();
    switch (s.state)
    {
        case State::off:
            return juce::String::fromUTF8 ("Toca ") + juce::String (s.attacksNeeded) + juce::String::fromUTF8 (" vezes a tempo, ou Tap e 1 vez.");
        case State::listening:
        {
            if (s.source != Source::attacks)
                return juce::String::fromUTF8 ("À escuta: ") + bpm + sourceText + juce::String::fromUTF8 (". Toca o acorde uma vez.");
            auto text = juce::String::fromUTF8 ("À escuta: ataque ") + juce::String (s.attacks) + " de " + juce::String (s.attacksNeeded);
            if (s.chord.isValid())
                text << juce::String::fromUTF8 ("  ·  acorde ") << s.chord.getName();
            return text;
        }
        case State::playing:
        default:
        {
            juce::String text;
            text << (s.chord.isValid() ? s.chord.getName() : juce::String::fromUTF8 ("Acorde não identificado"))
                 << juce::String::fromUTF8 ("  ·  ") << bpm << sourceText << "  ";
            if (s.chord.isValid())
            {
                text << juce::String::fromUTF8 ("·  ");
                for (int i = 0; i < s.chord.numNotes; ++i)
                    text << arp::noteName (s.chord.notes[(size_t) i], true) << " ";
            }
            return text.trim();
        }
    }
}

juce::String BactoneEditor::loopStatusText()
{
    using State = loop::Looper::State;
    const auto state = proc.looper.getState();
    const auto len = juce::String (proc.looper.getLengthSeconds(), 1) + " s";
    juce::String text;
    switch (state)
    {
        case State::empty:       text = juce::String::fromUTF8 ("Loop vazio"); loopButton.setButtonText ("Gravar loop"); break;
        case State::recording:   text = "A gravar o loop: " + len; loopButton.setButtonText ("Fechar loop"); break;
        case State::playing:     text = "Loop a tocar (" + len + ")"; loopButton.setButtonText ("Sobrepor"); break;
        case State::overdubbing: text = "A sobrepor (" + len + ")"; loopButton.setButtonText ("Acabar"); break;
        case State::stopped:     text = "Loop parado (" + len + ")"; loopButton.setButtonText ("Tocar loop"); break;
    }
    loopStopButton.setEnabled (state != State::empty && state != State::stopped);
    loopClearButton.setEnabled (state != State::empty);
    loopUndoButton.setEnabled (proc.looper.canUndo());

    if (proc.recorder.isRecording())
    {
        const int s = (int) proc.recorder.getSeconds();
        text << juce::String::fromUTF8 ("   ·   A gravar DI e som: ") << s / 60 << ":" << juce::String (s % 60).paddedLeft ('0', 2);
        recordButton.setButtonText ("Parar gravação");
    }
    else
    {
        if (lastRecording.isNotEmpty())
            text << juce::String::fromUTF8 ("   ·   Gravado: ") << lastRecording;
        recordButton.setButtonText ("Gravar DI");
    }
    return text;
}

void BactoneEditor::toggleRecording()
{
    if (proc.recorder.isRecording())
    {
        proc.recorder.stop();
        const auto sep = juce::File::getSeparatorString();   // "\" no Windows, "/" no Mac
        lastRecording = proc.recorder.getLastDiFile().getFileName() + " (Documentos" + sep + "Molibdenium" + sep + "Gravacoes)";
        return;
    }
    juce::String error;
    if (! proc.startRecording (error))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                juce::String::fromUTF8 ("Não deu para gravar"), error, "OK", this);
}

void BactoneEditor::chooseNamModel()
{
    chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Escolhe um modelo NAM para o canal ")
                                                       + BactoneProcessor::ampNames[currentAmp()],
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   "*.nam");
    juce::Component::SafePointer<BactoneEditor> safe (this);
    const int amp = currentAmp();
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, amp] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr || ! fc.getResult().existsAsFile())
                                  return;
                              juce::String error;
                              if (! safe->proc.loadNamModel (amp, fc.getResult(), error))
                                  juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                          juce::String::fromUTF8 ("Não deu para carregar o modelo"),
                                                                          error, "OK", safe.getComponent());
                          });
}

void BactoneEditor::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification);
    const auto names = proc.presets.getNames();
    presetBox.addItemList (names, 1);
    const int index = names.indexOf (proc.presets.getCurrent());
    if (index >= 0)
        presetBox.setSelectedId (index + 1, juce::dontSendNotification);
    deleteButton.setEnabled (names.size() > 0);
}

void BactoneEditor::savePresetDialog()
{
    auto* window = new juce::AlertWindow ("Guardar preset", "Nome do preset:", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("nome", proc.presets.getCurrent());
    window->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<BactoneEditor> safe (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
    {
        if (result != 1 || safe == nullptr)
            return;
        const auto name = window->getTextEditorContents ("nome").trim();
        if (name.isNotEmpty() && safe->proc.savePreset (name))
            safe->refreshPresetList();
    }), true);
}

void BactoneEditor::chooseImpulseResponse()
{
    chooser = std::make_unique<juce::FileChooser> ("Escolhe uma resposta de impulso de coluna (.wav)",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   "*.wav;*.aif;*.aiff");
    juce::Component::SafePointer<BactoneEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe] (const juce::FileChooser& fc)
                          {
                              if (safe != nullptr && fc.getResult().existsAsFile())
                                  safe->proc.loadImpulseResponse (fc.getResult());
                          });
}

void BactoneEditor::paint (juce::Graphics& g)
{
    if (stageMode)
        return;   // o Palco desenha a janela toda

    // Fundo com um gradiente escuro, como o tolex de um amplificador.
    g.setGradientFill (juce::ColourGradient (fundo.brighter (0.06f), 0.0f, 0.0f, fundo.darker (0.3f), 0.0f, (float) getHeight(), false));
    g.fillAll();

    // Cabeçalho
    auto header = getLocalBounds().removeFromTop (headerHeight).toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRect (header);
    g.setColour (brasa.withAlpha (0.6f));
    g.fillRect (header.removeFromBottom (2.0f));

    g.setColour (brasa);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("MOLIBDENIUM", margin + 8, 10, 290, headerHeight - 20, juce::Justification::centredLeft);

    // Canal atual, grande e na cor do canal, para se ler de longe.
    const int amp = currentAmp();
    g.setColour (ampColours[amp]);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText (BactoneProcessor::ampNames[amp].toUpperCase(), 320, 10, 160, headerHeight - 20,
                juce::Justification::centredLeft);


    for (const auto& row : rows)
    {
        const auto r = row.area.toFloat();
        g.setColour (painel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

        g.setColour ((row.title == "AMP" ? ampColours[amp] : brasa).withAlpha (0.85f));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (row.title, row.area.getX() + 12, row.area.getY() + 3, 400, rowTitleHeight - 4,
                    juce::Justification::centredLeft);
    }
}

bool BactoneEditor::keyPressed (const juce::KeyPress& key)
{
    if (stageMode && stageView != nullptr && stageView->handleKey (key))
        return true;   // atalhos do Palco
    const bool ctrl = key.getModifiers().isCommandDown();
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

void BactoneEditor::resized()
{
    // Cabeçalho
    if (stageView != nullptr)
        stageView->setBounds (getLocalBounds());

    auto header = getLocalBounds().removeFromTop (headerHeight).reduced (margin, 16).withTrimmedLeft (480);
    stageButton.setBounds (header.removeFromRight (74));
    header.removeFromRight (8);
    deleteButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (8);
    saveButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (8);
    abButton.setBounds (header.removeFromLeft (68));
    header.removeFromLeft (8);
    undoButton.setBounds (header.removeFromLeft (84));
    header.removeFromLeft (6);
    redoButton.setBounds (header.removeFromLeft (80));
    header.removeFromLeft (8);
    presetBox.setBounds (header);

    auto area = getLocalBounds().reduced (margin).withTrimmedTop (headerHeight - margin + 4);
    const int numCompact = (int) std::count_if (rows.begin(), rows.end(), [] (const Row& r) { return r.compact; });
    const int numKnobRows = (int) rows.size() - numCompact;
    const int rowHeight = (area.getHeight() - numCompact * compactRowHeight - rowGap * ((int) rows.size() - 1))
                          / juce::jmax (1, numKnobRows);

    for (auto& row : rows)
    {
        row.area = area.removeFromTop (row.compact ? compactRowHeight : rowHeight);
        area.removeFromTop (rowGap);

        auto inner = row.area.reduced (8, 4).withTrimmedTop (rowTitleHeight - 6);

        if (row.compact)
        {
            // Da esquerda para a direita, cada controlo com a sua largura; o "fill" fica com o resto.
            auto widthOf = [] (const Control& c)
            {
                if (const int w = (int) c.comp->getProperties().getWithDefault ("largura", 0); w > 0) return w;
                if (dynamic_cast<juce::ToggleButton*> (c.comp) != nullptr) return 130;
                if (dynamic_cast<juce::ComboBox*> (c.comp) != nullptr)     return 150;
                if (auto* b = dynamic_cast<juce::TextButton*> (c.comp))
                    return b->getButtonText().length() > 8 ? 150 : 110;
                return 130;
            };
            int fixed = 0, numFill = 0;
            for (auto& c : row.controls)
            {
                if (c->fill)
                    ++numFill;
                else
                    fixed += widthOf (*c);
                fixed += 8;
            }
            const int fillWidth = juce::jmax (60, (inner.getWidth() - fixed) / juce::jmax (1, numFill));

            for (auto& c : row.controls)
            {
                const int w = c->fill ? fillWidth : widthOf (*c);
                auto slot = inner.removeFromLeft (w);
                inner.removeFromLeft (8);
                const int h = c->fill && dynamic_cast<look::TunerDisplay*> (c->comp) != nullptr ? slot.getHeight() : 28;
                c->comp->setBounds (slot.withSizeKeepingCentre (slot.getWidth(), juce::jmin (h, slot.getHeight())));
            }
            continue;
        }

        // Interruptores e listas precisam de mais largura do que um botão rotativo (o texto).
        auto weightOf = [] (const Control& c)
        {
            if (dynamic_cast<juce::ComboBox*> (c.comp) != nullptr)     return 1.45f;
            if (dynamic_cast<juce::ToggleButton*> (c.comp) != nullptr) return 1.5f;
            return 1.0f;
        };
        float totalWeight = 0.0f;
        for (auto& c : row.controls)
            totalWeight += weightOf (*c);
        const float unit = (float) inner.getWidth() / juce::jmax (1.0f, totalWeight);
        for (auto& c : row.controls)
        {
            const int w = juce::roundToInt (unit * weightOf (*c));
            auto col = inner.removeFromLeft (w);
            if (c->label != nullptr)
            {
                c->label->setBounds (col.removeFromTop (18));
                c->comp->setBounds (col.reduced (2, 0));
            }
            else
                c->comp->setBounds (col.withSizeKeepingCentre (juce::jmin (w - 6, 130), 30));
        }
    }
}
