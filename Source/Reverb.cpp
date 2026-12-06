#include "Reverb.h"

namespace fx
{
namespace
{
    constexpr double taxaDattorro = 29761.0;   // a taxa das medidas do artigo de Dattorro
    constexpr float raiz8 = 0.35355339f;       // 1/sqrt(8): a Hadamard de 8 normalizada

    // Comprimentos das 8 linhas (ms), primos entre si para os ecos não coincidirem.
    constexpr std::array<float, 8> linhasHall { 41.1f, 47.3f, 53.9f, 59.3f, 66.1f, 71.9f, 79.3f, 86.9f };
    constexpr std::array<int, 4> linhasModuladas { 0, 2, 5, 7 };
    constexpr std::array<float, 4> lfoHz { 0.37f, 0.53f, 0.71f, 0.89f };
    // Os sinais com que a entrada entra em cada linha e as saídas esquerda e direita (linhas da Hadamard).
    constexpr std::array<float, 8> sinalEntrada { 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f };
    constexpr std::array<float, 8> sinalEsq { 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f };
    constexpr std::array<float, 8> sinalDir { 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f };

    // A difusão de entrada: as medidas do artigo de Dattorro (amostras a 29 761 Hz).
    constexpr std::array<int, 4> difusaoDattorro { 142, 107, 379, 277 };
    constexpr std::array<float, 4> difusaoG { 0.75f, 0.75f, 0.625f, 0.625f };
    // Um polo (1 - a) / (1 - a z^-1) com ganho G na frequência w (G < 1; ganho 1 em DC).
    float poloPara (double G, double w)
    {
        if (G >= 0.99999)
            return 0.0f;
        const double c = std::cos (w), ig = 1.0 / (G * G);
        const double A = 1.0 - ig, B = 2.0 * ig - 2.0 * c;
        const double disc = B * B - 4.0 * A * A;
        if (disc < 0.0)
            return 0.95f;
        const double r1 = (-B + std::sqrt (disc)) / (2.0 * A), r2 = (-B - std::sqrt (disc)) / (2.0 * A);
        const double a = std::abs (r1) < 1.0 ? r1 : r2;
        return (float) juce::jlimit (0.0, 0.98, a);
    }
}

// --- Linha de atraso ---

void LinhaReverb::prepare (int maxAtraso)
{
    int tam = 1;
    while (tam < maxAtraso + 4)
        tam <<= 1;
    buf.assign ((size_t) tam, 0.0f);
    mascara = tam - 1;
    reset();
}

void LinhaReverb::reset()
{
    std::fill (buf.begin(), buf.end(), 0.0f);
    escrita = 0;
    apY = 0.0f;
}

// --- LFO ---

void ReverbAlgoritmico::Lfo::prepare (double sampleRate, double hz, double faseInicial)
{
    const double w = juce::MathConstants<double>::twoPi * hz / sampleRate;
    ws = (float) std::sin (w);
    wc = (float) std::cos (w);
    s = (float) std::sin (faseInicial);
    c = (float) std::cos (faseInicial);
}

// --- Reverb ---

float ReverbAlgoritmico::t60For (int tipo, float tamanho)
{
    const float s = juce::jlimit (0.0f, 1.0f, tamanho);
    const float sala_ = tipo == plate ? 0.45f + 0.45f * s : tipo == hall ? 0.60f + 0.38f * s : 0.30f + 0.65f * s;
    const double fb = 0.7 + 0.28 * sala_;
    return (float) (3.0 * (1378.375 / 44100.0) / -std::log10 (fb));
}

void ReverbAlgoritmico::prepare (double sampleRate, int maxBloco)
{
    rate = sampleRate;
    const int n = juce::jmax (1, maxBloco);
    mono.assign ((size_t) n, 0.0f);
    tmpL.assign ((size_t) n, 0.0f);
    tmpR.assign ((size_t) n, 0.0f);
    entrada.reset (rate, 0.05);
    hold.reset (rate, holdSegundos);
    const double k = rate / taxaDattorro;
    for (size_t i = 0; i < difusao.size(); ++i)
    {
        difusao[i].atraso = juce::jmax (1, (int) std::lround (difusaoDattorro[i] * k));
        difusao[i].g = difusaoG[i];
        difusao[i].linha.prepare (difusao[i].atraso + 1);
    }
    excursao = (float) (0.40 * 0.001 * rate);
    for (int i = 0; i < N; ++i)
    {
        comprimento[(size_t) i] = (float) (linhasHall[(size_t) i] * 0.001 * rate);
        linhas[(size_t) i].prepare ((int) (comprimento[(size_t) i] + excursao) + 4);
    }
    for (size_t j = 0; j < lfos.size(); ++j)
        lfos[j].prepare (rate, lfoHz[j], 1.3 * (double) j);
    limpa();
    ativo = false;
}

void ReverbAlgoritmico::reset()
{
    limpa();
    ativo = false;
}

void ReverbAlgoritmico::limpa()
{
    for (auto& d : difusao)
        d.linha.reset();
    for (auto& l : linhas)
        l.reset();
    lp.fill (0.0f);
    entrada.setCurrentAndTargetValue (0.0f);
    hold.setCurrentAndTargetValue (0.0f);
    t60Atual = -1.0f;
    holdFeito = -1.0f;
}

void ReverbAlgoritmico::coeficientes (float t60)
{
    const double w8k = juce::MathConstants<double>::twoPi * juce::jmin (8000.0, 0.4 * rate) / rate;
    for (size_t i = 0; i < (size_t) N; ++i)
    {
        const double atraso = comprimento[i] / rate;
        g[i] = (float) std::pow (10.0, -3.0 * atraso / t60);
        b[i] = poloPara (std::pow (10.0, -3.0 * atraso / t60 * (1.0 / razaoAgudos - 1.0)), w8k);
    }
    t60Atual = t60;
    holdFeito = -1.0f;
}

void ReverbAlgoritmico::misturaHold (float h)
{
    // Hold: o ganho do laço vai a 1 e o amortecimento a 0 (no fim, exatamente: o laço não perde nada).
    const bool todo = h >= 1.0f;
    for (size_t i = 0; i < (size_t) N; ++i)
    {
        gEf[i] = todo ? 1.0f : g[i] + h * (1.0f - g[i]);
        bEf[i] = todo ? 0.0f : b[i] * (1.0f - h);
    }
    holdFeito = h;
}

void ReverbAlgoritmico::processaBloco (const float* in, float* outL, float* outR, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const float ent = entrada.getNextValue();
        const float h = hold.getNextValue();
        if (h != holdFeito)
            misturaHold (h);

        float x = in[i] * ent * (1.0f - h);
        for (auto& d : difusao)
            x = d.process (x);

        std::array<float, N> v;
        for (int k = 0; k < N; ++k)
            v[(size_t) k] = linhas[(size_t) k].ler ((int) comprimento[(size_t) k]);
        for (size_t j = 0; j < linhasModuladas.size(); ++j)
        {
            const auto k = (size_t) linhasModuladas[j];
            v[k] = linhas[k].lerPassaTudo (comprimento[k] + excursao * lfos[j].next (1.0f - h));
        }
        float l = 0.0f, r = 0.0f;
        for (size_t k = 0; k < (size_t) N; ++k)
        {
            l += sinalEsq[k] * v[k];
            r += sinalDir[k] * v[k];
        }
        outL[i] = raiz8 * ganhoSaida * l;
        outR[i] = raiz8 * ganhoSaida * r;

        // Hadamard 8x8 (três passos de borboletas), normalizada.
        for (int passo = 1; passo < N; passo <<= 1)
            for (int k = 0; k < N; k += passo << 1)
                for (int q = k; q < k + passo; ++q)
                {
                    const float a = v[(size_t) q], bb = v[(size_t) (q + passo)];
                    v[(size_t) q] = a + bb;
                    v[(size_t) (q + passo)] = a - bb;
                }
        const float entra = x * raiz8;
        for (size_t k = 0; k < (size_t) N; ++k)
        {
            lp[k] = (1.0f - bEf[k]) * (v[k] * raiz8) + bEf[k] * lp[k];
            linhas[k].escreve (limiteSuave (gEf[k] * lp[k] + entra * sinalEntrada[k], 8.0f, 16.0f));
        }
    }
    for (auto& l : lfos)
        l.normaliza();
}

void ReverbAlgoritmico::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, const Ajustes& a)
{
    if (! ativo)
    {
        limpa();   // volta a tocar sem restos de quando tocou antes
        ativo = true;
    }
    entrada.setTargetValue (1.0f);
    hold.setTargetValue (a.hold ? 1.0f : 0.0f);
    if (const float t60 = t60For (a.tamanho); t60 != t60Atual)
        coeficientes (t60);

    const int maxBloco = (int) mono.size();
    for (int pos = 0; pos < numSamples; pos += maxBloco)
    {
        const int n = juce::jmin (maxBloco, numSamples - pos);
        for (int i = 0; i < n; ++i)
            mono[(size_t) i] = inR != nullptr ? 0.5f * (inL[pos + i] + inR[pos + i]) : inL[pos + i];
        processaBloco (mono.data(), tmpL.data(), tmpR.data(), n);
        // Em mono, o lado esquerdo (como o reverb antigo).
        std::copy (tmpL.begin(), tmpL.begin() + n, outL + pos);
        if (outR != nullptr)
            std::copy (tmpR.begin(), tmpR.begin() + n, outR + pos);
    }
}
}
