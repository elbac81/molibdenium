#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>
#include "SomArpejo.h"
#include "SintePoli.h"
#include "FftRapida.h"

// Arpejador: ouve a guitarra, mede o andamento por alguns ataques (2 a 8, 3 por omissão), identifica o acorde
// e toca-o em arpejo, em ciclo, num sintetizador interno e em notas MIDI.
//
// Algoritmos (todos clássicos, escritos de raiz, sem bibliotecas de terceiros):
//   - Ataques: dois envelopes do volume, um rápido e um lento. Há um ataque quando o rápido
//     sobe de repente acima do lento e de um limiar absoluto.
//   - Acorde (v0.74): uma janela depois do ataque (para fugir ao ruído da palheta), com janela
//     de Hann e FFT de 16384 pontos. O espetro explica-se como uma soma de notas da guitarra,
//     cada uma com os seus harmónicos, por mínimos quadrados sem valores negativos (NNLS, como
//     no «NNLS chroma» de M. Mauch e S. Dixon, 2010): dá quanto soa cada nota. As notas que
//     soam dão o baixo e um chromagram (12 valores), que se compara com modelos de acordes
//     (maior, menor, sétimas, sus, add9, 6, 9, diminutos, aumentado...), contando o que sobra e
//     as notas do modelo que faltam.
namespace arp
{
    class OnsetDetector
    {
    public:
        void prepare (double sampleRate);
        void reset();
        bool process (float x);   // true na amostra do ataque
        // (v0.75) Há quantas amostras começou a subida do último ataque (o detetor só dispara quando
        // o volume já subiu o bastante; o tempo certo é o início da subida).
        int getRecuo() const { return recuo; }

    private:
        float fast = 0.0f, slow = 0.0f, peak = 0.0f;
        std::vector<float> historia;   // o envelope rápido dos últimos 60 ms
        int historiaPos = 0, recuo = 0;
        bool armed = true;
        float fastAttack = 0.0f, fastRelease = 0.0f, slowAttack = 0.0f, slowRelease = 0.0f;
        int holdoff = 0, holdoffLength = 0;
    };

    struct Chord
    {
        int root = -1;            // classe de nota (0 = Dó/C) ou -1 se não identificou
        int type = -1;            // índice em chordTypes()
        float score = 0.0f;       // semelhança com o modelo (0..1)
        int bassNote = -1;        // nota MIDI mais grave que pertence ao acorde
        std::array<int, 8> notes {};   // notas do arpejo, da mais grave para a mais aguda
        int numNotes = 0;
        // As notas do acorde que se ouviram (v0.74), da mais grave para a mais aguda: o arpejo
        // «Como tocaste» usa-as em vez do acorde arrumado a partir do baixo.
        std::array<int, 8> played {};
        int numPlayed = 0;

        bool isValid() const { return root >= 0 && numNotes > 0; }
        juce::String getName() const;
    };

    struct ChordType
    {
        const char* suffix;
        std::vector<int> intervals;
    };
    const std::vector<ChordType>& chordTypes();

    juce::String noteName (int midiNote, bool withOctave);

    class ChordDetector
    {
    public:
        // (v1.25) As contas fazem-se a ~12 kHz (só interessa até 4,5 kHz): uma FFT de 4096 com os mesmos bins que uma de 16384 a 48 kHz.
        static constexpr int fftOrder = 12;
        static constexpr int fftSize = 1 << fftOrder;
        // A janela analisada: começa 'atrasoSegundos' depois do ataque (fugir ao ruído da palheta)
        // e dura 'janelaSegundos'.
        static constexpr double atrasoSegundos = 0.06;   // (v0.74: era 0,10)
        static constexpr double janelaSegundos = 0.15;

        ChordDetector();
        void prepare (double sampleRate);
        Chord analyse (const float* samples, int numSamples);   // tudo de uma vez, sem alocar memória
        // (v1.25) O mesmo, às fatias, para a thread de áudio: 'comeca' guarda o som e cada 'avanca' faz um bocado pequeno das contas;
        // devolve verdadeiro quando o 'resultado' está pronto. De uma só vez chegava a 60 % do tempo de um bloco de 64 amostras.
        void comeca (const float* samples, int numSamples);
        bool avanca();
        bool aTrabalhar() const { return etapa != 0; }
        const Chord& resultado() const { return acordeFeito; }
        const std::array<float, 12>& getChroma() const { return chroma; }

        // As notas procuradas: do Ré grave (afinação «drop D») ao Mi 3 oitavas acima do Mi grave.
        static constexpr int notaMin = 38, notaMax = 88, numNotas = notaMax - notaMin + 1;
        // Quanto soa cada nota (notaMin + i) na última análise.
        const std::array<float, numNotas>& getAtivacoes() const { return ativ; }

    private:
        void preparaModelos (int comprimento);
        Chord nomeia();   // do que soa ao acorde (a última etapa)
        int etapa = 0, posicao = 0, volta = 0, passoReduz = 4, reduzidas = 0, entradas = 0;
        float maiorEspetro = 0.0f;
        std::vector<float> entrada, filtroReduz;
        Chord acordeFeito;

        FftRapida fft { fftOrder };
        std::vector<float> fftData, spectrum;
        std::array<float, 12> chroma {};
        double rate = 48000.0;

        // Os modelos de cada nota (os harmónicos com a forma da janela de Hann): pares (bin, valor),
        // e a matriz de Gram (os produtos entre modelos), feitos no prepare para a janela do arpejador.
        struct Bin { int k; float v; };
        std::vector<std::vector<Bin>> modelos;
        std::vector<float> gram;
        std::array<float, numNotas> ativ {}, proj {};
        int comprimentoModelos = 0;
    };

    class Arpeggiator
    {
    public:
        enum class State { off = 0, listening = 1, playing = 2 };
        enum class Pattern { up = 0, down = 1, upDown = 2, random = 3, twoOctaves = 4,
                             converge = 5, diverge = 6, pedal = 7 };   // (v0.76) de fora para dentro, de dentro para fora, baixo alternado

        // (v0.76) O que faz cada passo do sequenciador: toca, toca mais forte, prolonga a nota de
        // antes, ou fica calado. (v0.85) Ratchet: 2 ou 3 notas no mesmo passo; talvez: toca com a
        // probabilidade 'chance'.
        enum class Passo : int { nota = 0, acento = 1, ligado = 2, pausa = 3, ratchet2 = 4, ratchet3 = 5, talvez = 6 };
        static constexpr int numTiposPasso = 7;

        // (v0.85) Ritmo euclidiano: 'hits' notas espalhadas o mais igual possível por 'n' passos,
        // rodadas 'rodar' passos para a direita. hits = 0: desligado (todos os passos contam).
        static bool euclidiano (int i, int hits, int n, int rodar);
        // O passo como soa: com o euclidiano ligado, os passos fora do ritmo calam-se e os de dentro
        // que estavam em pausa ou ligados tocam uma nota.
        static Passo passoEfetivo (const std::array<Passo, 16>& passos, int i, int n, int hits, int rodar);
        static constexpr int maxPassos = 16;

        // De onde vem o andamento: dos ataques, de batidas no botão Tap, ou do anfitrião (DAW).
        enum class TempoSource { attacks = 0, tap = 1, host = 2 };

        struct Settings
        {
            bool enabled = false;
            Pattern pattern = Pattern::up;
            int stepsPerBeat = 2;    // 2 colcheias, 4 semicolcheias, 3 tercinas, 1 semínimas
            float swing = 0.0f;      // 0..1: atrasa as notas pares até 1/3 do passo (shuffle de tercina)
            float gate = 0.8f;       // duração de cada nota, em fração do passo (0,1 a 1)
            int wave = 0;            // som (SomArpejo::Som): pluck, quadrada, dente de serra, sino, pad, baixo, órgão, lead
            int poli = -1;           // (v1.27) um dos sons do Synth polifónico (SintePoli), em vez do 'wave'; -1: nenhum
            int leve = 0;            // o degrau de poupança dele
            float tone = 6.0f;       // brilho do som (0..10)
            float synthGain = 0.3f;
            double hostBpm = 0.0;    // > 0: segue o andamento do anfitrião
            int attacksNeeded = 3;   // quantos ataques ouve antes de começar (2 a 8); 1 (v1.27): arranca ao primeiro acorde, com o último
                                     // andamento (ou 120), e passa ao de quem toca quando ouvir três palhetadas a tempo
            bool comoTocado = false; // (v0.74, o processador põe «Como tocaste» de origem)
            bool seguir = false;     // (v0.75) o andamento segue as palhetadas a tocar (o processador liga-o de origem)
            int oitavas = 1;         // (v0.76) 1 a 4: o padrão corre as notas nestas oitavas
            int numPassos = 16;      // (v0.76) o sequenciador: quantos passos antes de voltar ao 1.º
            std::array<Passo, maxPassos> passos {};   // (todos «nota» de origem: como antes)
            // (v0.85) A3: probabilidade dos passos «talvez», o ritmo euclidiano e o humanizar
            // (0..1: até 12 ms de atraso ao acaso e a força +-25 %).
            float chance = 0.5f;
            int euHits = 0, euRodar = 0;
            float humano = 0.0f;
        };

        void prepare (double sampleRate, int maxBlockSize);

        // Uma batida de Tap neste bloco, na amostra 'offsetInBlock'. Chamar antes de process(),
        // por ordem. Duas ou mais batidas seguidas dão o andamento; depois basta tocar o acorde uma vez.
        void tap (int offsetInBlock);
        void poeBpm (double bpm) { bpmPedido = (float) bpm; }   // (v1.10) o andamento escrito à mão vale como um Tap (qualquer thread)

        // in: a guitarra (mono). out/outDir: o sintetizador é SOMADO aqui (outDir nulo: mono, a média
        // dos dois lados). midiOut: recebe as notas.
        void process (const float* in, float* out, float* outDir, int numSamples, juce::MidiBuffer& midiOut, const Settings& settings);
        void process (const float* in, float* out, int numSamples, juce::MidiBuffer& midiOut, const Settings& settings)
        {
            process (in, out, nullptr, numSamples, midiOut, settings);
        }

        // Estado para a interface (lido noutra thread).
        struct Status
        {
            State state = State::off;
            int attacks = 0;
            int attacksNeeded = 3;
            float bpm = 0.0f;
            int taps = 0;   // quantas vezes o Tap deu um andamento novo (para o delay o seguir em Livre)
            TempoSource source = TempoSource::attacks;
            Chord chord;
        };
        Status getStatus() const;
        int getPassoAtual() const { return uiPasso.load(); }   // (v0.76) o passo que soou por último (-1 parado)

        static constexpr int midiChannel = 1;

    private:
        void startCapture (juce::int64 when);
        void feedCapture (const float* in, int numSamples, juce::int64 blockStart);
        void onAttack (juce::int64 when);
        bool aprende (juce::int64 when, bool captura);   // conta a palhetada; true quando elas dão um andamento
        void startStep (int offsetInBlock, juce::MidiBuffer& midiOut, float synthGain);
        void stopNotes (juce::MidiBuffer& midiOut, int offset);
        void onTap (juce::int64 when);
        int nextNote();
        bool tempoIsFixed() const { return source != TempoSource::attacks; }

        double rate = 48000.0;
        juce::int64 now = 0;
        State state = State::off;

        OnsetDetector onsets;
        ChordDetector detector;
        Chord chord;

        // Ataques para o andamento.
        static constexpr int maxAttacks = 8;
        std::array<juce::int64, maxAttacks> attackTimes {};
        int attacksNeeded = 3;
        int numAttacks = 0;
        double beatSamples = 0.0;
        TempoSource source = TempoSource::attacks;

        // Tap: batidas pendentes deste bloco e as últimas batidas.
        std::array<int, 16> pendingTaps {};
        int numPendingTaps = 0;
        std::array<juce::int64, 4> tapTimes {};
        int numTaps = 0;
        juce::Random random { 12345 };
        int lastRandom = -1;

        // Captura do acorde.
        std::vector<float> capture;
        juce::int64 captureStart = -1;
        int captured = 0;
        void novoAcorde (const Chord& found, bool depoisDeAtaque);

        // (v0.74) A tocar, também se analisa de tempos a tempos o que soa (trocas de acorde sem um
        // ataque claro): o som mais recente numa memória circular. Um acorde diferente só entra se
        // aparecer duas vezes seguidas.
        std::vector<float> recente;
        int recentePos = 0;
        juce::int64 proximaRevisao = -1, ultimoAtaque = -1;
        bool analiseDoAtaque = false;   // a que está a correr às fatias
        Chord candidato;
        bool comoTocado = true;

        // (v0.75) Seguir quem toca: um tempo da grelha ('ancora', avança a cada tempo) e a última
        // palhetada que acertou o andamento. Cada palhetada perto de um meio tempo da grelha puxa a
        // fase um pouco para ela e o andamento para o intervalo desde a anterior.
        bool seguir = false;
        // (v1.27) «Ao 1.º acorde»: a tocar com o andamento de arranque, à espera de três palhetadas a tempo.
        bool aoPrimeiro = false, provisorio = false;
        double ultimoEncosto = 0.0;   // a última palhetada a que a grelha se encostou
        double ancora = 0.0;
        double ultimaSeguida = -1.0;
        void segue (juce::int64 when);

        // Arpejo.
        Pattern pattern = Pattern::up;
        int stepsPerBeat = 2, wave = 0;
        float swing = 0.0f, gate = 0.8f;
        bool oddStep = false;   // a próxima nota é a "par" do swing
        double nextStep = 0.0;
        int step = 0;
        // (v0.76) Sequenciador e oitavas.
        int oitavas = 1, numPassos = 16, passo = 0;
        std::array<Passo, maxPassos> passos {};
        int midiNoteOn = -1;
        juce::int64 midiNoteOffAt = -1;
        // (v0.85) A3.
        float chance = 0.5f, humano = 0.0f;
        int euHits = 0, euRodar = 0;
        juce::Random acaso { 777 };   // à parte do 'random' do padrão Aleatório
        struct Pendente { juce::int64 quando = 0; int nota = 0, duracao = 1; float ganho = 1.0f; bool ativa = false; };
        std::array<Pendente, 4> pendentes {};
        void toca (int offset, juce::MidiBuffer& midiOut, int nota, float ganho, int duracao);

        // (v0.84) O sintetizador: polifónico e em estéreo (SomArpejo.h).
        SomArpejo som;
        // (v1.27) Os sons do Synth, tocados à mão. O ganho iguala-os ao Pluck de sempre (medido, ver o ganhoPoli).
        synth::SintePoli poli;
        int somPoli = -1, somPoliSoa = 0;
        static float ganhoPoli (int som);
        void rendePoli (float* out, float* outDir, int de, int ate, const Settings& settings);

        // Para a interface.
        std::atomic<int> uiState { 0 }, uiAttacks { 0 }, uiAttacksNeeded { 3 }, uiSource { 0 }, uiRoot { -1 }, uiType { -1 }, uiBass { -1 }, uiNumNotes { 0 };
        std::atomic<float> bpmPedido { 0.0f };
        std::atomic<float> uiBpm { 0.0f };
        std::atomic<int> uiTaps { 0 }, uiPasso { -1 };
        std::array<std::atomic<int>, 8> uiNotes {};
        void publish();
    };
}
