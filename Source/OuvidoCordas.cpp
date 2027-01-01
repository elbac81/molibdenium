#include "OuvidoCordas.h"
#include "OuvidoPesos.h"

#if defined(_M_X64) || defined(__x86_64__)
 #include <emmintrin.h>
 #define TONEDRAW_OUVIDO_SSE 1
#else
 #define TONEDRAW_OUVIDO_SSE 0
#endif

namespace synth
{
namespace
{
    constexpr float harmonicos[] { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 10.0f };
    constexpr int vizinhas[] { -36, -28, -24, -19, -16, -12, -7, -5, -4, -3, -2, -1, 1, 2, 3, 4, 5, 7, 12, 16, 19, 24, 28, 36 };
    constexpr float primeiraDaGrelha = 26.0f;   // a nota MIDI do princípio

    // Os pesos em float, uma vez.
    struct Rede
    {
        std::vector<float> a, ab, b, bb, q, qb, c, cb, d, db;
        template <size_t n>
        static std::vector<float> le (const short (&v)[n], float escala)
        {
            std::vector<float> r (n);
            for (size_t i = 0; i < n; ++i)
                r[i] = (float) v[i] * escala;
            return r;
        }
        Rede() : a (le (pesos::a, pesos::aEscala)), ab (le (pesos::ab, pesos::abEscala)), b (le (pesos::b, pesos::bEscala)), bb (le (pesos::bb, pesos::bbEscala)),
                 q (le (pesos::q, pesos::qEscala)), qb (le (pesos::qb, pesos::qbEscala)), c (le (pesos::c, pesos::cEscala)), cb (le (pesos::cb, pesos::cbEscala)),
                 d (le (pesos::d, pesos::dEscala)), db (le (pesos::db, pesos::dbEscala)) {}
    };
    const Rede& rede()
    {
        static const Rede r;
        return r;
    }
    float produto (const float* x, const float* w, int n)
    {
        int i = 0;
        float r = 0.0f;
       #if TONEDRAW_OUVIDO_SSE
        __m128 a = _mm_setzero_ps(), b = a;
        for (; i + 8 <= n; i += 8)
        {
            a = _mm_add_ps (a, _mm_mul_ps (_mm_loadu_ps (x + i), _mm_loadu_ps (w + i)));
            b = _mm_add_ps (b, _mm_mul_ps (_mm_loadu_ps (x + i + 4), _mm_loadu_ps (w + i + 4)));
        }
        a = _mm_add_ps (a, b);
        a = _mm_add_ps (a, _mm_movehl_ps (a, a));
        r = _mm_cvtss_f32 (_mm_add_ss (a, _mm_shuffle_ps (a, a, 1)));
       #else
        float s[8] {};
        for (; i + 8 <= n; i += 8)
            for (int k = 0; k < 8; ++k)
                s[k] += x[i + k] * w[i + k];
        r = s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + s[7];
       #endif
        for (; i < n; ++i)
            r += x[i] * w[i];
        return r;
    }
    void camada (const float* x, int entram, const std::vector<float>& w, const std::vector<float>& bias, float* y, int saem)
    {
        int s = 0;
       #if TONEDRAW_OUVIDO_SSE
        // Quatro linhas ao mesmo tempo: uma de cada vez, o processador passava o tempo à espera da soma de antes. (As mesmas contas do 'produto', pela mesma ordem.)
        for (; s + 4 <= saem; s += 4)
        {
            const float* w0 = w.data() + s * entram;
            const float* w1 = w0 + entram;
            const float* w2 = w1 + entram;
            const float* w3 = w2 + entram;
            __m128 a0 = _mm_setzero_ps(), a1 = a0, a2 = a0, a3 = a0, b0 = a0, b1 = a0, b2 = a0, b3 = a0;
            int i = 0;
            for (; i + 8 <= entram; i += 8)
            {
                const __m128 u = _mm_loadu_ps (x + i), v = _mm_loadu_ps (x + i + 4);
                a0 = _mm_add_ps (a0, _mm_mul_ps (u, _mm_loadu_ps (w0 + i)));
                b0 = _mm_add_ps (b0, _mm_mul_ps (v, _mm_loadu_ps (w0 + i + 4)));
                a1 = _mm_add_ps (a1, _mm_mul_ps (u, _mm_loadu_ps (w1 + i)));
                b1 = _mm_add_ps (b1, _mm_mul_ps (v, _mm_loadu_ps (w1 + i + 4)));
                a2 = _mm_add_ps (a2, _mm_mul_ps (u, _mm_loadu_ps (w2 + i)));
                b2 = _mm_add_ps (b2, _mm_mul_ps (v, _mm_loadu_ps (w2 + i + 4)));
                a3 = _mm_add_ps (a3, _mm_mul_ps (u, _mm_loadu_ps (w3 + i)));
                b3 = _mm_add_ps (b3, _mm_mul_ps (v, _mm_loadu_ps (w3 + i + 4)));
            }
            a0 = _mm_add_ps (a0, b0);
            a1 = _mm_add_ps (a1, b1);
            a2 = _mm_add_ps (a2, b2);
            a3 = _mm_add_ps (a3, b3);
            _MM_TRANSPOSE4_PS (a0, a1, a2, a3);
            __m128 r = _mm_add_ps (_mm_add_ps (a0, a2), _mm_add_ps (a1, a3));
            for (; i < entram; ++i)
                r = _mm_add_ps (r, _mm_mul_ps (_mm_set1_ps (x[i]), _mm_setr_ps (w0[i], w1[i], w2[i], w3[i])));
            _mm_storeu_ps (y + s, _mm_max_ps (_mm_setzero_ps(), _mm_add_ps (_mm_loadu_ps (bias.data() + s), r)));
        }
       #endif
        for (; s < saem; ++s)
            y[s] = juce::jmax (0.0f, bias[(size_t) s] + produto (x, w.data() + s * entram, entram));
    }
}

void OuvidoCordas::prepare (double sampleRate)
{
    rede();   // (os pesos ficam lidos antes de haver som)
    reduz = juce::jmax (1, juce::roundToInt (sampleRate / 12000.0));
    taxa = sampleRate / reduz;
    salto = juce::roundToInt (taxa * 128.0 / 12000.0);
    // Passa-baixo de fase linear, a 5,4 kHz.
    const int meia = 6 * reduz, n = 2 * meia + 1;
    filtro.assign ((size_t) n, 0.0f);
    double soma = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i - meia, x = 2.0 * 5400.0 / sampleRate * t;
        const double h = (t == 0.0 ? 1.0 : std::sin (juce::MathConstants<double>::pi * x) / (juce::MathConstants<double>::pi * x))
                         * (0.42 + 0.5 * std::cos (juce::MathConstants<double>::pi * t / (meia + 1)) + 0.08 * std::cos (juce::MathConstants<double>::twoPi * t / (meia + 1)));
        filtro[(size_t) i] = (float) h;
        soma += h;
    }
    for (auto& f : filtro)
        f = (float) (f / soma);
    linha.assign ((size_t) (2 * n), 0.0f);
    const int comprimentos[numJanelas] { juce::jmin (tamanhoFft, juce::roundToInt (0.125 * taxa)), juce::roundToInt (512.0 / 12000.0 * taxa), juce::roundToInt (256.0 / 12000.0 * taxa) };
    for (int j = 0; j < numJanelas; ++j)
    {
        auto& w = hann[(size_t) j];
        w.resize ((size_t) comprimentos[j]);
        double s = 0.0;
        for (size_t i = 0; i < w.size(); ++i)
            s += w[i] = (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) (w.size() - 1)));
        for (auto& v : w)
            v = (float) (v * 2.0 / s);
    }
    anel = comprimentos[0] + 8;
    som.assign ((size_t) (2 * anel), 0.0f);
    bufferFft.assign ((size_t) (2 * tamanhoFft), 0.0f);
    modulo.assign ((size_t) (tamanhoFft / 2 + 1), 0.0f);
    const double porBin = taxa / tamanhoFft;
    for (int i = 0; i < numGrelha; ++i)
    {
        const double hz = 440.0 * std::pow (2.0, (primeiraDaGrelha + 0.5 * i - 69.0) / 12.0);
        dentro[(size_t) i] = hz <= 5600.0 && hz < 0.49 * taxa;
        de[(size_t) i] = juce::jmin (tamanhoFft / 2 + 1, (int) std::ceil (hz * std::pow (2.0, -0.25 / 12.0) / porBin));
        a[(size_t) i] = juce::jmin (tamanhoFft / 2 + 1, (int) std::ceil (hz * std::pow (2.0, 0.25 / 12.0) / porBin));
        const double p = juce::jlimit (0.0, tamanhoFft / 2 - 1.001, hz / porBin);
        em[(size_t) i] = (int) p;
        fracao[(size_t) i] = (float) (p - (int) p);
    }
    for (int b = 0; b < numBandas; ++b)
    {
        const double hz = 440.0 * std::pow (2.0, (notaMin + b - 69) / 12.0), r = std::exp (-juce::MathConstants<double>::twoPi * (10.0 + 0.045 * hz) / taxa);
        centro[(size_t) b] = (float) hz;
        pr[(size_t) b] = (float) (r * std::cos (juce::MathConstants<double>::twoPi * hz / taxa));
        pj[(size_t) b] = (float) (r * std::sin (juce::MathConstants<double>::twoPi * hz / taxa));
        gb[(size_t) b] = (float) (1.0 - r);
    }
    reset();
}

void OuvidoCordas::reset()
{
    std::fill (linha.begin(), linha.end(), 0.0f);
    std::fill (som.begin(), som.end(), 0.0f);
    linhaPos = somPos = conta = trama = faltaAltura = 0;
    ate = salto;
    pico = 0.0f;
    etapa = -1;
    for (auto& t : tramas)
        t.fill (0.0f);
    soa.fill (0.0f);
    comeca.fill (0.0f);
    for (auto* v : { &x1r, &x1i, &x2r, &x2i, &ar, &ai, &amplitude, &antes })
        v->fill (0.0f);
    freq = centro;
    firme.fill (0);
}

bool OuvidoCordas::push (float x)
{
    const int n = (int) filtro.size();
    linha[(size_t) linhaPos] = linha[(size_t) (linhaPos + n)] = x;
    linhaPos = (linhaPos + 1) % n;
    if (++conta < reduz)
        return false;
    conta = 0;
    const float y = produto (linha.data() + linhaPos, filtro.data(), n);   // (o filtro é simétrico)
    som[(size_t) somPos] = som[(size_t) (somPos + anel)] = y;
    somPos = (somPos + 1) % anel;
    pico = juce::jmax (std::abs (y), pico * 0.9996f);
    for (int b = 0; b < numBandas; ++b)
    {
        const auto i = (size_t) b;
        const float r = pr[i] * x1r[i] - pj[i] * x1i[i] + gb[i] * y, j = pr[i] * x1i[i] + pj[i] * x1r[i];
        const float r2 = pr[i] * x2r[i] - pj[i] * x2i[i] + gb[i] * r, j2 = pr[i] * x2i[i] + pj[i] * x2r[i] + gb[i] * j;
        x1r[i] = r;
        x1i[i] = j;
        x2r[i] = r2;
        x2i[i] = j2;
    }
    if (++faltaAltura >= salto / 2)
    {
        faltaAltura = 0;
        altura();
    }
    if (--ate <= 0)
    {
        ate = salto;
        if (pico < 3.0e-4f)
        {
            // Sem som nenhum: não há contas a fazer.
            tramas[(size_t) trama].fill (0.0f);
            trama = (trama + 1) % trilhos;
            soa.fill (0.0f);
            comeca.fill (0.0f);
            etapa = -1;
            return true;
        }
        // (a janela curta é a última, com o som todo: é ela que apanha o ataque)
        etapa = 0;
        espetro (2);
        return false;
    }
    // (v1.28) As duas janelas compridas fazem-se 16 e 32 amostras antes (1,3 e 2,7 ms), cada uma no seu bloco: juntas pesavam num só.
    if (pico >= 3.0e-4f)
    {
        if (ate == 32)      espetro (0);
        else if (ate == 31) paraGrelha (0);
        else if (ate == 16) espetro (1);
        else if (ate == 15) paraGrelha (1);
    }
    if (etapa < 0)
        return false;
    // As fatias.
    ++etapa;
    if (etapa == 1)
    {
        paraGrelha (2);
        saltou = metade && ! saltou;
        if (saltou)
        {
            trama = (trama + 1) % trilhos;
            etapa = -1;
        }
    }
    else if (etapa == 2)
    {
        // O logaritmo, à volta do mais forte da trama de agora (em cada janela).
        auto ha = [this] (int quantas) { return tramas[(size_t) ((trama + trilhos - quantas) % trilhos)].data(); };
        float l[numJanelas] {};
        for (int j = 0; j < numJanelas; ++j)
            for (int i = 0; i < numGrelha; ++i)
                l[j] = juce::jmax (l[j], ha (0)[j * numGrelha + i]);
        int q = 0;
        auto poe = [&] (int quantas, int j)
        {
            auto& v = vista[(size_t) q++];
            const float* m = ha (quantas) + j * numGrelha;
            for (int i = 0; i < numGrelha; ++i)
                v[(size_t) i] = juce::jlimit (-3.5f, 1.0f, std::log10 ((m[i] + 1.0e-6f) / (l[j] + 2.0e-5f))) / 1.5f + 1.2f;
        };
        poe (0, 0);   // (a primeira leva também os lados de cada harmónico)
        poe (0, 1);
        poe (3, 0);
        poe (3, 1);
        poe (8, 0);
        poe (0, 2);
        poe (1, 2);
        poe (1, 1);
        nivel = std::log10 (l[0] + 1.0e-6f) / 2.0f + 1.0f;
        nivelCurto = std::log10 (l[2] + 1.0e-6f) / 2.0f + 1.0f;
    }
    else
    {
        // As notas: duas de cada vez na primeira volta e quatro na segunda, para a resposta não demorar (3,5 ms depois da trama; eram 7).
        constexpr int voltas1 = (numNotas + 1) / 2;
        if (const int i = 2 * (etapa - 3); etapa < 3 + voltas1)
        {
            primeira (i);
            if (i + 1 < numNotas)
                primeira (i + 1);
            return false;
        }
        const int i = 4 * (etapa - 3 - voltas1);
        for (int k = i; k < juce::jmin (numNotas, i + 4); ++k)
            segunda (k);
        if (i + 4 >= numNotas)
        {
            soa = soaNova;
            comeca = comecaNova;
            trama = (trama + 1) % trilhos;
            etapa = -1;
            return true;
        }
    }
    return false;
}

void OuvidoCordas::espetro (int janela)
{
    const auto& w = hann[(size_t) janela];
    const int n = (int) w.size();
    const float* x = som.data() + (somPos + anel - n);
    juce::FloatVectorOperations::multiply (bufferFft.data(), x, w.data(), n);
    std::fill (bufferFft.begin() + n, bufferFft.end(), 0.0f);
    fft.direta (bufferFft.data());
}

void OuvidoCordas::paraGrelha (int janela)
{
    for (int i = 0; i <= tamanhoFft / 2; ++i)
        modulo[(size_t) i] = std::sqrt (bufferFft[(size_t) (2 * i)] * bufferFft[(size_t) (2 * i)] + bufferFft[(size_t) (2 * i + 1)] * bufferFft[(size_t) (2 * i + 1)]);
    float* t = tramas[(size_t) trama].data() + janela * numGrelha;
    for (int i = 0; i < numGrelha; ++i)
    {
        const auto k = (size_t) i;
        const auto p = (size_t) em[k];
        float v = modulo[p] + fracao[k] * (modulo[p + 1] - modulo[p]);
        for (int b = de[k]; b < a[k]; ++b)
            v = juce::jmax (v, modulo[(size_t) b]);
        t[i] = dentro[k] ? v : 0.0f;
    }
}

void OuvidoCordas::primeira (int nota)
{
    alignas (16) float x[numEntradas], y[h1];
    static const std::array<int, numHarmonicos> onde = []
    {
        std::array<int, numHarmonicos> r {};
        for (int h = 0; h < numHarmonicos; ++h)
            r[(size_t) h] = 2 * (notaMin - 26) + (int) std::nearbyint (24.0 * std::log2 ((double) harmonicos[h]));
        return r;
    }();
    int n = 0;
    auto ve = [&] (int qual, int i) { return i >= 0 && i < numGrelha ? vista[(size_t) qual][(size_t) i] : 0.0f; };
    for (int h = 0; h < numHarmonicos; ++h)
        for (int o = -2; o <= 2; ++o)
            x[n++] = ve (0, onde[(size_t) h] + 2 * nota + o);
    for (int v = 1; v < (int) vista.size(); ++v)
        for (int h = 0; h < numHarmonicos; ++h)
            x[n++] = ve (v, onde[(size_t) h] + 2 * nota);
    const float p = -1.0f + 2.0f * (float) nota / (float) (numNotas - 1);
    x[n++] = p;
    x[n++] = p * p - 0.3f;
    x[n++] = nivel;
    x[n++] = nivelCurto;
    const auto& r = rede();
    camada (x, numEntradas, r.a, r.ab, y, h1);
    camada (y, h1, r.b, r.bb, meio[(size_t) nota].data(), h2);
    camada (meio[(size_t) nota].data(), h2, r.q, r.qb, diz[(size_t) nota].data(), hq);
}

void OuvidoCordas::segunda (int nota)
{
    alignas (16) float x[h2 + hq * numVizinhas] {}, y[h3];
    std::copy (meio[(size_t) nota].begin(), meio[(size_t) nota].end(), x);
    for (int v = 0; v < numVizinhas; ++v)
        if (const int i = nota + vizinhas[v]; i >= 0 && i < numNotas)
            std::copy (diz[(size_t) i].begin(), diz[(size_t) i].end(), x + h2 + v * hq);
    const auto& r = rede();
    camada (x, h2 + hq * numVizinhas, r.c, r.cb, y, h3);
    auto sigmoide = [] (float v) { return 1.0f / (1.0f + std::exp (-v)); };
    soaNova[(size_t) nota] = sigmoide (r.db[0] + produto (y, r.d.data(), h3));
    comecaNova[(size_t) nota] = sigmoide (r.db[1] + produto (y, r.d.data() + h3, h3));
}

void OuvidoCordas::altura()
{
    const float porHz = (float) (taxa / (juce::MathConstants<double>::twoPi * (salto / 2)));
    for (int b = 0; b < numBandas; ++b)
    {
        const auto i = (size_t) b;
        amplitude[i] = 2.0f * std::sqrt (x2r[i] * x2r[i] + x2i[i] * x2i[i]);
        // A fase que andou desde a última vez, à volta da frequência do filtro.
        const double esperado = juce::MathConstants<double>::twoPi * centro[i] * (salto / 2) / taxa;
        const double fase = std::atan2 ((double) (x2i[i] * ar[i] - x2r[i] * ai[i]), (double) (x2r[i] * ar[i] + x2i[i] * ai[i]));
        const double desvio = std::remainder (fase - esperado, juce::MathConstants<double>::twoPi);
        const float f = juce::jmax (1.0f, centro[i] + (float) desvio * porHz);
        firme[i] = antes[i] > 0.0f && std::abs (12.0f * std::log2 (f / antes[i])) < 0.4f && std::abs (12.0f * std::log2 (f / centro[i])) < 1.2f ? juce::jmin (99, firme[i] + 1) : 0;
        antes[i] = f;
        ar[i] = x2r[i];
        ai[i] = x2i[i];
        freq[i] = f;
    }
}

float OuvidoCordas::frequencia (int i) const
{
    // Pela fundamental ou pelo segundo harmónico, o mais forte dos que estão firmes.
    const auto b = (size_t) i, o = (size_t) (i + 12);
    const bool f1 = firme[b] >= 2, f2 = firme[o] >= 2;
    if (f1 && (! f2 || amplitude[b] > 0.5f * amplitude[o]))
        return freq[b];
    return f2 ? 0.5f * freq[o] : centro[b];
}
}
