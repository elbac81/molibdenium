#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

// (v1.08, pedido do utilizador: «YouTube a dar backing tracks, com misturador de volume de guitarra/track») O separador YOUTUBE: o
// próprio site do YouTube dentro do Tonedraw (no Windows, com o motor do Edge, o WebView2). Alterna-se com o RIG e a música continua,
// como ao mudar de separador num browser. O som sai pela saída normal do Windows, não pelo motor de áudio do Tonedraw: não se grava,
// não se mistura e não se mexe nele. O misturador manda no volume e no play do leitor da página, como quem lhes toca com o rato.
namespace youtube
{
    // O que a página está a fazer.
    struct Estado
    {
        bool ha = false;        // há um vídeo aberto
        bool toca = false;
        float volume = 0.0f;    // 0 a 100 (calado: 0)
        juce::String titulo, endereco;
        // (v1.09) A repetição de um bocado (0: não há; 1: marcado o princípio; 2: a repetir), onde vai a track (s) e a velocidade (%).
        int repete = 0;
        double a = 0.0, b = 0.0, pos = 0.0, dura = 0.0;
        float velocidade = 100.0f;
        bool anuncio = false;   // o que está a dar é um anúncio: não se marca nem se abranda
    };

    // Um navegador: o do Windows (WebView2) ou, nos testes, um a fingir.
    class Navegador : public juce::Component
    {
    public:
        virtual void vai (const juce::String& endereco) = 0;
        // Corre um script na página; 'resposta' recebe o valor (pode não chegar, se a página mudar entretanto).
        virtual void corre (const juce::String& script, std::function<void (const juce::var&)> resposta) = 0;
    };

    // Como se faz um navegador. Vazia onde não há (Mac e Linux): o separador não aparece. Os testes põem aqui o seu.
    using Fabrica = std::function<std::unique_ptr<Navegador>()>;
    Fabrica& fabrica();
    bool disponivel();

    // Os scripts (à parte, para se testarem num browser a sério: ver Testes/youtube.js).
    juce::String scriptLer();
    juce::String scriptVolume (float volume);
    juce::String scriptToca (bool toca);
    juce::String scriptRepete();                       // um toque: marca o princípio; outro: marca o fim e fica a repetir; outro: tira
    juce::String scriptVelocidade (float percentagem);   // sem mudar o tom (é o leitor que o guarda)
    // Os endereços que se abrem cá dentro: o YouTube e o que ele precisa (a conta e o consentimento da Google). O resto vai para o
    // browser de quem usa.
    bool ficaCaDentro (const juce::String& endereco);
    juce::String enderecoInicial();

    class Pagina : public juce::Component,
                   private juce::Timer
    {
    public:
        Pagina();
        ~Pagina() override;
        // Cria o navegador (só na 1.ª vez que se abre o separador: até lá não gasta nada) e abre a última página.
        void abre (const juce::String& ultimoEndereco);
        bool criada() const { return navegador != nullptr; }
        // Uma janela do Tonedraw por cima: o navegador é uma janela do Windows e ficava à frente dela.
        void setTapada (bool);
        const Estado& getEstado() const { return estado; }
        void setVolume (float volume);   // 0 a 100
        void setToca (bool);
        void repete();                       // (v1.09) um toque no A–B
        void setVelocidade (float percentagem);
        float getVelocidade() const { return velocidade; }
        // Mudou alguma coisa na página (o vídeo, o play); e o volume, mexido no próprio leitor.
        std::function<void()> onEstado;
        std::function<void (float)> onVolumeDaPagina, onVelocidadeDaPagina;
        std::function<void()> onVoltar;   // a tecla F2, carregada dentro da página
        void le();                        // pergunta à página (o relógio, 4 vezes por segundo; os testes à mão)
        Navegador* getNavegador() const { return navegador.get(); }
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void timerCallback() override { le(); }
        void recebe (const juce::var&);
        std::unique_ptr<Navegador> navegador;
        juce::TextButton descarregar;
        Estado estado;
        float volume = 50.0f, velocidade = 100.0f;
        bool tapada = false, semMotor = false;
        bool velocidadeCerta = false;    // idem, com a velocidade
        juce::uint32 velocidadeEm = 0;
        bool certo = false;              // o leitor desta página já tem o nosso volume: daí em diante, se mudar, foi alguém nela
        juce::uint32 pedidoEm = 0;       // quando se pediu o último volume
        bool aParar = false;             // a última track, acabada de abrir: pára-se mal comece
        int vezesParada = 0;
        bool espera = false;             // uma pergunta sem resposta
        juce::uint32 perguntaEm = 0;
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pagina)
    };
}
