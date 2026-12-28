#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

// Os beta testers (v1.15; pedido do utilizador, 27/12/2026: «os primeiros 100 beta testers passam a ter para
// sempre de graça… eu preciso saber se efetivamente usam o programa e dão feedback»).
// Quem se inscreve em tonedraw.com/beta recebe um código. Colado nas Opções › Beta tester, o programa (só o
// programa, não o plugin) passa a dizer ao site em que dias foi usado e durante quantos minutos, e deixa mandar
// feedback. Sem código não conta nem envia nada. O que sai do computador é só o que está nos corpo…() daqui:
// o código, a versão do programa, a do Windows, os minutos aberto e os minutos com guitarra, e o feedback escrito.
namespace beta
{
    // (v1.21, pedido do utilizador: «tira isto para já, não há nada disto») O programa de beta testers está parado: a entrada das
    // Options não aparece e o programa não fala com o site. O código e os testes ficam, para quando voltar (as páginas do site
    // também saíram: estão no histórico do Git).
    inline constexpr bool disponivel = false;
    constexpr const char* endereco = "https://tonedraw.com/beta/api.php";
    constexpr const char* pagina = "https://tonedraw.com/beta/";
    constexpr int total = 100;

    // O código como a pessoa o escrever (minúsculas, espaços, sem traços): «TD-XXXX-XXXX-XXXX», ou vazio se não é um.
    juce::String limpa (const juce::String& escrito);

    // O que fica no computador (Documentos\Tonedraw\beta.json).
    struct Estado
    {
        juce::String codigo;          // vazio: não é beta tester neste computador
        int lugar = 0;                // o número que o site deu (0: o código ainda não foi conferido)
        int aberto = 0, tocado = 0;   // minutos por enviar
        juce::var paraVar() const;
        static Estado deVar (const juce::var&);
        static Estado le (const juce::File&);
        bool grava (const juce::File&) const;
    };
    juce::File ficheiro();

    // O que se manda (corpo de um POST, como um formulário).
    juce::String corpoLiga (const juce::String& codigo);
    juce::String corpoUso (const juce::String& codigo, const juce::String& versao, const juce::String& so, int aberto, int tocado);
    juce::String corpoFeedback (const juce::String& codigo, const juce::String& versao, const juce::String& texto);

    struct Resposta
    {
        bool chegou = false;   // o site respondeu (falso: sem rede)
        bool ok = false;
        int lugar = 0;
        juce::String erro;     // "codigo", "curto", "devagar"…
    };
    Resposta leResposta (const juce::String& json);

    // Faz o pedido e devolve o texto da resposta (vazio: não deu para chegar ao site). Nos testes, um de faz de conta.
    using Transporte = std::function<juce::String (const juce::String& acao, const juce::String& corpo)>;
    Transporte transporteDaRede();

    enum class Aviso { nada, ligado, codigoErrado, semRede, feedbackEnviado, feedbackCurto, devagar, desligado };

    // Conta os minutos e fala com o site, um pedido de cada vez, noutra thread. Tudo o resto na thread das mensagens.
    class Conta : private juce::Thread
    {
    public:
        Conta (juce::File ondeGuarda, Transporte, juce::String versao, juce::String so);
        ~Conta() override;

        const Estado& estado() const { return e; }
        bool ligado() const { return e.codigo.isNotEmpty() && e.lugar > 0; }
        bool ocupada() const { return isThreadRunning(); }

        void liga (const juce::String& escrito);      // confere o código no site
        void desliga();                               // esquece o código e o que estava por enviar
        void feedback (const juce::String& texto);
        // A cada volta do relógio do Palco: junta o tempo e, de meia em meia hora (e ao arrancar, se ficou alguma
        // coisa por enviar), manda os minutos. Só com o código ligado.
        void passo (double segundos, bool comGuitarra);
        // Recolhe a resposta do pedido que acabou (chama onAviso). Chamado pelo passo(); os testes chamam-no à mão.
        void recolhe();
        void esperaPedido() { waitForThreadToExit (5000); recolhe(); }   // para os testes

        std::function<void (Aviso)> onAviso;
        static constexpr double segundosEntreEnvios = 30.0 * 60.0;
        static constexpr float sinalMinimoDb = -50.0f;   // acima disto conta como «com guitarra»

    private:
        void run() override;
        void pede (const juce::String& acao, const juce::String& corpo);

        juce::File onde;
        Transporte transporte;
        juce::String versao, so;
        Estado e;
        double segAberto = 0.0, segTocado = 0.0, desdeEnvio = 1.0e9;
        // O pedido em curso (escrito antes de a thread arrancar, lido depois de ela acabar).
        juce::String acaoPedida, corpoPedido, respostaLida, codigoPedido;
        int abertoPedido = 0, tocadoPedido = 0;
        bool porRecolher = false;
    };

    // A janela das Opções › Beta tester: colar o código, ver o número, mandar feedback, desligar.
    class Janela : public juce::Component
    {
    public:
        explicit Janela (Conta&);
        ~Janela() override;
        std::function<void()> onFechar;
        std::function<void()> onPagina;    // abrir tonedraw.com/beta

        void mostra (Aviso);
        juce::String mensagem() const { return dito; }
        juce::TextEditor& campoCodigo() { return codigo; }
        juce::TextEditor& campoFeedback() { return texto; }
        void carregaLigar() { ligar.onClick(); }
        void carregaEnviar() { enviar.onClick(); }
        void carregaDesligar() { desligar.onClick(); }
        juce::Array<juce::Component*> botoes() { return { &ligar, &enviar, &desligar, &fechar, &pagina }; }

        void paint (juce::Graphics&) override;
        void resized() override;
        using juce::Component::keyPressed;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        class Botao : public juce::Button
        {
        public:
            Botao (const juce::String& t, bool principal) : juce::Button (t), cheio (principal) {}
            void paintButton (juce::Graphics&, bool highlighted, bool down) override;
            bool cheio;
        };
        void acerta();
        juce::Rectangle<int> cartao() const;

        Conta& conta;
        juce::TextEditor codigo, texto;
        Botao ligar { juce::String::fromUTF8 ("Ligar o código"), true }, enviar { "Enviar feedback", true },
              desligar { juce::String::fromUTF8 ("Desligar o código"), false },
              fechar { "Fechar", false }, pagina { "Abrir tonedraw.com/beta", false };
        juce::String dito;
        bool ditoMau = false;
    };
}
