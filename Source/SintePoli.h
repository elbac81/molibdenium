#pragma once

#include "OuvidoCordas.h"
#include <atomic>

// O sintetizador polifónico da guitarra (v1.26, pedido do utilizador: «quero um synth muito melhor do que este» e «muito mais sons e muito
// melhores»). O OuvidoCordas diz que notas soam, em acordes também, e cada uma põe a tocar uma voz inteira, em estéreo. Tudo escrito de raiz, com
// técnicas publicadas:
//   - cada som tem até duas camadas, cada uma com o seu oscilador, filtro, dois envelopes e ondulação;
//   - osciladores: serras, pulso e triângulo com PolyBLEP (V. Välimäki e A. Huovilainen, 2007), vários por nota; sync; FM de dois e de quatro
//     operadores (J. Chowning, 1973); órgão por soma de sinusoides; corda dedilhada (K. Karplus e A. Strong, 1983, com D. Jaffe e J. Smith, 1983);
//     voz, por três formantes (G. Peterson e H. Barney, 1952); sopro;
//   - filtros: a escada de 24 dB (forma TPT, V. Zavalishin) com a entrada a saturar, e um de estado (passa-banda e passa-alto);
//   - efeitos: saturação, conjunto, chorus, phaser, altifalante rotativo, eco, e um espaço com oito atrasos modulados (J.-M. Jot, 1991).
// As vozes seguem os bends e o vibrato pela altura fina de cada corda, e a força da palhetada. Não reserva memória depois do prepare.
namespace synth
{
    class SintePoli
    {
    public:
        static constexpr int numVozes = 8, numCategorias = 7;
        struct Ajustes
        {
            int som = 0;
            float brilho = 5.0f;        // 0..10 (5: o do som)
            float ataque = 0.0f;        // 0..10: o tempo a entrar (0: o do som)
            float larga = 5.0f;         // 0..10: quanto fica depois de a corda parar (5: o do som)
            float sustentacao = 0.8f;   // 0..1: 0 morre com a corda, 1 fica
            float espaco = 5.0f;        // 0..10 (5: o do som)
            int oitava = 0;             // -1, 0, 1
            float toque = 5.0f;         // 0..10: quanto a força da palhetada muda o som (5: o do som; 0: sempre igual)
            float cresce = 0.0f;        // 0..10: o som abre-se e ganha vibrato enquanto a nota dura
            bool igual = false;         // (v1.28) os sons todos ao mesmo volume; falso: o de cada um até à v1.27 (os sons guardados)
            int leve = 0;               // 0 tudo; 1 e 2 poupam o processador (menos osciladores por nota e menos vozes), só nas notas que começam
        };
        static int numSons();
        static const char* nomeDoSom (int som);
        static int categoriaDoSom (int som);
        static const char* nomeDaCategoria (int categoria);

        // (v1.27) Também se toca à mão, para o arpejador: com 'aMao' não ouve a guitarra (nem faz essas contas) e toca só o que se mandar pelo 'nota'.
        void prepare (double sampleRate, bool aMao = false);
        void reset();
        // guitarra: nulo quando se toca à mão.
        void process (const float* guitarra, float* esquerda, float* direita, int numSamples, const Ajustes& a);
        // Uma nota MIDI, com esta força (0..1), a soar 'duracao' amostras antes de largar. Começa na fatia seguinte (até 0,3 ms).
        void nota (int notaMidi, float forca, int duracao);
        void larga();          // abafa tudo o que soa (~30 ms)
        bool aSoar() const;    // há vozes, notas à espera ou cauda
        int notasASoar() const { return quantas.load (std::memory_order_relaxed); }
        const OuvidoCordas& getOuvido() const { return ouvido; }

        enum Osc { nada = 0, serras, pulso, triangulo, ondaSeno, sync, fm2, fm4, orgao, corda, voz, sopro };
        enum Filtro { escada = 0, banda, alto, aberto };
        struct Camada
        {
            Osc osc = nada;
            float nivel = 1.0f, semitons = 0.0f;
            int uni = 1;
            float abre = 0.0f, largo = 0.7f;                 // cents, e quanto se espalham pelo estéreo
            float p1 = 0.0f, p2 = 0.0f, p3 = 0.0f;            // pulso: largura, quanto anda | sync: razão, envelope | fm: razão, índice, queda (s) |
                                                              // órgão: registo | corda: brilho, duração (s) | voz: vogal de, até
            float sub = 0.0f, ruido = 0.0f;
            float a = 0.01f, d = 1.0f, s = 0.8f, r = 0.3f;     // o volume
            Filtro filtro = escada;
            float corte = 2000.0f, segue = 0.5f, env = 0.0f, fa = 0.01f, fd = 0.5f, fs = 0.2f, reso = 0.1f, forca = 0.8f;
            float vel = 0.3f, velFiltro = 0.5f;               // quanto a força da palhetada conta
            float lfoHz = 5.3f, lfoTom = 0.0f, lfoFiltro = 0.0f, lfoVolume = 0.0f, lfoEntra = 0.6f;
        };
        struct Receita
        {
            const char* nome;
            int categoria;
            Camada a, b;
            int quais = 0;                                    // 0 todas, 1 só a mais grave, 2 só a mais forte
            float transpoe = 1.0f, desliza = 0.0f;            // (s: o portamento dos sons de uma nota)
            float satura = 0.0f, conjunto = 0.0f, chorus = 0.0f, phaser = 0.0f, rotor = 0.0f, eco = 0.0f, ecoS = 0.36f, espaco = 0.3f, tamanho = 0.86f;
            float ganho = 1.0f;
        };

    private:
        static const std::vector<Receita>& receitas();
        struct VozCamada
        {
            std::array<float, 7> fase {}, dt {}, pe {}, pd {}, largura {};
            std::array<float, 2> indice { -1.0f, -1.0f };
            float faseSub = 0.0f, m1 = 0.0f, m2 = 0.0f, razao = 0.0f;
            double lfo = 0.0;
            float env = 0.0f, envF = 0.0f, envM = 1.0f, volume = 1.0f, volumeSoa = 0.7f;
            float G = 0.1f, g = 0.1f, k = 0.0f, inv = 1.0f, florido = 0.0f;   // florido: o Crescer, 0 a 1
            int etapa = 0, etapaF = 0;
            std::array<float, 4> esq {}, dir {};
            std::array<std::array<float, 2>, 6> formantes {};
            std::array<float, 3> gForm {};
            int escreve = 0, anel = 0;                        // a corda (anel: o comprimento da linha em uso; 0 antes da primeira nota)
            float atraso = 100.0f, lpC = 0.0f, perda = 0.995f, ultimo = 0.0f, salto = 0.0f;
            bool cola = false;                                // dedilhada outra vez: junta-se ao que soava, sem degrau
        };
        struct Voz
        {
            bool viva = false, solta = false;
            int nota = -1, idade = 0, tetoUni = 7;
            int segura = 0;             // à mão: as amostras até largar
            float maisCurto = 100.0f;   // à mão: o maior ataque que cabe na nota (s)
            bool abafa = false;
            float hz = 220.0f, alvo = 220.0f, forca = 1.0f, vel = 0.7f, nivel = 0.0f, pan = 0.0f, pico = 0.0f, corda = 1.0f, deriva = 0.0f;
            std::array<VozCamada, 2> c;
        };
        void atribui (const Receita&, const Ajustes&);
        void ataca (Voz&, const Receita&, bool deNovo, float vel);
        Voz* vozLivre (const std::array<bool, numVozes>& ocupada, int cabem);
        void tocaPedidas (const Receita&, const Ajustes&);
        struct Pedida { int nota = 0, duracao = 0; float forca = 0.0f; };
        std::array<Pedida, 8> pedidas {};
        int numPedidas = 0;
        bool aMao = false;
        float cauda = 0.0f;                                  // o que ainda sai, a decair devagar
        bool tocaCamada (Voz&, int qual, const Camada&, const Ajustes&, int n, float* e, float* d);   // falso quando já não soa
        void acerta (Voz&, VozCamada&, const Camada&, const Ajustes&);
        void efeitos (const Receita&, const Ajustes&, float& e, float& d);
        static float le (const std::vector<float>& linha, int pos, float atraso);
        float acaso();
        // (v1.27) As constantes «por amostra» e «por fatia» acertadas à taxa da placa: a 48 kHz são as de sempre; a outra taxa dão o mesmo
        // corte em Hz e o mesmo tempo. Antes, a 96 kHz as cordas dedilhadas brilhavam +7 a +11 dB nos agudos (e a 44,1 kHz, +3 a +4).
        float corteDaTaxa (float k) const;   // um passa-baixo de um polo (y += k (x - y)) com a mesma curva em Hz
        float suaveDaTaxa (float k) const;   // um alisamento com o mesmo tempo
        float caiDaTaxa (float g) const;     // um decaimento (x *= g) com o mesmo tempo
        struct DaTaxa
        {
            float rotor = 0.09f, ecoSuave = 0.0005f, ecoLp = 0.35f, espacoSuave = 0.0005f, redeLp = 0.42f, redeHp = 0.006f, geral = 0.0015f;
            float geralCai = 0.99998f, caudaCai = 0.9998f, saltoCai = 0.97f, altura = 0.1f, largura = 0.3f;
            float ruido = 1.0f;   // o ruído branco tem a mesma força por Hz (a 96 kHz espalhava-se pelo dobro da banda)
            float mod = 1.0f;     // a taxa a dividir por 48 kHz: a ondulação do espaço com a mesma largura em tempo
        } daTaxa;

        double rate = 48000.0;
        OuvidoCordas ouvido;
        std::array<Voz, numVozes> vozes;
        std::vector<float> cordas;                          // as linhas das cordas dedilhadas (uma por voz e camada)
        int cordaTamanho = 0, cordaCurta = 0;   // a linha de cada corda, e a parte que as notas acima de ~33 Hz usam
        std::array<int, OuvidoCordas::numNotas> falta {}, desde {};
        std::array<bool, OuvidoCordas::numNotas> ligada {};
        int somAgora = 0, naFatia = 0;
        bool haNotas = false;
        float somGanho = 1.0f;                               // mudar de som: sai em 8 ms e volta
        float guitarraEnv = 0.0f, geral = 0.0f, geralAlvo = 0.0f, dcE = 0.0f, dcD = 0.0f;
        juce::uint32 sorte = 1;
        // os efeitos
        std::vector<float> linha, ecoE, ecoD;
        int linhaPos = 0, ecoPos = 0;
        double lento = 0.0, rapido = 0.0, chorusFase = 0.0, phaserFase = 0.0, rotorFase = 0.0, graveFase = 0.0;
        std::array<float, 12> phaserS {};
        float phaserFbE = 0.0f, phaserFbD = 0.0f, phaserA = 0.0f, rotorLp = 0.0f, ecoLpE = 0.0f, ecoLpD = 0.0f;
        float phaserDe = -1.0f;                 // (v1.27) o phaserA com que se fizeram os coeficientes
        std::array<float, 2> phaserC {};
        std::array<std::vector<float>, 8> rede;
        std::array<int, 8> redePos {};
        std::array<float, 8> redeLp {}, redeHp {};
        std::array<double, 4> redeFase {};
        std::array<std::vector<float>, 4> difusa;
        std::array<int, 4> difusaPos {};
        float espacoNow = 0.0f, ecoNow = 0.0f;
        int faltaMod = 0;
        std::array<float, 4> redeMod {};
        std::atomic<int> quantas { 0 };
    };
}
