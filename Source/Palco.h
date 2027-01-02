#pragma once

#include "VolumePatches.h"
#include "PluginProcessor.h"
#include "Disposicao.h"
#include "Registo.h"
#include "Atualizar.h"
#include "Beta.h"
#include "Lingua.h"
#include "PrimeiraVez.h"
#include "Coluna.h"
#include "PedalDesenhado.h"
#include "Biblioteca.h"
#include "PaginaYoutube.h"

// O Palco (v0.36, ecrã novo; ver docs/ui/ecra-novo): o único ecrã, fixo, de cima para baixo:
//   - o cabeçalho: o logótipo, a versão e o patch (‹ nome › e Gravar), o afinador, o Tap, o Output e
//     o botão Estilo;
//   - o amp e a coluna, lado a lado, ligados pelo cabo «SPEAKER OUT»;
//   - duas filas de pedais em pílulas, sem caixa: EM FRENTE e NO LOOP (com o LOOPER no fim). Um toque
//     liga e desliga; carregar 1 s abre as propriedades em baixo (a pílula escurece de cima a baixo);
//   - o painel de propriedades do pedal aberto;
//   - a barra de baixo: Opções, Gravar DI, Live mode.
// Clique direito num controlo (com o rato): o menu do MIDI learn.
namespace stage
{
    // (v1.05) O aspeto das listas do programa, para os menus que abrem de uma peça do Palco (o do botão direito, por exemplo):
    // sem isto saíam com o do JUCE.
    juce::LookAndFeel* aspetoDosMenus (juce::Component&);
    juce::String interruptor (bool ligado);   // o atalho de uma linha de menu que se liga e desliga (desenha-se um interruptor)
    bool poeCapturaOd (BactoneProcessor&, const juce::File&, juce::String& erro);

    // As cores do Palco: as do ambiente escolhido (aplicaAmbiente). Os nomes de antes (bg, surface,
    // fg...) continuam, para os painéis de ecrã inteiro; os novos (ac, tx...) são os da especificação.
    namespace colours
    {
        // Os da especificação (ver ambiente::Cores).
        inline juce::Colour fundo   { 0xff0b0e13 };   // o fundo da janela (bg)
        inline juce::Colour sup     { 0xff141922 };   // cartões e pílulas
        inline juce::Colour borda   { 0xff262c36 };
        inline juce::Colour borda2  { 0xff2c323c };
        inline juce::Colour fundo2  { 0xff0c1017 };   // os visores
        inline juce::Colour tx      { 0xffc9c4b8 };
        inline juce::Colour tx2     { 0xffece8e0 };
        inline juce::Colour mut     { 0xff8f8a80 };
        inline juce::Colour ac      { 0xffe0a530 };   // o destaque
        inline juce::Colour ac2     { 0xfff0a020 };
        inline juce::Colour ac3     { 0xfff0c870 };
        inline juce::Colour acf     { 0xff2b2210 };   // o fundo do destaque
        inline juce::Colour on      { 0xff34d07f };   // ligado
        inline juce::Colour trk     { 0xff1b2028 };   // trilhos e barras
        // v0.88 (Grafite): dois tons acima da superfície (o que está ligado ou escolhido) e a tira dos
        // pedais ligados (vermelha em todos os esquemas).
        inline juce::Colour up      { 0xff1e2226 };
        inline juce::Colour up2     { 0xff262b30 };
        inline juce::Colour tira    { 0xffe5383b };
        inline bool sombra = false;                   // os cartões com sombra (o Alumínio)
        inline int pedais = 1;                        // ambiente::Cores::pedais

        // Os de antes (painéis de ecrã inteiro, listas), tirados dos de cima.
        inline juce::Colour bg       { 0xff0b0e13 };
        inline juce::Colour surface  { 0xff141922 };
        inline juce::Colour surface2 { 0xff1b2028 };
        inline juce::Colour line     { 0xff262c36 };
        inline juce::Colour fg       { 0xffece8e0 };
        inline juce::Colour muted    { 0xff8f8a80 };
        inline juce::Colour meter    { 0xffc9c4b8 };
        inline juce::Colour texFundo { 0xffece8e0 };
        inline juce::Colour mutFundo { 0xff8f8a80 };
        // Fixas (as mesmas em todos os ambientes).
        inline juce::Colour clean    { 0xff1f6feb };
        inline juce::Colour crunch   { 0xffd4540a };
        inline juce::Colour lead     { 0xffd2283a };
        inline juce::Colour onInk    { 0xff0d1a12 };   // o texto por cima do verde de ligado
        inline juce::Colour ledOff   { 0xff4a1a1d };
        inline juce::Colour ledOn    { 0xffff2b2b };
        inline juce::Colour warn     { 0xffffd23f };
        inline juce::Colour frente   { 0xff6f9be8 };   // a etiqueta EM FRENTE

        // O ambiente das cores de cima. São globais: com duas janelas do plugin abertas, cada uma
        // volta a pôr o seu antes de pintar (StageView::garanteAmbiente).
        inline juce::String ambienteAtual;
    }

    // Os ambientes (v0.36): as cores de cada um, pela ordem de disposicao::ambientes().
    namespace ambiente
    {
        struct Cores
        {
            const char* id;
            juce::uint32 bg, sup, borda, borda2, fundo2, tx, tx2, mut, ac, ac2, ac3, acf, on, trk;
            bool sombra;
            // A cor dos mini pedais (v0.66): a de cada pedal; a de cada pedal apagada quando desligado
            // (o Carvão); ou cinzentos todos e a cor do destaque só nos ligados (o Monocromo).
            enum Pedais { proprias = 0, apagadas, soLigados, blocos, familia };   // blocos (v0.90, o Live mode D5): ligados cheios na cor da categoria
            // familia (v1.14, a alternativa B escolhida pelo utilizador): os ligados tingidos com a cor da família (a de corDaCategoria),
            // com a tira e o contorno nessa cor; o desenho é o de sempre.
            int pedais;
        };
        const std::vector<Cores>& todos();
        const Cores& de (const juce::String& id);   // um id que não existe: o Carvão
        double contraste (juce::Colour, juce::Colour);   // a razão da WCAG 2 (1 a 21)
    }

    // Muda as cores para as do ambiente.
    void aplicaAmbiente (const juce::String& id);
    bool ambienteClaro();   // o fundo é claro (o logótipo passa a escuro)
    // Uma cor que se leia (contraste >= 4,5) por cima deste fundo: escurecida ou clareada até lá.
    juce::Colour legivel (juce::Colour cor, juce::Colour fundo);

    // A cor do texto por cima de um fundo desta cor: escura nos fundos claros, branca nos escuros.
    juce::Colour inkFor (juce::Colour fill);

    // A letra: a Rajdhani (dentro do programa). 'px' é o tamanho em píxeis como nas folhas de
    // estilo (o "font-size"); peso 600, 700 ou 800 (o 800 é a Black).
    juce::Font letra (float px, int peso = 700);
    juce::Font display (float height);   // a dos títulos (800)
    juce::Font oswald (float height);    // a dos nomes dos pedais e do amp (v0.71)
    juce::Font mono (float height);      // a das etiquetas (700; já não é monoespaçada)
    juce::String upper (const juce::String&);   // maiúsculas, também com acentos
    juce::String misto (const juce::String&);   // v0.88: «LOW CUT» → «Low cut» (as siglas ficam)
    // Escreve 'text' com a maior letra de títulos que caiba em 'area' (até maxHeight).
    void drawFitted (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, float maxHeight,
                     juce::Justification = juce::Justification::centred);
    // v0.89 (Grafite nos ecrãs inteiros): as peças comuns das listas, do afinador e dos painéis.
    namespace grafite
    {
        // Escreve 'texto' com a Rajdhani (peso dado) na maior letra que caiba (até maxPx).
        void escreve (juce::Graphics&, const juce::String& texto, juce::Rectangle<float> area, float maxPx, int peso = 600,
                      juce::Justification = juce::Justification::centredLeft);
        // O título de um ecrã inteiro: como numa frase («Amp do Crunch»), texto claro, até 34 px.
        void titulo (juce::Graphics&, const juce::String& texto, juce::Rectangle<float> area);
        // Um botão: superfície com contorno; escolhido = cheio no azul do destaque.
        void botao (juce::Graphics&, juce::Rectangle<float> r, const juce::String& texto, bool escolhido,
                    bool carregado = false, bool apagado = false);
        // A linha escolhida de uma lista: fundo do destaque e um fio de 3 px à esquerda.
        void linhaEscolhida (juce::Graphics&, juce::Rectangle<float> r);
        // A cor do texto por cima do azul do destaque (escura).
        juce::Colour tintaNoDestaque();
    }
    // Os estilos de potenciómetro (v0.37): o clássico (o de antes) e os seis da especificação. Um para
    // o amp (e o Output) e outro para os pedais, escolhidos no menu Estilo (preferências do ecrã,
    // não do som; ver disposicao::Disposicao::potAmp).
    enum EstiloPot { estiloClassico = 0, estiloArco, estiloLed, estiloPlano, estiloPonteiro, estiloNeon, estiloMetal, estiloAparelho, numEstilosPot };
    inline int estiloPotAmp = estiloAparelho, estiloPotPedais = estiloAparelho;   // v0.88: o botão de aparelho (ou o anel com número)
    // Um botão rotativo como os da especificação, no estilo dado. 'textoDentro': o valor escrito no
    // disco (só o arco de valor e o neon o mostram; vazio: nada).
    void desenhaBotao (juce::Graphics&, juce::Rectangle<float> disco, float valor0a1, bool apagado = false,
                       int estilo = estiloClassico, const juce::String& textoDentro = {});
    inline bool estiloComNumero (int estilo) { return estilo == estiloArco || estilo == estiloNeon; }
    // «Ler ao longe» (v0.38, o aspeto de origem do amp e da coluna): uma faixa quase preta em todos
    // os ambientes, com o texto claro e a cor de destaque avivada, para ler com o portátil no chão.
    namespace longe
    {
        juce::Colour fundo();     // a faixa
        juce::Colour linha();     // o contorno e os separadores
        juce::Colour texto();     // o branco dos nomes e dos valores
        juce::Colour texto2();    // as etiquetas (cinzento claro)
        juce::Colour apagado();   // desligado / sem nada (cinzento que ainda se lê, >= 4,5)
        juce::Colour acento();    // o canal e os arcos (o destaque do ambiente avivado)
        juce::Colour verde();     // os altifalantes da coluna
        // A letra dos títulos estreitada (como uma letra de cartaz): o nome do canal.
        juce::Font titulo (float altura);
        // Um botão com contorno (os canais que não tocam, o AJUSTAR, «Ajustar ›» da coluna).
        void botao (juce::Graphics&, juce::Rectangle<float>, const juce::String& texto, juce::Font, bool carregado);
    }
    // O botão do amp em «ao longe»: o arco do valor na cor de destaque sobre um arco escuro, o disco
    // escuro e o ponteiro branco.
    void desenhaBotaoLonge (juce::Graphics&, juce::Rectangle<float> disco, float valor0a1, bool apagado = false);

    // Uma coluna desenhada (a grelha e os altifalantes: 1, 2 ou 4) dentro de 'quadro' (a 4x12 enche-o,
    // a 2x12 é mais larga do que alta). Sem IR, os altifalantes apagados; sem soar, mais escura.
    void desenhaColunaFisica (juce::Graphics&, juce::Rectangle<float> quadro, const coluna::Altifalantes&, bool temIr, bool soa);
    // Um botão de um amp com cara (v0.53): 1 cromado, 2 preto com ponteiro dourado; valor de 0 a 1.
    void desenhaBotaoCara (juce::Graphics&, juce::Rectangle<float> disco, float valor, int estilo, bool apagado);
    // (v0.84) Uma cor fixa escolhida para o Carvão, levantada num esquema mais claro (Alumínio).
    juce::Colour noTom (juce::Colour fixa);
    void desenhaInterruptorCara (juce::Graphics&, juce::Rectangle<float> caixa, bool cima, int estilo);
    // Um cartão: o fundo, o contorno e (no Alumínio) a sombra.
    void desenhaCartao (juce::Graphics&, juce::Rectangle<float>, float raio = 12.0f);
    // O «AJUSTAR ›» do canto dos cartões (devolve a área, para o toque).
    juce::Rectangle<float> desenhaAjustar (juce::Graphics&, juce::Point<float> canto, float escala = 1.0f, bool carregado = false);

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
        int tempoLongo = 500;       // ms do toque longo (1 s nas ferramentas do cabeçalho)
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
        virtual juce::Rectangle<int> adjustArea() const { return { 0, 0, 104, 34 }; }
        bool pressed = false, rightClick = false, longPressed = false, onAdjustLabel = false;
        bool arrastando = false;

    private:
        void timerCallback() override;
    };

    // Uma pílula de pedal (as filas do ecrã novo). Um toque liga e desliga; carregar 0,35 s abre o
    // pedal à esquerda sem ligar nem desligar (uma barra fina enche-se em cima durante esse tempo;
    // largar antes conta como toque). Com o rato e com o dedo; no toque longo não há menu
    // (o clique direito do rato abre o MIDI learn). Arrastar muda de lugar (onArrasta, do Tile).
    // O Looper não liga nem desliga: um toque abre-o (toqueAbre).
    class PedalPill : public Tile
    {
    public:
        PedalPill (juce::String id, juce::String nome) : pedal (std::move (id)), title (std::move (nome)) { longPress = false; }
        static constexpr int tempoLongo = 350;    // ms (era 1 s até à v0.50: demorava)
        const juce::String& getId() const { return pedal; }
        const juce::String& getTitle() const { return title; }
        void set (bool ligado, bool aberto);
        bool isOn() const { return on; }
        bool isOpen() const { return open; }
        bool toqueAbre = false;   // o Looper e a Coluna: um toque abre (sem ligar nem desligar)
        bool nomeNaLingua = false;   // a Coluna: o nome na língua da interface (os pedais têm nome próprio)
        juce::String nomeMostrado() const;
        // (v1.08, pedido do utilizador) O pedal NAM: o nome do pedal em cima, ao lado do ícone, e em baixo o do modelo
        // (esbatido quando não há nenhum). Vazio nos outros pedais.
        void setModelo (const juce::String& nome, bool semNenhum);
        const juce::String& getModelo() const { return modelo; }
        bool mais = false;        // o «+» tracejado do fim da fila
        float letraPx = 15.0f;    // o tamanho da letra (a fila acerta-o para caber)
        float larguraNatural (float px) const;   // a largura para o nome numa letra deste tamanho
        float progresso() const;   // 0 a 1: quanto do toque longo já passou (0 sem toque)
        // v0.53 (a proposta B aprovada): cada pílula é um mini pedal visto de frente, escuro, com a
        // faixa da cor do pedal, o LED, o nome e o pé; mais estreito do que o lugar (mais separados).
        static juce::Colour corDe (const juce::String& id);
        static juce::Colour corDaCategoria (const juce::String& id);   // v0.90: a do Live mode (por família)
        // (v0.67, o R1) O nome do modelo, por baixo do nome na faixa («Panic Attack»); vazio se não há.
        static juce::String marcaDe (const juce::String& id);
        // Os dois botões pequenos da cara (0 a 1; -1: não há); o Palco põe-nos a cada refresh.
        void setBotoes (float a, float b);
        juce::Rectangle<float> caixa() const;   // o mini pedal dentro do componente
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;   // só o contorno do MIDI learn
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        struct Relogio : public juce::Timer
        {
            explicit Relogio (PedalPill& p) : pill (p) {}
            void timerCallback() override;
            PedalPill& pill;
        } relogio { *this };
        juce::String pedal, title, modelo;
        bool semModelo = false;
        void pintaNomes (juce::Graphics&, juce::Rectangle<float> emCima, juce::Rectangle<float> emBaixo, float pxCima, float pxBaixo, juce::Colour, juce::Justification);
        bool on = false, open = false;
        std::array<float, 2> botoes { -1.0f, -1.0f };
        double desde = -1.0;   // quando começou o toque (ms; -1: sem toque)
        void cancela();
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
        bool longe = false;    // «ao longe»: sem fundo, o nome branco entre ‹ e › encostadas às bordas
        float letraMax = 16.0f;   // a letra maior do nome no visor
        // O visor de um amp com cara (v0.53): fundo escuro, o nome do canal grande e a
        // brilhar na cor do visor (caraCor) e, por baixo, «‹ caraSub ›». Transparente: não desenha nada.
        juce::Colour caraCor { 0x00000000 };
        juce::String caraNome, caraSub;
        juce::String rotulo = juce::String::fromUTF8 ("AMP · MODELO NAM");   // a linha pequena de cima (o pedal NAM tem outra)
        bool temCara() const { return ! caraCor.isTransparent(); }
        float letraCaraNome() const;   // a altura da letra do nome do canal (encolhe para caber)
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

    // Um botão rotativo (no amp e nas propriedades dos pedais): arrastar para cima e para baixo ou a
    // roda do rato mexem nele, duplo clique repõe o valor por omissão, clique direito abre o MIDI
    // learn. Numa lista anda pelas opções (o valor é o nome da opção); num sim/não um toque troca.
    // Carregar 1 s sem mexer chama onAdjust (o GATE do amp abre as propriedades do gate).
    class AmpKnob : public juce::Component,
                    public juce::SettableTooltipClient,
                    private juce::Timer
    {
    public:
        AmpKnob (juce::RangedAudioParameter& p, juce::String label);
        std::function<void (const juce::String&, juce::Component*)> onRightClick;
        std::function<void()> onChange;       // rodou (com o rato, a roda ou o duplo clique)
        std::function<void()> onAdjust;       // carregou 1 s sem mexer
        bool locked = false;                  // modo concerto: não se mexe sem querer
        bool apagado = false;                 // desligado: fica cinzento e diz "DESL."
        bool doAmp = false;                   // do amp (o estilo do amp); senão o dos pedais
        bool longe = false;                   // «ao longe»: o nome em cima, o disco com arco e o valor grande por baixo
        bool principal = false;               // v0.88: o Drive e o Master do amp (maiores; o nome e o valor mais fortes)
        bool aoFundo = false;                 // v0.88: o disco, o nome e o valor encostados ao fundo (botões de tamanhos diferentes na mesma linha)
        inline static bool modoFino = false;  // (v0.85) o «Modo fino» da gaveta do EQ: os faders andam 4 vezes menos
        bool fader = false;                   // (v0.85) fader de consola (as bandas do EQ): sensível, arrastar a altura toda = meia escala
        juce::Rectangle<float> calha() const; // (fader) o curso da tampa
        // Num amp com cara (v0.53): 1 botão cromado, 2 preto com ponteiro dourado (0: sem cara). O nome
        // por cima e o valor por baixo na cor da placa (caraTexto).
        int cara = 0;
        juce::Colour caraTexto;
        bool learning = false, learned = false;
        float diametroMax = 80.0f;            // o disco, no máximo (o resto é o nome e o valor)
        float letraNome = 15.0f, letraValor = 11.0f;   // px
        juce::String getParamId() const { return param.getParameterID(); }
        float getValor() const { return param.getValue(); }   // 0 a 1
        juce::RangedAudioParameter& getParam() const { return param; }
        const juce::String& getName() const { return name; }
        void refresh();                       // repinta se o valor mudou
        float diametro() const;
        juce::Rectangle<float> disco() const;
        bool nomeCabe() const;   // o nome cabe na largura (em uma ou duas linhas, com pelo menos 9,5 px)
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        struct Nome { float px = 0.0f; juce::StringArray linhas; };
        Nome nomeArrumado() const;
        float folga() const;   // o espaço entre o disco e o nome
        void timerCallback() override;
        juce::RangedAudioParameter& param;
        bool interruptor = false;
        juce::String name;
        float shown = -1.0f, dragStart = 0.0f;
        bool dragging = false, mexeu = false;
    };

    // O cartão do amp (ecrã novo): «AJUSTAR ›» no canto (abre o painel do canal), os canais CLEAN ·
    // CRUNCH · LEAD em pílulas no topo, o visor do modelo NAM do canal (‹ nome ›; um toque abre a
    // lista) e seis botões: GATE, DRIVE, BASS, MID, TREBLE e MASTER.
    class AmpCombo : public Tile
    {
    public:
        explicit AmpCombo (BactoneProcessor&);
        juce::Rectangle<int> adjustArea() const override { return {}; }   // o AJUSTAR desenha-o o cartão
        std::function<void (int)> onChannel;        // escolheu um canal
        ChipButton modelChip;                       // o visor
        std::array<std::unique_ptr<AmpKnob>, 5> knobs;   // Drive, Bass, Mid, Treble, Master
        std::unique_ptr<AmpKnob> gateKnob;               // o limiar do gate (no mínimo, desligado)
        void set (int activeChannel);
        int getChannel() const { return active; }
        int channelAt (juce::Point<float>) const;   // 0 a 2 um canal; -1 nada
        juce::Rectangle<float> channelArea (int canal) const { return canais[(size_t) juce::jlimit (0, 2, canal)]; }
        juce::Rectangle<float> ajustarArea() const { return ajustar; }
        float escala() const;   // 1 no tamanho da especificação (900 x 320)
        // «Ler ao longe» (v0.38): à esquerda os dois canais que não tocam (pequenos, com contorno), o
        // nome do que toca enorme e o modelo NAM entre ‹ e ›; ao meio os seis botões grandes.
        void setLonge (bool);
        bool isLonge() const { return longe; }
        // A cara do amp (v0.53): com um modelo no canal, o cartão é uma cabeça de amplificador (tolex, cantos,
        // placa de metal com os botões e um visor), uma para cada canal: 0 Clean (tolex creme, placa
        // prateada, visor azul), 1 Crunch (tolex escuro gasto, cantos de cobre, placa champanhe, visor
        // laranja), 2 Lead (tudo preto, letras douradas, visor vermelho). -1: sem cara (o NAM).
        // sub é o que vai por baixo do nome no visor (o nome do modelo NAM).
        void setCara (int tema, const juce::String& sub);
        int getCara() const { return cara; }
        float escalaC1 = 1.0f;   // (v0.82) a escala da cara C1, feita no arrumaCara
        juce::Rectangle<float> placaArea() const { return placa; }
        juce::Rectangle<float> nomeDoCanalArea() const { return cara >= 0 ? visor : longe ? canais[(size_t) active] : juce::Rectangle<float>(); }
        float letraDoCanal() const;   // a altura da letra do nome do canal (encolhe para caber)
        // O que não cabe ou sai do cartão (vazio: tudo bem). Para os testes dos tamanhos.
        juce::StringArray cortados() const;
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        int active = 0, downOn = -1;
        bool longe = false;
        float esquerda = 0.0f;   // «ao longe»: onde acaba a zona da esquerda (o separador)
        std::array<juce::Rectangle<float>, 3> canais;
        juce::Rectangle<float> visor, ajustar;
        int cara = -1;
        juce::String caraSub;
        juce::Rectangle<float> placa, joia;
        juce::Image fundoCara;   // o tolex, os cantos e a placa (só mudam com o tamanho e o canal)
        int fundoCaraDe = -1;
        void arrumaCara();
        void pintaCara (juce::Graphics&);
        float escalaCara() const;
        void arrumaLonge();
        void pintaLonge (juce::Graphics&);
        juce::Font letraDosCanais() const;
        juce::Rectangle<float> ajustarLonge() const;
    };

    // (v0.72) Um seletor (os modos do Overdrive, do Tremolo, do Delay, do Reverb...). Até à v0.81 era um
    // botão rotativo; desde a v0.82 é um interruptor segmentado: as posições numa barra, a escolhida acesa.
    // botaoArea() = a barra; nomeArea(i) = o segmento i. Tocar num segmento escolhe-o.
    class SeletorRotativo : public juce::Component
    {
    public:
        juce::StringArray nomes;
        int escolhido = 0;
        float k = 1.0f;
        std::function<void (int)> onEscolhe;
        // (v0.91) Opcional: os nomes em grupos, cada um a começar numa fila, com o título à esquerda
        // (o modo do Overdrive: «Overdrive» e «Distorção»). Os índices são os de 'nomes'.
        struct Grupo { juce::String titulo; std::vector<int> itens; };
        std::vector<Grupo> grupos;
        std::vector<int> ordem;   // (v1.10) opcional: os índices pela ordem de se mostrarem (as divisões do andamento)
        juce::String rotulo;   // (v1.06) num menu: o nome dele, por cima do escolhido (vazio: o do grupo)
        juce::Rectangle<float> botaoArea() const;
        juce::Rectangle<float> nomeArea (int i) const;
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
    private:
        juce::Font fonte() const;
        int colunas() const;
        int filasCom (int cols) const;      // quantas filas com os grupos (ou sem eles)
        float larguraTitulos() const;       // a coluna dos títulos dos grupos (0 sem grupos)
    };

    // (v0.76) O sequenciador do arpejador: 16 passos numa faixa. Cada passo é uma barra: média
    // (nota), alta (acento), colada à de antes (ligada) ou só um traço (pausa). Tocar num passo passa
    // ao tipo seguinte; o botão direito volta a «nota». Os passos para lá do comprimento ficam
    // esbatidos (tocar num deles estica o comprimento até lá). O passo que está a soar tem contorno.
    class PassosArpejo : public juce::Component,
                         public juce::SettableTooltipClient
    {
    public:
        explicit PassosArpejo (BactoneProcessor&);
        float k = 1.0f;
        bool locked = false;
        void refresh();                       // repinta se os passos ou o passo a soar mudaram
        juce::Rectangle<float> caixa (int i) const;
        int passoEm (juce::Point<float>) const;   // -1 fora
        int tipo (int i) const;               // 0 nota, 1 acento, 2 ligada, 3 pausa, 4/5 ratchet x2/x3, 6 talvez
        int efetivo (int i) const;            // (v0.85) como soa, com o euclidiano
        int euHits() const;
        int euRodar() const;
        int comprimento() const;              // 1 a 16
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
    private:
        void poe (const juce::String& pid, int valor);
        BactoneProcessor& proc;
        std::array<int, 16> vistos {};
        int compVisto = -1, atualVisto = -2, euVisto = -1;
    };

    // (v1.23) O padrão do Slicer, passo a passo: barras cheias, a meio, baixas ou só um traço (mudo). Mostra também os padrões feitos;
    // tocar num passo copia o que lá está para «Meu padrão» e muda-o. Botão direito: mudo.
    class PassosSlicer : public juce::Component,
                         public juce::SettableTooltipClient
    {
    public:
        explicit PassosSlicer (BactoneProcessor&);
        float k = 1.0f;
        bool locked = false;
        void refresh();
        int volume (int i) const;             // 0 cheio, 1 meio, 2 baixo, 3 mudo
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
    private:
        juce::Rectangle<float> caixa (int i) const;
        BactoneProcessor& proc;
        int visto = -1, atualVisto = -2;
    };

    // (v1.23) O filtro do Auto-wah a mexer-se: uma barra do fechado ao aberto, com a marca da palhetada mais forte. Diz se a Sensibilidade
    // está certa sem ser preciso perceber de filtros: a tocar com força, a marca deve chegar à zona clara.
    class BarraWah : public juce::Component,
                     public juce::SettableTooltipClient
    {
    public:
        explicit BarraWah (BactoneProcessor&);
        float k = 1.0f;
        void refresh();
        void paint (juce::Graphics&) override;
    private:
        BactoneProcessor& proc;
        float agora = -1.0f, marca = 0.0f;
        juce::uint32 marcaDesde = 0;
    };

    // (v1.23) O EQ paramétrico ao vivo: o som a mexer por trás, a curva por cima e seis pontos que se arrastam (para os lados a frequência,
    // para cima e para baixo o ganho; a roda muda a largura; dois toques repõem).
    class CurvaViva : public juce::Component,
                      public juce::SettableTooltipClient
    {
    public:
        explicit CurvaViva (BactoneProcessor&);
        ~CurvaViva() override;
        float k = 1.0f;
        bool locked = false;
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void procuraAspereza();               // ouve uns segundos e põe o corte no segundo sino
        bool aProcurar() const { return procura; }
        juce::Point<float> pontoDe (int i) const;
    private:
        struct Ponto { const char *freq, *ganho, *q; };
        static const std::array<Ponto, 6>& pontos();
        fx::ParametricEq::Settings leitura() const;
        int qualPonto (juce::Point<float>) const;
        void escreve (const char* id, float valor);
        juce::Rectangle<float> area() const;
        float xDe (double hz) const;
        double hzDe (float x) const;
        float yDe (double db) const;
        BactoneProcessor& proc;
        fx::ParametricEq::Settings atual;
        fx::EspectroEq espectro;
        fx::AchaAspereza acha;
        std::array<float, fx::EspectroEq::bandas> visto {}, novo {};
        std::array<float, 2> atua {};
        std::vector<float> som;
        juce::uint32 lido = 0, ultimaProcura = 0;
        juce::String recado;
        juce::uint32 recadoAte = 0;
        int pegado = -1, porCima = -1;
        bool ligado = false, procura = false;
    };

    // Uma pílula pequena de texto (as vozes, «Tirar da cadeia», LIGADO/DESLIGADO, as bandas do EQ).
    class PilulaTexto : public juce::Component
    {
    public:
        PilulaTexto (juce::String t = {}) : texto (std::move (t)) {}
        std::function<void()> onClick;
        juce::String texto;
        bool escolhida = false;   // contorno de 2 px da cor de destaque, texto claro do destaque
        bool ligada = false;      // o LIGADO: fundo verde, LED aceso
        bool comLed = false;      // com o LED à esquerda (o LIGADO / DESLIGADO)
        bool fraca = false;       // texto fraco e sem fundo («Tirar da cadeia»)
        bool nome = false;        // um nome de voz ou de parâmetro: na língua dos nomes (lingua::N)
        bool traduzido = false;   // o texto já vem na língua certa: não se traduz
        bool soToque = false;     // não se pinta: só a zona de toque (os pisadores da coluna, v0.59)
        bool botao = false;       // (v0.72) um botão a sério (cantos pequenos, LED aceso quando escolhida): o HOLD
        float px = 13.0f;
        int peso = 700;
        bool estaCarregada() const { return carregada; }
        int larguraPara() const;
        juce::String mostrado() const;   // o texto como se pinta (traduzido)
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override
        {
            carregada = true;
            repaint();
            if (soToque && getParentComponent() != nullptr)
                getParentComponent()->repaint (getBounds());
        }
        void mouseUp (const juce::MouseEvent&) override;

    private:
        bool carregada = false;
    };

    // O cartão da coluna (a IR), ao lado do amp, com todas as definições da coluna (v0.51; antes um
    // toque abria-as no painel de baixo): em cima «COLUNA» e o LIGADO/DESLIGADO; o desenho da coluna
    // (os altifalantes da IR: 1, 2 ou 4) ou, ao longe, os altifalantes em letras grandes; a IR do
    // canal que está a tocar (e, no clássico, as dos outros dois); e os botões Escolher IR, Importar IR
    // e Sem IR. Um toque no resto do cartão abre a lista das IR.
    class CabCard : public Tile
    {
    public:
        CabCard();
        juce::Rectangle<int> adjustArea() const override { return {}; }   // sem AJUSTAR: está tudo no cartão
        std::function<void()> onLigar, onEscolherIr, onImportarIr, onSemIr;
        // A IR de cada canal (o nome, ou o que lhe acontece), o canal que toca, se soa (cabine ligada,
        // com modelo, sem cabine no modelo), se a cabine está ligada e o aviso (vazio: nenhum).
        void set (const std::array<juce::String, 3>& irs, int canal, bool soa, bool cabineLigada, const juce::String& aviso);
        juce::Rectangle<float> nomesArea() const;
        juce::Rectangle<float> desenhoArea() const;
        const juce::String& getAviso() const { return aviso; }
        // Os altifalantes da IR do canal que toca (v0.37; ver Coluna.h) e se há IR (sem IR: vazia).
        void setAltifalantes (const coluna::Altifalantes&, bool temIr);
        const coluna::Altifalantes& getAltifalantes() const { return altifalantes; }
        juce::String etiquetaDaColuna() const;   // «4x12 · 4 altifalantes», «sem IR»...
        // «Ler ao longe» (v0.38): os altifalantes grandes («2×12») e o nome da IR, com os botões
        // por baixo, um por linha.
        void setLonge (bool);
        bool isLonge() const { return longe; }
        juce::String formatoGrande() const;   // «2×12», «IR» (sem pistas), «—» (sem IR)
        juce::StringArray cortados() const;   // o que não cabe (vazio: tudo bem)
        // Para os testes: o LIGADO e os botões (0 Escolher IR, 1 Importar IR, 2 Sem IR).
        PilulaTexto& getLigar() { return ligar; }
        PilulaTexto& getAcao (int i) { return acoes[(size_t) juce::jlimit (0, 2, i)]; }
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Partes
        {
            juce::Rectangle<float> etiqueta, ligar, desenho, grande, nome, texto, aviso;
            std::array<juce::Rectangle<float>, 3> botoes;
            float letraGrande = 0.0f, k = 1.0f;
            bool comEtiqueta = true, comGrande = true;   // ao longe, numa janela pequena, podem sair
        };
        Partes partes() const;
        void pintaLonge (juce::Graphics&, const Partes&);
        bool longe = false;
        coluna::Altifalantes altifalantes;
        bool temIr = true;
        std::array<juce::String, 3> nomes;
        int canal = 0;
        bool soa = true, ligada = true;
        juce::String aviso;
        PilulaTexto ligar;
        std::array<PilulaTexto, 3> acoes;
    };

    // O cabo «SPEAKER OUT» entre o amp e a coluna: as fichas e o cabo curvo da cor de destaque.
    // O painel da coluna (v0.53, a proposta 6D aprovada): abre-se com o pedal «Coluna» do fim da fila (v0.60; antes um botão do rodapé), no
    // lugar do pedal desenhado (à esquerda das filas). Em cima «CABINET» e o LIGADO/DESLIGADO (nos três
    // canais); as colunas dos três canais lado a lado (um toque escolhe o canal: não muda o que toca);
    // por baixo o canal escolhido, Escolher IR, Importar IR e Sem IR, e «A mesma coluna nos três
    // canais». Substitui o cartão da coluna ao lado do amp.
    class PainelColuna : public juce::Component
    {
    public:
        PainelColuna();
        enum Fonte { fonteIr = 0, fonteNenhuma = 2 };
        struct Canal
        {
            juce::String nome;       // a IR (sem extensão) ou «sem IR»
            juce::String detalhe;    // o que mais se diz («não se aplica»...)
            int fonte = fonteNenhuma;
            coluna::Altifalantes altifalantes;
            bool soa = true;         // soa mesmo (cabine ligada, com modelo que a precisa)
            juce::String posicao;    // a IR na biblioteca («2 de 5»; v0.56), vazio sem IR na lista
            bool operator== (const Canal& o) const
            {
                return nome == o.nome && detalhe == o.detalhe && fonte == o.fonte && soa == o.soa && altifalantes == o.altifalantes
                    && posicao == o.posicao;
            }
        };
        void set (const std::array<Canal, 3>&, int aTocar, int escolhido, bool ligada, bool mesma);
        int getEscolhido() const { return escolhido; }
        bool locked = false;   // o Live mode: só o LIGADO responde
        // (v1.23) A 2.ª página da gaveta, «Som»: o segundo microfone do canal escolhido e os seis botões da coluna.
        void criaBotoes (juce::AudioProcessorValueTreeState&);
        // (v1.29) Só o Corpo e os cortes, ou também o 2.º microfone, o Altifalante, a Sala e a Dobra.
        void setSimples (bool s);
        std::function<void (bool simples)> onSimples;
        PilulaTexto& getCompleto() { return completo; }
        void setSegunda (const juce::String& nome, bool tem);
        void refreshBotoes();
        void mostraPagina (int);
        int getPagina() const { return pagina; }
        std::function<void()> onEscolherSegunda, onTirarSegunda;
        std::function<void (int)> onPassoSegunda;
        std::vector<std::unique_ptr<AmpKnob>>& getKnobs() { return botoes; }
        PilulaTexto& getAba (int i) { return abas[(size_t) juce::jlimit (0, 1, i)]; }
        PilulaTexto& getSegunda (int i) { return segundaBotoes[(size_t) juce::jlimit (0, 3, i)]; }   // escolher, tirar, ‹, ›
        bool caixa = false;    // (22/12/2026) deitado na gaveta, no aspeto do Grafite (antes, a caixa ao lado das filas)

        std::function<void (int)> onEscolheCanal;
        std::function<void()> onLigar, onEscolherIr, onImportarIr, onSemIr, onMesma;
        // Os pisadores ‹ › (v0.56 à volta do nome; v0.59 em baixo, como num pedal): a IR anterior (-1) ou a
        // seguinte (+1) da biblioteca.
        std::function<void (int)> onPassoIr;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;

        // Para os testes: a área de cada canal, o LIGADO, as ações (0 Escolher IR, 1 Importar IR,
        // 2 Sem IR) e a caixa «A mesma coluna».
        juce::Rectangle<float> getCanalArea (int c) const { return cartoes[(size_t) juce::jlimit (0, 2, c)]; }
        PilulaTexto& getLigar() { return ligar; }
        PilulaTexto& getAcao (int i) { return acoes[(size_t) juce::jlimit (0, 2, i)]; }
        PilulaTexto& getMesma() { return mesmaBotao; }
        PilulaTexto& getSeparadas() { return separadasBotao; }
        PilulaTexto& getPassoIr (int dir) { return dir < 0 ? irAnterior : irSeguinte; }
        const Canal& getCanal (int c) const { return canais[(size_t) juce::jlimit (0, 2, c)]; }

    private:
        std::vector<std::unique_ptr<AmpKnob>> botoes;
        std::array<PilulaTexto, 2> abas;
        PilulaTexto completo;
        bool simples = false;
        std::array<PilulaTexto, 4> segundaBotoes;
        juce::Rectangle<float> segundaArea, segundaTexto;
        juce::String segundaNome;
        bool temSegunda = false;
        int pagina = 0;
        std::array<Canal, 3> canais;
        int aTocar = 0, escolhido = 0;
        bool ligada = true, mesma = false;
        PilulaTexto ligar, mesmaBotao, separadasBotao;
        void poeMesmaSeparadas (juce::Rectangle<float>, float gap);
        PilulaTexto irAnterior { juce::String::fromUTF8 ("‹ ANTERIOR") }, irSeguinte { juce::String::fromUTF8 ("SEGUINTE ›") };
        juce::Rectangle<float> nomeIrArea, visor;
        juce::Image pe;                // o footswitch dos pedais desenhados
        juce::Image metal;             // o metal escovado (feito uma vez por tamanho)
        std::array<PilulaTexto, 3> acoes;
        std::array<juce::Rectangle<float>, 3> cartoes;
        juce::Rectangle<float> titulo, escolhidoArea, dica;
        float k = 1.0f;
        bool deitado = false;   // (v0.72) na gaveta, mais largo do que alto
        void pintaResto (juce::Graphics&);
        void arrumaCaixa();
        void pintaCaixa (juce::Graphics&);
        juce::Rectangle<float> desenhoDoCartao (int c) const;
        juce::Rectangle<float> textoDoCartao (int c) const;
    };

    // O cartão da coluna em cima, ao lado do amp (22/12/2026, escolha do utilizador: a proposta 4 com a coluna
    // maior): a coluna desenhada à altura toda, o ON / OFF, o nome da IR do canal que toca e ‹ ›. Um toque no resto
    // abre a coluna na gaveta (o PainelColuna), e outro volta ao pedal.
    class CartaoColuna : public juce::Component
    {
    public:
        CartaoColuna();
        static int larguraPara (int altura, float kx);
        void set (const PainelColuna::Canal&, bool ligada, bool aberto);
        bool locked = false;   // o Live mode: só o ON / OFF responde
        std::function<void()> onLigar, onAbrir;
        std::function<void (int)> onPassoIr;
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        // Para os testes.
        PilulaTexto& getLigar() { return ligar; }
        PilulaTexto& getPassoIr (int dir) { return dir < 0 ? irAnterior : irSeguinte; }
        juce::Rectangle<float> getDesenho() const { return desenho; }
        const PainelColuna::Canal& getCanal() const { return canal; }
        bool estaAberto() const { return aberto; }

    private:
        PainelColuna::Canal canal;
        PilulaTexto ligar, irAnterior, irSeguinte;
        juce::Rectangle<float> desenho, cima, texto;
        float k = 1.0f;
        bool aberto = false, carregado = false;
    };

    // (v1.19) Uma unidade do outboard, à direita das filas dos pedais (escolha do utilizador: quatro pedais por fila e, no
    // espaço que sobra, duas unidades de rack em série): o nome da captura (um toque abre o menu), ‹ ›, o ON / OFF e os
    // botões Drive e Mistura. O ponteiro do medidor desenhado mostra quanto se empurra o aparelho (o Drive).
    class UnidadeOutboard : public juce::Component
    {
    public:
        UnidadeOutboard (int unidade, juce::RangedAudioParameter& drive, juce::RangedAudioParameter& mix);
        void set (const juce::String& nome, bool temCaptura, bool ligada);
        void refresh();        // os botões (e o ponteiro)
        bool locked = false;   // o Live mode: só o ON / OFF responde
        std::function<void()> onLigar, onMenu;
        std::function<void (int)> onPasso;
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        // Para os testes.
        PilulaTexto& getLigar() { return ligar; }
        PilulaTexto& getPasso (int dir) { return dir < 0 ? anterior : seguinte; }
        AmpKnob& getKnob (int i) { return *knobs[(size_t) juce::jlimit (0, 1, i)]; }
        const juce::String& getNome() const { return nome; }
        bool temCaptura() const { return tem; }
        juce::Rectangle<float> getZonaNome() const { return texto; }

    private:
        int unidade = 0;
        juce::String nome;
        bool tem = false, carregado = false;
        float ponteiro = 0.5f, k = 1.0f;
        PilulaTexto ligar, anterior, seguinte;
        std::array<std::unique_ptr<AmpKnob>, 2> knobs;
        juce::Rectangle<float> medidor, cima, texto;
    };

    // A faixa por baixo das filas com o painel da coluna aberto (v0.53): o canal escolhido e as ações
    // dele (Escolher IR, Importar IR, Sem IR) e copiar a coluna para os outros dois canais.
    class FaixaColuna : public juce::Component
    {
    public:
        FaixaColuna();
        void set (int canal, bool locked);
        std::function<void()> onEscolherIr, onImportarIr, onSemIr;
        std::function<void (int)> onCopiar;   // para que canal
        void paint (juce::Graphics&) override;
        void resized() override;
        // Para os testes: 0 Escolher IR, 1 Importar IR, 2 Sem IR, 3 e 4 Copiar para...
        PilulaTexto& getBotao (int i) { return botoes[(size_t) juce::jlimit (0, 4, i)]; }

    private:
        int canal = 0;
        std::array<PilulaTexto, 5> botoes;
        juce::Rectangle<float> etiqueta;
    };

    // (v0.73) A fila «My patches», por baixo da gaveta: 8 lugares (o número e o nome) e «＋ Gravar». Um toque
    // num lugar chama o patch; num lugar livre, ou em «＋ Gravar», grava o som de agora. Tocar e segurar (ou o
    // botão direito) abre o menu: mudar o nome, gravar por cima, apagar.
    class FilaPatches : public juce::Component
    {
    public:
        std::function<void (int)> onToque, onLongo;   // o lugar (0 a 7)
        std::function<void()> onGravar;
        // (v1.08) No quadrado do patch que toca: «Gravar» quando o som mudou (no Live mode só um ponto) e, depois de
        // gravar, «Desfazer» uns segundos.
        enum class Marca { nenhuma, ponto, gravar, desfazer };
        std::function<void()> onRegravar, onDesfazer;
        void set (const juce::StringArray& nomes, int atual);
        void setMarca (Marca);
        Marca getMarca() const { return marca; }
        int getAtual() const { return atual; }
        juce::Rectangle<float> marcaArea() const;
        juce::Rectangle<float> lugar (int i) const;
        juce::Rectangle<float> gravarArea() const;
        const juce::StringArray& getNomes() const { return nomes; }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
    private:
        juce::StringArray nomes;
        int atual = -1, carregado = -2;   // -1: o «＋ Gravar»; -3: a marca
        Marca marca = Marca::nenhuma;
        int sitioDe (juce::Point<float>) const;
    };

    // (v1.05) O aviso da placa de som, por cima de tudo: vermelho enquanto ela não volta, com «Escolher outra»;
    // verde uns segundos quando voltou.
    class AvisoPlaca : public juce::Component
    {
    public:
        AvisoPlaca();
        void set (bool voltou, const juce::String& nome);
        std::function<void()> onEscolher;
        PilulaTexto& getEscolher() { return escolher; }
        juce::String getTitulo() const, getTexto() const;
        juce::StringArray cortados() const;   // o que não cabe (para os testes)
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::Rectangle<float> zonaTexto() const;
        bool voltou = false;
        juce::String nome;
        PilulaTexto escolher { "Escolher outra" };
        float k = 1.0f;
    };

    class CaboSpeaker : public juce::Component
    {
    public:
        CaboSpeaker() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
    };

    // As ferramentas do cabeçalho.
    // O Tap: o BPM grande, com o contorno tracejado (pisca ao tempo). Um toque marca o tempo; carregar
    // 1 s abre as propriedades do tempo (o metrónomo).
    class TapTile : public Tile
    {
    public:
        TapTile() { tempoLongo = 1000; }
        void set (float bpmNow, bool beat);
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        juce::Rectangle<int> adjustArea() const override { return {}; }

    private:
        float bpm = 0.0f;
        bool flash = false;
    };

    // O afinador no cabeçalho: a nota grande, «AFINADOR · +2 cents» e a agulha. Um toque silencia a
    // saída (ou deixa-a soar); carregar 1 s abre o ecrã inteiro.
    class TunerTile : public Tile
    {
    public:
        TunerTile() { tempoLongo = 1000; }
        void set (bool silenciado, const tuner::Reading& r);
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        juce::Rectangle<int> adjustArea() const override { return {}; }

    private:
        // O que se vê (nota, cents arredondados, píxel do marcador, cor): só se repinta quando muda.
        std::array<int, 6> visto() const;

        bool on = false;
        tuner::Reading reading;
        float shownCents = 0.0f;
        int held = 0;
        std::array<int, 6> pintado {};
        bool jaPintado = false;
    };

    // O Output no cabeçalho, sem caixa: um botão rotativo, «OUTPUT», o valor em dB e as duas barras
    // do nível (esquerda e direita). Arrastar para cima e para baixo (ou a roda) muda o master.
    class OutputTile : public Tile
    {
    public:
        explicit OutputTile (juce::RangedAudioParameter& p) : param (p) { longPress = false; }
        void set (float dB);
        // Os picos do que sai (dBFS, esquerda e direita) e se o limitador atuou.
        void setMeter (float esquerdaDb, float direitaDb, bool limited);
        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::Rectangle<float> barraDoMedidor (int canal) const;   // a barra do nível (0 esquerda, 1 direita)
        int pixeisDoMedidor (int canal) const;                       // até onde vai o preenchimento

        juce::RangedAudioParameter& param;
        float value = 0.0f, dragStart = 0.0f;
        std::array<float, 2> meterDb { -100.0f, -100.0f };
        std::array<int, 2> meterPx { -1, -1 };   // o que está pintado: só se repinta a barra que mudou de píxel
        int clipFrames = 0;
        bool dragging = false;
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

    // Botão da barra de baixo e do cabeçalho (34 px de altura, contorno, cantos de 6 px).
    class BarButton : public juce::Button
    {
    public:
        explicit BarButton (const juce::String& text, bool alert = false) : juce::Button (text), red (alert) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        bool red;
        bool destaque = false;   // o contorno e o texto da cor de destaque (o Gravar do patch)
        bool primario = false;   // v0.88: cheio da cor de destaque, com o texto escuro («+ Gravar» do painel do lado)
        bool feito = false;      // o texto já vem na língua certa (tem partes que mudam): não se traduz ao pintar
        int larguraPara (float px = 13.0f) const;   // a largura que o texto pede
        float pxMax = 15.0f;     // a letra maior que usa
    };

    // (v0.85) O COMBO na barra de baixo: enquanto se carrega, liga os pedais do COMBO (o botão direito: o
    // MIDI learn). Fica aceso enquanto o COMBO está ligado (também pelo controlador).
    class BotaoCombo : public BarButton
    {
    public:
        BotaoCombo() : BarButton ("COMBO") {}
        std::function<void (bool)> onCarregar;
        std::function<void (juce::Component*)> onRightClick;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
            {
                if (onRightClick != nullptr)
                    onRightClick (this);
                return;
            }
            BarButton::mouseDown (e);
            if (onCarregar != nullptr)
                onCarregar (true);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
                return;
            BarButton::mouseUp (e);
            if (onCarregar != nullptr)
                onCarregar (false);
        }
    };

    // Um botão grande do Looper (v0.37, para tocar ao vivo): o ícone, o nome e o que faz agora. Age
    // logo ao carregar (o tempo do loop não espera pelo largar). Cor fixa por ação; aceso (cheio) no
    // estado dele (a gravar, a tocar...). Sem ação possível fica apagado e não responde.
    class BotaoLooper : public juce::Component
    {
    public:
        enum class Icone { gravar, tocar, parar, desfazer, apagar };
        BotaoLooper (juce::String t, juce::Colour c) : titulo (std::move (t)), cor (c) {}
        std::function<void()> onCarrega;
        std::function<void (juce::Component*)> onRightClick;   // o MIDI learn
        juce::String titulo, sub;   // em português (traduzem-se ao pintar)
        juce::Colour cor;
        Icone icone = Icone::gravar;
        bool aceso = false, ativo = true, learning = false, learned = false;
        float k = 1.0f;   // a escala do painel
        void set (Icone i, const juce::String& s, juce::Colour c, bool acesoAgora, bool ativoAgora);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        bool carregado = false;
    };

    // O botão do Looper no rodapé (v0.83, a L3.4; o utilizador: «um botãozito ali deixa-o ao esquecimento»):
    // largo, com contorno na cor de destaque: ▶ (● a gravar), LOOPER, a forma de onda pequena e o tempo.
    // Um toque abre a gaveta do Looper.
    class RodapeLooper : public juce::Component
    {
    public:
        std::function<void()> onClick;
        // O que mostra: o estado (loop::Looper::State), a posição e a duração (s) e os picos.
        void set (int estado, float pos, float dur, const std::array<float, 24>& picos, bool aberto);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool locked = false;

    private:
        int estado = 0;
        float pos = 0.0f, dur = 0.0f;
        bool aberto = false;
        std::array<float, 24> picos {};
    };

    // (v1.08) O misturador da backing track, na barra de baixo: o play, o nome, o volume da guitarra (o próprio Output, não outro) e o da
    // track. À vista onde há o separador YOUTUBE.
    class FaixaTrack : public juce::Component
    {
    public:
        FaixaTrack (juce::RangedAudioParameter& output, juce::RangedAudioParameter& trackVol) : faders { &output, &trackVol } {}
        std::function<void()> onPlay, onNome, onRepete, onVelocidade;          // o disco; o nome abre o separador; (v1.09) o A–B e a velocidade
        std::function<void (const juce::String&, juce::Component*)> onRightClick;   // o MIDI learn: «saida», «track_vol», «track_toca», «track_repete» ou «track_vel»
        void set (bool ha, bool toca, const juce::String& titulo);
        void setTempo (int repete, double a, double b, double pos, double dura, float velocidade);   // (v1.09)
        void refresh();                    // os valores dos dois volumes mudaram noutro sítio
        juce::String aprende;              // o que está a aprender o MIDI
        bool locked = false;               // no Live mode os volumes não mexem sem querer; o play sim
        juce::Rectangle<float> areaPlay() const, areaNome() const, areaFader (int qual) const;   // 0 a guitarra, 1 a track
        juce::Rectangle<float> areaRepete() const, areaVelocidade() const;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        struct Medidas { juce::Rectangle<float> play, nome, repete, velocidade, legenda[2], trilho[2], valor[2]; float k; };
        Medidas medidas() const;
        int faderEm (juce::Point<float>) const;
        juce::String idEm (juce::Point<float>) const;   // o parâmetro que está debaixo do rato
        void poe (int qual, float x);
        int repete = 0;
        float dePos = 0.0f, aPos = 0.0f, pos = 0.0f, velocidade = 100.0f;   // 0 a 1 na track; a velocidade em %
        std::array<juce::RangedAudioParameter*, 2> faders;
        std::array<float, 2> mostrado { -1.0f, -1.0f };
        bool ha = false, toca = false;
        juce::String titulo;
        int arrasta = -1;
    };

    // Um fader vertical do EQ gráfico (no painel de propriedades): o valor em dB em cima, a
    // frequência em baixo, a linha do 0 dB e o preenchimento do 0 até ao valor.
    class FaderEq : public juce::Component
    {
    public:
        FaderEq (juce::RangedAudioParameter& p, juce::String freq) : param (p), frequencia (std::move (freq)) {}
        std::function<void (const juce::String&, juce::Component*)> onRightClick;
        bool locked = false;
        juce::String getParamId() const { return param.getParameterID(); }
        juce::Rectangle<float> trilho() const;
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        juce::RangedAudioParameter& param;
        juce::String frequencia;
        float shown = -1.0f, dragStart = 0.0f;
        bool dragging = false;
    };

    // O painel de propriedades (em baixo): o pedal aberto. À esquerda o nome, «Tirar da cadeia», o
    // LIGADO / DESLIGADO, onde está e as vozes em pílulas; à direita os botões do pedal (os do painel
    // AJUSTAR), pequenos e espaçados por igual. O EQ tem faders (5 ou 10 bandas e FRENTE · LOOP ·
    // POST); a coluna tem as IR e a cabine; o Looper os botões de agora. «Todos os ajustes ›» no
    // canto abre o painel de ecrã inteiro (com a ajuda e as ações).
    class PainelPropriedades : public juce::Component
    {
    public:
        PainelPropriedades (BactoneProcessor&, std::function<void (const juce::String&, juce::Component*)> midiMenu);
        void mostra (const juce::String& id);       // "DELAY", "LOOPER", "EQ", "GATE", "TAP"...
        const juce::String& getId() const { return id; }
        std::function<void (const juce::String&)> onTirar;       // «Tirar da cadeia»
        std::function<void (const juce::String&)> onTodos;       // «Todos os ajustes ›»
        bool locked = false;
        void refresh (const juce::String& learningId, const juce::StringArray& learnedIds);
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;
        // Para os testes.
        juce::StringArray getKnobIds() const;
        std::vector<AmpKnob*> getKnobs() const;
        int getNumFaders() const { return (int) faders.size(); }
        // (v1.29) Os parâmetros simples ou todos: um interruptor em cada gaveta, e o universal nas Opções (o Palco guarda-os).
        void setSimples (bool universal, const juce::StringArray& excecoes);
        std::function<void (const juce::String& pedal, bool simples)> onSimples;
        static bool temSimples (const juce::String& pedal);                       // há que esconder neste pedal
        static bool parametroSimples (const juce::String& pedal, const juce::String& pid);
        bool modoSimples() const { return temSimples (id) && simplesUniversal != simplesExcecoes.contains (id); }
        PilulaTexto* getCompleto() const { return completo.get(); }
        int escondidosMexidos() const;       // quantos dos escondidos não estão no valor de origem
        FaderEq* getFader (int i) const { return faders[(size_t) i].get(); }
        PilulaTexto& getTirar() { return tirar; }
        SeletorRotativo* getSeletor() const { return seletor.get(); }
        SeletorRotativo* getSeletor2() const { return seletor2.get(); }
        ChipButton* getVisorNam() const { return visorNam.get(); }
        juce::String getRuido() const { return ruido; }
        PassosArpejo* getPassosArpejo() const { return passosArp.get(); }   // (v0.72) os modos num rotativo
        PilulaTexto& getLigar() { return ligar; }
        int getNumVozes() const { return (int) vozes.size(); }
        PilulaTexto* getVoz (int i) const { return vozes[(size_t) i].get(); }
        PilulaTexto* getAcao (int i) const { return i < (int) acoes.size() ? acoes[(size_t) i].get() : nullptr; }
        int getNumAcoes() const { return (int) acoes.size(); }
        juce::Rectangle<int> getTodosArea() const { return todosArea; }
        juce::String getOnde() const { return onde; }
        juce::String getTitulo() const { return titulo; }
        juce::String getTituloMostrado() const;   // como se pinta (na língua dos nomes)
        bool podeTirar = true;
        // (v0.49) Com o pedal desenhado aberto à esquerda, o painel fica só uma faixa: «Tirar da
        // cadeia», as vozes (onde entra o EQ, o tipo) e «Todos os ajustes ›»; o resto está no pedal.
        bool compacto = false;
        bool isCompacto() const { return compacto; }
        // (v0.49) Os botões dos pedais sem desenho, que vão para a cara do pedal (à esquerda): o id
        // e o nome curto. O painel fica com a voz e o resto.
        const std::vector<std::pair<juce::String, juce::String>>& getItensNoPedal() const { return itensNoPedal; }
        // O Looper (v0.37): os quatro botões grandes (gravar/sobrepor, tocar/parar, desfazer, apagar).
        int getNumBotoesLooper() const { return (int) botoesLooper.size(); }
        BotaoLooper* getBotaoLooper (int i) const { return i < (int) botoesLooper.size() ? botoesLooper[(size_t) i].get() : nullptr; }
        juce::String getEstadoLooper() const;   // «A TOCAR», «VAZIO»...

    private:
        void refazVozes();
        void refrescaLooper (const juce::String& learningId, const juce::StringArray& learnedIds);
        juce::Rectangle<int> esquerdaLooper() const;   // a zona do estado, da barra e das dicas
        std::vector<std::unique_ptr<BotaoLooper>> botoesLooper;
        juce::Rectangle<int> ondaLooper;   // (v0.83) a forma de onda do loop
        int looperEstado = -1, looperCamadas = -1;
        float looperPos = -1.0f, looperDur = -1.0f;
        bool looperUmBotao = false;
        BactoneProcessor& proc;
        std::function<void (const juce::String&, juce::Component*)> midiMenu;
        juce::String id, titulo, onde, onParam, vozParam, vozParam2;   // vozParam2: um 2.º grupo de pílulas (nenhum pedal o usa desde a v0.62)
        std::vector<std::pair<juce::String, juce::String>> itensNoPedal;
        PilulaTexto tirar { "Tirar da cadeia" }, ligar;
        std::vector<std::unique_ptr<PilulaTexto>> vozes, bandas, acoes;
        std::unique_ptr<SeletorRotativo> seletor;
        // (13/12/2026) Uma 2.ª lista curta também num seletor, ao lado do 1.º (os Díodos do Overdrive).
        std::unique_ptr<SeletorRotativo> seletor2;
        juce::uint32 igualarVisto = 0;   // (v0.91) quando se viu o igualar a medir (o resultado fica 2,5 s)
        juce::String seletor2Param;
        std::unique_ptr<ChipButton> visorNam;   // (v1.06) o modelo do pedal NAM
        float reducaoVista = 0.0f;              // (v1.08) quanto o compressor baixa agora (dB, 0 a 30), para a barra
        juce::Rectangle<int> reducaoArea;
        juce::String ruido;                     // (v1.06) «Ruído +4 dB», ao lado do ON do Overdrive
        bool mostraNoPedalNam (const juce::String& paramId) const;
        bool simplesUniversal = false;
        juce::StringArray simplesExcecoes, escondidos;
        std::unique_ptr<PilulaTexto> completo;
        juce::String textoEstavel;
        bool escondeNoSimples (const juce::String& pid) const { return modoSimples() && ! parametroSimples (id, pid); }
        // Os botões que só mexem num modo do reverb: a Tensão (Mola) e o Shimmer.
        bool seletoresEmpilhados() const { return seletor2 != nullptr && knobs.size() >= 8 && id != "SINTETIZADOR"; }   // (v1.12) o Delay: Sincronia por cima do Tipo
        bool semColuna = false;   // (v1.13) muitos botões: o nome por cima e os botões a toda a largura
        bool reverbComDois() const { return proc.params.getRawParameterValue ("reverb_mode2")->load() > 0.5f; }   // (v1.12)
        bool chorusLargo() const { return proc.params.getRawParameterValue ("chorus_modo")->load() > 0.5f; }   // a Cor do Chorus só mexe no Largo
        bool reverbNoModo (int modo) const { return (int) proc.params.getRawParameterValue ("reverb_mode")->load() == modo; }
        std::unique_ptr<CurvaViva> curvaViva;         // (v1.23) só no EQ paramétrico
        std::unique_ptr<BarraWah> barraWah;           // (v1.23) só no Auto-wah
        bool synthMostra (const juce::String& pid) const;   // (v1.26)
        int synthFamilia = 0;
        std::unique_ptr<PilulaTexto> prontos;   // (v1.27) os sons prontos do pedal, num menu na linha do nome
        juce::String nomeDoPronto() const;
        std::unique_ptr<PilulaTexto> somDoArp;   // (v1.27) o som do arpejador: abre o menu das famílias
        bool arpEraClassico = true;
        juce::String nomeDoSomArp() const;
    public:
        juce::PopupMenu menuDosProntos() const;
        void escolhePronto (int id);
        juce::PopupMenu menuDoSomArp() const;
        void escolheSomArp (int id);
    private:
        std::vector<int> synthSons;   // os da família à vista
        std::unique_ptr<PassosSlicer> passosSlicer;   // (v1.23) só no Slicer
        std::unique_ptr<juce::FileChooser> escolheLoop;
        void menuDoLooper (juce::Component* alvo);
        void escreveParam (const char* pid, float valor);
        std::unique_ptr<PassosArpejo> passosArp;   // (v0.76) só no arpejador
        // (v0.85) Com o ecrã estreito os botões do arpejador não cabem todos: duas páginas e esta pílula.
        std::unique_ptr<PilulaTexto> paginaArp;
        inline static int paginaArpVista = 0;
        inline static int paginaReverbVista = 0, paginaWahVista = 0, paginaSynthVista = 0, paginaSlicerVista = 0, paginaEqVista = 0;
        inline static int paginaDelayVista = 0;   // (v1.22) o Delay passou a treze botões: numa janela estreita também vai a duas páginas
        std::vector<std::unique_ptr<AmpKnob>> knobs;
        std::vector<std::unique_ptr<FaderEq>> faders;
        void pintaCurvaDoGeq (juce::Graphics&) const;   // (v1.24)
        fx::GraphicEq::Gains geqDesenhado {};
        bool geqExatoDesenhado = false;
        juce::Rectangle<int> todosArea, direita;
        int divisoria = 360;
        int eqModo = 0;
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
        bool nomeTecnico = true;   // o título é o nome do parâmetro (lingua::N); senão segue a interface
        void refresh();
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        bool isChoice() const { return choice != nullptr; }
        // v1.02: uma lista comprida de nomes (os modos do Overdrive...) é um botão que abre um menu.
        bool eMenu() const { return menu != nullptr; }
        juce::PopupMenu fazMenu() const;           // o id de cada linha é o índice + 1
        void escolheNoMenu (int indice);
        bool semEfeito() const { return apagado; }
        std::function<bool()> naoMudaOSom;         // v1.02: verdadeiro = o cartão fica esbatido (continua a mexer-se)
        // O título como se pinta e onde (para os testes: se o nome cabe).
        juce::String tituloMostrado() const;
        juce::Rectangle<float> tituloArea() const;

    private:
        juce::Rectangle<float> trackArea() const;
        juce::Rectangle<float> optionArea (int index) const;
        juce::RangedAudioParameter& param;
        juce::AudioParameterChoice* choice = nullptr;
        juce::AudioParameterChoice* menu = nullptr;
        bool isBool = false, dragging = false, apagado = false;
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
        bool aceso = false;   // escolhido (o MODELO NAM da lista dos modelos): na cor de destaque

    private:
        juce::String text;
    };

    // O painel de um efeito: por cima do Palco, com o nome, o botão de ligar e os parâmetros.
    class EffectPanel : public juce::Component
    {
    public:
        // 'grupo' (v0.43): os parâmetros com grupo ficam numa faixa à parte, com o título do grupo
        // por cima; sem grupo, a grelha de sempre.
        struct Item { const char* paramId; const char* name; const char* grupo = nullptr; };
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
        // Os nomes dos cartões na língua da interface (T), em vez da dos nomes (N): o painel dos canais.
        void setNomesDaInterface();
        // Os títulos dos grupos à vista e onde estão (para os testes e as capturas).
        struct TituloGrupo { juce::Rectangle<int> area; juce::String texto; };
        const std::vector<TituloGrupo>& getTitulosGrupo() const { return titulosGrupo; }
        ParamCard* getCard (int i) const { return i >= 0 && i < (int) cards.size() ? cards[(size_t) i].get() : nullptr; }
        int getNumCards() const { return (int) cards.size(); }
        // Os cartões vivem numa grelha que rola quando não cabem (um ecrã estreito, v0.43).
        juce::Component& getGrelha() { return grelha; }
        juce::Viewport& getVista() { return vista; }

    private:
        // A grelha dos cartões, com os títulos dos grupos pintados por baixo deles.
        struct Grelha : juce::Component
        {
            std::function<void (juce::Graphics&)> pinta;
            void paint (juce::Graphics& g) override { if (pinta != nullptr) pinta (g); }
        };
        Grelha grelha;
        juce::Viewport vista;
        int arrumaCartoes (juce::Rectangle<int> r, int gap, bool estreito);
        void pintaTitulosGrupo (juce::Graphics&);
        std::unique_ptr<juce::Component> extra;
        std::function<void()> extraRefresh;
        juce::String title;
        juce::Colour accent;
        std::vector<Action> actions;
        std::vector<std::unique_ptr<ActionTile>> actionTiles;
        ActionTile back { "VOLTAR" };
        std::unique_ptr<ParamCard> onCard;
        std::vector<std::unique_ptr<ParamCard>> cards;
        std::vector<juce::String> grupos;   // o grupo de cada cartão (vazio: sem grupo)
        std::vector<TituloGrupo> titulosGrupo;
        juce::Rectangle<int> titleArea, ajudaArea;
        juce::String ajudaChave;
        std::unique_ptr<juce::Component> caixaAjuda;
    };

    // Os medidores ao alto (21/12/2026, pedido do utilizador): a entrada encostada à esquerda da janela e
    // a saída à direita, de cima a baixo. A barra do lado de fora, a escala em dB (0 a -60) por dentro,
    // o pico em cima (fica 1,5 s e depois cai) e o nome em baixo (vermelho quando a placa satura).
    class MedidorVertical : public juce::Component
    {
    public:
        static constexpr float zonaDe = -12.0f, zonaAte = -6.0f;   // (v1.09) onde os picos devem bater, a tocar forte
        explicit MedidorVertical (bool entrada) : daEntrada (entrada) { setInterceptsMouseClicks (false, false); }
        void set (float db, bool alto);   // o nível agora (dBFS); a barra cai devagar e sobe logo
        float nivel() const { return db; }
        float pico() const { return picoDb; }
        bool eDaEntrada() const { return daEntrada; }
        void paint (juce::Graphics&) override;

    private:
        bool daEntrada;
        float db = -100.0f, picoDb = -100.0f;
        juce::uint32 picoEm = 0;
        bool alto = false;
        int px = -1, pxPico = -1;
        juce::String textoPico;
    };

    // Mudar o nome de um modelo NAM (21/12/2026): pergunta o nome novo e guarda-o no ".nomes" da
    // biblioteca (o .nam não muda). Vazio volta ao original. depois() corre se mudou.
    void pedeNomeNam (juce::Component* dono, const juce::File& pasta, const juce::File& modelo,
                      const juce::String& nomeAtual, std::function<void()> depois);

    // O painel do lado (v0.67, ecrã R1): à esquerda do Palco, de cima a baixo, com quatro
    // separadores (PRESETS · NAM · IR; a setlist saiu a 13/12/2026), a procura e a lista; um toque escolhe. Recolhe-se
    // com «‹» (fica uma tira com «›»). O «⚙» abre a lista de ecrã inteiro do separador (com as
    // ações todas). O Gravar do patch fica no fundo (é o do Palco, posto lá por ele).
    class PainelLado : public juce::Component,
                       private juce::ListBoxModel,
                       private juce::Timer
    {
    public:
        enum Separador { presets = 0, nam, ir };
        PainelLado (BactoneProcessor&, juce::File pastaNam, juce::File pastaIr);
        ~PainelLado() override;
        std::function<void()> onRecolher;                    // «‹» / «›»
        std::function<void (int separador)> onTudo;          // «⚙»
        std::function<bool (const juce::File&)> onIr;        // escolhe a IR do canal (as regras são do Palco)
        std::function<void()> onMudou;                       // escolheu (o Palco refresca o amp e a coluna)
        bool recolhido = false;
        bool locked = false;                                 // modo concerto: só os patches escolhem
        // (21/12/2026) No separador BIBLIOTECA: em página inteira, com a procura ao lado dos separadores,
        // os filtros CLEAN · CRUNCH · LEAD · PEDAIS nos NAM e a lista em colunas; sem o «‹».
        bool pagina = false;
        void setFiltro (int qual);                           // -1 nenhum, 0 CLEAN, 1 CRUNCH, 2 LEAD, 3 PEDAIS
        int getFiltro() const { return filtro; }
        PilulaTexto& getFiltroBotao (int i) { return filtros[(size_t) juce::jlimit (0, 3, i)]; }
        int numColunas() const { return colunas; }
        int numFilasNoEcra() const { return (int) filasVis.size(); }
        void menuDaLinha (int linha);                        // o clique direito / toque longo: mudar o nome
        void setSeparador (int);
        int getSeparador() const { return separador; }
        void cores();                                        // o ambiente mudou
        void releBiblioteca();                               // relê a biblioteca (já)
        void esquece() { lidos = false; if (separador == nam || separador == ir) releBiblioteca(); }   // a biblioteca mudou
        void setPastas (const juce::File& n, const juce::File& i) { pastaNam = n; pastaIr = i; esquece(); }
        juce::Rectangle<int> areaDoFundo() const { return fundo; }   // onde o Palco põe o Gravar (dentro do painel)
        juce::Rectangle<int> areaDasAbas() const { return abasArea; }   // v0.88: a caixa dos separadores (ao alto, com o painel fechado)
        // Para os testes.
        int numLinhas() const { return (int) linhas.size(); }
        juce::String textoDaLinha (int i) const { return i >= 0 && i < numLinhas() ? linhas[(size_t) i].texto : juce::String(); }
        bool linhaEtitulo (int i) const { return i >= 0 && i < numLinhas() && linhas[(size_t) i].titulo; }
        bool linhaAtual (int i) const;
        void escolhe (int linha);
        void setProcura (const juce::String& t) { procura.setText (t, true); filtra(); }
        PilulaTexto& getSeparadorBotao (int i) { return abas[(size_t) juce::jlimit (0, 2, i)]; }
        PilulaTexto& getRecolher() { return recolher; }

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Linha { juce::String texto, sub; bool titulo = false; juce::File f; int indice = -1; };
        int getNumRows() override { return (int) filasVis.size(); }
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        void listBoxItemClicked (int, const juce::MouseEvent&) override;
        void pintaLinha (juce::Graphics&, int linha, juce::Rectangle<float>);
        int linhaEm (int filaNoEcra, int x) const;           // a linha (de 'linhas') nessa fila e nesse x
        void arrumaColunas();                                // 'filasVis' a partir de 'linhas' e da largura
        // O toque longo numa linha (ecrã tátil) abre o menu, como o clique direito.
        struct ToqueLongo : public juce::MouseListener, private juce::Timer
        {
            explicit ToqueLongo (PainelLado& p) : painel (p) {}
            void mouseDown (const juce::MouseEvent&) override;
            void mouseDrag (const juce::MouseEvent&) override;
            void mouseUp (const juce::MouseEvent&) override { stopTimer(); }
            void timerCallback() override;
            PainelLado& painel;
            juce::Point<int> onde;   // na lista
        };
        void timerCallback() override;
        void filtra();
        int canal() const;
        juce::String assinatura() const;

        BactoneProcessor& proc;
        juce::File pastaNam, pastaIr;
        int separador = presets;
        std::array<PilulaTexto, 3> abas;
        PilulaTexto recolher, tudo;
        juce::TextEditor procura;
        juce::ListBox lista;
        std::vector<Linha> linhas;
        std::vector<biblioteca::Modelo> modelos;   // lidos uma vez (releBiblioteca)
        std::vector<juce::File> ficheirosIr;
        bool lidos = false;
        juce::String vista;
        juce::Rectangle<int> fundo;
        juce::Rectangle<int> abasArea, procuraArea;   // v0.88: as caixas dos separadores e da procura
        std::array<PilulaTexto, 4> filtros;   // CLEAN · CRUNCH · LEAD · PEDAIS
        int filtro = -1;
        int colunas = 1;
        std::vector<std::vector<int>> filasVis;      // cada fila da ListBox: as linhas que tem (um título sozinho)
        ToqueLongo toqueLongo { *this };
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
        // O 'amp' é o canal (0 a 2), ou 'captura': os pedais, para o pedal NAM.
        static constexpr int captura = 3;
        NamPanel (BactoneProcessor&, juce::File pastaNam, int amp);
        juce::File doAlvo() const;   // o modelo do canal, ou a captura
        std::function<void()> onClose;
        std::function<void (juce::Component*)> onMoreOptions;
        void refresh();   // o modelo do canal pode ter mudado por fora (setas, MIDI)
        int getCanal() const { return amp; }
        int fonte() const;   // para os testes: 1 modelo NAM, 2 sem amp (direto)
        void paint (juce::Graphics&) override;
        void resized() override;
        void visibilityChanged() override;

        // Para os testes (e para o teclado).
        void setSearch (const juce::String& texto);
        // 0 todos, 1 favoritos, 2 últimos, 3 limpo, 4 crunch, 5 distorcido, 6 "Pastas" (abre e
        // fecha as pastas), 7... as pastas
        void selectFolder (int index);
        // O filtro por botão: -1 nenhum, 0 CLEAN, 1 CRUNCH, 2 LEAD, 3 PEDAIS.
        void setFilter (int qual);
        int filter() const { return filtro; }
        juce::StringArray folderNames() const;
        biblioteca::Categoria rowCategory (int row) const;
        void setRowCategory (int row, biblioteca::Categoria);   // automatica: volta à adivinhada
        int categoryCount (biblioteca::Categoria) const;
        bool foldersOpen() const { return pastasAbertas; }
        ActionTile& botaoLista (int i) { return listaBotoes[i]; }   // 0 favoritos, 1 últimos usados
        ActionTile& botaoFiltro (int i) { return filtroBotoes[i]; }
        int numRows() const { return (int) visiveis.size(); }
        juce::PopupMenu menuDaLinha (int row) const;   // o do botão direito (ou toque longo) numa linha
        void categoryMenu (int row);
        juce::File rowFile (int row) const;
        void chooseRow (int row, bool fechar);
        void toggleFavourite (int row);
        bool isFavourite (const juce::File& f) const { return favoritos.contains (f); }

    private:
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
        int filtro = -1;                          // o filtro por botão (setFilter)
        ToqueLongo toqueLongo { *this };
        std::vector<int> visiveis;                // índices de 'modelos' que passam o filtro
        Modelos modelosModel { *this };
        juce::ListBox modelosList { "Modelos", &modelosModel };
        juce::TextEditor procura;
        ActionTile back { "VOLTAR" }, mais { juce::String::fromUTF8 ("MAIS OPÇÕES") };
        // Os filtros por botão, por cima da lista (pedido do utilizador, 21/12/2026): CLEAN, CRUNCH,
        // LEAD (as categorias, sem os pedais) e PEDAIS. Um aceso de cada vez; tocar no aceso tira o
        // filtro. Abre no do canal. Junta-se à escolha da esquerda e à procura.
        ActionTile filtroBotoes[4] { ActionTile ("CLEAN"), ActionTile ("CRUNCH"), ActionTile ("LEAD"), ActionTile ("PEDAIS") };
        ActionTile listaBotoes[2] { ActionTile ({}), ActionTile ({}) };   // favoritos e últimos usados
        juce::Rectangle<int> filtrosArea;
        juce::Rectangle<int> titleArea, countArea, agoraArea;
        juce::File mostrado;                      // o modelo do canal na última pintura
    };

    // A lista das IR da coluna em ecrã inteiro (v0.60; o utilizador: «a navegabilidade de nams e irs
    // está fraca»): como a dos modelos NAM, em vez de um menu com submenus. (v1.07) Igual à dos amps, sem barra da
    // esquerda nem IR | SEM IR: por cima da lista, um botão por formato (1x12, 2x12, 4x12...), ★ Favoritas e
    // Últimas usadas; a procura filtra ao escrever (também pela pasta); um toque põe a IR no canal (ouve-se logo),
    // duplo toque ou Enter fica e fecha, ↑ ↓ andam. Tirar a IR está em MAIS OPÇÕES.
    class IrPanel : public juce::Component,
                    private juce::KeyListener
    {
    public:
        IrPanel (BactoneProcessor&, juce::File pastaIr, int canal);
        std::function<void()> onClose;
        std::function<void (juce::Component*)> onMoreOptions;
        // Mexer na coluna é do Palco (marca o modelo sem cabine, liga a cabine, acerta os três canais).
        std::function<bool (const juce::File&)> onIr;   // põe esta IR no canal; false se não deu para a ler
        void refresh();   // a coluna do canal pode ter mudado por fora (as setas do pedal, um preset)
        void paint (juce::Graphics&) override;
        void resized() override;
        void visibilityChanged() override;

        // Para os testes (e para o teclado).
        int getCanal() const { return amp; }
        static constexpr int maxFormatos = 4;
        void setFormato (int qual);           // -1 nenhum, ou o botão 0 a 3
        int filter() const { return filtro; }
        const juce::StringArray& getFormatos() const { return formatos; }   // os dos botões
        ActionTile& botaoFormato (int i) { return formatoBotoes[i]; }
        ActionTile& botaoLista (int i) { return listaBotoes[i]; }   // 0 favoritas, 1 últimas usadas
        void setSearch (const juce::String& texto);
        void selectFolder (int index);   // 0 todas, 1 favoritas, 2 últimas usadas, 3... as pastas
        juce::StringArray folderNames() const;
        int numRows() const;
        juce::String rowName (int row) const;
        juce::File rowFile (int row) const;
        int rowAtual() const;                 // a linha do que está a tocar (-1 se não está à vista)
        void chooseRow (int row, bool fechar);
        void toggleFavourite (int row);
        bool isFavourite (const juce::File& f) const { return favoritos.contains (f); }

    private:
        struct Linhas : public juce::ListBoxModel
        {
            explicit Linhas (IrPanel& p) : panel (p) {}
            int getNumRows() override { return panel.numRows(); }
            void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override;
            void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { panel.chooseRow (row, true); }
            IrPanel& panel;
        };
        struct Ir
        {
            juce::File ficheiro;
            juce::StringArray pastas;   // as subpastas da biblioteca até ela
            juce::String formato;       // «4x12», se o nome ou as pastas o disserem
            juce::String nome;          // o que se vê (o dado pelo utilizador, o sem marcas ou o do ficheiro)
        };
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        void filtra();
        void fecha();

        BactoneProcessor& proc;
        juce::File pasta;
        int amp;
        juce::File inicial;                       // a IR quando abriu (para as últimas usadas)
        std::vector<Ir> irs;                      // pela ordem da biblioteca (a das setas do pedal)
        std::vector<juce::StringArray> pastas;    // cada pasta (e subpasta) com IR
        juce::StringArray formatos;               // os mais comuns da biblioteca, do mais pequeno ao maior
        int filtro = -1;                          // o formato escolhido
        juce::Array<juce::File> favoritos, recentes;
        int pastaEscolhida = 0;
        std::vector<int> visiveis;                // índices de 'irs' que passam o filtro
        Linhas linhasModel { *this };
        juce::ListBox linhasList { "IR", &linhasModel };
        juce::TextEditor procura;
        ActionTile back { "VOLTAR" }, mais { juce::String::fromUTF8 ("MAIS OPÇÕES") };
        ActionTile formatoBotoes[maxFormatos] { ActionTile ({}), ActionTile ({}), ActionTile ({}), ActionTile ({}) };
        ActionTile listaBotoes[2] { ActionTile ({}), ActionTile ({}) };
        juce::Rectangle<int> titleArea, countArea, agoraArea;
        juce::String mostrado;                    // o que tocava na última pintura
    };

    // "0.23 · 28/11/2026 · 2d16300": a versão, o dia em que se compilou e o commit (no cabeçalho
    // do Palco, ao lado do logótipo, para se saber qual está mesmo a correr).
    juce::String versaoDoPrograma();

    // A lista dos patches (presets), em ecrã inteiro: a procura filtra enquanto se escreve; os do
    // utilizador em cima e os de fábrica à parte, por baixo. Um toque carrega (a lista fica aberta),
    // duplo toque carrega e fecha. MUDAR O NOME e APAGAR (só os do utilizador) e MIDI PARA
    // FORA no topo.
    class PresetPanel : public juce::Component
    {
    public:
        explicit PresetPanel (BactoneProcessor&, bool palco = false);   // palco: a lista grande do Live mode
        std::function<void()> onClose, onMidi;
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;
        // Para os testes (e o teclado).
        void setSearch (const juce::String&);
        int numRows() const { return (int) linhas.size(); }
        juce::String rowName (int row) const;      // vazio nos títulos
        bool rowIsFactory (int row) const;
        bool rowIsHeader (int row) const;
        void chooseRow (int row, bool fechar);
        bool renameCurrent (const juce::String& novo);   // o patch carregado (só os do utilizador)
        bool deleteCurrent();

    private:
        struct Linha { juce::String nome; bool fabrica = false, titulo = false; };
        struct Modelo : public juce::ListBoxModel
        {
            explicit Modelo (PresetPanel& p) : panel (p) {}
            int getNumRows() override { return panel.numRows(); }
            void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
            void listBoxItemClicked (int row, const juce::MouseEvent&) override { panel.chooseRow (row, panel.grande); }
            void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { panel.chooseRow (row, true); }
            PresetPanel& panel;
        };
        void filtra();
        void pedeNome();
        void pedeApagar();
        BactoneProcessor& proc;
        bool grande = false;
        std::vector<Linha> linhas;
        juce::String mostrado;
        Modelo modelo { *this };
        juce::ListBox lista { "Patches", &modelo };
        juce::TextEditor procura;
        ActionTile back { "VOLTAR" }, renomear { "MUDAR O NOME" }, apagar { "APAGAR" }, midi { "MIDI PARA FORA" };
        juce::Rectangle<int> titleArea;
    };

    // A página dos controladores MIDI (v0.80, nas Opções): todos os comandos com o que está ligado a cada um;
    // tocar numa linha aprende (a mensagem seguinte do controlador fica ligada), o ✕ esquece; em cima a
    // última mensagem que chegou, para se ver que o controlador fala.
    class MidiPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit MidiPanel (BactoneProcessor&);
        std::function<void()> onClose, onPlaca;
        std::function<int()> entradas;   // quantas entradas MIDI estão ligadas (só no programa)
        void paint (juce::Graphics&) override;
        void resized() override;
        // Para os testes.
        void setSearch (const juce::String&);
        int numRows() const { return (int) linhas.size(); }
        juce::String rowId (int row) const;
        juce::String rowText (int row) const;   // «Nome · CC 74»
        void clickRow (int row, bool noX);
        juce::String ultima() const { return ultimaTexto; }
        // O editor das ligações de um comando (abre ao tocar num que já tem MIDI): o modo, o mínimo e o
        // máximo de cada uma, ✕ para a tirar e «Aprender outro» para juntar mais uma.
        void abreEditor (const juce::String& id);
        bool editorAberto() const { return editor != nullptr; }
        juce::String editorId() const { return editor != nullptr ? editor->id : juce::String(); }
        int linhasDoEditor() const { return editor != nullptr ? (int) editor->linhas.size() : 0; }
        void mudaModoNoEditor (int linha, int modo);
        void mudaLimitesNoEditor (int linha, float minimo, float maximo);

    private:
        struct Linha { juce::String id, nome; };
        struct Modelo : public juce::ListBoxModel
        {
            explicit Modelo (MidiPanel& p) : panel (p) {}
            int getNumRows() override { return panel.numRows(); }
            void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
            void listBoxItemClicked (int row, const juce::MouseEvent& e) override
            {
                panel.clickRow (row, e.x > panel.lista.getVisibleRowWidth() - 70);
            }
            MidiPanel& panel;
        };
        struct Editor : public juce::Component
        {
            Editor (MidiPanel&, const juce::String& id);
            void monta();
            void paint (juce::Graphics&) override;
            void resized() override;
            struct Linha
            {
                BactoneProcessor::LigacaoMidi lig;
                juce::Label nome;
                juce::ComboBox modo;
                juce::Slider minimo, maximo;
                juce::TextButton tira { juce::String::fromUTF8 ("✕") };
            };
            MidiPanel& panel;
            juce::String id, titulo;
            std::vector<std::unique_ptr<Linha>> linhas;
            juce::TextButton outro, fechar;
            juce::Rectangle<int> caixa;
        };
        void timerCallback() override;
        void filtra();
        void fechaEditor();
        std::unique_ptr<Editor> editor;
        BactoneProcessor& proc;
        std::vector<Linha> linhas;
        Modelo modelo { *this };
        juce::ListBox lista { "MIDI", &modelo };
        juce::TextEditor procura;
        ActionTile back { "VOLTAR" }, esquecer { "ESQUECER TUDO" }, origem { "REPOR DE ORIGEM" }, placa { "ENTRADAS MIDI" };
        juce::Rectangle<int> titleArea, infoArea;
        juce::String ultimaTexto, infoTexto;
        int contador = -1;
    };

    // A caixa de gravar um patch: o nome sugerido (já escrito e editável), «Gravar como novo» e, se o
    // patch atual for do utilizador, «Substituir "<nome>"». Enter grava como novo; Esc fecha.
    class GravarJanela : public juce::Component,
                         private juce::KeyListener
    {
    public:
        GravarJanela (juce::String sugerido, juce::String atual);   // atual: o patch do utilizador (vazio: sem Substituir)
        ~GravarJanela() override;
        std::function<void (const juce::String& nome, bool substituir)> onGravar;
        std::function<void()> onFechar;
        juce::TextEditor& getNome() { return nome; }
        juce::Component* getSubstituir() { return substituirAtual.isNotEmpty() ? &substituir : nullptr; }
        void gravaComoNovo();
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;
        void visibilityChanged() override;

    private:
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        juce::String substituirAtual;
        juce::TextEditor nome;
        BarButton novo { "Gravar como novo" }, substituir { "Substituir" }, cancelar { "Cancelar" };
        juce::Rectangle<int> caixa;
    };


    // Os patches ao mesmo volume (v1.07): mede-os, mostra quais estão altos e baixos, e o Igualar acerta-os. Um toque numa
    // linha tira-a do acerto (um solo que se quer mais alto).
    class JanelaVolumes : public juce::Component, private juce::Timer
    {
    public:
        JanelaVolumes (BactoneProcessor&, std::vector<volumepatches::Copia>& copias, juce::File di);   // as cópias ficam no Palco: o Repor vale até fechar o programa
        std::function<void()> onFechar;
        std::function<void (juce::Component*)> onEscolherGuitarra;   // (v1.08) a do Tonedraw ou uma gravação
        void setGuitarra (const juce::File& di);                     // e volta a medir
        const juce::File& getGuitarra() const { return di; }
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        // Para os testes e as capturas.
        void mede();                        // tudo de uma vez
        void iguala();
        void repoe();
        bool aMedir() const { return medidor != nullptr; }
        bool conta (int lugar) const { return contam[(size_t) lugar]; }
        void setConta (int lugar, bool);
        double diferenca (int lugar) const;   // em relação ao alvo (dB)
        BarButton& getIgualar() { return igualar; }
        BarButton& getRepor() { return repor; }
        juce::Rectangle<float> linha (int i) const;   // a linha i (0 é a primeira que se vê)

    private:
        void timerCallback() override;
        void comeca();
        void recebe();
        void atualizaBotoes();
        BactoneProcessor& proc;
        std::vector<volumepatches::Copia>& copias;
        std::unique_ptr<volumepatches::Medidor> medidor;
        volumepatches::Medidas medidas;
        volumepatches::Conta contam;
        std::vector<int> lugares;           // os que têm patch
        juce::StringArray nomes;
        bool igualado = false;              // o Igualar acabou de correr: a medida que vem diz como ficou
        BarButton igualar { "Igualar" }, repor { "Repor" }, fechar { "Fechar" }, guitarra { "Guitarra" };
        juce::File di;
        juce::Rectangle<int> caixa;
    };

    // O ecrã de juntar um pedal (v1.11, pedido do utilizador, que escolheu este entre quatro desenhos): abre do «+» de uma fila, por cima das
    // filas, da gaveta e dos patches. À esquerda, os pedais (os que faltam primeiro; os que já estão na cadeia, apagados); à direita, o
    // que faz o escolhido, os botões principais dele (a sério), onde entra e o «Juntar». Dois toques num pedal juntam-no logo.
    class EcraPedais : public juce::Component
    {
    public:
        EcraPedais (BactoneProcessor&, int filaDoMais);
        std::function<bool (const juce::String& id)> estaNaCadeia;
        std::function<bool (const juce::String& id, int fila)> cabeEm;      // pode ir para esta fila e há lugar
        std::function<void (const juce::String& id, int fila)> onEscolha;   // juntar (ou abrir, se já está na cadeia)
        std::function<void()> onFechar;
        std::function<void (const juce::String&, juce::Component*)> midiMenu;
        void comeca();                              // depois de postas as funções
        void escolhe (const juce::String& id);
        void setFila (int fila);
        void confirma();
        void refresh();
        // Para os testes.
        const juce::StringArray& getIds() const { return ids; }
        int getLivres() const { return livres; }    // os primeiros são os que faltam
        const juce::String& getEscolhido() const { return escolhido; }
        int getFila() const { return fila; }        // -1: não cabe em nenhuma
        juce::String aviso() const;
        BarButton& getJuntar() { return juntar; }
        juce::Rectangle<float> area (int i) const;
        static juce::String nomeBonito (const juce::String& id);

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        struct Cruz : public juce::Button
        {
            Cruz() : juce::Button ("x") {}
            void paintButton (juce::Graphics&, bool, bool) override;
        };
        bool naCadeia (const juce::String& id) const;
        bool podeIr (const juce::String& id, int f) const;
        void atualiza();
        float escala() const;
        juce::Rectangle<float> ficha() const;
        int qual (juce::Point<float>) const;
        BactoneProcessor& proc;
        juce::StringArray ids;
        juce::String escolhido;
        int livres = 0, filaPedida = 0, fila = 0, porCima = -1;
        std::vector<std::unique_ptr<AmpKnob>> botoes;
        std::array<PilulaTexto, 2> lugares;
        BarButton juntar { "Juntar" };
        Cruz fechar;
    };

    // O aspeto das listas que abrem dos botões (v0.81, pedido do utilizador: «dá um melhor aspeto a isto»):
    // linhas mais altas com margem e o realce com cantos redondos. Redesenhado na v1.05 (ver o .cpp).
    struct AspetoDosMenus : public juce::LookAndFeel_V4
    {
        juce::Colour acento { 0xffe8a33d }, contorno { 0xff353b42 };
        void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
        void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool separador, bool ativo,
                                bool realcado, bool escolhido, bool temSubmenu, const juce::String& texto,
                                const juce::String& atalho, const juce::Drawable* icone, const juce::Colour* cor) override;
        void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>& area, const juce::String& nome) override;
        void getIdealPopupMenuItemSize (const juce::String& texto, bool separador, int alturaPedida, int& w, int& h) override;
        juce::Font getPopupMenuFont() override;
        int getPopupMenuBorderSize() override { return 6; }
    };

    // (v1.14, pedido do utilizador) A página do separador BACKING TRACKS: as músicas de quem usa (copiadas para a pasta «Backing tracks»,
    // ao lado das do NAM e das IR), a onda da que está carregada, e o play, o A–B e a velocidade. O som é do faixa::Leitor do processador.
    class PaginaFaixas : public juce::Component,
                         public juce::FileDragAndDropTarget,
                         private juce::Timer
    {
    public:
        explicit PaginaFaixas (faixa::Leitor&);
        std::function<void()> onMudou;                       // carregou-se ou tirou-se uma faixa
        std::function<void()> onPlay, onRepete, onVelocidade;   // os botões: o Palco trata deles (os parâmetros e o misturador vão atrás)
        std::function<void (const juce::StringArray&)> onErros;
        void setPasta (const juce::File&);
        juce::File getPasta() const { return pasta; }
        void refresca();                                     // relê a pasta
        juce::StringArray importa (const juce::Array<juce::File>&);   // copia para a pasta; devolve o que correu mal
        bool escolhe (int i, bool tocar);                    // carrega a faixa i da lista
        void tira (int i);                                   // apaga-a da pasta (e do leitor, se for a que lá está)
        int quantas() const { return (int) lista.size(); }
        juce::String nome (int i) const { return juce::isPositiveAndBelow (i, quantas()) ? lista[(size_t) i].nome : juce::String(); }
        int escolhida() const { return atual; }
        // (v1.15) O tom da faixa carregada, em meios-tons: fica guardado com ela (faixas.json, na pasta) e volta quando se escolhe.
        void mudaTom (int delta);
        int tomGuardado (const juce::File&) const;
        juce::Rectangle<int> areaLinha (int i) const, areaJuntar() const, areaOnda() const, areaPlay() const, areaRepete() const,
                             areaVelocidade() const, areaTirar() const, areaTomMenos() const, areaTomMais() const, areaTom() const;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void visibilityChanged() override;
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray&, int, int) override;

    private:
        struct Linha { juce::File ficheiro; juce::String nome; double segundos = 0.0; };
        struct Medidas { juce::Rectangle<int> esquerda, juntar, linhas, direita, onda, play, repete, velocidade, tomMenos, tom, tomMais, tirar; float k = 1.0f; int hLinha = 40; };
        Medidas medidas() const;
        void timerCallback() override;
        void abreEscolha();
        void guardaTom (const juce::File&, int meiosTons);
        faixa::Leitor& leitor;
        juce::File pasta;
        std::vector<Linha> lista;
        int atual = -1, rolado = 0;
        std::unique_ptr<juce::FileChooser> escolha;
    };

    class StageView : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      public juce::TooltipClient
    {
    public:
        // A explicação do medidor DSP ao passar o rato (não é o CPU do Gestor de Tarefas).
        juce::String getTooltip() override;
        StageView (BactoneProcessor&, std::function<void (const juce::String&, juce::Component*)> midiMenu);
        ~StageView() override;

        // O painel de ecrã inteiro de um efeito («Todos os ajustes»: "DELAY", "CRUNCH", "TAP"...) ou,
        // com "PRESETS" e "NAM", essas listas. Público para os testes.
        void openPanel (const juce::String& key);
        int eqModo() const;
        float gateLearnedDb = std::numeric_limits<float>::quiet_NaN();   // o último ruído medido (dBFS)
        int gateLearnedHum = 0;                                            // e o zumbido que se achou (0, 50 ou 60 Hz)
        void closePanel();
        bool isPanelOpen() const { return panel != nullptr || namPanel != nullptr || presetPanel != nullptr || gravar != nullptr || janelaVolumes != nullptr
                                          || irPanel != nullptr || juntarPedal != nullptr; }
        // O painel da coluna à esquerda (v0.53; desde a v0.60 abre-o o pedal «Coluna» do fim da fila) e a faixa das ações.
        void abreColuna (bool);
        bool isColunaAberta() const { return colunaAberta; }
        int canalDaColuna() const;   // o canal escolhido no painel (de origem, o que toca)
        PainelColuna& getPainelColuna() { return painelColuna; }
        CartaoColuna& getCartaoColuna() { return cartaoColuna; }
        UnidadeOutboard& getOutboard (int unidade) { return *outboard[(size_t) juce::jlimit (0, BactoneProcessor::numOutboards - 1, unidade)]; }
        void passoOutboard (int unidade, int dir);   // ‹ › de uma unidade
        std::vector<juce::File> capturasDoOutboard (int unidade) const;   // as da biblioteca; sem nenhuma, as da pasta da que lá está
        FaixaColuna& getFaixaColuna() { return faixaColuna; }
        // Abre o tone3000.com no browser (21/12/2026: sem a ligação à API).
        void abreTone3000();
        void openNamPanel (int amp);
        NamPanel* getNamPanel() const { return namPanel.get(); }
        IrPanel* getIrPanel() const { return irPanel.get(); }
        // A lista das IR do canal em ecrã inteiro (-1: o canal do painel da coluna).
        void openIrPanel (int canal = -1, bool segunda = false);
        void passoSegundaIr (int canal, int dir);   // (v1.23) o segundo microfone
        // Põe esta IR no canal, como escolhê-la na lista: o modelo marcado com cabine passa a «sem
        // cabine» e a cabine liga-se. false se não deu para ler a IR.
        bool escolheIr (int canal, const juce::File&);
        PresetPanel* getPresetPanel() const { return presetPanel.get(); }
        void setTunerOpen (bool aberto) { tunerAberto = aberto; }   // o ecrã inteiro do afinador
        bool isTunerOpen() const { return tunerAberto; }

        // O pedal aberto no painel de propriedades (em baixo).
        void abrePropriedades (const juce::String& id);
        const juce::String& getPropriedades() const { return aberto; }
        PainelPropriedades& getPainelPropriedades() { return propriedades; }
        // O pedal aberto desenhado, à esquerda das filas (v0.49): só com um pedal das filas aberto
        // (a coluna, o Looper, o gate e o Tap ficam com o painel de baixo inteiro, como antes).
        PedalDesenhado& getPedalDesenhado() { return pedalDesenhado; }
        bool comPedalDesenhado() const;

        std::function<void()> onRecord;
        EffectPanel* getPanel() { return panel.get(); }   // para os testes
        TunerOverlay& getTunerOverlay() { return tunerOverlay; }
        juce::StringArray getPanelKeys() const;   // as chaves de todos os painéis (para o teste da ajuda)
        AmpCombo* getAmpCombo() { return combo.get(); }
        CabCard& getCabCard() { return cab; }
        TapTile& getTapTile() { return tap; }
        TunerTile& getTunerTile() { return tunerTile; }
        bool colunaLigada (int canal) const;   // a que se vê e se ouve no canal (v1.05)
        void ligaColuna (int canal);
        void trocaColuna (int canal);
        OutputTile* getOutputTile() { return output.get(); }
        PedalPill* getPill (const juce::String& id) const;   // nulo se não está à vista
        PedalPill* getAddButton (int fila) const { return addButtons[(size_t) juce::jlimit (0, 1, fila)].get(); }
        PedalPill* getLooperPill() const { return looperPill.get(); }
        PedalPill* getColunaPill() const { return colunaPill.get(); }   // v0.60: a coluna é o último pedal da fila
        // O que a fila mostra, pela ordem (os ids das pílulas, sem o «+» nem o LOOPER).
        juce::StringArray filaNoEcra (int fila) const;
        juce::Button& getOpcoesButton() { return opcoesButton; }
        juce::Button& getConcertButton() { return concertButton; }
        RodapeLooper& getRodapeLooper() { return rodapeLooper; }   // (v0.83)

        // A placa de som (só no programa): o editor dá a ação; fica no menu Opções.
        void setAudioSettingsAction (std::function<void()> action) { audioSettingsAction = std::move (action); }
        bool temPlacaDeSom() const { return audioSettingsAction != nullptr; }
        // No programa: procura uma versão mais nova no site; se houver, o cabeçalho mostra o botão
        // "Versão nova", que abre o tonedraw.com (ou a janela da atualização).
        atualizacao::Verifica verificaVersao;
        juce::Button& getUpdateButton() { return updateButton; }
        // O botão «Procurar atualização» (v0.60), no rodapé e só no programa: um toque pergunta ao site e,
        // havendo versão nova, começa logo a descarregar; já com uma versão nova à espera diz «Atualizar para a …».
        void atualizaBotaoDaVersao();
        void procuraVersao (bool vaiARede = true);   // o toque no botão (os testes não vão à rede)
        juce::String textoDoBotaoDaVersao() const { return updateButton.getButtonText(); }
        std::function<juce::Result (const atualizacao::Publicada&, const juce::File& pastaNova)> instalaAtualizacao;
        std::function<void()> abreSite = [] { juce::URL (atualizacao::pagina).launchInDefaultBrowser(); };
        void abreAtualizacao (bool jaADescarregar = false);
        void openMidiPanel();   // os controladores MIDI (v0.80)
        void abreListaDoPalco();   // tocar no nome do patch (no Live mode, a lista grande)
        juce::Rectangle<int> getPatchNome() const { return patchNome; }
        MidiPanel* getMidiPanel() { return midiPanel.get(); }
        juce::String enderecoDaAtualizacao = atualizacao::enderecoZip;   // os testes põem outro (não vão à rede)
        atualizacao::Janela* getJanelaAtualizar() { return janelaAtualizar.get(); }
        // (v1.15) Os beta testers (Beta.h): só depois de ligaBeta(), que o programa chama e o plugin não.
        void ligaBeta (const juce::File& ondeGuarda, beta::Transporte);
        void abreBeta();
        void fechaBeta();
        beta::Conta* getContaBeta() { return contaBeta.get(); }
        beta::Janela* getJanelaBeta() { return janelaBeta.get(); }
        std::function<void()> abrePaginaBeta = [] { juce::URL (beta::pagina).launchInDefaultBrowser(); };
        void fechaAtualizacao();
        void mostraResultadoDaAtualizacao (const juce::File& ficheiro);
        std::function<int()> deviceLatency;
        // Quantas entradas MIDI estão ligadas (só no programa; sem isto, não se sabe e não se avisa).
        std::function<int()> entradasMidi;
        // A faixa do MIDI learn (v0.59): o que está a aprender, ou que não há controlador; tocar cancela.
        juce::TextButton& getFaixaMidi() { return faixaMidi; }
        // (v1.05) O aviso da placa de som: 0 nada, 1 desligou-se (fica até voltar), 2 voltou.
        void mostraPlaca (int estado, const juce::String& nome);
        AvisoPlaca& getAvisoPlaca() { return avisoPlaca; }
        const juce::String& getAudioStats() const { return audioStats; }
        juce::Rectangle<int> getCpuArea() const { return cpuArea; }
        juce::Rectangle<int> getInputArea() const { return inputArea; }
        // (21/12/2026) Os separadores RIG e BIBLIOTECA (no cabeçalho) e os medidores ao alto.
        // (v1.12, pedido do utilizador: «elimina o library, não quero isso») O separador BIBLIOTECA saiu: os modelos e as IR escolhem-se
        // nas caixas do amp e da coluna, e os patches são os oito de baixo. O código ficou (os testes ligam-no); volta quando se quiser.
        inline static bool bibliotecaDisponivel = false;
        void mostraBiblioteca (bool);
        bool estaNaBiblioteca() const { return naBiblioteca; }
        PilulaTexto& getAbaRig() { return abaRig; }
        PilulaTexto& getAbaBiblioteca() { return abaBiblioteca; }
        // (v1.08) O separador YOUTUBE (só onde há com que o mostrar: ver youtube::disponivel) e o misturador da track.
        void mostraYoutube (bool);
        // (v1.14) O separador BACKING TRACKS (F3): as músicas de quem usa, tocadas pelo leitor do processador.
        void mostraFaixas (bool);
        bool estaNasFaixas() const { return nasFaixas; }
        PilulaTexto& getAbaFaixas() { return abaFaixas; }
        PaginaFaixas& getPaginaFaixas() { return paginaFaixas; }
        bool trackEFicheiro() const { return fonteFicheiro; }
        bool estaNoYoutube() const { return noYoutube; }
        PilulaTexto& getAbaYoutube() { return abaYoutube; }
        youtube::Pagina& getPaginaYoutube() { return paginaYoutube; }
        FaixaTrack& getFaixaTrack() { return *faixaTrack; }
        void trackVelocidade();   // (v1.09) 100, 75, 50 e volta
        void trackPlay();   // o play do misturador (sem nada aberto, abre o separador)
        juce::Rectangle<int> getAbasArea() const { return abasArea; }
        MedidorVertical& getMedidorEntrada() { return medidorEntrada; }
        MedidorVertical& getMedidorSaida() { return medidorSaida; }
        void esqueceNomesNam() { shownNam.fill ({}); }   // mudou o nome de um modelo: o visor volta a lê-lo
        // "Ligar a guitarra" (só no programa): no menu Estilo.
        std::function<PrimeiraVez::Placa()> estadoDaPlaca;
        void setChecklistFile (const juce::File& f) { ficheiroPrimeiraVez = f; novidadesVistas = false; }
        void openChecklist();
        void closeChecklist (bool naoMostrarMais);
        PrimeiraVez* getChecklist() { return primeiraVez.get(); }
        void verificaPrimeiraVez (double segundosDesdeOArranque);
        // v0.93: a janela das novidades, na primeira vez que o programa arranca depois de uma atualização
        // (o ficheiro guarda a última versão vista; nos testes, ao lado do da lista da primeira vez).
        void setNovidadesFile (const juce::File& f) { ficheiroNovidades = f; novidadesVistas = false; }
        void verificaNovidades();
        const juce::String& getUltimasNovidades() const { return ultimasNovidades; }
        std::function<void (const juce::String& titulo, const juce::String& texto)> onNovidades;   // nos testes: em vez da janela
        void octaverKey (int key, bool pressedNow);   // 0 abaixo, 1 corte, 2 acima
        void checkHeldKeys (const std::function<bool (int keyCode)>& isDown);
        void refresh (const tuner::Reading& tunerReading, const juce::String& learningId,
                      const juce::StringArray& learnedIds, const juce::String& recordText);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;   // o nome do patch abre a lista

        // Os patches (cabeçalho): o anterior / o seguinte da lista, gravar (a caixa com o nome
        // sugerido) e o nome sugerido a partir do som.
        void passoPatch (int dir);
        void abreGravar();
        const juce::String& getPatchTexto() const { return patchTexto; }   // o nome do som, com «•» se mudou (para os testes)
        GravarJanela* getGravar() const { return gravar.get(); }
        void abreVolumes();   // (v1.07) os patches ao mesmo volume
        void poeGuitarraDaMedida (const juce::File&);
        JanelaVolumes* getVolumes() const { return janelaVolumes.get(); }
        juce::String nomeSugerido() const;
        bool gravaPatch (const juce::String& nome, bool substituir);
        juce::Rectangle<int> getPatchNomeArea() const { return patchNome; }
        juce::Button& getGravarButton() { return gravarButton; }

        // Modelos NAM e IR: as listas de cada canal, a da cabine e a importação.
        void showAmpMenu (int amp);
        void showCabMenu();
        struct Menu { juce::PopupMenu menu; std::function<void (int)> escolhe; };
        Menu capturaMenu();   // MAIS OPÇÕES da lista dos pedais (o pedal NAM)
        Menu outboardMenu (int unidade);   // (v1.19) o menu de uma unidade do outboard
        void passoCaptura (int dir);   // ‹ › do pedal NAM
        std::unique_ptr<juce::FileChooser> escolheCaptura;
        Menu ampMenu (int amp, bool soOpcoes = false);
        FilaPatches& getFilaPatches() { return filaPatches; }   // (v0.73, para os testes)
        Menu searchMenu (int amp, const juce::String& texto);
        void showSearch (int amp);
        // A pergunta da calibração da entrada (v0.65): uma vez, ao aparecer o 1.º modelo que diz o
        // nível da captura (ver BactoneProcessor::calibrationQuestionPending). O texto é público
        // para os testes (a janela não abre sem ecrã).
        void askCalibration();
        static juce::String calibrationQuestionText (double nivelDoModelo);
        bool stepNamModel (int amp, int dir);
        bool stepNamFolder (int amp, int dir);
        bool stepNamFavourite (int amp, int dir);
        void toggleNamFavourite (int amp);
        bool swapNamPrevious (int amp);
        void namNavAction (int acao);   // NamNav::Acao (pelo MIDI e pela lista)
        enum NamAcao { pastaAnterior, anterior, seguinte, pastaSeguinte, marcar, favoritoSeguinte, trocar };
        std::pair<int, int> namPosition (int amp) const;
        // As IR de um canal (-1: o que toca). semLista: só as opções (para o MAIS OPÇÕES da lista das
        // IR em ecrã inteiro, que já as mostra).
        Menu cabMenu (int canal = -1, bool semLista = false);
        Menu menuDaGuitarra();   // (v1.08) com que guitarra se medem
        Menu menuDaQualidade();   // (v1.26) as qualidades: a tocar no medidor do DSP; nas Opções estão as mesmas linhas
        Menu styleMenu();   // o botão Opções (v0.80, na barra de baixo): poupança, língua, placa de som, atualização, estado...
        void abreJuntar (int fila);      // o «+» de uma fila: o ecrã de juntar um pedal (v1.11; antes, uma lista)
        EcraPedais* getJuntar() const { return juntarPedal.get(); }
        bool podeIrPara (const juce::String& id, int fila) const;   // este pedal pode estar nesta fila
        int lugaresLivres (int fila) const;
        bool poePedalEm (const juce::String& id, int fila);         // junta-o à cadeia, nesta fila
        void chooseNamFiles (int amp);
        void chooseIrFiles (int amp);
        juce::StringArray importFiles (const juce::StringArray& paths, int amp);
        void setLibraryFolders (const juce::File& nam, const juce::File& ir) { namFolder = nam; irFolder = ir; irsLidasEm = 0; lado.setPastas (nam, ir); esqueceBiblioteca(); paginaFaixas.setPasta (nam.getSiblingFile ("Backing tracks")); }
        PainelLado& getPainelLado() { return lado; }
        const std::vector<biblioteca::Modelo>& modelosDaBiblioteca() const;
        void esqueceBiblioteca() { bibliotecaLida = 0; lado.esquece(); }

        // As filas: tirar um pedal (desliga-o e sai da fila) e pôr um (no seu lugar da ordem; com a
        // fila cheia, não entra). Arrastar muda de lugar e de fila (fase 0 começa, 1 anda, 2 larga).
        void removePedal (const juce::String& id);
        // (v0.85) O pedal das filas cujo menu do botão direito se está a abrir (para «Tirar da cadeia»).
        juce::String pedalDoMenu;
        bool poePedal (const juce::String& id);
        void arrastaPedal (const juce::String& id, juce::Point<int> p, int fase);
        juce::Rectangle<int> barraDoArrasto() const { return arrastoBarra; }
        bool isArrastoCheio() const { return arrastoCheia; }
        bool isArrastoFora() const { return arrastoFora; }
        juce::String avisoDoPedal (const juce::String& id);   // a etiqueta do sítio ("MELHOR EM FRENTE"...)

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray& files, int x, int y) override;
        void fileDragMove (const juce::StringArray& files, int x, int y) override;
        void fileDragExit (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

        // Atalhos de teclado: 1-3 canais, Q-T os pedais em frente, A-G os do loop, C V B o synth,
        // o arpejo e o looper, Z Gate, X afinador, espaço Tap, setas os patches e os modelos, Esc fecha.
        bool handleKey (const juce::KeyPress&);
        static juce::juce_wchar teclaDe (const juce::String& pedal);   // 0: sem tecla

        // Modo concerto (Live mode): bloqueia o que se pode mexer sem querer e, no programa, ecrã inteiro.
        void setConcertMode (bool on);
        bool isConcertMode() const { return concert; }

        // As preferências (Palco.json): o ambiente e a poupança de CPU.
        const disposicao::Disposicao& getLayout() const { return layout; }
        void setLayoutFile (const juce::File&);   // lê e aplica (os testes usam outro ficheiro)
        void setAmbiente (const juce::String& id);
        void setFundo (const juce::String& id);   // v0.83: "liso", "madeira", "metal" (Palco.json)
        static constexpr int idDoAmbiente = 9100; // no styleMenu: idDoAmbiente + o índice do esquema
        static constexpr int idDoFundo = 9200;    // no styleMenu: idDoFundo + o índice do fundo
        juce::Rectangle<int> getPlacaDoLogo() const { return placaDoLogo; }   // vazia sem fotografia
        void setLanguage (lingua::Lingua);
        // Os nomes dos pedais, dos parâmetros e das vozes em português (senão em inglês; só com a
        // interface em português). Grava a escolha (lingua::escolheNomesEmPortugues) e volta a pintar.
        void setNomesEmPortugues (bool);
        static constexpr int idDaLingua = 9000;   // no styleMenu: idDaLingua + a língua
        static constexpr int idDosNomes = 9010;   // no styleMenu: «Pedais e parâmetros em português»
        static constexpr int idDaQualidade = 9640;   // + BactoneProcessor::Qualidade (v1.26)
        static constexpr int idDaPoupanca = 9500; // no styleMenu: a poupança de CPU
        static constexpr int idDasDicas = 9620;   // no styleMenu: as dicas ao parar o rato (v1.16)
        // (v1.16) As dicas ao parar o rato num botão: ligadas de origem; desligam-se nas Opções (fica no Palco.json).
        void setDicas (bool on);
        bool getDicas() const { return layout.dicas; }
        // (v1.29) Os parâmetros simples ou todos. O universal põe todos os pedais iguais; cada gaveta tem o seu.
        static constexpr int idDosSimples = 9630;
        void setSimples (bool universal);
        void aplicaSimples();
        void setSimplesDoPedal (const juce::String& pedal, bool simples);
        bool getSimples() const { return layout.simples; }
        bool simplesNoPedal (const juce::String& pedal) const { return layout.simples != layout.simplesExcecoes.contains (pedal); }
        // Uma instalação nova começa nos simples (os testes desligam-no).
        static inline bool novosEmSimples = true;
        static constexpr int idDoBotao = 9700;    // no styleMenu: +0 o botão de aparelho, +1 o anel com o número
        // O estilo dos potenciómetros do amp (doAmp) ou dos pedais: "classico", "arco", "led"...
        void setEstiloPot (bool doAmp, const juce::String& id);
        // O aspeto do amp e da coluna (v0.38): "longe" (o de origem) ou "classico". Grava no Palco.json.
        void setVistaAmp (const juce::String& id);
        bool ampAoLonge() const { return layout.vistaAmp == "longe"; }
        static constexpr int idDaPlaca = 9601, idDaGuitarra = 9602, idDaVersao = 9604, idDaProcura = 9605, idDosVolumes = 9608, idDoMidi = 9609, idDoBeta = 9610;
        void setPoupanca (bool on);
        bool getPoupanca() const { return layout.poupanca; }
        void setQualidade (int qual);   // (v1.26) a dos modelos e, na Baixa, também a poupança
        bool notaCarga (float carga);
        std::function<void()> onSugerePoupanca;
        juce::Rectangle<int> getTileBounds (const juce::String& id) const;   // vazio se não está à vista
        juce::LookAndFeel& getMenuLook() { return menuLook; }

    private:
        void toggle (const char* id);
        void setParam (const char* id, float realValue);
        void showPresetMenu();
        void arrumaFilas();      // as pílulas de cada fila (quais, por que ordem, com que tamanho)
        void arrumaFila (int fila, juce::Rectangle<int> area);
        void aplicaLayout (bool save);
        void garanteAmbiente();
        void updateAmpAndCab();
    public:
        void showErrors (const juce::StringArray& errors);   // (v1.23: também a gaveta do Looper)
    private:
        int ampAt (juce::Point<int> p) const;
        void showMenu (Menu, juce::Component* target);
        void atualizaAvisos();

        BactoneProcessor& proc;
        std::function<void (const juce::String&, juce::Component*)> midiMenu;
        std::unique_ptr<juce::Drawable> logo;
        juce::Image logoImage;
        juce::Image fundoFoto, fundoPintado;   // (v0.83) a fotografia e ela já no tamanho da janela, escurecida
        juce::String fundoFotoId;
        juce::Rectangle<int> placaDoLogo;

        std::unique_ptr<AmpCombo> combo;
        CabCard cab;
        CaboSpeaker cabo;
        std::map<juce::String, std::unique_ptr<PedalPill>> pills;   // todos os pedais (só os da fila à vista)
        std::array<std::unique_ptr<PedalPill>, 2> addButtons;
        std::unique_ptr<PedalPill> looperPill, colunaPill;   // (v0.83: já não estão nas filas; ficam escondidos)
        RodapeLooper rodapeLooper;
        std::array<juce::StringArray, 2> naFilaMostrada;
        std::array<juce::Rectangle<int>, 2> filas, etiquetaFila;
        juce::Rectangle<int> fimDaCadeia;
        float letraDasPilulas = 15.0f;
        PainelPropriedades propriedades;
        PedalDesenhado pedalDesenhado;
        PainelColuna painelColuna;
        CartaoColuna cartaoColuna;
        std::array<std::unique_ptr<UnidadeOutboard>, BactoneProcessor::numOutboards> outboard;   // (v1.19)
        std::unique_ptr<juce::FileChooser> escolheOutboard;
        void refreshOutboard();
        FaixaColuna faixaColuna;
        FilaPatches filaPatches;   // (v0.73)
    public:
        bool gravarPatchSemPerguntar = false;   // (para os testes: grava com o nome sugerido)
    private:
        void refrescaPatches();
        void gravaNoLugar (int lugar);   // pergunta o nome e grava o som de agora
        void menuDoPatch (int lugar);
        juce::TextButton faixaMidi;
        AvisoPlaca avisoPlaca;
        juce::String aprendendoAntes, midiAntes;
        juce::uint32 faixaMidiAte = 0;
        void mostraFaixaMidi (const juce::String& texto);
        bool colunaAberta = false;
        int colunaCanal = -1;   // o canal escolhido no painel da coluna (-1: segue o que toca)
        std::array<juce::String, 3> colunaVista;   // a coluna de cada canal da última vez (para «a mesma»)
        bool colunaMesma() const;
        void poeColunaMesma (bool);
        juce::String assinaturaColuna (int canal) const;
        void copiaColuna (int de, int para);
        void sincronizaColunas();
        void atualizaPainelColuna();
        void mostraGaveta (const juce::String& id);   // o pedal (ou, com a colunaAberta, a coluna)
        // ‹ › no painel da coluna (v0.56): a IR anterior ou a seguinte da biblioteca no canal. A lista
        // lê-se no máximo de 2 em 2 s (o painel atualiza-se 20 vezes por segundo).
        void passoIr (int canal, int dir);
        const std::vector<juce::File>& listaIrs (bool agora = false);
        std::vector<juce::File> irsLidas;
        juce::uint32 irsLidasEm = 0;
        bool emL = false;   // a disposição com o pedal desenhado à esquerda (a de resized())
        juce::String aberto { "DELAY" };   // o pedal no painel de propriedades

        std::unique_ptr<juce::FileChooser> chooser;
        juce::File namFolder = biblioteca::pastaNam(), irFolder = biblioteca::pastaIr();
        PainelLado lado { proc, namFolder, irFolder };   // (v0.67) o painel do lado: presets, NAM, IR
        bool ladoRecolhido = false;
        bool ladoPorCima = false, ladoAbertoPorCima = false;   // janela estreita: recolhido e, aberto, por cima
        std::array<juce::File, 3> shownNam;
        std::array<juce::String, 3> shownNamName, shownNamDetail, shownNamPos;
        mutable std::vector<biblioteca::Modelo> bibliotecaGuardada;
        mutable juce::uint32 bibliotecaLida = 0;
        bool fileDragging = false;
        int dragAmp = -1;
        juce::String ultimaProcura;
        bool perguntouCalibracao = false;   // a pergunta da calibração já abriu nesta janela
        std::array<bool, 3> octaverKeyHeld {}, octaverBefore {};

        TapTile tap;
        TunerTile tunerTile;
        std::unique_ptr<OutputTile> output;
        BarButton recordButton { "Gravar DI", true },
                  concertButton { "Live mode" },
                  opcoesButton { juce::String::fromUTF8 ("Opções") }, updateButton { juce::String::fromUTF8 ("Procurar atualização") },
                  patchAntes { juce::String::fromUTF8 ("‹") }, patchDepois { juce::String::fromUTF8 ("›") },
                  gravarButton { juce::String::fromUTF8 ("＋ Gravar") };
        std::unique_ptr<PresetPanel> presetPanel;
        std::unique_ptr<MidiPanel> midiPanel;
        std::unique_ptr<GravarJanela> gravar;
        std::unique_ptr<JanelaVolumes> janelaVolumes;
        std::unique_ptr<EcraPedais> juntarPedal;
        std::vector<volumepatches::Copia> copiasDosVolumes;
        bool concert = false;
        double lastExitClick = 0.0;
        BotaoCombo comboButton;   // (v0.85)

        juce::Rectangle<int> header, logoArea, patchNome, statusArea, inputArea, cpuArea, statsArea, abasArea;
        PilulaTexto abaRig { "RIG" }, abaBiblioteca { "BIBLIOTECA" }, abaYoutube { "YOUTUBE" }, abaFaixas { "BACKING TRACKS" };
        PaginaFaixas paginaFaixas { proc.getLeitorFaixa() };
        bool nasFaixas = false, fonteFicheiro = false;   // fonteFicheiro: o misturador de baixo manda na faixa (e não no YouTube)
        youtube::Pagina paginaYoutube;
        std::unique_ptr<FaixaTrack> faixaTrack;
        bool noYoutube = false, trackPedida = false;
        bool repeteVisto = false;   // (v1.09) o último valor visto do «track_repete»: mudou, é um toque
        int velVista = 0;
        void acompanhaTrack();   // o misturador, os parâmetros e a página de acordo uns com os outros
        bool naBiblioteca = false;
        MedidorVertical medidorEntrada { true }, medidorSaida { false };
        juce::uint32 regravadoEm = 0;       // (v1.08) quando se gravou por cima (o Desfazer fica 6 s)
        void atualizaMarcaDoPatch();
        juce::File modeloNamVisto;          // (v1.08) o nome do modelo no quadrado do pedal NAM
        juce::String modeloNamNome;
        juce::uint32 modeloNamEm = 0;
        juce::String statusText, patchTexto;
        float inputDb = -100.0f;
        int inputClipFrames = 0;
        int inputPx = -1;   // até onde vai a barra da entrada (meios píxeis), para só repintar quando muda
        std::unique_ptr<EffectPanel> panel;
        std::unique_ptr<NamPanel> namPanel;
        std::unique_ptr<IrPanel> irPanel;
        juce::String panelKey;
        TunerOverlay tunerOverlay;
        bool tunerAberto = false;

        disposicao::Disposicao layout;
        juce::File layoutFile = disposicao::ficheiro();
        juce::String audioStats;
        bool audioStatsAlert = false;
        int audioStatsTick = 0, audioEstouros = 0, audioAlertaAte = 0;
        int cargaAltaSeguida = 0;
        float cpuPico = 0.0f;
        int cpuFalhas = 0;
        std::unique_ptr<atualizacao::Janela> janelaAtualizar;
        std::unique_ptr<beta::Conta> contaBeta;      // (antes da janela: a janela guarda uma referência)
        std::unique_ptr<beta::Janela> janelaBeta;
        double relogioBeta = 0.0;
        std::unique_ptr<PrimeiraVez> primeiraVez, primeiraVezFora;
        juce::File ficheiroPrimeiraVez;
        juce::File ficheiroNovidades;
        bool novidadesVistas = false;
        juce::String ultimasNovidades;
        bool primeiraVezVista = false;
        double silencioDesde = -1.0;
        juce::uint32 arranque = juce::Time::getMillisecondCounter();
        std::function<void()> audioSettingsAction;
        juce::String appliedAmbiente;
        juce::File irDosAltifalantes;   // a IR de que se leram os altifalantes
        bool altifalantesLidos = false;
        coluna::Altifalantes altifalantesDaIr;
        juce::String arrastoId;
        int arrastoFila = -1, arrastoPos = 0;
        bool arrastoCheia = false;
        bool arrastoFora = false;   // (v0.72) longe das filas: largar tira o pedal
        juce::Rectangle<int> arrastoBarra;
        juce::Point<int> arrastoPonto;
        AspetoDosMenus menuLook;
        bool versaoNova = false;
        bool procuraPedida = false;            // o botão foi tocado e o site ainda não respondeu
        juce::String avisoDaVersao;            // «Já tens a última versão» / «Sem resposta do site», uns segundos
        juce::uint32 avisoDaVersaoAte = 0;
    };
}
