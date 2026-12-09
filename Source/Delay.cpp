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

    // As oscilações da velocidade da fita com a Fita a 100 % (partes da velocidade): a lenta (wow),
    // a que segue a rotação do motor (flutter), a deriva ao acaso e a diferença entre as duas pistas.
    constexpr float wowFundo = 0.0030f, flutterFundo = 0.0009f, derivaFundo = 0.0010f, ladosFundo = 0.0012f;
    constexpr double wowHz = 0.6, flutterHzRef = 6.3, flutterTempoRef = 0.38;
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
        p.vel.assign ((size_t) tamanho, 0.0f);
    }
    difusores[0].prepare (rate, 0);
    difusores[1].prepare (rate, 1);
    kSuave = constanteDeTempo (0.02, rate);
    kAtaque = constanteDeTempo (0.003, rate);
    kLargar = constanteDeTempo (0.25, rate);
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
    entraAgora = aj.entra ? 1.0f : 0.0f;
    difAgora = aj.difusao;
    panA = panAAlvo;
    panB = panBAlvo;
}

void Delay::reset()
{
    const float v = velMotor > 0.0f ? velMotor : 1.0f / (float) (0.38 * rate);
    const float t = 1.0f / v, teto = std::ceil (t);
    for (auto& p : pistas)
    {
        std::fill (p.som.begin(), p.som.end(), 0.0f);
        std::fill (p.vel.begin(), p.vel.end(), v);
        p.idx = escreve - (juce::uint32) teto - 1u;   // (a 1.ª leitura anda uma amostra antes de ler)
        p.frac = (double) (teto - t);
        p.divida = 0.0;
        p.velAntes = v;
        p.lpD = p.lp1 = p.lp2 = p.hpX = p.hpY = 0.0f;
        p.hpLigado = false;
        p.sat.reset (adaa::logCosh);
    }
    for (auto& d : difusores)
        d.reset();
    faseWow = faseFlutter = 0.0;
    ruidoWow = ruidoDeriva = ruidoLados = 0.0f;
    envolvente = 0.0f;
    silencio = 0;
}

void Delay::ajusta (const Ajustes& a)
{
    aj = a;
    aj.fita = juce::jlimit (0.0f, 1.0f, a.fita);
    aj.mistura = juce::jlimit (0.0f, 1.0f, a.mistura);
    aj.repeticoes = juce::jlimit (0.0f, 1.1f, a.repeticoes);
    aj.ducking = juce::jlimit (0.0f, 1.0f, a.ducking);
    aj.difusao = juce::jlimit (0.0f, 1.0f, a.difusao);
    aj.largura = juce::jlimit (0.0f, 1.0f, a.largura);

    // O Tempo é a velocidade do motor: a fita anda 1 (a distância entre as cabeças) nesse tempo. O
    // motor tem inércia: pouca com a máquina perfeita, mais com a Fita.
    velAlvo = 1.0f / juce::jlimit (8.0f, (float) (rate * maxSegundos), a.tempoMs * 0.001f * (float) rate);
    kMotor = constanteDeTempo (0.08 + 0.22 * aj.fita, rate);
    // O flutter segue a rotação do motor: 6,3 Hz a 380 ms, mais depressa com tempos curtos.
    const double hzFlutter = juce::jlimit (2.5, 25.0, flutterHzRef * flutterTempoRef * rate * (double) (velMotor > 0.0f ? velMotor : velAlvo));
    wFlutter = juce::MathConstants<double>::twoPi * hzFlutter / rate;

    // Agudos: o botão (um polo; no máximo, desligado) e a perda das cabeças (dois polos, dos 16 kHz
    // com a fita nova aos 3 kHz com ela toda gasta).
    comAgudos = a.corteAgudos < agudoDesligado;
    poloD = poloAgudos (a.corteAgudos, rate);
    poloF = poloAgudos ((float) juce::jmin (16000.0 * std::pow (3000.0 / 16000.0, (double) aj.fita), 0.45 * rate), rate);

    // Graves: o botão (no mínimo, desligado); a fita corta abaixo dos 40 Hz; e acima de 90 % de
    // repetições um passa-alto que cresce até 40 Hz, para o grave e o DC não ficarem a subir.
    float corte = a.corteGraves > graveDesligado + 0.5f ? a.corteGraves : 0.0f;
    corte = juce::jmax (corte, 40.0f * juce::jmin (1.0f, aj.fita * 4.0f));
    if (aj.repeticoes > 0.9f)
        corte = juce::jmax (corte, 40.0f * juce::jmin (1.0f, (aj.repeticoes - 0.9f) / 0.2f));
    hpCorte = corte;
    hpA = corte > 0.0f ? umPolo (corte, rate) : 1.0f;

    // A Largura: a guitarra entra nas duas pistas com pesos diferentes e as repetições trocam sempre
    // de pista. A 0 os pesos são iguais (repetições ao meio); a 100 % entra só numa (ping-pong).
    const float teta = juce::MathConstants<float>::pi * 0.25f * (1.0f - aj.largura);
    panAAlvo = 1.41421356f * std::cos (teta);
    panBAlvo = 1.41421356f * std::sin (teta);
    fbAlvo = aj.entra ? aj.repeticoes : juce::jmin (aj.repeticoes, repeticoesDesligado);

    if (aj.entra && dormir)
    {
        // A acordar: a fita começa vazia, já à velocidade e com os valores pedidos.
        assenta();
        reset();
        dormir = false;
    }
}

float Delay::le (Pista& p)
{
    // A fita andou 'velAntes' desde a amostra anterior: a cabeça de leitura anda o mesmo, pelos
    // bocados de fita que cada amostra gravada ocupa.
    double resto = (double) p.velAntes + p.divida;
    for (int passos = 0;;)
    {
        const double seg = juce::jmax (1.0e-12, (double) p.vel[(size_t) (p.idx & mascara)]);
        const double falta = seg * (1.0 - p.frac);
        if (resto < falta)
        {
            p.frac += resto / seg;
            resto = 0.0;
            break;
        }
        if (escreve - p.idx <= 4u)   // colada à cabeça de gravação: não passa dela
        {
            resto = 0.0;
            break;
        }
        if (passos++ >= maxPassos)   // a fita a acelerar muito: o resto fica para as amostras seguintes
            break;
        resto -= falta;
        ++p.idx;
        p.frac = 0.0;
    }
    p.divida = resto;
    if (p.frac > 0.999999)
        p.frac = 0.999999;
    if (escreve - p.idx > mascara - 8u)   // (nunca devia) a cabeça de gravação a dar a volta: salta
        p.idx = escreve - (mascara - 8u);

    // Lagrange de 3.ª ordem, entre a amostra 'idx' e a seguinte.
    const float ym = p.som[(size_t) ((p.idx - 1u) & mascara)], y0 = p.som[(size_t) (p.idx & mascara)];
    const float y1 = p.som[(size_t) ((p.idx + 1u) & mascara)], y2 = p.som[(size_t) ((p.idx + 2u) & mascara)];
    const float f = (float) p.frac;
    const float c1 = y1 - ym * (1.0f / 3.0f) - y0 * 0.5f - y2 * (1.0f / 6.0f);
    const float c2 = (y1 + ym) * 0.5f - y0;
    const float c3 = (y2 - ym) * (1.0f / 6.0f) + (y0 - y1) * 0.5f;
    return ((c3 * f + c2) * f + c1) * f + y0;
}

float Delay::passaAlto (Pista& p, float x)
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
    const float y = hpA * (p.hpY + x - p.hpX);
    p.hpX = x;
    p.hpY = y;
    return y;
}

float Delay::filtra (Pista& p, float lido)
{
    // A perda das cabeças (com a Fita a 0 não entra), o corte de agudos e o de graves.
    p.lp1 += poloF * (lido - p.lp1);
    p.lp2 += poloF * (p.lp1 - p.lp2);
    float y = lido + juce::jmin (1.0f, fitaAgora * 20.0f) * (p.lp2 - lido);
    if (comAgudos)
    {
        p.lpD += poloD * (y - p.lpD);
        y = p.lpD;
    }
    return passaAlto (p, y);
}

void Delay::grava (Pista& p, float x, float vel)
{
    // A saturação da fita (com a Fita a 0 não entra) e o limitador que prende as repetições.
    const float kF = juce::jmin (1.0f, fitaAgora * 20.0f);
    if (kF > 0.0f)
    {
        const float drive = 1.0f + 2.2f * fitaAgora;
        x += kF * (p.sat.process ((double) (x * drive), tanhD, adaa::logCosh) / drive - x);
    }
    const size_t onde = (size_t) (escreve & mascara);
    p.som[onde] = limiteSuave (x, 1.0f, 2.0f);
    p.vel[onde] = vel;
    p.velAntes = vel;
}

float Delay::ganhoDucking (float seco)
{
    const float a = std::abs (seco);
    envolvente += (a > envolvente ? kAtaque : kLargar) * (a - envolvente);
    if (aj.ducking <= 0.0f)
        return 1.0f;
    // Todo o ducking a partir de -34 dBFS na envolvente; nada abaixo de -54 dBFS.
    return 1.0f - aj.ducking * juce::jlimit (0.0f, 1.0f, (envolvente - 0.002f) * (1.0f / 0.018f));
}

void Delay::processa (float* esq, float* dir, int numAmostras)
{
    if (dormir)
        return;
    const bool estereo = dir != nullptr;
    const float entraAlvo = aj.entra ? 1.0f : 0.0f;

    for (int i = 0; i < numAmostras; ++i)
    {
        const float seco = estereo ? 0.5f * (esq[i] + dir[i]) : esq[i];
        fitaAgora += kSuave * (aj.fita - fitaAgora);
        misturaAgora += kSuave * (aj.mistura - misturaAgora);
        fbAgora += kSuave * (fbAlvo - fbAgora);
        entraAgora += kSuave * (entraAlvo - entraAgora);
        difAgora += kSuave * (aj.difusao - difAgora);
        panA += kSuave * (panAAlvo - panA);
        panB += kSuave * (panBAlvo - panB);
        velMotor += kMotor * (velAlvo - velMotor);

        // A velocidade da fita agora: a do motor e as oscilações (só com Fita).
        float oscila = 0.0f, lados = 0.0f;
        if (fitaAgora > 1.0e-4f)
        {
            ruidoWow += kRuidoLento * (branco (semente) - ruidoWow);
            ruidoDeriva += kRuido * (branco (semente) - ruidoDeriva);
            ruidoLados += kRuidoLento * (branco (semente) - ruidoLados);
            faseWow += wWow * (1.0 + 0.3 * (double) (ruidoWow * normRuidoLento));   // quase periódica
            if (faseWow > juce::MathConstants<double>::twoPi)
                faseWow -= juce::MathConstants<double>::twoPi;
            faseFlutter += wFlutter;
            if (faseFlutter > juce::MathConstants<double>::twoPi)
                faseFlutter -= juce::MathConstants<double>::twoPi;
            oscila = fitaAgora * (wowFundo * (float) std::sin (faseWow) + flutterFundo * (float) std::sin (faseFlutter)
                                  + derivaFundo * ruidoDeriva * normRuido);
            if (estereo)
                lados = fitaAgora * aj.largura * ladosFundo * ruidoLados * normRuidoLento;
        }

        float le0 = le (pistas[0]);
        float le1 = estereo ? le (pistas[1]) : 0.0f;
        le0 = difusores[0].process (le0, difAgora);   // a 0 não mexe
        if (estereo)
            le1 = difusores[1].process (le1, difAgora);
        const float r0 = filtra (pistas[0], le0);
        const float r1 = estereo ? filtra (pistas[1], le1) : 0.0f;

        const float entra = seco * entraAgora;
        if (estereo)
        {
            grava (pistas[0], entra * panA + r1 * fbAgora, velMotor * (1.0f + oscila + lados));
            grava (pistas[1], entra * panB + r0 * fbAgora, velMotor * (1.0f + oscila - lados));
        }
        else
            grava (pistas[0], entra + r0 * fbAgora, velMotor * (1.0f + oscila));
        ++escreve;

        const float mx = misturaAgora * ganhoDucking (seco);
        esq[i] += r0 * mx;
        if (estereo)
            dir[i] += r1 * mx;

        if (entraAlvo <= 0.0f && entraAgora < 1.0e-4f && std::abs (r0) + std::abs (r1) < 1.0e-6f)
            ++silencio;
        else
            silencio = 0;
    }
    // A cauda acabou (silêncio durante mais do que o tempo mais longo): fica a dormir.
    if (silencio > (juce::int64) (rate * (maxSegundos + 0.5)))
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
