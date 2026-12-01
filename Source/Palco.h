#pragma once

#include "PluginProcessor.h"
#include "Disposicao.h"
#include "Registo.h"
#include "Atualizar.h"
#include "Lingua.h"
#include "PrimeiraVez.h"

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

        // O ambiente (v0.33, ver tema::Paleta): o fundo da janela, o fundo das zonas e o texto escrito
        // por cima deles podem ser diferentes do 'bg' e do 'fg' (que são os de dentro dos cartões e
        // dos painéis). No tema escuro de sempre, os de sempre.
        inline juce::Colour fundo      { 0xff090b0e };   // a janela
        inline juce::Colour zona       { 0x00000000 };   // o fundo de cada zona (transparente: sem fundo)
        inline juce::Colour zonaLinha  { 0x00000000 };   // o contorno das zonas
        inline juce::Colour texFundo   { 0xfff1f4f7 };   // texto por cima do fundo e das zonas
        inline juce::Colour mutFundo   { 0xff8e9aa7 };
        inline juce::Colour contorno   { 0x00000000 };   // o contorno dos cartões (transparente: o 'line')
        inline float sombraCartoes = 0.0f;   // a sombra por baixo dos cartões (opacidade)
        inline float brilhoCartoes = 0.0f;   // o brilho na borda de cima dos cartões (opacidade)
        inline float tintaZonas = 0.0f;      // a tinta da cor do cabo nas zonas de pedais (opacidade)
        inline float raioCartao = 12.0f;     // os cantos dos cartões

        // O tema das cores de cima. São globais: com duas janelas do plugin abertas, cada uma
        // volta a pôr o seu tema antes de pintar (StageView::garanteTema).
        inline juce::String temaAtual;
    }

    // Os temas (v0.33): as cores de cada um. Os nomes estão em disposicao::temas(), pela mesma ordem.
    namespace tema
    {
        enum class Textura { nenhuma, velcro, madeira };   // o desenho do fundo da janela
        struct Paleta
        {
            const char* id = "escuro";
            // Dentro dos cartões e dos painéis.
            juce::uint32 bg = 0, surface = 0, surface2 = 0, line = 0, fg = 0, muted = 0, meter = 0, ledOff = 0;
            // O ambiente: a janela, as zonas, o texto por cima delas.
            juce::uint32 fundo = 0, zona = 0, zonaLinha = 0, texFundo = 0, mutFundo = 0;
            juce::uint32 contorno = 0;   // o contorno dos cartões (0: o 'line')
            float sombra = 0.0f, brilho = 0.0f, tinta = 0.0f, raio = 12.0f;
            Textura textura = Textura::nenhuma;
            bool tolex = false;          // o amp em tolex
            bool pedaisComCor = false;   // cada pedal com a sua cor (corDoPedal)
            bool zonasFundas = false;    // as zonas afundadas, com sombra por dentro
        };
        const std::vector<Paleta>& todas();
        const Paleta& de (const juce::String& id);   // um id que não existe: o escuro
        const Paleta& atual();
        double contraste (juce::Colour, juce::Colour);   // a razão da WCAG 2 (1 a 21)
        juce::Colour tintaPara (juce::Colour fundo);     // creme ou preto, o que se ler melhor
        juce::Colour legivel (juce::Colour cor, juce::Colour fundo);   // a cor, escurecida ou clareada até ler (>= 4,5)
        juce::Colour corDoPedal (const juce::String& id);   // vazio: o tema não pinta os pedais
    }

    // Muda as cores para as do tema (ver tema::todas() e disposicao::temas()).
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
        // Arrastar o mosaico para outro lugar da sua cadeia (fora do modo Editar; v0.29). Começa
        // depois de o dedo ou o rato andar 12 px; 'noPai' em coordenadas do Palco; fase: 0 começa,
        // 1 anda, 2 larga.
        std::function<void (juce::Point<int> noPai, int fase)> onArrasta;
        bool aArrastar() const { return arrastando; }
        // Uma etiqueta discreta por baixo do "AJUSTAR" (v0.34: "MELHOR EM FRENTE"...); vazia: nada.
        juce::String aviso;

        // A cor escolhida, ou 'normal' se não houver.
        juce::Colour accentOr (juce::Colour normal) const { return accent.isTransparent() ? normal : accent; }

        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void paintOverChildren (juce::Graphics&) override;

    protected:
        juce::Rectangle<int> adjustArea() const { return { 0, 0, 104, 34 }; }
        bool pressed = false, rightClick = false, longPressed = false, onAdjustLabel = false;
        bool arrastando = false;

    private:
        void timerCallback() override;
    };

    // Mosaico de pedal: liga e desliga um parâmetro; 'detail' escreve-se em baixo, pequeno.
    class PedalTile : public Tile
    {
    public:
        PedalTile (juce::String name) : title (std::move (name)) {}
        void set (bool isOn, const juce::String& detailText);
        bool isOn() const { return on; }
        void paint (juce::Graphics&) override;
        // Numa fila de pedais, o Palco dá a todos o mesmo tamanho de letra (o do nome que menos
        // cabe) e põe os nomes à mesma altura; 0: o tamanho que couber, ao centro (fora das filas).
        float fittedNameHeight() const;
        void setNameHeight (float height);
        float getNameHeight() const { return nameHeight; }
        static constexpr float nameCentre = 0.4f;   // o centro do nome, em fração da altura do mosaico

    protected:
        virtual int bottomReserve() const { return 0; }   // altura em baixo que o título e o detalhe não usam

    private:
        float nameHeight = 0.0f;
        juce::String title, detail;
        bool on = false;
    };

    // O mosaico do Octaver: o de um pedal (o clique liga e desliga a oitava abaixo, como sempre),
    // com três teclas em baixo para tocar ao ritmo: a oitava abaixo, o corte do som direto (ao
    // meio) e a oitava acima. Uma tecla não liga o pedal todo nem abre o painel: só aquela voz,
    // enquanto se segura (ou, em trinco, cada toque liga ou desliga; ver StageView::octaverKey).
    // Funcionam também no modo concerto. Em mosaicos pequenos as teclas escondem-se.
    class OctaverTile : public PedalTile
    {
    public:
        using PedalTile::PedalTile;
        enum Key { down = 0, cut = 1, up = 2 };
        std::function<void (int key, bool pressedNow)> onKey;            // carregar e largar
        std::function<void (int key, juce::Component*)> onKeyRightClick;  // MIDI learn da tecla
        void setKeys (bool downOn, bool cutOn, bool upOn);               // acesas: as que estão a soar
        bool isKeyLit (int key) const { return lit[(size_t) key]; }
        juce::Rectangle<int> keyArea (int key) const;                    // vazio se estão escondidas
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    protected:
        int bottomReserve() const override;

    private:
        int keyAt (juce::Point<int> p) const;
        std::array<bool, 3> lit {};
        int held = -1;   // a tecla carregada com o rato
    };

    // Botão dentro de um mosaico, que abre uma lista (o amp de cada canal): o nome, uma seta e,
    // por baixo, uma etiqueta colorida (por exemplo "JÁ TEM CABINE"). Os cliques ficam nele e
    // não chegam ao mosaico.
    class ChipButton : public juce::Component
    {
    public:
        std::function<void()> onClick;
        // Com onStep, o visor leva as setas ‹ e › (um toque: o anterior / o seguinte da lista) e a
        // roda do rato por cima dele também anda (para cima: o anterior).
        std::function<void (int)> onStep;
        bool locked = false;   // modo concerto: não abre a lista
        bool oled = false;     // visor escuro com moldura (no amp desenhado), em vez da sombra por cima do mosaico
        bool emVisor = false;  // (propostas do amp) dentro de um visor desenhado pelo amp: sem moldura própria
        float letraMax = 16.0f;   // a letra maior do nome no visor
        void set (const juce::String& text, const juce::String& tag, juce::Colour tagColour, bool onActiveTile);
        // No visor: a linha de cima ("MODELO NAM DO CLEAN"), a de baixo (o que o ficheiro diz da
        // captura) e se o nome fica apagado (a cinzento: sem modelo, a IR não se aplica...).
        void setDetails (const juce::String& header, const juce::String& info, bool dimmed);
        const juce::String& getTag() const { return tag; }   // para os testes
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        // As zonas das setas (vazias sem onStep): públicas para os testes.
        juce::Rectangle<float> prevArea() const;
        juce::Rectangle<float> nextArea() const;

    private:
        juce::String text, tag, header, info;
        juce::Colour tagColour;
        bool active = false, pressed = false, dimmed = false;
        int pressedStep = 0;   // -1 ou 1 enquanto se carrega numa seta
        float wheelSum = 0.0f;
        bool hasSteps() const { return onStep != nullptr && ! locked; }
    };

    // A barra de navegação dos modelos NAM, na grelha do amp: botões grandes para o pé e para o
    // dedo. Pasta anterior/seguinte (salta para o primeiro modelo da pasta), modelo
    // anterior/seguinte, marcar favorito, favorito seguinte e A/B (volta ao modelo de antes, para
    // comparar dois). Com pouco espaço, ficam só os mais importantes.
    class NamNav : public juce::Component
    {
    public:
        enum Acao { pastaAnterior, anterior, seguinte, pastaSeguinte, marcar, favoritoSeguinte, trocar, numAcoes };
        std::function<void (int)> onAction;
        // Clique direito num botão (o MIDI learn do anterior e do seguinte).
        std::function<void (int, juce::Component*)> onRightClick;
        bool locked = false;   // modo concerto: escondida
        bool semSetas = false; // (propostas do amp) sem o anterior e o seguinte: o visor já tem ‹ e ›
        // O que há: modelos na biblioteca, mais de uma pasta, o de agora é favorito, há favoritos, há um anterior.
        void set (bool temModelos, bool temPastas, bool favorito, bool temFavoritos, bool temAnterior);
        std::vector<int> visiveis() const;                // as ações que cabem, pela ordem do desenho
        juce::Rectangle<float> areaDe (int acao) const;   // vazio se não cabe
        bool ativa (int acao) const;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        int acaoEm (juce::Point<float>) const;
        bool modelos = true, pastas = true, fav = false, favs = false, antes = false;   // até ao primeiro set()
        int carregada = -1;
    };

    // Botão pequeno do Palco: o "+ PEDAL" no fim de uma fila de pedais (tracejado) e o × redondo
    // que tira um pedal da fila.
    class SmallButton : public juce::Component
    {
    public:
        SmallButton (juce::String t, bool redondo) : text (std::move (t)), round (redondo) {}
        std::function<void()> onClick;
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override { pressed = true; repaint(); }
        void mouseUp (const juce::MouseEvent&) override;

    private:
        juce::String text;
        bool round, pressed = false, hover = false;
    };

    // Um botão rotativo do amp desenhado (Gain, Bass...): arrastar para cima e para baixo ou a roda
    // do rato mexem nele, duplo clique repõe o valor por omissão, clique direito abre o MIDI learn.
    // A cor do cabo de cada cadeia: azul entre a guitarra e o amp, âmbar no loop.
    inline juce::Colour corDoCabo (int cadeia) { return juce::Colour (cadeia == 0 ? 0xff5b9cf5 : 0xffe0a43a); }

    class AmpKnob : public juce::Component
    {
    public:
        AmpKnob (juce::RangedAudioParameter& p, juce::String label) : param (p), name (std::move (label)) {}
        std::function<void (const juce::String&, juce::Component*)> onRightClick;
        std::function<void()> onChange;       // rodou (com o rato, a roda ou o duplo clique)
        bool locked = false;                  // modo concerto: não se mexe sem querer
        bool apagado = false;                 // desligado: fica cinzento e diz "DESL."
        bool learning = false, learned = false;
        juce::String getParamId() const { return param.getParameterID(); }
        void refresh();                       // repinta se o valor mudou
        float diametro() const;               // o do botão desenhado (o resto é o nome e o valor)
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::RangedAudioParameter& param;
        juce::String name;
        float shown = -1.0f, dragStart = 0.0f;
        bool dragging = false;
    };

    // O amp, desenhado com as cores e as linhas do resto do Palco ("painel limpo", v0.33): um
    // cartão como os pedais e o EQ.
    //   - Na faixa de cima, ao lado do AJUSTAR, o seletor rotativo pequeno e os canais em pílulas
    //     (CLEAN, CRUNCH, LEAD); com o loop por cima, numa linha por dentro.
    //   - O visor a toda a largura: o modelo NAM do canal (‹ ›, e a lista num toque), a IR do canal
    //     (com o aviso da cabine como etiqueta) e a barra das pastas, dos favoritos e do A/B.
    //   - Os seis botões numa fila: GATE e DRIVE (entram no modelo), um traço, BASS, MID, TREBLE e
    //     MASTER (depois do modelo).
    //   - As fichas: INPUT por baixo; SEND e RETURN por baixo ou, com o loop por cima, no topo.
    class AmpCombo : public Tile
    {
    public:
        explicit AmpCombo (BactoneProcessor&);
        std::function<void (int)> onChannel;        // escolheu um canal no seletor (-1: o seguinte)
        ChipButton modelChip, irChip;
        NamNav namNav;   // os botões das pastas, dos favoritos e do A/B, no visor
        void arrumaNav();   // mostra-a ou esconde-a (modo concerto, amp pequeno de mais)
        std::array<std::unique_ptr<AmpKnob>, 5> knobs;   // Drive, Bass, Mid, Treble, Master
        std::unique_ptr<AmpKnob> gateKnob;               // o limiar do gate (no mínimo, desligado)

        // O canal escolhido e o aviso da cabine (vazio: nenhum). Chamado ~20 vezes por segundo:
        // também anima o seletor até ao canal.
        void set (int activeChannel, const juce::String& stampText, juce::Colour stampColour, bool cabinetOff);
        const juce::String& getStamp() const { return stamp; }   // para os testes
        // O que está no ponto (coordenadas do mosaico): 0 a 2 um canal, 3 o seletor, -1 nada.
        int channelAt (juce::Point<float>) const;
        juce::Rectangle<float> channelArea (int canal) const { return disp.canais[(size_t) juce::jlimit (0, 2, canal)]; }
        juce::Point<float> switchCentre() const { return seletor().pivot; }   // o centro do seletor
        juce::Rectangle<float> comboArea() const;   // o amp desenhado, dentro do mosaico
        // A forma do amp (largura por altura), da maquete antiga: 1034 por 440 píxeis e mais 'extra'
        // por baixo. O Palco escolhe a altura (setGrelhaExtra); o desenho enche o que lhe derem.
        static constexpr float grelhaPorOmissao = 150.0f;
        static constexpr float formaCom (float extra) { return 1034.0f / (440.0f + extra); }
        void setGrelhaExtra (float extra);
        float getGrelhaExtra() const { return grelhaExtra; }
        // Com o loop por cima dos pedais em frente, o SEND e o RETURN ficam no topo da caixa.
        void setLoopEmCima (bool emCima);
        bool fichaEmCima (int qual) const { return loopEmCima && qual != 0; }
        void setEqPos (int pos) { if (pos != eqPos) { eqPos = pos; repaint(); } }
        int getEqPos() const { return eqPos; }
        float getLeverAngle() const { return leverAngle; }   // para os testes
        // As fichas, onde chegam os cabos (coordenadas do mosaico).
        enum class Ficha { input, send, ret };
        juce::Point<float> jack (Ficha) const;
        float diametroDosBotoes() const;   // para os testes: o diâmetro dos seis botões

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

        static constexpr float leverAngles[3] { -38.0f, 0.0f, 38.0f };   // o ponteiro do seletor, em graus da vertical

    private:
        struct Seletor { juce::Point<float> pivot; float k = 1.0f; };   // centro do seletor e escala (66 px = 1)
        Seletor seletor() const;
        bool cabe() const;   // cabe o desenho todo (senão, só o cartão e as fichas)
        void poeVisor (juce::Rectangle<float> ecra);
        // As faixas da caixa: em cima a do "AJUSTAR" (e dos canais, ou das fichas do loop, com o
        // loop por cima), em baixo a das fichas.
        static constexpr float faixaTopo = 36.0f, faixaFundo = 32.0f;
        int eqPos = 0;   // onde está o EQ gráfico (0 loop, 1 frente, 2 post): a etiqueta "EQ" na ficha
        int active = 0;
        float leverAngle = 0.0f;
        juce::String stamp;
        juce::Colour stampColour;
        bool cabOff = false;
        int downOn = -1;   // o que estava debaixo do rato ao carregar
        float grelhaExtra = grelhaPorOmissao;
        bool loopEmCima = false;
        // Onde ficou cada coisa no último resized().
        struct Disposicao
        {
            std::array<juce::Rectangle<float>, 3> canais;   // as pílulas dos canais
            juce::Rectangle<float> seletor;                  // o seletor rotativo pequeno
            juce::Rectangle<float> ecra;                     // o visor (modelo, IR e navegação)
            juce::Rectangle<float> separador;                // o traço entre o GATE/DRIVE e o resto
        } disp;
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

    // O afinador no mosaico: está sempre a ouvir e mostra a nota e a barra dos cents. Um toque
    // silencia a saída (ou deixa-a soar); o AJUSTAR abre o ecrã inteiro.
    class TunerTile : public Tile
    {
    public:
        void set (bool silenciado, const tuner::Reading& r);
        void paint (juce::Graphics&) override;

    private:
        bool on = false;
        tuner::Reading reading;
        float shownCents = 0.0f;
        int held = 0;
    };

    // Afinador de palco: ocupa o ecrã todo enquanto o afinador está ligado, para se ler de longe.
    // Mostra a nota enorme (verde quando está afinada), a corda e a nota alvo, os cents e uma agulha
    // larga, ou um estroboscópio (v0.34: três faixas, a 1, 2 e 4 vezes a velocidade, como as
    // oitavas de um strobe): riscas que andam para a esquerda com a corda baixa, para a direita com
    // a corda alta, e param quando está afinada. Em cima escolhe-se a afinação e o Lá (‹ ›), e com
    // uma afinação aparecem as cordas dela, com a mais próxima acesa.
    class TunerOverlay : public juce::Component,
                         private juce::Timer
    {
    public:
        std::function<void()> onTurnOff;            // FECHAR
        std::function<void()> onMute;               // SILENCIAR: sim / não
        std::function<void()> onOptions;           // OPÇÕES: o painel (afinação, Lá e pedal)
        std::function<void (bool)> onStrobeChanged;
        std::function<void (int)> onTuningStep;     // a afinação anterior / seguinte (‹ ›)
        std::function<void (int)> onRefStep;        // o Lá um Hz abaixo / acima (‹ ›)
        void set (const tuner::Reading& r, int tuningIndex, const juce::String& refText, bool strobeMode, bool silenciado);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;
        void visibilityChanged() override;
        bool isStrobe() const { return strobe; }
        void setFps (int imagens);   // as imagens por segundo do estroboscópio
        int getFps() const { return fps; }
        float getStrobePhase() const { return phase; }   // para os testes

    private:
        void timerCallback() override;
        void ligaTemporizador();
        tuner::Reading reading;
        int tuning = 0;
        juce::String ref;
        bool strobe = false, mudo = false;
        int fps = 60;
        float cents = 0.0f, phase = 0.0f;
        int held = 0;
        double lastTime = 0.0;
        juce::Rectangle<int> offButton, modeButton, muteButton, optionsButton, meterArea;
        juce::Rectangle<int> tuningArea, tuningPrev, tuningNext, refArea, refPrev, refNext, stringsArea;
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
        // Um fader por parâmetro (o EQ gráfico de 5 ou 10 bandas); o meio é o valor por omissão (0 dB).
        // Em cima, ao lado da luz, o botão "5 | 10" troca o número de bandas (onToggleBands).
        EqTile (std::vector<juce::RangedAudioParameter*> p, juce::StringArray bandLabels)
            : params (std::move (p)), labels (std::move (bandLabels)), values (params.size(), 0.5f) {}
        void set (const std::vector<float>& normalised, bool isOn);
        // Troca os faders (outro número de bandas); 'ten' diz qual dos lados do botão fica aceso.
        void setBands (std::vector<juce::RangedAudioParameter*> p, juce::StringArray bandLabels, bool ten);
        std::function<void()> onToggleBands;
        // Em baixo, o interruptor "FRENTE | LOOP | POST": onde o EQ entra no som (0 loop, 1 frente,
        // 2 post: os valores do "geq_pos"; cada parte escolhe a sua).
        std::function<void (int pos)> onSetPos;
        juce::Rectangle<float> posButton() const;
        juce::Rectangle<float> posSegment (int pos) const;   // a parte do interruptor de cada posição
        void setPos (int pos);
        int getPos() const { return eqPos; }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<float> trackFor (int i) const;
        int faderAt (juce::Point<float>) const;
        juce::Rectangle<float> bandsButton() const;
        std::vector<juce::RangedAudioParameter*> params;
        juce::StringArray labels;
        std::vector<float> values;
        bool on = false;
        bool tenBands = false;
        bool onBandsButton = false;
        int eqPos = 0;
        bool onPosButton = false;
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
        bool feito = false;   // o texto já vem na língua certa (tem partes que mudam): não se traduz ao pintar
    };

    // Um parâmetro no painel de um efeito, em tamanho de palco:
    //   número  - um fader grande: arrastar para cima e para baixo; duplo clique repõe o valor por omissão;
    //   lista   - um botão por opção;
    //   sim/não - um botão grande de ligar e desligar.
    class ParamCard : public Tile,
                      public juce::SettableTooltipClient   // a ajuda do botão, ao passar o rato (v0.34)
    {
    public:
        ParamCard (juce::RangedAudioParameter& p, juce::String name);
        const juce::String& getTitle() const { return title; }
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
        bool feito = false;   // o texto já vem na língua certa (as ações dos painéis): não se traduz ao pintar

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
        void mouseUp (const juce::MouseEvent&) override;

        // A ajuda (v0.34): o «?» do cabeçalho abre uma caixa com o texto do painel (ver Ajuda.h) e
        // o que faz cada botão; sem texto para esta chave, não há «?».
        void setAjuda (const juce::String& chave);
        void abreAjuda();
        void fechaAjuda();
        juce::Component* getCaixaAjuda() const { return caixaAjuda.get(); }
        juce::Rectangle<int> getAjudaArea() const { return ajudaArea; }
        juce::StringArray getParamIds() const;   // os parâmetros à vista (o de ligar incluído)
        // Um quadro a mais (por exemplo a curva do EQ paramétrico), no primeiro lugar livre da
        // grelha dos parâmetros; o seu refresh corre com o do painel.
        void setExtra (std::unique_ptr<juce::Component> c, std::function<void()> refreshExtra);
        juce::Component* getExtra() const { return extra.get(); }

    private:
        std::unique_ptr<juce::Component> extra;
        std::function<void()> extraRefresh;
        juce::String title;
        juce::Colour accent;
        std::vector<Action> actions;
        std::vector<std::unique_ptr<ActionTile>> actionTiles;
        ActionTile back { "VOLTAR" };
        std::unique_ptr<ParamCard> onCard;
        std::vector<std::unique_ptr<ParamCard>> cards;
        juce::Rectangle<int> titleArea, ajudaArea;
        juce::String ajudaChave;
        std::unique_ptr<juce::Component> caixaAjuda;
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

    // A lista dos modelos NAM de um canal, em ecrã inteiro (tocar no visor do modelo abre-a): a
    // procura filtra enquanto se escreve, as pastas à esquerda (Todos, Favoritos, Últimos usados e
    // cada pasta da biblioteca), os modelos à direita. Um toque carrega logo o modelo e a lista fica
    // aberta (para ouvir vários seguidos); duplo toque carrega e fecha; ★ junta ou tira dos
    // favoritos; ↑ ↓ andam (e carregam), Enter fecha. "MAIS OPÇÕES" abre a lista antiga (importar,
    // descarregar, cabine, calibrar).
    class NamPanel : public juce::Component,
                     private juce::KeyListener
    {
    public:
        NamPanel (BactoneProcessor&, juce::File pastaNam, int amp);
        std::function<void()> onClose;
        std::function<void (juce::Component*)> onMoreOptions;
        void refresh();   // o modelo do canal pode ter mudado por fora (setas, MIDI)
        void paint (juce::Graphics&) override;
        void resized() override;
        void visibilityChanged() override;

        // Para os testes (e para o teclado).
        void setSearch (const juce::String& texto);
        // 0 todos, 1 favoritos, 2 últimos, 3 limpo, 4 crunch, 5 distorcido, 6 "Pastas" (abre e
        // fecha as pastas), 7... as pastas
        void selectFolder (int index);
        juce::StringArray folderNames() const;
        biblioteca::Categoria rowCategory (int row) const;
        void setRowCategory (int row, biblioteca::Categoria);   // automatica: volta à adivinhada
        int categoryCount (biblioteca::Categoria) const;
        bool foldersOpen() const { return pastasAbertas; }
        int folderRows() { return pastasModel.getNumRows(); }
        int numRows() const { return (int) visiveis.size(); }
        juce::File rowFile (int row) const;
        void chooseRow (int row, bool fechar);
        void toggleFavourite (int row);
        bool isFavourite (const juce::File& f) const { return favoritos.contains (f); }

    private:
        struct Pastas : public juce::ListBoxModel
        {
            explicit Pastas (NamPanel& p) : panel (p) {}
            int getNumRows() override;
            void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override { panel.selectFolder (row); }
            NamPanel& panel;
        };
        struct Modelos : public juce::ListBoxModel
        {
            explicit Modelos (NamPanel& p) : panel (p) {}
            int getNumRows() override { return panel.numRows(); }
            void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override;
            void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { panel.chooseRow (row, true); }
            NamPanel& panel;
        };
        // O toque longo numa linha (ecrã tátil) abre o menu da categoria, como o clique direito.
        struct ToqueLongo : public juce::MouseListener, private juce::Timer
        {
            explicit ToqueLongo (NamPanel& p) : panel (p) {}
            void mouseDown (const juce::MouseEvent&) override;
            void mouseDrag (const juce::MouseEvent&) override;
            void mouseUp (const juce::MouseEvent&) override { stopTimer(); }
            void timerCallback() override;
            NamPanel& panel;
            juce::Point<int> onde;   // na lista
        };
        void categoryMenu (int row);

        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        void filtra();
        void fecha();

        BactoneProcessor& proc;
        juce::File pasta;
        int amp;
        juce::File inicial;                       // o modelo quando abriu (para os últimos usados)
        std::vector<biblioteca::Modelo> modelos;  // pela ordem da lista do amp
        std::vector<juce::StringArray> pastas;    // cada pasta (e subpasta) da biblioteca
        juce::Array<juce::File> favoritos, recentes;
        int pastaEscolhida = 0;
        bool pastasAbertas = false;               // as pastas, por baixo das categorias, recolhidas
        ToqueLongo toqueLongo { *this };
        std::vector<int> visiveis;                // índices de 'modelos' que passam o filtro
        Pastas pastasModel { *this };
        Modelos modelosModel { *this };
        juce::ListBox pastasList { "Pastas", &pastasModel }, modelosList { "Modelos", &modelosModel };
        juce::TextEditor procura;
        ActionTile back { "VOLTAR" }, mais { juce::String::fromUTF8 ("MAIS OPÇÕES") }, semModelo { "SEM MODELO" };
        juce::Rectangle<int> titleArea, countArea;
        juce::File mostrado;                      // o modelo do canal na última pintura
    };

    // "0.23 · 28/11/2026 · 2d16300": a versão, o dia em que se compilou e o commit (no cabeçalho
    // do Palco, ao lado do logótipo, para se saber qual está mesmo a correr).
    juce::String versaoDoPrograma();

    class StageView : public juce::Component,
                      public juce::FileDragAndDropTarget
    {
    public:
        StageView (BactoneProcessor&, std::function<void (const juce::String&, juce::Component*)> midiMenu);
        ~StageView() override;

        // Abre o painel de um efeito (o nome do mosaico: "DELAY", "CRUNCH", "TAP"...) ou, com
        // "SETLIST", o da setlist. Público para os testes.
        void openPanel (const juce::String& key);
        bool eqTenBands() const;
        void syncEqBands();
        bool eqTen = false;   // o modo que o mosaico do EQ mostra
        float gateLearnedDb = std::numeric_limits<float>::quiet_NaN();   // o último ruído medido (dBFS)
        int gateLearnedHum = 0;                                            // e o zumbido que se achou (0, 50 ou 60 Hz)
        void closePanel();
        bool isPanelOpen() const { return panel != nullptr || setlistPanel != nullptr || namPanel != nullptr; }
        // A lista dos modelos NAM do canal 'amp' em ecrã inteiro (o que o visor do modelo abre).
        void openNamPanel (int amp);
        NamPanel* getNamPanel() const { return namPanel.get(); }
        void setTunerOpen (bool aberto) { tunerAberto = aberto; }   // o ecrã inteiro do afinador (o AJUSTAR)
        bool isTunerOpen() const { return tunerAberto; }

        std::function<void()> onRecord, onSaveAs;
        EffectPanel* getPanel() { return panel.get(); }   // para os testes
        TunerOverlay& getTunerOverlay() { return tunerOverlay; }   // para os testes
        // As chaves de todos os painéis AJUSTAR (os canais do amp, os pedais, o EQ, o Tap, o afinador
        // e o MIDI): para o teste da ajuda.
        juce::StringArray getPanelKeys() const;
        AmpCombo* getAmpCombo() { return combo.get(); }   // para os testes
        OctaverTile* getOctaverTile() { return octaverTile; }   // para os testes
        EqTile* getEqTile() { return eq.get(); }                // para os testes
        float alturaDoNome (const juce::String& pedal);         // o tamanho da letra do nome de um pedal (0: o que couber); para os testes
        // O botão "Placa de som" no cabeçalho, ao lado do "Editar": abre as definições de áudio
        // (placa, entrada, saídas, tamanho do bloco). Só existe no programa: o editor dá-lhe a ação
        // quando o Tonedraw corre sozinho; no plugin é o programa de gravação que trata da placa.
        void setAudioSettingsAction (std::function<void()> action);
        // No programa: procura uma versão mais nova no site; se houver, o cabeçalho mostra o botão
        // "Versão nova", que abre o tonedraw.com.
        atualizacao::Verifica verificaVersao;
        juce::Button& getUpdateButton() { return updateButton; }   // para os testes
        void mostraVersaoNova (bool ha);
        // O clique em «Versão nova»: com instalaAtualizacao (só no programa, no Windows, e com o
        // sha256 publicado) abre a janela que descarrega e instala; senão abre o site.
        // instalaAtualizacao lança o script e fecha o programa (o editor dá-a; ver Atualizar.h).
        std::function<juce::Result (const atualizacao::Publicada&, const juce::File& pastaNova)> instalaAtualizacao;
        std::function<void()> abreSite = [] { juce::URL (atualizacao::pagina).launchInDefaultBrowser(); };
        void abreAtualizacao();
        atualizacao::Janela* getJanelaAtualizar() { return janelaAtualizar.get(); }   // para os testes
        void fechaAtualizacao();
        // Ao arrancar o programa: o que o script da atualização deixou (avisa se o VST3 não foi).
        void mostraResultadoDaAtualizacao (const juce::File& ficheiro);
        // No programa: a latência da placa (entrada + saída, em amostras), para o cabeçalho.
        std::function<int()> deviceLatency;
        // "CPU 12 % · 48 kHz · 128 · 7,2 ms": o que o cabeçalho diz do áudio (para os testes).
        const juce::String& getAudioStats() const { return audioStats; }
        juce::Rectangle<int> getCpuArea() const { return cpuArea; }   // para os testes
        juce::Rectangle<int> getInputArea() const { return inputArea; }
        juce::Button& getAudioButton() { return audioButton; }   // para os testes
        // "Ligar a guitarra" (v0.29, só no programa): a lista da primeira vez. O editor dá o estado
        // da placa; sem ele (no plugin) a lista não existe.
        std::function<PrimeiraVez::Placa()> estadoDaPlaca;
        void setChecklistFile (const juce::File& f) { ficheiroPrimeiraVez = f; }
        void openChecklist();
        void closeChecklist (bool naoMostrarMais);
        PrimeiraVez* getChecklist() { return primeiraVez.get(); }
        juce::Button& getChecklistButton() { return guiaButton; }   // para os testes
        // Abre a lista sozinha: na primeira vez, sem placa, ou com a entrada em silêncio uns
        // segundos (o refresh chama isto; os testes também). Não abre se disseram "Não mostrar".
        void verificaPrimeiraVez (double segundosDesdeOArranque);
        // Uma tecla do Octaver (ver OctaverTile::Key) carregada ou largada: o rato ou os testes.
        void octaverKey (int key, bool pressedNow);
        // As teclas 4, 5 e 6 do teclado tocam as do Octaver (abaixo, corte, acima). O handleKey vê
        // o carregar; isto vê o largar (o keyStateChanged e o relógio da janela chamam-no, com uma
        // função que diz se uma tecla ainda está em baixo).
        void checkHeldKeys (const std::function<bool (int keyCode)>& isDown);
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
        // A lista do amp: sem modelo, os favoritos e os últimos usados, procurar, juntar ou tirar o
        // modelo atual dos favoritos, e a árvore da biblioteca.
        Menu ampMenu (int amp);
        // Os modelos da biblioteca com todas as palavras de 'texto' (ver biblioteca::procura).
        Menu searchMenu (int amp, const juce::String& texto);
        void showSearch (int amp);   // a caixa para escrever e depois a lista do searchMenu
        // Passa o canal 'amp' para o modelo anterior (-1) ou seguinte (1) da biblioteca, pela ordem
        // da lista (as pastas e, dentro de cada uma, pelo nome); no fim volta ao princípio. Sem
        // modelo, começa no primeiro (ou no último). Um ficheiro que não carrega salta-se.
        // Devolve false se não há modelos.
        bool stepNamModel (int amp, int dir);
        // O primeiro modelo da pasta anterior (-1) ou seguinte (1), com volta. False se só há uma pasta.
        bool stepNamFolder (int amp, int dir);
        // O favorito anterior ou seguinte (pela ordem em que foram marcados), com volta. False sem favoritos.
        bool stepNamFavourite (int amp, int dir);
        void toggleNamFavourite (int amp);   // marca ou desmarca o modelo do canal
        bool swapNamPrevious (int amp);      // A/B: volta ao modelo que o canal tinha antes
        void namNavAction (int acao);        // um botão da barra (NamNav::Acao), no canal que está a tocar
        // A posição do modelo do canal na lista (1 a n) e n; 0 se não está na biblioteca.
        std::pair<int, int> namPosition (int amp) const;
        Menu cabMenu();
        Menu hiddenMenu();
        Menu themeMenu();
        Menu styleMenu();
        Menu colourMenu (const juce::String& id);
        void chooseNamFiles (int amp);
        void chooseIrFiles (int amp);   // a primeira IR escolhida fica nesse canal
        // Importa para a biblioteca; o primeiro modelo vai para o canal 'amp' e a primeira IR
        // para a cabine. Devolve os erros (vazio se correu tudo bem).
        juce::StringArray importFiles (const juce::StringArray& paths, int amp);
        // As pastas da biblioteca (por omissão, as de Documentos\Tonedraw; os testes usam outras).
        void setLibraryFolders (const juce::File& nam, const juce::File& ir) { namFolder = nam; irFolder = ir; navSujo = true; esqueceBiblioteca(); }
        // A lista dos modelos pela ordem do amp fica guardada uns segundos: andar com as setas numa
        // biblioteca grande não volta a percorrer o disco a cada toque. esqueceBiblioteca() obriga a
        // lê-la de novo (importou-se, abriu-se a lista, mudou a pasta).
        const std::vector<biblioteca::Modelo>& modelosDaBiblioteca() const;
        void esqueceBiblioteca() { bibliotecaLida = 0; }

        // As filas de pedais, como pedais a sério ligados por cabos: em frente (da guitarra ao INPUT
        // do amp) e no loop (do SEND ao RETURN). Cada fila só tem os pedais escolhidos; o × tira um
        // (e desliga-o) e o "+ PEDAL" junta um dos que faltam. Na disposição, um pedal tirado fica
        // escondido. 0 = em frente, 1 = no loop.
        Menu addPedalMenu (int cadeia);
        void removePedal (const juce::String& id);
        SmallButton* getAddPedalButton (int cadeia) { return addPedalButtons[(size_t) juce::jlimit (0, 1, cadeia)].get(); }
        SmallButton* getRemovePedalButton (const juce::String& id);   // nulo se o mosaico não está numa fila de pedais

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray& files, int x, int y) override;
        void fileDragMove (const juce::StringArray& files, int x, int y) override;
        void fileDragExit (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

        // Atalhos de teclado (como no RigPilot): 1-3 canais, Q-T os pedais em frente, A-G os do
        // loop, C V B o synth e o looper, Z Gate, X afinador, espaço Tap, setas a setlist, Esc
        // fecha. true se a tecla foi usada.
        bool handleKey (const juce::KeyPress&);
        static juce::juce_wchar teclaDe (const juce::String& mosaico);   // 0: sem tecla

        // Modo concerto: bloqueia o que se pode mexer sem querer e, na aplicação, ecrã inteiro.
        void setConcertMode (bool on);
        bool isConcertMode() const { return concert; }

        // Modo Editar: a disposição do Palco (ver Disposicao.h). No modo Editar os mosaicos não
        // tocam: arrastam-se, alargam-se, escondem-se e mudam de cor. Cada mudança fica gravada.
        void setEditMode (bool on);
        bool isEditMode() const { return editing; }
        const disposicao::Disposicao& getLayout() const { return layout; }
        void setLayoutFile (const juce::File&);   // lê e aplica (os testes usam outro ficheiro)
        bool moveTile (const juce::String& id, int row, int position, const juce::String& zona = {});   // também mostra um escondido
        // A ordem do som dos pedais (v0.29): a ordem dos mosaicos de cada cadeia é a do som.
        // Mudar a ordem no Palco (arrastar, Editar, + PEDAL) manda-a ao processador; um preset
        // com outra ordem arruma os mosaicos (refresh).
        void enviaOrdemAoSom();
        bool trazOrdemDoSom();   // true se mudou algum mosaico
        juce::StringArray ordemNoPalco (int cadeia) const;   // os mosaicos à vista da cadeia, pela ordem
        juce::String zonaDoSom (const juce::String& id) const;   // a fila onde o pedal soa ("frente", "loop"...)
        void atualizaAvisosDosPedais();
        juce::String avisoDoPedal (const juce::String& id);   // a etiqueta do sítio (para os testes)
        // Arrastar um pedal fora do modo Editar (público para os testes): fase 0 começa, 1 anda, 2 larga.
        void arrastaPedal (const juce::String& id, juce::Point<int> p, int fase);
        juce::Rectangle<int> barraDoArrasto() const { return arrastoBarra; }
        bool hideTile (const juce::String& id);
        void setTileWidth (const juce::String& id, float width);
        void setRowHeight (int row, float height);
        void setTileColour (const juce::String& id, const juce::String& colourId);
        void setTheme (const juce::String& theme);
        void stepTheme (int passo);   // o tema anterior (-1) ou o seguinte (1), às voltas
        void setStyle (const juce::String& estilo);   // "classico", "cadeia" ou "pedaleira" (ver disposicao::estilos())
        // A língua do programa (no menu «Estilo»): guarda a escolha e volta a pintar tudo.
        void setLanguage (lingua::Lingua);
        static constexpr int idDaLingua = 9000;   // no styleMenu: idDaLingua + a língua
        static constexpr int idDaPoupanca = 9500; // no styleMenu: a poupança de CPU
        // A poupança de CPU (v0.34; no menu «Estilo»): guarda-a no Palco.json e passa-a ao processador.
        void setPoupanca (bool on);
        bool getPoupanca() const { return layout.poupanca; }
        // Com o CPU acima de 80 % muito tempo (20 s seguidos, contados de meio em meio segundo) e a
        // poupança desligada, sugere-a uma vez (fica no Palco.json). Devolve true quando sugere.
        // Público para os testes; onSugerePoupanca substitui a pergunta (nos testes).
        bool notaCarga (float carga);
        std::function<void()> onSugerePoupanca;
        static constexpr int idDoTema = 8000;     // no styleMenu: idDoTema + o tema
        static std::unique_ptr<juce::Drawable> amostraDoTema (const tema::Paleta&);
        bool isEmCadeia() const { return emCadeia; }         // para os testes: como ficou arrumado
        bool isEmPedaleira() const { return emPedaleira; }
        void resetLayout();
        juce::Rectangle<int> getTileBounds (const juce::String& id) const;   // vazio se escondido
        juce::LookAndFeel& getMenuLook() { return menuLook; }   // as listas com as cores do tema (também a do MIDI)

    private:
        friend class LayoutEditor;
        void toggle (const char* id);
        void setParam (const char* id, float realValue);
        PedalTile& addPedal (const char* name, const char* paramId, const char* title = nullptr);   // title: o que se lê (por omissão, o nome)
        void showPresetMenu();

        BactoneProcessor& proc;
        std::function<void (const juce::String&, juce::Component*)> midiMenu;
        std::unique_ptr<juce::Drawable> logo;
        juce::Image logoImage;

        std::unique_ptr<AmpCombo> combo;   // o amp e a coluna (o mosaico "AMP")

        // As filas de pedais (ver addPedalMenu): onde ficou cada coisa no último resized().
        struct Cadeia
        {
            juce::Rectangle<int> fonte;          // "GUITARRA" ou "DO SEND", no início da primeira fila
            juce::Rectangle<int> vazio;          // sem pedais: onde se escreve o aviso
            juce::Rectangle<int> primeiraFila;   // a primeira fila da zona (o cabo passa a meio dela)
        };
        std::array<Cadeia, 2> cadeias;
        std::array<std::unique_ptr<SmallButton>, 2> addPedalButtons;
        std::vector<std::pair<juce::String, std::unique_ptr<SmallButton>>> removePedalButtons;
        static constexpr int caboMargem = 26, fonteLargura = 84, addLargura = 100;
        // Num ecrã largo, o amp fica à esquerda e os pedais em frente e no loop à direita dele; os
        // cabos passam numa faixa por baixo. Cada uma das duas zonas de pedais tem o seu fundo.
        bool ladoALado = false;
        // Os outros estilos (ver disposicao::estilos()): numa só faixa pela ordem do som ("cadeia"),
        // ou o amp em cima dos pedais com o resto numa coluna à direita ("pedaleira").
        bool emCadeia = false, emPedaleira = false;
        juce::Rectangle<int> areaCabos;   // a zona por onde passam os cabos empilhados (gridArea, ou a coluna da pedaleira)
        juce::Rectangle<int> faixaCabos, colunaPedais;
        std::array<juce::Rectangle<int>, 2> fundoCadeia;
        // Cada cadeia tem 5 lugares; os que não têm pedal ficam livres (tracejados).
        static constexpr int lugaresPorCadeia = 4;   // os lugares de cada fila de pedais (em frente e no loop)
        int pedaisNaZona (const juce::String& zona) const;   // quantos pedais estão nas filas dessa zona
        std::vector<juce::Rectangle<int>> lugaresLivres;
        static int cadeiaDe (const juce::String& zona) { return zona == "frente" ? 0 : zona == "loop" ? 1 : -1; }
        void showAddPedalMenu (int cadeia);
        void paintCables (juce::Graphics&);
        std::unique_ptr<juce::FileChooser> chooser;
        juce::File namFolder = biblioteca::pastaNam(), irFolder = biblioteca::pastaIr();
        std::array<juce::File, 3> shownNam;            // o modelo de cada canal na última atualização
        std::array<juce::String, 3> shownNamName;      // e o nome dele (dos metadados)
        std::array<juce::String, 3> shownNamDetail;
        std::array<juce::String, 3> shownNamPos;
        mutable std::vector<biblioteca::Modelo> bibliotecaGuardada;
        mutable juce::uint32 bibliotecaLida = 0;   // quando se leu (ms; 0: por ler)
        bool navSujo = true;    // a barra de navegação tem de ser refeita (mudou o modelo, o canal, os favoritos)
        int navCanal = -1;
        juce::File navAnterior;       // "12/340": onde está na biblioteca    // e o que diz da captura (equipamento, som, autor)
        bool fileDragging = false;   // a arrastar ficheiros por cima da janela
        int dragAmp = -1;            // o canal debaixo do rato (o escolhido, se está em cima do amp; -1: nenhum)
        int ampAt (juce::Point<int> p) const;
        void updateAmpAndCab();      // o canal, o modelo, a IR e o aviso da cabine no amp desenhado
        void showErrors (const juce::StringArray& errors);
        std::vector<std::unique_ptr<PedalTile>> pedals;   // filas 1 e 2, e o Gate na 3
        PedalTile* gateTile = nullptr;
        OctaverTile* octaverTile = nullptr;
        juce::String ultimaProcura;   // o texto da última pesquisa de modelos (a caixa começa com ele)
        std::array<bool, 3> octaverKeyHeld {};   // as teclas 4, 5 e 6 em baixo
        std::array<bool, 3> octaverBefore {};   // cada tecla "Segurar": como estava antes de carregar
        PedalTile* overdriveTile = nullptr;
        PedalTile* tremoloTile = nullptr;
        PedalTile* phaserTile = nullptr;
        PedalTile* univibeTile = nullptr;
        PedalTile* paramEqTile = nullptr;
        PedalTile* autoWahTile = nullptr;   // v0.34
        PedalTile* pitchTile = nullptr;
        PedalTile* flangerTile = nullptr;
        PedalTile* slicerTile = nullptr;
        // O medidor de redução de ganho do compressor, no mosaico: sobe logo e desce devagar.
        juce::String compressorMeter();
        float compMeterDb = 0.0f;
        double compMeterT = 0.0;
        PedalTile* looperTile = nullptr;
        TapTile tap;
        TunerTile tunerTile;
        juce::StringArray chavesDosPedais;   // as chaves dos painéis dos pedais (addPedal)
        std::unique_ptr<OutputTile> output;
        std::unique_ptr<EqTile> eq;
        BarButton presetsButton { "Presets" }, abButton { "Som A" }, undoButton { "Desfazer" },
                  recordButton { "Gravar DI", true },
                  previousButton { juce::String::fromUTF8 ("‹") }, setlistButton { "Setlist" },
                  nextButton { juce::String::fromUTF8 ("›") };
        std::unique_ptr<SetlistPanel> setlistPanel;
        BarButton concertButton { "Live mode" };
        bool concert = false;
        double lastExitClick = 0.0;

        juce::Rectangle<int> header, modeLabel, statusArea, inputArea;
        juce::String statusText;
        float inputDb = -100.0f;   // medidor de entrada (no cabeçalho)
        int inputClipFrames = 0;
        int lastBeatCount = -1;
        std::unique_ptr<EffectPanel> panel;
        std::unique_ptr<NamPanel> namPanel;
        juce::String panelKey;   // o painel aberto (vazio: nenhum), para o refazer se mudar (ex.: as bandas do EQ)
        TunerOverlay tunerOverlay;
        bool tunerAberto = false;   // o ecrã inteiro do afinador (só pelo AJUSTAR)

        // Disposição e modo Editar.
        disposicao::Disposicao layout;
        juce::File layoutFile = disposicao::ficheiro();
        bool editing = false;
        std::unique_ptr<juce::Component> layoutEditor;   // por cima dos mosaicos, no modo Editar
        juce::String audioStats;          // a linha do áudio no cabeçalho, refeita duas vezes por segundo
        bool audioStatsAlert = false;     // CPU alto ou falhas novas: a vermelho
        int audioStatsTick = 0, audioEstouros = 0, audioAlertaAte = 0;
        int cargaAltaSeguida = 0;   // meios segundos seguidos com o CPU acima de 80 % (notaCarga)
        juce::Rectangle<int> statsArea;
        juce::Rectangle<int> cpuArea;     // o medidor do CPU, sempre à vista ao lado do de entrada
        float cpuPico = 0.0f;             // a carga do último meio segundo (0 a 1+)
        int cpuFalhas = 0;
        bool cpuPorBaixo = false;         // numa janela estreita: por baixo do de entrada, na mesma coluna
        BarButton updateButton { juce::String::fromUTF8 ("Versão nova ↓") };   // só aparece quando há uma
        std::unique_ptr<atualizacao::Janela> janelaAtualizar;
        BarButton audioButton { "Placa de som" };   // só no programa (ver setAudioSettingsAction)
        BarButton guiaButton { "Ligar a guitarra" };  // só no programa (com estadoDaPlaca)
        std::unique_ptr<PrimeiraVez> primeiraVez, primeiraVezFora;   // a fechada espera pelo refresh para se apagar
        juce::File ficheiroPrimeiraVez;
        bool primeiraVezVista = false;             // já abriu sozinha nesta sessão
        double silencioDesde = -1.0;               // a entrada em silêncio desde (segundos)
        juce::uint32 arranque = juce::Time::getMillisecondCounter();
        std::function<void()> audioSettingsAction;
        BarButton styleButton { "Estilo" };   // no modo Editar: o estilo da disposição
        BarButton styleTopButton { "Estilo" };   // o mesmo, no cabeçalho (fora do Editar)
        BarButton temaAntes { juce::String::fromUTF8 ("‹") }, temaDepois { juce::String::fromUTF8 ("›") };   // o tema anterior / seguinte
        BarButton editButton { "Editar" }, hiddenButton { "Escondidos" }, themeButton { "Tema" },
                  resetButton { "Repor" }, doneButton { juce::String::fromUTF8 ("Concluído") };
        struct RowGeometry { juce::Rectangle<int> area; std::vector<std::pair<juce::String, juce::Rectangle<int>>> tiles; };
        std::vector<RowGeometry> geometry;   // onde ficou cada fila e cada mosaico (para o modo Editar)
        juce::Rectangle<int> gridArea;       // a zona dos mosaicos
        juce::Rectangle<int> newRowArea;     // no modo Editar: largar aqui faz uma fila nova
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> zoneTitles;   // o título de cada zona
        std::vector<juce::String> zoneIds;   // e o id dela (para o fundo das zonas nas propostas de ambiente)
        static constexpr int zoneTitleHeight = 16;
        juce::String appliedTheme;           // o tema das cores (o logótipo refaz-se quando muda)
        juce::Image texturaFundo;            // o ladrilho do fundo (temas com textura)
        juce::String texturaDe;              // e o tema de que é
        juce::String arrastoId;              // o pedal a ser arrastado (fora do modo Editar)
        int arrastoFila = -1, arrastoPos = 0;
        juce::String arrastoZona;            // a zona onde cai (v0.34: pode ser a outra fila de pedais)
        bool arrastoCheia = false;           // por cima da outra fila, cheia: não cai
        juce::Rectangle<int> arrastoBarra;   // onde fica, se se largar agora
        juce::Point<int> arrastoPonto;
        void arrumaLoop();                   // o delay e o reverb no fim do loop, por esta ordem
        juce::LookAndFeel_V4 menuLook;       // as listas com as cores do tema
        void garanteTema();                  // volta a pôr o tema desta janela, se outra o mudou
        static constexpr int gap = 10;
        Tile* tileFor (const juce::String& id) const;
        void applyLayout (bool save);        // cores, tema, mosaicos visíveis, posições; e grava
        void showMenu (Menu, juce::Component* target);   // target nulo: onde está o rato
        void showHiddenMenu();
        void showThemeMenu();
        void showStyleMenu();
        void showColourMenu (const juce::String& id, juce::Component* target);
    };
}
