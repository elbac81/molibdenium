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
    constexpr std::array<float, 8> escalaLinhas { 1.0f, 0.33f, 1.25f, 1.0f, 1.0f, 1.0f, 1.25f, 0.33f };
    // As duas molas (v0.86): o tempo de viagem (ms) de cada uma.
    constexpr std::array<float, 2> molaMs { 33.7f, 41.3f };
    // As primeiras reflexões da Sala (ms com o Tamanho a meio; ganho com sinal), um padrão em cada lado.
    constexpr std::array<float, 10> refMsEsq { 4.3f, 7.9f, 11.7f, 15.1f, 19.6f, 23.9f, 29.3f, 34.7f, 41.3f, 47.9f };
    constexpr std::array<float, 10> refGEsq { 0.85f, -0.72f, 0.66f, -0.58f, 0.50f, -0.44f, 0.38f, -0.33f, 0.28f, -0.24f };
    constexpr std::array<float, 10> refMsDir { 5.1f, 9.2f, 12.9f, 17.3f, 21.1f, 26.4f, 31.7f, 37.9f, 44.2f, 50.3f };
    constexpr std::array<float, 10> refGDir { -0.80f, 0.70f, -0.62f, 0.55f, -0.48f, 0.42f, -0.36f, 0.31f, -0.27f, 0.22f };
    // As tomadas do Ambiente: onde caem (fração do tempo de subida, um pouco desencontradas) e o sinal.
    constexpr std::array<float, 16> tomadaFr { 0.031f, 0.094f, 0.152f, 0.219f, 0.281f, 0.338f, 0.406f, 0.469f,
                                               0.527f, 0.594f, 0.656f, 0.713f, 0.781f, 0.844f, 0.902f, 0.969f };
    constexpr std::array<float, 16> tomadaSinal { 1, -1, 1, 1, -1, 1, -1, -1, 1, -1, -1, 1, 1, -1, 1, -1 };

    // O tanque do Plate (v0.95): as medidas do artigo de Dattorro (amostras a 29 761 Hz), ramo esquerdo e direito:
    // passa-tudo modulado, linha, passa-tudo, linha; e as 7 tomadas de cada saída (lado, linha, atraso, sinal).
    constexpr std::array<int, 2> plateAp1 { 672, 908 }, plateD1 { 4453, 4217 }, plateAp2 { 1800, 2656 }, plateD2 { 3720, 3163 };
    constexpr float plateG1 = -0.7f, plateG2 = 0.5f;
    struct TomadaPlate { int ramo, linha, atraso; float sinal; };   // linha: 1 = D1, 2 = AP2, 3 = D2
    constexpr std::array<TomadaPlate, 7> plateSaidaL { { { 1, 1, 266, 1.f }, { 1, 1, 2974, 1.f }, { 1, 2, 1913, -1.f }, { 1, 3, 1996, 1.f },
                                                         { 0, 1, 1990, -1.f }, { 0, 2, 187, -1.f }, { 0, 3, 1066, -1.f } } };
    constexpr std::array<TomadaPlate, 7> plateSaidaR { { { 0, 1, 353, 1.f }, { 0, 1, 3627, 1.f }, { 0, 2, 1228, -1.f }, { 0, 3, 2673, 1.f },
                                                         { 1, 1, 2111, -1.f }, { 1, 2, 335, -1.f }, { 1, 3, 121, -1.f } } };
    constexpr float plateAmortecimento = 0.40f;   // o polo do passa-baixo do tanque (~6 kHz)
    constexpr float shimmerJanelaS = 0.05f;       // o grão do transpositor do Shimmer (50 ms)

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

float ReverbAlgoritmico::ganhoPlate = 0.60f, ReverbAlgoritmico::ganhoShimmer = 0.95f;
float ReverbAlgoritmico::ganhoCatedral = 1.03f, ReverbAlgoritmico::ganhoCortada = 1.27f;
float ReverbAlgoritmico::shimmerEntrada = 1.5f, ReverbAlgoritmico::shimmerRealim = 0.7f;
float ReverbAlgoritmico::ganhoMola = 0.42f;   // medido: a Mola saía ~7,5 dB acima do Hall a meio do Tamanho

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
    if (modo == modoMola)
        return 1.0f + 3.0f * s;
    if (modo == modoPlate)
        return t60For (plate, s);   // de 1,1 a 4,4 s
    if (modo == modoShimmer)
        return 1.2f * t60For (hall, s);
    if (modo == modoCatedral)
        return 3.0f + 9.0f * s;
    if (modo == modoCortada)
        return 0.18f;   // só o que alisa o bloco; a duração é a das tomadas
    return t60For (hall, s);
}

void ReverbAlgoritmico::prepare (double sampleRate, int maxBloco)
{
    rate = sampleRate;
    const int n = juce::jmax (1, maxBloco);
    monoL.assign ((size_t) n, 0.0f);
    monoR.assign ((size_t) n, 0.0f);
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
        difusaoDir[i].atraso = difusao[i].atraso;
        difusaoDir[i].g = difusao[i].g;
        difusaoDir[i].linha.prepare (difusao[i].atraso + 1);
    }
    for (size_t m = 0; m < molas.size(); ++m)
    {
        molas[m].viagem = (float) (molaMs[m] * 0.001 * rate);
        molaK = juce::jlimit (1, Mola::maxK, juce::roundToInt (rate / 48000.0));
        molas[m].linha.prepare ((int) (molas[m].viagem * 1.1f) + 8);
    }
    molaExc = (float) (0.00025 * rate);                                    // ±0,25 ms
    molaKRuido = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 6.0 / rate));   // ruído a ~6 Hz
    {
        // A prateleira dos graves: o a1 só depende da taxa.
        const double K = std::tan (juce::MathConstants<double>::pi * cortePrateleira / rate);
        prA1 = (float) ((K - 1.0) / (1.0 + K));
    }
    excursaoBase = (float) (0.40 * 0.001 * rate);
    // As linhas com lugar para o modo mais comprido (o Ambiente, com o triplo da modulação).
    for (int i = 0; i < N; ++i)
        linhas[(size_t) i].prepare ((int) (linhasHall[(size_t) i] * 0.001 * rate * escalaLinhas[2] + 3.0f * ondulaMax * excursaoBase) + 4);
    primeiras.prepare ((int) (0.001 * rate * refMsDir.back() * 1.4) + 4);
    {
        // O tanque do Plate à taxa de agora (os comprimentos do artigo a 29 761 Hz).
        const int exc = (int) std::ceil (0.00027 * rate * 2.0 * ondulaMax) + 4;
        for (size_t r = 0; r < 2; ++r)
        {
            auto& t = tanque[r];
            t.nAp1 = juce::jmax (4, (int) std::lround (plateAp1[r] * k));
            t.nAtraso1 = juce::jmax (4, (int) std::lround (plateD1[r] * k));
            t.nAp2 = juce::jmax (4, (int) std::lround (plateAp2[r] * k));
            t.nAtraso2 = juce::jmax (4, (int) std::lround (plateD2[r] * k));
            t.ap1.prepare (t.nAp1 + exc);
            t.atraso1.prepare (t.nAtraso1 + 2);
            t.ap2.prepare (t.nAp2 + 2);
            t.atraso2.prepare (t.nAtraso2 + 2);
        }
        plateExc = (float) (0.00027 * rate);   // ±0,27 ms (8 amostras a 29 761 Hz)
        plateLfo[0].prepare (rate, 1.0, 0.0);
        plateLfo[1].prepare (rate, 0.8, 2.1);
        shimJanela = (float) (shimmerJanelaS * rate);
        shimLinha.prepare ((int) shimJanela + 8);
        shimQuanto.reset (rate, 0.05);
        shimHpA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * 200.0 / rate));
        shimLpA = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (8000.0, 0.4 * rate) / rate));
    }
    nuvem.prepare ((int) (0.7 * rate) + 4);
    ondula.reset (rate, 0.1);
    ondula.setCurrentAndTargetValue (1.0f);
    plateKGrave = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * cortePrateleira / rate));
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
    passoDaLimpeza = 0;
    jaLimpo = true;
}

bool ReverbAlgoritmico::limpaAosPoucos()
{
    if (limpaPasso (passoDaLimpeza))
        return false;
    passoDaLimpeza = 0;
    ativo = false;
    jaLimpo = true;
    return true;
}

void ReverbAlgoritmico::limpa()
{
    int passo = 0;
    while (limpaPasso (passo)) {}
}

bool ReverbAlgoritmico::limpaPasso (int& passo)
{
    // Uma linha (ou um par) de cada vez; o resto, que é pouco, no último passo.
    const int nDif = (int) difusao.size(), nMolas = (int) molas.size(), nLinhas = (int) linhas.size(), nTanque = (int) tanque.size();
    int p = passo++;
    if (p < nDif)
    {
        difusao[(size_t) p].linha.reset();
        difusaoDir[(size_t) p].linha.reset();
        return true;
    }
    p -= nDif;
    if (p < nMolas)
    {
        molas[(size_t) p].limpa();
        molas[(size_t) p].semente = 12345u + 777u * (juce::uint32) p;
        return true;
    }
    p -= nMolas;
    if (p < nLinhas)
    {
        linhas[(size_t) p].reset();
        return true;
    }
    p -= nLinhas;
    if (p < nTanque)
    {
        auto& t = tanque[(size_t) p];
        t.ap1.reset(); t.atraso1.reset(); t.ap2.reset(); t.atraso2.reset();
        t.lp = 0.0f;
        t.saida = 0.0f;
        t.grave = 0.0f;
        return true;
    }
    p -= nTanque;
    if (p == 0)
    {
        shimLinha.reset();
        return true;
    }
    if (p == 1)
    {
        primeiras.reset();
        return true;
    }
    if (p == 2)
    {
        nuvem.reset();
        return true;
    }
    prX.fill (0.0f);
    prY.fill (0.0f);
    shimFase = shimHp = shimLp = 0.0f;
    lp.fill (0.0f);
    entrada.setCurrentAndTargetValue (0.0f);
    hold.setCurrentAndTargetValue (0.0f);
    t60Atual = -1.0f;
    holdFeito = -1.0f;
    return false;
}

void ReverbAlgoritmico::aplicaModo (int modo, bool limpar)
{
    modoAtual = modoPedido = juce::jlimit (0, numModos - 1, modo);
    for (int i = 0; i < N; ++i)
        comprimento[(size_t) i] = (float) (linhasHall[(size_t) i] * 0.001 * rate * escalaLinhas[(size_t) modoAtual]);
    excursao = excursaoBase * (modoAtual == modoAmbiente ? 3.0f : modoAtual == modoCatedral ? 2.0f : 1.0f);
    // (a Catedral: os agudos com um décimo do T60 — 0,75 s com o Tamanho a meio, menos do que os do Hall, com a cauda três vezes mais longa)
    razaoModo = modoAtual == modoSala || modoAtual == modoCortada ? 0.5f : modoAtual == modoCatedral ? 0.10f : modoAtual == modoAmbiente ? 0.3f : razaoAgudos;
    if (limpar)
        limpa();
    t60Atual = -1.0f;
    tamanhoFeito = -1.0f;
    tensaoFeita = -1.0f;
    molaT60 = -1.0f;
    plateT60 = -1.0f;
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
    ganhoModo = modoAtual == modoCatedral ? ganhoCatedral : modoAtual == modoCortada ? ganhoCortada : modoAtual == modoSala ? ganhoSala * std::pow (10.0f, (0.8f + 6.4f * juce::jmax (0.0f, tamanho - 0.5f)) / 20.0f)
              : modoAtual == modoAmbiente ? ganhoAmbiente : modoAtual == modoPlate ? ganhoPlate * std::pow (10.0f, (tamanho <= 0.5f ? -7.1f + 1.8f * tamanho : -6.2f + 4.8f * (tamanho - 0.5f)) / 20.0f) : modoAtual == modoShimmer ? ganhoShimmer : modoAtual == modoMola ? ganhoMola * std::pow (10.0f, 6.6f * juce::jmax (0.0f, tamanho - 0.5f) / 20.0f) : 1.0f;
    const double subida = modoAtual == modoCortada ? (double) duracaoCortada (tamanho) : 0.25 + 0.45 * tamanho;   // s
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
        // A prateleira: ganho kB nos graves (os graves com razaoGraves x o T60) e 1 nos agudos.
        const double kB = std::pow (10.0, -3.0 * atraso / t60 * (1.0 / (razaoGraves * quantoGraves (gravesFeito)) - 1.0));
        const double K = std::tan (juce::MathConstants<double>::pi * cortePrateleira / rate);
        prB0[i] = (float) ((1.0 + kB * K) / (1.0 + K));
        prB1[i] = (float) ((kB * K - 1.0) / (1.0 + K));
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
        // Com o Hold a prateleira vai a 1 (b0 = 1, b1 = a1: o filtro deixa de mexer).
        prB0Ef[i] = todo ? 1.0f : prB0[i] + h * (1.0f - prB0[i]);
        prB1Ef[i] = todo ? prA1 : prB1[i] + h * (prA1 - prB1[i]);
    }
    plateDecayEf = todo ? 1.0f : plateDecay + h * (1.0f - plateDecay);
    plateAmortEf = todo ? 0.0f : plateAmort * (1.0f - h);
    plateGraveEf = todo ? 1.0f : plateGrave + h * (1.0f - plateGrave);
    molaGEf = todo ? 1.0f : molaG + h * (1.0f - molaG);
    molaBEf = todo ? 0.0f : molaB * (1.0f - h);
    holdFeito = h;
}

void ReverbAlgoritmico::coeficientesPlate (float t60)
{
    // O laço do tanque passa pelos dois ramos (todas as linhas): o ganho de cada ramo é metade do laço (em dB).
    const double volta = (double) (tanque[0].nAp1 + tanque[0].nAtraso1 + tanque[0].nAp2 + tanque[0].nAtraso2
                                   + tanque[1].nAp1 + tanque[1].nAtraso1 + tanque[1].nAp2 + tanque[1].nAtraso2) / rate;
    plateDecay = (float) std::pow (10.0, -1.5 * volta / t60);
    plateAmort = plateAmortecimento;
    plateGrave = gravesFeito == 0.5f ? 1.0f : (float) std::pow (10.0, -1.5 * volta / t60 * (1.0 / quantoGraves (gravesFeito) - 1.0));
    plateT60 = t60;
    holdFeito = -1.0f;
}

void ReverbAlgoritmico::coeficientesMola (float t60, float tensao)
{
    // A dispersão: a de cada passa-tudo de 1.ª ordem (a + z^-1) / (1 + a z^-1); com a < 0 os graves
    // atrasam (1 - a) / (1 + a) amostras e os agudos (1 + a) / (1 - a).
    molaA = -(0.45f + 0.3f * juce::jlimit (0.0f, 1.0f, tensao));
    const double gdGraves = molaK * Mola::numPassaTudo * (1.0 - molaA) / (1.0 + molaA);
    const double voltaMedia = 0.5 * (molas[0].viagem + molas[1].viagem) + gdGraves;   // amostras por volta
    molaG = (float) std::pow (10.0, -3.0 * voltaMedia / rate / t60);
    // O passa-baixo do laço (os agudos morrem mais depressa, a mola não passa dos ~5 kHz).
    molaB = poloPara (std::pow (10.0, -3.0 * voltaMedia / rate / t60 * 1.5), juce::MathConstants<double>::twoPi * 5000.0 / rate);
    // Mais tensão, mais dispersão e mais volume (medido: +2,8 dB de 0 a 100 %): compensa-se.
    molaVolTensao = std::pow (10.0f, -2.8f * (juce::jlimit (0.0f, 1.0f, tensao) - 0.5f) / 20.0f);
    tensaoFeita = tensao;
    molaT60 = t60;
    holdFeito = -1.0f;
}

void ReverbAlgoritmico::processaBloco (const float* inL, const float* inR, float* outL, float* outR, int n)
{
    for (int i = 0; i < n; ++i)
    {
        const float ent = entrada.getNextValue();
        const float h = hold.getNextValue(), onda = ondula.getNextValue();
        if (h != holdFeito)
            misturaHold (h);

        const float fecha = ent * (1.0f - h);
        float xL = inL[i] * fecha, xR = inR[i] * fecha;
        float x = 0.5f * (xL + xR);

        if (modoAtual == modoMola)
        {
            // As duas molas: cada uma recebe o seu lado; o que sai é o que chega ao fim da mola.
            const float t = troca.getNextValue() * ganhoModo * molaVolTensao;
            const float lento = 1.0f - h;
            float sai[2];
            for (size_t m = 0; m < molas.size(); ++m)
            {
                auto& mo = molas[m];
                // Ruído filtrado (gerador congruencial) a mexer no comprimento da mola.
                mo.semente = mo.semente * 1664525u + 1013904223u;
                const float r = (float) (mo.semente >> 8) * (1.0f / 8388608.0f) - 1.0f;
                mo.ruido += molaKRuido * lento * (r - mo.ruido);
                const float y = mo.linha.lerPassaTudo (mo.viagem + molaExc * 4.0f * mo.ruido * lento * onda);
                sai[m] = y;
                mo.lp = (1.0f - molaBEf) * y + molaBEf * mo.lp;
                float v = (m == 0 ? xL : xR) + molaGEf * mo.lp;
                for (int k = 0; k < Mola::numPassaTudo; ++k)
                {
                    const auto j = (size_t) (k * Mola::maxK + mo.fase);
                    const float u = molaA * v + mo.apX[j] - molaA * mo.apY[j];
                    mo.apX[j] = v;
                    mo.apY[j] = u;
                    v = u;
                }
                mo.fase = mo.fase + 1 < molaK ? mo.fase + 1 : 0;
                mo.linha.escreve (limiteSuave (v, 8.0f, 16.0f));
            }
            // Um pouco da outra mola em cada lado (as molas de um tanque soam juntas).
            outL[i] = t * ganhoSaida * (0.8f * sai[0] + 0.2f * sai[1]);
            outR[i] = t * ganhoSaida * (0.8f * sai[1] + 0.2f * sai[0]);
            primeiras.escreve (x);
            nuvem.escreve (x);
            continue;
        }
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
        for (size_t d = 0; d < difusao.size(); ++d)
        {
            xL = difusao[d].process (xL);
            xR = difusaoDir[d].process (xR);
        }
        x = 0.5f * (xL + xR);
        nuvem.escreve (x);
        if (modoAtual == modoPlate)
        {
            // O tanque de Dattorro: cada ramo recebe a entrada e a saída do outro.
            const float lento = 1.0f - h;
            for (size_t r = 0; r < 2; ++r)
            {
                auto& t = tanque[r];
                const float u = x + tanque[1 - r].saida;
                const float v = t.ap1.lerLinear ((float) t.nAp1 + plateExc * lento * onda * plateLfo[r].next (lento));
                const float w = u + plateG1 * v;
                t.ap1.escreve (limiteSuave (w, 8.0f, 16.0f));
                const float y1 = v - plateG1 * w;
                const float d1 = t.atraso1.ler (t.nAtraso1);
                t.atraso1.escreve (y1);
                t.lp = (1.0f - plateAmortEf) * d1 + plateAmortEf * t.lp;
                float z = plateDecayEf * t.lp;
                if (plateGraveEf != 1.0f)
                {
                    t.grave += plateKGrave * (z - t.grave);
                    z += (plateGraveEf - 1.0f) * t.grave;
                }
                const float v2 = t.ap2.ler (t.nAp2);
                const float w2 = z + plateG2 * v2;
                t.ap2.escreve (limiteSuave (w2, 8.0f, 16.0f));
                t.atraso2.escreve (v2 - plateG2 * w2);
                t.saida = t.atraso2.ler (t.nAtraso2);
            }
            const double kp = rate / taxaDattorro;
            auto tomada = [&] (const TomadaPlate& tp)
            {
                auto& t = tanque[(size_t) tp.ramo];
                const auto& linha = tp.linha == 1 ? t.atraso1 : tp.linha == 2 ? t.ap2 : t.atraso2;
                const int maxA = tp.linha == 1 ? t.nAtraso1 : tp.linha == 2 ? t.nAp2 : t.nAtraso2;
                return tp.sinal * linha.ler (juce::jlimit (1, maxA, (int) std::lround (tp.atraso * kp)));
            };
            float pl = 0.0f, pr = 0.0f;
            for (size_t k = 0; k < 7; ++k)
            {
                pl += tomada (plateSaidaL[k]);
                pr += tomada (plateSaidaR[k]);
            }
            const float tt = troca.getNextValue() * ganhoModo * ganhoSaida;
            outL[i] = tt * pl;
            outR[i] = tt * pr;
            continue;
        }
        if (modoAtual == modoCortada)
        {
            // Todas as tomadas com a mesma força: um bloco que não decai, e depois nada.
            float acc = 0.0f;
            for (size_t k = 0; k < (size_t) numTomadas; ++k)
                acc += tomadaSinal[k] * nuvem.ler (tomadas[k]);
            x = acc * 0.25f;
            xL = xR = x;
        }
        if (modoAtual == modoAmbiente)
        {
            // Cada tomada mais forte do que a anterior: a energia que entra cresce até ao fim da subida.
            float acc = 0.0f;
            for (size_t k = 0; k < (size_t) numTomadas; ++k)
                acc += tomadaSinal[k] * (float) (k + 1) * nuvem.ler (tomadas[k]);
            x = acc * tomadaNorma;
            xL = xR = x;
        }

        std::array<float, N> v;
        for (int k = 0; k < N; ++k)
            v[(size_t) k] = linhas[(size_t) k].ler ((int) comprimento[(size_t) k]);
        for (size_t j = 0; j < linhasModuladas.size(); ++j)
        {
            const auto k = (size_t) linhasModuladas[j];
            v[k] = linhas[k].lerPassaTudo (comprimento[k] + excursao * onda * lfos[j].next (1.0f - h));
        }
        float l = 0.0f, r = 0.0f;
        for (size_t k = 0; k < (size_t) N; ++k)
        {
            l += sinalEsq[k] * v[k];
            r += sinalDir[k] * v[k];
        }
        // (No Hall, fora das trocas, t = 1 e as reflexões 0: o som de antes, amostra a amostra.)
        const float quanto = modoAtual == modoShimmer ? shimQuanto.getNextValue() : 0.0f;
        const float t = troca.getNextValue() * ganhoModo * (modoAtual == modoShimmer ? volumeDoShimmer (quanto) : 1.0f);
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
        // Shimmer: a guitarra e a cauda sobem uma oitava (dois grãos com janela de Hann, o atraso encurta 1 amostra por amostra),
        // passa-alto 200 Hz e passa-baixo 8 kHz, e volta à entrada; o Hold pára-o (a cauda não sobe sem fim).
        if (modoAtual == modoShimmer)
        {
            shimLinha.escreve (quanto * (shimmerEntrada * x + shimmerRealim * raiz8 * 0.5f * (l + r)));
            shimFase += 1.0f / shimJanela;
            if (shimFase >= 1.0f)
                shimFase -= 1.0f;
            const float f2 = shimFase < 0.5f ? shimFase + 0.5f : shimFase - 0.5f;
            const float w1 = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * shimFase);
            const float w2 = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * f2);
            const float oit = w1 * shimLinha.lerLinear (1.0f + shimJanela * (1.0f - shimFase))
                              + w2 * shimLinha.lerLinear (1.0f + shimJanela * (1.0f - f2));
            shimHp += shimHpA * (oit - shimHp);
            shimLp += shimLpA * ((oit - shimHp) - shimLp);
            const float sh = limiteSuave (shimLp, 1.0f, 2.0f) * (1.0f - h);
            xL += sh;
            xR += sh;
        }
        // A esquerda entra nas linhas pares e a direita nas ímpares (em mono, as duas iguais: o de antes).
        const float entraL = xL * raiz8, entraR = xR * raiz8;
        for (size_t k = 0; k < (size_t) N; ++k)
        {
            lp[k] = (1.0f - bEf[k]) * (v[k] * raiz8) + bEf[k] * lp[k];
            const float pr = prB0Ef[k] * lp[k] + prB1Ef[k] * prX[k] - prA1 * prY[k];
            prX[k] = lp[k];
            prY[k] = pr;
            linhas[k].escreve (limiteSuave (gEf[k] * pr + ((k & 1) == 0 ? entraL : entraR) * sinalEntrada[k], 8.0f, 16.0f));
        }
    }
    for (auto& l : lfos)
        l.normaliza();
    for (auto& l : plateLfo)
        l.normaliza();
}

void ReverbAlgoritmico::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, const Ajustes& a)
{
    if (ativo)
        shimQuanto.setTargetValue (juce::jlimit (0.0f, 1.0f, a.oitava));
    else
        shimQuanto.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, a.oitava));
    if (ativo)
        ondula.setTargetValue (quantoOndula (a.modulacao));
    else
        ondula.setCurrentAndTargetValue (quantoOndula (a.modulacao));
    if (a.graves != gravesFeito)
    {
        gravesFeito = juce::jlimit (0.0f, 1.0f, a.graves);
        t60Atual = plateT60 = -1.0f;   // (refazem-se os coeficientes já a seguir)
    }
    if (! ativo)
    {
        if (! jaLimpo)
            limpa();   // volta a tocar sem restos de quando tocou antes (v1.27: se já não vem limpo)
        if (juce::jlimit (0, numModos - 1, a.modo) != modoAtual)
            aplicaModo (a.modo, false);
        troca.setCurrentAndTargetValue (1.0f);
        ativo = true;
    }
    jaLimpo = false;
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
    if (modoAtual == modoPlate && t60Modo (modoPlate, a.tamanho) != plateT60)
        coeficientesPlate (t60Modo (modoPlate, a.tamanho));
    if (modoAtual == modoMola && (t60Modo (modoMola, a.tamanho) != molaT60 || a.tensao != tensaoFeita))
        coeficientesMola (t60Modo (modoMola, a.tamanho), a.tensao);

    const int maxBloco = (int) monoL.size();
    for (int pos = 0; pos < numSamples; pos += maxBloco)
    {
        const int n = juce::jmin (maxBloco, numSamples - pos);
        std::copy (inL + pos, inL + pos + n, monoL.begin());
        std::copy ((inR != nullptr ? inR : inL) + pos, (inR != nullptr ? inR : inL) + pos + n, monoR.begin());
        processaBloco (monoL.data(), monoR.data(), tmpL.data(), tmpR.data(), n);
        // Em mono, o lado esquerdo (como o reverb antigo).
        std::copy (tmpL.begin(), tmpL.begin() + n, outL + pos);
        if (outR != nullptr)
            std::copy (tmpR.begin(), tmpR.begin() + n, outR + pos);
    }
}
}
