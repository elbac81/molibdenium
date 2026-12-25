#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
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
        // Desfaz a última camada sobreposta (só a última, como nos pedais de loop).
        // (v1.12) Carregar outra vez refaz a camada desfeita, enquanto não se sobrepuser outra.
        void undo()  { pending.fetch_or (undoCmd); }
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
        static constexpr int pressCmd = 1, stopCmd = 2, clearCmd = 4, undoCmd = 8;
        void handleCommands();
        void restoreUndo();
        float boundaryGain (int index) const;
        void notaPico (int index, float valor);   // o pico do bocado onde cai a amostra
        void refazPicos();                         // todos de novo (depois de desfazer)
        static constexpr int passoPico = 1024;     // amostras por pico (~21 ms a 48 kHz)

        double rate = 48000.0;
        std::vector<float> buffer, undoBuffer, lado, undoLado;
        double bpmAcerto = 0.0;
        int fechaEm = 0;          // a gravar para lá do toque, até ao compasso (0: não)
        bool desfeito = false;    // a última camada está desfeita (pode refazer-se)
        void fechaGravacao (int comprimento);
        int length = 0, position = 0, fade = 240;   // position: onde se grava a primeira passagem
        double playPos = 0.0;                        // onde se toca (fracionário a meia velocidade)
        int undoStart = 0, undoCovered = 0, lastUndoIndex = -1;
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
