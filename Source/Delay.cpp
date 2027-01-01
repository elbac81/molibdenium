#include "Delay.h"
#include "Reverb.h"   // limiteSuave

namespace fx
{
namespace
{
    double tanhD (double x) { return std::tanh (x); }
    float umPolo (double hz, double rate) { return (float) std::exp (-juce::MathConstants<double>::twoPi * hz / rate); }
    float constanteDeTempo (double segundos, double rate) { return 1.0f - umPolo (1.0 / (juce::MathConstants<double>::twoPi * segundos), rate); }
    // Um ruído branco de -1 a 1 (o gerador de sempre).
    float branco (juce::uint32& semente)
    {
        semente = semente * 1664525u + 1013904223u;
        return (float) (semente >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }
    // O desvio padrão de um branco de -1 a 1 (0,577) depois de um polo 'k': o que o põe a ~1.
    float normaDoRuido (float k) { return 1.0f / (0.577f * std::sqrt (k / (2.0f - k))); }

    // As oscilações da velocidade da fita com a Fita a 100 % (partes da velocidade): a lenta (wow:
    // um cosseno cujo ritmo deriva, mais ruído lento), a que segue a rotação do motor (flutter) e a
    // diferença entre as duas pistas. Os tamanhos são escolhas minhas; a forma do flutter é medida.
    constexpr float wowFundo = 0.0026f, flutterFundo = 0.0009f, derivaFundo = 0.0016f, ladosFundo = 0.0012f;
    constexpr double wowHz = 0.6, wowDeriva = 0.45, flutterHzRef = 6.3;
    // O flutter medido numa máquina de bobinas (Chowdhury, DAFx 2019, 4.4): três harmónicos da
    // rotação, com 230 : 80 : 99 de desvio no tempo e fases 0, 13 pi/4 e -pi/10. Aqui mexe-se na
    // velocidade, que é a derivada: 230 : 160 : 297, com senos; e divide-se para dar o valor eficaz
    // de um seno de amplitude 1.
    constexpr double flutA1 = 230.0, flutA2 = 160.0, flutA3 = 297.0, flutNorma = 1.0 / 408.3;
    const double flutC2 = std::cos (13.0 * juce::MathConstants<double>::pi / 4.0), flutS2 = std::sin (13.0 * juce::MathConstants<double>::pi / 4.0);
    const double flutC3 = std::cos (-juce::MathConstants<double>::pi / 10.0), flutS3 = std::sin (-juce::MathConstants<double>::pi / 10.0);
}

double Delay::cortePerda (float fita, double tempoS, double sampleRate)
{
    // Dos 16 kHz com a fita nova aos 3 kHz com ela toda gasta, ao Tempo de referência; e sobe ou
    // desce com a velocidade da fita (a perda é pelo comprimento de onda). Abaixo da Fita de origem
    // a velocidade conta menos, para um delay quase limpo não escurecer nos Tempos compridos.
    const double base = 16000.0 * std::pow (3000.0 / 16000.0, (double) fita);
    const double quanto = juce::jlimit (0.0, 1.0, (double) fita / (double) fitaOrigem);
    const double hz = base * std::pow (tempoReferencia / juce::jmax (0.001, tempoS), quanto);
    return juce::jlimit (900.0, 0.45 * sampleRate, hz);
}

double Delay::realceHz (double tempoS)
{
    return juce::jlimit (60.0, 120.0, 90.0 * std::sqrt (tempoReferencia / juce::jmax (0.001, tempoS)));
}

float Delay::realceDb (float fita)
{
    return 3.5f * std::sqrt (juce::jlimit (0.0f, 1.0f, fita));
}

void Delay::prepare (double sampleRate)
{
    rate = sampleRate;
    juce::uint32 tamanho = 1;
    while (tamanho < (juce::uint32) (rate * maxSegundos * 1.15) + 64u)
        tamanho <<= 1;
    mascara = tamanho - 1;
    for (auto& p : pistas)
    {
        p.som.assign ((size_t) tamanho, 0.0f);
        p.pos.assign ((size_t) tamanho, 0);
    }
    fitaLimpa = true;
    limpaAte = 0;
    difusores[0].prepare (rate, 0);
    difusores[1].prepare (rate, 1);
    kSuave = constanteDeTempo (0.02, rate);
    kAtaque = constanteDeTempo (0.003, rate);
    kLargar = constanteDeTempo (0.25, rate);
    kDuck = constanteDeTempo (0.01, rate);
    kCompander = constanteDeTempo (0.010, rate);   // o retificador do NE570: 10 kOhm x 1 uF
    wWow = juce::MathConstants<double>::twoPi * wowHz / rate;
    kRuido = 1.0f - umPolo (0.8, rate);
    kRuidoLento = 1.0f - umPolo (0.25, rate);
    normRuido = normaDoRuido (kRuido);
    normRuidoLento = normaDoRuido (kRuidoLento);
    dormir = false;
    ajusta (aj);
    assenta();
    reset();
    dormir = true;   // acorda no primeiro 'ajusta' com o pedal ligado, já com os valores dele
}

void Delay::assenta()
{
    velMotor = velAlvo;
    fitaAgora = aj.fita;
    misturaAgora = aj.mistura;
    fbAgora = fbAlvo;
    hpA = hpAlvo;
    entraAgora = aj.entra && ! aj.hold ? 1.0f : 0.0f;
    difAgora = aj.difusao;
    panA = panAAlvo;
    panB = panBAlvo;
    realceAgora = realceAlvo;
    modAgora = aj.modulacao;
    holdAgora = aj.hold && aj.entra ? 1.0f : 0.0f;
    cab2Razao = aj.cabeca2;
    cab2Distancia = (juce::uint64) ((double) cab2Razao * (double) umaFita);
    cab2Nivel = cab2Razao > 0.0f ? aj.cabeca2Nivel : 0.0f;
}

void Delay::reset()
{
    // A fita começa vazia, como se tivesse andado sempre a esta velocidade.
    const double v = velMotor > 0.0f ? (double) velMotor : 1.0 / (tempoReferencia * rate);
    const auto passo = (juce::uint64) (v * (double) umaFita + 0.5);
    const bool tabelaFeita = tabelaPronta && tabelaPasso == passo;   // (v1.27) o 'arruma' já a deixou escrita, a dormir
    for (auto& p : pistas)
    {
        if (! fitaLimpa)
            std::fill (p.som.begin(), p.som.end(), 0.0f);
        p.posAgora = 0;
        p.resto = 0.0;
        // (só o bocado de fita entre as cabeças e uma folga: a leitura nunca anda para trás)
        const juce::uint32 volta = (juce::uint32) std::ceil (1.0 / v);
        if (! tabelaFeita)
            for (juce::uint32 k = 0; k <= juce::jmin (mascara, volta + 64u); ++k)
                p.pos[(size_t) ((escreve - 1u - k) & mascara)] = (juce::uint64) 0 - (juce::uint64) k * passo;
        p.idx = p.idx2 = escreve - volta - 3u;   // atrás do sítio certo: a leitura acha-o
        p.passo = passo;
        p.tom = p.tom2 = {};
        p.bp1 = p.bp2 = 0.0f;
        p.envComp = p.envExp = p.balde = p.antesDoBalde = 0.0f;
        for (auto& v : p.pre)
            v = 0.0f;
        p.sat.reset (adaa::logCosh);
    }
    for (auto& d : difusores)
        d.reset();
    faseWow = 0.0;
    flutC = 1.0;
    flutS = 0.0;
    ruidoWow = ruidoDeriva = ruidoLados = 0.0f;
    envolvente = 0.0f;
    silencio = 0;
    faseMod = 0.0;
    faseRelogio = 0.0;
    fitaLimpa = true;
    limpaAte = 0;
    tabelaPronta = false;   // (a fita vai andar: a tabela feita a dormir deixa de valer)
    tabelaFeitas = 0;
    tabelaPasso = 0;
}

void Delay::ajusta (const Ajustes& a)
{
    aj = a;
    aj.fita = a.tipo == tipoDigital ? 0.0f : juce::jlimit (0.0f, 1.0f, a.fita);
    analogAlvo = a.tipo == tipoAnalogico ? 1.0f : 0.0f;
    aj.mistura = juce::jlimit (0.0f, 1.0f, a.mistura);
    aj.repeticoes = juce::jlimit (0.0f, 1.1f, a.repeticoes);
    aj.ducking = juce::jlimit (0.0f, 1.0f, a.ducking);
    aj.difusao = juce::jlimit (0.0f, 1.0f, a.difusao);
    aj.largura = juce::jlimit (0.0f, 1.0f, a.largura);
    aj.modulacao = juce::jlimit (0.0f, 1.0f, a.modulacao);
    aj.cabeca2 = juce::jlimit (0.0f, 0.95f, a.cabeca2);
    aj.cabeca2Nivel = juce::jlimit (0.0f, 1.0f, a.cabeca2Nivel);
    wMod = juce::MathConstants<double>::twoPi * (double) juce::jlimit (0.05f, 12.0f, a.modHz) / rate;

    // O Tempo é a velocidade do motor: a fita anda 1 (a distância entre as cabeças) nesse tempo. O
    // motor tem inércia: pouca com a máquina perfeita, mais com a Fita.
    velAlvo = 1.0f / juce::jlimit (8.0f, (float) (rate * maxSegundos), a.tempoMs * 0.001f * (float) rate);
    // (v1.22) Com o Hold as cabeças ficam a um número inteiro de amostras uma da outra: o que se lê é exatamente o que se gravou
    // (sem interpolar), e o laço roda sem perder nada.
    velHold = 1.0 / std::round (1.0 / (double) velAlvo);
    kMotor = constanteDeTempo (0.08 + 0.22 * aj.fita, rate);
    // O Tempo a que a fita vai agora (o motor ainda pode estar a caminho do pedido).
    const double tempoAgora = 1.0 / (rate * (double) (velMotor > 0.0f ? velMotor : velAlvo));
    // O flutter segue a rotação do motor: 6,3 Hz ao Tempo de referência, mais depressa com tempos
    // curtos. O oscilador é uma rotação; acerta-se o tamanho a cada bloco, para não derivar.
    const double hzFlutter = juce::jlimit (2.5, 25.0, flutterHzRef * tempoReferencia / tempoAgora);
    const double wFlutter = juce::MathConstants<double>::twoPi * hzFlutter / rate;
    flutCosD = std::cos (wFlutter);
    flutSinD = std::sin (wFlutter);
    const double tamanho = std::sqrt (flutC * flutC + flutS * flutS);
    if (tamanho > 1.0e-9)
    {
        flutC /= tamanho;
        flutS /= tamanho;
    }
    else
    {
        flutC = 1.0;
        flutS = 0.0;
    }

    // Agudos: o botão (um polo; no máximo, desligado) e a perda das cabeças (dois polos), que
    // depende da Fita e da velocidade a que a fita vai.
    comAgudos = a.corteAgudos < agudoDesligado;
    poloD = poloAgudos (a.corteAgudos, rate);
    poloF = poloAgudos ((float) cortePerda (aj.fita, tempoAgora, rate), rate);
    // (v1.22) O Analógico: o relógio do chip e os filtros à volta dele (Butterworth de 4.ª ordem antes e depois).
    {
        const double relogio = relogioAnalogico (tempoAgora);
        passoRelogio = relogio / rate;
        const double g = std::tan (juce::MathConstants<double>::pi * juce::jmin (corteAnalogico (tempoAgora, aj.fita), 0.45 * rate) / rate);
        static constexpr double qs[2] { 0.54120, 1.30656 };
        bbG = (float) g;
        for (int i = 0; i < 2; ++i)
        {
            const double k = 1.0 / qs[i];
            bbA1[i] = (float) (1.0 / (1.0 + g * (g + k)));
            bbA2[i] = (float) (g / (1.0 + g * (g + k)));
        }
        ruidoChip = juce::Decibels::decibelsToGain (ruidoAnalogicoDb (aj.fita)) * 1.732f;   // (um branco de -1 a 1 tem 0,577 de valor eficaz)
    }

    // O realce dos graves da cabeça de leitura: um passa-banda (Q 0,9) somado ao som que sai.
    {
        const double g = std::tan (juce::MathConstants<double>::pi * realceHz (tempoAgora) / rate), k = 1.0 / 0.9;
        bpG = (float) g;
        bpK = (float) k;
        bpA1 = (float) (1.0 / (1.0 + g * (g + k)));
        bpA2 = (float) (g / (1.0 + g * (g + k)));
        realceAlvo = a.tipo == tipoAnalogico ? 0.0f : juce::Decibels::decibelsToGain (realceDb (aj.fita)) - 1.0f;
    }

    // Graves: o botão (no mínimo, desligado); a fita corta abaixo dos 40 Hz; e acima de 90 % de
    // repetições um passa-alto que cresce até 40 Hz, para o grave e o DC não ficarem a subir.
    float corte = a.corteGraves > graveDesligado + 0.5f ? a.corteGraves : 0.0f;
    corte = juce::jmax (corte, 40.0f * juce::jmin (1.0f, aj.fita * 4.0f));
    if (aj.repeticoes > 0.9f)
        corte = juce::jmax (corte, 40.0f * juce::jmin (1.0f, (aj.repeticoes - 0.9f) / 0.2f));
    hpCorte = corte;
    hpAlvo = corte > 0.0f ? umPolo (corte, rate) : 1.0f;

    // A Largura: a guitarra entra nas duas pistas com pesos diferentes e as repetições trocam sempre
    // de pista. A 0 os pesos são iguais (repetições ao meio); a 100 % entra só numa (ping-pong).
    const float teta = juce::MathConstants<float>::pi * 0.25f * (1.0f - aj.largura);
    panAAlvo = 1.41421356f * std::cos (teta);
    panBAlvo = 1.41421356f * std::sin (teta);
    fbAlvo = aj.entra ? aj.repeticoes : juce::jmin (aj.repeticoes, repeticoesDesligado);
    if (aj.hold && aj.entra)
        fbAlvo = 1.0f;

    if (aj.entra && dormir)
    {
        // A acordar: a fita começa vazia, já à velocidade e com os valores pedidos.
        assenta();
        reset();
        dormir = false;
    }
}

void Delay::avanca (Pista& p, double vel)
{
    // A fita andou 'vel' desde a amostra anterior: a coordenada da cabeça de gravação avança (em
    // vírgula fixa, com o resto do arredondamento guardado).
    p.resto += vel * (double) umaFita;
    p.passo = (juce::uint64) p.resto;
    p.resto -= (double) p.passo;
    p.posAgora += p.passo;
}

// O que passa agora por uma cabeça de leitura que está 'distancia' atrás da de gravação (a 1.ª: umaFita; a 2.ª, uma fração).
// 'pIdx' é a última amostra gravada que já passou por essa cabeça.
float Delay::le (Pista& p, juce::uint64 distancia, juce::uint32& pIdx)
{
    const auto passo = p.passo;
    const juce::uint64 alvo = p.posAgora - distancia;
    const auto atras = [&] (juce::uint32 k) { return (juce::int64) (alvo - p.pos[(size_t) (k & mascara)]) >= 0; };
    struct Guarda { juce::uint32& fora; juce::uint32 idx; ~Guarda() { fora = idx; } } guarda { pIdx, pIdx };
    auto& pidx = guarda.idx;

    if (escreve - pidx > mascara - 48u)   // (nunca devia) a cabeça de gravação a dar a volta: salta
        pidx = escreve - (mascara - 48u);
    // Procura a última amostra gravada que já passou pela cabeça de leitura: quase sempre é a
    // seguinte; com a fita a acelerar muito, a passos que dobram e depois por bisseção (a conta
    // exata, sem teto). Não passa da cabeça de gravação (precisa de duas amostras à frente).
    const juce::uint32 limite = escreve - 4u;
    if ((juce::int32) (limite - pidx) > 0 && atras (pidx + 1u))
    {
        juce::uint32 lo = pidx + 1u, hi = lo, salto = 1u;
        for (;;)
        {
            hi = lo + salto;
            if ((juce::int32) (limite - hi) < 0)
            {
                hi = limite + 1u;
                break;
            }
            if (! atras (hi))
                break;
            lo = hi;
            salto <<= 1;
        }
        while (hi - lo > 1u)
        {
            const juce::uint32 meio = lo + ((hi - lo) >> 1);
            if (atras (meio))
                lo = meio;
            else
                hi = meio;
        }
        pidx = lo;
    }
    const juce::uint64 v0 = p.pos[(size_t) (pidx & mascara)], v1 = p.pos[(size_t) ((pidx + 1u) & mascara)];
    const double seg = juce::jmax (1.0, (double) (juce::int64) (v1 - v0));
    const double frac = juce::jlimit (0.0, 0.999999, (double) (juce::int64) (alvo - v0) / seg);

    // Lagrange de 3.ª ordem, entre a amostra 'idx' e a seguinte.
    const float ym = p.som[(size_t) ((pidx - 1u) & mascara)], y0 = p.som[(size_t) (pidx & mascara)];
    const float y1 = p.som[(size_t) ((pidx + 1u) & mascara)], y2 = p.som[(size_t) ((pidx + 2u) & mascara)];
    const float f = (float) frac;
    const float c1 = y1 - ym * (1.0f / 3.0f) - y0 * 0.5f - y2 * (1.0f / 6.0f);
    const float c2 = (y1 + ym) * 0.5f - y0;
    const float c3 = (y2 - ym) * (1.0f / 6.0f) + (y0 - y1) * 0.5f;
    float y = ((c3 * f + c2) * f + c1) * f + y0;

    // A fita a passar mais depressa do que quando se gravou (o Tempo a encurtar): o que lá está sobe
    // de tom e o que passar de metade da frequência de amostragem dobrava-se para baixo. Lê-se com
    // um núcleo triangular esticado pela razão das velocidades (Zavalishin e Parker, 2018, 5): o
    // primeiro zero cai na frequência que se dobraria para os 0 Hz.
    const double razao = (double) passo / seg;
    if (razao > rapidoDe)
    {
        const float k = (float) juce::jmin (razao, rapidoMax), porK = 1.0f / k;
        const int de = (int) std::ceil (frac - (double) k);
        const int ate = juce::jmin ((int) std::floor (frac + (double) k), (int) (escreve - 1u - pidx));
        float soma = 0.0f, pesos = 0.0f;
        for (int n = de; n <= ate; ++n)
        {
            const float w = 1.0f - std::abs ((float) n - f) * porK;
            soma += w * p.som[(size_t) ((pidx + (juce::uint32) n) & mascara)];
            pesos += w;
        }
        if (pesos > 1.0e-6f)
            y += (float) juce::jlimit (0.0, 1.0, (razao - rapidoDe) / (rapidoTudo - rapidoDe)) * (soma / pesos - y);
    }
    return y;
}

float Delay::passaAlto (Tom& p, float x)
{
    if (hpCorte <= 0.0f)
    {
        p.hpLigado = false;
        return x;
    }
    if (! p.hpLigado)   // a ligar: começa como se já estivesse a deixar passar este sinal
    {
        p.hpX = p.hpY = x;
        p.hpLigado = true;
    }
    hpA += 0.002f * (hpAlvo - hpA);   // (v1.28: o corte desliza, não salta)
    const float y = hpA * (p.hpY + x - p.hpX);
    p.hpX = x;
    p.hpY = y;
    return y;
}

float Delay::filtra (Tom& p, float lido)
{
    // A perda das cabeças (com a Fita a 0 não entra), o corte de agudos e o de graves.
    p.lp1 += poloF * (lido - p.lp1);
    p.lp2 += poloF * (p.lp1 - p.lp2);
    float y = lido + juce::jmin (1.0f, fitaAgora * 20.0f) * (p.lp2 - lido);
    if (analogAgora > 0.0f)   // (v1.22) o Analógico: o filtro de depois do chip, 24 dB/oitava
        y += analogAgora * (passaBaixo2 (p.bb + 2, 1, passaBaixo2 (p.bb, 0, lido)) - y);
    if (comAgudos)
    {
        p.lpD += poloD * (y - p.lpD);
        y = p.lpD;
    }
    y = passaAlto (p, y);
    // (v1.22) Com o Hold o laço não perde nada: os filtros continuam a correr (ficam com o estado certo) mas o que segue é o que se leu.
    return holdAgora > 0.0f ? y + holdAgora * (lido - y) : y;
}

float Delay::realce (Pista& p, float x)
{
    // O passa-banda corre sempre (fica com o estado certo); só se soma com Fita.
    const float v1 = bpA1 * p.bp1 + bpA2 * (x - p.bp2);
    const float v2 = p.bp2 + bpG * v1;
    p.bp1 = 2.0f * v1 - p.bp1;
    p.bp2 = 2.0f * v2 - p.bp2;
    return realceAgora > 1.0e-6f ? x + realceAgora * bpK * v1 : x;
}

void Delay::grava (Pista& p, float x)
{
    // A saturação da fita (com a Fita a 0 não entra) e o limitador que prende as repetições.
    const float kF = juce::jmin (1.0f, fitaAgora * 20.0f) * (1.0f - holdAgora);   // (com o Hold, nem a saturação)
    const float chip = analogAgora * (1.0f - holdAgora);                           // (nem o chip do Analógico)
    // (v1.22) O Analógico: o compressor do compander (2:1) antes do chip; a envolvente é a média do que sai dele.
    const float seco = x;
    if (chip > 0.0f)
    {
        const float g = refCompander / juce::jmax (p.envComp, 0.01f * refCompander);   // (até +40 dB nas caudas)
        x *= 1.0f + chip * (g - 1.0f);
        p.envComp += kCompander * (std::abs (seco * g) - p.envComp);
    }
    if (kF > 0.0f)
    {
        const float drive = 1.0f + 2.2f * fitaAgora - chip * (0.5f + fitaAgora);   // (o chip: de 0,5 a 1,7)
        x += kF * (p.sat.process ((double) (x * drive), tanhD, adaa::logCosh) / drive - x);
    }
    if (chip > 0.0f)
    {
        // O expansor (1:2) segue o que sai do chip: o que ele saturou; os filtros e os degraus não contam (ficavam a dobrar).
        p.envExp += kCompander * (std::abs (x) - p.envExp);
        // O filtro de antes do chip, os degraus ao ritmo do relógio (com a passagem de um degrau ao outro repartida pela amostra
        // em que cai, para o relógio não fazer mais sujidade do que a do chip), o ruído do chip e o expansor (1:2).
        float y = passaBaixo2 (p.pre + 2, 1, passaBaixo2 (p.pre, 0, x));
        if (passoRelogio < 1.0)
        {
            float degrau = p.balde;
            if (tique)
            {
                const float novo = y + (p.antesDoBalde - y) * tiqueQuanto;
                degrau = p.balde + (novo - p.balde) * tiqueQuanto;
                p.balde = novo;
            }
            p.antesDoBalde = y;
            y += juce::jmin (1.0f, fitaAgora * 3.0f) * (degrau - y);
        }
        y += ruidoChip * branco (semente);
        y *= p.envExp * (1.0f / refCompander);
        x += chip * (y - x);
    }
    const size_t onde = (size_t) (escreve & mascara);
    // (no Analógico o teto é mais baixo: o expansor dobra, em dB, o que passar do máximo)
    p.som[onde] = limiteSuave (x, 1.0f, 2.0f - 0.5f * chip);
    p.pos[onde] = p.posAgora;
}

float Delay::ganhoDucking (float seco)
{
    const float a = std::abs (seco);
    envolvente += (a > envolvente ? kAtaque : kLargar) * (a - envolvente);
    // (v1.03) O botão desliza (~10 ms): de um salto, as repetições estalavam.
    duckAgora = std::abs (aj.ducking - duckAgora) < 1.0e-4f ? aj.ducking : duckAgora + kDuck * (aj.ducking - duckAgora);
    if (duckAgora <= 0.0f)
        return 1.0f;
    // Todo o ducking a partir de -34 dBFS na envolvente; nada abaixo de -54 dBFS.
    return 1.0f - duckAgora * juce::jlimit (0.0f, 1.0f, (envolvente - 0.002f) * (1.0f / 0.018f));
}

void Delay::arruma()
{
    if (! dormir)
        return;
    if (! fitaLimpa)
    {
        const size_t tamanho = pistas[0].som.size(), n = juce::jmin (tamanho - limpaAte, (size_t) 16384);
        for (auto& p : pistas)
            std::fill_n (p.som.begin() + (std::ptrdiff_t) limpaAte, n, 0.0f);
        limpaAte += n;
        if (limpaAte >= tamanho)
        {
            fitaLimpa = true;
            limpaAte = 0;
        }
        return;
    }
    // A tabela das posições, como o 'reset' a escreve, para o tempo que está pedido (o 'assenta' põe o motor nele ao acordar). Só
    // depois de o tempo estar parado uns blocos: com o andamento a mexer, recomeçava sempre.
    const double v = velAlvo > 0.0f ? (double) velAlvo : 1.0 / (tempoReferencia * rate);
    const auto passo = (juce::uint64) (v * (double) umaFita + 0.5);
    if (passo != passoVisto)
    {
        passoVisto = passo;
        passoParado = 0;
        return;
    }
    if (passoParado < 8)
    {
        ++passoParado;
        return;
    }
    if (passo != tabelaPasso)
    {
        tabelaPasso = passo;
        tabelaFeitas = 0;
        tabelaPronta = false;
    }
    if (tabelaPronta)
        return;
    const juce::uint32 volta = (juce::uint32) std::ceil (1.0 / v), total = juce::jmin (mascara, volta + 64u) + 1u, ate = juce::jmin (total, tabelaFeitas + 8192u);
    for (auto& p : pistas)
        for (juce::uint32 k = tabelaFeitas; k < ate; ++k)
            p.pos[(size_t) ((escreve - 1u - k) & mascara)] = (juce::uint64) 0 - (juce::uint64) k * passo;
    tabelaFeitas = ate;
    tabelaPronta = ate >= total;
}

void Delay::processa (float* esq, float* dir, int numAmostras)
{
    if (dormir)
    {
        arruma();
        return;
    }
    fitaLimpa = false;
    limpaAte = 0;
    tabelaPronta = false;
    const bool estereo = dir != nullptr;
    const bool segura = aj.hold && aj.entra;
    const float entraAlvo = aj.entra && ! segura ? 1.0f : 0.0f;
    const float holdAlvo = segura ? 1.0f : 0.0f;
    // (v1.22) A 2.ª cabeça: ao mudar de padrão o volume dela desce, ela salta e volta a subir (sem estalo).
    const bool cab2Certa = cab2Razao == aj.cabeca2;
    const float cab2Alvo = cab2Certa && cab2Razao > 0.0f ? aj.cabeca2Nivel : 0.0f;

    for (int i = 0; i < numAmostras; ++i)
    {
        const float seco = estereo ? 0.5f * (esq[i] + dir[i]) : esq[i];
        fitaAgora += kSuave * (aj.fita - fitaAgora);
        analogAgora += kSuave * (analogAlvo - analogAgora);
        misturaAgora += kSuave * (aj.mistura - misturaAgora);
        fbAgora += kSuave * (fbAlvo - fbAgora);
        entraAgora += kSuave * (entraAlvo - entraAgora);
        difAgora += kSuave * (aj.difusao - difAgora);
        panA += kSuave * (panAAlvo - panA);
        panB += kSuave * (panBAlvo - panB);
        realceAgora += kSuave * (realceAlvo - realceAgora);
        velMotor += kMotor * (velAlvo - velMotor);
        modAgora += kSuave * (aj.modulacao - modAgora);
        if (holdAgora != holdAlvo)
        {
            holdAgora += kSuave * (holdAlvo - holdAgora);
            if (std::abs (holdAgora - holdAlvo) < 1.0e-4f)
                holdAgora = holdAlvo;
        }
        if (cab2Nivel != cab2Alvo)
        {
            cab2Nivel += kSuave * (cab2Alvo - cab2Nivel);
            if (std::abs (cab2Nivel - cab2Alvo) < 1.0e-5f)
                cab2Nivel = cab2Alvo;
        }
        if (! cab2Certa && cab2Nivel <= 0.0f)
        {
            cab2Razao = aj.cabeca2;
            cab2Distancia = (juce::uint64) ((double) cab2Razao * (double) umaFita);
            for (auto& p : pistas)
            {
                p.idx2 = p.idx;   // (a 1.ª cabeça está sempre mais atrás: a leitura acha o sítio a partir dali)
                p.tom2 = {};
            }
        }

        // A velocidade da fita agora: a do motor e as oscilações (só com Fita).
        float oscila = 0.0f, lados = 0.0f;
        if (fitaAgora > 1.0e-4f)
        {
            ruidoWow += kRuidoLento * (branco (semente) - ruidoWow);
            ruidoDeriva += kRuido * (branco (semente) - ruidoDeriva);
            ruidoLados += kRuidoLento * (branco (semente) - ruidoLados);
            // O wow: o ritmo deriva ao acaso (nunca se repete igual) e soma-se ruído lento.
            faseWow += wWow * juce::jmax (0.2, 1.0 + wowDeriva * (double) (ruidoWow * normRuidoLento));
            if (faseWow > juce::MathConstants<double>::twoPi)
                faseWow -= juce::MathConstants<double>::twoPi;
            // O flutter: a rotação do motor e os dois harmónicos seguintes, com a forma medida.
            const double c = flutC * flutCosD - flutS * flutSinD, sn = flutS * flutCosD + flutC * flutSinD;
            flutC = c;
            flutS = sn;
            const double s2 = 2.0 * sn * c, c2 = c * c - sn * sn;
            const double s3 = sn * (3.0 - 4.0 * sn * sn), c3 = c * (4.0 * c * c - 3.0);
            const double flutter = -flutNorma * (flutA1 * sn + flutA2 * (s2 * flutC2 + c2 * flutS2) + flutA3 * (s3 * flutC3 + c3 * flutS3));
            // (o Analógico não tem fita a oscilar)
            const float quanto = fitaAgora * (1.0f - analogAgora);
            oscila = quanto * (wowFundo * (float) std::sin (faseWow) + flutterFundo * (float) flutter
                               + derivaFundo * ruidoDeriva * normRuido);
            if (estereo)
                lados = quanto * aj.largura * ladosFundo * ruidoLados * normRuidoLento;
        }

        // (v1.22) A Modulação: um vaivém da velocidade, em qualquer tipo; em estéreo as duas pistas vão desencontradas um quarto de
        // volta vezes a Largura (as repetições abrem para os lados).
        float mod0 = 0.0f, mod1 = 0.0f;
        if (modAgora > 1.0e-4f)
        {
            faseMod += wMod;
            if (faseMod > juce::MathConstants<double>::twoPi)
                faseMod -= juce::MathConstants<double>::twoPi;
            mod0 = modFundo * modAgora * (float) std::sin (faseMod);
            mod1 = estereo ? modFundo * modAgora * (float) std::sin (faseMod + 0.5 * juce::MathConstants<double>::pi * (double) aj.largura) : mod0;
        }

        double vel0, vel1;
        if (holdAgora >= 1.0f)
            vel0 = vel1 = velHold;   // (com o Hold nada oscila: o laço é exato)
        else
        {
            const double base = (double) velMotor + (double) holdAgora * (velHold - (double) velMotor);
            const double solto = 1.0 - (double) holdAgora;
            vel0 = base * (1.0 + solto * (double) (oscila + lados + mod0));
            vel1 = base * (1.0 + solto * (double) (oscila - lados + mod1));
        }
        avanca (pistas[0], vel0);
        float le0 = le (pistas[0], umaFita, pistas[0].idx), le1 = 0.0f;
        if (estereo)
        {
            avanca (pistas[1], vel1);
            le1 = le (pistas[1], umaFita, pistas[1].idx);
        }
        const float difusao = difAgora * (1.0f - holdAgora);   // a 0 não mexe
        le0 = difusores[0].process (le0, difusao);
        if (estereo)
            le1 = difusores[1].process (le1, difusao);
        const float r0 = filtra (pistas[0].tom, le0);
        const float r1 = estereo ? filtra (pistas[1].tom, le1) : 0.0f;
        // A 2.ª cabeça lê a mesma fita mais perto da de gravação: toca cada repetição mais cedo, e não volta à fita (o ritmo fica limpo).
        // Em estéreo sai pelo lado contrário ao da 1.ª, para o padrão saltar de um lado para o outro.
        float s0 = 0.0f, s1 = 0.0f;
        if (cab2Razao > 0.0f && (cab2Nivel > 0.0f || cab2Alvo > 0.0f))
        {
            s0 = cab2Nivel * filtra (pistas[0].tom2, le (pistas[0], cab2Distancia, pistas[0].idx2));
            if (estereo)
                s1 = cab2Nivel * filtra (pistas[1].tom2, le (pistas[1], cab2Distancia, pistas[1].idx2));
        }

        // (v1.22) O relógio do chip do Analógico: se cai um tique nesta amostra, e há quanto tempo (em partes da amostra).
        tique = false;
        if (analogAgora > 0.0f && passoRelogio < 1.0)
        {
            faseRelogio += passoRelogio;
            if (faseRelogio >= 1.0)
            {
                faseRelogio -= 1.0;
                tique = true;
                tiqueQuanto = (float) (faseRelogio / passoRelogio);
            }
        }
        const float entra = seco * entraAgora;
        if (estereo)
        {
            grava (pistas[0], entra * panA + r1 * fbAgora);
            grava (pistas[1], entra * panB + r0 * fbAgora);
        }
        else
            grava (pistas[0], entra + r0 * fbAgora);
        ++escreve;

        // O que sai leva o realce dos graves da cabeça de leitura (o que volta à fita não).
        const float mx = misturaAgora * ganhoDucking (seco);
        if (estereo)
        {
            esq[i] += realce (pistas[0], r0 + s1) * mx;
            dir[i] += realce (pistas[1], r1 + s0) * mx;
        }
        else
            esq[i] += realce (pistas[0], r0 + s0) * mx;

        if (entraAlvo <= 0.0f && entraAgora < 1.0e-4f && std::abs (r0) + std::abs (r1) < 1.0e-6f)
            ++silencio;
        else
            silencio = 0;
    }
    // A cauda acabou (silêncio durante mais do que o tempo mais longo): fica a dormir (e a fita limpa-se aos poucos).
    if (silencio > (juce::int64) (rate * (maxSegundos + 0.5)))
        dormir = true;
}

// --- O delay ao contrário (v1.12) ---

void DelayReverso::prepare (double sampleRate)
{
    rate = sampleRate;
    juce::uint32 tamanho = 1024;
    while (tamanho < (juce::uint32) (rate * maxBocado * 2.2) + 64u)
        tamanho <<= 1;
    mascara = tamanho - 1;
    for (auto& b : som)
        b.assign ((size_t) tamanho, 0.0f);
    limpo = true;
    limpaAte = 0;
    kSuave = (float) (1.0 - std::exp (-1.0 / (0.02 * rate)));
    nAgora = nAlvo = (float) (0.38 * rate);
    reset();
}

void DelayReverso::arruma()
{
    if (! dormir || limpo)
        return;
    const size_t tamanho = som[0].size(), n = juce::jmin (tamanho - limpaAte, (size_t) 16384);
    for (auto& b : som)
        std::fill_n (b.begin() + (std::ptrdiff_t) limpaAte, n, 0.0f);
    limpaAte += n;
    if (limpaAte >= tamanho)
    {
        limpo = true;
        limpaAte = 0;
    }
}

void DelayReverso::reset()
{
    if (! limpo)
        for (auto& b : som)
            std::fill (b.begin(), b.end(), 0.0f);
    limpo = true;
    limpaAte = 0;
    lp.fill (0.0f);
    fase = 0.0;
    escreve = 0;
    silencio = 0;
    fbAgora = fbAlvo;
    misturaAgora = misturaAlvo;
    entraAgora = 0.0f;
    dormir = true;
}

void DelayReverso::ajusta (float tempoMs, float repeticoes, float mistura, float corteAgudos, bool entra)
{
    // Um bocado mais comprido do que cabe fica com metade (continua a tempo).
    double n = juce::jmax (0.03, (double) tempoMs * 0.001);
    while (n > maxBocado)
        n *= 0.5;
    nAlvo = (float) (n * rate);
    fbAlvo = juce::jlimit (0.0f, 0.95f, repeticoes);
    misturaAlvo = juce::jlimit (0.0f, 1.0f, mistura);
    polo = corteAgudos < 19999.0f ? 1.0f - std::exp (-juce::MathConstants<float>::twoPi * corteAgudos / (float) rate) : 1.0f;
    entraAlvo = entra ? 1.0f : 0.0f;
    if (entra && dormir)
    {
        reset();
        nAgora = nAlvo;
        dormir = false;
    }
}

void DelayReverso::processa (float* esq, float* dir, int numAmostras)
{
    if (dormir)
    {
        arruma();
        return;
    }
    limpo = false;
    limpaAte = 0;
    const int canais = dir != nullptr ? 2 : 1;
    float* io[2] { esq, dir };
    for (int i = 0; i < numAmostras; ++i)
    {
        nAgora += kSuave * (nAlvo - nAgora);
        fbAgora += kSuave * (fbAlvo - fbAgora);
        misturaAgora += kSuave * (misturaAlvo - misturaAgora);
        entraAgora += kSuave * (entraAlvo - entraAgora);
        fase += 1.0 / (double) nAgora;
        if (fase >= 1.0)
            fase -= 1.0;
        float soma = 0.0f;
        for (int c = 0; c < canais; ++c)
        {
            auto& b = som[(size_t) c];
            float lido = 0.0f;
            for (int cabeca = 0; cabeca < 2; ++cabeca)
            {
                // A cabeça anda para trás: o atraso cresce de 0 a dois bocados enquanto a fase vai de 0 a 1.
                double p = fase + 0.5 * cabeca;
                if (p >= 1.0)
                    p -= 1.0;
                const double atraso = 2.0 * (double) nAgora * p;
                const auto inteiro = (juce::uint32) atraso;
                const float frac = (float) (atraso - (double) inteiro);
                const float a = b[(size_t) ((escreve - 1u - inteiro) & mascara)], a2 = b[(size_t) ((escreve - 2u - inteiro) & mascara)];
                const float janela = (float) std::sin (juce::MathConstants<double>::pi * p);
                lido += janela * janela * (a + frac * (a2 - a));
            }
            lp[(size_t) c] += polo * (lido - lp[(size_t) c]);
            const float volta = lp[(size_t) c];
            b[(size_t) (escreve & mascara)] = juce::jlimit (-2.0f, 2.0f, io[c][i] * entraAgora + volta * fbAgora);
            io[c][i] += misturaAgora * volta;
            soma += std::abs (volta);
        }
        ++escreve;
        if (entraAlvo <= 0.0f && entraAgora < 1.0e-4f && soma < 1.0e-6f)
            ++silencio;
        else
            silencio = 0;
    }
    if (silencio > (juce::int64) (rate * (2.0 * maxBocado + 0.5)))
        dormir = true;
}

// --- Difusão ---

void DifusorDelay::prepare (double sampleRate, int lado)
{
    static constexpr float ms[2][4] { { 5.3f, 9.7f, 15.1f, 23.3f }, { 6.1f, 10.9f, 16.7f, 21.1f } };
    for (size_t k = 0; k < ap.size(); ++k)
    {
        ap[k].n = juce::jmax (1, (int) (ms[lado & 1][k] * 0.001 * sampleRate));
        ap[k].buf.assign ((size_t) ap[k].n, 0.0f);
        ap[k].pos = 0;
    }
}

void DifusorDelay::reset()
{
    for (auto& a : ap)
    {
        std::fill (a.buf.begin(), a.buf.end(), 0.0f);
        a.pos = 0;
    }
}
}
