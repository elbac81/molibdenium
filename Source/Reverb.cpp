#include "Reverb.h"

namespace fx
{
namespace
{
    constexpr double taxaDattorro = 29761.0;   // a taxa das medidas do artigo de Dattorro
    constexpr float raiz8 = 0.35355339f;       // 1/sqrt(8): a Hadamard de 8 normalizada

    // Comprimentos das 8 linhas (ms), primos entre si para os ecos não coincidirem.
    constexpr std::array<float, 8> linhasSala { 23.3f, 26.9f, 30.7f, 34.1f, 37.9f, 41.3f, 45.7f, 49.1f };
    constexpr std::array<float, 8> linhasHall { 41.1f, 47.3f, 53.9f, 59.3f, 66.1f, 71.9f, 79.3f, 86.9f };
    constexpr std::array<int, 4> linhasModuladas { 0, 2, 5, 7 };
    constexpr std::array<float, 4> lfoHz { 0.37f, 0.53f, 0.71f, 0.89f };
    // Os sinais com que a entrada entra em cada linha e as saídas esquerda e direita (linhas da Hadamard).
    constexpr std::array<float, 8> sinalEntrada { 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f, -1.0f };
    constexpr std::array<float, 8> sinalEsq { 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f };
    constexpr std::array<float, 8> sinalDir { 1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, -1.0f, -1.0f };

    // Plate: as medidas do artigo (amostras a 29 761 Hz).
    constexpr std::array<int, 4> difusaoDattorro { 142, 107, 379, 277 };
    constexpr std::array<float, 4> difusaoG { 0.75f, 0.75f, 0.625f, 0.625f };
    // Meia volta no tanque (s): 672 + 4453 + 1800 + 3720 e 908 + 4217 + 2656 + 3163, a média.
    constexpr double meiaVoltaPlate = (672.0 + 4453.0 + 1800.0 + 3720.0 + 908.0 + 4217.0 + 2656.0 + 3163.0) * 0.5 / taxaDattorro;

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

    void passaBaixo (float& b0, float& b1, float& b2, float& a1, float& a2, double hz, double rate, bool alto)
    {
        const double w = juce::MathConstants<double>::twoPi * juce::jmin (hz, 0.45 * rate) / rate;
        const double alfa = std::sin (w) / (2.0 * 0.7071), cw = std::cos (w), a0 = 1.0 + alfa;
        b0 = (float) ((alto ? (1.0 + cw) : (1.0 - cw)) * 0.5 / a0);
        b1 = (float) ((alto ? -(1.0 + cw) : (1.0 - cw)) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * cw / a0);
        a2 = (float) ((1.0 - alfa) / a0);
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

// --- Transpositor ---

void Transpositor::prepare (double sampleRate)
{
    grao = (float) (0.06 * sampleRate);
    linha.prepare ((int) grao + 8);
    reset();
}

void Transpositor::reset()
{
    linha.reset();
    fase = 0.0f;
}

float Transpositor::process (float x, float razao)
{
    // Dois grãos meia volta desfasados: cada um lê com um atraso que encurta (razao - 1) amostras por
    // amostra, de 'grao' até 0, numa janela sin² (os dois somam 1); o salto fica onde a janela é 0.
    auto le = [this] (float d)
    {
        const int m = (int) d;
        const float f = d - (float) m;
        return linha.ler (m) + f * (linha.ler (m + 1) - linha.ler (m));
    };
    float faseB = fase + 0.5f;
    if (faseB >= 1.0f)
        faseB -= 1.0f;
    const float s = std::sin (juce::MathConstants<float>::pi * fase);
    const float wA = s * s;
    const float y = wA * le (1.0f + grao * (1.0f - fase)) + (1.0f - wA) * le (1.0f + grao * (1.0f - faseB));
    linha.escreve (x);
    fase += (razao - 1.0f) / grao;
    if (fase >= 1.0f)
        fase -= 1.0f;
    return y;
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

float ReverbAlgoritmico::t60For (int motor, float tamanho)
{
    const float s = juce::jlimit (0.0f, 1.0f, tamanho);
    const float sala_ = motor == plate ? 0.45f + 0.45f * s : motor == hall ? 0.60f + 0.38f * s : 0.30f + 0.65f * s;
    const double fb = 0.7 + 0.28 * sala_;
    return (float) (3.0 * (1378.375 / 44100.0) / -std::log10 (fb));
}

float ReverbAlgoritmico::razaoAgudos (int motor, float amortecimento)
{
    const float base = motor == plate ? 0.55f : motor == hall ? 0.40f : 0.30f;
    const float a = juce::jlimit (0.0f, 1.0f, amortecimento);
    if (a <= 0.5f)
        return 1.0f + (base - 1.0f) * (a / 0.5f);
    return base * std::pow (0.08f / base, (a - 0.5f) / 0.5f);
}

void ReverbAlgoritmico::prepare (double sampleRate, int maxBloco)
{
    rate = sampleRate;
    const int n = juce::jmax (1, maxBloco);
    mono.assign ((size_t) n, 0.0f);
    tmpL.assign ((size_t) n, 0.0f);
    tmpR.assign ((size_t) n, 0.0f);
    for (int m = 0; m < numMotores; ++m)
        preparaMotor (motores[(size_t) m], m);
    semitonsAtuais = 12;
}

void ReverbAlgoritmico::reset()
{
    for (auto& m : motores)
    {
        limpaMotor (m);
        m.ativo = false;
    }
}

void ReverbAlgoritmico::preparaMotor (Motor_& m, int tipo)
{
    m.tipo = tipo;
    m.entrada.reset (rate, 0.05);
    m.hold.reset (rate, holdSegundos);
    m.shimmer.reset (rate, 0.05);
    const double k = rate / taxaDattorro;
    for (size_t i = 0; i < m.difusao.size(); ++i)
    {
        m.difusao[i].atraso = juce::jmax (1, (int) std::lround (difusaoDattorro[i] * k));
        m.difusao[i].g = difusaoG[i];
        m.difusao[i].linha.prepare (m.difusao[i].atraso + 1);
    }
    m.transpositor.prepare (rate);
    passaBaixo (m.shimHp.b0, m.shimHp.b1, m.shimHp.b2, m.shimHp.a1, m.shimHp.a2, 200.0, rate, true);
    passaBaixo (m.shimLp.b0, m.shimLp.b1, m.shimLp.b2, m.shimLp.a1, m.shimLp.a2, 8000.0, rate, false);

    if (tipo == plate)
    {
        auto am = [k] (int n) { return juce::jmax (1, (int) std::lround (n * k)); };
        const float excursao = (float) (16.0 * k);
        m.excursao = excursao;
        m.baseApL1 = (float) (672.0 * k);
        m.baseApR1 = (float) (908.0 * k);
        m.apL1.prepare ((int) (m.baseApL1 + excursao) + 4);
        m.apR1.prepare ((int) (m.baseApR1 + excursao) + 4);
        m.nApL2 = am (1800); m.nApR2 = am (2656);
        m.nAtL1 = am (4453); m.nAtR1 = am (4217); m.nAtL2 = am (3720); m.nAtR2 = am (3163);
        m.apL2.prepare (m.nApL2 + 1); m.apR2.prepare (m.nApR2 + 1);
        m.atL1.prepare (m.nAtL1 + 1); m.atR1.prepare (m.nAtR1 + 1);
        m.atL2.prepare (m.nAtL2 + 1); m.atR2.prepare (m.nAtR2 + 1);
        const int t[14] = { 266, 2974, 1913, 1996, 1990, 187, 1066, 353, 3627, 1228, 2673, 2111, 335, 121 };
        for (size_t i = 0; i < 14; ++i)
            m.tomadas[i] = am (t[i]);
        m.lfoPlate.prepare (rate, 0.6, 0.0);
    }
    else
    {
        const auto& ms = tipo == hall ? linhasHall : linhasSala;
        m.excursao = (float) ((tipo == hall ? 0.40 : 0.25) * 0.001 * rate);
        for (int i = 0; i < Motor_::N; ++i)
        {
            m.comprimento[(size_t) i] = (float) (ms[(size_t) i] * 0.001 * rate);
            m.linhas[(size_t) i].prepare ((int) (m.comprimento[(size_t) i] + m.excursao) + 4);
        }
        for (size_t j = 0; j < m.lfos.size(); ++j)
            m.lfos[j].prepare (rate, lfoHz[j], 1.3 * (double) j);
    }
    limpaMotor (m);
    m.ativo = false;
}

void ReverbAlgoritmico::limpaMotor (Motor_& m)
{
    for (auto& d : m.difusao)
        d.linha.reset();
    m.transpositor.reset();
    m.shimHp.z1 = m.shimHp.z2 = m.shimLp.z1 = m.shimLp.z2 = 0.0f;
    for (auto& l : m.linhas)
        l.reset();
    m.lp.fill (0.0f);
    for (auto* l : { &m.apL1, &m.apR1, &m.apL2, &m.apR2, &m.atL1, &m.atR1, &m.atL2, &m.atR2 })
        l->reset();
    m.dampL = m.dampR = m.caudaL = m.caudaR = 0.0f;
    m.entrada.setCurrentAndTargetValue (0.0f);
    m.hold.setCurrentAndTargetValue (0.0f);
    m.shimmer.setCurrentAndTargetValue (m.shimmer.getTargetValue());
    m.silencio = 0;
    m.t60Atual = -1.0f;
    m.holdFeito = -1.0f;
}

void ReverbAlgoritmico::coeficientes (Motor_& m, float t60, float razao, float shim)
{
    // A realimentação normal perde a parte da energia que o shimmer devolve ao laço.
    const double compensa = std::sqrt (1.0 - (double) shimmerCompensa * shim);
    const double w8k = juce::MathConstants<double>::twoPi * juce::jmin (8000.0, 0.4 * rate) / rate;
    if (m.tipo == plate)
    {
        const double d = std::pow (10.0, -1.5 * meiaVoltaPlate / t60);
        m.dd2 = (float) juce::jlimit (0.25, 0.5, d + 0.15);
        m.decay = (float) (d * std::sqrt (compensa));
        // Em cada meia volta, os agudos perdem o que falta para o T60 deles.
        const double G = std::pow (10.0, -1.5 * meiaVoltaPlate / t60 * (1.0 / razao - 1.0));
        m.amort = poloPara (G, w8k);
    }
    else
    {
        for (size_t i = 0; i < (size_t) Motor_::N; ++i)
        {
            const double atraso = m.comprimento[i] / rate;
            m.g[i] = (float) (std::pow (10.0, -3.0 * atraso / t60) * compensa);
            m.b[i] = poloPara (std::pow (10.0, -3.0 * atraso / t60 * (1.0 / razao - 1.0)), w8k);
        }
    }
    m.t60Atual = t60;
    m.razaoAtual = razao;
    m.shimAtual = shim;
    m.holdFeito = -1.0f;
}

void ReverbAlgoritmico::misturaHold (Motor_& m, float h)
{
    // Hold: o ganho do laço vai a 1 e o amortecimento a 0 (no fim, exatamente: o laço não perde nada).
    const bool todo = h >= 1.0f;
    if (m.tipo == plate)
    {
        m.decayEf = todo ? 1.0f : m.decay + h * (1.0f - m.decay);
        m.amortEf = todo ? 0.0f : m.amort * (1.0f - h);
    }
    else
        for (size_t i = 0; i < (size_t) Motor_::N; ++i)
        {
            m.gEf[i] = todo ? 1.0f : m.g[i] + h * (1.0f - m.g[i]);
            m.bEf[i] = todo ? 0.0f : m.b[i] * (1.0f - h);
        }
    m.holdFeito = h;
}

void ReverbAlgoritmico::processaMotor (Motor_& m, const float* in, float* outL, float* outR, int n)
{
    const float ganho = ganhoSaida[(size_t) m.tipo];
    const float razao = m.razaoShimmer;
    for (int i = 0; i < n; ++i)
    {
        const float ent = m.entrada.getNextValue();
        const float h = m.hold.getNextValue();
        const float sh = m.shimmer.getNextValue() * (1.0f - h);   // com o Hold o shimmer não sobe mais
        if (h != m.holdFeito)
            misturaHold (m, h);

        float x = in[i] * ent * (1.0f - h) * (m.tipo == plate ? entradaPlate : 1.0f);
        for (auto& d : m.difusao)
            x = d.process (x);

        if (m.tipo == plate)
        {
            // Shimmer: das duas metades do tanque, transposto e filtrado, de volta à entrada do tanque.
            float inj = 0.0f;
            if (sh > 0.0f)
            {
                const float t = m.transpositor.process (0.5f * (m.caudaL + m.caudaR), razao);
                inj = limiteSuave (m.shimLp.process (m.shimHp.process (t)), 0.5f, 1.0f) * sh * shimmerRetornoPlate;
            }
            const float xd = x + inj;
            const float lfo = m.lfoPlate.next (1.0f - h), lfoC = m.lfoPlate.c;

            // Metade esquerda: passa-tudo modulado, atraso, amortecimento, decay, passa-tudo, atraso.
            float a = xd + m.caudaR;
            float v = m.apL1.lerPassaTudo (m.baseApL1 + m.excursao * lfo);
            float u = a - 0.7f * v;
            m.apL1.escreve (u);
            a = v + 0.7f * u;
            float b = m.atL1.ler (m.nAtL1);
            m.atL1.escreve (a);
            m.dampL = (1.0f - m.amortEf) * b + m.amortEf * m.dampL;
            b = m.dampL * m.decayEf;
            v = m.apL2.ler (m.nApL2);
            u = b + m.dd2 * v;
            m.apL2.escreve (u);
            const float cL = v - m.dd2 * u;
            const float novaL = m.atL2.ler (m.nAtL2) * m.decayEf;
            m.atL2.escreve (cL);

            // Metade direita (a mesma, com os outros comprimentos e o LFO em quadratura).
            a = xd + m.caudaL;
            v = m.apR1.lerPassaTudo (m.baseApR1 + m.excursao * lfoC);
            u = a - 0.7f * v;
            m.apR1.escreve (u);
            a = v + 0.7f * u;
            b = m.atR1.ler (m.nAtR1);
            m.atR1.escreve (a);
            m.dampR = (1.0f - m.amortEf) * b + m.amortEf * m.dampR;
            b = m.dampR * m.decayEf;
            v = m.apR2.ler (m.nApR2);
            u = b + m.dd2 * v;
            m.apR2.escreve (u);
            const float cR = v - m.dd2 * u;
            const float novaR = m.atR2.ler (m.nAtR2) * m.decayEf;
            m.atR2.escreve (cR);

            m.caudaL = limiteSuave (novaL, 8.0f, 16.0f);   // nunca devia trabalhar: só uma rede de segurança
            m.caudaR = limiteSuave (novaR, 8.0f, 16.0f);

            const auto& t = m.tomadas;
            const float l = m.atR1.ler (t[0]) + m.atR1.ler (t[1]) - m.apR2.ler (t[2]) + m.atR2.ler (t[3])
                            - m.atL1.ler (t[4]) - m.apL2.ler (t[5]) - m.atL2.ler (t[6]);
            const float r = m.atL1.ler (t[7]) + m.atL1.ler (t[8]) - m.apL2.ler (t[9]) + m.atL2.ler (t[10])
                            - m.atR1.ler (t[11]) - m.apR2.ler (t[12]) - m.atR2.ler (t[13]);
            outL[i] = 0.6f * ganho * l;
            outR[i] = 0.6f * ganho * r;
        }
        else
        {
            constexpr int N = Motor_::N;
            std::array<float, N> v;
            for (int k = 0; k < N; ++k)
                v[(size_t) k] = m.linhas[(size_t) k].ler ((int) m.comprimento[(size_t) k]);
            for (size_t j = 0; j < linhasModuladas.size(); ++j)
            {
                const auto k = (size_t) linhasModuladas[j];
                v[k] = m.linhas[k].lerPassaTudo (m.comprimento[k] + m.excursao * m.lfos[j].next (1.0f - h));
            }
            float l = 0.0f, r = 0.0f, soma = 0.0f;
            for (size_t k = 0; k < (size_t) N; ++k)
            {
                l += sinalEsq[k] * v[k];
                r += sinalDir[k] * v[k];
                soma += v[k];
            }
            outL[i] = raiz8 * ganho * l;
            outR[i] = raiz8 * ganho * r;

            float inj = 0.0f;
            if (sh > 0.0f)
            {
                const float t = m.transpositor.process (raiz8 * soma, razao);
                inj = limiteSuave (m.shimLp.process (m.shimHp.process (t)), 0.5f, 1.0f) * sh * shimmerRetorno;
            }

            // Hadamard 8x8 (três passos de borboletas), normalizada.
            for (int passo = 1; passo < N; passo <<= 1)
                for (int k = 0; k < N; k += passo << 1)
                    for (int q = k; q < k + passo; ++q)
                    {
                        const float a = v[(size_t) q], b = v[(size_t) (q + passo)];
                        v[(size_t) q] = a + b;
                        v[(size_t) (q + passo)] = a - b;
                    }
            const float entra = (x + inj) * raiz8;
            for (size_t k = 0; k < (size_t) N; ++k)
            {
                m.lp[k] = (1.0f - m.bEf[k]) * (v[k] * raiz8) + m.bEf[k] * m.lp[k];
                m.linhas[k].escreve (limiteSuave (m.gEf[k] * m.lp[k] + entra * sinalEntrada[k], 8.0f, 16.0f));
            }
        }
    }
    if (m.tipo == plate)
        m.lfoPlate.normaliza();
    else
        for (auto& l : m.lfos)
            l.normaliza();
}

void ReverbAlgoritmico::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, const Ajustes& a)
{
    if (a.semitons != semitonsAtuais)
    {
        semitonsAtuais = a.semitons;
        for (auto& m : motores)
            m.razaoShimmer = std::pow (2.0f, (float) semitonsAtuais / 12.0f);
    }
    const int maxBloco = (int) mono.size();
    for (int pos = 0; pos < numSamples; pos += maxBloco)
    {
        const int n = juce::jmin (maxBloco, numSamples - pos);
        for (int i = 0; i < n; ++i)
            mono[(size_t) i] = inR != nullptr ? 0.5f * (inL[pos + i] + inR[pos + i]) : inL[pos + i];
        std::fill (outL + pos, outL + pos + n, 0.0f);
        if (outR != nullptr)
            std::fill (outR + pos, outR + pos + n, 0.0f);

        for (int idx = 0; idx < numMotores; ++idx)
        {
            auto& m = motores[(size_t) idx];
            const bool escolhido = idx == a.motor;
            if (escolhido && ! m.ativo)
            {
                limpaMotor (m);   // volta a tocar sem restos de quando tocou antes
                m.ativo = true;
            }
            if (! m.ativo)
                continue;
            m.entrada.setTargetValue (escolhido ? 1.0f : 0.0f);
            m.hold.setTargetValue (escolhido && a.hold ? 1.0f : 0.0f);
            m.shimmer.setTargetValue (juce::jlimit (0.0f, 1.0f, a.shimmer));
            const float t60 = t60For (m.tipo, a.tamanho), razao = razaoAgudos (m.tipo, a.amortecimento);
            const float shim = m.shimmer.getTargetValue();
            if (t60 != m.t60Atual || razao != m.razaoAtual || shim != m.shimAtual)
                coeficientes (m, t60, razao, shim);

            processaMotor (m, mono.data(), tmpL.data(), tmpR.data(), n);
            float pico = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                outL[pos + i] += tmpL[(size_t) i];   // em mono, o lado esquerdo (como o reverb antigo)
                if (outR != nullptr)
                    outR[pos + i] += tmpR[(size_t) i];
                pico = juce::jmax (pico, std::abs (tmpL[(size_t) i]), std::abs (tmpR[(size_t) i]));
            }
            // Um motor que deixou de ser o escolhido corre até a cauda se calar, e depois pára.
            if (! escolhido && ! m.entrada.isSmoothing() && ! m.hold.isSmoothing())
            {
                m.silencio = pico < 1.0e-6f ? m.silencio + n : 0;
                if (m.silencio > (int) (0.25 * rate))
                {
                    limpaMotor (m);
                    m.ativo = false;
                }
            }
        }
    }
}
}
