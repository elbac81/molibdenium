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

    // O comprimento das linhas em cada modo (x o do Hall) e o volume (acertado com ruído: cada modo sai
    // ao volume do Hall com o Tamanho a meio).
    constexpr std::array<float, 3> escalaLinhas { 1.0f, 0.33f, 1.25f };
    // As primeiras reflexões da Sala (ms com o Tamanho a meio; ganho com sinal), um padrão em cada lado.
    constexpr std::array<float, 10> refMsEsq { 4.3f, 7.9f, 11.7f, 15.1f, 19.6f, 23.9f, 29.3f, 34.7f, 41.3f, 47.9f };
    constexpr std::array<float, 10> refGEsq { 0.85f, -0.72f, 0.66f, -0.58f, 0.50f, -0.44f, 0.38f, -0.33f, 0.28f, -0.24f };
    constexpr std::array<float, 10> refMsDir { 5.1f, 9.2f, 12.9f, 17.3f, 21.1f, 26.4f, 31.7f, 37.9f, 44.2f, 50.3f };
    constexpr std::array<float, 10> refGDir { -0.80f, 0.70f, -0.62f, 0.55f, -0.48f, 0.42f, -0.36f, 0.31f, -0.27f, 0.22f };
    // As tomadas do Ambiente: onde caem (fração do tempo de subida, um pouco desencontradas) e o sinal.
    constexpr std::array<float, 16> tomadaFr { 0.031f, 0.094f, 0.152f, 0.219f, 0.281f, 0.338f, 0.406f, 0.469f,
                                               0.527f, 0.594f, 0.656f, 0.713f, 0.781f, 0.844f, 0.902f, 0.969f };
    constexpr std::array<float, 16> tomadaSinal { 1, -1, 1, 1, -1, 1, -1, -1, 1, -1, -1, 1, 1, -1, 1, -1 };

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

float ReverbAlgoritmico::t60Modo (int modo, float tamanho)
{
    const float s = juce::jlimit (0.0f, 1.0f, tamanho);
    if (modo == modoSala)
        return 0.25f + 0.95f * s;
    if (modo == modoAmbiente)
        return 1.6f * t60For (hall, s);
    return t60For (hall, s);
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
    excursaoBase = (float) (0.40 * 0.001 * rate);
    // As linhas com lugar para o modo mais comprido (o Ambiente, com o triplo da modulação).
    for (int i = 0; i < N; ++i)
        linhas[(size_t) i].prepare ((int) (linhasHall[(size_t) i] * 0.001 * rate * escalaLinhas[2] + 3.0f * excursaoBase) + 4);
    primeiras.prepare ((int) (0.001 * rate * refMsDir.back() * 1.4) + 4);
    nuvem.prepare ((int) (0.7 * rate) + 4);
    troca.reset (rate, 0.05);
    troca.setCurrentAndTargetValue (1.0f);
    aplicaModo (modoPedido, true);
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
    primeiras.reset();
    nuvem.reset();
    lp.fill (0.0f);
    entrada.setCurrentAndTargetValue (0.0f);
    hold.setCurrentAndTargetValue (0.0f);
    t60Atual = -1.0f;
    holdFeito = -1.0f;
}

void ReverbAlgoritmico::aplicaModo (int modo, bool limpar)
{
    modoAtual = modoPedido = juce::jlimit (0, numModos - 1, modo);
    for (int i = 0; i < N; ++i)
        comprimento[(size_t) i] = (float) (linhasHall[(size_t) i] * 0.001 * rate * escalaLinhas[(size_t) modoAtual]);
    excursao = excursaoBase * (modoAtual == modoAmbiente ? 3.0f : 1.0f);
    razaoModo = modoAtual == modoSala ? 0.5f : modoAtual == modoAmbiente ? 0.3f : razaoAgudos;
    if (limpar)
        limpa();
    t60Atual = -1.0f;
    tamanhoFeito = -1.0f;
}

void ReverbAlgoritmico::atrasosDoTamanho (float tamanho)
{
    const double ms = 0.001 * rate;
    const float er = 0.6f + 0.8f * tamanho;
    for (size_t k = 0; k < (size_t) numReflexoes; ++k)
    {
        refEsq[k] = juce::jmax (1, (int) (refMsEsq[k] * er * ms));
        refDir[k] = juce::jmax (1, (int) (refMsDir[k] * er * ms));
    }
    // O volume: a Sala, com a cauda curta, sobe com o Tamanho (medido com a guitarra sintética contra o Hall).
    ganhoModo = modoAtual == modoSala ? ganhoSala * std::pow (10.0f, (0.8f + 6.4f * juce::jmax (0.0f, tamanho - 0.5f)) / 20.0f)
              : modoAtual == modoAmbiente ? ganhoAmbiente : 1.0f;
    const double subida = 0.25 + 0.45 * tamanho;   // s
    for (size_t k = 0; k < (size_t) numTomadas; ++k)
        tomadas[k] = juce::jmax (1, (int) (tomadaFr[k] * subida * rate));
    tamanhoFeito = tamanho;
}

void ReverbAlgoritmico::coeficientes (float t60)
{
    const double w8k = juce::MathConstants<double>::twoPi * juce::jmin (8000.0, 0.4 * rate) / rate;
    for (size_t i = 0; i < (size_t) N; ++i)
    {
        const double atraso = comprimento[i] / rate;
        g[i] = (float) std::pow (10.0, -3.0 * atraso / t60);
        b[i] = poloPara (std::pow (10.0, -3.0 * atraso / t60 * (1.0 / razaoModo - 1.0)), w8k);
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
        float erL = 0.0f, erR = 0.0f;
        // As primeiras reflexões e as tomadas do Ambiente guardam sempre o que entra (trocar de modo
        // não começa com a linha vazia).
        primeiras.escreve (x);
        if (modoAtual == modoSala)
        {
            // As primeiras reflexões saem do que entra, antes da difusão.
            for (size_t k = 0; k < (size_t) numReflexoes; ++k)
            {
                erL += refGEsq[k] * primeiras.ler (refEsq[k]);
                erR += refGDir[k] * primeiras.ler (refDir[k]);
            }
        }
        for (auto& d : difusao)
            x = d.process (x);
        nuvem.escreve (x);
        if (modoAtual == modoAmbiente)
        {
            // Cada tomada mais forte do que a anterior: a energia que entra cresce até ao fim da subida.
            float acc = 0.0f;
            for (size_t k = 0; k < (size_t) numTomadas; ++k)
                acc += tomadaSinal[k] * (float) (k + 1) * nuvem.ler (tomadas[k]);
            x = acc * tomadaNorma;
        }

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
        // (No Hall, fora das trocas, t = 1 e as reflexões 0: o som de antes, amostra a amostra.)
        const float t = troca.getNextValue() * ganhoModo;
        outL[i] = t * (raiz8 * ganhoSaida * l + ganhoReflexoes * erL);
        outR[i] = t * (raiz8 * ganhoSaida * r + ganhoReflexoes * erR);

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
        if (juce::jlimit (0, numModos - 1, a.modo) != modoAtual)
            aplicaModo (a.modo, false);
        troca.setCurrentAndTargetValue (1.0f);
        ativo = true;
    }
    entrada.setTargetValue (1.0f);
    hold.setTargetValue (a.hold ? 1.0f : 0.0f);
    // Trocar de modo: a saída desce (50 ms), troca-se com as linhas limpas e volta a subir.
    modoPedido = juce::jlimit (0, numModos - 1, a.modo);
    if (modoPedido != modoAtual)
    {
        if (troca.getCurrentValue() <= 0.0f && ! troca.isSmoothing())
        {
            // Linhas limpas e a entrada a subir em rampa (50 ms): o que ficasse lá dentro com os
            // comprimentos antigos dava um salto a circular, que voltava depois de a saída subir.
            aplicaModo (modoPedido, true);
            entrada.setTargetValue (1.0f);
            hold.setTargetValue (a.hold ? 1.0f : 0.0f);
            troca.setTargetValue (1.0f);
        }
        else
            troca.setTargetValue (0.0f);
    }
    if (const float t60 = t60Modo (modoAtual, a.tamanho); t60 != t60Atual)
        coeficientes (t60);
    if (a.tamanho != tamanhoFeito)
        atrasosDoTamanho (juce::jlimit (0.0f, 1.0f, a.tamanho));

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
