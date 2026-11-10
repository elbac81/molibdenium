#include "PluginEditor.h"

namespace
{
    const juce::Colour fundo  { 0xff1c1a18 };
    const juce::Colour painel { 0xff2a2622 };
    const juce::Colour brasa  { 0xffe0662a };
    const juce::Colour texto  { 0xffe8e0d4 };

    // As mesmas cores do painel de palco do Rabea: CLEAN azul, CRUNCH laranja, LEAD vermelho.
    const juce::Colour ampColours[] = { juce::Colour (0xff3d8bfd), brasa, juce::Colour (0xffe03a3a) };

    constexpr int headerHeight = 64;
    constexpr int rowTitleHeight = 24;
    constexpr int margin = 12;

    void styleButton (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId, painel.brighter (0.15f));
        b.setColour (juce::TextButton::textColourOffId, texto);
    }
}

BactoneEditor::BactoneEditor (BactoneProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    // Cabeçalho: presets
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this]
    {
        const auto name = presetBox.getText();
        if (presetBox.getSelectedId() > 0 && name != proc.presets.getCurrent())
            proc.presets.load (name);
    };
    addAndMakeVisible (presetBox);

    for (auto* b : { &saveButton, &deleteButton })
    {
        styleButton (*b);
        addAndMakeVisible (*b);
    }
    saveButton.onClick = [this] { savePresetDialog(); };
    deleteButton.onClick = [this]
    {
        const auto name = presetBox.getText();
        if (presetBox.getSelectedId() > 0 && proc.presets.remove (name))
            refreshPresetList();
    };

    proc.presets.createFactoryPresetsIfEmpty();
    refreshPresetList();

    // Cabine e modelo NAM
    for (auto* b : { &loadIrButton, &clearIrButton, &loadNamButton, &clearNamButton })
        styleButton (*b);
    loadIrButton.onClick = [this] { chooseImpulseResponse(); };
    clearIrButton.onClick = [this] { proc.clearImpulseResponse(); };
    loadNamButton.onClick = [this] { chooseNamModel(); };
    clearNamButton.onClick = [this] { proc.clearNamModel (currentAmp()); };
    for (auto* l : { &irLabel, &namLabel, &arpLabel })
    {
        l->setColour (juce::Label::textColourId, texto);
        l->setJustificationType (juce::Justification::centredLeft);
    }

    addRow ("PEDAIS", { { "gate_on", nullptr }, { "gate_thresh", "Limiar" },
                        { "boost_on", nullptr }, { "boost_level", "Nível" } });

    addRow ("AMP", { { "amp", nullptr }, { "input", "Entrada" }, { "gain", "Gain" }, { "bass", "Graves" },
                     { "mid", "Médios" }, { "treble", "Agudos" }, { "presence", "Presença" },
                     { "depth", "Profund." }, { "master", "Master" } });

    addRow ("MODELO NAM DO CANAL", {});
    addCustomControls ({ &loadNamButton, &namLabel, &clearNamButton });

    addRow ("CABINE", { { "cab", nullptr } });
    addCustomControls ({ &loadIrButton, &irLabel, &clearIrButton });

    addRow ("ARPEJADOR", { { "arp_on", nullptr }, { "arp_pattern", nullptr }, { "arp_division", nullptr } });
    addCustomControls ({ &arpLabel });

    addRow ("EFEITOS", { { "delay_on", nullptr }, { "delay_time", "Tempo" }, { "delay_fb", "Repetições" },
                         { "delay_mix", "Mistura" }, { "reverb_on", nullptr }, { "reverb_size", "Sala" },
                         { "reverb_mix", "Mistura" }, { "arp_level", "Arpejo" } });

    setSize (960, 840);
    timerCallback();
    startTimerHz (10);
}

BactoneEditor::~BactoneEditor()
{
    stopTimer();
}

void BactoneEditor::addRow (const char* title, std::initializer_list<std::pair<const char*, const char*>> items)
{
    Row row;
    row.title = title;

    for (const auto& [id, labelText] : items)
    {
        auto c = std::make_unique<Control>();
        auto* param = proc.params.getParameter (id);
        jassert (param != nullptr);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            auto box = std::make_unique<juce::ComboBox>();
            box->addItemList (choice->choices, 1);
            c->comboAttachment = std::make_unique<ComboBoxAttachment> (proc.params, id, *box);
            c->owned = std::move (box);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            auto button = std::make_unique<juce::ToggleButton> (param->getName (30));
            button->setColour (juce::ToggleButton::textColourId, texto);
            button->setColour (juce::ToggleButton::tickColourId, brasa);
            c->buttonAttachment = std::make_unique<ButtonAttachment> (proc.params, id, *button);
            c->owned = std::move (button);
        }
        else
        {
            auto slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
            slider->setColour (juce::Slider::rotarySliderFillColourId, brasa);
            slider->setColour (juce::Slider::thumbColourId, texto);
            slider->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

            c->label = std::make_unique<juce::Label> (juce::String(), juce::String::fromUTF8 (labelText));
            c->label->setJustificationType (juce::Justification::centred);
            c->label->setColour (juce::Label::textColourId, texto);
            addAndMakeVisible (*c->label);

            c->sliderAttachment = std::make_unique<SliderAttachment> (proc.params, id, *slider);
            c->owned = std::move (slider);
        }

        c->comp = c->owned.get();
        addAndMakeVisible (*c->comp);
        row.controls.push_back (std::move (c));
    }

    rows.push_back (std::move (row));
}

void BactoneEditor::addCustomControls (std::initializer_list<juce::Component*> components)
{
    for (auto* c : components)
    {
        auto control = std::make_unique<Control>();
        control->comp = c;
        addAndMakeVisible (*c);
        rows.back().controls.push_back (std::move (control));
    }
}

int BactoneEditor::currentAmp() const
{
    return juce::jlimit (0, 2, (int) proc.params.getRawParameterValue ("amp")->load());
}

void BactoneEditor::timerCallback()
{
    // O canal e a IR podem mudar por MIDI ou por um preset: atualiza o que se vê.
    if (const int amp = currentAmp(); amp != shownAmp)
    {
        shownAmp = amp;
        repaint();
    }

    const auto ir = proc.getImpulseResponseName();
    if (ir != shownIr)
    {
        shownIr = ir;
        irLabel.setText (ir.isEmpty() ? juce::String ("Cabine simulada (sem IR)") : "IR: " + ir,
                         juce::dontSendNotification);
        clearIrButton.setEnabled (ir.isNotEmpty());
    }

    const int ampNow = currentAmp();
    auto nam = proc.getNamModelName (ampNow);
    const auto ampName = BactoneProcessor::ampNames[ampNow];
    juce::String namText;
    if (nam.isEmpty())
        namText = ampName + juce::String::fromUTF8 (": pré-amp interno (sem modelo)");
    else
    {
        namText = ampName + ": " + nam;
        if (proc.namSampleRateMismatch (ampNow))
            namText += juce::String::fromUTF8 ("  (aviso: o modelo foi treinado a outra taxa de amostragem; usa 48 kHz)");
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

    if (proc.presets.getCurrent() != presetBox.getText())
        refreshPresetList();
}

juce::String BactoneEditor::arpStatusText() const
{
    using State = arp::Arpeggiator::State;
    const auto s = proc.getArpStatus();
    switch (s.state)
    {
        case State::off:
            return juce::String::fromUTF8 ("Liga e toca o acorde três vezes, a tempo: o arpejo segue esse andamento.");
        case State::listening:
        {
            auto text = juce::String::fromUTF8 ("À escuta: ataque ") + juce::String (s.attacks) + " de 3";
            if (s.chord.isValid())
                text << juce::String::fromUTF8 ("  ·  acorde ") << s.chord.getName();
            return text;
        }
        case State::playing:
        default:
        {
            juce::String text;
            text << (s.chord.isValid() ? s.chord.getName() : juce::String::fromUTF8 ("Acorde não identificado"))
                 << juce::String::fromUTF8 ("  ·  ") << juce::String (juce::roundToInt (s.bpm)) << " BPM  ";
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
        if (name.isNotEmpty() && safe->proc.presets.save (name))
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
    g.fillAll (fundo);

    g.setColour (brasa);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("GUITAR FOR IDIOTS", margin + 8, 10, 290, headerHeight - 20, juce::Justification::centredLeft);

    // Canal atual, grande e na cor do canal, para se ler de longe.
    const int amp = currentAmp();
    g.setColour (ampColours[amp]);
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText (BactoneProcessor::ampNames[amp].toUpperCase(), 320, 10, 160, headerHeight - 20,
                juce::Justification::centredLeft);

    g.setColour (texto.withAlpha (0.5f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("v0.6", getWidth() - 60, 10, 44, headerHeight - 20, juce::Justification::centredRight);

    for (const auto& row : rows)
    {
        g.setColour (painel);
        g.fillRoundedRectangle (row.area.toFloat(), 8.0f);

        g.setColour (brasa.withAlpha (0.8f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (row.title, row.area.getX() + 12, row.area.getY() + 4, 200, rowTitleHeight - 4,
                    juce::Justification::centredLeft);
    }
}

void BactoneEditor::resized()
{
    // Cabeçalho
    auto header = getLocalBounds().removeFromTop (headerHeight).reduced (margin, 16).withTrimmedLeft (480).withTrimmedRight (60);
    deleteButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (8);
    saveButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (8);
    presetBox.setBounds (header);

    // Filas: as compactas (sem botões rotativos) são mais baixas.
    auto isCompact = [] (const Row& row)
    {
        return std::none_of (row.controls.begin(), row.controls.end(),
                             [] (const auto& c) { return c->label != nullptr; });
    };

    auto area = getLocalBounds().reduced (margin).withTrimmedTop (headerHeight - margin);
    constexpr int compactRowHeight = 72;
    const int numCompact = (int) std::count_if (rows.begin(), rows.end(), isCompact);
    const int numKnobRows = (int) rows.size() - numCompact;
    const int rowHeight = (area.getHeight() - numCompact * compactRowHeight - margin * ((int) rows.size() - 1))
                          / juce::jmax (1, numKnobRows);

    for (auto& row : rows)
    {
        const bool compact = isCompact (row);
        row.area = area.removeFromTop (compact ? compactRowHeight : rowHeight);
        area.removeFromTop (margin);

        auto inner = row.area.reduced (8).withTrimmedTop (rowTitleHeight - 4);

        if (compact)
        {
            // [interruptor] | primeiro botão | texto (o resto) | último botão
            for (size_t i = 0; i < row.controls.size(); ++i)
            {
                auto* comp = row.controls[i]->comp;
                if (dynamic_cast<juce::ToggleButton*> (comp) != nullptr)
                    comp->setBounds (inner.removeFromLeft (110).withSizeKeepingCentre (100, 28));
                else if (dynamic_cast<juce::Label*> (comp) == nullptr)
                {
                    const bool last = i == row.controls.size() - 1;
                    auto slot = last ? inner.removeFromRight (120) : inner.removeFromLeft (150);
                    comp->setBounds (slot.withSizeKeepingCentre (slot.getWidth() - 10, 28));
                }
            }
            for (auto& c : row.controls)
                if (dynamic_cast<juce::Label*> (c->comp) != nullptr)
                    c->comp->setBounds (inner.reduced (8, 0).withSizeKeepingCentre (inner.getWidth() - 16, 28));
            continue;
        }

        const int w = inner.getWidth() / (int) row.controls.size();
        for (auto& c : row.controls)
        {
            auto col = inner.removeFromLeft (w);
            if (c->label != nullptr)
            {
                c->label->setBounds (col.removeFromTop (18));
                c->comp->setBounds (col.reduced (4, 0));
            }
            else
                c->comp->setBounds (col.withSizeKeepingCentre (juce::jmin (w - 8, 110), 28));
        }
    }
}
