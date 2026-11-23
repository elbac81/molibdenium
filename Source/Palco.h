#pragma once

#include "PluginProcessor.h"
#include "Disposicao.h"

// Modo Palco: o ecrã para tocar, com o aspeto do painel do RigPilot. Três mosaicos grandes para
// os canais, mosaicos de pedal (verdes quando ligados, com um LED no canto), e cartões para o
// Tap, o afinador, o volume de saída e o equalizador. É o único ecrã: tudo se ajusta nos painéis.
// Clique direito num mosaico: o menu do MIDI learn.
namespace stage
{
    // As cores do Palco. As neutras (fundo, cartões, texto...) mudam com o tema (aplicaTema).
    namespace colours
    {
        inline juce::Colour bg       { 0xff090b0e };
        inline juce::Colour surface  { 0xff12161b };
        inline juce::Colour surface2 { 0xff1a2027 };
        inline juce::Colour line     { 0xff28313a };
        inline juce::Colour fg       { 0xfff1f4f7 };
        inline juce::Colour muted    { 0xff8e9aa7 };
        inline juce::Colour clean    { 0xff1f6feb };
        inline juce::Colour crunch   { 0xffd4540a };
        inline juce::Colour lead     { 0xffd2283a };
        inline juce::Colour on       { 0xff37d283 };
        inline juce::Colour onInk    { 0xff03200f };
        inline juce::Colour meter    { 0xffd5dde6 };
        inline juce::Colour ledOff   { 0xff3f1518 };
        inline juce::Colour ledOn    { 0xffff1f1f };
        inline juce::Colour warn     { 0xffffd23f };

        // O tema das cores de cima. São globais: com duas janelas do plugin abertas, cada uma
        // volta a pôr o seu tema antes de pintar (StageView::garanteTema).
        inline juce::String temaAtual;
    }

    // Muda as cores neutras para as do tema ("escuro", "claro" ou "contraste"; ver disposicao::temas()).
    void aplicaTema (const juce::String& tema);
    bool temaClaro();   // o fundo é claro (o logótipo passa a escuro)

    // A cor do texto por cima de um fundo desta cor: escura nos fundos claros, branca nos escuros.
    juce::Colour inkFor (juce::Colour fill);

    // Letra dos títulos: a Impact (vem com o Windows e o Mac), condensada e grossa como a do RigPilot.
    juce::Font display (float height);
    juce::Font mono (float height);
    juce::String upper (const juce::String&);   // maiúsculas, também com acentos
    // Escreve 'text' com a maior letra de títulos que caiba em 'area' (até maxHeight).
    void drawFitted (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, float maxHeight,
                     juce::Justification = juce::Justification::centred);

    // Base de todos os mosaicos: clique, clique direito (MIDI learn) e o contorno do MIDI learn.
    class Tile : public juce::Component,
                 private juce::Timer
    {
    public:
        std::function<void()> onClick;
        std::function<void (juce::Component*)> onRightClick;
        // Toque longo (meio segundo) ou clique no "AJUSTAR" do canto: abre o painel do efeito.
        std::function<void()> onAdjust;
        juce::String learnId;       // parâmetro do MIDI learn (vazio: sem MIDI learn)
        juce::String keyHint;       // a tecla de atalho, escrita no canto de baixo
        bool learning = false;      // à espera do MIDI learn: contorno a piscar
        bool learned = false;       // tem MIDI aprendido: ponto azul
        bool longPress = true;      // o toque longo abre o painel (desligado nos faders)
        bool locked = false;        // modo concerto: só o clique simples (sem AJUSTAR, toque longo, MIDI learn nem arrastos)
        juce::Colour accent;        // a cor escolhida no modo Editar (transparente: a de sempre)

        // A cor escolhida, ou 'normal' se não houver.
        juce::Colour accentOr (juce::Colour normal) const { return accent.isTransparent() ? normal : accent; }

        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void paintOverChildren (juce::Graphics&) override;

    protected:
        juce::Rectangle<int> adjustArea() const { return { 0, 0, 104, 34 }; }
        bool pressed = false, rightClick = false, longPressed = false, onAdjustLabel = false;

    private:
        void timerCallback() override;
    };

    // Mosaico de pedal: liga e desliga um parâmetro; 'detail' escreve-se em baixo, pequeno.
    class PedalTile : public Tile
    {
    public:
        PedalTile (juce::String name) : title (std::move (name)) {}
        void set (bool isOn, const juce::String& detailText);
        void paint (juce::Graphics&) override;

    private:
        juce::String title, detail;
        bool on = false;
    };

    // Botão dentro de um mosaico, que abre uma lista (o amp de cada canal): o nome, uma seta e,
    // por baixo, uma etiqueta colorida (por exemplo "JÁ TEM CABINE"). Os cliques ficam nele e
    // não chegam ao mosaico.
    class ChipButton : public juce::Component
    {
    public:
        std::function<void()> onClick;
        bool locked = false;   // modo concerto: não abre a lista
        void set (const juce::String& text, const juce::String& tag, juce::Colour tagColour, bool onActiveTile);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::String text, tag;
        juce::Colour tagColour;
        bool active = false, pressed = false;
    };

    class AmpTile : public Tile
    {
    public:
        AmpTile (juce::String name, juce::Colour c) : title (std::move (name)), colour (c) { addAndMakeVisible (modelChip); }
        void set (bool isActive);
        void paint (juce::Graphics&) override;
        void resized() override;

        ChipButton modelChip;   // o amp do canal: amp interno ou um modelo NAM

    private:
        juce::String title;
        juce::Colour colour;
        bool active = false;
    };

    // A cabine (IR, simulada ou desligada), separada do amp. Um clique abre a lista; por baixo,
    // o que se passa no canal escolhido (por exemplo: o modelo NAM já tem cabine e esta não se aplica).
    class CabTile : public Tile
    {
    public:
        void set (bool isOn, const juce::String& cabName, const juce::String& noteText, juce::Colour noteColour);
        void paint (juce::Graphics&) override;

    private:
        bool on = false;
        juce::String name, note;
        juce::Colour noteColour;
    };

    class TapTile : public Tile
    {
    public:
        void set (float bpmNow, bool beat);
        void paint (juce::Graphics&) override;

    private:
        float bpm = 0.0f;
        bool flash = false;
    };

    class TunerTile : public Tile
    {
    public:
        void set (bool isOn, const tuner::Reading& r);
        void paint (juce::Graphics&) override;

    private:
        bool on = false;
        tuner::Reading reading;
        float shownCents = 0.0f;
        int held = 0;
    };

    // Afinador de palco: ocupa o ecrã todo enquanto o afinador está ligado, para se ler de longe.
    // Mostra a nota enorme (verde quando está afinada), a corda, os cents e uma agulha larga, ou um
    // estroboscópio: riscas que andam para a esquerda com a corda baixa, para a direita com a corda
    // alta, e param quando está afinada (mais preciso para os últimos cents).
    class TunerOverlay : public juce::Component,
                         private juce::Timer
    {
    public:
        std::function<void()> onTurnOff;
        std::function<void (bool)> onStrobeChanged;
        void set (const tuner::Reading& r, const juce::String& tuningText, bool strobeMode);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;
        void visibilityChanged() override;

    private:
        void timerCallback() override;
        tuner::Reading reading;
        juce::String tuning;
        bool strobe = false;
        float cents = 0.0f, phase = 0.0f;
        int held = 0;
        double lastTime = 0.0;
        juce::Rectangle<int> offButton, modeButton, meterArea;
    };

    // Cartão com um valor que se arrasta (Output: na horizontal; EQ: quatro faders na vertical).
    class OutputTile : public Tile
    {
    public:
        explicit OutputTile (juce::RangedAudioParameter& p) : param (p) {}
        void set (float dB);
        // Medidor: o pico do que sai (dBFS) e se o limitador atuou; o LED fica aceso ~1 s.
        void setMeter (float peakDb, bool limited);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        juce::RangedAudioParameter& param;
        float value = 0.0f, dragStart = 0.0f;
        float meterDb = -100.0f;
        int clipFrames = 0;
        bool dragging = false;
    };

    class EqTile : public Tile
    {
    public:
        // Um fader por parâmetro (o EQ gráfico de 5 bandas); o meio é o valor por omissão (0 dB).
        EqTile (std::vector<juce::RangedAudioParameter*> p, juce::StringArray bandLabels)
            : params (std::move (p)), labels (std::move (bandLabels)), values (params.size(), 0.5f) {}
        void set (const std::vector<float>& normalised, bool isOn);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<float> trackFor (int i) const;
        int faderAt (juce::Point<float>) const;
        std::vector<juce::RangedAudioParameter*> params;
        juce::StringArray labels;
        std::vector<float> values;
        bool on = false;
        int active = -1;
        float dragStartValue = 0.0f;
    };

    // Botão pequeno da barra de baixo (letra mono, como no RigPilot).
    class BarButton : public juce::Button
    {
    public:
        explicit BarButton (const juce::String& text, bool alert = false) : juce::Button (text), red (alert) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        bool red;
    };

    // Um parâmetro no painel de um efeito, em tamanho de palco:
    //   número  - um fader grande: arrastar para cima e para baixo; duplo clique repõe o valor por omissão;
    //   lista   - um botão por opção;
    //   sim/não - um botão grande de ligar e desligar.
    class ParamCard : public Tile
    {
    public:
        ParamCard (juce::RangedAudioParameter& p, juce::String name);
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        bool isChoice() const { return choice != nullptr; }

    private:
        juce::Rectangle<float> trackArea() const;
        juce::Rectangle<float> optionArea (int index) const;
        juce::RangedAudioParameter& param;
        juce::AudioParameterChoice* choice = nullptr;
        bool isBool = false, dragging = false;
        juce::String title;
        float shown = -1.0f, dragStart = 0.0f;
    };

    // Botão grande do painel (VOLTAR).
    class ActionTile : public Tile
    {
    public:
        explicit ActionTile (juce::String t) : text (std::move (t)) {}
        void paint (juce::Graphics&) override;
        void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
        const juce::String& getText() const { return text; }

    private:
        juce::String text;
    };

    // O painel de um efeito: por cima do Palco, com o nome, o botão de ligar e os parâmetros.
    class EffectPanel : public juce::Component
    {
    public:
        struct Item { const char* paramId; const char* name; };
        EffectPanel (BactoneProcessor&, juce::String title, juce::Colour accent, const char* onParamId,
                     std::vector<Item> items, std::function<void (const juce::String&, juce::Component*)> midiMenu);

        // Botões de ação numa fila por baixo dos parâmetros (carregar um modelo, parar o loop...).
        // O texto vem de 'label' e atualiza-se sozinho (por exemplo, o nome do ficheiro carregado).
        struct Action { std::function<juce::String()> label; std::function<void()> run; };
        void setActions (std::vector<Action>);
        int getNumActions() const { return (int) actionTiles.size(); }
        ActionTile* getActionTile (int i) { return actionTiles[(size_t) i].get(); }

        std::function<void()> onClose;
        void refresh (const juce::String& learningId, const juce::StringArray& learnedIds);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::String title;
        juce::Colour accent;
        std::vector<Action> actions;
        std::vector<std::unique_ptr<ActionTile>> actionTiles;
        ActionTile back { "VOLTAR" };
        std::unique_ptr<ParamCard> onCard;
        std::vector<std::unique_ptr<ParamCard>> cards;
        juce::Rectangle<int> titleArea;
    };

    // Painel da setlist: à esquerda todos os presets (um clique junta-o ao fim da setlist), à
    // direita a setlist, por ordem. Duplo clique (ou TOCAR ESTE) carrega esse preset.
    class SetlistPanel : public juce::Component
    {
    public:
        explicit SetlistPanel (BactoneProcessor&);
        std::function<void()> onClose;
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        // Os dois modelos das listas: 'setlistSide' diz qual.
        struct Model : public juce::ListBoxModel
        {
            Model (SetlistPanel& p, bool side) : panel (p), setlistSide (side) {}
            int getNumRows() override;
            void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override;
            void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
            SetlistPanel& panel;
            bool setlistSide;
        };

        void move (int delta);
        void change (const juce::StringArray& newSetlist, int select);

        BactoneProcessor& proc;
        juce::StringArray presetNames, setlist;
        int current = -1;
        Model presetModel { *this, false }, setlistModel { *this, true };
        juce::ListBox presetList { "Presets", &presetModel }, setlistList { "Setlist", &setlistModel };
        ActionTile back { "VOLTAR" }, upButton { "SUBIR" }, downButton { "DESCER" }, removeButton { "TIRAR" },
                   playButton { "TOCAR ESTE" };
        juce::Rectangle<int> titleArea, leftTitle, rightTitle;
    };

    class StageView : public juce::Component,
                      public juce::FileDragAndDropTarget
    {
    public:
        StageView (BactoneProcessor&, std::function<void (const juce::String&, juce::Component*)> midiMenu);
        ~StageView() override;

        // Abre o painel de um efeito (o nome do mosaico: "DELAY", "CRUNCH", "TAP"...) ou, com
        // "SETLIST", o da setlist. Público para os testes.
        void openPanel (const juce::String& key);
        void closePanel();
        bool isPanelOpen() const { return panel != nullptr || setlistPanel != nullptr; }

        std::function<void()> onRecord, onSaveAs;
        EffectPanel* getPanel() { return panel.get(); }   // para os testes
        void refresh (const tuner::Reading& tunerReading, const juce::String& learningId,
                      const juce::StringArray& learnedIds, const juce::String& recordText);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;

        // Modelos NAM e IR: a lista de cada canal, a da cabine e a importação (botão ou arrastar
        // ficheiros para a janela). Públicos para os testes e para os painéis.
        void showAmpMenu (int amp);
        void showCabMenu();

        // As listas (menus) separadas do que fazem: os show... mostram-nas, e os testes veem as
        // opções e escolhem uma sem abrir janelas.
        struct Menu { juce::PopupMenu menu; std::function<void (int)> escolhe; };
        Menu ampMenu (int amp);
        Menu cabMenu();
        Menu hiddenMenu();
        Menu themeMenu();
        Menu colourMenu (const juce::String& id);
        void chooseNamFiles (int amp);
        void chooseIrFiles();
        // Importa para a biblioteca; o primeiro modelo vai para o canal 'amp' e a primeira IR
        // para a cabine. Devolve os erros (vazio se correu tudo bem).
        juce::StringArray importFiles (const juce::StringArray& paths, int amp);
        // As pastas da biblioteca (por omissão, as de Documentos\Molibdenium; os testes usam outras).
        void setLibraryFolders (const juce::File& nam, const juce::File& ir) { namFolder = nam; irFolder = ir; }

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray& files, int x, int y) override;
        void fileDragMove (const juce::StringArray& files, int x, int y) override;
        void fileDragExit (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

        // Atalhos de teclado (como no RigPilot): 1-3 canais, Q-T e A-G as duas filas de pedais,
        // Z Gate, X afinador, espaço Tap, setas a setlist, Esc fecha. true se a tecla foi usada.
        bool handleKey (const juce::KeyPress&);

        // Modo concerto: bloqueia o que se pode mexer sem querer e, na aplicação, ecrã inteiro.
        void setConcertMode (bool on);
        bool isConcertMode() const { return concert; }

        // Modo Editar: a disposição do Palco (ver Disposicao.h). No modo Editar os mosaicos não
        // tocam: arrastam-se, alargam-se, escondem-se e mudam de cor. Cada mudança fica gravada.
        void setEditMode (bool on);
        bool isEditMode() const { return editing; }
        const disposicao::Disposicao& getLayout() const { return layout; }
        void setLayoutFile (const juce::File&);   // lê e aplica (os testes usam outro ficheiro)
        bool moveTile (const juce::String& id, int row, int position);   // também mostra um escondido
        bool hideTile (const juce::String& id);
        void setTileWidth (const juce::String& id, float width);
        void setRowHeight (int row, float height);
        void setTileColour (const juce::String& id, const juce::String& colourId);
        void setTheme (const juce::String& theme);
        void resetLayout();
        juce::Rectangle<int> getTileBounds (const juce::String& id) const;   // vazio se escondido
        juce::LookAndFeel& getMenuLook() { return menuLook; }   // as listas com as cores do tema (também a do MIDI)

    private:
        friend class LayoutEditor;
        void toggle (const char* id);
        void setParam (const char* id, float realValue);
        PedalTile& addPedal (const char* name, const char* paramId);
        void showPresetMenu();

        BactoneProcessor& proc;
        std::function<void (const juce::String&, juce::Component*)> midiMenu;
        std::unique_ptr<juce::Drawable> logo;
        juce::Image logoImage;

        std::array<std::unique_ptr<AmpTile>, 3> amps;
        CabTile cabTile;
        std::unique_ptr<juce::FileChooser> chooser;
        juce::File namFolder = biblioteca::pastaNam(), irFolder = biblioteca::pastaIr();
        std::array<juce::File, 3> shownNam;            // o modelo de cada canal na última atualização
        std::array<juce::String, 3> shownNamName;      // e o nome dele (dos metadados)
        bool fileDragging = false;   // a arrastar ficheiros por cima da janela
        int dragAmp = -1;            // o canal debaixo do rato (-1: nenhum)
        int ampAt (juce::Point<int> p) const;
        void updateAmpAndCab();      // as etiquetas de cabine dos canais e o mosaico da cabine
        void showErrors (const juce::StringArray& errors);
        std::vector<std::unique_ptr<PedalTile>> pedals;   // filas 1 e 2, e o Gate na 3
        PedalTile* gateTile = nullptr;
        PedalTile* looperTile = nullptr;
        TapTile tap;
        TunerTile tunerTile;
        std::unique_ptr<OutputTile> output;
        std::unique_ptr<EqTile> eq;
        BarButton presetsButton { "Presets" }, abButton { "Som A" }, undoButton { "Desfazer" },
                  recordButton { "Gravar DI", true },
                  previousButton { juce::String::fromUTF8 ("‹") }, setlistButton { "Setlist" },
                  nextButton { juce::String::fromUTF8 ("›") };
        std::unique_ptr<SetlistPanel> setlistPanel;
        BarButton concertButton { "Concerto" };
        bool concert = false;
        double lastExitClick = 0.0;

        juce::Rectangle<int> header, modeLabel, statusArea, inputArea;
        juce::String statusText;
        float inputDb = -100.0f;   // medidor de entrada (no cabeçalho)
        int inputClipFrames = 0;
        int lastBeatCount = -1;
        std::unique_ptr<EffectPanel> panel;
        TunerOverlay tunerOverlay;

        // Disposição e modo Editar.
        disposicao::Disposicao layout;
        juce::File layoutFile = disposicao::ficheiro();
        bool editing = false;
        std::unique_ptr<juce::Component> layoutEditor;   // por cima dos mosaicos, no modo Editar
        BarButton editButton { "Editar" }, hiddenButton { "Escondidos" }, themeButton { "Tema" },
                  resetButton { "Repor" }, doneButton { juce::String::fromUTF8 ("Concluído") };
        struct RowGeometry { juce::Rectangle<int> area; std::vector<std::pair<juce::String, juce::Rectangle<int>>> tiles; };
        std::vector<RowGeometry> geometry;   // onde ficou cada fila e cada mosaico (para o modo Editar)
        juce::Rectangle<int> gridArea;       // a zona dos mosaicos
        juce::Rectangle<int> newRowArea;     // no modo Editar: largar aqui faz uma fila nova
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> zoneTitles;   // o título de cada zona
        static constexpr int zoneTitleHeight = 16;
        juce::String appliedTheme;           // o tema das cores (o logótipo refaz-se quando muda)
        juce::LookAndFeel_V4 menuLook;       // as listas com as cores do tema
        void garanteTema();                  // volta a pôr o tema desta janela, se outra o mudou
        static constexpr int gap = 10;
        Tile* tileFor (const juce::String& id) const;
        void applyLayout (bool save);        // cores, tema, mosaicos visíveis, posições; e grava
        void showMenu (Menu, juce::Component* target);   // target nulo: onde está o rato
        void showHiddenMenu();
        void showThemeMenu();
        void showColourMenu (const juce::String& id, juce::Component* target);
    };
}
