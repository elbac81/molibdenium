#pragma once

// Duas ferramentas para correr à mão (não entram nos testes normais; só as contas têm testes
// pequenos, em testaComparaAmp):
//
//   BactoneTeste --compara-nam modelo.nam --canal clean|crunch|lead [--ir ir.wav] [--ir-nativo ir.wav]
//                [--ganho-nam dB] [--botoes drive=6,graves=4,...] [--afinar] [--saida pasta]
//     Mede um modelo NAM e um canal do amp nativo com os mesmos sinais sintéticos (resposta de
//     frequência em terços de oitava, harmónicos, compressão, ataque), escreve um relatório em
//     markdown com as diferenças e uma distância (dB; menor é melhor) e, com --afinar, procura os
//     botões do canal que mais aproximam o nativo do NAM (só diz os valores, não muda nada).
//
//   BactoneTeste --escuta [--saida pasta] [--di ficheiro.wav] [--nam modelo.nam] [--ir ir.wav]
//                [--botoes drive=6,...] [--ganho-nam dB]
//     Grava frases fixas (acordes, power chords abafados, notas agudas com vibrato, uma frase de
//     lead, um ataque forte) pela guitarra sintética e por cada canal do amp nativo, todas ao
//     mesmo volume, para comparar versões de ouvido. Ver docs/dsp/06-comparar-e-escutar.md.
//
// Só usa a API pública do amp nativo (ampnativo::Amp) e do NamModel: continua a servir quando o
// circuito mudar. Inclui-se no Teste.cpp depois de 'verifica' e de 'gravaWav'.

#include "../Source/AmpNativo.h"
#include "../Source/NamModel.h"
#include "GuitarraSintetica.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <complex>
#include <functional>

namespace comparaAmp
{
    using Vec = std::vector<float>;
    using AN = ampnativo::Amp;
    constexpr double taxa = 48000.0;
    constexpr int bloco = 256;
    static const char* const nomesCanais[] = { "clean", "crunch", "lead" };

    // Os textos com acentos passam a juce::String sempre por aqui (o construtor de const char* não é UTF-8).
    inline juce::String U (const char* t) { return juce::String::fromUTF8 (t); }

    inline int canalDoNome (const juce::String& s)
    {
        for (int c = 0; c < AN::numCanais; ++c)
            if (s.equalsIgnoreCase (nomesCanais[c]))
                return c;
        return -1;
    }

    // --- Contas ---

    // A amplitude de uma sinusoide a 'hz' em x[0..n) (Goertzel). Com um número inteiro de ciclos
    // na janela é exata.
    inline double amplitude (const float* x, int n, double hz, double sr)
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double s0 = x[i] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const double p = juce::jmax (0.0, s1 * s1 + s2 * s2 - c * s1 * s2);
        return 2.0 * std::sqrt (p) / juce::jmax (1, n);
    }

    // Quantas amostras dão um número inteiro de ciclos de 'hz', sem passar de 'maxN'.
    inline int ciclosInteiros (double hz, double sr, int maxN)
    {
        const int ciclos = juce::jmax (1, (int) std::floor (maxN * hz / sr));
        return juce::jmin (maxN, (int) std::lround (ciclos * sr / hz));
    }

    inline double db (double g) { return 20.0 * std::log10 (juce::jmax (1.0e-10, g)); }

    inline double rms (const float* x, int n)
    {
        double s = 0.0;
        for (int i = 0; i < n; ++i)
            s += (double) x[i] * x[i];
        return std::sqrt (s / juce::jmax (1, n));
    }

    // Os centros das bandas de terço de oitava (nominais, IEC 61260) de 40 Hz a 12,5 kHz.
    inline const std::vector<double>& bandas()
    {
        static const std::vector<double> b { 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800,
                                             1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500 };
        return b;
    }

    static const double harmHz[] = { 110.0, 220.0, 440.0 };
    static const double harmNiveis[] = { -30.0, -18.0, -6.0 };
    constexpr int numHarm = 4;   // do 2.º ao 5.º
    constexpr double nivelResposta = -40.0;   // dBFS (pico) do "pequeno sinal"
    constexpr double nivelRef = -20.0;        // onde se alinham as curvas de compressão (um dos niveisComp)
    constexpr double pisoHarm = -80.0;        // dBc: abaixo disto conta como "nada"
    constexpr double pisoEnv = -60.0;         // dB abaixo do pico da envolvente
    constexpr double passoEnvMs = 10.0;
    constexpr double duracaoEnvMs = 1500.0;
    inline std::vector<double> niveisComp()
    {
        std::vector<double> v;
        for (double l = -50.0; l <= 0.01; l += 5.0)
            v.push_back (l);
        return v;
    }

    // Convolução (FFT, sobreposição e soma), do comprimento de x: para pôr uma IR à saída.
    inline Vec convolve (const Vec& x, const Vec& h)
    {
        if (h.empty() || x.empty())
            return x;
        const int m = (int) h.size();
        int ordem = 10;
        while ((1 << ordem) < 2 * m)
            ++ordem;
        const int nfft = 1 << ordem, passo = nfft - m + 1;
        juce::dsp::FFT fft (ordem);
        using C = std::complex<float>;
        std::vector<C> H ((size_t) nfft), tmp ((size_t) nfft), X ((size_t) nfft);
        // Cada FFT escala à sua maneira: mede-se com um impulso.
        std::fill (tmp.begin(), tmp.end(), C (1.0f, 0.0f));
        fft.perform (tmp.data(), X.data(), true);
        const float escala = 1.0f / X[0].real();
        std::fill (tmp.begin(), tmp.end(), C());
        for (int i = 0; i < m; ++i)
            tmp[(size_t) i] = C (h[(size_t) i], 0.0f);
        fft.perform (tmp.data(), H.data(), false);
        Vec y (x.size(), 0.0f);
        for (size_t ini = 0; ini < x.size(); ini += (size_t) passo)
        {
            std::fill (tmp.begin(), tmp.end(), C());
            const size_t n = juce::jmin ((size_t) passo, x.size() - ini);
            for (size_t i = 0; i < n; ++i)
                tmp[i] = C (x[ini + i], 0.0f);
            fft.perform (tmp.data(), X.data(), false);
            for (int k = 0; k < nfft; ++k)
                X[(size_t) k] *= H[(size_t) k];
            fft.perform (X.data(), tmp.data(), true);
            for (int i = 0; i < nfft && ini + (size_t) i < y.size(); ++i)
                y[ini + (size_t) i] += tmp[(size_t) i].real() * escala;
        }
        return y;
    }

    // Nelder-Mead (simplex), determinístico, dentro de [lo, hi] em cada coordenada (o resultado e
    // cada avaliação ficam dentro da caixa). Devolve o melhor ponto; 'avaliacoes' conta.
    inline std::vector<double> nelderMead (const std::function<double (const std::vector<double>&)>& f,
                                           std::vector<double> x0, double passo, double lo, double hi,
                                           int maxAval, double& melhorValor, int& avaliacoes)
    {
        const size_t d = x0.size();
        auto prende = [&] (std::vector<double> v) { for (auto& e : v) e = juce::jlimit (lo, hi, e); return v; };
        // Fora da caixa avalia-se na borda e soma-se uma penalização: o simplex não se achata contra a borda.
        auto avalia = [&] (const std::vector<double>& v)
        {
            ++avaliacoes;
            double fora = 0.0;
            for (auto e : v)
                fora += std::pow (juce::jmax (0.0, lo - e) + juce::jmax (0.0, e - hi), 2.0);
            return f (prende (v)) + 10.0 * fora;
        };
        std::vector<std::vector<double>> p { prende (x0) };
        for (size_t i = 0; i < d; ++i)
        {
            auto v = p[0];
            v[i] += (v[i] + passo <= hi ? passo : -passo);
            p.push_back (v);
        }
        std::vector<double> fv;
        for (auto& v : p)
            fv.push_back (avalia (v));
        while (avaliacoes < maxAval)
        {
            std::vector<size_t> ordem (p.size());
            std::iota (ordem.begin(), ordem.end(), (size_t) 0);
            std::stable_sort (ordem.begin(), ordem.end(), [&] (size_t a, size_t b) { return fv[a] < fv[b]; });
            std::vector<std::vector<double>> p2;
            std::vector<double> f2;
            for (auto i : ordem) { p2.push_back (p[i]); f2.push_back (fv[i]); }
            p = p2; fv = f2;
            if (fv.back() - fv.front() < 1.0e-4)
            {
                double tam = 0.0;
                for (size_t i = 1; i < p.size(); ++i)
                    for (size_t k = 0; k < d; ++k)
                        tam = juce::jmax (tam, std::abs (p[i][k] - p[0][k]));
                if (tam < 0.02)
                    break;
            }
            std::vector<double> c (d, 0.0);
            for (size_t i = 0; i < d; ++i)
                for (size_t k = 0; k < d; ++k)
                    c[k] += p[i][k] / (double) d;
            auto ponto = [&] (double t) { std::vector<double> v (d); for (size_t k = 0; k < d; ++k) v[k] = c[k] + t * (p[d][k] - c[k]); return v; };
            const auto r = ponto (-1.0);
            const double fr = avalia (r);
            if (fr < fv[0])
            {
                const auto e = ponto (-2.0);
                const double fe = avalia (e);
                if (fe < fr) { p[d] = e; fv[d] = fe; } else { p[d] = r; fv[d] = fr; }
            }
            else if (fr < fv[d - 1])
            {
                p[d] = r; fv[d] = fr;
            }
            else
            {
                const auto k = fr < fv[d] ? ponto (-0.5) : ponto (0.5);
                const double fk = avalia (k);
                if (fk < juce::jmin (fr, fv[d])) { p[d] = k; fv[d] = fk; }
                else
                {
                    // Encolhe tudo para o melhor.
                    for (size_t i = 1; i <= d; ++i)
                    {
                        for (size_t q = 0; q < d; ++q)
                            p[i][q] = p[0][q] + 0.5 * (p[i][q] - p[0][q]);
                        fv[i] = avalia (p[i]);
                    }
                }
            }
        }
        size_t melhor = 0;
        for (size_t i = 1; i < p.size(); ++i)
            if (fv[i] < fv[melhor]) melhor = i;
        melhorValor = fv[melhor];
        return prende (p[melhor]);
    }

    // --- Os sinais de medida ---

    struct Janela { int ini = 0, n = 0; double hz = 0.0, nivel = 0.0; };

    // Um só sinal com todos os segmentos (separados por silêncio), e as janelas onde se mede cada um.
    struct Bateria
    {
        Vec x;
        std::vector<Janela> resposta, harm, comp;   // harm: [frequência][nível]; comp: pelos niveisComp()
        int ataqueIni = 0, ataqueN = 0;
    };

    inline void juntaSilencio (Vec& x, double segundos) { x.insert (x.end(), (size_t) (segundos * taxa), 0.0f); }

    // Um seno com rampas de 5 ms; devolve a janela de medida (a parte final, inteira em ciclos).
    inline Janela juntaSeno (Vec& x, double hz, double nivelDb, double segundos, double medeSegundos)
    {
        const float a = (float) juce::Decibels::decibelsToGain (nivelDb);
        const int n = (int) (segundos * taxa), rampa = (int) (0.005 * taxa), ini = (int) x.size();
        for (int i = 0; i < n; ++i)
        {
            const float g = juce::jmin (1.0f, (float) juce::jmin (i, n - 1 - i) / (float) rampa);
            x.push_back (g * a * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / taxa));
        }
        Janela j;
        j.hz = hz;
        j.nivel = nivelDb;
        j.n = ciclosInteiros (hz, taxa, (int) (medeSegundos * taxa));
        j.ini = ini + n - rampa - j.n;
        return j;
    }

    // "Cordas e captador", como a guitarra sintética: passa-baixo a 300 Hz e picos a 'picoDb'.
    inline void cordasECaptador (Vec& x, double picoDb)
    {
        const float a = (float) std::exp (-juce::MathConstants<double>::twoPi * 300.0 / taxa);
        float y = 0.0f, pico = 1.0e-9f;
        for (auto& v : x)
        {
            y = (1.0f - a) * v + a * y;
            v = y;
            pico = juce::jmax (pico, std::abs (y));
        }
        const float g = (float) juce::Decibels::decibelsToGain (picoDb) / pico;
        for (auto& v : x)
            v *= g;
    }

    inline Vec doBuffer (const juce::AudioBuffer<float>& b)
    {
        return Vec (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    }

    inline Bateria fazBateria()
    {
        Bateria b;
        juntaSilencio (b.x, 0.3);
        for (double hz : bandas())
        {
            b.resposta.push_back (juntaSeno (b.x, hz, nivelResposta, 0.15, 0.08));
            juntaSilencio (b.x, 0.03);
        }
        juntaSilencio (b.x, 0.2);
        for (double hz : harmHz)
            for (double nivel : harmNiveis)
            {
                b.harm.push_back (juntaSeno (b.x, hz, nivel, 0.4, 0.2));
                juntaSilencio (b.x, 0.15);
            }
        for (double nivel : niveisComp())
        {
            b.comp.push_back (juntaSeno (b.x, 220.0, nivel, 0.3, 0.15));
            juntaSilencio (b.x, 0.1);
        }
        juntaSilencio (b.x, 0.3);
        // Uma nota (Lá 110 Hz) dedilhada, com os picos a -6 dBFS, como a guitarra sintética.
        juce::AudioBuffer<float> nota (1, (int) (2.0 * taxa));
        nota.clear();
        juce::Random rng (4321);
        sintetica::dedilha (nota, taxa, 0.0, 110.0, 2.0, 0.2f, 0.0f, rng);
        auto v = doBuffer (nota);
        cordasECaptador (v, -6.0);
        b.ataqueIni = (int) b.x.size();
        b.ataqueN = (int) v.size();
        b.x.insert (b.x.end(), v.begin(), v.end());
        juntaSilencio (b.x, 0.3);
        return b;
    }

    // --- As medidas ---

    struct Medidas
    {
        std::vector<double> resposta;   // dB (ganho da fundamental) por banda
        std::vector<double> harm;       // dBc, [frequência][nível][2.º..5.º]
        std::vector<double> comp;       // dB à saída (RMS) por nível de entrada
        std::vector<double> env;        // dB abaixo do pico, de 10 em 10 ms
        double thd (int f, int l) const
        {
            double s = 0.0;
            for (int k = 0; k < numHarm; ++k)
                s += std::pow (10.0, harm[(size_t) ((f * 3 + l) * numHarm + k)] / 10.0);
            return 10.0 * std::log10 (juce::jmax (1.0e-12, s));
        }
        double compEm (double nivel) const
        {
            const auto n = niveisComp();
            for (size_t i = 0; i < n.size(); ++i)
                if (std::abs (n[i] - nivel) < 0.01) return comp[i];
            return 0.0;
        }
    };

    inline Medidas mede (const Bateria& b, const Vec& y)
    {
        Medidas m;
        for (const auto& j : b.resposta)
            m.resposta.push_back (db (amplitude (y.data() + j.ini, j.n, j.hz, taxa) / juce::Decibels::decibelsToGain (j.nivel)));
        for (const auto& j : b.harm)
        {
            const double f = amplitude (y.data() + j.ini, j.n, j.hz, taxa);
            for (int k = 2; k <= numHarm + 1; ++k)
                m.harm.push_back (juce::jmax (pisoHarm, db (amplitude (y.data() + j.ini, j.n, k * j.hz, taxa) / juce::jmax (1.0e-10, f))));
        }
        for (const auto& j : b.comp)
            m.comp.push_back (db (rms (y.data() + j.ini, j.n)));
        const int passo = (int) (passoEnvMs * 0.001 * taxa);
        std::vector<double> e;
        for (int i = 0; i + passo <= b.ataqueN && i < (int) (duracaoEnvMs * 0.001 * taxa); i += passo)
            e.push_back (db (rms (y.data() + b.ataqueIni + i, passo)));
        const double pico = e.empty() ? 0.0 : *std::max_element (e.begin(), e.end());
        for (auto v : e)
            m.env.push_back (juce::jmax (pisoEnv, v - pico));
        return m;
    }

    struct Distancia
    {
        double resposta = 0.0, harm = 0.0, comp = 0.0, env = 0.0, total = 0.0;
        double master = 0.0;   // dB a juntar ao Master do nativo para soar ao volume do NAM
    };

    inline double rmsDif (const std::vector<double>& d)
    {
        double s = 0.0;
        for (auto v : d) s += v * v;
        return std::sqrt (s / juce::jmax ((size_t) 1, d.size()));
    }

    // Pesos da distância total (dB): a forma da resposta e a compressão contam inteiras, os
    // harmónicos (muito variáveis, dBc) e a envolvente a metade.
    constexpr double pesoResposta = 1.0, pesoHarm = 0.5, pesoComp = 1.0, pesoEnv = 0.5;

    // a = a referência (o NAM), b = o nativo. Tudo sem o volume: o Master acerta-o à parte.
    inline Distancia distancia (const Medidas& a, const Medidas& b)
    {
        Distancia d;
        std::vector<double> dif;
        double media = 0.0;
        for (size_t i = 0; i < a.resposta.size(); ++i) media += (b.resposta[i] - a.resposta[i]) / (double) a.resposta.size();
        for (size_t i = 0; i < a.resposta.size(); ++i) dif.push_back (b.resposta[i] - a.resposta[i] - media);
        d.resposta = rmsDif (dif);
        dif.clear();
        for (size_t i = 0; i < a.harm.size(); ++i) dif.push_back (b.harm[i] - a.harm[i]);
        d.harm = rmsDif (dif);
        d.master = a.compEm (nivelRef) - b.compEm (nivelRef);
        dif.clear();
        for (size_t i = 0; i < a.comp.size(); ++i) dif.push_back (b.comp[i] + d.master - a.comp[i]);
        d.comp = rmsDif (dif);
        dif.clear();
        for (size_t i = 0; i < juce::jmin (a.env.size(), b.env.size()); ++i) dif.push_back (b.env[i] - a.env[i]);
        d.env = rmsDif (dif);
        d.total = (pesoResposta * d.resposta + pesoHarm * d.harm + pesoComp * d.comp + pesoEnv * d.env)
                / (pesoResposta + pesoHarm + pesoComp + pesoEnv);
        return d;
    }

    // --- Os sistemas a medir ---

    // Corre um amp nativo pelo sinal todo, em blocos, e tira a latência (a saída fica alinhada).
    inline Vec corre (AN& amp, const Vec& x, const AN::Botoes& b, bool leve = false)
    {
        amp.reset();
        const int lat = amp.getLatency (leve);
        Vec y = x;
        y.insert (y.end(), (size_t) lat, 0.0f);
        for (size_t pos = 0; pos < y.size(); pos += (size_t) bloco)
            amp.process (y.data() + pos, (int) juce::jmin ((size_t) bloco, y.size() - pos), b, leve);
        y.erase (y.begin(), y.begin() + lat);
        return y;
    }

    inline Vec correNam (NamModel& m, const Vec& x, double ganhoDb)
    {
        const int lat = m.getLatencySamples();
        const float g = (float) juce::Decibels::decibelsToGain (ganhoDb);
        Vec y ((size_t) x.size() + (size_t) lat, 0.0f);
        for (size_t i = 0; i < x.size(); ++i)
            y[i] = x[i] * g;
        for (size_t pos = 0; pos < y.size(); pos += (size_t) bloco)
            m.process (y.data() + pos, (int) juce::jmin ((size_t) bloco, y.size() - pos));
        y.erase (y.begin(), y.begin() + lat);
        return y;
    }

    // Lê o 1.º canal de um WAV (ou outro formato que o JUCE leia), passado a 48 kHz.
    inline bool leAudio (const juce::File& f, Vec& out, juce::String& erro)
    {
        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (f));
        if (leitor == nullptr)
        {
            erro = U ("Não deu para ler ") + f.getFullPathName();
            return false;
        }
        juce::AudioBuffer<float> b ((int) leitor->numChannels, (int) leitor->lengthInSamples);
        leitor->read (&b, 0, b.getNumSamples(), 0, true, true);
        Vec v = doBuffer (b);
        if (std::abs (leitor->sampleRate - taxa) > 0.5)
        {
            const double razao = leitor->sampleRate / taxa;
            Vec r ((size_t) ((double) v.size() / razao), 0.0f);
            juce::LagrangeInterpolator li;
            v.insert (v.end(), 8, 0.0f);
            li.process (razao, v.data(), r.data(), (int) r.size());
            v = r;
        }
        out = v;
        return true;
    }

    // Uma IR com energia 1 (o volume não interessa: as medidas são relativas e as escutas normalizadas).
    inline bool leIr (const juce::File& f, Vec& ir, juce::String& erro)
    {
        if (! leAudio (f, ir, erro))
            return false;
        double e = 0.0;
        for (auto v : ir) e += (double) v * v;
        if (e <= 0.0)
        {
            erro = U ("A IR está em silêncio: ") + f.getFullPathName();
            return false;
        }
        for (auto& v : ir) v = (float) (v / std::sqrt (e));
        return true;
    }

    // Os nomes dos botões, pela ordem de 'paraVetor'.
    static const char* const nomesBotoes[] = { "drive", "graves", "medios", "agudos", "presenca", "ressonancia", "potencia" };
    static const char* const titulosBotoes[] = { "Drive", "Graves", "Médios", "Agudos", "Presença", "Ressonância", "Potência" };
    constexpr int numBotoes = 7;

    inline std::vector<double> paraVetor (const AN::Botoes& b)
    {
        return { b.drive, b.graves, b.medios, b.agudos, b.presenca, b.ressonancia, b.potencia };
    }
    inline AN::Botoes doVetor (const std::vector<double>& v)
    {
        AN::Botoes b;
        b.drive = (float) v[0]; b.graves = (float) v[1]; b.medios = (float) v[2]; b.agudos = (float) v[3];
        b.presenca = (float) v[4]; b.ressonancia = (float) v[5]; b.potencia = (float) v[6];
        return b;
    }

    // "drive=6,graves=4" (também "bass", "mid", "treble", "presence", "depth", "power").
    inline bool leBotoes (const juce::String& texto, AN::Botoes& b, juce::String& erro)
    {
        static const char* const ingles[] = { "gain", "bass", "mid", "treble", "presence", "depth", "power" };
        auto v = paraVetor (b);
        for (const auto& par : juce::StringArray::fromTokens (texto, ",", {}))
        {
            const auto nome = par.upToFirstOccurrenceOf ("=", false, false).trim();
            const auto valor = par.fromFirstOccurrenceOf ("=", false, false).trim();
            int i = -1;
            for (int k = 0; k < numBotoes; ++k)
                if (nome.equalsIgnoreCase (nomesBotoes[k]) || nome.equalsIgnoreCase (ingles[k])) i = k;
            if (i < 0 || valor.isEmpty())
            {
                erro = U ("Botão desconhecido: ") + par + " (drive, graves, medios, agudos, presenca, ressonancia, potencia)";
                return false;
            }
            v[(size_t) i] = juce::jlimit (0.0, 10.0, valor.getDoubleValue());
        }
        b = doVetor (v);
        return true;
    }

    inline juce::String botoesTexto (const AN::Botoes& b)
    {
        juce::String s;
        const auto v = paraVetor (b);
        for (int k = 0; k < numBotoes; ++k)
            s << (k > 0 ? ", " : "") << titulosBotoes[k] << " " << juce::String (v[(size_t) k], 1);
        return s;
    }

    inline juce::String botoesLinha (const AN::Botoes& b)
    {
        juce::String s;
        const auto v = paraVetor (b);
        for (int k = 0; k < numBotoes; ++k)
            s << (k > 0 ? "," : "") << nomesBotoes[k] << "=" << juce::String (v[(size_t) k], 1);
        return s;
    }

    // --- O relatório ---

    inline juce::String f1 (double v) { return juce::String (v, 1); }
    inline juce::String sinal1 (double v) { return (v >= 0.05 ? "+" : "") + juce::String (v, 1); }

    inline juce::String relatorio (const juce::String& titulo, const Medidas& nam, const Medidas& nat,
                                   const Distancia& d, const juce::String& cabecalho)
    {
        juce::String s;
        s << "## " << titulo << "\n\n" << cabecalho << "\n";
        s << "| | Distância (dB) |\n| --- | ---: |\n";
        s << "| Resposta de frequência (forma) | " << f1 (d.resposta) << " |\n";
        s << "| Harmónicos 2.º-5.º (dBc) | " << f1 (d.harm) << " |\n";
        s << "| Compressão (alinhada a " << (int) nivelRef << " dBFS) | " << f1 (d.comp) << " |\n";
        s << "| Envolvente do ataque | " << f1 (d.env) << " |\n";
        s << "| **Total** (pesos " << f1 (pesoResposta) << "/" << f1 (pesoHarm) << "/" << f1 (pesoComp) << "/" << f1 (pesoEnv)
          << ") | **" << juce::String (d.total, 2) << "** |\n\n";
        s << "Volume: para soar como o NAM, o Master do nativo " << (d.master >= 0 ? "sobe " : "desce ")
          << f1 (std::abs (d.master)) << " dB (medido com um seno de 220 Hz a " << (int) nivelRef << " dBFS).\n\n";

        // Resposta: normalizada à média de cada uma.
        double ma = 0.0, mb = 0.0;
        for (size_t i = 0; i < nam.resposta.size(); ++i) { ma += nam.resposta[i]; mb += nat.resposta[i]; }
        ma /= (double) nam.resposta.size(); mb /= (double) nat.resposta.size();
        s << "### Resposta de frequência (senos a " << (int) nivelResposta << " dBFS, dB em relação à média de cada um)\n\n";
        s << "| Hz | NAM | Nativo | Dif. |\n| ---: | ---: | ---: | ---: |\n";
        for (size_t i = 0; i < bandas().size(); ++i)
        {
            const double a = nam.resposta[i] - ma, b = nat.resposta[i] - mb;
            s << "| " << (int) bandas()[i] << " | " << sinal1 (a) << " | " << sinal1 (b) << " | " << sinal1 (b - a) << " |\n";
        }
        s << "\nGanho médio (pequeno sinal): NAM " << sinal1 (ma) << " dB, nativo " << sinal1 (mb) << " dB.\n\n";

        s << "### Harmónicos (dBc; " << (int) pisoHarm << " = nada)\n\n";
        s << "| Seno | Nível | NAM H2 / H3 / H4 / H5 | Nativo H2 / H3 / H4 / H5 | THD NAM | THD nativo |\n";
        s << "| ---: | ---: | --- | --- | ---: | ---: |\n";
        for (int f = 0; f < 3; ++f)
            for (int l = 0; l < 3; ++l)
            {
                auto hs = [&] (const Medidas& m)
                {
                    juce::String t;
                    for (int k = 0; k < numHarm; ++k)
                        t << (k > 0 ? " / " : "") << (int) std::lround (m.harm[(size_t) ((f * 3 + l) * numHarm + k)]);
                    return t;
                };
                s << "| " << (int) harmHz[f] << " Hz | " << (int) harmNiveis[l] << " dBFS | " << hs (nam) << " | " << hs (nat)
                  << " | " << f1 (nam.thd (f, l)) << " | " << f1 (nat.thd (f, l)) << " |\n";
            }

        s << "\n### Compressão (seno de 220 Hz; saída em dB, o nativo já com o Master acertado)\n\n";
        s << "| Entrada (dBFS) | NAM | Nativo | Dif. | Inclinação NAM | Inclinação nativo |\n| ---: | ---: | ---: | ---: | ---: | ---: |\n";
        const auto niveis = niveisComp();
        for (size_t i = 0; i < niveis.size(); ++i)
        {
            const double a = nam.comp[i], b = nat.comp[i] + d.master;
            juce::String ia = "", ib = "";
            if (i > 0)
            {
                const double passo = niveis[i] - niveis[i - 1];
                ia = juce::String ((nam.comp[i] - nam.comp[i - 1]) / passo, 2);
                ib = juce::String ((nat.comp[i] - nat.comp[i - 1]) / passo, 2);
            }
            s << "| " << (int) niveis[i] << " | " << f1 (a) << " | " << f1 (b) << " | " << sinal1 (b - a) << " | " << ia << " | " << ib << " |\n";
        }
        s << "\nInclinação 1 = sem compressão; 0 = o nível de saída já não sobe.\n\n";

        s << "### Ataque (uma nota de 110 Hz dedilhada, picos a -6 dBFS; dB abaixo do pico, janelas de 10 ms)\n\n";
        s << "| ms | NAM | Nativo | Dif. |\n| ---: | ---: | ---: | ---: |\n";
        for (int ms : { 0, 10, 20, 50, 100, 200, 300, 500, 750, 1000, 1490 })
        {
            const size_t i = (size_t) (ms / passoEnvMs);
            if (i < nam.env.size() && i < nat.env.size())
                s << "| " << ms << " | " << f1 (nam.env[i]) << " | " << f1 (nat.env[i]) << " | " << sinal1 (nat.env[i] - nam.env[i]) << " |\n";
        }
        s << "\n";
        return s;
    }

    // --- --compara-nam ---

    inline juce::String valorDe (int argc, char** argv, const char* opcao)
    {
        for (int a = 1; a + 1 < argc; ++a)
            if (juce::String (argv[a]) == opcao)
                return juce::String::fromUTF8 (argv[a + 1]);
        return {};
    }
    inline bool temOpcao (int argc, char** argv, const char* opcao)
    {
        for (int a = 1; a < argc; ++a)
            if (juce::String (argv[a]) == opcao)
                return true;
        return false;
    }
    inline juce::File ficheiroDe (const juce::String& s)
    {
        return juce::File::getCurrentWorkingDirectory().getChildFile (s);
    }

    inline int comparaNam (int argc, char** argv)
    {
        const auto cwd = juce::File::getCurrentWorkingDirectory();
        const auto ficheiroNam = ficheiroDe (valorDe (argc, argv, "--compara-nam"));
        const int canal = canalDoNome (valorDe (argc, argv, "--canal"));
        if (canal < 0)
        {
            std::printf ("Falta --canal clean|crunch|lead\n");
            return 2;
        }
        juce::String erro;
        auto modelo = NamModel::load (ficheiroNam, taxa, bloco, erro);
        if (modelo == nullptr)
        {
            std::printf ("Não deu para abrir o modelo %s: %s\n", ficheiroNam.getFullPathName().toRawUTF8(), erro.toRawUTF8());
            return 1;
        }
        Vec irAmbos, irNativo;
        if (valorDe (argc, argv, "--ir").isNotEmpty() && ! leIr (ficheiroDe (valorDe (argc, argv, "--ir")), irAmbos, erro))
            { std::printf ("%s\n", erro.toRawUTF8()); return 1; }
        if (valorDe (argc, argv, "--ir-nativo").isNotEmpty() && ! leIr (ficheiroDe (valorDe (argc, argv, "--ir-nativo")), irNativo, erro))
            { std::printf ("%s\n", erro.toRawUTF8()); return 1; }
        if (! irAmbos.empty() && irNativo.empty())
            irNativo = irAmbos;
        AN::Botoes inicio;
        if (valorDe (argc, argv, "--botoes").isNotEmpty() && ! leBotoes (valorDe (argc, argv, "--botoes"), inicio, erro))
            { std::printf ("%s\n", erro.toRawUTF8()); return 2; }
        const double ganhoNam = valorDe (argc, argv, "--ganho-nam").getDoubleValue();
        const auto saida = valorDe (argc, argv, "--saida").isNotEmpty() ? ficheiroDe (valorDe (argc, argv, "--saida")) : cwd;
        saida.createDirectory();

        std::printf ("A medir %s (NAM) e o canal %s do amp nativo...\n", ficheiroNam.getFileName().toRawUTF8(), nomesCanais[canal]);
        const auto bat = fazBateria();
        auto yNam = correNam (*modelo, bat.x, ganhoNam);
        if (! irAmbos.empty())
            yNam = convolve (yNam, irAmbos);
        const auto mNam = mede (bat, yNam);

        AN amp (canal);
        amp.prepare (taxa, bloco);
        int avaliacoes = 0;
        auto medeNativo = [&] (const AN::Botoes& b)
        {
            ++avaliacoes;
            auto y = corre (amp, bat.x, b);
            if (! irNativo.empty())
                y = convolve (y, irNativo);
            return mede (bat, y);
        };
        const auto mInicio = medeNativo (inicio);
        const auto dInicio = distancia (mNam, mInicio);
        std::printf ("Distância com %s: %.2f dB\n", botoesTexto (inicio).toRawUTF8(), dInicio.total);

        juce::String cab;
        cab << "- Modelo NAM: `" << ficheiroNam.getFileName() << "` (entrada com " << sinal1 (ganhoNam) << " dB"
            << (modelo->isResampling() ? ", reamostrado para 48 kHz" : "") << ")\n";
        cab << "- Amp nativo: canal " << nomesCanais[canal] << ", 4x\n";
        cab << "- IR: " << (irAmbos.empty() ? (irNativo.empty() ? juce::String ("nenhuma") : U ("só no nativo (`") + valorDe (argc, argv, "--ir-nativo") + "`)")
                                            : "nos dois (`" + valorDe (argc, argv, "--ir") + "`)") << "\n";

        juce::String md;
        md << "# Comparação: " << ficheiroNam.getFileNameWithoutExtension() << " vs amp nativo (" << nomesCanais[canal] << ")\n\n";
        md << "Feito pelo `BactoneTeste --compara-nam` (Tonedraw " << JucePlugin_VersionString << ") a "
           << juce::Time::getCurrentTime().formatted ("%d/%m/%Y %H:%M") << ". As distâncias são em dB (menor é melhor; "
           << "0 = iguais nestas medidas). Ver docs/dsp/06-comparar-e-escutar.md.\n\n";
        md << relatorio (U ("Com os botões dados: ") + botoesTexto (inicio), mNam, mInicio, dInicio, cab + U ("- Botões: ") + botoesTexto (inicio) + "\n");

        if (temOpcao (argc, argv, "--afinar"))
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            auto custo = [&] (const std::vector<double>& v) { return distancia (mNam, medeNativo (doVetor (v))).total; };
            // 1) O Drive primeiro (o que mais muda), de 0 a 10, com o resto como veio.
            auto melhor = paraVetor (inicio);
            double melhorCusto = dInicio.total;
            for (int dv = 0; dv <= 10; ++dv)
            {
                auto v = paraVetor (inicio);
                v[0] = dv;
                const double c = custo (v);
                std::printf ("  Drive %2d: %.2f\n", dv, c);
                if (c < melhorCusto) { melhorCusto = c; melhor = v; }
            }
            // 2) Nelder-Mead nos sete botões, a partir do melhor.
            int nm = 0;
            double valor = 0.0;
            const auto achado = nelderMead ([&] (const std::vector<double>& v)
                                            {
                                                const double c = custo (v);
                                                if (c < melhorCusto - 0.01)
                                                {
                                                    melhorCusto = c;
                                                    std::printf ("  %.2f  %s\n", c, botoesTexto (doVetor (v)).toRawUTF8());
                                                }
                                                return c;
                                            },
                                            melhor, 2.0, 0.0, 10.0, 220, valor, nm);
            if (valor <= custo (melhor))
                melhor = achado;
            const auto bMelhor = doVetor (melhor);
            const auto mMelhor = medeNativo (bMelhor);
            const auto dMelhor = distancia (mNam, mMelhor);
            const double seg = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
            std::printf ("Melhor (%d avaliações, %.0f s): %.2f dB com %s; Master %+.1f dB\n", avaliacoes, seg, dMelhor.total,
                         botoesTexto (bMelhor).toRawUTF8(), dMelhor.master);
            md << relatorio ("Afinado: " + botoesTexto (bMelhor), mNam, mMelhor, dMelhor,
                             cab + U ("- Procura: o Drive de 0 a 10 e depois Nelder-Mead nos sete botões (") + juce::String (avaliacoes)
                                 + U (" avaliações, ") + juce::String ((int) std::lround (seg)) + U (" s). Distância de ") + juce::String (dInicio.total, 2)
                                 + " para " + juce::String (dMelhor.total, 2) + " dB.\n"
                                 + "- Para repetir: `--botoes " + botoesLinha (bMelhor) + "`\n");
        }

        const auto relat = saida.getChildFile ("comparacao-" + ficheiroNam.getFileNameWithoutExtension() + "-" + nomesCanais[canal] + ".md");
        const bool ok = relat.replaceWithText (md, false, false, "\n");
        std::printf ("%s %s\n", ok ? "Relatório em" : "Não deu para gravar", relat.getFullPathName().toRawUTF8());
        return ok ? 0 : 1;
    }

    // --- As frases de escuta ---

    // Uma corda com a afinação a mexer (vibrato e bend): Karplus-Strong como o da guitarra
    // sintética, mas com o atraso lido por interpolação linear e a variar com o tempo.
    // t60: o tempo que a nota leva a cair 60 dB (0 = como a guitarra sintética, que nas agudas é curto).
    struct Mexe { double bendCents = 0.0, bendIni = 0.0, bendDur = 0.1, vibCents = 0.0, vibHz = 5.5, vibIni = 0.0, t60 = 0.0; };

    inline void cordaMexida (Vec& out, double inicio, double hz, double duracao, float amplitude, const Mexe& mx, juce::Random& rng)
    {
        const double atrasoMax = taxa / (hz * 0.85);
        const int n = (int) atrasoMax + 4;
        std::vector<float> linha ((size_t) n, 0.0f);
        const int excit = (int) (taxa / hz);
        float lp = 0.0f, media = 0.0f, pico = 1.0e-6f;
        for (int i = 0; i < excit; ++i)
        {
            lp += 0.55f * ((rng.nextFloat() * 2.0f - 1.0f) - lp);
            linha[(size_t) i] = lp;
            media += lp / (float) excit;
        }
        for (int i = 0; i < excit; ++i) { linha[(size_t) i] -= media; pico = juce::jmax (pico, std::abs (linha[(size_t) i])); }
        for (int i = 0; i < excit; ++i) linha[(size_t) i] *= amplitude / pico;
        const double t60 = mx.t60 > 0.0 ? mx.t60 : juce::jlimit (0.4, 4.0, 3.5 * std::pow (110.0 / hz, 0.5));
        const int i0 = (int) (inicio * taxa), total = (int) (duracao * taxa);
        int escrita = excit % n;
        float anterior = 0.0f;
        for (int k = 0; k < total && i0 + k < (int) out.size(); ++k)
        {
            const double t = k / taxa;
            double cents = mx.bendCents * juce::jlimit (0.0, 1.0, (t - mx.bendIni) / mx.bendDur);
            if (t > mx.vibIni)
                cents += mx.vibCents * juce::jmin (1.0, (t - mx.vibIni) / 0.3)
                       * std::sin (juce::MathConstants<double>::twoPi * mx.vibHz * (t - mx.vibIni));
            const double hzAgora = hz * std::pow (2.0, cents / 1200.0);
            const double atraso = taxa / hzAgora;
            const float rho = (float) std::pow (10.0, -3.0 / (t60 * hzAgora));
            double pos = escrita - atraso;
            while (pos < 0.0) pos += n;
            const int a = (int) pos;
            const float fr = (float) (pos - a);
            const float x = (1.0f - fr) * linha[(size_t) (a % n)] + fr * linha[(size_t) ((a + 1) % n)];
            const float y = rho * (0.85f * x + 0.15f * anterior);   // menos perda por volta do que a sintética: o t60 manda
            anterior = x;
            linha[(size_t) escrita] = y;
            escrita = (escrita + 1) % n;
            out[(size_t) (i0 + k)] += x;
        }
    }

    // Uma corda sem mexer: a da guitarra sintética.
    inline void corda (Vec& out, double inicio, double hz, double duracao, float amplitude, float abafar, juce::Random& rng)
    {
        juce::AudioBuffer<float> b (1, (int) out.size());
        b.clear();
        sintetica::dedilha (b, taxa, inicio, hz, duracao, amplitude, abafar, rng);
        const auto* d = b.getReadPointer (0);
        for (size_t i = 0; i < out.size(); ++i)
            out[i] += d[i];
    }

    inline void acorde (Vec& out, double inicio, std::initializer_list<int> notas, double duracao, float amp, float abafar, juce::Random& rng,
                        double entreCordas = 0.012)
    {
        int i = 0;
        for (int nota : notas)
            corda (out, inicio + entreCordas * i++, sintetica::hzDe (nota), duracao, amp, abafar, rng);
    }

    struct Frase { const char* nome; const char* descricao; Vec x; };

    // As cinco frases, sempre iguais (sementes fixas). Picos a -6 dBFS (o ataque forte a -3).
    inline std::vector<Frase> frasesEscuta()
    {
        std::vector<Frase> v;
        {
            Vec x ((size_t) (10.0 * taxa), 0.0f);
            juce::Random rng (101);
            acorde (x, 0.05, { 40, 47, 52, 56, 59, 64 }, 1.9, 0.13f, 0.0f, rng, 0.015);   // Mi
            acorde (x, 1.6, { 45, 52, 57, 61, 64 }, 1.9, 0.13f, 0.0f, rng, 0.015);        // Lá
            acorde (x, 3.2, { 50, 57, 62, 66 }, 1.9, 0.13f, 0.0f, rng, 0.015);            // Ré
            acorde (x, 4.8, { 43, 47, 50, 55, 59, 67 }, 1.9, 0.13f, 0.0f, rng, 0.015);    // Sol
            acorde (x, 6.4, { 48, 52, 55, 60, 64 }, 1.9, 0.13f, 0.0f, rng, 0.015);        // Dó
            acorde (x, 8.0, { 40, 47, 52, 56, 59, 64 }, 2.0, 0.13f, 0.0f, rng, 0.015);    // Mi a soar
            cordasECaptador (x, -6.0);
            v.push_back ({ "acordes-abertos", "Acordes abertos (Mi, Lá, Ré, Sol, Dó, Mi) tocados para baixo: a limpeza com "
                                              "várias notas ao mesmo tempo (intermodulação), o brilho e o corpo.", x });
        }
        {
            Vec x ((size_t) (7.0 * taxa), 0.0f);
            juce::Random rng (202);
            const double colcheia = 60.0 / 140.0 / 2.0;
            double t = 0.05;
            for (int i = 0; i < 8; ++i, t += colcheia) acorde (x, t, { 40, 47, 52 }, colcheia * 1.1, 0.18f, 0.75f, rng, 0.004);
            for (int i = 0; i < 4; ++i, t += colcheia) acorde (x, t, { 45, 52, 57 }, colcheia * 1.1, 0.18f, 0.75f, rng, 0.004);
            for (int i = 0; i < 4; ++i, t += colcheia) acorde (x, t, { 43, 50, 55 }, colcheia * 1.1, 0.18f, 0.75f, rng, 0.004);
            for (int i = 0; i < 4; ++i, t += colcheia) acorde (x, t, { 40, 47, 52 }, colcheia * 1.1, 0.18f, 0.75f, rng, 0.004);
            acorde (x, t, { 40, 47, 52 }, 2.0, 0.2f, 0.0f, rng, 0.006);   // e um aberto a soar
            cordasECaptador (x, -6.0);
            v.push_back ({ "power-chords", "Power chords em Mi, Lá e Sol, abafados com a palma (colcheias a 140), e um aberto no fim: "
                                           "o aperto dos graves, o \"chug\", a resposta do sag e se os graves embrulham.", x });
        }
        {
            Vec x ((size_t) (8.5 * taxa), 0.0f);
            juce::Random rng (303);
            const int notas[] = { 76, 79, 81, 84, 88 };
            for (int i = 0; i < 5; ++i)
            {
                Mexe mx;
                mx.vibCents = 25.0; mx.vibHz = 5.5; mx.vibIni = 0.35; mx.t60 = 3.0;
                cordaMexida (x, 0.05 + 1.6 * i, sintetica::hzDe (notas[i]), 1.7, 0.2f, mx, rng);
            }
            cordasECaptador (x, -6.0);
            v.push_back ({ "notas-agudas-vibrato", "Notas soltas agudas (Mi5 a Mi6) com vibrato: a aspereza dos agudos, o aliasing "
                                                   "(que se ouve como notas fora do tom a mexer ao contrário do vibrato) e o sustain.", x });
        }
        {
            Vec x ((size_t) (7.5 * taxa), 0.0f);
            juce::Random rng (404);
            double t = 0.05;
            for (int nota : { 69, 72, 74, 76, 79, 81, 84 })
            {
                cordaMexida (x, t, sintetica::hzDe (nota), 0.3, 0.22f, {}, rng);
                t += 0.12;
            }
            Mexe bend;
            bend.bendCents = 200.0; bend.bendIni = 0.08; bend.bendDur = 0.15; bend.vibCents = 30.0; bend.vibIni = 0.5; bend.t60 = 3.0;
            cordaMexida (x, t, sintetica::hzDe (79), 1.4, 0.24f, bend, rng);   // Sol a subir a Lá, com vibrato
            t += 1.4;
            for (int nota : { 81, 79, 76, 74, 72 })
            {
                cordaMexida (x, t, sintetica::hzDe (nota), 0.32, 0.22f, {}, rng);
                t += 0.14;
            }
            Mexe fim;
            fim.vibCents = 30.0; fim.vibIni = 0.4; fim.t60 = 3.5;
            cordaMexida (x, t, sintetica::hzDe (69), 2.5, 0.24f, fim, rng);
            cordasECaptador (x, -6.0);
            v.push_back ({ "frase-lead", "Uma frase de lead em Lá menor pentatónico: notas rápidas a subir, um bend de um tom com "
                                         "vibrato, a descida e uma nota longa: a articulação, o sustain e a compressão.", x });
        }
        {
            Vec x ((size_t) (7.0 * taxa), 0.0f);
            juce::Random rng (505);
            acorde (x, 0.05, { 40, 47, 52, 59, 64 }, 6.9, 0.3f, 0.0f, rng, 0.008);
            cordasECaptador (x, -3.0);
            v.push_back ({ "ataque-forte", "Um acorde atacado com força (picos a -3 dBFS) a soar até morrer: o ataque (bias shift, "
                                           "\"blocking\"), como o som se abre ao decair e onde a distorção limpa.", x });
        }
        return v;
    }

    constexpr double volumeEscuta = -23.0;   // o volume (ponderação K) de todos os ficheiros

    inline juce::AudioBuffer<float> normalizado (const Vec& y, double& pico)
    {
        juce::AudioBuffer<float> b (1, (int) y.size());
        b.copyFrom (0, 0, y.data(), (int) y.size());
        const double v = sintetica::volumeK (b, 0, taxa);
        b.applyGain ((float) juce::Decibels::decibelsToGain (volumeEscuta - v));
        pico = db (b.getMagnitude (0, 0, b.getNumSamples()));
        return b;
    }

    template <typename Grava>
    inline int escuta (int argc, char** argv, Grava gravaWav)
    {
        juce::String erro;
        const auto saida = ficheiroDe (valorDe (argc, argv, "--saida").isNotEmpty() ? valorDe (argc, argv, "--saida") : juce::String ("escuta"));
        if (! saida.createDirectory())
        {
            std::printf ("Não deu para criar %s\n", saida.getFullPathName().toRawUTF8());
            return 1;
        }
        Vec ir;
        if (valorDe (argc, argv, "--ir").isNotEmpty() && ! leIr (ficheiroDe (valorDe (argc, argv, "--ir")), ir, erro))
            { std::printf ("%s\n", erro.toRawUTF8()); return 1; }
        AN::Botoes botoes;
        if (valorDe (argc, argv, "--botoes").isNotEmpty() && ! leBotoes (valorDe (argc, argv, "--botoes"), botoes, erro))
            { std::printf ("%s\n", erro.toRawUTF8()); return 2; }
        std::unique_ptr<NamModel> modelo;
        if (valorDe (argc, argv, "--nam").isNotEmpty())
        {
            modelo = NamModel::load (ficheiroDe (valorDe (argc, argv, "--nam")), taxa, bloco, erro);
            if (modelo == nullptr)
                { std::printf ("Não deu para abrir o modelo: %s\n", erro.toRawUTF8()); return 1; }
        }
        const double ganhoNam = valorDe (argc, argv, "--ganho-nam").getDoubleValue();

        std::vector<Frase> frases;
        const auto di = valorDe (argc, argv, "--di");
        if (di.isNotEmpty())
        {
            Vec x;
            if (! leAudio (ficheiroDe (di), x, erro))
                { std::printf ("%s\n", erro.toRawUTF8()); return 1; }
            frases.push_back ({ "di", "A DI dada com --di.", x });
        }
        else
            frases = frasesEscuta();

        juce::StringArray gravados;
        auto grava = [&] (const juce::String& nome, const Vec& y, bool normaliza)
        {
            double pico = 0.0;
            juce::AudioBuffer<float> b;
            if (normaliza)
                b = normalizado (y, pico);
            else
            {
                b.setSize (1, (int) y.size());
                b.copyFrom (0, 0, y.data(), (int) y.size());
                pico = db (b.getMagnitude (0, 0, b.getNumSamples()));
            }
            const auto f = saida.getChildFile (nome + ".wav");
            const bool ok = gravaWav (f, b, taxa);
            std::printf ("%s %-36s pico %6.1f dBFS%s\n", ok ? "  " : "FALHOU", f.getFileName().toRawUTF8(), pico,
                         pico > -0.1 ? "  (corta: baixe o volume ou use --ir)" : "");
            gravados.add (f.getFileName());
            return ok;
        };

        bool tudo = true;
        for (const auto& fr : frases)
        {
            if (di.isEmpty())
                tudo = grava (juce::String ("di-") + fr.nome, fr.x, false) && tudo;
            for (int c = 0; c < AN::numCanais; ++c)
            {
                AN amp (c);
                amp.prepare (taxa, bloco);
                auto y = corre (amp, fr.x, botoes);
                if (! ir.empty())
                    y = convolve (y, ir);
                tudo = grava (juce::String (nomesCanais[c]) + "-" + fr.nome, y, true) && tudo;
            }
            if (modelo != nullptr)
            {
                auto y = correNam (*modelo, fr.x, ganhoNam);
                if (! ir.empty())
                    y = convolve (y, ir);
                tudo = grava (juce::String ("nam-") + fr.nome, y, true) && tudo;
            }
        }

        juce::String leia;
        leia << "Frases de escuta do amp nativo (BactoneTeste --escuta, Tonedraw " << JucePlugin_VersionString << ", "
             << juce::Time::getCurrentTime().formatted ("%d/%m/%Y %H:%M") << ")\n\n"
             << "Todos os ficheiros: WAV 48 kHz, 24 bits, mono. Os do amp (clean-, crunch-, lead-"
             << (modelo != nullptr ? ", nam-" : "") << ") estão ao mesmo volume (" << (int) volumeEscuta
             << " dB com a ponderação K, como os LUFS): compara-se o som, não o volume.\n"
             << "Os nomes não mudam de versão para versão: guarde a pasta e compare com a da versão seguinte.\n\n"
             << "Botões do amp nativo: " << botoesTexto (botoes) << ". Master à parte (normalizado).\n"
             << "IR (coluna): " << (ir.empty() ? U ("nenhuma (só o amp; soa áspero, como um amp sem coluna)")
                                               : valorDe (argc, argv, "--ir")) << "\n";
        if (modelo != nullptr)
            leia << "Modelo NAM (nam-): " << modelo->getFile().getFileName() << ", entrada com " << sinal1 (ganhoNam) << " dB\n";
        leia << "\n";
        if (di.isEmpty())
            leia << "As frases são da guitarra sintética dos testes (Karplus-Strong, com o espectro de uma DI a sério);\n"
                 << "os di-*.wav são a entrada, para passar por outro programa.\n\n";
        for (const auto& fr : frases)
            leia << fr.nome << ": " << fr.descricao << "\n";
        leia << "\nFicheiros:\n";
        for (const auto& g : gravados)
            leia << "  " << g << "\n";
        tudo = saida.getChildFile ("LEIA-ME.txt").replaceWithText (leia, false, false, "\r\n") && tudo;
        std::printf ("%s %s\n", tudo ? "Frases gravadas em" : "Houve falhas ao gravar em", saida.getFullPathName().toRawUTF8());
        return tudo ? 0 : 1;
    }
}

// Testes das contas das ferramentas (rápidos: não correm o amp nem modelos NAM).
static void testaComparaAmp()
{
    using namespace comparaAmp;
    {
        Vec x ((size_t) taxa / 10);
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 1000.0 * (double) i / taxa + 0.4);
        const int n = ciclosInteiros (1000.0, taxa, (int) x.size());
        verifica (std::abs (db (amplitude (x.data(), n, 1000.0, taxa)) - db (0.3)) < 0.01
                      && amplitude (x.data(), n, 2000.0, taxa) < 1.0e-4,
                  "comparar amps: o Goertzel mede a amplitude de um seno e nada no 2.º harmónico");
        verifica (bandas().size() == 26 && std::abs (bandas().front() - 40.0) < 1.0e-9 && std::abs (bandas().back() - 12500.0) < 1.0e-9,
                  "comparar amps: 26 bandas de terço de oitava, de 40 Hz a 12,5 kHz");
    }
    {
        juce::Random rng (7);
        Vec x (3000), h (300);
        for (auto& v : x) v = rng.nextFloat() - 0.5f;
        for (auto& v : h) v = rng.nextFloat() - 0.5f;
        const auto y = convolve (x, h);
        double erro = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            double s = 0.0;
            for (size_t k = 0; k < h.size() && k <= i; ++k)
                s += (double) h[k] * x[i - k];
            erro = juce::jmax (erro, std::abs (s - y[i]));
        }
        verifica (y.size() == x.size() && erro < 1.0e-4, "comparar amps: a convolução pela FFT é igual à direta");
    }
    {
        double v = 0.0;
        int aval = 0;
        const auto p = nelderMead ([] (const std::vector<double>& q) { return std::pow (q[0] - 3.0, 2) + std::pow (q[1] - 7.0, 2) + std::pow (q[2] - 12.0, 2); },
                                   { 5.0, 5.0, 5.0 }, 2.0, 0.0, 10.0, 400, v, aval);
        std::printf ("      Nelder-Mead: (%.3f, %.3f, %.3f) em %d avaliações\n", p[0], p[1], p[2], aval);
        verifica (std::abs (p[0] - 3.0) < 0.05 && std::abs (p[1] - 7.0) < 0.05 && std::abs (p[2] - 10.0) < 1.0e-9 && aval <= 400,
                  "comparar amps: o Nelder-Mead acha o mínimo e não sai de 0..10");
    }
    {
        const auto bat = fazBateria();
        const auto mIgual = mede (bat, bat.x);
        bool plana = true;
        for (auto r : mIgual.resposta) plana = plana && std::abs (r) < 0.05;
        bool semHarm = true;
        for (auto hm : mIgual.harm) semHarm = semHarm && hm <= pisoHarm + 1.0;
        const double incl = (mIgual.compEm (0.0) - mIgual.compEm (-50.0)) / 50.0;
        verifica (plana && semHarm && std::abs (incl - 1.0) < 0.005 && mIgual.env.size() == 150 && mIgual.env.front() > -40.0,
                  "comparar amps: um fio dá resposta plana, sem harmónicos, inclinação 1 e a envolvente da nota");

        auto mais6 = bat.x;
        for (auto& v : mais6) v *= 2.0f;
        const auto d6 = distancia (mIgual, mede (bat, mais6));
        verifica (distancia (mIgual, mIgual).total < 1.0e-9 && d6.total < 0.01 && std::abs (d6.master + 6.02) < 0.05,
                  "comparar amps: o volume não conta na distância e vai para o Master (+6 dB → Master -6 dB)");

        auto torto = bat.x;
        for (auto& v : torto) v = std::tanh (8.0f * v) / 8.0f;
        const auto dt = distancia (mIgual, mede (bat, torto));
        std::printf ("      Comparar amps: fio vs tanh(8x)/8: resposta %.2f, harmónicos %.1f, compressão %.1f, ataque %.1f dB\n",
                     dt.resposta, dt.harm, dt.comp, dt.env);
        verifica (dt.harm > 10.0 && dt.comp > 2.0, "comparar amps: uma distorção vê-se nos harmónicos e na compressão");
    }
    {
        AN::Botoes b;
        juce::String erro;
        verifica (leBotoes ("drive=7, treble=2,potencia=12", b, erro) && std::abs (b.drive - 7.0f) < 1.0e-6f && std::abs (b.agudos - 2.0f) < 1.0e-6f && std::abs (b.potencia - 10.0f) < 1.0e-6f
                      && ! leBotoes ("volume=3", b, erro),
                  "comparar amps: --botoes lê os nomes em português e em inglês e prende a 0..10");
    }
    {
        const auto a = frasesEscuta(), b = frasesEscuta();
        bool iguais = a.size() == 5, picos = true;
        for (size_t i = 0; i < a.size() && iguais; ++i)
        {
            iguais = a[i].x == b[i].x;
            float pico = 0.0f;
            for (auto v : a[i].x) pico = juce::jmax (pico, std::abs (v));
            picos = picos && std::abs (db (pico) - (std::string (a[i].nome) == "ataque-forte" ? -3.0 : -6.0)) < 0.01;
        }
        verifica (iguais && picos, "escuta: as cinco frases saem sempre iguais, com os picos a -6 dBFS (o ataque forte a -3)");
    }
}
