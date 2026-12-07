#pragma once

#include "Palco.h"

// O painel da coluna nativa (ecrã inteiro, por cima do Palco; v0.43, ver ColunaNativa.h): IR ou
// coluna nativa no canal que toca, o tipo de coluna e de altifalante, a sala, e o altifalante
// desenhado de frente (onde se arrasta cada micro, do centro à borda) e de lado (a distância e o
// ângulo), com uma faixa por micro (1 a 3: tipo, posição, distância, ângulo, nível, fase).
// No computador fica tudo à vista; estreito (telemóvel), uma coluna que rola.
namespace stage
{
    class ColunaNativaPainel : public juce::Component,
                               private juce::Timer
    {
    public:
        ColunaNativaPainel (BactoneProcessor&, int canal);
        ~ColunaNativaPainel() override;
        std::function<void()> onClose;
        std::function<void()> onEscolherIr;   // «IR»: abre a lista das IR do canal
        std::function<void()> onAvisoResolvido;   // o botão do aviso mudou a cabine, o canal ou o modelo
        void paint (juce::Graphics&) override;
        void resized() override;

        // Para os testes.
        int getCanal() const { return canal; }
        const colunanativa::Ajustes& getAjustes() const { return aj; }
        void mudaAjustes (const colunanativa::Ajustes&);   // como se fosse a interface
        juce::Component* getVista() const;
        juce::Point<float> pontoDoMicro (int micro) const;   // no painel
        int alturaDoConteudo() const;   // a altura que o conteúdo pede (rola acima da do painel)
        juce::StringArray cortados() const;   // os textos que não cabem

        class Folha;
        class Vista;
        class Barra;

    private:
        void timerCallback() override;
        void aplica();   // os ajustes de agora vão para o processador
        BactoneProcessor& proc;
        int canal = 0;
        colunanativa::Ajustes aj;
        juce::Viewport rolo;
        std::unique_ptr<Folha> folha;
    };
}
