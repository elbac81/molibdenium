#pragma once

// (v1.23) O que a coluna ganhou à volta da IR: o segundo microfone (duas IR numa só, alinhadas), os cortes de graves e de agudos, o cone
// que cede nas notas graves, a sala e a dobra. As fontes estão em docs/dsp/09-coluna-v1.23.md. Tudo na origem não mexe numa amostra.

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

namespace fx
{
    // Duas IR já preparadas (mesma taxa, mesma energia) numa só. Dois microfones a distâncias diferentes chegam desencontrados e tiram
    // frequências um ao outro ao somar: o segundo anda para o sítio onde mais se parece com o primeiro (o máximo da correlação, até 2 ms), e
    // vira de polaridade se estiver ao contrário. O primeiro não se mexe: a guitarra não fica com mais atraso.
    struct DoisMicrofones
    {
        struct Acerto { int avanco = 0; float sinal = 1.0f; };   // avanco > 0: a 2.ª IR vem atrasada e perde essas amostras
        static Acerto alinha (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, double taxa)
        {
            // (v1.28) Contam tanto os graves (abaixo dos 350 Hz, em 30 ms) como o resto: só pelo todo, que é quase só presença, em algumas
            // colunas os graves dos dois cancelavam-se e o som ficava fino.
            const int maximo = (int) (taxa * 0.002);
            auto soGraves = [taxa] (const juce::AudioBuffer<float>& x)
            {
                juce::AudioBuffer<float> g (1, juce::jmin (x.getNumSamples(), (int) (taxa * 0.032)));
                g.copyFrom (0, 0, x, 0, 0, g.getNumSamples());
                juce::IIRFilter f;
                f.setCoefficients (juce::IIRCoefficients::makeLowPass (taxa, 350.0));
                f.processSamples (g.getWritePointer (0), g.getNumSamples());
                return g;
            };
            const auto ga = soGraves (a), gb = soGraves (b);
            auto semelhanca = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y, int janela, int d)
            {
                const float* px = x.getReadPointer (0);
                const float* py = y.getReadPointer (0);
                double s = 0.0, ex = 1.0e-20, ey = 1.0e-20;
                for (int i = 0; i < juce::jmin (janela, x.getNumSamples()); ++i)
                {
                    ex += (double) px[i] * px[i];
                    if (i < y.getNumSamples())
                        ey += (double) py[i] * py[i];
                    if (i + d >= 0 && i + d < y.getNumSamples())
                        s += (double) px[i] * py[i + d];
                }
                return s / std::sqrt (ex * ey);
            };
            Acerto r;
            double melhor = 0.0;
            for (int d = -maximo; d <= maximo; ++d)
            {
                const double s = semelhanca (a, b, (int) (taxa * 0.012), d) + semelhanca (ga, gb, (int) (taxa * 0.03), d);
                if (std::abs (s) > melhor)
                {
                    melhor = std::abs (s);
                    r = { d, s < 0.0 ? -1.0f : 1.0f };
                }
            }
            return r;
        }
        // mistura: 0 só a primeira, 1 só a segunda. A energia fica a da primeira: rodar o botão muda o timbre e não o volume.
        static juce::AudioBuffer<float> junta (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, float mistura, double taxa)
        {
            if (mistura <= 0.0f)
                return a;
            const auto ac = alinha (a, b, taxa);
            const int n = juce::jmax (a.getNumSamples(), b.getNumSamples() - ac.avanco);
            juce::AudioBuffer<float> r (1, n);
            float* d = r.getWritePointer (0);
            const float* pa = a.getReadPointer (0);
            const float* pb = b.getReadPointer (0);
            double ea = 0.0, er = 0.0;   // (er: sem a reposição, para a mistura toda no 2.º)
            for (int i = 0; i < n; ++i)
            {
                const float va = i < a.getNumSamples() ? pa[i] : 0.0f;
                const int j = i + ac.avanco;
                // (cortada no princípio, entra em 8 amostras)
                const float vb = j >= 0 && j < b.getNumSamples() ? ac.sinal * pb[j] * (ac.avanco > 0 ? juce::jmin (1.0f, (float) (i + 1) / 8.0f) : 1.0f) : 0.0f;
                d[i] = (1.0f - mistura) * va + mistura * vb;
                ea += (double) va * va;
                er += (double) d[i] * d[i];
            }
            if (mistura < 1.0f)
                er = repoe (r, a, b, mistura, taxa);
            if (er > 1.0e-12)
                r.applyGain ((float) std::sqrt (ea / er));
            return r;
        }
        // (v1.29) O que os dois cancelam. Mesmo alinhados, há zonas largas (os graves, sobretudo) em que um tira ao outro, e o som ficava fino. Em
        // cada terço de oitava a mistura fica com a média das energias dos dois, pela posição do botão (um microfone magro não leva os graves do outro): o que falta (até 9 dB) repõe-se com um filtro de fase
        // mínima. Os dentes estreitos ficam: são o timbre de dois microfones. Devolve a energia do resultado.
        static double repoe (juce::AudioBuffer<float>& r, const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, float mistura, double taxa)
        {
            constexpr int ordem = 13, N = 1 << ordem, meio = N / 2, taps = 2048;
            juce::dsp::FFT fft (ordem);
            auto energias = [&] (const juce::AudioBuffer<float>& x)
            {
                std::vector<float> h ((size_t) 2 * N, 0.0f);
                std::copy_n (x.getReadPointer (0), juce::jmin (N, x.getNumSamples()), h.begin());
                fft.performRealOnlyForwardTransform (h.data(), true);
                std::vector<double> e ((size_t) meio + 2, 0.0);   // somada, para as médias por banda
                for (int k = 0; k <= meio; ++k)
                    e[(size_t) k + 1] = e[(size_t) k] + (double) h[(size_t) (2 * k)] * h[(size_t) (2 * k)] + (double) h[(size_t) (2 * k + 1)] * h[(size_t) (2 * k + 1)];
                return e;
            };
            const auto ea = energias (a), eb = energias (b), er = energias (r);
            // O ganho, em logaritmo, por banda de um terço de oitava à volta de cada frequência.
            std::vector<float> c ((size_t) 2 * N, 0.0f);
            bool falta = false;
            const double passo = taxa / N, teto = 9.0 * std::log (10.0) / 20.0;
            for (int k = 0; k <= meio; ++k)
            {
                const double hz = juce::jlimit (50.0, 12000.0, k * passo);
                const int de = juce::jlimit (1, meio, (int) std::floor (hz * 0.891 / passo)), ate = juce::jlimit (de + 1, meio + 1, (int) std::ceil (hz * 1.122 / passo) + 1);
                auto banda = [&] (const std::vector<double>& e) { return e[(size_t) ate] - e[(size_t) de]; };
                const double quer = (1.0 - mistura) * banda (ea) + mistura * banda (eb), ha = banda (er);
                const double g = quer > 0.0 ? juce::jlimit (0.0, teto, 0.5 * std::log ((quer + 1.0e-20) / (ha + 1.0e-20))) : 0.0;
                falta = falta || g > 0.03;
                c[(size_t) (2 * k)] = (float) g;
                if (k > 0 && k < meio)
                    c[(size_t) (2 * (N - k))] = (float) g;
            }
            auto energia = [] (const juce::AudioBuffer<float>& x) { double e = 0.0; for (int i = 0; i < x.getNumSamples(); ++i) e += (double) x.getSample (0, i) * x.getSample (0, i); return e; };
            if (! falta)
                return energia (r);
            // Fase mínima, pelo cepstro: dobra-se a metade de trás para a da frente.
            using Cx = juce::dsp::Complex<float>;
            std::vector<Cx> u ((size_t) N), v ((size_t) N);
            for (int k = 0; k < N; ++k)
                u[(size_t) k] = { c[(size_t) (2 * k)], 0.0f };
            fft.perform (u.data(), v.data(), true);
            for (int k = 1; k < meio; ++k)
            {
                v[(size_t) k] *= 2.0f;
                v[(size_t) (N - k)] = {};
            }
            fft.perform (v.data(), u.data(), false);
            for (auto& x : u)
                x = std::exp (x);
            fft.perform (u.data(), v.data(), true);
            // O filtro na IR, pelas FFT (uma IR pode ter 2 s).
            int grande = ordem;
            while ((1 << grande) < r.getNumSamples() + taps)
                ++grande;
            juce::dsp::FFT f2 (grande);
            std::vector<float> x ((size_t) 2 << grande, 0.0f), h ((size_t) 2 << grande, 0.0f);
            std::copy_n (r.getReadPointer (0), r.getNumSamples(), x.begin());
            for (int i = 0; i < taps; ++i)
                h[(size_t) i] = v[(size_t) i].real() * (i < taps / 2 ? 1.0f : 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i - taps / 2) / (float) (taps / 2)));
            f2.performRealOnlyForwardTransform (x.data());
            f2.performRealOnlyForwardTransform (h.data());
            for (size_t k = 0; k < (size_t) 1 << grande; ++k)
            {
                const float re = x[2 * k] * h[2 * k] - x[2 * k + 1] * h[2 * k + 1], im = x[2 * k] * h[2 * k + 1] + x[2 * k + 1] * h[2 * k];
                x[2 * k] = re;
                x[2 * k + 1] = im;
            }
            f2.performRealOnlyInverseTransform (x.data());
            const int n = juce::jmin (r.getNumSamples() + taps, (int) (taxa * 2.0) + taps);
            r.setSize (1, n);
            std::copy_n (x.begin(), n, r.getWritePointer (0));
            return energia (r);
        }
    };

    // Os cortes depois da coluna: 12 dB por oitava, do meio e do lado.
    class CortesColuna
    {
    public:
        static constexpr float baixoOrigem = 20.0f, altoOrigem = 20000.0f;
        void prepare (double sr)
        {
            taxa = sr;
            for (auto& c : filtros)
                for (auto& f : c)
                    f = {};
            for (auto& s : freq)
                s.reset (sr, 0.05);
            for (auto& s : quanto)
                s.reset (sr, 0.02);
            freq[0].setCurrentAndTargetValue (std::log (baixoOrigem));
            freq[1].setCurrentAndTargetValue (std::log (altoOrigem));
            quanto[0].setCurrentAndTargetValue (0.0f);
            quanto[1].setCurrentAndTargetValue (0.0f);
        }
        void process (float* meio, float* lado, int n, float baixo, float alto)
        {
            const float alvos[] { baixo, alto };
            const bool ligado[] { baixo > baixoOrigem + 0.5f, alto < altoOrigem - 50.0f };
            for (int q = 0; q < 2; ++q)
            {
                auto& f = freq[(size_t) q];
                auto& m = quanto[(size_t) q];
                m.setTargetValue (ligado[q] ? 1.0f : 0.0f);
                if (! ligado[q] && ! m.isSmoothing())
                {
                    filtros[0][(size_t) q] = filtros[1][(size_t) q] = {};
                    f.setCurrentAndTargetValue (std::log (alvos[q]));
                    continue;
                }
                f.setTargetValue (std::log (alvos[q]));
                float g = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    if (i % 16 == 0)
                    {
                        const float hz = juce::jmin (std::exp (f.skip (juce::jmin (16, n - i))), 0.45f * (float) taxa);
                        g = std::tan (juce::MathConstants<float>::pi * hz / (float) taxa);
                        a1 = 1.0f / (1.0f + g * (g + raiz2));
                        a2 = g * a1;
                        a3 = g * a2;
                    }
                    const float w = m.getNextValue();
                    for (int c = 0; c < (lado != nullptr ? 2 : 1); ++c)
                    {
                        auto& s = filtros[(size_t) c][(size_t) q];
                        float& x = c == 0 ? meio[i] : lado[i];
                        const float v3 = x - s.dois, v1 = a1 * s.um + a2 * v3, v2 = s.dois + a2 * s.um + a3 * v3;
                        s.um = 2.0f * v1 - s.um;
                        s.dois = 2.0f * v2 - s.dois;
                        x += w * ((q == 0 ? x - raiz2 * v1 - v2 : v2) - x);
                    }
                }
            }
        }
    private:
        static constexpr float raiz2 = juce::MathConstants<float>::sqrt2;
        struct Estado { float um = 0.0f, dois = 0.0f; };
        double taxa = 48000.0;
        std::array<std::array<Estado, 2>, 2> filtros {};   // [meio, lado][graves, agudos]
        std::array<juce::SmoothedValue<float>, 2> freq, quanto;
    };

    // O cone (Yeh, Bank e Karjalainen, DAFx-08): o altifalante só distorce a sério em baixo, onde o cone anda mais. O sinal passa a deslocamento
    // (um passa-baixo na ressonância), o deslocamento cede por uma curva, e volta a sinal pelo filtro inverso. Aqui junta-se só a diferença: o
    // que o cone não chegou a andar. Tocado baixo, sai igual.
    // (v1.28) O Corpo: a correção geral do timbre (pedido do utilizador: «fino, um bocadinho anasalado», mesmo só com o modelo). Três sinos
    // largos: enche os 100 a 300 Hz, alivia o nariz à volta de 1 kHz e um pouco os 2,6 kHz. A 50 %, +3 e -3 dB; a 0, nada (igual ao bit). O
    // volume que se ouve fica o mesmo (acertado com uma gravação dele).
    class CorpoColuna
    {
    public:
        void prepare (double sr)
        {
            taxa = sr;
            quanto.reset (sr, 0.05);
            quanto.setCurrentAndTargetValue (0.0f);
            acertoIr.reset (sr, 0.05);
            acertoIr.setCurrentAndTargetValue (1.0f);
            primeiro = true;
            limpa();
        }
        void limpa() { estado = {}; feito = -1.0f; }
        // valor: 0 a 1. porMeioDb: o que esta coluna precisa a mais, a 50 (uma IR muito brilhante perde mais com o corte do que uma normal).
        void process (float* meio, float* lado, int n, float valor, float porMeioDb = 0.0f)
        {
            const float mais = std::pow (10.0f, 0.1f * porMeioDb * valor);
            if (std::exchange (primeiro, false))
            {
                quanto.setCurrentAndTargetValue (valor);
                acertoIr.setCurrentAndTargetValue (mais);
            }
            quanto.setTargetValue (valor);
            acertoIr.setTargetValue (mais);
            if (valor <= 0.0f && ! quanto.isSmoothing())
            {
                limpa();
                return;
            }
            if (lado == nullptr)
                estado[1] = {};
            for (int i = 0; i < n; ++i)
            {
                if (i % 16 == 0)
                    acerta (quanto.skip (juce::jmin (16, n - i)));
                const float g = ganho * acertoIr.getNextValue();
                for (int c = 0; c < (lado != nullptr ? 2 : 1); ++c)
                {
                    float& x = c == 0 ? meio[i] : lado[i];
                    for (size_t b = 0; b < 3; ++b)
                    {
                        auto& z = estado[(size_t) c][b];
                        const auto& k = coefs[b];
                        const float y = k[0] * x + z[0];
                        z[0] = k[1] * (x - y) + z[1];   // (num sino, b1 = a1)
                        z[1] = k[2] * x - k[3] * y;
                        x = y;
                    }
                    x *= g;
                }
            }
        }

        // O ganho da curva a 50, com o acerto de volume (para o VolumeNam).
        static double curva (double f)
        {
            double r = std::pow (10.0, -0.05 * volumeDb (0.5f));
            for (size_t b = 0; b < 3; ++b)
            {
                const double A = std::pow (10.0, db[b] * 0.5 / 40.0), x = f / hz[b], d = 1.0 - x * x, q = x / larga[b];
                r *= std::sqrt ((d * d + q * q * A * A) / (d * d + q * q / (A * A)));
            }
            return r;
        }

    private:
        static float volumeDb (float v) { return 1.25f * v + 1.86f * v * v; }
        static constexpr float hz[] { 170.0f, 1050.0f, 2600.0f }, db[] { 7.0f, -6.0f, -2.0f }, larga[] { 0.7f, 0.8f, 0.9f };
        void acerta (float v)
        {
            if (v == feito)
                return;
            feito = v;
            ganho = std::pow (10.0f, -0.05f * volumeDb (v));
            for (size_t b = 0; b < 3; ++b)
            {
                const double A = std::pow (10.0, db[b] * v / 40.0), w = juce::MathConstants<double>::twoPi * hz[b] / taxa, a = std::sin (w) / (2.0 * larga[b]), d = 1.0 + a / A;
                coefs[b] = { (float) ((1.0 + a * A) / d), (float) (-2.0 * std::cos (w) / d), (float) ((1.0 - a * A) / d), (float) ((1.0 - a / A) / d) };
            }
        }
        double taxa = 48000.0;
        bool primeiro = true;
        float feito = -1.0f, ganho = 1.0f;
        std::array<std::array<float, 4>, 3> coefs {};
        std::array<std::array<std::array<float, 2>, 3>, 2> estado {};
        juce::SmoothedValue<float> quanto, acertoIr;
    };

    class ConeColuna
    {
    public:
        void prepare (double sr)
        {
            // Todo-polos: o inverso é um FIR de três pontos.
            const double w = juce::MathConstants<double>::twoPi * 85.0 / sr, r = std::exp (-w * 0.45);
            a1 = (float) (-2.0 * r * std::cos (w * std::sqrt (1.0 - 0.45 * 0.45)));
            a2 = (float) (r * r);
            ganho = 1.0f + a1 + a2;
            polo = (float) std::exp (-juce::MathConstants<double>::twoPi * 2500.0 / sr);
            quanto.reset (sr, 0.05);
            quanto.setCurrentAndTargetValue (0.0f);
            limpa();
        }
        void process (float* d, int n, float botao)   // 0..1
        {
            quanto.setTargetValue (botao);
            if (botao <= 0.0f && ! quanto.isSmoothing())
            {
                if (sujo) limpa();
                return;
            }
            sujo = true;
            for (int i = 0; i < n; ++i)
            {
                const double x = (double) ganho * d[i] - (double) a1 * x1 - (double) a2 * x2;
                x2 = x1;
                x1 = x;
                // A suspensão endurece dos dois lados, um pouco mais para dentro (harmónicos pares).
                const float q = quanto.getNextValue(), k = 1.6f * q, v = (float) x * k;
                const float u = v + 0.12f * v * v / (1.0f + v * v);
                const double cede = k > 1.0e-4f ? (double) (u / std::sqrt (1.0f + u * u)) / k - x : 0.0;
                const double e = (cede + a1 * c1 + a2 * c2) / ganho;
                c2 = c1;
                c1 = cede;
                fim += (1.0f - polo) * ((float) e - fim);
                d[i] += fim;
            }
        }
    private:
        void limpa() { x1 = x2 = c1 = c2 = 0.0; fim = 0.0f; sujo = false; }
        float a1 = 0.0f, a2 = 0.0f, ganho = 1.0f, polo = 0.0f, fim = 0.0f;
        double x1 = 0.0, x2 = 0.0, c1 = 0.0, c2 = 0.0;
        bool sujo = false;
        juce::SmoothedValue<float> quanto;
    };

    // A sala: as primeiras 24 reflexões nas seis paredes pelo método das imagens (Allen e Berkley, 1979), em cada ouvido, e uma cauda curta. É
    // o que falta a uma IR de microfone encostado: a coluna passa a estar à frente e não dentro da cabeça.
    class SalaColuna
    {
    public:
        void prepare (double sr)
        {
            taxa = sr;
            int n = 1;
            while (n < (int) (0.08 * sr)) n <<= 1;
            linha.assign ((size_t) n, 0.0f);
            mascara = n - 1;
            // Uma sala de ensaio de 5,2 x 4,1 x 2,7 m, com a coluna no chão a 2,6 m de quem ouve.
            const double sala[] { 5.2, 4.1, 2.7 }, fonte[] { 1.1, 1.7, 0.45 }, ouvinte[] { 3.5, 2.3, 1.35 };
            numToques = 0;
            auto distancia = [&] (const std::array<double, 3>& p, double ouvido)
            {
                return std::sqrt (juce::square (p[0] - ouvinte[0]) + juce::square (p[1] - ouvinte[1] - ouvido) + juce::square (p[2] - ouvinte[2]));
            };
            const double direto = distancia ({ fonte[0], fonte[1], fonte[2] }, 0.0);
            for (int x = -2; x <= 2; ++x)
                for (int y = -2; y <= 2; ++y)
                    for (int z = -2; z <= 2; ++z)
                    {
                        const int vezes = std::abs (x) + std::abs (y) + std::abs (z);
                        if (vezes == 0 || vezes > 2)
                            continue;
                        std::array<double, 3> p {};
                        const int i[] { x, y, z };
                        for (size_t e = 0; e < 3; ++e)
                            p[e] = i[e] % 2 == 0 ? i[e] * sala[e] + fonte[e] : (i[e] + 1) * sala[e] - fonte[e];
                        auto& t = toques[(size_t) numToques++];
                        t.vezes = vezes;
                        for (int o = 0; o < 2; ++o)
                        {
                            const double dist = distancia (p, o == 0 ? 0.09 : -0.09);
                            t.onde[o] = juce::jlimit (1, mascara, juce::roundToInt ((dist - direto) / 343.0 * sr));
                            t.ganho[o] = (float) (direto / dist * std::pow (0.78, vezes));
                        }
                    }
            // A cauda: quatro linhas (0,3 s).
            const double ms[] { 23.1, 28.7, 33.9, 41.3 };
            for (size_t l = 0; l < 4; ++l)
            {
                cauda[l].assign ((size_t) (ms[l] * 0.001 * sr) + 1, 0.0f);
                volta[l] = (float) std::pow (10.0, -3.0 * ms[l] * 0.001 / 0.3);
                sitio[l] = 0;
            }
            polo = (float) std::exp (-juce::MathConstants<double>::twoPi * 4500.0 / sr);
            passoAbre = (float) (1.0 / (0.03 * sr));
            graves = (float) std::exp (-juce::MathConstants<double>::twoPi * 120.0 / sr);
            quanto.reset (sr, 0.05);
            quanto.setCurrentAndTargetValue (0.0f);
            limpa();
        }
        void process (float* meio, float* lado, int n, float botao)
        {
            quanto.setTargetValue (botao);
            // Desligada, deixa de escutar mas a cauda que lá está acaba (o volume já desceu em 50 ms).
            if (botao <= 0.0f && ! quanto.isSmoothing())
            {
                if (suja) limpa();
                // Continua a ouvir: ligada, as paredes já têm o que devolver (senão o som entrava de repente).
                for (int i = 0; i < n; ++i, pos = (pos + 1) & mascara)
                    linha[(size_t) pos] = meio[i];
                return;
            }
            suja = true;
            for (int i = 0; i < n; ++i)
            {
                linha[(size_t) pos] = meio[i];
                float soma[2][2] {};   // [ouvido][uma, duas paredes]
                for (int t = 0; t < numToques; ++t)
                {
                    const auto& q = toques[(size_t) t];
                    for (int o = 0; o < 2; ++o)
                        soma[o][q.vezes - 1] += q.ganho[o] * linha[(size_t) ((pos - q.onde[o]) & mascara)];
                }
                pos = (pos + 1) & mascara;
                float s[4];
                for (size_t l = 0; l < 4; ++l)
                    s[l] = cauda[l][(size_t) sitio[l]];
                const float todas = 0.5f * (s[0] + s[1] + s[2] + s[3]), entra = 0.18f * abre * abre * (3.0f - 2.0f * abre) * (soma[0][1] + soma[1][1]);
                abre = juce::jmin (1.0f, abre + passoAbre);   // a cauda começa a encher devagar (30 ms): de repente ouvia-se um estalo
                for (size_t l = 0; l < 4; ++l)
                {
                    amorteceu[l] += (1.0f - polo) * (volta[l] * (s[l] - todas) + entra - amorteceu[l]);
                    cauda[l][(size_t) sitio[l]] = amorteceu[l];
                    if (++sitio[l] >= (int) cauda[l].size())
                        sitio[l] = 0;
                }
                float ouvido[2];
                for (int o = 0; o < 2; ++o)
                {
                    // Cada parede tira agudos: as de duas passam duas vezes. Os graves de baixo ficam na coluna (na sala só enrolam).
                    auto& e = estado[o];
                    e[1] += (1.0f - polo) * (soma[o][1] - e[1]);
                    e[0] += (1.0f - polo) * (soma[o][0] + e[1] - e[0]);
                    const float v = e[0] + (o == 0 ? s[0] - s[2] : s[1] - s[3]);
                    e[2] += (1.0f - graves) * (v - e[2]);
                    ouvido[o] = v - e[2];
                }
                const float q = quanto.getNextValue(), g = 0.6f * q, seco = 1.0f - 0.22f * q;   // (o volume fica como estava)
                meio[i] = meio[i] * seco + g * 0.5f * (ouvido[0] + ouvido[1]);
                if (lado != nullptr)
                    lado[i] = lado[i] * seco + g * 0.5f * (ouvido[0] - ouvido[1]);
            }
        }
    private:
        void limpa()
        {
            for (auto& c : cauda) std::fill (c.begin(), c.end(), 0.0f);
            amorteceu = {};
            abre = 0.0f;
            for (auto& e : estado) for (auto& v : e) v = 0.0f;
            suja = false;
        }
        struct Toque { int vezes = 1; int onde[2] {}; float ganho[2] {}; };
        std::array<Toque, 32> toques;
        int numToques = 0, mascara = 0, pos = 0;
        double taxa = 48000.0;
        std::vector<float> linha;
        std::array<std::vector<float>, 4> cauda;
        std::array<int, 4> sitio {};
        std::array<float, 4> volta {}, amorteceu {};
        float estado[2][3] {}, polo = 0.0f, graves = 0.0f, abre = 0.0f, passoAbre = 0.001f;
        bool suja = false;
        juce::SmoothedValue<float> quanto;
    };

    // A dobra: a guitarra à esquerda e, à direita, outra que nunca toca ao mesmo tempo nem na mesma altura (o atraso passeia ao acaso entre
    // 13 e 23 ms, que desafina uns cents para um lado e para o outro, e o volume anda meio dB). Como gravar a mesma parte duas vezes.
    class DobraColuna
    {
    public:
        void prepare (double sr)
        {
            taxa = sr;
            int n = 1;
            while (n < (int) (0.03 * sr) + 8) n <<= 1;
            linha.assign ((size_t) n, 0.0f);
            mascara = n - 1;
            quanto.reset (sr, 0.05);
            quanto.setCurrentAndTargetValue (0.0f);
            passa = (float) ((std::tan (juce::MathConstants<double>::pi * 900.0 / sr) - 1.0) / (std::tan (juce::MathConstants<double>::pi * 900.0 / sr) + 1.0));
            antesV = antesS = 0.0f;
        }
        void process (float* meio, float* lado, int n, float botao)   // sem lado (mono) não há dobra: só tirava frequências
        {
            quanto.setTargetValue (lado != nullptr ? botao : 0.0f);
            if (lado == nullptr || (botao <= 0.0f && ! quanto.isSmoothing()))
            {
                for (int i = 0; i < n; ++i, pos = (pos + 1) & mascara)   // continua a ouvir: ligada, a segunda guitarra já lá está
                    linha[(size_t) pos] = meio[i];
                return;
            }
            for (int i = 0; i < n; ++i)
            {
                const float d = meio[i];
                linha[(size_t) pos] = d;
                for (auto& p : passeios)
                    p.anda (acaso, taxa);
                const float atraso = (float) (0.001 * taxa) * (18.0f + 5.0f * passeios[0].valor);
                const int inteiro = (int) atraso;
                const float f = atraso - (float) inteiro;
                auto le = [&] (int j) { return linha[(size_t) ((pos - j) & mascara)]; };
                const float a = le (inteiro - 1), b = le (inteiro), c = le (inteiro + 1), e = le (inteiro + 2);
                const float v = b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - e + f * (3.0f * (b - c) + e - a)));
                pos = (pos + 1) & mascara;
                // Um passa-tudo: a segunda guitarra não é uma cópia da primeira.
                const float s = passa * v + antesV - passa * antesS;
                antesV = v;
                antesS = s;
                const float voz = s * (1.0f + 0.06f * passeios[1].valor), q = quanto.getNextValue();
                meio[i] = d + 0.5f * q * (voz - d);
                lado[i] += 0.5f * q * (d - voz);
            }
        }
    private:
        // Um passeio ao acaso entre −1 e 1, sem cantos: de um ponto sorteado a outro, em meia volta de cosseno.
        struct Passeio
        {
            float de = 0.0f, para = 0.0f, valor = 0.0f;
            double fase = 1.0, passo = 0.0;
            void anda (juce::Random& r, double taxa)
            {
                if (fase >= 1.0)
                {
                    fase = 0.0;
                    de = para;
                    para = r.nextFloat() * 2.0f - 1.0f;
                    passo = 1.0 / (taxa * (1.2 + 1.3 * r.nextDouble()) * juce::jmax (0.4, std::abs ((double) para - de)));
                }
                fase += passo;
                valor = de + (para - de) * 0.5f * (1.0f - std::cos (juce::MathConstants<float>::pi * (float) juce::jmin (1.0, fase)));
            }
        };
        double taxa = 48000.0;
        std::vector<float> linha;
        int mascara = 0, pos = 0;
        std::array<Passeio, 2> passeios;
        juce::Random acaso { 1967 };
        float passa = 0.0f, antesV = 0.0f, antesS = 0.0f;
        juce::SmoothedValue<float> quanto;
    };
}
