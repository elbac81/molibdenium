#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <complex>
#include <vector>

// O amp nativo: um amplificador de válvulas modelado no próprio programa, sem modelo NAM, com três
// canais (Clean, Crunch, Lead). Escolhe-se em cada canal em vez de um modelo NAM; a cabine continua
// a ser a IR do canal, como com um NAM. Feito a partir do que está publicado (ver docs/dsp/05-amp-nativo.md):
//   - os andares de pré-amplificação são triodos 12AX7 com o modelo de N. Koren (1996) resolvido
//     contra a reta de carga (curva estática numa tabela, feita uma vez no arranque), com a
//     corrente de grelha a prender os picos positivos e a carregar o condensador de acoplamento
//     ("bias shift" / "blocking", como em Pakarinen e Yeh, "A review of digital techniques for
//     modeling vacuum-tube guitar amplifiers", CMJ 2009, e em Macak, 2012);
//   - entre os andares, os condensadores de acoplamento (passa-altos), o condensador do cátodo (o
//     ganho cai nos graves quando não desacopla tudo) e a capacidade de Miller (passa-baixo);
//   - o tone stack passivo de graves/médios/agudos, com a função de transferência de D. Yeh e
//     J. O. Smith ("Discretization of the '59 Fender Bassman tone stack", DAFx 2006), discretizada
//     pela transformação bilinear; cada canal tem os seus componentes;
//   - o andar de potência push-pull (quase simétrico, com um pouco de distorção de cruzamento) com a
//     fonte a ceder ("sag"), o transformador de saída (o fluxo no núcleo satura nos graves com nível
//     alto) e a carga de um altifalante (o pico de impedância da ressonância e a subida nos agudos),
//     dentro da realimentação negativa: a Presença e a Ressonância tiram realimentação nos agudos e à
//     volta dos 90 Hz, e aí o som segue a impedância do altifalante, como num amp a sério.
// As curvas passam por anti-aliasing por antiderivada (de 2.ª ordem nos triodos) e tudo o que distorce corre
// sobreamostrado (4x; 2x na poupança de CPU), com os filtros de meia banda do JUCE, como o Overdrive.
namespace ampnativo
{
    // A curva estática de um andar de triodo: a saída (volts na placa, em relação ao repouso) pelo
    // que chega à grelha (volts, em relação ao repouso), as suas antiderivadas e a corrente de grelha.
    // Linear por troços na tabela; as antiderivadas são as integrais exatas disso (quadrática e
    // cúbica por troços).
    struct Curva
    {
        double xMin = -1.0, h = 1.0, inv = 1.0;
        int n = 0;
        std::vector<double> f, F, F2, ig, G;

        double valor (double x) const;
        double primitiva (double x) const;
        double grelha (double x) const;   // corrente de grelha, em A
        // De uma vez (o mesmo troço da tabela): a 1.ª e a 2.ª antiderivadas da curva e a antiderivada da
        // corrente de grelha (fora da tabela, a curva segue a direito e a corrente fica a da ponta).
        void primitivas (double x, double& p1, double& p2, double& pg) const;
        double ganho() const;             // o ganho com pouco sinal (negativo: inverte)
        void integra();                   // faz as antiderivadas a partir de f (e de ig)
    };

    // Um andar de triodo 12AX7: alimentação, resistência da placa e do cátodo.
    struct Triodo
    {
        double bMais = 250.0, rp = 100.0e3, rk = 1.5e3;
        bool desacoplado = true;   // com condensador no cátodo grande: o cátodo fica parado no repouso
        double rs = 68.0e3;        // o que alimenta a grelha (a placa do andar anterior e a resistência de grelha)
    };

    // O modelo de N. Koren para o 12AX7 (corrente de placa, em A).
    double correnteKoren (double egk, double epk);
    Curva fazCurva (const Triodo& t, double xMax = 60.0, int pontos = 4097);
    // Uma curva qualquer, de -xMax a xMax.
    Curva fazCurvaDe (double (*fn) (double, double, double), double p1, double p2, double xMax, int pontos);

    // O tone stack: resistências e condensadores (R1 agudos, R2 graves, R3 médios, R4 a de baixo).
    struct Componentes { double r1, r2, r3, r4, c1, c2, c3; };
    // Os coeficientes analógicos (b[0..3] e a[0..3], em potências de s) com os potenciómetros a t, m, l (0..1).
    void toneAnalogico (const Componentes& c, double t, double m, double l, double b[4], double a[4]);
    // A transformação bilinear de um filtro de 3.ª ordem (coeficientes em potências de s), normalizada.
    void bilinear3 (const double b[4], const double a[4], double fs, double B[4], double A[4]);

    // O altifalante visto pelo andar de potência (Re = 1): a ressonância nos graves (frequência, Q e
    // o pico, em Re), a bobina (onde a impedância sobe nos agudos e o teto) e a impedância de saída do
    // andar sem realimentação. cargaAnalogica dá a tensão no altifalante, normalizada a 1 kHz.
    struct Carga { double ressHz, q, pico, bobinaHz, teto, zo; };
    void cargaAnalogica (const Carga& k, double b[4], double a[4]);

    // A posição do potenciómetro do Drive (a fração que passa, 0..1) para o botão de 0 a 10: a curva A
    // de sempre de 4 para cima e, abaixo, uma que não desce até quase cortar (v0.43).
    double posicaoDrive (float botao);

    // A resposta do tone stack (dB) a 'hz', com os botões de 0 a 10 como o amp os usa.
    double respostaTone (int canal, float graves, float medios, float agudos, double hz, int variante = 0);

    class Amp
    {
    public:
        enum Canal { clean = 0, crunch = 1, lead = 2 };
        static constexpr int numCanais = 3;
        // Duas variações de cada canal (0 = A, a de origem; 1 = B): Clean redondo / médio, Crunch
        // clássico / apertado, Lead moderno / vintage. Escolhem-se ao construir.
        static constexpr int numVariantes = 2;

        // Os botões, de 0 a 10. Drive: o ganho do pré (o potenciómetro de volume entre os andares);
        // Graves/Médios/Agudos: o tone stack; Presença e Ressonância: a realimentação do andar de
        // potência; Potência: quanto o pré empurra o andar de potência (mais saturação e "sag").
        struct Botoes
        {
            float drive = 4.0f, graves = 5.0f, medios = 5.0f, agudos = 5.0f;
            float presenca = 5.0f, ressonancia = 5.0f, potencia = 5.0f;
            // O ruído das válvulas (v0.42), de 0 (nenhum: silêncio digital e sem contas) a 10: o chiado
            // (o ruído térmico e de disparo do primeiro triodo, que os andares seguintes amplificam) e
            // o zumbido da corrente (50 Hz e harmónicos, na fonte do andar de potência).
            float chiado = 0.0f, zumbido = 0.0f;
            // O boost à frente do pré (v0.42): um pedal de médios e agudos (corta os graves abaixo dos
            // ~700 Hz e os agudos de cima), de 0 a +12 dB nos médios. Desligado não mexe em nada.
            bool boost = false;
            float boostDb = 6.0f;
            // O gate do Lead (v0.42): ouve a guitarra à entrada e fecha depois do pré (o chiado dos
            // andares sai com ele; o zumbido da fonte não). Abre acima do limiar e só fecha 6 dB abaixo
            // dele (histerese), com retenção e fecho lento: o fim das notas não se corta. Só no Lead.
            bool gate = false;
            float gateLimiarDb = -60.0f;
            // O retificador da fonte (v0.45): 0 díodos (firme: o de sempre), 1 válvula (mais sag, o
            // ataque mais macio e a recuperação lenta). E o tipo de andar de potência: 0 o do canal (o
            // de sempre), 1 britânico (médios à frente, parte cedo), 2 americano (muita folga, graves
            // firmes), 3 classe A pequeno (comprime cedo, 2.º harmónico). Trocar a tocar cruza os dois.
            int retificador = 0, tipoPotencia = 0;
        };
        static constexpr int numRetificadores = 2, numTiposPotencia = 4;

        explicit Amp (int canal = clean, int variante = 0);
        void prepare (double sampleRate, int maxBlockSize);
        void reset();
        // Mono, no próprio buffer. leve: a sobreamostragem a 2x em vez de 4x (a poupança de CPU).
        void process (float* data, int numSamples, const Botoes& botoes, bool leve = false);
        int getLatency (bool leve = false) const;
        int getCanal() const { return canal; }
        int getVariante() const { return variante; }
        // Para os testes: só o andar de potência (a entrada vai direta à realimentação; 1 = o sinal
        // que satura as válvulas, sem o nível de saída do canal).
        void soPotencia (bool on) { soPot = on; }
        // Para os testes: o que o condensador de acoplamento do andar guarda (volts; a média num ciclo é
        // o deslocamento do bias que a corrente de grelha deixou).
        double acoplamento (int andar) const { return andares[(size_t) juce::jlimit (0, numAndares - 1, andar)].vc; }
        // Para os testes: sem o seguidor de cátodo antes do tone stack (o som da v0.44 no Crunch e no Lead).
        void semSeguidor (bool on) { comSeguidor = ! on; }
        // Para os testes: o andar que, na poupança de CPU, vai a 4x (-1: nenhum).
        int andarA4x() const { return dobrados[0]; }
        void andarDuroParaTestes (int k) { duros2 = { k, -1 }; fatorAtual = 0; }
        void andaresDobradosParaTestes (int a, int b, bool naPoupanca) { (naPoupanca ? duros2 : duros4) = { a, b }; fatorAtual = 0; }
        static int fator (bool leve) { return leve ? 2 : 4; }
        // Para a régua (Testes/ReguaAmp.h): um andar de triodo sozinho, como o amp o corre à taxa de
        // dentro ('taxa': 4x a do programa), no próprio buffer. Volts à entrada (antes do condensador de
        // acoplamento) e à saída (a placa, em relação ao repouso, depois do passa-baixo de Miller).
        struct AndarSolto
        {
            Triodo triodo;
            double entrada = 1.0, hpHz = 10.0, bloqueio = 1.0e6, millerHz = 20000.0;
        };
        static void andarSozinho (const AndarSolto& a, double taxa, double* io, int n);

        // A entrada: 0 dBFS são estes volts na grelha do primeiro andar (uma guitarra a tocar forte
        // com os picos a -6 dBFS dá perto de 1 V, como um captador de bobina dupla).
        static constexpr double voltsPorUnidade = 2.0;

    private:
        struct Andar
        {
            const Curva* curva = nullptr;
            double entrada = 1.0;     // divisor à entrada (fixo)
            double hpHz = 20.0;       // condensador de acoplamento com a resistência de grelha
            double bloqueio = 1.0e6;  // a resistência de grelha (quanto a corrente de grelha carrega o condensador)
            double catHz = 0.0, catPerda = 0.0;   // o ganho que se perde abaixo de catHz (cátodo mal desacoplado)
            double apertoHz = 0.0;    // um condensador pequeno em série antes do acoplamento: corta graves e não carrega
            double millerHz = 20000.0;
            bool direto = false;      // a curva lida direto, sem anti-aliasing (o andar à taxa de fora)
            // coeficientes à taxa de dentro
            double kHp = 0.0, kCat = 0.0, kMiller = 1.0, kAperto = 0.0;
            // estado
            double vc = 0.0, cat = 0.0, miller = 0.0, aperto = 0.0, ax = 0.0, ax2 = 0.0, aG = 0.0, aF2 = 0.0, aD1 = 0.0;

            void coeficientes (double fs);
            void limpa();
            double processa (double u);
        };

        // O andar de potência (v0.45: à parte, para trocar de tipo e de retificador a tocar, com um
        // cruzamento entre dois). Os ajustes à taxa de dentro e o estado.
        struct Potencia
        {
            double nfb = 0.5, sag = 0.5, kAtaque = 0.0, kQueda = 0.0, kPres = 0.0, svfG = 0.0, svfK = 0.0, kSaida = 0.0;
            double kPsi = 0.0, trW = 0.15, trB = 0.3, entra = 1.0, sai = 1.0;
            double lb[4] {}, la[4] {};
            const Curva* pp = nullptr;
            bool comVoz = false;        // a voz do tipo (um pico ou um vale antes das válvulas)
            double vb[3] {}, va[3] {};
            double yAnt = 0.0, env = 0.0, presLp = 0.0, svf1 = 0.0, svf2 = 0.0, saidaLp = 0.0;
            double pax = 0.0, pax2 = 0.0, paF2 = 0.0, paD1 = 0.0, placaAnt = 0.0, psi = 0.0, lz[3] {}, vz[2] {};

            void limpa();
            void refazAdaa();   // o estado do anti-aliasing para a curva de agora (depois de a trocar)
            double processa (double x, double pres, double ress);
        };
        // O seguidor de cátodo antes do tone stack (v0.45; Crunch e Lead): a curva e o anti-aliasing.
        struct Seguidor
        {
            const Curva* curva = nullptr;
            double x1 = 0.0, x2 = 0.0, e1 = 0.0, f1 = 0.0;
            void limpa();
            double processa (double x);
        };
        // Um andar sobreamostrado mais 2x dentro da poupança (v0.45): os filtros de meia banda
        // polifásicos (passa-tudo) do JUCE, amostra a amostra.
        struct Dobro
        {
            std::array<double, 8> cs {}, cd {}, zs {}, zd {};
            int ns = 0, nd = 0, ms = 0, md = 0;   // os andares de subir e descer, e os do caminho direto
            double atrasoDesce = 0.0;
            void desenha();
            void limpa();
        };

        struct Desenho;
        void configura (int fatorNovo);
        void ajustaPotencia (Potencia& p, int tipo, int retif) const;

        int canal = clean, variante = 0;
        double rate = 48000.0, fs = 192000.0;
        int fatorAtual = 0;
        std::array<Andar, 4> andares;
        int numAndares = 2, andarDoTone = 0, andarDoDrive = 0;
        // Na poupança de CPU: até que andar se corre à taxa de fora (-1: nenhum), se este desenho o
        // deixa (o aliasing a 2x fica abaixo dos -50 dB), e as taxas do tone stack e do brilho.
        int foraAte = -1;
        bool v1Fora = true;
        double taxaTone = 192000.0, taxaBrilho = 192000.0, kSuaveFora = 0.0;
        Componentes tone {};
        double brilhoTau = 0.0, compensacao = 0.5, nivel = 1.0, sinal = 1.0;
        // O volume do Drive 5 ao 10 (v0.54): no Clean A subia 10 dB e ia parar ao limitador da saída,
        // que lhe comia o ataque. 'subidaDb' = quanto o volume sobe em cada passo do 4 ao 10 (medido; v0.55: era do 5);
        // fica 'subidaFica' disso (a saturação não muda, só o nível à saída). Sem tabela, nada muda.
        const double* subidaDb = nullptr;
        double subidaFica = 1.0;
        // O andar de potência.
        double potGanho = 1.0, nfb = 0.5, sag = 0.5, presHz = 3000.0, ressHz = 90.0, ressQ = 1.0;
        double presMax = 0.8, ressMax = 0.8;
        double kSuave = 0.0;
        double brilhoZ = 0.0;
        const Curva* pp = nullptr;          // a curva do push-pull (com o cruzamento)
        Carga carga { 90.0, 2.0, 3.0, 1500.0, 3.0, 2.0 };
        double trW = 0.15, trB = 0.3;       // o transformador: o corte dos graves (em 100 Hz) e a saturação
        // Os dois andares de potência (o que toca e o do cruzamento), o tipo e o retificador deles.
        std::array<Potencia, 2> pots;
        int potAtiva = 0, potFade = 0, potFadeTotal = 1, tipoPot = 0, retif = 0;
        bool potPrimeiro = true;
        // O seguidor de cátodo (nullptr no Clean) e, na poupança, o andar que vai a 4x.
        Seguidor seguidor;
        bool comSeguidor = true;
        // Os andares que correm ao dobro da sobreamostragem (até dois): agora, e os deste desenho na
        // poupança (2x -> 4x) e de origem (4x -> 8x, v0.55).
        std::array<int, 2> dobrados { -1, -1 }, duros2 { -1, -1 }, duros4 { -1, -1 };
        std::array<Dobro, 2> dobros;
        double tb[4] {}, ta[4] {}, tz[3] {};
        double tAgora = 0.5, mAgora = 0.5, lAgora = 0.5, tFeito = -1.0, mFeito = -1.0, lFeito = -1.0;
        double aAgora = 0.0, presAgora = 0.0, ressAgora = 0.0, potAgora = 1.0, compAgora = 1.0;
        double dcX = 0.0, dcY = 0.0, kDc = 0.0;
        // O boost: a mistura com o som sem ele (alisada), o ganho e os filtros (à taxa de fora).
        double boostMix = 0.0, boostG = 1.0, kBoostGraves = 0.0, kBoostAgudos = 0.0, kRampa = 0.0;
        double boostLp = 0.0, boostTopo = 0.0;
        // O gate do Lead: o envelope da entrada, se está aberto, a retenção e o ganho (à taxa de
        // fora), e o ganho de cada amostra deste bloco (para a taxa de dentro).
        // O ganho a mais no fim do Drive (v0.52): do 5 ao 10 a guitarra entra mais forte no 1.º andar,
        // até topoDb (como um pré mais quente); até ao 5 não muda nada. Alisado em 10 ms.
        double topoDb = 6.0, topoAgora = 1.0;
        // A resposta à palhetada (v0.54; o utilizador: «falta ataque na palhetada, sobretudo com mais
        // ganho»): com o ganho alto o pré corta o golpe da palheta à altura do resto da nota. Ouve-se a
        // guitarra à entrada (um envelope rápido e um lento) e, depois da potência, cada golpe ganha uns
        // dB durante umas dezenas de ms (mais quanto mais forte), e a nota sai um pouco mais alta quando
        // se palheta mais forte. Cresce com o Drive (com o ganho baixo o amp já tem esse ataque). Fica
        // um ganho por amostra deste bloco (à taxa de fora), como o gate.
        double atqMaxDb = 8.0, expMax = 0.21, compAtqDb = 2.0;   // v0.59: o golpe era 6
        double atqR = 0.0, atqL = 0.0, atqG = 1.0, atqAlvo = 1.0, atqHp = 0.0, atqHpX = 0.0;
        double kAtqRa = 0.0, kAtqRq = 0.0, kAtqLa = 0.0, kAtqLq = 0.0, kAtqGa = 0.0, kAtqGq = 0.0, kAtqHp = 0.0;
        std::vector<float> atqBloco;
        // O estalo da palheta (v0.54): no golpe, os agudos (acima de ~1,5 kHz) sobem até 'estaloMax'
        // (linear: 0,7 = +4,6 dB; v0.59, era 0,5) durante o mesmo tempo, à taxa de fora, depois da descida.
        double estaloMax = 0.7, kAtqEq = 0.0, atqE = 0.0, hfX = 0.0, hfY = 0.0, kHf = 0.0;
        std::vector<float> estaloBloco;
        double gateEnv = 0.0, gateGanho = 1.0, kGateEnv = 0.0, kGateAbre = 0.0, kGateFecha = 0.0;
        bool gateAberto = false, gateCauda = false;   // v0.55: na cauda de uma nota (o gate fecha aos poucos)
        int gateRetem = 0, gateRetencao = 0;
        std::vector<float> gateBloco;
        // O ruído: os níveis (alisados), o gerador do chiado e o oscilador dos 50 Hz (cos, sen).
        double chiadoMax = 1.0e-5, zumbidoMax = 1.0e-3;   // com o botão a 10 (volts à grelha; à entrada da potência)
        double chiadoAgora = 0.0, zumbidoAgora = 0.0, humC = 1.0, humS = 0.0, humRc = 1.0, humRs = 0.0;
        juce::uint32 semente = 0x9e3779b9u;
        bool primeiro = true, soPot = false, primeiroBoost = true;

        juce::dsp::Oversampling<float> os2 { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true },
                                       os4 { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
        juce::dsp::Oversampling<float>& osDe (bool leve) { return leve ? os2 : os4; }

        // Os andares de k0 a k1, com o tone stack e o Drive (e o condensador de brilho) onde estão.
        double andaDe (int k0, int k1, double y);
        void atualizaTone();
        double processaTone (double x);
        double potencia (double x);
        double andaA4x (Andar& a, double u, Dobro& d);
    };
}
