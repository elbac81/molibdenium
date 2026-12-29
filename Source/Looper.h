#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>
#include <memory>

// Looper, como um pedal de loop com um só botão (v1.12: em estéreo, com o fecho acertado ao compasso e refazer):
//   vazio -> (botão) a gravar -> (botão) a tocar -> (botão) a sobrepor -> (botão) a tocar -> ...
//   Parar: o loop fica guardado e em silêncio; o botão volta a tocá-lo do início.
//   Apagar: esvazia o loop.
// Os comandos vêm de qualquer thread (interface ou MIDI) e são aplicados na thread de áudio.
namespace loop
{
    class Looper
    {
    public:
        enum class State { empty = 0, recording = 1, playing = 2, overdubbing = 3, stopped = 4 };

        void prepare (double sampleRate, double maxSeconds);

        void press() { pending.fetch_or (pressCmd); }
        void stop()  { pending.fetch_or (stopCmd); }
        void clear() { pending.fetch_or (clearCmd); }
        // Desfaz a última camada sobreposta; (v1.23) outra vez, a que está antes dela, até à primeira gravação (as que couberem na memória
        // de desfazer: 2 minutos de som sobreposto ao todo). Sem mais nada para desfazer, refaz (v1.12), enquanto não se sobrepuser outra.
        void undo()  { pending.fetch_or (undoCmd); }
        void redo()  { pending.fetch_or (redoCmd); }   // (v1.23) volta uma camada desfeita
        bool canUndo() const { return uiCanUndo.load(); }
        bool canRedo() const { return uiCanRedo.load(); }
        // (v1.12) O andamento, para o fecho do loop cair no compasso (0: fecha onde se carregou). Com ele, a primeira gravação fica com um
        // número inteiro de compassos de 4 tempos (ou de tempos, se for mais curta do que um compasso): acabada cedo, continua a gravar
        // até lá; acabada tarde, corta. Chama-se na thread de áudio, antes do process.
        void setTempo (double bpm) { bpmAcerto = bpm; }
        int fechoAcertado (int amostras) const;   // (pública para os testes)
        // Meia velocidade: o loop toca uma oitava abaixo e com o dobro da duração. O que se
        // sobrepuser a meia velocidade fica uma oitava acima quando voltar à velocidade normal.
        void setHalfSpeed (bool half) { halfSpeed = half; }
        bool isHalfSpeed() const { return halfSpeed.load(); }

        // (v1.23) Ao contrário: o loop toca (e grava) de trás para a frente. A sobrepor, a volta só muda quando a camada acaba.
        void setAoContrario (bool c) { aoContrario = c; }
        // (v1.23) Quanto perdem as camadas antigas a cada volta a sobrepor (0: nada, como sempre; 1: ficam só as novas).
        void setDesgaste (float d) { desgastePedido = juce::jlimit (0.0f, 1.0f, d); }
        // (v1.23) Parar em quantos segundos (0: logo). A desvanecer, parar outra vez pára logo; o botão volta a subir o loop.
        void setSaida (float segundos) { saidaSeg = juce::jmax (0.0f, segundos); }
        bool aDesvanecer() const { return uiASair.load(); }

        // (v1.23) O loop num ficheiro. Fora da thread de áudio. guarda: uma cópia do loop (esquerda e direita); falso se não há loop.
        // carrega: o loop novo entra no próximo bloco, parado (ou a tocar, se um já tocava), sem nada para desfazer; à taxa da placa.
        bool guarda (juce::AudioBuffer<float>& saida) const;
        bool carrega (const juce::AudioBuffer<float>& som);
        double getSampleRate() const { return rate; }

        // io: o som que entra no looper; o loop é SOMADO aqui. level: volume do loop (ganho).
        void process (float* io, int numSamples, float level) { process (io, nullptr, numSamples, level); }
        // Em estéreo: meio e lado (L = meio + lado, R = meio − lado), como o resto da cadeia; side pode ser nullptr.
        void process (float* mid, float* side, int numSamples, float level);

        State getState() const { return (State) uiState.load(); }
        // As camadas que o loop tem (a primeira gravação conta 1; cada sobreposição mais 1).
        int getLayers() const { return uiLayers.load(); }
        double getLengthSeconds() const { return uiLength.load() / rate; }
        double getPositionSeconds() const { return uiPosition.load() / rate; }
        // A forma de onda (v0.83, para o ecrã): 'n' picos (0 a 1) ao longo do loop, do início ao fim
        // (a gravar, do que já se gravou). Lê-se de qualquer thread; aproximada (não trava o áudio).
        void picos (float* saida, int n) const;

    private:
        static constexpr int pressCmd = 1, stopCmd = 2, clearCmd = 4, undoCmd = 8, redoCmd = 16;
        void handleCommands();
        float boundaryGain (int index) const;
        void notaPico (int index, float valor);   // o pico do bocado onde cai a amostra
        void refazPicos();                         // todos de novo (depois de desfazer)
        static constexpr int passoPico = 1024;     // amostras por pico (~21 ms a 48 kHz)

        double rate = 48000.0;
        std::vector<float> buffer, undoBuffer, lado, undoLado;
        // (v1.23) As camadas que se podem desfazer: cada uma guarda, seguidas na memória de desfazer (circular), só as amostras por onde
        // passou, tal como estavam antes. Quando não cabe mais, a mais antiga deixa de se poder desfazer.
        struct Camada { int inicio = 0, sentido = 1, quantas = 0, onde = 0; };
        static constexpr int maxCamadas = 64;
        std::array<Camada, (size_t) maxCamadas> pilha {};
        int numPilha = 0, feitas = 0, usado = 0;     // as de 'feitas' para cima estão desfeitas
        void abreCamada (int inicio);
        void esqueceAMaisAntiga();
        void trocaCamada (const Camada&);            // o que está no loop com o que se guardou: desfaz, e outra vez refaz
        void esqueceCamadas() { numPilha = feitas = usado = 0; }
        std::atomic<bool> aoContrario { false }, uiASair { false };
        int sentido = 1;
        float desgastePedido = 0.0f, saidaSeg = 0.0f, saidaGanho = 1.0f;
        bool aSair = false;
        juce::SmoothedValue<float> escrita, desgaste;   // a camada entra e sai em 5 ms (sem estalos no loop)
        // (v1.23) A emenda: os 5 ms que se tocaram a seguir ao fim do loop passam para o princípio dele, e a volta não tem buraco.
        bool emendado = false, primeiraVolta = false;
        int emendaPos = 0, emendaFim = 0;
        void emenda (float m, float s);
        // Desfazer e refazer trocam o som de repente: a diferença para onde ele ia desaparece em ~20 ms.
        bool trocou = false;
        float tapaM = 0.0f, tapaS = 0.0f, ultimoM = 0.0f, ultimoS = 0.0f, antesM = 0.0f, antesS = 0.0f, tapaDesce = 0.99f;
        void acabou();                               // parou de vez: volta ao princípio
        struct Entrada { std::vector<float> meio, lado, picos; int comprimento = 0; };
        Entrada entrada;
        std::atomic<int> entradaEstado { 0 };        // 0 livre, 1 à espera do áudio, 2 a trocar
        juce::CriticalSection trinco;                // só entre as threads de fora do áudio
        void recebeEntrada();
        double bpmAcerto = 0.0;
        int fechaEm = 0;          // a gravar para lá do toque, até ao compasso (0: não)
        void fechaGravacao (int comprimento);
        int length = 0, position = 0, fade = 240;   // position: onde se grava a primeira passagem
        double playPos = 0.0;                        // onde se toca (fracionário a meia velocidade)
        int lastUndoIndex = -1;
        std::atomic<bool> halfSpeed { false }, uiCanUndo { false }, uiCanRedo { false };
        State state = State::empty;
        int layers = 0;
        juce::SmoothedValue<float> playGain;
        std::unique_ptr<std::atomic<float>[]> picosGuardados;
        int numPicos = 0;
        std::atomic<int> pending { 0 }, uiState { 0 }, uiLength { 0 }, uiPosition { 0 }, uiLayers { 0 };
    };

    // O modo de um só botão (v0.37, para um pedal MIDI; decidido pelo Filipe): uma só mensagem MIDI
    // faz tudo. O toque age logo ao carregar (o tempo do loop não fica atrasado):
    //   toque           - o ciclo de sempre: gravar -> tocar -> sobrepor -> tocar -> sobrepor...
    //                     (parado: volta a tocar do início);
    //   dois toques     - (o segundo até 0,4 s depois do primeiro) param; o que o primeiro começou
    //                     desfaz-se: uma camada a sobrepor sai, uma gravação acabada de começar apaga-se;
    //   segurar 1 s     - desfaz a última camada (a que o toque fechou, ou a que acabou de abrir);
    //   segurar 2 s     - apaga o loop.
    // Segurar só conta quando o controlador diz que se largou (nota com note off, ou um CC que manda
    // 0 ao largar): enquanto não se vir um largar, os toques longos não fazem nada.
    // Não reserva memória: corre na thread de áudio (o tempo em segundos vem do processador).
    class BotaoUnico
    {
    public:
        enum Acao { nada = 0, carrega = 1, para = 2, desfaz = 4, apaga = 8 };
        static constexpr double duploToque = 0.4, segurarDesfaz = 1.0, segurarApaga = 2.0;

        // Devolvem as ações a fazer (Acao, somadas), pela ordem: desfaz, apaga, para, carrega.
        int carregou (double t, Looper::State estado);
        int largou (double t);
        int avanca (double t);   // a cada bloco: os toques longos
        void esquece() { premido = false; tUltimo = -100.0; }

    private:
        bool premido = false, largaVisto = false, segurarBloqueado = false;
        double tPremido = 0.0, tUltimo = -100.0;
        int nivelSegurar = 0;
        Looper::State antes = Looper::State::empty;
    };

    // Aplica as ações do BotaoUnico a um looper.
    void aplica (Looper&, int acoes);

    // Metrónomo: um clique curto em cada tempo, mais agudo no primeiro de cada quatro.
    class Metronome
    {
    public:
        void prepare (double sampleRate);
        // Soma o clique em todos os canais de 'buffer'. bpm <= 0 não toca.
        void process (juce::AudioBuffer<float>& buffer, int numSamples, bool on, double bpm, float level);
        void restart() { samplesToBeat = 0.0; beat = 0; tempos = 0; }
        // (v1.08) Onde vai, em tempos desde que se ligou, no início do próximo bloco (negativo: parado).
        double posicao (double bpm) const { return wasOn && bpm > 0.0 ? juce::jmax (0.0, (double) tempos - samplesToBeat * bpm / (60.0 * rate)) : -1.0; }

    private:
        double rate = 48000.0, samplesToBeat = 0.0, phase = 0.0, increment = 0.0;
        juce::int64 tempos = 0;   // os cliques já dados
        int beat = 0, clickLeft = 0, clickLength = 0;
        float clickEnv = 0.0f, clickDecay = 0.0f;
        bool wasOn = false;
    };
}
