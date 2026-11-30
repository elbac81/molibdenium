#pragma once

// Medidas objetivas do Octaver (v0.31): ataque, pureza, mistura com o direto, corpo,
// seguimento, estalos, ruído e CPU. Os casos e os limites vêm da pesquisa de 30/11/2026 (ver o
// LEIA-ME, «Novidades da v0.31»). Cada medida imprime o valor de cada modo e o objetivo; os
// objetivos marcados como exigidos contam como testes, os outros só se imprimem (com «falta»).
// Inclui-se no Teste.cpp (precisa de 'verifica' e 'verificaTempo').

#include "../Source/Pedais.h"
#include <complex>
#include <functional>
#include <optional>
#include <random>

namespace testeOitava
{
    using Vozes = fx::Octaver::Vozes;
    using Conf = std::function<void (Vozes&)>;

    struct Modo { juce::String nome; int modo; Conf extra; };
    enum class Voz { abaixo, acima, mistura, abaixoMistura, acimaMistura };

    inline double dB (double razao) { return 20.0 * std::log10 (std::max (razao, 1.0e-12)); }
    inline double dBp (double razao) { return 10.0 * std::log10 (std::max (razao, 1.0e-24)); }

    // A guitarra sintética da pesquisa: dente de serra decrescente com 20 harmónicos (até 8 kHz),
    // cada um a morrer mais depressa do que o anterior; 'pre' segundos de silêncio antes.
    struct Sinal { std::vector<float> x; int inicio = 0; };
    inline Sinal dedilhada (double sr, std::vector<double> notas, double dur, double decay = 0.6, double pre = 0.3,
                            double amp = 0.4, std::mt19937* fases = nullptr, int nh = 20,
                            std::function<double (double)> freq = {})
    {
        Sinal s;
        s.inicio = (int) (pre * sr);
        const int n = (int) (dur * sr);
        std::vector<double> y ((size_t) n, 0.0);
        std::uniform_real_distribution<double> u (0.0, juce::MathConstants<double>::twoPi);
        for (double f : notas)
        {
            // A fase de cada amostra (com a frequência a mudar, se houver 'freq').
            std::vector<double> fase ((size_t) n);
            double ph = 0.0;
            for (int i = 0; i < n; ++i)
            {
                fase[(size_t) i] = ph;
                const double fi = freq ? freq ((double) i / sr) * f : f;
                ph += juce::MathConstants<double>::twoPi * fi / sr;
            }
            for (int k = 1; k <= nh; ++k)
            {
                if (k * f > 8000.0)
                    break;
                const double fk = fases != nullptr ? u (*fases) : 0.3 * k;
                for (int i = 0; i < n; ++i)
                {
                    const double t = (double) i / sr;
                    y[(size_t) i] += (1.0 / k) * std::exp (-t * decay * (1.0 + 0.3 * k)) * std::sin (k * fase[(size_t) i] + fk);
                }
            }
        }
        double pico = 1.0e-9;
        for (double v : y)
            pico = std::max (pico, std::abs (v));
        s.x.assign ((size_t) s.inicio, 0.0f);
        for (double v : y)
            s.x.push_back ((float) (amp * v / pico));
        return s;
    }

    inline Sinal seno (double sr, double f, double dur, double pre = 0.3, double amp = 0.4)
    {
        Sinal s;
        s.inicio = (int) (pre * sr);
        s.x.assign ((size_t) (s.inicio + dur * sr), 0.0f);
        for (size_t i = (size_t) s.inicio; i < s.x.size(); ++i)
            s.x[i] = (float) (amp * std::sin (juce::MathConstants<double>::twoPi * f * (double) (i - (size_t) s.inicio) / sr));
        return s;
    }

    // Passa o sinal pelo Octaver: só a voz pedida (sem direto), ou a mistura por omissão.
    inline std::vector<float> corre (double sr, int bloco, const Modo& m, Voz voz, const std::vector<float>& entrada)
    {
        fx::Octaver o;
        o.prepare (sr);
        Vozes v;
        v.modo = (fx::Octaver::Mode) m.modo;
        switch (voz)
        {
            case Voz::abaixo:        v.abaixo = true; v.nivelAbaixo = 1.0f; v.direto = 0.0f; break;
            case Voz::acima:         v.acima = true;  v.nivelAcima = 1.0f;  v.direto = 0.0f; break;
            case Voz::mistura:       v.abaixo = true; v.acima = true; break;
            case Voz::abaixoMistura: v.abaixo = true; break;   // direto 80 %, oitava 60 % (por omissão)
            case Voz::acimaMistura:  v.acima = true; break;
        }
        if (m.extra)
            m.extra (v);
        auto x = entrada;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            o.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), v);
        return x;
    }

    // --- Análise ---

    inline int potencia2 (size_t n) { int o = 1; while (((size_t) 1 << o) < n) ++o; return o; }

    // Envolvente pelo sinal analítico (FFT de todo o sinal), alisada numa janela centrada.
    inline std::vector<float> envolvente (const std::vector<float>& y, double sr, double ms)
    {
        const int ordem = potencia2 (y.size());
        const size_t N = (size_t) 1 << ordem;
        juce::dsp::FFT fft (ordem);
        std::vector<std::complex<float>> a (N), b (N);
        for (size_t i = 0; i < y.size(); ++i)
            a[i] = y[i];
        fft.perform (a.data(), b.data(), false);
        for (size_t k = 1; k < N / 2; ++k)
            b[k] *= 2.0f;
        for (size_t k = N / 2 + 1; k < N; ++k)
            b[k] = 0.0f;
        fft.perform (b.data(), a.data(), true);
        std::vector<double> e (y.size());
        for (size_t i = 0; i < y.size(); ++i)
            e[i] = std::abs (a[i]);
        const int w = std::max (1, (int) (ms * 0.001 * sr));
        std::vector<double> soma (y.size() + 1, 0.0);
        for (size_t i = 0; i < y.size(); ++i)
            soma[i + 1] = soma[i] + e[i];
        std::vector<float> r (y.size());
        for (size_t i = 0; i < y.size(); ++i)
        {
            const size_t de = i >= (size_t) (w / 2) ? i - (size_t) (w / 2) : 0, ate = std::min (y.size(), de + (size_t) w);
            r[i] = (float) ((soma[ate] - soma[de]) / (double) (ate - de));
        }
        return r;
    }

    inline double mediana (std::vector<double> v)
    {
        if (v.empty())
            return 0.0;
        std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
        return v[v.size() / 2];
    }

    // Ataque: ms até a envolvente chegar a -6 dB do nível estável (mediana de 150 a 350 ms), e a
    // maior recaída depois disso (até 300 ms), em dB abaixo do nível estável.
    struct Ataque { double ms = 0.0, recai = 0.0; };
    inline Ataque ataque (const std::vector<float>& y, int inicio, double sr)
    {
        const auto e = envolvente (y, sr, 1.0);
        std::vector<double> ref;
        for (int i = inicio + (int) (0.15 * sr); i < inicio + (int) (0.35 * sr); ++i)
            ref.push_back (e[(size_t) i]);
        const double nivel = mediana (ref);
        Ataque a;
        int chegou = -1;
        for (int i = inicio; i < inicio + (int) (0.35 * sr); ++i)
            if (e[(size_t) i] >= 0.5 * nivel) { chegou = i; break; }
        if (chegou < 0)
            return { 999.0, -99.0 };
        a.ms = 1000.0 * (chegou - inicio) / sr;
        double minimo = 1.0e9;
        for (int i = chegou; i < inicio + (int) (0.3 * sr); ++i)
            minimo = std::min (minimo, (double) e[(size_t) i]);
        a.recai = dB (minimo / std::max (nivel, 1.0e-12));
        return a;
    }

    // Espetro de potência de um troço (janela de Blackman, com zeros até 2^17).
    struct Espetro { std::vector<double> p; double hzPorBin = 1.0; };
    inline Espetro espetro (const std::vector<float>& y, int de, int ate, double sr)
    {
        const int n = ate - de;
        const int ordem = std::max (17, potencia2 ((size_t) n));
        const size_t N = (size_t) 1 << ordem;
        juce::dsp::FFT fft (ordem);
        std::vector<float> buf (2 * N, 0.0f);
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) i / (n - 1);
            const double w = 0.42 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * t) + 0.08 * std::cos (2.0 * juce::MathConstants<double>::twoPi * t);
            buf[(size_t) i] = (float) (y[(size_t) (de + i)] * w);
        }
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        Espetro s;
        s.hzPorBin = sr / (double) N;
        s.p.resize (N / 2);
        for (size_t k = 0; k < N / 2; ++k)
            s.p[k] = (double) buf[k] * buf[k];
        return s;
    }

    // Impureza: energia fora dos harmónicos das notas certas, em dB da energia em cima deles
    // (de 20 Hz a 5 kHz; tolerância de 4 Hz ou 2 %).
    inline double impureza (const std::vector<float>& y, int inicio, double sr, const std::vector<double>& certas,
                            double de = 0.25, double ate = 1.05)
    {
        const auto s = espetro (y, inicio + (int) (de * sr), inicio + (int) (ate * sr), sr);
        double fora = 0.0, dentro = 0.0;
        for (size_t k = 0; k < s.p.size(); ++k)
        {
            const double f = (double) k * s.hzPorBin;
            if (f < 20.0 || f > 5000.0)
                continue;
            bool perto = false;
            for (double f0 : certas)
            {
                const double h = std::max (1.0, std::round (f / f0));
                if (std::abs (f - h * f0) < std::max (4.0, 0.02 * f0))
                    perto = true;
            }
            (perto ? dentro : fora) += s.p[k];
        }
        return dBp (fora / std::max (dentro, 1.0e-30));
    }

    // Fração da energia (20 Hz a 5 kHz) abaixo de 'corte'.
    inline double fracaoAbaixo (const std::vector<float>& y, int de, int ate, double sr, double corte)
    {
        const auto s = espetro (y, de, ate, sr);
        double abaixo = 0.0, total = 0.0;
        for (size_t k = 0; k < s.p.size(); ++k)
        {
            const double f = (double) k * s.hzPorBin;
            if (f < 20.0 || f > 5000.0)
                continue;
            total += s.p[k];
            if (f < corte)
                abaixo += s.p[k];
        }
        return abaixo / std::max (total, 1.0e-30);
    }

    // Componente complexa a 'hz' num troço (janela de Hann).
    inline std::complex<double> componente (const std::vector<float>& y, int de, int ate, double sr, double hz)
    {
        std::complex<double> s;
        const int n = ate - de;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n);
            s += (double) y[(size_t) (de + i)] * w * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * (de + i) / sr);
        }
        return s;
    }

    // Passa-alto de 4.ª ordem (Butterworth, duas secções).
    inline std::vector<float> passaAlto (const std::vector<float>& x, double sr, double hz)
    {
        std::vector<float> y = x;
        for (double q : { 0.5412, 1.3066 })
        {
            auto c = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, (float) hz, (float) q);
            juce::dsp::IIR::Filter<float> f (c);
            for (auto& v : y)
                v = f.processSample (v);
        }
        return y;
    }

    // Estalos: a envolvente acima de 3 kHz (RMS de 1,5 ms) em relação à do som todo (RMS de 20 ms)
    // tira o que é só a nota a morrer; o pico dessa razão, em dB acima da sua mediana. A mediana
    // conta no mínimo como -50 dB: numa oitava quase sem agudos, uma dobra a -70 dB não é um estalo.
    inline double estalos (const std::vector<float>& y, int de, int ate, double sr)
    {
        const auto h = passaAlto (y, sr, 3000.0);
        auto rmsCentrado = [&] (const std::vector<float>& v, int w)
        {
            std::vector<double> soma (v.size() + 1, 0.0);
            for (size_t i = 0; i < v.size(); ++i)
                soma[i + 1] = soma[i] + (double) v[i] * v[i];
            std::vector<double> r (v.size());
            for (size_t i = 0; i < v.size(); ++i)
            {
                const size_t a = i >= (size_t) (w / 2) ? i - (size_t) (w / 2) : 0, b = std::min (v.size(), a + (size_t) w);
                r[i] = std::sqrt (std::max (0.0, soma[b] - soma[a]) / (double) (b - a));
            }
            return r;
        };
        const auto eh = rmsCentrado (h, (int) (0.0015 * sr)), et = rmsCentrado (y, (int) (0.02 * sr));
        std::vector<double> e;
        for (int i = de; i < ate; ++i)
            e.push_back (eh[(size_t) i] / (et[(size_t) i] + 1.0e-9));
        double pico = 0.0;
        for (double v : e)
            pico = std::max (pico, v);
        return dB (pico / std::max (mediana (e), 0.00316));
    }
    // Os estalos da oitava acima dos que a guitarra já tem (os agudos de uma nota dedilhada
    // morrem depressa: isso já dá um pico no princípio, que não é da oitava).
    inline double estalosAMais (const std::vector<float>& y, const std::vector<float>& x, int de, int ate, double sr)
    {
        return estalos (y, de, ate, sr) - estalos (x, de, ate, sr);
    }

    // Altura em janelas de 60 ms de 5 em 5 ms (YIN a 12 kHz): 0 sem nota.
    inline std::vector<double> alturas (const std::vector<float>& y, double sr, double& passo)
    {
        auto lp = y;
        for (double q : { 0.5412, 1.3066 })
        {
            auto c = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 2500.0f, (float) q);
            juce::dsp::IIR::Filter<float> f (c);
            for (auto& v : lp)
                v = f.processSample (v);
        }
        const int fator = std::max (1, (int) std::lround (sr / 12000.0));
        const double taxa = sr / fator;
        std::vector<float> d;
        for (size_t i = 0; i < lp.size(); i += (size_t) fator)
            d.push_back (lp[i]);
        const int W = (int) (0.06 * taxa), lag = (int) (taxa / 32.0), salto = (int) (0.005 * taxa);
        passo = salto / taxa;
        std::vector<float> scratch ((size_t) lag + 4);
        std::vector<double> r;
        for (int i = 0; i + W + lag + 2 < (int) d.size(); i += salto)
        {
            float clareza = 0.0f;
            r.push_back (tuner::PitchTracker::yin (d.data() + i, W, lag, taxa, clareza, scratch.data()));
        }
        return r;
    }

    // Erro de altura da oitava (mediana em cents e % de janelas com mais de 50 cents), com o atraso
    // da voz que melhor encaixa (0 a 58 ms). 'fi': a frequência certa da entrada em cada amostra.
    struct Seguimento { double cents = 0.0, mas = 0.0; };
    inline Seguimento seguimento (const std::vector<float>& y, const std::vector<double>& fi, double razao, double sr)
    {
        double passo = 0.0;
        const auto F = alturas (y, sr, passo);
        const int W = (int) (0.06 * sr);
        Seguimento melhor { 1.0e9, 100.0 };
        for (int lagMs = 0; lagMs < 60; lagMs += 2)
        {
            const int L = (int) (lagMs * 0.001 * sr);
            std::vector<double> erros;
            for (size_t j = 20; j < F.size(); ++j)
            {
                const int i0 = (int) std::lround ((double) j * passo * sr) - L;
                if (i0 < 0 || i0 + W >= (int) fi.size())
                    continue;
                double soma = 0.0;
                for (int i = i0; i < i0 + W; i += 16)
                    soma += fi[(size_t) i];
                const double esperado = soma / (double) ((W + 15) / 16) * razao;
                if (esperado <= 0.0)
                    continue;
                erros.push_back (F[j] > 0.0 ? std::abs (1200.0 * std::log2 (F[j] / esperado)) : 1200.0);
            }
            if (erros.empty())
                continue;
            const double c = mediana (erros);
            if (c < melhor.cents)
            {
                int mas = 0;
                for (double e : erros)
                    mas += e > 50.0 ? 1 : 0;
                melhor = { c, 100.0 * mas / (double) erros.size() };
            }
        }
        return melhor;
    }

    inline double rmsDb (const std::vector<float>& y, int de, int ate)
    {
        double s = 0.0;
        for (int i = de; i < ate; ++i)
            s += (double) y[(size_t) i] * y[(size_t) i];
        return dBp (s / std::max (1, ate - de));
    }

    // --- A tabela ---

    // Um objetivo: o valor tem de ficar abaixo (ou acima, se 'minimo') do limite. 'exigido': conta
    // como teste; senão só se imprime, com «falta» se não chegar.
    struct Objetivo { double limite = 0.0; bool minimo = false; bool exigido = false; };
    using ObjetivoDe = std::function<std::optional<Objetivo> (const juce::String& medida, int indiceModo)>;

    struct Tabela
    {
        std::vector<Modo> modos;
        ObjetivoDe objetivo;
        int faltas = 0;

        void linha (const std::string& texto, const std::vector<double>& valores, const char* formato = "%7.1f")
        {
            const auto medida = juce::String::fromUTF8 (texto.c_str());
            juce::String s ("      " + medida.paddedRight (' ', 54));
            for (size_t i = 0; i < valores.size(); ++i)
            {
                char t[32];
                std::snprintf (t, sizeof (t), formato, valores[i]);
                s << t;
                if (objetivo)
                    if (const auto o = objetivo (medida, (int) i))
                    {
                        const bool ok = o->minimo ? valores[i] >= o->limite : valores[i] <= o->limite;
                        s << (ok ? " " : (o->exigido ? "!" : "*"));
                        if (! ok)
                            ++faltas;
                        if (o->exigido)
                            verificaSilencioso (ok, medida + " (" + modos[i].nome + ")");
                    }
                    else
                        s << " ";
                else
                    s << " ";
            }
            std::printf ("%s\n", s.toRawUTF8());
        }

        std::vector<juce::String> falhados;
        void verificaSilencioso (bool ok, const juce::String& d) { if (! ok) falhados.push_back (d); }
    };

    // Corre todas as medidas nos modos dados. Devolve a lista das que falharam um objetivo exigido.
    inline std::vector<juce::String> mede (double sr, int bloco, const std::vector<Modo>& modos, ObjetivoDe objetivo,
                                           const juce::File& di = {})
    {
        Tabela t { modos, objetivo };
        juce::String cab ("      " + juce::String ("Medida").paddedRight (' ', 54));
        for (const auto& m : modos)
            cab << m.nome.substring (0, 7).paddedLeft (' ', 7) << " ";
        std::printf ("%s\n", cab.toRawUTF8());
        auto porModo = [&] (std::function<double (const Modo&)> f)
        {
            std::vector<double> v;
            for (const auto& m : modos)
                v.push_back (f (m));
            return v;
        };

        // 1. Ataque (ms até -6 dB do estável) e recaída (dB).
        const double notas[] = { 82.41, 110.0, 196.0, 329.6, 659.3 };
        for (int voz = 0; voz < 2; ++voz)
            for (int forma = 0; forma < 2; ++forma)
            {
                std::vector<double> pior (modos.size(), 0.0), recai (modos.size(), 0.0);
                for (double f : notas)
                {
                    const auto s = forma == 0 ? seno (sr, f, 0.6) : dedilhada (sr, { f }, 0.6);
                    for (size_t i = 0; i < modos.size(); ++i)
                    {
                        const auto a = ataque (corre (sr, bloco, modos[i], voz == 0 ? Voz::abaixo : Voz::acima, s.x), s.inicio, sr);
                        pior[i] = std::max (pior[i], a.ms);
                        recai[i] = std::min (recai[i], a.recai);
                    }
                }
                const std::string nome = std::string (voz == 0 ? "-1" : "+1") + (forma == 0 ? " seno" : " dente de serra");
                t.linha (std::string ("Ataque ") + nome + ", pior nota (ms)", pior);
                t.linha (std::string ("Recaída ") + nome + ", pior (dB)", recai);
            }

        // 2. Pureza em nota solta (pior das cinco notas).
        for (int voz = 0; voz < 2; ++voz)
        {
            std::vector<double> pior (modos.size(), -200.0);
            for (double f : notas)
            {
                const auto s = dedilhada (sr, { f }, 1.6);
                for (size_t i = 0; i < modos.size(); ++i)
                    pior[i] = std::max (pior[i], impureza (corre (sr, bloco, modos[i], voz == 0 ? Voz::abaixo : Voz::acima, s.x), s.inicio, sr,
                                                           { voz == 0 ? 0.5 * f : 2.0 * f }));
            }
            t.linha (std::string ("Impureza ") + (voz == 0 ? "-1" : "+1") + " nota solta, pior (dB)", pior);
        }

        // 4. Mistura com o direto: 20 notas de Mi2 a Ré#3 com fases aleatórias (semente fixa). Quanto
        // muda a fundamental (e o 2f) do direto à saída, com os níveis por omissão.
        {
            const double peso = fx::Octaver::octaveWeight;
            const double dir = 0.8, oit = 0.6;
            const double g = 1.0 / std::sqrt (dir * dir + peso * peso * oit * oit);
            for (int voz = 0; voz < 2; ++voz)
            {
                std::vector<double> minimo (modos.size(), 99.0), maximo (modos.size(), -99.0);
                std::mt19937 rng (1234);
                for (int n = 0; n < 20; ++n)
                {
                    const double f = 82.41 * std::pow (2.0, n / 12.0);
                    const auto s = dedilhada (sr, { f }, 1.2, 0.3, 0.3, 0.4, &rng);
                    const int de = s.inicio + (int) (0.3 * sr), ate = s.inicio + (int) (0.9 * sr);
                    for (size_t i = 0; i < modos.size(); ++i)
                    {
                        const auto y = corre (sr, bloco, modos[i], voz == 0 ? Voz::abaixoMistura : Voz::acimaMistura, s.x);
                        for (double fq : { f, 2.0 * f })
                        {
                            const double r = dB (std::abs (componente (y, de, ate, sr, fq)) / (g * dir * std::abs (componente (s.x, de, ate, sr, fq))));
                            minimo[i] = std::min (minimo[i], r);
                            maximo[i] = std::max (maximo[i], r);
                        }
                    }
                }
                const std::string v (voz == 0 ? "-1: f e 2f" : "+1: f e 2f");
                t.linha (std::string ("Mistura ") + v + " do direto, o mínimo (dB)", minimo);
                t.linha (std::string ("Mistura ") + v + " do direto, o máximo (dB)", maximo);
            }
        }

        // 5. Corpo: fração da energia da -1 abaixo de 1,2 x a nota mais grave.
        {
            struct Caso { const char* nome; std::vector<double> notas; };
            const Caso casos[] = { { "Mi2", { 82.41 } }, { "Lá2", { 110.0 } }, { "Sol3", { 196.0 } } };
            for (const auto& c : casos)
            {
                const auto s = dedilhada (sr, c.notas, 1.2);
                t.linha (std::string ("Corpo -1 ") + c.nome + " (% abaixo de 1,2 f0)",
                         porModo ([&] (const Modo& m) { return 100.0 * fracaoAbaixo (corre (sr, bloco, m, Voz::abaixo, s.x),
                                                                                       s.inicio + (int) (0.2 * sr), s.inicio + (int) (1.0 * sr), sr, 1.2 * c.notas[0]); }));
            }
            if (di.existsAsFile())
            {
                juce::AudioFormatManager formatos;
                formatos.registerBasicFormats();
                if (std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (di)); leitor != nullptr && leitor->sampleRate == sr)
                {
                    juce::AudioBuffer<float> b (1, (int) leitor->lengthInSamples);
                    leitor->read (&b, 0, b.getNumSamples(), 0, true, false);
                    std::vector<float> x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
                    const int de = (int) (2.25 * sr), ate = std::min ((int) x.size(), (int) (3.2 * sr));
                    if (ate > de)
                    {
                        t.linha ("Corpo -1 DI, acorde de Sol (% abaixo de 90 Hz)",
                                 porModo ([&] (const Modo& m) { return 100.0 * fracaoAbaixo (corre (sr, bloco, m, Voz::abaixo, x), de, ate, sr, 90.0); }));
                        t.linha ("Corpo -1 DI, acorde de Sol (% abaixo de 118 Hz)",
                                 porModo ([&] (const Modo& m) { return 100.0 * fracaoAbaixo (corre (sr, bloco, m, Voz::abaixo, x), de, ate, sr, 1.2 * 98.0); }));
                    }
                }
            }
        }

        // 6. Seguimento: vibrato, bend e legato.
        {
            struct Caso { const char* nome; std::function<double (double)> f; };
            const double legato[] = { 82.41, 98.0, 110.0, 130.81, 110.0, 98.0, 82.41, 146.83 };
            const Caso casos[] = {
                { "vibrato Sol3 ±40 c a 6 Hz", [] (double tt) { return 196.0 * std::pow (2.0, (40.0 / 1200.0) * std::sin (juce::MathConstants<double>::twoPi * 6.0 * tt)); } },
                { "bend Sol3 → Lá3 em 150 ms", [] (double tt) { return 196.0 * std::pow (2.0, juce::jlimit (0.0, 1.0, (tt - 0.5) / 0.15) * 2.0 / 12.0); } },
                { "legato, 8 notas de 180 ms", [legato] (double tt) { return legato[std::min (7, (int) (tt / 0.18))]; } },
            };
            for (const auto& c : casos)
            {
                // A frequência de cada amostra e a guitarra (15 harmónicos, sem silêncio antes).
                const int n = (int) (1.6 * sr);
                std::vector<double> fi ((size_t) n);
                for (int i = 0; i < n; ++i)
                    fi[(size_t) i] = c.f ((double) i / sr);
                auto s = dedilhada (sr, { 1.0 }, 1.6, 0.0, 0.0, 0.4, nullptr, 15, c.f);
                for (int voz = 0; voz < 2; ++voz)
                {
                    std::vector<double> cents, mas;
                    for (const auto& m : modos)
                    {
                        const auto r = seguimento (corre (sr, bloco, m, voz == 0 ? Voz::abaixo : Voz::acima, s.x), fi, voz == 0 ? 0.5 : 2.0, sr);
                        cents.push_back (r.cents);
                        mas.push_back (r.mas);
                    }
                    const std::string v (voz == 0 ? "-1 " : "+1 ");
                    t.linha (std::string ("Seguimento ") + v + c.nome + " (cents)", cents);
                    t.linha (std::string ("Seguimento ") + v + c.nome + " (% más)", mas);
                }
            }
        }

        // 7. Estalos (agudos acima de 3 kHz): notas soltas e legato.
        for (int voz = 0; voz < 2; ++voz)
        {
            std::vector<double> pior (modos.size(), -200.0);
            for (double f : { 82.41, 196.0, 329.6 })
            {
                const auto s = dedilhada (sr, { f }, 1.2);
                for (size_t i = 0; i < modos.size(); ++i)
                    pior[i] = std::max (pior[i], estalosAMais (corre (sr, bloco, modos[i], voz == 0 ? Voz::abaixo : Voz::acima, s.x), s.x,
                                                               s.inicio + (int) (0.05 * sr), s.inicio + (int) (1.1 * sr), sr));
            }
            t.linha (std::string ("Estalos ") + (voz == 0 ? "-1" : "+1") + ", notas (dB a mais do que a guitarra)", pior);
        }
        {
            const double legato[] = { 82.41, 98.0, 110.0, 130.81, 110.0, 98.0, 82.41, 146.83 };
            auto s = dedilhada (sr, { 1.0 }, 1.6, 0.0, 0.0, 0.4, nullptr, 15, [legato] (double tt) { return legato[std::min (7, (int) (tt / 0.18))]; });
            for (int voz = 0; voz < 2; ++voz)
                t.linha (std::string ("Estalos ") + (voz == 0 ? "-1" : "+1") + ", legato (dB a mais do que a guitarra)",
                         porModo ([&] (const Modo& m) { return estalosAMais (corre (sr, bloco, m, voz == 0 ? Voz::abaixo : Voz::acima, s.x), s.x, (int) (0.1 * sr), (int) (1.5 * sr), sr); }));
        }

        // 8. Ruído a -80 dBFS (sem guitarra) e nota a morrer (de -20 a -60 dBFS em 2 s).
        {
            std::mt19937 rng (7);
            std::normal_distribution<float> ruido (0.0f, 1.0e-4f);
            std::vector<float> x ((size_t) sr);
            for (auto& v : x)
                v = ruido (rng);
            for (int voz = 0; voz < 2; ++voz)
                t.linha (std::string ("Ruído -80 dBFS: a ") + (voz == 0 ? "-1" : "+1") + " sai a (dBFS)",
                         porModo ([&] (const Modo& m) { return rmsDb (corre (sr, bloco, m, voz == 0 ? Voz::abaixo : Voz::acima, x), (int) (0.2 * sr), (int) x.size()); }));

            // Nota a morrer: Lá2, de -20 a -60 dBFS; janelas com a oitava a mais de 600 cents.
            auto s = dedilhada (sr, { 110.0 }, 2.2, 0.0, 0.0, 0.1, nullptr, 10);
            for (size_t i = 0; i < s.x.size(); ++i)
                s.x[i] *= (float) std::exp (-std::log (10.0) * (double) i / sr);   // -20 dB/s a mais
            std::vector<double> trocas;
            for (const auto& m : modos)
            {
                const auto y = corre (sr, bloco, m, Voz::abaixo, s.x);
                double passo = 0.0;
                const auto F = alturas (y, sr, passo);
                int mas = 0, contadas = 0;
                for (size_t j = 20; j < F.size(); ++j)
                {
                    if (F[j] <= 0.0)
                        continue;   // sem nota: o detetor desistiu (não é um salto de oitava)
                    ++contadas;
                    mas += std::abs (1200.0 * std::log2 (F[j] / 55.0)) > 600.0 ? 1 : 0;
                }
                trocas.push_back (contadas > 0 ? 100.0 * mas / contadas : 0.0);
            }
            t.linha ("Nota a morrer -1: janelas fora da oitava (%)", trocas);
        }

        // 9. CPU: as duas oitavas e o direto, 10 s de notas.
        {
            std::vector<float> x;
            const std::vector<std::vector<double>> frase = { { 82.41 }, { 146.83 }, { 110.0 }, { 329.63 } };
            for (int r = 0; r < 4; ++r)
                for (const auto& a : frase)
                {
                    const auto s = dedilhada (sr, a, 0.625, 1.0, 0.0);
                    x.insert (x.end(), s.x.begin(), s.x.end());
                }
            std::vector<double> cpu;
            for (const auto& m : modos)
            {
                auto copia = x;
                const auto t0 = std::chrono::steady_clock::now();
                copia = corre (sr, bloco, m, Voz::mistura, copia);
                const double seg = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                cpu.push_back (100.0 * seg / ((double) x.size() / sr));
            }
            t.linha ("CPU, -1 e +1 com o direto (% de um núcleo)", cpu, "%7.2f");
        }

        std::printf ("      (* não chega ao objetivo; ! falha um objetivo exigido)\n");
        return t.falhados;
    }
}
