#pragma once

#include "FftRapida.h"
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include "Afinador.h"

// Os motores do modo Moderno do Octaver (o modo Clássico, o divisor dos pedais analógicos, está em
// Pedais.h). Cada um recebe a guitarra e devolve só a oitava; a mistura com o som direto é feita
// pelo Octaver.
namespace fx
{
    // A segunda leitura do LeituraAcordes, para a parte sustentada dos acordes (v1.08): um vocoder de fase por picos (Laroche e Dolson, 1999).
    // Cada corda (um pico do espetro, com a zona à volta) passa inteira para a altura nova, com a fase a andar o que tem de andar: não precisa
    // de que as notas se repitam juntas, e os acordes menores saem tão limpos como os maiores. Janela de 85 ms (senão não separa as cordas
    // graves): é lento a apanhar um ataque, e por isso nunca toca ataques.
    class VozDoAcorde
    {
    public:
        void prepare (double sampleRate, bool meioPassoDepois = false);   // duas vozes ao lado uma da outra não analisam no mesmo bloco
        void reset();
        int janela() const { return tamanho; }
        bool cheia() const { return seguidos >= sobreposicao; }   // já há janelas que cheguem para soar inteira
        // 'x' são as últimas janela() amostras da guitarra, seguidas. ouve: analisar (senão não gasta nada). atraso: o da outra leitura, para
        // acertar as fases por ela enquanto não se ouve esta (segue), e a passagem de uma para a outra não fazer buraco.
        float process (const float* x, bool ouve, bool segue, double ratio, double atraso);

    private:
        static constexpr int sobreposicao = 4;
        // Cada janela faz-se em cinco partes (v1.25; eram três), a 64 amostras umas das outras, para não pesar toda no mesmo bloco. O som sai
        // sempre 2 x 'entre' depois da janela.
        void enche (const float* x);
        void achaPicos();
        void desloca (bool segue, double ratio, double atraso);
        void junta();
        int tamanho = 4096, pontos = 8192, passo = 1024, entre = 128, falta = 1024, parte = 0, seguidos = 0, ler = 0;
        bool segueAgora = true, desfasada = false;
        double atrasoAgora = 0.0, ratioAgora = 1.0;
        std::unique_ptr<FftRapida> fft;
        std::vector<float> janelaHann, entra, sai, fila, forca, fase, faseNova, antesRe, antesIm;
        std::vector<int> picos;
        float norma = 1.0f;
    };

    // A voz transposta do Pitch e a oitava acima do Octaver (v1.08): a guitarra lida a outra velocidade numa linha de atraso,
    // com saltos para a leitura não fugir. Até à v1.07 o salto era um período da nota que o detetor ouvia (o NaturalOctave, no
    // histórico do Git), e num acorde esse período não serve às outras cordas: saía tanto lixo como som. Aqui procura-se, no próprio som, onde ele mais se repete (correlação normalizada dos últimos 15 ms, primeiro a
    // 1/4 da taxa e depois afinada à amostra) e prefere-se o salto mais curto que sirva: numa nota só é de 1 ou 2 períodos,
    // num acorde é de um período comum às notas (até 35 ms). WSOLA (Verhelst e Roelands, 1993), sem quadros fixos.
    //   - Abaixo de 1 salta-se mal haja um bom encaixe (quanto maior o atraso, menos se exige); num ataque a leitura vai logo
    //     para a frente, para a nota sair a tempo.
    //   - Acima de 1 só se salta quando a leitura vai apanhar a escrita, e não para trás do último ataque se couber (não o repete).
    //   - A transição compensa a parecença dos dois troços (nem buraco nem inchaço), e lê-se com um cúbico.
    //   - Num acorde menor as notas só se repetem juntas ao fim de ~90 ms: os saltos encaixam mal. Com dois encaixes maus seguidos passa, 70 ms
    //     depois do ataque, para a VozDoAcorde, e volta no ataque seguinte (ou se as cordas se calarem). Uma nota só nunca lá chega.
    class LeituraAcordes
    {
    public:
        void prepare (double sampleRate, double ratio, bool segunda = false);
        void reset();
        // A tocar, a velocidade desliza para a nova em ~10 ms (de repente fazia um canto na onda: um estalo pequeno); com o
        // reset() fica logo.
        void setRatio (double r) { alvo = juce::jlimit (0.2, 4.5, r); }
        // ouve = falso (v1.25): ninguém a ouve. Só se guarda o som e se fica pronta a entrar; não se procuram saltos nem acordes.
        float process (float x, bool ouve = true);
        float atrasoMs() const { return (float) (1000.0 * atraso / rate); }
        float parteDoAcorde() const { return mistura; }   // 0: a leitura com saltos; 1: a VozDoAcorde

    private:
        // Logo a seguir a um ataque, acima de 1: a transição curta (s) e o som que tem de haver depois dele para se saltar (s).
        static constexpr double transicaoCurta = 0.002, depoisDoAtaque = 0.0;
        // A passagem para a VozDoAcorde: o encaixe que já se ouve sujo, o tempo depois do ataque, e as passagens (s).
        static constexpr float encaixeSujo = 0.97f;
        static constexpr double depoisDoAtaqueAcorde = 0.07, entraEm = 0.04, saiEm = 0.004;
        double le (double atrasado) const;
        float salta();   // a leitura com saltos
        void procura();
        // Parecença entre os n pontos que acabam em 'a' e em 'b' (posições nas memórias duplicadas).
        static float parecenca (const float* a, const float* b, int n);

        double rate = 48000.0, ratio = 1.0, alvo = 1.0, kRatio = 0.01;
        std::vector<float> som, lento;          // cada amostra escrita duas vezes (n e n + tamanho): troços sempre seguidos
        std::vector<float> marcas;
        int tamanho = 0, tamanhoLento = 0, passo = 4, faltaLento = 0;
        juce::int64 escritas = 0, escritasLentas = 0, ataqueEm = -1000000;
        float lp1 = 0.0f, lp2 = 0.0f, kLp = 0.5f;
        float envRapida = 0.0f, envLenta = 0.0f, kRapida = 0.0f, kLenta = 0.0f, kRapidaDesce = 0.0f;
        double atrasoDePartida() const { return minimo + (ratio > 1.0 ? juce::jmin (0.050, 0.010 + 0.030 * (ratio - 1.0)) * rate : 0.0); }
        bool ouvia = true;
        double atraso = 0.0, atrasoNovo = 0.0, minimo = 96.0;
        float semelhanca = 1.0f;
        int transicao = 0, falta = 0, espera = 0;
        bool haAtaque = false;

        VozDoAcorde voz;
        juce::int64 mexeuEm = 0, sujoEm = -1;   // o último ataque (mais sensível do que o outro: aqui um a mais não faz mal) e o último encaixe mau
        int sujos = 0;
        float mistura = 0.0f, forcaSaltos = 0.0f, forcaVoz = 0.0f, kForca = 0.0f;   // a potência de cada leitura (20 ms)
    };

    // Oitava abaixo do modo Moderno (v0.31): um divisor "limpo", monofónico, sem atraso de análise.
    //   1. Um filtro de estado variável (SVF, Zavalishin) sintonizado um pouco abaixo da nota que o
    //      detetor ouve (0,75 x) dá duas saídas em quadratura: a passa-banda e a passa-baixo, que
    //      está sempre 90 graus atrás da outra, em qualquer frequência. As duas juntas são o sinal
    //      analítico z = a + jb da fundamental, sem o atraso de um par de passa-tudo (Hilbert IIR,
    //      ~3 ms no Mi grave). Um passa-baixo e um passa-alto suaves à volta tiram os harmónicos.
    //   2. A fase de z divide-se por 2 diretamente: z x (z / |z|)^(-1/2), com o sinal trocado a
    //      cada passagem da fase por pi (a < 0 e b a mudar de sinal), onde a oitava passa por zero:
    //      o flip-flop dos pedais analógicos, mas sem degrau. Nunca se mede a frequência.
    //   3. O volume é o da guitarra, com uma porta para o ruído e pela confiança (a fundamental
    //      filtrada perto do volume da guitarra); a "Cor" arredonda
    //      ou endurece a onda (de quase seno a quase quadrada). A oitava só tem harmónicos ímpares
    //      de f/2 (troca de sinal a cada período da nota): nunca cai em cima dos do som direto, e
    //      a mistura não come a fundamental de nenhuma nota.
    //   4. As duas oitavas abaixo: a mesma divisão aplicada à oitava (complexa).
    // O detetor só sintoniza o filtro: o som nunca espera por ele. Com o filtro abaixo da nota (até
    // metade dela) a divisão continua certa; acima de ~1,6 x a nota daria a nota original. Por isso
    // o filtro fica a 0,75 x da nota e, sem nota (silêncio, ataque), fica onde estava.
    // O período da nota contado de subida em subida (como nos pedais analógicos): a guitarra
    // sem graves de ruído e com um passa-baixo de 2.ª ordem; um disparador de Schmitt arma abaixo
    // de -20 % da envolvente e a passagem seguinte por zero, a subir, marca um período. Só vale
    // quando dois períodos seguidos concordam (5 %). Dá a nota em 2 a 3 períodos (o YIN do
    // LivePitch precisa de ~30 ms), mas engana-se mais (um 2.º harmónico forte dá o dobro).
    class PeriodoRapido
    {
    public:
        void prepare (double sampleRate);
        void reset();
        void push (float x);
        float getHz() const { return hz; }   // 0: não sabe (silêncio, ou períodos que não concordam)

    private:
        double rate = 48000.0;
        float hpState = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f, lp1 = 0.0f, lp2 = 0.0f, lpCoef = 0.0f;
        float env = 0.0f, envSobe = 0.0f, envDesce = 0.0f, anterior = 0.0f, hz = 0.0f;
        bool armado = false;
        int desde = 0, ultimo = 0, semNota = 0;
    };

    class OitavaGrave
    {
    public:
        void prepare (double sampleRate);
        void reset();
        // hz: a nota que o detetor ouve (0: não sabe). cor: a onda, de redonda (0) a quadrada (1);
        // 0,3 no Moderno, mais quadrada no Clássico. Devolve a oitava abaixo.
        float process (float x, float hz, float cor = 0.3f);

    private:
        struct Svf
        {
            float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.4142f, ic1 = 0.0f, ic2 = 0.0f;
            void set (double hz, double sr, double q);
            // Devolve a passa-baixo; 'bp' fica com a passa-banda (sem normalizar).
            float tick (float x, float& bp)
            {
                const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0f * v1 - ic1;
                ic2 = 2.0f * v2 - ic2;
                bp = v1;
                return v2;
            }
        };
        void sintoniza();

        double rate = 48000.0;
        float alvo = 70.0f, centro = 70.0f, passoCentro = 0.0f;   // o centro do filtro (Hz)
        int faltaSintonizar = 0;
        Svf antes, quadratura;
        float hp = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f;
        float bAnterior = 0.0f, sinal = 1.0f;
        float envolvente = 0.0f, fundamental = 0.0f, lpEntrada = 0.0f, lpEntradaCoef = 0.0f;
        float envSobe = 0.0f, envDesce = 0.0f, porta = 0.0f;
        float saida = 0.0f, saidaCoef = 0.0f;
    };
}
