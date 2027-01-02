#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Adaa.h"
#include "Oitava.h"
#include "Circuito.h"

// Pedais novos da v0.7. Todos com técnicas clássicas, escritas de raiz:
//   - Octaver: divisor de frequência por flip-flop (o método dos octavers analógicos dos anos 70).
//     O sinal filtrado muda de sinal a cada dois cruzamentos por zero, o que dá uma oitava abaixo.
//     Só funciona bem com notas soltas (é monofónico), como os pedais clássicos.
//   - Fuzz: muito ganho e corte assimétrico (tanh com polarização), sobreamostrado 4x,
//     com um filtro de Tom e Nível.
//   - Wah: filtro passa-banda ressonante (state variable filter) varrido pelo pedal de expressão,
//     de 350 Hz a 2,2 kHz.
//   - Overdrive: corte suave (tanh) depois de tirar os graves (o "bossa" nos médios dos overdrives
//     clássicos), com Tom e Nível. Mais leve do que o Fuzz: menos ganho e sem polarização.
//   - Tremolo: o volume a subir e a descer com um LFO senoidal (Velocidade e Profundidade).
// Cada um entra e sai com uma rampa curta, sem estalos.
#include <optional>
#include <limits>
#include <atomic>
#include <vector>
#include <array>

namespace fx
{
    // Rampa de ligar/desligar: 1 = ligado, 0 = desligado.
    class Bypass
    {
    public:
        void prepare (double sampleRate, double seconds = 0.02) { mix.reset (sampleRate, seconds); mix.setCurrentAndTargetValue (0.0f); }
        void setOn (bool on) { mix.setTargetValue (on ? 1.0f : 0.0f); }
        bool isActive() const { return mix.isSmoothing() || mix.getTargetValue() > 0.0f; }
        float next() { return mix.getNextValue(); }

    private:
        juce::SmoothedValue<float> mix;
    };

    // (v1.03) Tapa o salto de uma troca que não se pode cruzar (um atraso que muda, um motor que recomeça): na
    // primeira amostra depois da troca, a diferença para onde o som ia (posição e inclinação) soma-se à saída e
    // desaparece em 10 ms. Sem trocas não mexe em nada.
    class SemSalto
    {
    public:
        void prepare (double sampleRate) { total = juce::jmax (2, (int) (0.01 * sampleRate)); falta = 0; y1 = y2 = pico = 0.0f; pedido = false; }
        void trocou() { pedido = true; }
        void process (float* d, int n)
        {
            if (n <= 0)
                return;
            if (std::exchange (pedido, false))
            {
                // (com um som cheio de agudos a previsão não vale nada: fica presa ao nível do que vinha a tocar)
                salto = juce::jlimit (-pico, pico, 2.0f * y1 - y2) - d[0];
                inclina = n > 1 ? juce::jlimit (-0.02f * pico, 0.02f * pico, (y1 - y2) - (d[1] - d[0])) : 0.0f;
                falta = total;
            }
            for (int i = 0; falta > 0 && i < n; ++i, --falta)
            {
                const float k = (float) (total - falta);
                d[i] += salto * (0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * k / (float) total)) + inclina * k * std::exp (-k * (1.0f / 32.0f));
            }
            y2 = n > 1 ? d[n - 2] : y1;
            y1 = d[n - 1];
            const auto faixa = juce::FloatVectorOperations::findMinAndMax (d, n);
            pico = juce::jmax (-faixa.getStart(), faixa.getEnd(), 0.7f * pico);
        }

    private:
        int total = 480, falta = 0;
        float y1 = 0.0f, y2 = 0.0f, pico = 0.0f, salto = 0.0f, inclina = 0.0f;
        bool pedido = false;
    };

    // Biquad (forma direta II transposta, as mesmas contas do juce::dsp::IIR::Filter) cujos
    // coeficientes deslizam amostra a amostra em vez de saltarem. Com os coeficientes a saltar de
    // bloco em bloco (rodar um botão de um equalizador), o filtro estala: com um seno de 220 Hz e o
    // Agudos do amp a ir e vir, a energia acima dos 3 kHz chegava a -48 dB do seno (o "zipper").
    // Quem o usa recalcula os coeficientes de 'passo' em 'passo' amostras (com o botão já suavizado)
    // e manda-os com vaiPara: ficam lá ao fim dessas amostras, a direito. Parado, é igual ao
    // juce::dsp::IIR::Filter com os mesmos coeficientes, amostra a amostra.
    class BiquadSuave
    {
    public:
        using Coefs = std::array<float, 5>;   // b0 b1 b2 a1 a2 (a0 = 1)
        static constexpr int passo = 16;

        // Os 6 valores dos ArrayCoefficients do JUCE (b0 b1 b2 a0 a1 a2), normalizados como o JUCE faz.
        static Coefs deJuce (const std::array<float, 6>& v)
        {
            const float a0Inv = v[3] != 0.0f ? 1.0f / v[3] : 0.0f;
            return { v[0] * a0Inv, v[1] * a0Inv, v[2] * a0Inv, v[4] * a0Inv, v[5] * a0Inv };
        }
        void reset() { z1 = z2 = 0.0f; }
        void poe (const Coefs& k) { c = alvo = k; falta = 0; }
        void vaiPara (const Coefs& k, int amostras)
        {
            alvo = k;
            falta = juce::jmax (1, amostras);
            for (size_t i = 0; i < 5; ++i)
                delta[i] = (alvo[i] - c[i]) / (float) falta;
        }
        bool aDeslizar() const { return falta > 0; }
        float process (float x)
        {
            if (falta > 0)
            {
                if (--falta == 0)
                    c = alvo;
                else
                    for (size_t i = 0; i < 5; ++i)
                        c[i] += delta[i];
            }
            const float y = x * c[0] + z1;
            z1 = x * c[1] - y * c[3] + z2;
            z2 = x * c[2] - y * c[4];
            return y;
        }
        // No fim de cada bloco, como o juce::dsp::IIR::Filter (o estado muito pequeno vai a zero).
        void fimDoBloco() { juce::dsp::util::snapToZero (z1); juce::dsp::util::snapToZero (z2); }

    private:
        Coefs c { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f }, alvo = c, delta {};
        float z1 = 0.0f, z2 = 0.0f;
        int falta = 0;
    };

    // Prateleira de agudos com rampa (os Agudos do Boost e o brilho do Tom do Overdrive): a 0 dB
    // não mexe em nada, amostra a amostra; entra e sai com uma rampa de 30 ms, sem estalos.
    class Prateleira
    {
    public:
        void prepare (double sampleRate, double hz, float q, bool grave = false);   // grave: de graves (v0.95: os Graves do Boost)
        // (v1.16) Um sino em vez de uma prateleira (o «200 Hz Nudge» do Octaver): o mesmo cuidado, neutro a 0 dB e com rampa.
        void prepareSino (double sampleRate, double hz, float q);
        void reset();
        void process (float* d, int n, float alvoDb);

    private:
        bool graves = false, sino = false;
        double rate = 48000.0, freq = 1000.0;
        float qNow = 0.7f;
        BiquadSuave filtro;
        juce::SmoothedValue<float> db;
        void poe (bool desliza, int k);
    };

    // Octaver com duas vozes (a oitava abaixo e a oitava acima) e dois modos (v0.31; até à v0.30
    // havia quatro, com dois polifónicos; até à v0.49 havia também duas oitavas abaixo, o Tom e a
    // Cor da oitava: estão no histórico do Git). A divisão é a mesma nos dois: abaixo, um divisor
    // limpo pela fase do sinal analítico (OitavaGrave em Oitava.h), em ~1 ms; acima, a guitarra
    // lida ao dobro da velocidade numa linha de atraso com saltos onde o som se repete (LeituraAcordes, v1.08).
    // Os dois seguem a nota pelo mesmo detetor (que só sintoniza: o som não espera por ele).
    //   Moderno  - a oitava abaixo redonda.
    //   Clássico - a oitava abaixo quase quadrada e arredondada a 900 Hz, como a dos pedais
    //              analógicos. Até à v0.50 era um flip-flop a sério (o OC-2), sujo e lento na
    //              oitava acima: está no histórico do Git.
    // Mais o "corte": tira o som direto enquanto está ligado (ficam só as oitavas; sem nenhuma, o
    // silêncio). Cada voz e o corte entram e saem em ~6 ms, para se poderem tocar ao ritmo.
    // Os motores continuam a ouvir a guitarra uns segundos depois de tudo desligado: uma voz que
    // volta logo a seguir não começa do zero.
    // (v1.23) Uma nota tocada: o nível salta para mais de 1,6 vezes o que vinha a soar (os números do Slicer, acertados com uma DI).
    class Palhetada
    {
    public:
        void prepare (double sampleRate)
        {
            auto coef = [sampleRate] (double s) { return 1.0f - (float) std::exp (-1.0 / (s * sampleRate)); };
            desce = coef (0.05); lentoSobe = coef (0.03); lentoDesce = coef (0.06);
            minimo = (int) (0.08 * sampleRate);
            reset();
        }
        void reset() { env = lento = 0.0f; desde = 0; }
        bool push (float x)
        {
            const float a = std::abs (x);
            env = a > env ? a : env + desce * (a - env);
            lento += (env > lento ? lentoSobe : lentoDesce) * (env - lento);
            desde = juce::jmin (desde + 1, 1 << 30);
            if (env < 0.005f || env < 1.6f * lento || desde < minimo)
                return false;
            desde = 0;
            return true;
        }
    private:
        float env = 0.0f, lento = 0.0f, desce = 0.0f, lentoSobe = 0.0f, lentoDesce = 0.0f;
        int desde = 0, minimo = 0;
    };

    // (v1.23) Uma cópia do som desafinada uns cents: duas leituras de um atraso que anda devagar, cada uma a entrar enquanto a outra
    // salta para trás (30 ms). A tão pouca distância os saltos não se ouvem; o que se ouve são as duas vozes a bater.
    class Desafinada
    {
    public:
        void prepare (double sampleRate);
        void reset() { std::fill (som.begin(), som.end(), 0.0f); fase = 0.0; }
        float process (float x, float cents);
    private:
        double rate = 48000.0, fase = 0.0;
        std::vector<float> som;
        int pos = 0;
    };

    class Octaver
    {
    public:
        // Os presets até à v0.30 podiam ter 2 ou 3 (Acordes, Acordes rápido): o parâmetro só tem
        // dois valores e ao carregar (PresetManager::sanitise) ficam presos ao 1, o Moderno, como o
        // Natural, que estava no 1. Se chegar aqui outro valor, toca com o Moderno.
        enum class Mode { classic = 0, moderno = 1 };

        struct Vozes
        {
            bool abaixo = false, acima = false, corte = false;
            float nivelAbaixo = 0.6f, nivelAcima = 0.6f, direto = 0.8f;   // 0..1
            Mode modo = Mode::classic;
            float ataque = 0.0f;        // (v1.23) segundos: as oitavas entram devagar a cada nota (0: logo, como sempre)
            float desafina = 0.0f;      // (v1.23) cents: uma cópia das oitavas ligeiramente ao lado, a engrossar (0: nada)
        };

        void prepare (double sampleRate);
        void reset();
        void process (float* data, int numSamples, const Vozes& vozes);
        // Só a oitava abaixo (o octaver de sempre). octave: nível da oitava abaixo (0..1); dry:
        // nível do som direto (0..1).
        void process (float* data, int numSamples, bool on, float octave, float dry, Mode mode = Mode::classic)
        {
            Vozes v;
            v.abaixo = on;
            v.nivelAbaixo = octave;
            v.direto = dry;
            v.modo = mode;
            process (data, numSamples, v);
        }

        // O peso das oitavas no acerto de volume da mistura (ver o process).
        static constexpr float octaveWeight = 1.834f;
        // Ganho do Moderno, para soar ao mesmo volume que o Clássico: a meio caminho entre a guitarra
        // sintética dos testes (onde ficava igual com 2,15) e a DI de referência (onde ficava 4,6 dB
        // acima: a fundamental da DI é fraca, e o Clássico segue a fundamental).
        static constexpr float modernoGain = 1.67f;
        // O do Clássico (v0.51, a onda quase quadrada: ~1,1 dB mais forte do que a do Moderno).
        static constexpr float classicGain = modernoGain * 0.877f;
        static constexpr float corClassico = 0.85f;
        // E os da oitava acima, para soar ao mesmo volume que a de baixo (o Clássico usa a mesma do
        // Moderno desde a v0.51).
        static constexpr float classicUpGain = 1.7f, modernoUpGain = 1.7f;

    private:
        void resetEngines();
        static float notaGrave (float det, float rap, float cur);   // a nota para os filtros da oitava abaixo

        tuner::LivePitch pitch;     // a nota (os dois modos): certa, mas ~30 ms atrasada
        tuner::LivePitch curto;     // o YIN com uma janela curta (12 ms): só as notas acima de ~160 Hz, mas depressa
        PeriodoRapido rapido;       // e a nota de período em período: rápida, às vezes uma oitava acima
        OitavaGrave grave;          // abaixo (os dois modos, com ondas diferentes)
        LeituraAcordes naturalUp;   // acima (os dois modos); desde a v1.08, também com acordes
        float portaAcima = 0.0f, portaCoef = 0.0f;   // a porta da oitava acima (ruído)
        Mode lastMode = Mode::classic;
        bool running = false;   // os motores estão a ouvir (até uns segundos depois de tudo desligado)
        int idleSamples = 0;

        double rate = 48000.0;
        Bypass bypass;
        float out1 = 0.0f, out2 = 0.0f, outCoef = 0.0f;   // os dois passa-baixos do Clássico
        juce::SmoothedValue<float> octaveLevel, upLevel, dryLevel;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gateDown, gateUp, gateCut;
        Palhetada palheta;
        Desafinada copia;
        float cresce = 1.0f;        // o Ataque: 0 a 1
        int aFechar = 0;            // a nota nova: as oitavas saem em 4 ms e só depois crescem
        juce::SmoothedValue<float> desafinaNow;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> modoFade;   // (v1.03) mudar de modo: as oitavas saem e voltam
    };

    // Qualidade do Overdrive e do Fuzz (juntada na v0.25): a curva de saturação corre a uma taxa
    // mais alta (sobreamostragem com filtros de meia banda IIR do JUCE), o que tira o aliasing (as
    // notas agudas com muito ganho deixam de ter "lixo" inarmónico). Normal: como sempre (o Fuzz a
    // 4x, o Overdrive sem sobreamostragem; os dois com anti-aliasing por antiderivada); Alta: o
    // dobro (Overdrive a 2x, Fuzz a 8x); Máxima: o quádruplo (4x e 16x). Junta latência (poucas amostras),
    // que o programa diz ao anfitrião. Os filtros que preparam e acabam o som ficam à taxa normal:
    // só a curva muda de taxa, e o som (fora o aliasing) fica o mesmo.
    // v0.40: no Overdrive a Normal passou a 4x (a de origem: -57 a -81 dB de aliasing em vez de -31
    // a -39), a Alta a 8x, a Máxima a 16x, e há a Leve (o 1x de antes) para portáteis fracos; ver
    // Overdrive::qualidadeDoParametro. O Fuzz ficou como estava.
    // Um atraso fixo pequeno (o som direto, para ficar alinhado com o que passou pela sobreamostragem).
    struct QualityDelay
    {
        std::array<float, 64> ring {};
        int write = 0;
        void reset() { ring.fill (0.0f); write = 0; }
        float process (float x, int delay)
        {
            ring[(size_t) write] = x;
            const float y = ring[(size_t) ((write - delay) & 63)];
            write = (write + 1) & 63;
            return y;
        }
    };

    class Fuzz
    {
    public:
        void prepare (double sampleRate, int maxBlockSize);
        void reset();
        // drive, tone e level de 0 a 10. quality: a Qualidade (ver Qualidade, acima).
        void process (juce::dsp::AudioBlock<float>& mono, bool on, float drive, float tone, float level, int quality = 0);
        double getLatency() const { return oversampling.getLatencyInSamples(); }
        // A latência que a Qualidade junta (amostras inteiras; 0 na Normal). Conta sempre, com o
        // pedal ligado ou desligado: o som não muda de sítio ao carregar no pedal.
        int getQualityLatency (int quality) const;

        static float shape (float u);   // a curva de corte (pública para os testes)
        static double shapeD (double u);
        static double shapeAntiderivative (double u);

    private:
        double rate = 48000.0;
        Bypass bypass;
        juce::dsp::Oversampling<float> oversampling { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };
        // As da Qualidade: 8x e 16x (o dobro e o quádruplo da Normal, que é 4x), com latência inteira.
        juce::dsp::Oversampling<float> os8 { 1, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true },
                                       os16 { 1, 4, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
        QualityDelay dryDelay;   // o som direto atrasado como o saturado
        int lastQuality = 0;
        std::vector<float> dry;
        juce::SmoothedValue<float> gain, outGain, toneCoef;
        float preHp = 0.0f, preHpPrev = 0.0f, preHpCoef = 0.0f, preHpCoefQ[3] {};
        float dcState = 0.0f, dcPrev = 0.0f, dcCoef = 0.0f;
        float toneState = 0.0f;
        adaa::FirstOrder curve;   // a curva com anti-aliasing (ver Adaa.h)
    };

    // Overdrive: filtro passa-altos de 1.ª ordem a 720 Hz (com um quarto do som inteiro por cima,
    // para não ficar fino), ganho de +12 a +42 dB, tanh com anti-aliasing por antiderivada (ver
    // Adaa.h), filtro de Tom (passa-baixos de 1,2 a 7 kHz) e Nível. Com o Nível a 5, fica perto do
    // volume da guitarra sem pedal com qualquer Drive (o Nível compensa o Drive). Na Qualidade
    // Leve não junta latência; nas outras (a de origem é a Normal, 4x) junta poucas amostras.
    // Três vozes (a Suave é a de sempre, e a que fica por omissão):
    //   Suave        - a descrita acima, com o corte simétrico (só harmónicos ímpares).
    //   Médios       - os graves que entram na saturação passam antes por um passa-altos a 150 Hz
    //                  (aperta-os), o corte é assimétrico (harmónicos pares) e, depois dele, uma
    //                  bossa de +6 dB a 800 Hz.
    //   Transparente - até à v0.87: menos ganho (+6 a +30 dB), o dobro dos graves a entrar na
    //                  saturação, corte assimétrico, e o som limpo somado ao saturado. Desde a
    //                  v0.88 é um modo de circuito (ver em baixo).
    // O corte assimétrico é tanh(u + 0,3) - tanh(0,3): um lado corta mais cedo do que o outro; a
    // parte contínua que isso cria sai num passa-altos a 20 Hz.
    // O botão Graves diz quanto do som inteiro (com os graves) se soma ao filtrado antes da
    // saturação: a 5 é o quarto de sempre, a 0 nada (fino, à frente), a 10 tudo (cheio, mais mole).
    // v0.26: dois modos novos, a partir dos circuitos clássicos (modelos de comportamento feitos de
    // raiz) e com a curva dos díodos resolvida pela equação deles (Shockley), não com tanh:
    //   Clássico   - (até à v0.87 só o andar de corte, com um filtro de Tom genérico atrás; desde a
    //                v0.88 o circuito inteiro, ver em baixo.) O andar com os díodos no laço de
    //                realimentação do amplificador operacional: o
    //                som limpo passa sempre e soma-se ao que satura (saída = entrada + corte), e só
    //                o que passou o passa-altos (720 Hz, o Aperto) entra no ganho: a bossa nos
    //                médios e o grave limpo. Ganho de 1 + (51k + 500k·t)/4,7k (+21 a +41 dB; t pela
    //                curva A do potenciómetro desde a v0.40, 10 % a meio curso) e o
    //                condensador de 51 pF do laço, que corta os agudos cada vez mais cedo com o
    //                Drive (61 kHz a 5,7 kHz). A corrente pelos díodos é a de entrada: v + K·i(v) = u.
    //   Corte duro - díodos à massa depois do ganho, com uma resistência de 1k: corta mais duro,
    //                mais harmónicos ímpares; antes do corte, o passa-baixo do amplificador (largura
    //                de banda / ganho) desce com o Drive. v0.40: o ganho é o do andar do circuito,
    //                1 + (47k + 1M·t)/4,7k, curva A (+21 a +47 dB; eram +20 a +60) e 1 MHz de banda.
    // Com a curva A, a meio do Drive estes dois modos ficam mais perto do ponto em que limpam: com o
    // volume da guitarra a meio (-20 dB) os harmónicos descem 10 a 11 dB (eram 2,5 a 4 dB), e com o
    // volume todo quase não muda (os díodos estão no patamar).
    // Díodos (nestes dois modos e no Apertado): Silício (1N914), Germânio (corta mais cedo e mais suave, os
    // dois um pouco diferentes: assimétrico), LED (corta tarde: mais alto e mais aberto) e
    // Assimétrico (um silício de um lado, dois em série do outro: harmónicos pares).
    // E, para todas as vozes: Médios (bossa ou corte de ±9 dB depois do corte, 400 Hz a 2 kHz),
    // Mistura (limpo com saturado) e Aperto (a frequência do passa-altos que alimenta o corte, em
    // vez dos 720 Hz fixos). Nos valores de origem (Médios 5, Mistura 100 %, Aperto 720 Hz) o som é o
    // de antes, amostra a amostra.
    // v0.88: os modos de circuito. O Clássico, o Transparente e o Apertado (novo) deixam de ser
    // filtros e curvas postos uns atrás dos outros: cada um é o seu circuito, resolvido amostra a
    // amostra pelo motor do Circuito.h (as peças e os valores estão no Pedais.cpp, redesClassico e
    // redesTransparente) e conferido contra o ngspice (resposta a ±1 dB, distorção a ±2 dB: os
    // testes têm as tabelas).
    //   Clássico     - tampão, andar de corte (díodos no laço, 51 pF, o ramo à massa do Aperto) e o
    //                  andar de tom do circuito (1k + 0,22 µF e o potenciómetro de 20k, curva W,
    //                  entre as entradas do amp. op.): o Tom passa a ser o do pedal, que corta e
    //                  realça em vez de só cortar.
    //   Apertado     - variante nossa do mesmo circuito: o acoplamento antes do ganho corta os
    //                  graves também no som limpo (a um quarto do Aperto: 180 Hz), menos ganho
    //                  (10k + 250k) e o andar de tom mais aberto. Para apertar um amplificador com
    //                  muito ganho.
    //   Transparente - o andar de ganho com o amp. op. que bate nas linhas, o par de díodos de
    //                  germânio à massa, as duas redes de som limpo (os graves e o corpo que passam
    //                  ao lado do corte, cada vez menos com o Drive: o potenciómetro é duplo), o
    //                  somador e o tom (prateleira de agudos). O Díodos não mexe neste modo.
    // Nível real: estes modos veem a guitarra em volts (Extras::voltsFS, da calibração da entrada:
    // 12 dBu de origem, 4,36 V na escala toda); o que entra multiplicado sai dividido, e o volume
    // não muda com a placa: muda quanto a guitarra empurra os díodos, como num pedal verdadeiro.
    // A alimentação (9 ou 18 V) é a linha em que o amp. op. bate (3,3 ou 7,8 V; no Transparente o
    // andar de ganho): com sinais normais quase não se ouve.
    // E, para todas as vozes, no fim do som do pedal: Corte de agudos (passa-baixo de 2.ª ordem, 3 a
    // 12 kHz; nos 12 kHz está desligado) e Brilho (prateleira de ±6 dB a 3,5 kHz; a 5 não faz nada).
    // A curva dos díodos: u = v + K1·(e^(v/a1) - 1) - K2·(e^(-v/a2) - 1), resolvida por Newton (sempre
    // a convergir de cima, a função é convexa), com anti-aliasing por antiderivada; a antiderivada
    // escreve-se com u e v (F = u·v - ∫u dv), que é estacionária em v: um erro pequeno em v quase não
    // mexe nela.
    struct Diodos
    {
        double a1 = 0.045, a2 = 0.045, k1 = 1.0e-4, k2 = 1.0e-4;
        double prevX = 0.0, prevF = 0.0, prevV = 0.0;

        // tipo: Overdrive::Diodo; r: a resistência que a corrente atravessa (o laço ou a de série).
        // serie (v0.91): quantos díodos em série de cada lado (Overdrive::Serie: 1+1, 2+1, 2+2, 3+2).
        void configura (int tipo, double r, int serie = 0);
        // v. palpite: um v perto da raiz (o da amostra anterior): o Newton parte dali e chega em
        // duas ou três voltas em vez de seis a dez (v0.40: com a sobreamostragem de origem a 4x, as
        // amostras seguidas estão muito perto). NaN = sem palpite.
        double resolve (double u, double palpite = std::numeric_limits<double>::quiet_NaN()) const;
        // O mesmo, e as duas exponenciais (e^(v/a1), e^(-v/a2)) num vE a menos de uma parte em dez
        // mil milhões do v devolvido (o da penúltima volta: a antiderivada usa-as sem as recalcular).
        double resolve (double u, double palpite, double& e1, double& e2, double& vE) const;
        double antiderivada (double u) const;
        double antiderivada (double u, double palpite, double& v) const;
        // v0.88, para o motor de circuito (Circuito.h): a antiderivada e o v de p, com um Newton curto
        // a partir de um palpite que já vem muito perto (o v da amostra anterior, a inclinação e a
        // curvatura vezes o que p andou): quase sempre uma volta, em vez de quatro. dvdp e d2vdp2: a
        // inclinação e a curvatura de v(p) no v devolvido (para o palpite seguinte). Longe da raiz
        // (ou com contas que transbordam) vai pelo caminho de sempre.
        double antiderivadaPerto (double p, double palpite, double& v, double& dvdp, double& d2vdp2) const noexcept
        {
            const bool iguais = a1 == a2;
            double w = palpite;
            if (std::abs (w) < 3.0)
                for (int it = 0; it < 6; ++it)
                {
                    const double e1 = std::exp (w / a1), e2 = iguais ? 1.0 / e1 : std::exp (-w / a2);
                    const double f = w + k1 * (e1 - 1.0) - k2 * (e2 - 1.0) - p;
                    const double passo = f / (1.0 + k1 * e1 / a1 + k2 * e2 / a2);
                    if (std::abs (passo) < 1.0e-4)
                    {
                        // Este passo é o último (o que fica por andar é menos de um décimo de
                        // microvolt). As exponenciais no ponto novo tiram-se destas por série: o
                        // passo é menos de um quatrocentos avos de a.
                        const double r1 = -passo / a1, r2 = passo / a2;
                        const double n1 = e1 * (1.0 + r1 * (1.0 + 0.5 * r1)), n2 = e2 * (1.0 + r2 * (1.0 + 0.5 * r2));
                        w -= passo;
                        const double g1 = k1 * n1 / a1, g2 = k2 * n2 / a2;
                        v = w;
                        dvdp = 1.0 / (1.0 + g1 + g2);
                        d2vdp2 = -(g1 / a1 - g2 / a2) * dvdp * dvdp * dvdp;
                        return p * w - 0.5 * w * w - k1 * a1 * (n1 - 1.0) + k1 * w - k2 * a2 * (n2 - 1.0) - k2 * w;
                    }
                    if (! (std::abs (passo) < 0.25))
                        break;
                    w -= passo;
                }
            // (Sem palpite: o de cá pode estar longe, e o Newton de sempre só aceita um vizinho da raiz.)
            const double f = antiderivada (p, std::numeric_limits<double>::quiet_NaN(), v);
            const double g1 = k1 * std::exp (v / a1) / a1, g2 = k2 * std::exp (-v / a2) / a2;
            dvdp = 1.0 / (1.0 + g1 + g2);
            d2vdp2 = -(g1 / a1 - g2 / a2) * dvdp * dvdp * dvdp;
            return f;
        }
        void reset() { prevX = 0.0; prevF = 0.0; prevV = 0.0; }
        float process (double x)
        {
            double v = 0.0;
            const double fx = antiderivada (x, prevV, v);
            const double dx = x - prevX;
            const double y = std::abs (dx) > 1.0e-5 ? (fx - prevF) / dx : resolve (0.5 * (x + prevX), v);
            prevX = x;
            prevF = fx;
            prevV = v;
            return (float) y;
        }
    };

    class Overdrive
    {
    public:
        // v0.91: os modos novos, todos resolvidos como circuito (redesNovas): as distorções (Rato,
        // Laranja, Setenta, Britânica, Metal) e os overdrives Azul, Aberto, Discreto e Natural.
        enum Voice { suave = 0, medios = 1, transparente = 2, classico = 3, corteDuro = 4, apertado = 5,
                     rato = 6, laranja = 7, setenta = 8, azul = 9, aberto = 10, discreto = 11, natural = 12,
                     britanica = 13, metal = 14,
                     // v0.92 (F5): um modelo NAM de um pedal no lugar do circuito (só no parâmetro: as
                     // tabelas e os testes dos circuitos ficam nos numVoices de cima).
                     captura = 15 };
        // v0.91: MOSFET, Schottky e Sem díodos (só o amp. op. a bater nas linhas); e, só no parâmetro,
        // «Do modo» (o de origem: os díodos de cada modo; nos modos de antes, silício).
        enum Diodo { silicio = 0, germanio = 1, led = 2, assimetrico = 3, mosfet = 4, schottky = 5, semDiodos = 6, diodoDoModo = 7 };
        // v0.91: quantos díodos em série de cada lado; onde corta; o amp. op.
        enum Serie { serieDoModo = 0, serie11 = 1, serie21 = 2, serie22 = 3, serie32 = 4 };
        enum OndeCorta { cortaDoModo = 0, cortaNoLaco = 1, cortaAMassa = 2, cortaOsDois = 3 };
        enum AmpOp { ampDoModo = 0, ampRapido = 1, ampLento = 2 };
        // v0.91: os graves antes do corte (B3), o tom (B4), o ganho (B6) e a alimentação (B7).
        enum Graves { gravesCheio = 0, gravesNormal = 1, gravesApertado = 2 };
        enum TipoTom { tomDoModo = 0, tomInclinacao = 1, tomCava = 2, tomFiltro = 3, tomGraveAgudo = 4 };
        enum Ganho { ganhoBaixo = 0, ganhoNormal = 1, ganhoAlto = 2 };
        enum Alimentacao { alim9V = 0, alim18V = 1, alimPilhaFraca = 2 };
        static constexpr int numVoices = 15, numVoicesParam = 15, numDiodos = 7, numDiodosParam = 8, numSeries = 5, numOndes = 4, numAmps = 3,
                             numGraves = 3, numTipoTom = 5, numGanhos = 3, numAlim = 3;
        static constexpr float tightOrigem = 720.0f;
        // v0.88: os modos de circuito veem a guitarra em volts. Quantos volts de pico valem a escala
        // toda (1.0) numa placa que dá 0 dBFS com 'dbu' (a da calibração da entrada; 12 dBu, o valor
        // de origem, são 4,36 V).
        static float voltsDeDbu (double dbu) { return (float) (1.41421356237 * 0.774596669 * std::pow (10.0, dbu / 20.0)); }
        static constexpr float voltsOrigem = 4.3611f;
        // O Corte de agudos no fim do curso (12 kHz) está desligado.
        static constexpr float corteAgudosDesligado = 12000.0f;

        // v0.92 (F5): quem toca a captura (um modelo NAM de pedal). O processador dá-a nos Extras; corre
        // na thread de áudio, no próprio buffer, sem reservar memória. latencia(): o atraso dela (um
        // modelo reamostrado atrasa o som); temModelo(): falso sem modelo (o pedal deixa passar o som).
        struct FonteCaptura
        {
            virtual ~FonteCaptura() = default;
            virtual void processa (float* x, int n) = 0;
            virtual int latencia() const = 0;
            virtual bool temModelo() const = 0;
            virtual void apanha() {}   // no início de cada bloco: leva um modelo novo que chegou
        };
        // O atraso maior que a captura pode ter (o som direto espera por ela num anel deste tamanho).
        static constexpr int capturaAtrasoMax = 2048;

        // As opções juntadas na v0.26 (os valores de origem dão o som de antes).
        struct Extras
        {
            int diodo = diodoDoModo;     // v0.91: «do modo» (nos modos de antes, silício)
            float medios = 5.0f;          // 0 a 10: -9 a +9 dB
            float mediosHz = 800.0f;      // 400 a 2000
            float mistura = 1.0f;         // 0 = só limpo, 1 = só o pedal
            float apertoHz = tightOrigem; // 100 a 1500
            int alimentacao = 0;          // v0.40: 0 = 9 V (o de origem), 1 = 18 V
            // v0.88:
            float voltsFS = voltsOrigem;                  // os volts da escala toda (modos de circuito)
            float corteAgudosHz = corteAgudosDesligado;   // 3000 a 12000 (12000 = desligado)
            float brilho = 5.0f;                          // 0 a 10: -6 a +6 dB acima dos 3,5 kHz
            // v0.91:
            int serie = serieDoModo;       // díodos em série (todas as vozes com díodos)
            int ondeCorta = cortaDoModo;   // nos modos novos: no laço do amp. op., à massa ou os dois
            int ampOp = ampDoModo;         // nos modos novos: o amp. op. rápido ou lento
            int graves = gravesNormal;     // B3: escala o Aperto (Cheio a metade, Apertado o dobro)
            int tipoTom = tomDoModo;       // B4: o tom do modo, ou um tom à parte comandado pelo Tom
            float tomGraves = 5.0f;        // B4, «Grave + Agudo»: os graves (0 a 10, -12 a +12 dB)
            int ganho = ganhoNormal;       // B6: o que entra no pedal (-8, 0, +8 dB; sai acertado)
            float limpoHz = 0.0f;          // B8: abaixo disto passa o limpo (80 a 400 Hz; 0 = desligado)
            float soloDb = 0.0f;           // F4: mais isto depois do pedal (0 a 12 dB; 0 = desligado)
            FonteCaptura* captura = nullptr;   // F5: a captura (no modo Captura NAM); nula: som direto
            float capturaDb = 0.0f;            // F5: a calibração da entrada para o nível do modelo (dB)
        };

        // F2: a luz de corte (0 = limpo, 1 = a cortar a fundo; pela forma do som do pedal no último
        // bloco: um som cortado tem os picos perto da média) e quantos dB de ruído o ajuste levanta
        // (a perda de sinal/ruído medida em cada modo e Drive, a mesma dos testes).
        float getLuzCorte() const { return luzCorte.load (std::memory_order_relaxed); }
        static float ruidoDb (int voice, float drive);

        void prepare (double sampleRate, int maxBlockSize = 4096);
        void reset();
        // drive, tone, level e bass de 0 a 10. quality: a Qualidade (ver acima).
        void process (float* data, int numSamples, bool on, float drive, float tone, float level,
                      int voice, float bass, int quality, const Extras& extras);
        void process (float* data, int numSamples, bool on, float drive, float tone, float level,
                      int voice = suave, float bass = 5.0f, int quality = 0);
        // A latência que a Qualidade junta (0 sem sobreamostragem), com o pedal ligado ou desligado.
        int getQualityLatency (int quality) const;
        // A latência do pedal com este modo: a da captura no modo Captura NAM, senão a da Qualidade.
        int getLatencia (int voice, int quality, const FonteCaptura* fonte) const
        {
            return voice == captura ? latenciaCaptura (fonte) : getQualityLatency (quality);
        }
        static int latenciaCaptura (const FonteCaptura* c)
        {
            return c != nullptr && c->temModelo() ? juce::jlimit (0, capturaAtrasoMax - 1, c->latencia()) : 0;
        }
        // A Qualidade aqui é o fator de sobreamostragem da curva: 0 = 1x (sem), 1 = 2x, 2 = 4x,
        // 3 = 8x, 4 = 16x. O parâmetro "od_quality" escolhe-a por qualidadeDoParametro.
        static constexpr int numQualidades = 5;
        // v0.40: Normal (o valor 0 do parâmetro, o de origem) passou de 1x a 4x, Alta a 8x, Máxima a
        // 16x; o valor novo Leve (3, para portáteis fracos e para a poupança de CPU) é o 1x de antes.
        static int qualidadeDoParametro (int valor)
        {
            static constexpr int fator[4] = { 2, 3, 4, 0 };
            return fator[juce::jlimit (0, 3, valor)];
        }
        static constexpr int parametroLeve = 3;

        static double shapeD (double u) { return std::tanh (u); }
        static double shapeAntiderivative (double u) { return adaa::logCosh (u); }
        // O corte assimétrico das vozes novas e a sua antiderivada.
        static constexpr double bias = 0.3;
        static double asymD (double u);
        static double asymAntiderivative (double u);
        // Quanto do som inteiro entra na saturação, pelo botão Graves (0 a 10).
        static float bassMix (float bass);
        // O ganho (linear, o que multiplica o que entra no corte) de cada modo novo, pelo Drive.
        static double ganhoClassico (float drive);
        static double ganhoDuro (float drive);
        // Os modos em que o "od_diode" escolhe os díodos.
        static bool modoDiodos (int voice) { return voice == classico || voice == corteDuro || voice == apertado || modoNovo (voice); }
        // v0.88: os modos resolvidos como circuito (ver Circuito.h e a nota por cima da classe).
        static bool modoCircuito (int voice) { return voice == classico || voice == transparente || voice == apertado || modoNovo (voice); }
        // v0.91: os modos novos (redesNovas) e, entre eles, as distorções (o grupo «Distorção» do menu).
        static bool modoNovo (int voice) { return voice >= rato && voice < numVoices; }
        static bool modoDistorcao (int voice) { return (voice >= rato && voice <= setenta) || voice == britanica || voice == metal; }
        // O que «do modo» quer dizer em cada modo: onde corta, o amp. op., os díodos e quantos em série.
        static int cortaDe (int voice, int onde) { return onde != cortaDoModo ? onde : voice == azul ? cortaNoLaco : voice == natural || voice == discreto ? cortaOsDois : cortaAMassa; }
        static bool lentoDe (int voice, int amp) { return amp == ampLento || (amp == ampDoModo && (voice == rato || voice == setenta)); }
        static int diodoDe (int voice, int d)
        {
            if (d >= 0 && d < numDiodos) return d;
            return voice == setenta ? germanio : voice == aberto ? mosfet : voice == britanica ? led : voice == discreto ? assimetrico : silicio;
        }
        static int serieDe (int voice, int s) { return s > serieDoModo && s < numSeries ? s : voice == azul ? serie22 : serie11; }
        // As linhas do amp. op. com cada alimentação (a pilha fraca: 7 V, que no circuito ficam ~2,2 V).
        static constexpr float linhaPilha = 2.2f;
        static float linhaDe (int alim) { return alim == alim18V ? linha18V : alim == alimPilhaFraca ? linhaPilha : linha9V; }
        // O amp. op. lento (o dos circuitos de 1978) e o rápido: a largura de banda (Hz) e a velocidade
        // máxima da saída (V/s).
        static inline double joelhoDist = 0.9;   // onde as linhas do amp. op. das distorções começam a curvar
        static constexpr double gbwLento = 1.0e6, gbwRapido = 3.0e6, slewLento = 0.3e6, slewRapido = 13.0e6;
        // A curva do potenciómetro de Tom do Clássico (em S, "W": 10 % a um quarto, 50 % a meio, 90 %
        // a três quartos do curso).
        static double curvaW (double t)
        {
            t = juce::jlimit (0.0, 1.0, t);
            const double p = std::log (0.2) / std::log (0.5);
            return t < 0.5 ? 0.5 * std::pow (2.0 * t, p) : 1.0 - 0.5 * std::pow (2.0 * (1.0 - t), p);
        }
        // As peças de cada modo de circuito (públicas para os testes e para a bancada). drive e tom de
        // 0 a 10; graves de 0 a 10 (só a parte acima de 5 mexe no circuito); os do Clássico e do
        // Apertado são dois sistemas (o andar de corte e o de tom), os do Transparente também (o
        // tampão e o andar de ganho; o corte, o somador e o tom).
        static void redesClassico (circuito::Rede& a, circuito::Rede& b, bool apertado, float drive, float tom, float graves, float apertoHz);
        static void redesTransparente (circuito::Rede& a, circuito::Rede& b, float drive, float tom, float graves, float apertoHz);
        // v0.91: as distorções. onde: cortaNoLaco, cortaAMassa ou cortaOsDois (já resolvido por cortaDe).
        static void redesNovas (circuito::Rede& a, circuito::Rede& b, circuito::Rede& c, int voice, float drive, float tom, float apertoHz, int onde, bool lento);
        // v0.40: a curva dos potenciómetros de Drive (logarítmica, "A": 10 % da resistência a meio
        // curso), em vez do quadrado (25 %). Ver ganhoClassico e ganhoDuro.
        static double curvaA (double t) { return (std::pow (81.0, juce::jlimit (0.0, 1.0, t)) - 1.0) / 80.0; }
        // A Alimentação (v0.40): até onde o amplificador operacional consegue levar a saída (a
        // tensão menos o que ele perde de cada lado), a 9 V e a 18 V. Nas vozes em que a curva é o
        // amp. op. a bater nas linhas de alimentação (Suave, Médios, Transparente), 9 V é a curva de
        // sempre e 18 V corta 2,4 vezes (+7,5 dB) mais acima: o mesmo ganho com pouco sinal, menos
        // compressão com muito. Nos modos de díodos não muda nada: os díodos cortam a 0,3-1,8 V,
        // muito abaixo das linhas mesmo a 9 V, como nos circuitos.
        static constexpr float linha9V = 3.3f, linha18V = 7.8f;
        static float folga (int alimentacao) { return linhaDe (alimentacao) / linha9V; }

    private:
        double rate = 48000.0;
        Bypass bypass;
        juce::SmoothedValue<float> gain, outGain, toneCoef, bassNow;
        float hp = 0.0f, hpPrev = 0.0f, hpCoef = 0.0f, hpCoefOrigem = 0.0f, toneState = 0.0f;
        adaa::FirstOrder curve;
        int lastVoice = suave, lastDiodo = silicio, lastAlim = 0;
        float folgaNow = 1.0f;   // da Alimentação (só muda com a voz a sair)
        // Trocar de voz (ou de díodos) com o som a passar: o pedal sai em 5 ms, troca e volta a entrar.
        SemSalto semSalto;   // (v1.03) o atraso do som direto muda com a Qualidade e com a captura
        int atrasoSoa = -1;
        bool tinhaModelo = false;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> voiceFade;
        // Só das vozes de 2026: o passa-altos dos graves (150 Hz), a bossa dos 800 Hz (biquad,
        // forma transposta) e o passa-altos de 20 Hz que tira a parte contínua.
        float tight = 0.0f, tightPrev = 0.0f, tightCoef = 0.0f;
        float dc = 0.0f, dcPrev = 0.0f, dcCoef = 0.0f;
        float midB0 = 1.0f, midB1 = 0.0f, midB2 = 0.0f, midA1 = 0.0f, midA2 = 0.0f, midZ1 = 0.0f, midZ2 = 0.0f;
        // Os díodos (do Corte duro e dos modos de circuito), o passa-baixo antes do corte (o
        // amplificador do Corte duro) e um passa-baixo de saída a 8,5 kHz; e quanto grave se tira ao
        // que entra nos modos de circuito (Graves abaixo de 5).
        Diodos diodos;
        float lpu = 0.0f, saidaLp = 0.0f, saidaCoef = 0.0f;
        juce::SmoothedValue<float> lpCoefNow, finoNow;
        // As opções de todas as vozes: Médios (depois do corte), Mistura e Aperto.
        BiquadSuave midEq;
        juce::SmoothedValue<float> midDbNow, midHzNow, mixNow, apertoNow;
        // v0.88: os modos de circuito. Dois sistemas por modo; os botões (suavizados) refazem as
        // matrizes de 16 em 16 amostras enquanto mexem.
        circuito::Andar<Diodos> andarA, andarB;
        juce::SmoothedValue<float> driveNow, tomNow, gravesNow;
        float voltsNow = voltsOrigem;
        double circT = 0.0;            // o período com que as matrizes foram feitas (0 = por fazer)
        float circDrive = -1.0f, circTom = -1.0f, circGraves = -1.0f, circAperto = -1.0f;
        // v0.91: as distorções. Os díodos do segundo sistema (à massa) têm a sua curva (outro K);
        // onde corta, o amp. op. e os díodos em série (mudam com a voz a sair); a saída do amp. op.
        // na amostra anterior (a velocidade máxima).
        Diodos diodos2;
        circuito::Andar<Diodos> andarC;   // um terceiro sistema antes dos outros (o andar do transístor do Laranja)
        bool comC = false;
        int lastOnde = cortaAMassa, lastSerie = serie11, lastTipoTom = tomDoModo;
        // B4 (o tom à parte), B6 (o ganho) e B8 (só os graves limpos).
        BiquadSuave tomEqA, tomEqB;
        juce::SmoothedValue<float> tomPosNow, tomGravesNow, ganhoNow, limpoNow;
        float limpoLpW = 0.0f, limpoLpS = 0.0f, limpoHzAgora = 120.0f, fatorAperto = 1.0f;
        void tomAParte (int numSamples);
        std::atomic<float> luzCorte { 0.0f };
        float luzAgora = 0.0f, luzPico = 0.0f, luzSoma = 0.0f;
        int luzN = 0;
        juce::SmoothedValue<float> soloNow;
        BiquadSuave::Coefs coefsTom (int qual, float tom, float graves) const;
        bool lastLento = false;
        double slewAntes = 0.0, linhaAntesX = 0.0, linhaAntesF = 0.0;   // (a média das linhas do amp. op.)
        float hp70Coef = 0.0f;
        float hp70 = 0.0f, hp70Prev = 0.0f;
        void montaCircuito (int voice, double T, float drive, float tom, float graves, float apertoHz);
        void stageCircuito (float* d, int numSamples, int voice, int quality);
        // O Corte de agudos (passa-baixo de 2.ª ordem) e o Brilho, no som do pedal, antes da Mistura.
        BiquadSuave hiCut;
        juce::SmoothedValue<float> hiCutHzNow, hiCutMix;
        Prateleira brilhoEq;
        float brilhoDb = 0.0f;
        void agudos (int numSamples);
        // A Qualidade: 2x e 4x, só na curva.
        void stageQuality (float* d, int numSamples, int voice, int quality);
        void stageNormal (const float* d, int numSamples, int voice);
        void stageFinal (float* d, int numSamples);
        // F5: a captura (o Drive é o nível que entra no modelo) e o som direto atrasado como ela.
        void stageCaptura (const float* d, int numSamples, FonteCaptura* c);
        juce::SmoothedValue<float> capturaGanho;
        std::vector<float> capturaAnel;
        int capturaEscrita = 0;
        float capturaSeco (float x, int atraso)
        {
            capturaAnel[(size_t) capturaEscrita] = x;
            const float y = capturaAnel[(size_t) ((capturaEscrita - atraso) & (capturaAtrasoMax - 1))];
            capturaEscrita = (capturaEscrita + 1) & (capturaAtrasoMax - 1);
            return y;
        }
        juce::dsp::Oversampling<float> os2 { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true },
                                       os4 { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true },
                                       os8 { 1, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true },
                                       os16 { 1, 4, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
        juce::dsp::Oversampling<float>& osDe (int quality) { return quality <= 1 ? os2 : quality == 2 ? os4 : quality == 3 ? os8 : os16; }
        const juce::dsp::Oversampling<float>& osDe (int quality) const { return quality <= 1 ? os2 : quality == 2 ? os4 : quality == 3 ? os8 : os16; }
        // v0.91: o 2x a mais das distorções (dentro da sobreamostragem da Qualidade; o atraso dele, uns
        // microssegundos, não conta).
        juce::dsp::Oversampling<float> osDentro { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false };
        QualityDelay dryDelay;
        std::vector<float> pre, molhado, seco;
        int lastQuality = 0;
        bool dentroNaLeve = false;
        std::array<float, 2> secoAntes {};
    };

    // Tremolo: ganho = 1 - profundidade x onda, com a onda de 0 a 1 e a fase a rodar à Velocidade.
    // Ondas: suave ((1 - cos)/2), triangular e quadrada (meio ciclo inteiro, meio ciclo em baixo,
    // com rampas de cosseno de 4 ms para não estalar). As três têm a mesma média (0,5): trocar de
    // onda não muda o volume médio. Trocar de onda com o pedal a tocar faz uma passagem de 30 ms.
    // Aplica-se ao canal do meio e ao "lado" do chorus (o estéreo treme junto).
    // v0.96: Modo. Normal (o de sempre); Panorâmico (a esquerda e a direita em contrafase: o som anda
    // de um lado para o outro; em mono não treme, como num pedal a sério); Harmónico (os graves e os
    // agudos em contrafase, cortados a 700 Hz por um filtro de 1.ª ordem complementar: com os dois
    // ganhos iguais a soma é o som direto). Os três têm o mesmo volume médio. Trocar de modo a tocar
    // faz uma passagem de 30 ms.
    class Tremolo
    {
    public:
        enum Wave { suave = 0, triangular = 1, quadrada = 2 };
        // (v1.12) Mais dois, dos amps dos anos 60. Válvulas: o tremolo que mexe na polarização das válvulas de potência — com o volume em
        // baixo aparece um pouco de distorção de cruzamento, e em cima as válvulas arredondam. Fotocélula: uma lâmpada e uma fotorresistência,
        // que fecha depressa e abre devagar: o corte é seco e a volta é lenta.
        enum Modo { normal = 0, panoramico = 1, harmonico = 2, valvulas = 3, fotocelula = 4 };
        static constexpr float corteHarmonico = 700.0f;

        void prepare (double sampleRate);
        void reset() { phase = 0.0; graveMeio = graveLado = 0.0f; envRapida = envRef = recolhe = 0.0f; }
        // rateHz de 0,1 a 20 (o botão vai de 0,5 a 12; a tempo pode sair disso); depth de 0 a 1.
        // (v1.23) simetria (0,2 a 0,8): que parte da volta o volume leva a descer (0,5 = a onda de sempre, amostra a amostra; na quadrada, a
        // parte da volta com o som em cima). dinamica (0 a 1): o tremer recolhe quando se toca com força e volta quando a nota se apaga.
        void process (float* mid, float* side, int numSamples, bool on, float rateHz, float depth, int wave = suave,
                      int modo = normal, float simetria = 0.5f, float dinamica = 0.0f);
        // A fase torcida pela simetria: o meio da volta (o ponto mais baixo) cai em 'simetria'.
        static double torce (double fase, double simetria) { return fase < simetria ? 0.5 * fase / simetria : 0.5 + 0.5 * (fase - simetria) / (1.0 - simetria); }

        // A onda (0 = volume todo, 1 = o máximo da descida) numa fase de 0 a 1. rampa: a largura
        // de cada rampa da quadrada, em fração do ciclo.
        static float shape (int wave, double phase, double rampa);
        // v1.08: o ganho que repõe o volume que o tremer tira (a média da potência, menos 15 %: medido com guitarra).
        static float compensacao (float depth) { return std::pow (1.0f - depth + 0.4f * depth * depth, -0.42f); }
        bool isActive() const { return bypass.isActive(); }   // ligado ou a sair (a rampa)

    private:
        double rate = 48000.0, phase = 0.0;
        Bypass bypass;
        juce::SmoothedValue<float> depthNow, rateNow;
        int waveNow = suave, waveFrom = suave;
        juce::SmoothedValue<float> waveFade;   // 0 = a onda antiga, 1 = a nova
        int modoNow = normal, modoFrom = normal;
        juce::SmoothedValue<float> modoFade;   // 0 = o modo antigo, 1 = o novo
        float fotoLuz = 0.0f, kFecha = 0.0f, kAbre = 0.0f;   // a fotocélula
        // (v1.23) A dinâmica mede a força contra a palhetada mais forte dos últimos segundos, e não contra um volume fixo: o tremolo está
        // depois do amp, e assim responde igual com um amp baixo ou alto.
        juce::SmoothedValue<float> simetriaNow, dinamicaNow;
        float envRapida = 0.0f, envRef = 0.0f, recolhe = 0.0f, alvoRecolhe = 0.0f;
        float kSobe = 0.0f, kDesce = 0.0f, kRef = 0.0f, kRecolhe = 0.0f;
        int contaDin = 0;
        float graveMeio = 0.0f, graveLado = 0.0f, coefGrave = 0.0f;   // os graves do Harmónico (passa-baixo de 1.ª ordem)
    };

    // (v1.11) A saturação branda dos pedais de modulação antigos (os FET do phaser, o transístor do univibe, a linha de atraso do chorus): quase
    // direita com pouco sinal, a dobrar com força. 'quanto' de 0 (nada, amostra a amostra) a 1.
    inline float dobraBranda (float x, float quanto, float forca = 2.5f)
    {
        const float v = forca * x;
        return x + quanto * (x / std::sqrt (1.0f + v * v) - x);
    }

    // (v1.11) O modo Largo do Chorus: quatro vozes em vez de duas, duas de cada lado, com atrasos diferentes. Em cada par a da direita sobe
    // de tom enquanto a da esquerda desce (as voltas a 180 graus): o som abre sem parecer desafinado, e em mono as desafinações anulam-se. A
    // Profundidade é em cents, e não em milissegundos: com a volta mais depressa (o TAP) a nota não abana mais. Os graves das vozes saem
    // (ficam só no direto, ao meio) e os agudos vêm um pouco arredondados. O Clássico é o de sempre, com o chorus do JUCE.
    class ChorusLargo
    {
    public:
        void prepare (double sampleRate);
        void reset();
        // 'entra': a guitarra. esq e dir: as vozes de cada lado (sem o direto). profundidade de 0 a 1; aTempo: o 2.º par anda a metade.
        // cor (0 a 1): as vozes como as de uma linha analógica: dobram, escurecem, voltam um pouco para trás (cruzadas) e vagueiam.
        // (v1.12) analogico: em vez das quatro vozes, uma por lado como nos pedais de linha de baldes — atrasos curtos (cerca de 1,5 a 4,5 ms)
        // que andam em triângulo, um lado ao contrário do outro, mais escuras. Trocar a tocar cruza os dois em 30 ms.
        // (v1.23) ensemble: três vozes a um terço de volta umas das outras (esquerda, meio e direita), cada uma com duas voltas somadas, uma
        // devagar (a Velocidade) e outra depressa e curta: o efeito das máquinas de cordas dos anos 70. Como as três se desencontram por
        // igual, o que uma sobe as outras descem, e em mono a nota não anda. O Analógico e o Ensemble passam pelos filtros íngremes das
        // linhas de baldes (24 dB/oitava, fixos), em vez do polo suave do Largo. corteHz: os graves que ficam fora das vozes.
        enum Modo { largo = 1, analogico = 2, ensemble = 3 };
        static constexpr float corteDeOrigem = 120.0f;
        void process (const float* entra, float* esq, float* dir, int numSamples, float rateHz, float profundidade, bool aTempo, float cor = 0.0f,
                      int modo = largo, float corteHz = corteDeOrigem);
        static constexpr float centroEnsemble = 10.0f, ganhoEnsemble = 0.80f, filtroHz = 6500.0f;
        static float rapidaHz (float rateHz) { return juce::jlimit (3.0f, 7.0f, 7.5f * rateHz); }
        static float balancoMs (float profundidade) { return 0.5f + 1.1f * juce::jlimit (0.0f, 1.0f, profundidade); }   // quanto anda o atraso do Analógico (com a Cor, 1,3 vezes: de 0,8 a 5 ms)
        static constexpr float centroAnalogico = 2.9f, ganhoAnalogico = 1.0f, abreAnalogico = 1.3f;
        static float ampMs (float rateHz, float profundidade);   // quanto anda cada voz para cada lado (pública para os testes)
        static constexpr float ganho = 1.0f;    // para soar ao volume do som direto (medido com uma DI)
        static constexpr float abre = 1.6f;     // quanto se reforça a diferença entre os lados (em mono sai na soma)

    private:
        float le (double atrasoAmostras) const;
        double rate = 48000.0, faseA = 0.0, faseB = 0.0;
        std::vector<float> linha;   // cada amostra escrita duas vezes: os troços a ler são sempre seguidos
        int tamanho = 0, pos = 0;
        juce::SmoothedValue<float> rateNow, ampNow, razaoB, corNow, analogNow, balancoNow;
        double vagarA = 0.0, vagarB = 0.0;
        float voltaEsq = 0.0f, voltaDir = 0.0f;
        std::array<float, 2> grave {}, agudo {};
        float kGrave = 0.0f, kAgudo = 0.0f, corteFeito = 0.0f;
        juce::SmoothedValue<float> graveNow;   // (v1.23) o Corte de graves anda em 50 ms: de repente estalava
        juce::SmoothedValue<float> ensNow;
        double faseC = 0.0;
        struct Ingreme { float s[4] {}; };   // dois andares de 2.ª ordem (Butterworth de 4.ª)
        std::array<Ingreme, 2> ingreme {};
        float igG = 0.0f, igA1[2] {}, igA2[2] {}, igCor = -1.0f;
        void acertaIngreme (float cor);
        float passaIngreme (Ingreme&, float x) const;
    };

    // Phaser de 4 andares (o desenho clássico dos phasers de pedal dos anos 70, de domínio público):
    // quatro filtros passa-tudo de 1.ª ordem em série, com a frequência a varrer de ~200 Hz a
    // ~1,8 kHz (escala logarítmica) ao ritmo de um LFO triangular arredondado, somados ao som
    // direto em partes iguais: dão dois vales que sobem e descem. Profundidade: quanto varre.
    // Ressonância: realimentação do último andar para o primeiro (até 0,7), que afia os vales.
    // O volume médio fica o do som direto. Liga e desliga com rampa.
    // v0.96: Andares (4, 6, 8 ou 12: cada 2 andares juntam um vale; 4 = o de sempre) e Centro (o meio do
    // varrimento, de 200 Hz a 2 kHz; 600 = o de sempre). Mudar de andares a tocar faz uma passagem de
    // 30 ms entre o som de antes e o novo (os andares a mais estão sempre a correr, prontos a entrar).
    class Phaser
    {
    public:
        static constexpr int stages = 12;   // o máximo de andares
        static constexpr std::array<int, 4> opcoesAndares { 4, 6, 8, 12 };
        // (v1.23) Como varre:
        //   Moderno   - o de sempre, em oitavas à volta do Centro.
        //   Clássico  - como um pedal de quatro JFET dos anos 70 medido por Eichas, Fink, Holters e Zölzer (DAFx-14): a frequência dos andares
        //               segue a condutância dos JFET, que é direita com a tensão do oscilador: anda em hertz, não em oitavas (demora-se em
        //               cima e passa depressa em baixo), com as pontas curvas e a descida mais longa do que a subida. Com a Profundidade
        //               toda e o Centro nos 600 Hz, os andares vão de 200 a 1200 Hz (o vale de cima de ~0,5 a 2,9 kHz, como no artigo).
        //   Vibrato   - só o som dos andares, sem o direto: em vez de vales, a altura a mexer.
        //   Sobe/Desce sem fim - o «barberpole» de Esqueda, Välimäki e Parker (DAFx-15): vales espalhados por igual ao longo de sete oitavas e
        //               meia que andam sempre para o mesmo lado; nascem e morrem nas pontas com um cosseno levantado, e nunca se ouve o
        //               recomeço. Uma volta é um vale chegar ao lugar do seguinte. Andares: quantos vales; Ressonância: picos entre eles.
        enum Modo { moderno = 0, classico, vibrato, sobeSemFim, desceSemFim };
        static float voltaClassica (float fase);   // 0 a 1 ao longo de uma volta (pública para os testes)
        // (v1.03) O acerto de volume (+3,8 dB): a soma do direto com os passa-tudo cava vales e baixava o som
        // 2,3 a 4,4 dB, conforme os botões (mais com os de origem); medido com uma DI e a guitarra sintética num amp.
        static constexpr float ganho = 1.55f;
        void prepare (double sampleRate);
        void reset();
        // rateHz 0,05 a 10; depth e feedback de 0 a 1; andares 4, 6, 8 ou 12; centroHz 200 a 2000.
        void process (float* data, int numSamples, bool on, float rateHz, float depth, float feedback,
                      int andares = 4, float centroHz = 600.0f) { process (data, nullptr, numSamples, on, rateHz, depth, feedback, andares, centroHz, 0.0f); }
        // (v1.11) Em estéreo: mid e side (L = mid + side, R = mid - side; side pode ser nullptr). Cada lado passa pelos seus andares; a Largura (0 a
        // 1) desencontra-lhes as voltas, até meia volta. Com 0 e sem nada no side, é o de sempre, amostra a amostra.
        void process (float* mid, float* side, int numSamples, bool on, float rateHz, float depth, float feedback, int andares, float centroHz, float largura, float cor = 0.0f, int modo = moderno);
        // (v1.11) A Cor (0 a 1): os FET dos andares dobram, o varrimento vai mais longe e anda por igual (triangular), e a Ressonância chega
        // mais acima sem rebentar (a realimentação também dobra). A 0 é o de sempre.
        bool isActive() const { return bypass.isActive(); }   // ligado ou a sair (a rampa)

    private:
        double rate = 48000.0, phase = 0.0;
        Bypass bypass;
        juce::SmoothedValue<float> rateNow, depthNow, fbNow, centroNow;
        // Sem fim: vales (0) e picos (1), cada um um filtro de estado variável cujo ganho no centro vai de 1 (nada) ao pedido.
        struct Banda { float ic1 = 0.0f, ic2 = 0.0f, g = 0.1f, menos = 0.0f; };
        struct Escada { std::array<std::array<Banda, stages>, 2> bandas {}; std::array<double, 2> onde { -1.0, -1.0 }; };
        std::array<Escada, 2> escadas;
        void afinaEscada (Escada&, double fase, bool sobe, float centro, float prof, float fb) const;
        float passaEscada (Escada&, float x, float cor) const;
        int modoSoa = moderno;
        float modoPeso = 1.0f;       // trocar de modo: o efeito sai em 10 ms, troca, e volta a entrar
        struct Lado
        {
            std::array<float, stages> x1 {}, y1 {};
            // Cada número de andares tem a sua realimentação (a saída do seu último andar), para a troca ser
            // uma passagem entre dois sons que já estão a soar.
            std::array<float, 4> ultimos {};
        };
        std::array<Lado, 2> lados;   // a esquerda (ou o mono) e a direita
        bool aDois = false, afastados = false;   // afastados: os dois lados ainda não estão a dar o mesmo (só então se volta ao mono, senão estala)
        juce::SmoothedValue<float> larguraNow, corNow;
        float coefDe (float centro, float prof, double fase, float cor) const;
        float kDaEscada = 1.0f;
        float passa (Lado&, float x, float a, float fb, float w, int corre, float cor) const;
        static float fbDaCor (float fb, float cor) { return juce::jmin (0.9f, fb * (1.0f + 0.2f * cor) + 0.3f * cor); }
        float volumeCor = 1.0f;   // a ressonância da Cor sobe o volume: o que se lhe tira
        int andaresNow = 0, andaresDe = 0;   // índice em opcoesAndares
        juce::SmoothedValue<float> andaresFade;   // 0 = o de antes, 1 = o novo
    };

    // Univibe (o "vibrato de lâmpada" do fim dos anos 60; o princípio é de domínio público): quatro
    // passa-tudo de 1.ª ordem com frequências desencontradas (cada andar do original tinha um
    // condensador diferente: os vales espalham-se pelos graves, médios e agudos, em vez de ficarem
    // juntos como no Phaser), e as quatro frequências a mexer juntas ao ritmo de uma lâmpada. Dois
    // modos, como o original:
    //   Chorus  - o som direto e o dos passa-tudo em partes iguais: os vales a andar (o "pulsar").
    //   Vibrato - só os passa-tudo: a fase a variar dá a altura a variar (o vibrato).
    // Intensidade: quanto a lâmpada oscila (até ±1 oitava à volta do centro, devagar). Volume: 5 é o
    // volume do som direto (de 0 a 10, ±12 dB). Trocar de modo a tocar faz uma passagem de 30 ms.
    // v0.96: a lâmpada e as LDR modeladas (antes a onda era uma forma fixa, 30 % a subir e 70 % a
    // descer). O oscilador (um seno) aquece o filamento, que aquece mais depressa do que arrefece; a
    // luz cresce com o quadrado da temperatura; cada LDR (fotorresistência de CdS) segue a luz depressa
    // quando acende e devagar quando apaga, e a frequência de cada andar vai com a condutância da LDR
    // elevada a 0,65. Daí sai sozinho o "pulsar" do original: a subida rápida e a descida lenta, e,
    // com a Velocidade alta, menos profundidade (a lâmpada e as LDR não têm tempo de apagar). As
    // quatro LDR não são iguais (uma mais sensível do que a outra, como no original).
    class Univibe
    {
    public:
        static constexpr int stages = 4;
        enum Mode { chorus = 0, vibrato = 1 };
        // As frequências de cada andar com a lâmpada a meio do varrimento (Hz).
        static constexpr std::array<float, stages> stageHz { 110.0f, 330.0f, 1000.0f, 3200.0f };
        // A sensibilidade de cada LDR (o varrimento de cada andar, em relação ao do 1.º).
        static constexpr std::array<float, stages> sensibilidade { 1.0f, 0.92f, 1.06f, 0.95f };
        // O acerto de volume do modo Chorus: a soma do direto com os passa-tudo cava vales e baixa o
        // volume médio; este ganho põe-no perto do do som direto (medido nos testes).
        static constexpr float chorusGain = 1.25f;
        static constexpr float ganhoCor = 0.16f;   // (v1.11) o que a Cor tira

        // (v1.12) O circuito medido num pedal verdadeiro (Darabundit, Wedelich e Bischoff, DAFx 2019, tabela 1): o condensador de cada
        // andar, os ganhos dos dois ramos (não são iguais: cada andar é uma prateleira de agudos que varre, e não um passa-tudo puro) e a
        // fotorresistência de cada um com a lâmpada acesa, em média e apagada. Os condensadores vão de 470 pF a 220 nF: os vales ficam
        // muito mais espalhados do que no modelo de antes, e cada andar varre várias oitavas.
        enum Modelo { suave = 0, original = 1 };
        struct Andar { float farads, alfa, beta, rMin, rMedia, rMax; };
        static constexpr std::array<Andar, stages> medido { { { 15.0e-9f, 1.01f, 1.11f, 12.7e3f, 405.0e3f, 2.79e6f },
                                                              { 220.0e-9f, 0.98f, 1.09f, 6.86e3f, 233.0e3f, 2.59e6f },
                                                              { 470.0e-12f, 0.97f, 1.10f, 7.69e3f, 290.0e3f, 3.32e6f },
                                                              { 4.7e-9f, 0.95f, 1.09f, 6.22e3f, 240.0e3f, 4.16e6f } } };
        static constexpr float r6 = 4.7e3f, bloqueio = 1.0e-6f;   // a resistência em série com cada fotorresistência e o condensador de bloqueio
        // O volume ao do som direto (medido com uma DI): em repouso os vales caem em cheio na guitarra, por isso com pouca Intensidade tira mais.
        static float ganhoOriginal (float intensidade) { return 1.55f - 0.3f * intensidade; }
        static constexpr float ganhoOriginalVibrato = 0.78f;
        // (v1.23) O corte assimétrico de cada andar (o mesmo artigo, secção 3.3: os dois transístores de cada andar cortam mais de um lado; o
        // artigo diz que é pouco e não dá os números). Entra com a Cor; a força e o desvio foram postos aqui por medida (ver o teste).
        static constexpr float forcaAndar = 1.8f, desvioAndar = 0.15f;
        static float cortaAndar (float x)
        {
            const float v = forcaAndar * desvioAndar, declive = 1.0f / ((1.0f + v * v) * std::sqrt (1.0f + v * v));
            return (dobraBranda (x + desvioAndar, 1.0f, forcaAndar) - dobraBranda (desvioAndar, 1.0f, forcaAndar)) / declive;
        }
        // A fotorresistência do andar 'n' com a condutância que a lâmpada dá (ver Lampada): passa pelos três valores medidos.
        static float resistencia (int n, float condutancia);
        static float centroHz (int n, float condutancia);   // a frequência do andar (pública para os testes)

        // A lâmpada e a LDR (pública para os testes): o oscilador entra (0 a 1), saem as oitavas do
        // varrimento (0 = o centro, stageHz).
        struct Lampada
        {
            static constexpr float aqueceS = 0.010f, arrefeceS = 0.030f;   // o filamento
            static constexpr float acendeS = 0.004f, apagaS = 0.030f;      // a LDR
            static constexpr float centro = 0.65f;                         // o oscilador a meio (a lâmpada nunca apaga de todo)
            static constexpr float gama = 0.65f, folga = 0.02f, meio = 0.335f;
            void prepare (double sampleRate);
            void reset();
            float process (float oscilador);
            static float oitavas (float condutancia) { return gama * std::log2 ((condutancia + folga) / meio); }
            float temperatura = centro, condutancia = centro * centro;
            float kAquece = 0.0f, kArrefece = 0.0f, kAcende = 0.0f, kApaga = 0.0f;
        };
        // O oscilador: um seno de 0 a 1 (a fase de 0 a 1), à volta do centro com a Intensidade.
        static float oscilador (double phase, float intensidade)
        {
            return Lampada::centro - intensidade * (1.0f - Lampada::centro) * (float) std::cos (juce::MathConstants<double>::twoPi * phase);
        }

        void prepare (double sampleRate);
        void reset();
        // rateHz 0,1 a 12; intensity de 0 a 1; level de 0 a 10 (5 = 0 dB).
        void process (float* data, int numSamples, bool on, int mode, float rateHz, float intensity, float level)
        {
            process (data, nullptr, numSamples, on, mode, rateHz, intensity, level, 0.0f);
        }
        // (v1.11) Em estéreo, como no Phaser: duas lâmpadas, desencontradas pela Largura (0 a 1: até meia volta).
        void process (float* mid, float* side, int numSamples, bool on, int mode, float rateHz, float intensity, float level, float largura, float cor = 0.0f,
                      int modelo = suave);
        // (v1.11) A Cor (0 a 1): o transístor da entrada dobra (mais para um lado, como o original), a lâmpada varre mais fundo e o volume
        // pulsa com ela. A 0 é o de sempre.
        static float levelGain (float level) { return juce::Decibels::decibelsToGain ((juce::jlimit (0.0f, 10.0f, level) - 5.0f) * 2.4f); }
        bool isActive() const { return bypass.isActive(); }   // ligado ou a sair (a rampa)

    private:
        double rate = 48000.0, phase = 0.0;
        Bypass bypass;
        juce::SmoothedValue<float> rateNow, depthNow, levelNow, modeMix, larguraNow, corNow;
        struct Lado
        {
            Lampada lampada;
            float pulso = 1.0f, continua = 0.0f;   // o volume que a lâmpada dá, e a tensão contínua que a dobra deixa
            std::array<float, stages> x1 {}, y1 {}, coef {};
            std::array<float, stages> dc {};   // (v1.23) a tensão contínua que o corte de cada andar deixa
            std::array<float, stages> xo {}, yo {}, a1 {}, b0 {}, b1 {};   // o circuito medido tem os seus (os dois cruzam-se numa troca)
        };
        std::array<Lado, 2> lados;   // a esquerda (ou o mono) e a direita
        bool aDois = false, afastados = false;   // afastados: os dois lados ainda não estão a dar o mesmo (só então se volta ao mono, senão estala)
        float passa (Lado&, float x, double fase, float prof, bool acerta, float cor) const;
        float passaOriginal (Lado&, float x, double fase, float prof, bool acerta, float cor, bool andaALampada) const;
        juce::SmoothedValue<float> modeloMix;   // 0 o de antes, 1 o medido (30 ms de um para o outro)
        float kContinua = 0.0f;
    };

    // --- v0.34: Flanger, Auto-wah, Pitch e Slicer ---

    // Flanger: o som direto somado a ele próprio atrasado 0,1 a 10 ms, com o atraso a varrer ao ritmo
    // de um LFO (o princípio das duas fitas, de domínio público). Os vales do pente andam juntos,
    // espaçados por igual (o "avião a jato"). Atraso: o mínimo do varrimento; Profundidade: até 4
    // oitavas acima dele (o atraso varre em escala logarítmica, como o ouvido); Realimentação: de
    // -95 % a +95 % (positiva afia os picos nos harmónicos de 1/atraso, negativa nos ímpares: mais
    // oco). Leitura com interpolação cúbica de Hermite (4 pontos): o atraso a mexer não faz "zipper"
    // nem perde agudos como a linear. A parte molhada é normalizada pela realimentação (a energia
    // média de um pente com realimentação f é 1/(1 - f^2)) e a mistura pela soma das potências: o
    // volume médio fica o do som direto com qualquer Mistura e Realimentação.
    // Estéreo: a esquerda e a direita (meio ± lado) cada uma com a sua linha, o LFO da direita 90
    // graus à frente; em mono só o meio.
    class Flanger
    {
    public:
        static constexpr float maxDelayMs = 10.0f;
        static constexpr float sweepOctaves = 4.0f;
        void prepare (double sampleRate);   // reserva aqui as linhas
        void reset();
        // mid e side (side pode ser nullptr); estereo: processa a esquerda e a direita à parte.
        // rateHz 0,02 a 10; depth 0..1; feedback -0,95..0,95; delayMs 0,1..10; mix 0..1.
        void process (float* mid, float* side, int numSamples, bool on, bool estereo, float rateHz, float depth,
                      float feedback, float delayMs, float mix);
        // O atraso (ms) numa fase do LFO de 0 a 1 (para os testes).
        static float delayAt (float delayMs, float depth, double phase);
        // O ganho da mistura que põe o volume médio igual ao direto.
        static float mixGain (float mix) { return 1.0f / std::sqrt ((1.0f - mix) * (1.0f - mix) + mix * mix); }

    private:
        struct Linha
        {
            std::vector<float> buf;
            int mask = 0, pos = 0;
            float read (float atraso) const;
            void write (float v) { buf[(size_t) pos] = v; pos = (pos + 1) & mask; }
        };
        double rate = 48000.0, phase = 0.0;
        Bypass bypass;
        juce::SmoothedValue<float> rateNow, depthNow, fbNow, delayNow, mixNow;
        std::array<Linha, 2> linhas;
        int enche = -1;   // a ligar: amostras até as linhas terem som (-1: não está a encher)
    };

    // (v1.26) Compara o volume do que entra num pedal com o do que sai, pesados como o ouvido (perto do BS.1770: passa-alto a 100 Hz e +4 dB acima
    // dos 1,5 kHz) em 0,4 s, e dá o ganho que os iguala. Com 'segura' compara as partes mais fortes de cada um (descem 9 dB nesse tempo), e
    // não a média: num pedal que corta o som, igualar a média punha os ataques altos de mais.
    class VolumeIgual
    {
    public:
        void prepare (double sampleRate, float seguraS, float ganhoS, float maximoDb, float energiaS = 0.4f);   // energiaS: o tempo em que se mede
        void reset() { entra = sai = entraD = saiD = {}; ganhoAgora = 1.0f; }
        float ganho()   // o de agora, a cada amostra
        {
            // Só com som que se ouça: no silêncio o ganho fica onde estava.
            // (v1.27: com o estéreo contam os dois lados; em mono os da direita estão a zero)
            const float e = entra.forte + entraD.forte, s = sai.forte + saiD.forte;
            if (e > 1.0e-8f && s > 1.0e-10f)
                ganhoAgora += kGanho * (juce::jlimit (1.0f / maximo, maximo, std::sqrt (e / s)) - ganhoAgora);
            return ganhoAgora;
        }
        void ouve (float entrada, float saida) { pesa (entra, entrada); pesa (sai, saida); }
        void ouveDireita (float entrada, float saida) { pesa (entraD, entrada); pesa (saiD, saida); }

    private:
        struct Ouvido { float hp = 0.0f, hpAntes = 0.0f, alto = 0.0f, altoAntes = 0.0f, energia = 0.0f, forte = 0.0f; };
        void pesa (Ouvido& o, float x) const
        {
            o.hp = cHp * (o.hp + x - o.hpAntes);
            o.hpAntes = x;
            o.alto = cAlto * (o.alto + o.hp - o.altoAntes);
            o.altoAntes = o.hp;
            const float y = o.hp + 0.58f * o.alto;
            o.energia += kEnergia * (y * y - o.energia);
            o.forte = juce::jmax (o.energia, o.forte * kSegura);
        }
        Ouvido entra, sai, entraD, saiD;
        float cHp = 0.0f, cAlto = 0.0f, kEnergia = 0.0f, kGanho = 0.0f, kSegura = 0.0f, maximo = 1.0f, ganhoAgora = 1.0f;
    };

    // Auto-wah (filtro de envelope): um filtro de estado variável (SVF na forma TPT, de Zavalishin:
    // estável a varrer depressa) cuja frequência segue a força da palhetada. O envelope da guitarra
    // (retificada, com Ataque e Libertação) passa por uma curva 1 - e^(-k x) com k pela
    // Sensibilidade: um toque leve abre pouco, um forte abre tudo. Desde a v1.08 x é a força
    // em relação à da guitarra que lá está (o pedal aprende-a, ver 'forca'): antes contava o nível em absoluto, e com uns
    // humbuckers ou um boost antes o filtro ficava preso no topo, e com uma guitarra fraca mal se mexia. A frequência vai da Frequência
    // base até base x 2^Alcance (em oitavas), a subir ou a descer com a palhetada (o Sentido).
    // Tipo: passa-banda (o "uá" clássico) ou passa-baixo ressonante (mais gordo). Os coeficientes
    // calculam-se de 8 em 8 amostras e deslizam a direito entre os cálculos (sem degraus). O
    // passa-banda deixa passar só uma banda: um ganho pelo Q e pelo tipo (medido nos testes) põe o
    // volume perto do som direto; o Volume (5 = 0 dB) acerta o resto.
    class AutoWah
    {
    public:
        // (v1.23) passaAlto: só os agudos, com a ressonância a andar (o terceiro modo dos filtros de envolvente clássicos). vogal: dois
        // formantes a passar de «u» a «i» com a abertura (as médias de vogais faladas de Peterson e Barney, 1952): o filtro «fala».
        enum Tipo { passaBanda = 0, passaBaixo = 1, passaAlto = 2, vogal = 3, numTipos = 4 };
        static constexpr int numVogais = 5;
        static constexpr float formantes[numVogais][2] { { 300.0f, 870.0f }, { 570.0f, 840.0f }, { 730.0f, 1090.0f }, { 530.0f, 1840.0f }, { 270.0f, 2290.0f } };   // u o a e i
        static float formante (int qual, float abertura);   // abertura 0..1: de «u» a «i»
        struct Ajustes
        {
            float sensibilidade = 5.0f;   // 0..10
            float baseHz = 350.0f;
            float alcance = 2.5f;          // oitavas
            float q = 4.0f;
            float ataqueMs = 8.0f, libertacaoMs = 150.0f;
            bool desce = false;
            int tipo = passaBanda;
            float nivel = 5.0f;            // 0..10, 5 = 0 dB
            // v0.98: quem mexe o filtro. palheta = a envolvente (o de sempre); lfo = uma onda suave de
            // lfoHz (o pedal de wah a balançar sozinho, livre ou a tempo); o Alcance e o Sentido valem nos dois.
            int controlo = palheta;
            float lfoHz = 1.0f;
            // (v1.16, pedido do utilizador: «o auto wah devia dar para pôr no loop») No loop o que chega ao pedal já passou pelo amp,
            // que comprime e distorce: a força da palhetada perde-se. Com isto, o filtro mexe-se pela guitarra ouvida à entrada da
            // fila (a do ouveGuitarra deste bloco) e filtra o som que lhe chega. Em frente do amp fica como sempre.
            bool pelaGuitarra = false;
            float mistura = 1.0f;          // (v1.23) 0 só o direto, 1 só o filtro (o de sempre)
            // (v1.26) Volume estável: o pedal compara o que entra com o que sai (como o ouvido as pesa, em ~0,4 s) e acerta-se sozinho. O
            // filtro muda 5 a 7 dB conforme se toca (um riff abafado ou um acorde). O Nível passa a contar a partir daí.
            bool estavel = false;
            float cor = 0.0f;              // (v1.23) a ressonância satura (0 limpa, a de sempre): mais garganta e menos assobio
        };
        // (v1.23) fotocelula: a palheta, mas pela luz de uma fotorresistência: abre com ela e fecha depressa ao princípio e devagar no
        // fim (a luz apaga-se, a resistência demora a voltar), como nos filtros de envolvente dos anos 70.
        enum Controlo { palheta = 0, lfo = 1, fotocelula = 2 };
        void prepare (double sampleRate);
        void reset();
        void process (float* data, int numSamples, bool on, const Ajustes& a) { process (data, nullptr, numSamples, on, a); }
        // (v1.23) side: a metade da diferença entre os lados, no loop (nullptr em mono). Leva o mesmo filtro do meio.
        void process (float* mid, float* side, int numSamples, bool on, const Ajustes& a);
        // A abertura (0..1) para um envelope e uma sensibilidade, e a frequência para uma abertura.
        static float abertura (float envolvente, float sensibilidade);
        static float frequencia (float abertura, float baseHz, float alcance, bool desce);
        static float ganhoDoTipo (int tipo, float q);
        float getForca() const { return forca; }
        // (v1.08) A guitarra à entrada da fila, a cada bloco e antes do process(), com o pedal ligado ou não. Sem isto (os testes
        // do pedal sozinho), o que entra no pedal é a guitarra.
        void ouveGuitarra (const float* data, int numSamples);
        float getAberturaAgora() const { return bypass.isActive() ? aberturaAgora : -1.0f; }   // (v1.23) 0..1; -1 desligado
        float getFrequenciaAgora() const { return hzAgora; }   // para os testes e o mosaico

    private:
        double rate = 48000.0;
        Bypass bypass;
        float env = 0.0f, hzAgora = 350.0f, aberturaAgora = 0.0f;
        // (v1.08) A força com que se costuma tocar (a envolvente das notas fortes), ouvida à entrada da fila, sempre, com o pedal
        // ligado ou não: sobe quando se toca mais forte e desce 0,5 dB por segundo de som, para tocar baixinho uma parte continuar
        // a abrir pouco; nos primeiros 4 s de som, seis vezes mais depressa. O silêncio não conta. Até ±18 dB da de referência.
        static constexpr float forcaReferencia = 0.115f;
        float forca = forcaReferencia;
        int aprendido = 0;          // amostras de som já ouvidas
        // O ganho dos pedais que estão antes deste (um boost, um fuzz): a envolvente aqui contra a da entrada. Muda com o patch,
        // por isso segue-se em 0,2 s, à parte da força.
        float ganhoAntes = 1.0f;
        float envGuitarra = 0.0f, envAqui = 0.0f, mediaGuitarra = 0.0f;
        int aAcertar = 0;
        bool ouviu = false;
        std::vector<float> guitarra;   // (v1.16) a guitarra deste bloco, para o filtro a seguir quando o pedal está no loop
        int guitarraHa = 0;
        static constexpr int guitarraMax = 8192;
        float g = 0.0f, gPasso = 0.0f, k = 0.25f, kPasso = 0.0f;
        int tipoAgora = passaBanda;
        std::array<juce::SmoothedValue<float>, numTipos> pesoTipo;   // quanto soa de cada tipo (passagem de 30 ms)
        juce::SmoothedValue<float> nivelNow, qNow, baseNow, misturaNow, corNow;
        struct Lado { float ic1 = 0.0f, ic2 = 0.0f, v1[2] {}, v2[2] {}; };   // o filtro e os dois formantes
        std::array<Lado, 2> lados;   // o meio e o lado
        bool haLado = false;
        float gV[2] {}, gVPasso[2] {}, luz = 0.0f, luzPico = 0.0f, luzMix = 0.0f;
        VolumeIgual igual;         // (v1.26) o Volume estável
        float estavelMix = 0.0f;
        juce::SmoothedValue<float> lfoMix;   // 0 = a palheta, 1 = o LFO (passagem de 50 ms)
        double fase = 0.0;
    };

    // Pitch (transpositor de uma voz): a guitarra lida mais depressa ou mais devagar numa linha de
    // atraso, com saltos onde o som mais se repete (LeituraAcordes, em Oitava.h; v1.08: também com acordes,
    // antes só notas soltas). De -24 a +24 semitons, mais a Afinação fina (cents) para o
    // "detune" (o dobrar de uma voz). Não precisa
    // de saber que nota é. Acima, um passa-baixo de 4.ª ordem à entrada da
    // voz (a 0,42 x taxa / razão) tira o que passaria de Nyquist ao ler mais depressa.
    // Mistura: 0 só o direto, 1 só a voz; o ganho pela soma das potências mantém o volume.
    class PitchShifter
    {
    public:
        void prepare (double sampleRate);
        void reset();
        // semitons -24..24; cents -50..50; mix 0..1.
        void process (float* data, int numSamples, bool on, float semitons, float cents, float mix);
        static double razao (float semitons, float cents) { return std::pow (2.0, (semitons + cents * 0.01) / 12.0); }
        // v0.95: uma 2.ª voz (harmonizador), com a mesma Afinação fina; antes de cada process(). Desligada,
        // o som é, amostra a amostra, o de uma voz só; ligada, as duas somam pela potência (cada uma a 0,707).
        void segundaVoz (bool ligada, float semitons) { v2Pedida = ligada; semi2 = semitons; }
        static float mixGain (float mix) { return 1.0f / std::sqrt ((1.0f - mix) * (1.0f - mix) + mix * mix); }

    private:
        void poeFiltro (double r, bool logo) { poeFiltroDe (lp1, lp2, r, logo); }
        void poeFiltroDe (BiquadSuave& f1, BiquadSuave& f2, double r, bool logo);
        double rate = 48000.0, razaoAgora = 1.0, razao2 = 1.0;
        Bypass bypass;
        LeituraAcordes motor, motor2;
        BiquadSuave lp1, lp2, lp3, lp4;
        bool v2Pedida = false, motor2Corre = false;
        float semi2 = 7.0f;
        int enche2 = -1;
        juce::SmoothedValue<float> peso2;
        juce::SmoothedValue<float> mixNow;
        int enche = -1;   // a ligar: amostras até a leitura ter som
    };

    // Slicer (tremolo rítmico): corta o volume em padrões de passos, a tempo (Tap, DAW ou
    // metrónomo). Cada passo dura a Divisão (1/4 a 1/16 tercina); o Padrão diz que passos soam
    // (x) e quais calam (.). Os cortes têm rampas de cosseno levantado com a Suavidade (ms): sem
    // estalos. Profundidade: quanto desce nos passos calados. Como o padrão tira parte do som, um
    // ganho pela fração que soa (e a Profundidade) põe a potência média igual à do som direto:
    // com o pedal ligado não se perde volume (até +5,4 dB, nos padrões com poucos passos).
    // Aplica-se ao meio e ao lado do chorus (o estéreo corta junto).
    // v0.96: Forma de cada passo que soa: Corte (o de sempre, plano), Decaimento (cai até 15 % no fim do
    // passo, como uma nota dedilhada) e Crescendo (sobe dos 15 % até ao fim, um "swell"); as mudanças
    // de nível entre passos têm a rampa da Suavidade, e o acerto de volume conta com a forma. Estéreo
    // (0 a 1): os passos que soam alternam entre a esquerda e a direita (panorâmica de potência
    // constante, com a rampa da Suavidade); 0 = o de sempre.
    // v1.08: o padrão já não anda sempre sozinho. Preso (prende) ao compasso da DAW a tocar ou do metrónomo; senão, a 1.ª
    // palhetada depois de uma pausa recomeça-o (ouveGuitarra): antes, metade das vezes ela caía num passo calado e não se ouvia.
    class Slicer
    {
    public:
        static constexpr int numPadroes = 12;   // (v1.12; antes 6)
        // (v1.23) O padrão desenhado por quem toca: 16 passos, cada um com o seu volume (0 a 1). Pede-se com o número 'meu'.
        static constexpr int meu = numPadroes;
        using Niveis = std::array<float, 16>;
        void setMeu (const Niveis& n) { niveisMeu = n; }
        static Niveis niveisDe (int padraoN);    // os dos padrões feitos: 0 ou 1
        enum Forma { corte = 0, decaimento = 1, crescendo = 2 };
        static constexpr float fundoForma = 0.15f;   // onde acaba o Decaimento (e começa o Crescendo)
        static const char* padrao (int p);          // os passos ("x" soa, "." cala)
        void prepare (double sampleRate);
        void reset() { passoPos = posVista = 0.0; nivel = 1.0f; formaNivel = 1.0f; pan = 0.0f; igual.reset(); estavelMix = 0.0f; filtros = {}; }
        // passoHz: passos por segundo (a Divisão ao andamento); depth 0..1; suavidadeMs 0,5..30;
        // forma 0 a 2; estereo 0..1.
        void process (float* mid, float* side, int numSamples, bool on, double passoHz, int padraoN,
                      float depth, float suavidadeMs, int forma = corte, float estereo = 0.0f, float duracao = 1.0f)
        {
            Extras e;
            e.duracao = duracao;
            process (mid, side, numSamples, on, passoHz, padraoN, depth, suavidadeMs, forma, estereo, e);
        }
        // (v1.26) filtro 0..1: em vez de calar, o passo fecha um passa-baixo (a 1 não corta volume nenhum, só escurece). balanco 0..1: o 2.º passo de
        // cada par atrasa-se (a 1, a tercina). estavel: o Volume estável. Tudo a zero é o som de antes, amostra a amostra.
        struct Extras { float duracao = 1.0f, filtro = 0.0f, balanco = 0.0f; bool estavel = false; };
        void process (float* mid, float* side, int numSamples, bool on, double passoHz, int padraoN,
                      float depth, float suavidadeMs, int forma, float estereo, const Extras& e);
        static double comBalanco (double pos, double balanco);   // a posição no padrão (passos), com o balanço
        // (v1.12) duracao: a parte de cada passo que soa (0,1 a 1; 1 = o passo todo, o de sempre). Com menos, cada passo fecha antes
        // do fim, mesmo com outro que soa a seguir: notas mais curtas e secas.
        static float ganhoMedio (int padraoN, float depth, int forma = corte, float duracao = 1.0f);   // o acerto de volume (linear)
        static float ganhoMedio (const Niveis&, float depth, int forma);
        static float envolvente (int forma, float dentro);   // a forma num passo que soa (dentro: 0 a 1)
        int getPasso() const { return (int) posVista; }
        // (v1.08) Antes do process() de cada bloco. A guitarra à entrada da fila; 'forca': o nível a que se costuma tocar.
        void ouveGuitarra (const float* data, int numSamples, float forca);
        // O passo em que o padrão tem de estar no início do bloco (o compasso de fora); negativo: solto.
        void prende (double passo) { preso = passo; }
        bool isActive() const { return bypass.isActive(); }

    private:
        Niveis niveisMeu {};
        VolumeIgual igual;
        float estavelMix = 0.0f, gFiltro = 0.0f, gFiltroPasso = 0.0f;
        struct Filtro { float ic1 = 0.0f, ic2 = 0.0f; };
        std::array<Filtro, 2> filtros;   // o meio e o lado
        juce::SmoothedValue<float> filtroNow;
        double rate = 48000.0, passoPos = 0.0, posVista = 0.0;
        double preso = -1.0;
        float env = 0.0f, envDesce = 0.0f;
        // (v1.12) Cada palhetada recomeça o padrão (antes, só depois de uma pausa): o nível lento que se compara com o rápido, e o tempo
        // mínimo entre duas (80 ms).
        float envLento = 0.0f, kLentoSobe = 0.0f, kLentoDesce = 0.0f;
        int semPalhetada = 0;
        int pausa = 0;             // amostras com a guitarra calada
        int entrada = 0;           // amostras em que a rampa é curta (a palhetada que recomeçou o padrão)
        bool recomeca = false;
        Bypass bypass;
        float nivel = 1.0f;        // 0 calado, 1 aberto (antes da curva)
        float formaNivel = 1.0f;   // a forma, com a rampa da Suavidade
        float pan = 0.0f;          // -1 esquerda, 1 direita
        juce::SmoothedValue<float> depthNow, ganhoNow, estereoNow;
    };

    // EQ paramétrico (pedal no loop): passa-alto, graves em prateleira, médios em sino (frequência,
    // ganho e Q), agudos em prateleira e passa-baixo. Biquads das fórmulas do "Audio EQ Cookbook" de
    // R. Bristow-Johnson (públicas). O passa-alto no mínimo (20 Hz) e o passa-baixo no máximo (20 kHz)
    // ficam desligados; com os ganhos a 0 dB não mexe no som. Os botões andam com rampa (os filtros
    // acertam-se de 16 em 16 amostras enquanto se mexem). Liga e desliga com rampa.
    class ParametricEq
    {
    public:
        struct Settings
        {
            float hpHz = 20.0f, lowHz = 100.0f, lowDb = 0.0f, midHz = 800.0f, midDb = 0.0f, midQ = 1.0f,
                  highHz = 4000.0f, highDb = 0.0f, lpHz = 20000.0f;
            // (v1.13) Um segundo sino de médios (médios-agudos); a 0 dB não mexe em nada (o som de antes, amostra a amostra).
            float mid2Hz = 2000.0f, mid2Db = 0.0f, mid2Q = 1.0f;
            // (v1.23) Tudo neutro de origem (o som de antes, amostra a amostra): os cortes de 12 (0) a 24 dB por oitava (1), quanto cada sino
            // de médios espera pela guitarra (0 = sempre lá; 1 = só quando a zona dele salta para fora), a inclinação e o nível.
            float corte24 = 0.0f, midDin = 0.0f, mid2Din = 0.0f, inclinaDb = 0.0f, nivelDb = 0.0f;
        };
        static constexpr float hpOff = 20.0f, lpOff = 20000.0f;
        static constexpr int numFilters = 8;   // (v1.13) o 6.º é o segundo sino; (v1.23) o 7.º e o 8.º, a segunda metade dos cortes de 24 dB
        static constexpr float eixoInclina = 700.0f;

        void prepare (double sampleRate);
        void reset();
        void process (float* data, int numSamples, bool on, const Settings& s);
        float getAtua (int sino) const { return atua[(size_t) sino].load (std::memory_order_relaxed); }   // 0..1, quanto cada sino dinâmico está a trabalhar
        // Resposta (dB) numa frequência, para os testes e para desenhar a curva.
        static double responseDb (double sampleRate, const Settings& s, double hz);

    private:
        struct Coefs { double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };
        static std::array<Coefs, numFilters> design (double sampleRate, const Settings& s);
        // (v1.03) Os mesmos filtros na forma TPT (A. Simper, 2013; pública): g, k e o peso da entrada, da banda e dos
        // graves. Ao contrário da forma direta, aguenta os botões a varrer sem estalar.
        static std::array<std::array<float, 5>, numFilters> desenhaTpt (double sampleRate, const Settings& s, float hpLigado, float lpLigado);
        void apply (const Settings& s, float hpLigado, float lpLigado);

        double rate = 48000.0;
        Bypass bypass;
        std::array<juce::SmoothedValue<float>, 17> now;   // os 9 botões, quanto o passa-alto e o passa-baixo estão ligados e os 3 do 2.º sino
        std::array<std::array<float, 5>, numFilters> c {};   // g k m0 m1 m2 (ver desenhaTpt)
        std::array<std::array<float, 3>, numFilters> a {};   // os três coeficientes que saem de g e k
        void contas();
        // Os botões a mexer: os coeficientes deslizam para os de daqui a 16 amostras (sem saltos).
        std::array<std::array<float, 5>, numFilters> alvoC {}, deltaC {};
        int faltaC = 0;
        std::array<std::array<float, 2>, numFilters> z {};
        bool primeiro = true;

        // (v1.23) O ouvido de um sino dinâmico: a força da zona dele contra a média dos últimos segundos. Não tem limiar: segue o volume.
        struct Ouvido
        {
            float s1 = 0.0f, s2 = 0.0f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f, forca = 0.0f, mediaDb = 0.0f, conta = 0.0f, abre = 0.0f;
            void poe (float g, float q) { k = 1.0f / q; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
            void ouve (float x, float sobe, float desce)
            {
                const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3, b = k * v1, p = b * b;
                s1 = 2.0f * v1 - s1;
                s2 = 2.0f * v2 - s2;
                forca += (p > forca ? sobe : desce) * (p - forca);
            }
            float decide (float dt);   // de 16 em 16 amostras
        };
        std::array<Ouvido, 2> ouvidos;
        std::array<std::atomic<float>, 2> atua {};
        juce::SmoothedValue<float> ganhoBaixo { 1.0f }, ganhoAlto { 1.0f };
        float inclinaZ = 0.0f, inclinaG = 0.0f, sobeOuvido = 0.0f, desceOuvido = 0.0f;
    };

    // EQ gráfico de 5 ou 10 bandas, ±12 dB cada. As 5 nas frequências clássicas dos EQ gráficos para guitarra
    // (80, 240, 750, 2200 e 6600 Hz: graves, corpo, médios, ataque e brilho); as 10 abaixo. Cada banda é um filtro
    // de pico das fórmulas do "Audio EQ Cookbook" de R. Bristow-Johnson (públicas), com Q 0,9 nas 5 (cerca
    // de 1,5 oitavas) e 2 nas 10 (as bandas vizinhas sobrepõem-se um pouco, como num EQ gráfico)).
    // Com tudo a 0 dB não mexe no som. Liga e desliga com rampa.
    class GraphicEq
    {
    public:
        // Dois modos (o parâmetro "geq_bands"): 5 bandas largas, as de sempre, ou 10 bandas na série
        // ISO de 2/3 de oitava (100 Hz a 6,3 kHz: o que interessa numa guitarra depois do amp; abaixo
        // de 100 e acima de 6,3 kHz a cabine já corta quase tudo).
        // v0.49: um terceiro modo, 7 bandas de oitava (100 Hz a 6,4 kHz, ±15 dB: o pedal Seven Sisters).
        // O modo é o índice do "geq_bands": 0 = 5 bandas, 1 = 10, 2 = 7 (um bool antigo, falso/verdadeiro,
        // continua a dizer 5/10).
        static constexpr int maxBands = 10;
        static constexpr std::array<float, 5> frequencies5 { 80.0f, 240.0f, 750.0f, 2200.0f, 6600.0f };
        static constexpr std::array<float, 7> frequencies7 { 100.0f, 200.0f, 400.0f, 800.0f, 1600.0f, 3200.0f, 6400.0f };
        static constexpr float q7 = 1.4f;    // ~1 oitava: as vizinhas tocam-se
        static constexpr std::array<float, 10> frequencies10 { 100.0f, 160.0f, 250.0f, 400.0f, 630.0f,
                                                               1000.0f, 1600.0f, 2500.0f, 4000.0f, 6300.0f };
        static constexpr float q5 = 0.9f;    // ~1,5 oitavas
        static constexpr float q10 = 2.0f;   // ~2/3 de oitava: as vizinhas tocam-se sem buracos
        using Gains = std::array<float, maxBands>;

        static int bandCount (int modo) { return modo == 1 ? 10 : modo == 2 ? 7 : 5; }
        static float frequency (int modo, int b) { return modo == 1 ? frequencies10[(size_t) b] : modo == 2 ? frequencies7[(size_t) b] : frequencies5[(size_t) b]; }
        static float qFor (int modo) { return modo == 1 ? q10 : modo == 2 ? q7 : q5; }
        static float maxDb (int modo) { return modo == 2 ? 15.0f : 12.0f; }

        void prepare (double sampleRate);
        void reset();
        // gainsDb: só as primeiras bandCount (ten) contam.
        // nivelDb (v1.20): o fader de volume dos EQ de pedaleira, à saída das bandas (-15 a +15 dB; a 0 dB não mexe em nada).
        static constexpr float nivelMaxDb = 15.0f;
        // exato (v1.24): cada fader dá o ganho que marca. Sem ele as bandas vizinhas somam-se (dez faders a +6 dB davam +9,7).
        void process (float* data, int numSamples, bool on, int modo, const Gains& gainsDb, float nivelDb = 0.0f, bool exato = false);
        bool isActive() const { return bypass.isActive(); }   // ligado ou ainda a desligar-se

        // (v1.24) Os ganhos a dar a cada filtro para a curva passar pelos faders: quanto cada banda mexe nas outras é uma matriz (como em
        // Välimäki e Liski, 2017), que se inverte uma vez; umas voltas de acerto tiram o que não é linear. Não reserva memória.
        struct Acerto
        {
            void prepare (double sampleRate, int modo);
            Gains certos (const Gains& pedidos) const;
            double rate = 0.0;
            int modo = -1, bandas = 0;
            std::array<double, maxBands> cosseno {}, alfa {};
            std::array<std::array<double, maxBands>, maxBands> inversa {};
            double banda (int b, double db, double cosW) const;   // a resposta (dB) da banda b, com db, na frequência de cosseno cosW
        };
        static constexpr float acertoMaxDb = 30.0f;
        static Gains ganhosCertos (double sampleRate, int modo, const Gains& gainsDb);

        // Resposta (dB) numa frequência, para os testes.
        static double responseDb (double sampleRate, int modo, const Gains& gainsDb, double hz);

    private:
        double rate = 48000.0;
        Bypass bypass;
        std::array<BiquadSuave, maxBands> filters;     // deslizam: mexer num fader não estala
        std::array<juce::SmoothedValue<float>, maxBands> gainsNow;
        juce::SmoothedValue<float> nivel { 1.0f };
        std::array<Acerto, 3> acertos;
        Gains pedidos {}, alvos {};
        bool exatoAntes = false;
        int lastModo = 0;
        bool primeiro = true;
        BiquadSuave::Coefs coefs (int modo, int b, float db) const;
    };

    // Filtro de zumbido (v0.64: cancelador). Faz uma cópia do zumbido da corrente, uma soma de
    // senos em todos os harmónicos até aos 5 kHz, e subtrai-a à entrada, sem latência (o
    // cancelador com referência sinusoidal de Widrow et al., 1975). Até à v0.63 eram filtros
    // estreitos fixos só até ao 8.º harmónico (400 Hz), e com um amp de ganho alto o zumbido que
    // se ouve está quase todo acima disso (medido numa gravação com bobinas simples: 51 harmónicos
    // acima do chiado, até ~2,5 kHz).
    //  - Aprende só com a guitarra parada. Um detetor próprio, amostra a amostra: a entrada
    //    (a potência, média de 10 ms) 9 dB acima do piso (o zumbido e o chiado) é guitarra
    //    (e fica assim mais 150 ms); o piso desce logo, sobe 1 dB/s, e salta para um nível que
    //    fica parado 1 s. A
    //    tocar, a cópia fica parada e as notas passam intactas (aprender a tocar, mesmo devagar,
    //    estraga as notas e baralha a cópia: medido).
    //  - A tocar há muito tempo, a fase dos harmónicos altos perde-se (a corrente mexe uns
    //    milésimos de Hz por segundo): o harmónico h vai valendo exp (-h t² / esqueceS2) e volta a
    //    valer tudo, parado, à medida que a cópia se refaz.
    //  - A frequência da corrente anda ±0,02 Hz: nas pausas segue-se pela rotação da fase dos
    //    harmónicos (FLL), de 20 em 20 ms, até ±0,5 Hz do nominal, só quando o zumbido manda (o
    //    que sobra 10 dB abaixo da cópia: uma nota fraca que o detetor deixou passar não a desvia).
    //  - Aprende com 5 ms de atraso (LMS atrasado), para o detetor ver a palhetada antes de ela
    //    chegar à cópia.
    //  - Os osciladores de cada harmónico rodam em separado (contas que o compilador vetoriza) e
    //    acertam-se pela fase mestra (double) de bloco em bloco.
    class HumFilter
    {
    public:
        static constexpr int maxHarmonics = 100;       // 5 kHz a 50 Hz
        static constexpr double maxHz = 5000.0;
        static constexpr double tauS = 0.05;           // a constante de tempo da aprendizagem (nas pausas)
        // A cópia que se subtrai é a que se aprende, alisada num silêncio comprido: o passo rápido
        // também copia um pouco do ruído à volta de cada harmónico, e alisada a cópia fica limpa (o
        // piso que o gate ouve passa a ser o do ruído sem zumbido). Até alisaEsperaS de silêncio não
        // alisa (as pausas curtas ficam iguais); depois o alisamento cresce até alisaS em alisaRampaS.
        // A aprendizagem e o seguimento da frequência não mudam.
        static constexpr double alisaEsperaS = 2.0, alisaRampaS = 2.0, alisaS = 0.5;
        static constexpr int alisaN = 32;   // amostras entre cada passo do alisamento
        // Acima disto (média de 10 ms, dBFS) é sempre a tocar: zumbido e ruído de placa ficam muito
        // abaixo, e um som forte e parado (uma nota presa, um seno de teste perto de um harmónico)
        // não passa por zumbido mesmo que comece logo no início.
        static constexpr float tetoDb = -35.0f;
        static constexpr double fllS = 0.5;            // e a do seguimento da frequência
        static constexpr double fllBlocoS = 0.02;
        static constexpr double desvioMaxHz = 0.5;
        static constexpr int fllEsperaBlocos = 15;     // 0,3 s a aprender antes de seguir a frequência
        static constexpr double fllRestoMax = 0.1;     // e só se o que sobra for 10 dB abaixo da cópia (o zumbido manda)
        static constexpr double fllPassoMaxHz = 0.05;  // o erro medido num bloco conta no máximo isto
        static constexpr float tocaDb = 9.0f;          // acima do piso: guitarra
        static constexpr float retencaoS = 0.15f;
        static constexpr float envolventeS = 0.01f;    // a média da potência do que sobra
        static constexpr float pisoSobeDbPorS = 1.0f;
        // Um nível parado (4 dB em 1 s, quatro bocados de 250 ms) acima do piso também é piso: o
        // zumbido que volta depois de silêncio, ou que fica mais forte (uma nota morre sempre mais
        // depressa). E nos primeiros 50 ms o piso acompanha o nível (a média ainda está a encher).
        static constexpr float paradoDb = 4.0f;
        static constexpr float bocadoS = 0.25f;
        static constexpr float arranqueS = 0.05f;
        static constexpr double esqueceS2 = 150.0;
        static constexpr double voltaS = 0.3;
        // Aprende com 5 ms de atraso: o detetor vê a palhetada antes de a amostra chegar à cópia
        // (umas amostras de uma palhetada forte bastavam para estragar os harmónicos fracos).
        static constexpr double atrasoS = 0.005;

        void prepare (double sampleRate);
        void reset();
        void process (float* data, int numSamples, int baseHz);   // baseHz: 0 desligado, 50 ou 60
        // Para os testes: a frequência que segue, se está a aprender (guitarra parada) e quanto vale a cópia.
        double frequency() const { return f0; }
        bool learning() const { return retencao == 0; }
        double copiaRms() const;

    private:
        void acerta();         // os osciladores pela fase mestra e o passo pela frequência
        void fll();
        double rate = 48000.0, f0 = 0.0, fase = 0.0, mu = 0.0;
        float alisa = 1.0f;   // o passo do alisamento agora (1 = a cópia aprendida, sem alisar)
        int alisaConta = 0;
        int base = 0, harmonicos = 0, fllN = 960, fllConta = 0, retencao = 0, retencaoN = 7200;
        int limpos = 0;   // blocos do FLL seguidos a aprender (a cópia já refeita conta a partir de fllEsperaBlocos)
        double restoBloco = 0.0;   // a energia do que sobrou no bloco do FLL
        double tocaHa = 0.0;   // segundos a tocar
        float envolvente = 0.0f, piso = 1.0f, descida = 0.0f, sobe = 1.0f, limiar = 1.0f, volta = 0.0f, teto = 1.0f;   // em potência
        float parado = 1.0f, bocadoMax = 0.0f, bocadoMin = 0.0f;
        std::array<float, 4> maximos {}, minimos {};
        int bocadoN = 12000, bocadoConta = 0, bocadosCheios = 0, arranqueN = 2400, arranque = 0;
        alignas (32) std::array<float, maxHarmonics> a {}, b {}, c {}, s {}, passoC {}, passoS {}, peso {};
        alignas (32) std::array<float, maxHarmonics> cAtras {}, sAtras {};   // os osciladores de há 'atraso' amostras
        alignas (32) std::array<float, maxHarmonics> aLisa {}, bLisa {}, aSai {}, bSai {};   // a cópia alisada; vezes o peso (a que sai)
        std::vector<float> restoAtras;   // o que sobrou nas últimas 'atraso' amostras (anel)
        int atraso = 240, atrasoPos = 0;
        std::array<double, maxHarmonics> antesA {}, antesB {};
    };

    // Noise gate e redução de ruído em duas partes, como os bons pedais com entrada e saída
    // separadas: detect() ouve a guitarra limpa (à entrada, depois do ganho de entrada) e apply()
    // atua mais à frente, à saída do amp, onde está o chiado que o modelo e os pedais acrescentaram.
    // Um só ponto de ganho, em mono, controlado pela guitarra limpa (v0.27: era um gate de abrir e
    // fechar, que cortava o sustain; agora é um expansor que acompanha a nota a morrer):
    //  - Chave: passa-alto de 80 Hz e passa-baixo de 5 kHz (2.ª ordem cada), só para decidir: o
    //    zumbido e o chiado não a mantêm aberta.
    //  - Envelope: o máximo da chave numa janela deslizante de 16 ms (fila monotónica, O(1)), em
    //    dB. Cobre um período da nota mais grave (Si de 7 cordas, 16 ms): não ondula com a forma
    //    de onda. (Com os 25 ms da pesquisa um palm mute fechava ~10 ms mais tarde.)
    //  - Abre acima do limiar; abaixo do fecho (8 dB abaixo) e depois da retenção, expansor
    //    descendente: cada dB abaixo do fecho tira (razão - 1) dB, até ao range. Uma nota que
    //    morre devagar vai baixando devagar: é a guitarra que dita o fim.
    //  - A descida do ganho tem um limite de velocidade: max (mínimo, 1,5 x a inclinação do
    //    envelope), medida por regressão linear nos últimos 24 ms. Um palm mute (inclinação enorme)
    //    fecha em ~20 ms; uma nota longa desce sem se ouvir. Uma paragem seca não espera a retenção.
    //  - Subida: depressa (~1 ms) só com uma nota nova acima do limiar; senão no máximo 20 dB/s
    //    (os batimentos de um acorde a morrer não fazem o ganho tremer).
    //  - Redução de chiado (com o gate aberto): um passa-baixo que acompanha a nota. Com a guitarra
    //    forte está todo aberto; à medida que a nota morre (nos 30 dB acima do fecho do gate) desce
    //    até 'fMin', levando o chiado dos agudos, que é onde ele se ouve por baixo de uma nota a
    //    acabar. 'reduction' (0 a 1) diz até onde desce: 0 não mexe, 1 desce até 1,2 kHz.
    //  - learn(): grava uns segundos da entrada (sem tocar); takeLearned() analisa-os: o pico do
    //    ruído (para o limiar) e se há zumbido da corrente (50 ou 60 Hz).
    //  - Limiar automático (v0.31, 'automatico'): um seguidor lento do piso de ruído, sobre o mesmo
    //    envelope (dB). De 250 em 250 ms olha para o último segundo (quatro bocados): o piso é o
    //    máximo do envelope nesse segundo. Só sobe se o segundo foi estável (o envelope variou menos
    //    de 'pisoVariacaoDb' e a média da 2.ª metade ficou a menos de 'pisoInclinacaoDb' da 1.ª, ou
    //    seja, menos de 1,5 dB/s: uma nota a morrer desce sempre mais depressa) e sem palhetadas (a
    //    inclinação do envelope, a mesma da libertação, a subir mais de 'pisoAtaqueDbPorS': o ruído
    //    não sobe assim) e com som de ruído (acima de 3 kHz, pelo menos -15 dB da energia da chave:
    //    o chiado espalha-se pelos agudos, uma nota da guitarra limpa não; tremolo picking ou uma
    //    nota presa não passam por ruído; o zumbido tira-o o filtro de zumbido) e com picos de ruído
    //    (o envelope, que é o pico, 'pisoPicoDb' acima do RMS: um som afinado, mesmo agudo, fica
    //    perto dos 3 dB de um seno), e sobe no máximo
    //    'pisoSobeDbPorS'; a 1.ª vez (ainda sem piso) fica logo lá. Desce logo que o máximo do último
    //    segundo fica abaixo dele (o ruído não pode estar acima do que se ouviu). Medir o ruído
    //    semeia-o. O limiar efetivo é o maior entre o do botão e o sugerido para o piso (o mesmo de
    //    «Medir o ruído»): o Auto só sobe o limiar quando o ruído o pede. Não mexe na libertação.
    //  - v0.61 (o ruído com os modelos NAM): o zumbido da corrente também é piso. Com bobinas
    //    simples o zumbido fica bem acima do chiado, não «soa a ruído» e o piso nunca se aprendia
    //    (o gate ficava aberto). O seguidor subtrai a chave de um período da corrente antes (50 e
    //    60 Hz): se sobra menos de metade da energia, o segundo é de zumbido, e conta como piso se
    //    esteve parado (máximos e energias dos bocados iguais) e o que sobra soa a ruído ou é quase
    //    nada. Uma nota ao pé de um harmónico da corrente sobra demais ou sem agudos: não passa.
    //    humHz() diz a corrente (para o filtro de zumbido em Auto). A 1.ª vez basta meio segundo
    //    parado; o piso guardado com o estado entra por seedFloor(). Range -70 e razão 12 de origem.
    class NoiseGate
    {
    public:
        static constexpr float hysteresisDb = 8.0f;
        static constexpr float windowMs = 16.0f;         // a janela do máximo
        static constexpr float slopeMs = 24.0f;          // a regressão da inclinação
        static constexpr float closedRiseDbPerS = 20.0f; // subida sem nota nova
        static constexpr float openDbPerMs = 40.0f;      // subida com nota nova (40 dB em 1 ms)
        static constexpr float stopDbPerS = 200.0f;      // descida a partir da qual a retenção não espera
        // v0.61: fechado, o gate tira 70 dB (eram 40: com um modelo de ganho alto o ruído que
        // sobrava ouvia-se) e a razão passa a 12 (o limiar automático fica onde estava).
        static constexpr float defaultRangeDb = -70.0f, defaultRatio = 12.0f, defaultHoldMs = 40.0f;
        static constexpr float rangeDeAntesDb = -40.0f, razaoDeAntes = 8.0f;   // os de origem até à v0.60
        static constexpr float trackRangeDb = 30.0f;     // a redução de chiado atua nestes dB acima do fecho
        static constexpr float minCutoffHz = 1200.0f;    // o mais baixo a que o passa-baixo desce
        // v0.68: a redução de chiado também olha para a saída do amp. Os agudos dela (banda à volta
        // de 4,5 kHz) contra os do chiado, aprendidos com o gate fechado: acima disto (dB) começa a
        // abrir, e abre de todo 18 dB depois. Com um amp de ganho alto a guitarra morre mas a nota
        // continua forte e cheia de agudos à saída, e esses agudos tapam o chiado.
        static constexpr float saidaAgudosHz = 4500.0f;
        static constexpr float saidaMargemDb = 6.0f, saidaFaixaDb = 18.0f;
        static constexpr float saidaPisoMinS = 0.3f;     // segundos de gate fechado antes de confiar no piso
        // O seguidor do piso de ruído (limiar automático).
        static constexpr float pisoBocadoMs = 250.0f;    // de quanto em quanto tempo olha
        static constexpr int pisoBocados = 4;            // quantos bocados (o último segundo)
        static constexpr float pisoVariacaoDb = 10.0f;   // o envelope varia menos do que isto no segundo
        static constexpr float pisoInclinacaoDb = 0.75f; // entre as duas metades do segundo (1,5 dB/s)
        static constexpr float pisoSobeDbPorS = 8.0f;    // o piso sobe no máximo isto
        static constexpr float pisoMaxDb = -35.0f;       // e nunca passa daqui (nenhuma placa faz tanto ruído)
        static constexpr float pisoAtaqueDbPorS = 400.0f; // o envelope a subir assim é uma palhetada: esse segundo não conta
        static constexpr float pisoAgudosHz = 3000.0f;   // a parte da chave acima disto...
        static constexpr float pisoAgudosDb = -15.0f;    // ...tem de ter pelo menos isto da energia: ruído, não uma nota
        static constexpr float pisoPicoDb = 6.5f;        // e o envelope (pico) acima do RMS da chave: ruído ~10 dB, um seno 3 dB
        // v0.61: o zumbido da corrente (bobinas simples) também é piso. O que se repete de 20 em
        // 20 ms (50 Hz) ou de 16,7 em 16,7 ms (60 Hz) sai ao subtrair a chave de um período antes.
        static constexpr float pisoZumbidoParte = 0.5f;  // o que sobra dessa conta abaixo disto da energia: é zumbido
        static constexpr float pisoZumbidoPuro = 0.04f;  // abaixo disto já nem interessa a que soa o resto
        // v0.64: abaixo disto (RMS da chave, dBFS) não é zumbido. Com a entrada em silêncio digital,
        // o resto dos filtros a morrer depois de uma nota repetia-se e passava por zumbido de 60 Hz
        // (o filtro em Auto ficava preso nessa corrente). Nenhuma placa tem um zumbido tão baixo.
        static constexpr float pisoZumbidoMinDb = -120.0f;
        static constexpr float pisoZumbidoMaxDb = 3.0f;  // os máximos dos bocados não diferem mais do que isto
        static constexpr float pisoZumbidoEnergiaDb = 1.5f; // nem as energias
        static constexpr float pisoZumbidoFolgaDb = 1.5f; // o piso fica isto acima do máximo (o envelope de um zumbido não sai de lá)
        static constexpr int pisoBocadosPrimeiro = 2;    // a 1.ª vez basta meio segundo (o gate fecha mais cedo ao arrancar)
        static constexpr float pisoEsperaMs = 60.0f;     // depois de um reset, os filtros e a janela a assentar não contam

        // O Fecho (ms) dá a velocidade mínima de descida: 100 ms (o de origem) -> 60 dB/s.
        static float minFallFor (float releaseMs) { return 6000.0f / juce::jmax (5.0f, releaseMs); }
        // O limiar sugerido depois de medir o ruído: o ruído fica abaixo do fecho o bastante para
        // chegar ao range (com a razão de agora), sem passar de 8 a 22 dB acima do pico medido.
        static float suggestedThreshold (float ruidoDb, float rangeDb = defaultRangeDb, float ratio = defaultRatio)
        {
            const float abaixo = -rangeDb / juce::jmax (1.01f, ratio - 1.0f);
            return ruidoDb + juce::jlimit (8.0f, 22.0f, hysteresisDb + abaixo - 1.0f);
        }

        struct Ajustes
        {
            bool on = true;
            float limiarDb = -60.0f, fechoMs = 100.0f, reducao = 0.0f;
            float rangeDb = defaultRangeDb, razao = defaultRatio, holdMs = defaultHoldMs;
            bool automatico = false;   // o limiar acompanha o piso de ruído (nunca abaixo de limiarDb)
        };

        void prepare (double sampleRate, int maxBlock);
        void reset();
        void detect (const float* in, int numSamples, const Ajustes& a);
        void detect (const float* in, int numSamples, bool on, float thresholdDb, float releaseMs, float reduction = 0.0f)
        {
            Ajustes a;
            a.on = on;
            a.limiarDb = thresholdDb;
            a.fechoMs = releaseMs;
            a.reducao = reduction;
            detect (in, numSamples, a);
        }
        void apply (float* data, int numSamples);
        // v0.77 (o modelo NAM dorme): o bloco inteiro com o gate fechado de todo (a menos de 1 dB do
        // range, e o range a -60 dB ou abaixo). O que vier do amp sairia ao range (-70 dB de origem).
        bool fechadoNoBloco (int numSamples) const;
        // Em vez do apply, num bloco em que o amp não correu: silêncio, sem aprender o chiado da
        // saída (o piso dos agudos fica o de antes de dormir) nem mexer nos filtros.
        void silencia (float* data, int numSamples) { std::fill (data, data + numSamples, 0.0f); }
        float gainAt (int i) const { return gains[(size_t) i]; }
        float cutoffNow() const { return corteAtual; }   // para os testes
        bool seguirSaida = true;   // olhar também para os agudos à saída (falso: como até à v0.67; para os testes)
        float envelopeDb() const { return envDb; }       // para os testes
        float slopeDbPerS() const { return inclinacao; } // para os testes
        // O piso de ruído que o seguidor aprendeu (dBFS, o pico do envelope; NaN enquanto não sabe)
        // e o limiar com que o gate está a abrir (com o Auto, o maior entre o botão e o do piso).
        // Atualizados no fim de cada bloco; leem-se de qualquer thread.
        float noiseFloorDb() const { return pisoVisto.load (std::memory_order_relaxed); }
        // O piso que se sabia de outra vez (guardado com o estado): o seguidor parte dele.
        void seedFloor (float db) { semente.store (db); }
        // O zumbido da corrente que o seguidor do piso reconheceu no último segundo parado (0, 50
        // ou 60 Hz) quatro vezes seguidas; fica até ao próximo reset (para o filtro de zumbido em Auto).
        int humHz() const { return zumbidoVisto.load (std::memory_order_relaxed); }
        float effectiveThresholdDb() const { return limiarVisto.load (std::memory_order_relaxed); }

        // Medir o ruído: record() (chamado sempre, com a entrada antes do filtro de zumbido) grava
        // enquanto se mede; quando acaba, takeLearned() devolve a medida, uma vez.
        struct Medida { float ruidoDb = -120.0f; int zumbidoHz = 0; };
        void learn (double seconds);
        void record (const float* in, int numSamples);
        bool isLearning() const { return estado.load() == 1; }
        std::optional<Medida> takeLearned();
        // A análise (também para os testes): o pico do ruído como o detetor o vê, depois de tirado
        // o zumbido, se o houver; e a frequência do zumbido (0, 50 ou 60).
        static Medida analisa (const float* amostras, int n, double sampleRate);

        // O filtro da chave (passa-alto de 80 Hz e passa-baixo de 5 kHz, Butterworth).
        struct Chave
        {
            std::array<float, 5> hp {}, lp {};   // b0 b1 b2 a1 a2
            float h1 = 0.0f, h2 = 0.0f, l1 = 0.0f, l2 = 0.0f;
            void prepare (double sampleRate);
            void reset() { h1 = h2 = l1 = l2 = 0.0f; }
            static std::array<float, 5> butterworth (double sampleRate, double hz, bool passaAlto);
            float process (float x)
            {
                const float y = hp[0] * x + h1;
                h1 = hp[1] * x - hp[3] * y + h2;
                h2 = hp[2] * x - hp[4] * y;
                const float z = lp[0] * y + l1;
                l1 = lp[1] * y - lp[3] * z + l2;
                l2 = lp[2] * y - lp[4] * z;
                return z;
            }
        };

    private:
        double rate = 48000.0;
        std::vector<float> gains, aberturas;
        Chave chave;
        // Máximo na janela deslizante: fila monotónica (valores a descer), em anel.
        std::vector<float> filaValor;
        std::vector<juce::int64> filaPos;
        int filaMask = 0, filaIni = 0, filaFim = 0, janela = 1;
        juce::int64 posicao = 0;
        // Regressão linear do envelope (dB) nos últimos 'm' valores: somas de y e de i*y.
        std::vector<float> regAnel;
        int regM = 2, regPos = 0, regCheio = 0;
        double somaY = 0.0, somaIY = 0.0;
        float envDb = -120.0f, inclinacao = 0.0f;
        float gainDb = 0.0f;
        int hold = 0;
        bool open = true;
        // Redução de chiado: quanto está aberto (0 a 1) e o passa-baixo de 2 polos (TPT).
        float abertura = 1.0f, reducao = 0.0f, corteAtual = 20000.0f;
        float s1 = 0.0f, s2 = 0.0f;
        bool filtroAtivo = false;
        float ganhoFechado = 0.0f;   // o ganho abaixo do qual o gate está fechado de todo (0: desligado)
        // Os agudos à saída (passa-banda de 2 polos, TPT), a energia deles e a do chiado (o piso,
        // aprendido com o gate fechado; amostras aprendidas em pisoSaidaN).
        float bpA1 = 0.0f, bpA2 = 0.0f, bpA3 = 0.0f, bp1 = 0.0f, bp2 = 0.0f;
        float energiaSaida = 0.0f, pisoSaida = 0.0f, aberturaSaida = 0.0f;
        float kEnergiaSaida = 0.0f, kPisoSobe = 0.0f, kPisoDesce = 0.0f, kSaidaDesce = 0.0f;
        int pisoSaidaN = 0, pisoSaidaMinN = 1;
        // O seguidor do piso: o bocado a decorrer (máximo, mínimo, soma) e os últimos quatro.
        struct Bocado
        {
            float maximo = -120.0f, minimo = -120.0f, media = -120.0f;
            bool tocado = false;
            double energia = 0.0, agudos = 0.0;
            std::array<double, 2> resto {}, restoAgudos {};   // tirado o que se repete a 50 e a 60 Hz
        };
        std::array<Bocado, pisoBocados> bocados {};
        int bocadoN = 1, bocadoConta = 0, bocadosCheios = 0, bocadoPos = 0;
        float bocadoMax = -120.0f, bocadoMin = 0.0f;
        double bocadoSoma = 0.0, bocadoEnergia = 0.0, bocadoAgudos = 0.0;
        std::array<double, 2> bocadoResto {}, bocadoRestoAgudos {};
        bool bocadoTocado = false;
        int pisoEspera = 0;   // amostras que faltam para o seguidor começar a olhar (depois de um reset)
        // A chave e os agudos dela de há um período da corrente (50 e 60 Hz), em anel.
        std::array<std::vector<float>, 2> periodoChave, periodoAgudos;
        std::array<int, 2> periodoPos {};
        int zumbidoSegundos = 0, zumbidoQual = 0;
        std::atomic<int> zumbidoVisto { 0 };
        std::array<float, 5> agudosCoef {};   // passa-alto de 3 kHz sobre a chave (só para o piso)
        float ag1 = 0.0f, ag2 = 0.0f;
        float piso = -120.0f;
        bool temPiso = false;
        std::atomic<float> semente { std::numeric_limits<float>::quiet_NaN() };   // de «Medir o ruído»
        std::atomic<float> pisoVisto { std::numeric_limits<float>::quiet_NaN() }, limiarVisto { -60.0f };
        void pisoAcabaBocado();
        // Medir o ruído: 0 parado, 1 a gravar, 2 gravado (por analisar).
        std::vector<float> captura;
        std::atomic<int> estado { 0 };
        int capturaPos = 0, capturaAlvo = 0;
    };

    // Compressor de pedal, com dois botões como os clássicos: Sustain (quanto comprime) e Nível.
    // Detetor do pico em dB, joelho suave de 6 dB. Desde a v0.25 também: Ataque e Libertação (por
    // omissão 5 ms e 150 ms) e Mistura (compressão em paralelo: o som comprimido somado ao direto; a
    // 100 % só o comprimido).
    // v1.08: o detetor segura o pico durante meia onda da corda mais grave (o "peak hold" de sempre dos
    // compressores). Antes seguia cada amostra: o ganho tremia dentro de cada onda e distorcia as cordas
    // graves (-41 dB a 62 Hz, -32 dB com a libertação rápida; agora abaixo de -100 dB). E a compensação
    // do volume passou a ser toda: antes, quanto mais Sustain, mais baixo ficava o som.
    class Compressor
    {
    public:
        static constexpr float defaultAttackMs = 5.0f, defaultReleaseMs = 150.0f;
        void prepare (double sampleRate);
        void reset() { envDb = -120.0f; hpS1 = hpS2 = 0.0f; picoAgora = picoAntes = 0.0f; picoConta = 0; }
        // mix de 0 a 1 (1 = só o comprimido). filtroHz (v0.98): passa-alto de 2.ª ordem só no detetor
        // (o "sidechain HPF"), para os graves não puxarem a compressão das outras notas; até
        // filtroDesligado o detetor ouve o som todo, como sempre (amostra a amostra).
        static constexpr float filtroDesligado = 25.0f;
        void process (float* data, int numSamples, bool on, float sustain, float level,
                      float attackMs = defaultAttackMs, float releaseMs = defaultReleaseMs, float mix = 1.0f,
                      float filtroHz = 20.0f, float racioFixo = 0.0f);
        // (v1.12) racioFixo: 0 = o rácio vem do Sustain (2:1 a 10:1, o de sempre); acima de 1, é esse (4, 8, 12 ou 20:1) e o Sustain só
        // desce o limiar. A compensação de volume acompanha.
        static float compensacaoDb (float sustain, float racioFixo);
        // A maior redução de ganho do último bloco (dB, 0 ou negativa).
        float getGainReductionDb() const { return reductionDb.load(); }

        // Ganho estático (dB) para um nível de entrada (dB), para os testes.
        static float gainDb (float inputDb, float thresholdDb, float ratio);
        // Quanto o Sustain sobe o som para compensar (dB), e quanto subia até à v1.07 (para os estados de antes).
        static float compensacaoDb (float sustain);
        static float compensacaoDeAntesDb (float sustain);
        static constexpr float dbPorNivel = 2.4f;   // o Nível: 5 = 0 dB

    private:
        static float limiarDb (float sustain) { return -10.0f - 3.5f * sustain; }
        static float racio (float sustain) { return 2.0f + 0.8f * sustain; }
        void setTimes (float attackMs, float releaseMs);
        double rate = 48000.0;
        Bypass bypass;
        float envDb = -120.0f, attack = 0.0f, release = 0.0f, attackMsNow = -1.0f, releaseMsNow = -1.0f;
        juce::SmoothedValue<float> makeup, mixNow, sustainNow, racioNow;
        std::atomic<float> reductionDb { 0.0f };
        float picoAgora = 0.0f, picoAntes = 0.0f;   // o maior deste bocado e o do anterior
        int picoConta = 0, picoJanela = 408;
        float hpS1 = 0.0f, hpS2 = 0.0f;   // o passa-alto do detetor (SVF TPT)
        bool filtroLigado = false, eraFixo = false;
    };

    class Wah
    {
    public:
        void prepare (double sampleRate);
        void reset();
        // position: 0 (calcanhar, graves) a 1 (ponta, agudos).
        void process (float* data, int numSamples, bool on, float position);
        static float frequencyFor (float position) { return 350.0f * std::pow (2200.0f / 350.0f, juce::jlimit (0.0f, 1.0f, position)); }

    private:
        double rate = 48000.0;
        Bypass bypass;
        juce::SmoothedValue<float> pos;
        float ic1 = 0.0f, ic2 = 0.0f;
    };
}
