#pragma once

#include "PluginProcessor.h"
#include "PedaisDesenho.h"

// O pedal aberto, desenhado (v0.49): a cara de cada um dos 9 pedais desenhados (a caixa, a textura,
// as letras e os desenhos vêm das maquetas aprovadas, em Source/Pedais/) e, por cima, as partes
// vivas que o programa desenha: os botões 3D (21 posições), os valores, os LEDs, os interruptores
// e os footswitches, a agulha do VU do compressor, o visor do delay, o SYNC, as formas do tremolo e
// os faders do EQ de 7 bandas. Os outros pedais têm uma cara simples (o nome, o LED e o footswitch;
// os botões ficam no painel de propriedades).
//
// Arrastar um botão para cima e para baixo ou a roda do rato mexem nele; duplo clique repõe o valor
// de origem; clique direito abre o MIDI learn. Um toque no footswitch liga e desliga (também os do
// octaver, desde a v0.51).
namespace stage
{
    // Junta ao menu as opções de um parâmetro de escolha (o id é o índice + 1, com a escolhida marcada);
    // os modos do Overdrive vão em grupos (Overdrive, Distorção e Captura).
    void juntaOpcoes (juce::PopupMenu&, const juce::AudioParameterChoice&, const std::function<juce::String (const juce::String&)>& nome);

    class PedalDesenhado : public juce::Component
    {
    public:
        PedalDesenhado (BactoneProcessor&, std::function<void (const juce::String&, juce::Component*)> midiMenu);

        static constexpr float largura = 284.0f, altura = 427.0f;   // a arte (px CSS)
        static bool temDesenho (const juce::String& id);              // um dos 9 desenhados
        // Os parâmetros que estão na cara do pedal (o painel de propriedades não os repete).
        static juce::StringArray paramsNaCara (const juce::String& id);

        // 'itens': nos pedais sem desenho, os botões que vão na cara (id do parâmetro e nome curto),
        // arrumados em grelha; nos desenhados não conta (a tabela diz quais).
        void mostra (const juce::String& id, std::vector<std::pair<juce::String, juce::String>> itens = {});
        const juce::String& getId() const { return id; }
        bool locked = false;   // modo concerto: os botões e os interruptores não mexem (os footswitches sim)
        void refresh();        // repinta se algo mudou

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

        // Para os testes: as zonas de toque (px do componente).
        int getNumBotoes() const { return (int) vivos.size(); }
        juce::String getBotaoParam (int i) const;
        juce::String getBotaoNome (int i) const { return i >= 0 && i < (int) vivos.size() ? vivos[(size_t) i].nome : juce::String(); }
        juce::Rectangle<float> getBotaoArea (int i) const;
        int getNumPes() const { return pedal != nullptr ? pedal->nPes : 1; }
        juce::Rectangle<float> getPeArea (int i) const;
        int getNumFaders() const { return id == "EQ" ? 7 : 0; }
        juce::Rectangle<float> getFaderArea (int i) const;
        float anguloVu() const;   // graus (-50 a 50)

    private:
        enum class Tipo { nada, botao, pe, chip, forma, sync, fader, menu };   // menu (v0.93): o nome do seletor
        struct Alvo { Tipo tipo = Tipo::nada; int i = -1; };
        Alvo alvoEm (juce::Point<float> naArte) const;
        float escala() const { return (float) getHeight() / altura; }
        juce::Rectangle<float> paraEcra (const desenho::Caixa&) const;
        juce::RangedAudioParameter* param (const juce::String& pid) const;
        juce::String paramDoBotao (int i) const;
        juce::String paramDoPe (int i) const;         // vazio: o Tap do delay
        juce::String paramDaLuz (int i) const;        // vazio: o Tap do delay (pisca)
        bool luzAcesa (int i) const;
        int estadoDoChip (int i) const;               // 1 aceso
        void escolheChip (int i);
        void abreMenuSeletor (int botao);   // (v0.93) as posições do seletor num menu (os modos em grupos)
        void poe (const juce::String& pid, float valor0a1);
        juce::String assinatura() const;

        BactoneProcessor& proc;
        std::function<void (const juce::String&, juce::Component*)> midiMenu;
        juce::String id;
        const desenho::Pedal* pedal = nullptr;
        juce::Image cara, botoes, pe;
        Alvo carregado;
        float inicio = 0.0f;
        bool mexeu = false;
        juce::String mostrado;
        // Os botões à vista: os da tabela (desenhados) ou os da grelha (os outros pedais; com nome).
        struct Vivo { juce::String pid, nome; desenho::Caixa disco, valor; float letra; juce::uint32 cor; };
        std::vector<Vivo> vivos;
        desenho::Caixa areaDeToque (const desenho::Caixa& disco) const;   // pelo menos 44 px no ecrã
    };
}
