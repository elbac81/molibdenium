#pragma once

// Testes do amp nativo (Source/AmpNativo.*): a dinâmica (THD com o volume da guitarra), o aliasing,
// o tone stack, o volume ao pé de um NAM, o CPU e a escolha NAM / Nativo no processador (presets
// antigos iguais, trocar sem estalar, sem reservar memória). Inclui-se no Teste.cpp (precisa de
// 'verifica', 'verificaTempo', 'liga', 'processaFrase', 'aliasingDb' e 'poeModeloNeutro');
// BactoneTeste --amp-nativo corre só estes e mostra as medidas.

#include "../Source/AmpNativo.h"
#include "../Source/NamModel.h"
#include "GuitarraSintetica.h"

namespace testeAmpNativo
{
    using Vec = std::vector<float>;
    using AN = ampnativo::Amp;
    static const char* const nomes[] = { "Clean", "Crunch", "Lead" };

    inline Vec seno (double sr, double hz, double segundos, float amp)
    {
        Vec x ((size_t) (sr * segundos));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        return x;
    }

    inline double energia (const Vec& x, size_t inicio, double hz, double sr)
    {
        const double w = juce::MathConstants<double>::twoPi * hz / sr, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (size_t i = inicio; i < x.size(); ++i)
        {
            const double s0 = x[i] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        return s1 * s1 + s2 * s2 - c * s1 * s2;
    }

    inline Vec corre (int canal, const Vec& entrada, double sr, int bloco, const AN::Botoes& b, bool leve = false, int variante = 0)
    {
        AN amp (canal, variante);
        amp.prepare (sr, bloco);
        auto x = entrada;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            amp.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), b, leve);
        return x;
    }

    inline AN::Botoes botoes (float drive)
    {
        AN::Botoes b;
        b.drive = drive;
        return b;
    }

    // THD (dB) de um seno de 220 Hz com esta amplitude (0,5 = os picos da guitarra sintética).
    inline double thdDb (int canal, double sr, int bloco, float drive, float amplitude, int variante = 0)
    {
        constexpr double hz = 220.0;
        const auto y = corre (canal, seno (sr, hz, 1.0, amplitude), sr, bloco, botoes (drive), false, variante);
        const size_t inicio = y.size() / 2;
        const double f = energia (y, inicio, hz, sr);
        double h = 0.0;
        for (int k = 2; k <= 20 && k * hz < 0.45 * sr; ++k)
            h += energia (y, inicio, k * hz, sr);
        return 10.0 * std::log10 ((h + 1.0e-30) / (f + 1.0e-30));
    }

    inline Vec fraseVec (double sr)
    {
        const auto b = sintetica::frase (sr);
        return Vec (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
    }

    inline double volumeVec (const Vec& v, double sr)
    {
        juce::AudioBuffer<float> b (1, (int) v.size());
        b.copyFrom (0, 0, v.data(), (int) v.size());
        return sintetica::volumeK (b, 0, sr);
    }

    // O volume da frase pelo amp nativo, só o amp (sem cabine).
    inline double volumeNativo (int canal, double sr, int bloco, float drive, int variante = 0)
    {
        return volumeVec (corre (canal, fraseVec (sr), sr, bloco, botoes (drive), false, variante), sr);
    }

    // O nível (dBFS, RMS) do que sai do amp sem guitarra nenhuma, com o chiado e o zumbido (v0.42);
    // com 'hz', só essa componente (dB da energia dela contra a do total).
    inline double ruidoAmp (int canal, double sr, int bloco, float drive, float chiado, float zumbido, int variante = 0,
                            bool leve = false, double hz = 0.0, bool* exato = nullptr, float* pico = nullptr)
    {
        AN::Botoes b = botoes (drive);
        b.chiado = chiado;
        b.zumbido = zumbido;
        const auto y = corre (canal, Vec ((size_t) (sr * 2.0), 0.0f), sr, bloco, b, leve, variante);
        if (exato != nullptr)
        {
            // Pico da saída sem guitarra: guarda-se em *pico (se pedido) e conta como silêncio abaixo de
            // -140 dBFS, bem abaixo do chiado mais baixo a 10 (-92 dBFS). Com o MSVC o circuito deixa restos
            // de arredondamento (o ponto de repouso nunca dá 0 exato), que não são ruído do amp.
            float p = 0.0f;
            for (float v : y)
                p = std::max (p, std::abs (v));
            if (pico != nullptr)
                *pico = std::max (*pico, p);
            *exato = p < 1.0e-7f;
        }
        const size_t inicio = y.size() / 2;
        double soma = 0.0;
        for (size_t i = inicio; i < y.size(); ++i)
            soma += (double) y[i] * y[i];
        if (hz > 0.0)
        {
            // Goertzel sem normalizar: a energia de um seno de amplitude a em N amostras é (a N / 2)^2,
            // e a soma dos quadrados é a^2 N / 2: a fração dela é 2 E / (N soma).
            const double n = (double) (y.size() - inicio);
            return 10.0 * std::log10 (2.0 * energia (y, inicio, hz, sr) / (n * soma + 1.0e-300) + 1.0e-300);
        }
        return 10.0 * std::log10 (soma / (double) (y.size() - inicio) + 1.0e-300);
    }

    // A resposta com pouco sinal (Drive a 4), do amp todo: o nível a 'hz' contra o de 1 kHz (dB).
    inline double respostaAmp (int canal, double sr, int bloco, double hz, int variante)
    {
        auto nivel = [&] (double f)
        {
            const auto y = corre (canal, seno (sr, f, 0.6, 0.002f), sr, bloco, botoes (4.0f), false, variante);
            return 10.0 * std::log10 (energia (y, y.size() / 2, f, sr) + 1.0e-30);
        };
        return nivel (hz) - nivel (1000.0);
    }

    // O volume da frase por um modelo NAM dos exemplos, com o Drive a 4 (-2,4 dB à entrada, como no processador).
    inline double volumeNam (const char* ficheiro, double sr, int bloco)
    {
        juce::String erro;
        auto m = NamModel::load (juce::File (juce::String (BACTONE_NAM_EXEMPLOS) + "/" + ficheiro), sr, bloco, erro);
        if (m == nullptr)
            return -200.0;
        auto x = fraseVec (sr);
        const float g = juce::Decibels::decibelsToGain (-2.4f);
        for (auto& v : x)
            v *= g;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            m->process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos));
        return volumeVec (x, sr);
    }

    inline double usPorBlocoNativo (int canal, double sr, int bloco, bool leve, int variante = 0)
    {
        const auto fr = fraseVec (sr);
        AN amp (canal, variante);
        amp.prepare (sr, bloco);
        const auto b = botoes (6.0f);
        auto x = fr;
        for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco)
            amp.process (x.data() + i, bloco, b, leve);
        x = fr;
        const auto inicio = juce::Time::getHighResolutionTicks();
        int blocos = 0;
        for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco, ++blocos)
            amp.process (x.data() + i, bloco, b, leve);
        return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6;
    }

    inline double usPorBlocoNam (const char* ficheiro, double sr, int bloco)
    {
        juce::String erro;
        auto m = NamModel::load (juce::File (juce::String (BACTONE_NAM_EXEMPLOS) + "/" + ficheiro), sr, bloco, erro);
        if (m == nullptr)
            return -1.0;
        const auto fr = fraseVec (sr);
        auto x = fr;
        for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco)
            m->process (x.data() + i, bloco);
        x = fr;
        const auto inicio = juce::Time::getHighResolutionTicks();
        int blocos = 0;
        for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco, ++blocos)
            m->process (x.data() + i, bloco);
        return juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio) / blocos * 1.0e6;
    }

    // Aliasing do amp sozinho: um seno agudo; o que sai fora dos harmónicos, contra o total (dB).
    inline double aliasingNativo (int canal, double sr, double hz, float drive, bool leve, int variante = 0, double ateHz = 0.0)
    {
        constexpr int ordem = 15, n = 1 << ordem;
        const int aquecer = (int) sr / 2;
        AN::Botoes b = botoes (drive);
        const auto y = corre (canal, seno (sr, hz, (aquecer + n) / sr + 0.01, 0.3f), sr, 512, b, leve, variante);
        std::vector<float> dados ((size_t) n * 2, 0.0f);
        for (int i = 0; i < n; ++i)
        {
            const float janela = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1));
            dados[(size_t) i] = y[(size_t) (aquecer + i)] * janela;
        }
        juce::dsp::FFT fft (ordem);
        fft.performFrequencyOnlyForwardTransform (dados.data());
        const double binHz = sr / n;
        double total = 0.0, fora = 0.0;
        for (int k = (int) (20.0 / binHz); k < n / 2; ++k)
        {
            const double f = k * binHz, e = (double) dados[(size_t) k] * dados[(size_t) k];
            total += e;
            if (std::abs (f - std::round (f / hz) * hz) > 40 * binHz && (ateHz <= 0.0 || f < ateHz))
                fora += e;
        }
        if (std::getenv ("TD_PICOS") != nullptr)
        {
            std::vector<std::pair<double, double>> p;
            for (int k = 2 + (int) (20.0 / binHz); k < n / 2 - 1; ++k)
            {
                const double f = k * binHz, e = (double) dados[(size_t) k] * dados[(size_t) k];
                if (std::abs (f - std::round (f / hz) * hz) > 40 * binHz && e > dados[(size_t) k - 1] * dados[(size_t) k - 1] && e > dados[(size_t) k + 1] * dados[(size_t) k + 1])
                    p.push_back ({ e, f });
            }
            std::sort (p.rbegin(), p.rend());
            for (size_t i = 0; i < juce::jmin ((size_t) 10, p.size()); ++i)
                std::printf ("   pico %8.1f Hz %6.1f dB\n", p[i].second, 10.0 * std::log10 (p[i].first / total));
        }
        return 10.0 * std::log10 (juce::jmax (1.0e-30, fora / juce::jmax (1.0e-30, total)));
    }

    // Só o andar de potência (AN::soPotencia): 1 = o sinal que satura as válvulas.
    inline Vec correPotencia (int canal, const Vec& entrada, double sr, int bloco, const AN::Botoes& b)
    {
        AN amp (canal);
        amp.soPotencia (true);
        amp.prepare (sr, bloco);
        auto x = entrada;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            amp.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), b, false);
        return x;
    }

    // O nível (dB) do harmónico 'harm' de um seno 'hz' com esta amplitude, à saída do andar de potência.
    inline double nivelPotencia (int canal, double sr, int bloco, double hz, float amplitude, const AN::Botoes& b, int harm = 1)
    {
        const auto y = correPotencia (canal, seno (sr, hz, 1.0, amplitude), sr, bloco, b);
        return 10.0 * std::log10 (energia (y, y.size() / 2, harm * hz, sr) + 1.0e-30);
    }

    inline AN::Botoes botoesPotencia (float presenca, float ressonancia)
    {
        AN::Botoes b;
        b.presenca = presenca;
        b.ressonancia = ressonancia;
        return b;
    }

    // A resposta do andar de potência com pouco sinal (dB, contra 1 kHz com os botões a meio).
    inline double respostaPotencia (int canal, double sr, int bloco, double hz, float presenca, float ressonancia)
    {
        const AN::Botoes meio;
        return nivelPotencia (canal, sr, bloco, hz, 0.05f, botoesPotencia (presenca, ressonancia))
             - nivelPotencia (canal, sr, bloco, 1000.0, 0.05f, meio);
    }

    // O harmónico 'harm' contra a fundamental (dB), à saída do andar de potência, botões a meio.
    inline double harmonicoPotencia (int canal, double sr, int bloco, double hz, float amplitude, int harm)
    {
        const AN::Botoes meio;
        return nivelPotencia (canal, sr, bloco, hz, amplitude, meio, harm) - nivelPotencia (canal, sr, bloco, hz, amplitude, meio);
    }

    // Um ataque forte e depois o volume da guitarra a -20 dB (um Lá de 220 Hz): o deslocamento do bias
    // de um andar (a média do acoplamento num ciclo, V) no fim do ataque e 50 ms depois, o nível
    // (dB) 5 ms depois contra o fim (o buraco do blocking) e a diferença de nível entre o forte e o
    // fraco (com sustain, pouca).
    struct Recuperacao { double desvio = 0.0, desvio50 = 0.0, buraco = 0.0, forteFraco = 0.0; };
    inline Recuperacao recuperacao (int canal, double sr, float drive, int andar)
    {
        constexpr int bloco = 16;
        constexpr double hz = 220.0, forte = 0.3, total = 0.7;
        AN amp (canal);
        amp.prepare (sr, bloco);
        const auto b = botoes (drive);
        const int porCiclo = juce::roundToInt (sr / hz / bloco);
        std::vector<float> x (bloco), y;
        std::vector<double> medias;
        double soma = 0.0;
        int n = 0;
        for (int blk = 0; blk < (int) (total * sr / bloco); ++blk)
        {
            for (int i = 0; i < bloco; ++i)
            {
                const double t = (blk * bloco + i) / sr;
                x[(size_t) i] = (t < forte ? 0.5f : 0.05f) * (float) std::sin (juce::MathConstants<double>::twoPi * hz * t);
            }
            amp.process (x.data(), bloco, b, false);
            y.insert (y.end(), x.begin(), x.end());
            soma += amp.acoplamento (andar);
            if (++n == porCiclo)
            {
                medias.push_back (soma / n);
                soma = 0.0;
                n = 0;
            }
        }
        auto nivel = [&] (double de, double ms)
        {
            double e = 0.0;
            const size_t a = (size_t) (de * sr), m = (size_t) (ms * 0.001 * sr);
            for (size_t i = a; i < a + m; ++i)
                e += (double) y[i] * y[i];
            return 10.0 * std::log10 (e / (double) m + 1.0e-30);
        };
        const double janela = porCiclo * bloco / sr;
        Recuperacao r;
        r.desvio = medias[(size_t) (forte / janela) - 1];
        r.desvio50 = medias[(size_t) ((forte + 0.05) / janela)];
        const double fim = nivel (total - 0.1, 100.0);
        r.buraco = nivel (forte + 0.005, 10.0) - fim;
        r.forteFraco = nivel (forte - 0.1, 100.0) - fim;
        return r;
    }

    // Os agudos com pouco sinal (-60 dBFS, tudo linear): o nível a 'hz' contra o de 200 Hz (dB).
    inline double agudosDb (int canal, double sr, int bloco, float drive, double hz, int variante = 0)
    {
        auto nivel = [&] (double f)
        {
            const auto y = corre (canal, seno (sr, f, 0.6, 0.001f), sr, bloco, botoes (drive), false, variante);
            return 10.0 * std::log10 (energia (y, y.size() / 2, f, sr) + 1.0e-30);
        };
        return nivel (hz) - nivel (200.0);
    }

    // --- v0.45: o amp mais perto de um a sério (BactoneTeste --amp-real mostra as medidas) ---

    // Corre o amp com uma preparação à escolha (o tipo de potência e o retificador vêm nos botões).
    inline Vec correCom (int canal, int variante, const Vec& entrada, double sr, int bloco, const AN::Botoes& b, bool leve,
                         const std::function<void (AN&)>& antes)
    {
        AN amp (canal, variante);
        if (antes != nullptr)
            antes (amp);
        amp.prepare (sr, bloco);
        auto x = entrada;
        for (size_t pos = 0; pos < x.size(); pos += (size_t) bloco)
            amp.process (x.data() + pos, (int) juce::jmin ((size_t) bloco, x.size() - pos), b, leve);
        return x;
    }

    // O harmónico 'k' de um seno de 220 Hz contra a fundamental (dB), e o THD (k = 0).
    inline double harmonico (const Vec& y, double sr, double hz, int k)
    {
        const size_t inicio = y.size() / 2;
        const double f = energia (y, inicio, hz, sr);
        double h = 0.0;
        if (k == 0)
            for (int j = 2; j <= 20 && j * hz < 0.45 * sr; ++j)
                h += energia (y, inicio, j * hz, sr);
        else
            h = energia (y, inicio, k * hz, sr);
        return 10.0 * std::log10 ((h + 1.0e-30) / (f + 1.0e-30));
    }

    inline double rmsDb (const Vec& y, double de, double ate, double sr)
    {
        double e = 0.0;
        const size_t a = (size_t) (de * sr), b = juce::jmin (y.size(), (size_t) (ate * sr));
        for (size_t i = a; i < b; ++i)
            e += (double) y[i] * y[i];
        return 10.0 * std::log10 (e / (double) juce::jmax ((size_t) 1, b - a) + 1.0e-30);
    }

    // Uma nota de guitarra (a corda sintética, com o captador da frase), com o pico a 'pico'.
    inline Vec nota (double sr, int midi, float pico)
    {
        juce::AudioBuffer<float> b (1, (int) (sr * 1.2));
        b.clear();
        juce::Random rng (77);
        sintetica::dedilha (b, sr, 0.02, sintetica::hzDe (midi), 1.1, 0.3f, 0.0f, rng);
        const float a = (float) std::exp (-juce::MathConstants<double>::twoPi * 300.0 / sr);
        float y = 0.0f, mx = 1.0e-6f;
        auto* d = b.getWritePointer (0);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            y = (1.0f - a) * d[i] + a * y;
            d[i] = y;
            mx = juce::jmax (mx, std::abs (y));
        }
        Vec v ((size_t) b.getNumSamples());
        for (size_t i = 0; i < v.size(); ++i)
            v[i] = d[i] * pico / mx;
        return v;
    }

    // O toque: a mesma nota palhetada fraca (-14 dB) e forte (picos a -6 dBFS). A diferença de nível à
    // saída (dB, os primeiros 400 ms) e quanto a forte deixa de ser a fraca mais alta (dB: o resto
    // depois de tirar a melhor cópia da fraca, contra a forte; mais alto = mais harmónicos ao tocar forte).
    struct Toque { double nivel = 0.0, harmonicos = 0.0; };
    inline Toque toque (int canal, int variante, double sr, int bloco, float drive, const AN::Botoes* base = nullptr)
    {
        Toque t;
        int notas = 0;
        for (int midi : { 45, 52, 64 })
        {
            AN::Botoes b = base != nullptr ? *base : AN::Botoes();
            b.drive = drive;
            const auto forte = correCom (canal, variante, nota (sr, midi, 0.5f), sr, bloco, b, false, nullptr);
            const auto fraca = correCom (canal, variante, nota (sr, midi, 0.5f * (float) juce::Decibels::decibelsToGain (-14.0)), sr, bloco, b, false, nullptr);
            const size_t a = (size_t) (0.02 * sr), z = (size_t) (0.42 * sr);
            double ef = 0.0, ew = 0.0, efw = 0.0;
            for (size_t i = a; i < z; ++i)
            {
                ef += (double) forte[i] * forte[i];
                ew += (double) fraca[i] * fraca[i];
                efw += (double) forte[i] * fraca[i];
            }
            const double g = efw / (ew + 1.0e-30);
            double resto = 0.0;
            for (size_t i = a; i < z; ++i)
                resto += juce::square ((double) forte[i] - g * fraca[i]);
            t.nivel += 10.0 * std::log10 ((ef + 1.0e-30) / (ew + 1.0e-30));
            t.harmonicos += 10.0 * std::log10 ((resto + 1.0e-30) / (ef + 1.0e-30));
            ++notas;
        }
        t.nivel /= notas;
        t.harmonicos /= notas;
        return t;
    }

    // O retificador: um Lá forte 300 ms e depois fraco. O nível 3 ms depois do ataque contra o fim do
    // forte (o ataque: com menos, mais macio), o fim do forte (dB) e a recuperação: o nível do fraco
    // 30 ms depois de parar o forte contra o do fim (com menos, recupera mais devagar).
    struct Sag { double ataque = 0.0, forte = 0.0, recupera = 0.0; };
    // Agora com duas notas fortes (300 ms, 60 ms de pausa, 300 ms): o ataque (os primeiros 10 ms, dB), o
    // fim da primeira (dB) e o ataque da segunda contra o da primeira (com menos, ainda não recuperou).
    inline Sag sagDe (int canal, int variante, double sr, int bloco, int retif, float drive)
    {
        Vec x ((size_t) (sr * 1.2));
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            x[i] = ((t >= 0.1 && t < 0.4) || (t >= 0.46 && t < 0.76) ? 0.5f : 0.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * t);
        }
        AN::Botoes b = botoes (drive);
        b.retificador = retif;
        const auto y = correCom (canal, variante, x, sr, bloco, b, false, nullptr);
        Sag s;
        s.forte = rmsDb (y, 0.35, 0.4, sr);
        s.ataque = rmsDb (y, 0.1, 0.11, sr);
        s.recupera = rmsDb (y, 0.46, 0.47, sr) - s.ataque;
        return s;
    }

    inline void mostraReal (double sr, int bloco)
    {
        const char* vn[] = { "A", "B" };
        std::printf ("Níveis à saída do amp (frase; para a coluna): pico, RMS, pico abaixo de 95 Hz (1 polo), a maior potência média de 1,5 s (dBFS), D4 / D10 / D10 com Potência 10:\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                std::printf ("  %-6s %s", nomes[c], vn[v]);
                for (int caso = 0; caso < 3; ++caso)
                {
                    AN::Botoes b = botoes (caso == 0 ? 4.0f : 10.0f);
                    if (caso == 2)
                        b.potencia = 10.0f;
                    const auto y = correCom (c, v, fraseVec (sr), sr, bloco, b, false, nullptr);
                    double pico = 0.0, e = 0.0, lp = 0.0, picoLp = 0.0, pot = 0.0, maxPot = 0.0;
                    const double k = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * 95.0 / sr), kp = 1.0 - std::exp (-1.0 / (1.5 * sr));
                    for (float s : y)
                    {
                        pico = juce::jmax (pico, (double) std::abs (s));
                        e += (double) s * s;
                        lp += k * (s - lp);
                        picoLp = juce::jmax (picoLp, std::abs (lp));
                        pot += kp * ((double) s * s - pot);
                        maxPot = juce::jmax (maxPot, pot);
                    }
                    std::printf (" | %6.1f %6.1f %6.1f %6.1f", 20.0 * std::log10 (pico), 10.0 * std::log10 (e / (double) y.size()),
                                 20.0 * std::log10 (picoLp), 10.0 * std::log10 (maxPot));
                }
                std::printf ("\n");
            }
        std::printf ("Seguidor de cátodo (Crunch e Lead): sem / com. Volume D4, THD e H2 de 220 Hz (D4 e D8, picos -6 dBFS), compressão 0 vs -12 dB:\n");
        for (int c = 1; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                for (bool sem : { true, false })
                {
                    auto prep = [sem] (AN& a) { a.semSeguidor (sem); };
                    const double vol = volumeVec (correCom (c, v, fraseVec (sr), sr, bloco, botoes (4.0f), false, prep), sr);
                    std::printf ("  %-6s %s %s vol %6.2f |", nomes[c], vn[v], sem ? "sem" : "com", vol);
                    for (float d : { 4.0f, 8.0f })
                    {
                        const auto y0 = correCom (c, v, seno (sr, 220.0, 1.0, 0.5f), sr, bloco, botoes (d), false, prep);
                        const auto y12 = correCom (c, v, seno (sr, 220.0, 1.0, 0.125f), sr, bloco, botoes (d), false, prep);
                        std::printf (" D%.0f THD %6.1f H2 %6.1f H3 %6.1f comp %5.2f |", d, harmonico (y0, sr, 220.0, 0), harmonico (y0, sr, 220.0, 2),
                                     harmonico (y0, sr, 220.0, 3), rmsDb (y0, 0.5, 1.0, sr) - rmsDb (y12, 0.5, 1.0, sr));
                    }
                    std::printf ("\n");
                }
        std::printf ("Retificador (díodos / válvula), D4 e D8: ataque 5 ms contra o fim do forte, nível do forte, recuperação 30 ms; volume da frase D4:\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                std::printf ("  %-6s %s", nomes[c], vn[v]);
                for (int r = 0; r < 2; ++r)
                {
                    AN::Botoes b = botoes (4.0f);
                    b.retificador = r;
                    const double vol = volumeVec (correCom (c, v, fraseVec (sr), sr, bloco, b, false, nullptr), sr);
                    std::printf (" | %s vol %6.2f", r == 0 ? "dio" : "val", vol);
                    for (float d : { 4.0f, 8.0f })
                    {
                        const auto s = sagDe (c, v, sr, bloco, r, d);
                        std::printf (" D%.0f %+5.2f %6.2f %+5.2f", d, s.ataque, s.forte, s.recupera);
                    }
                }
                std::printf ("\n");
            }
        std::printf ("Tipos de potência (do canal / britânico / americano / classe A): volume D4 (contra o do canal), THD, H2, H3 de 220 Hz D4:\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                std::printf ("  %-6s %s", nomes[c], vn[v]);
                double v0 = 0.0;
                for (int t = 0; t < AN::numTiposPotencia; ++t)
                {
                    AN::Botoes b = botoes (4.0f);
                    b.tipoPotencia = t;
                    const double vol = volumeVec (correCom (c, v, fraseVec (sr), sr, bloco, b, false, nullptr), sr);
                    if (t == 0)
                        v0 = vol;
                    const auto y = correCom (c, v, seno (sr, 220.0, 1.0, 0.5f), sr, bloco, b, false, nullptr);
                    std::printf (" | %+5.2f %6.1f %6.1f %6.1f", vol - v0, harmonico (y, sr, 220.0, 0), harmonico (y, sr, 220.0, 2), harmonico (y, sr, 220.0, 3));
                }
                std::printf ("\n");
            }
        std::printf ("Toque (D4): nível forte - fraco (dB, a entrada muda 14 dB) e harmónicos a mais ao tocar forte (dB):\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                const auto t = toque (c, v, sr, bloco, 4.0f);
                const auto t8 = toque (c, v, sr, bloco, 8.0f);
                std::printf ("  %-6s %s D4 %5.1f %6.1f  D8 %5.1f %6.1f\n", nomes[c], vn[v], t.nivel, t.harmonicos, t8.nivel, t8.harmonicos);
            }
        std::printf ("Poupança (2x): aliasing (Drive 10, 3001 / 4567 / 7777 / 9000 Hz) e CPU, com cada andar a 4x (-1: nenhum):\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                AN probe (c, v);
                const int nAnd = c == 0 ? 2 : (c == 1 ? (v == 0 ? 2 : 3) : (v == 0 ? 4 : 3));
                for (int k = -1; k < nAnd; ++k)
                {
                    std::printf ("  %-6s %s andar %2d:", nomes[c], vn[v], k);
                    double pior = -300.0;
                    for (double hz : { 3001.0, 4567.0, 7777.0, 9000.0 })
                    {
                        constexpr int ordem = 15, n = 1 << ordem;
                        const int aquecer = (int) sr / 2;
                        auto prep = [k] (AN& a) { a.andarDuroParaTestes (k); };
                        const auto y = correCom (c, v, seno (sr, hz, (aquecer + n) / sr + 0.01, 0.3f), sr, 512, botoes (10.0f), true, prep);
                        std::vector<float> dados ((size_t) n * 2, 0.0f);
                        for (int i = 0; i < n; ++i)
                            dados[(size_t) i] = y[(size_t) (aquecer + i)] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (n - 1)));
                        juce::dsp::FFT (ordem).performFrequencyOnlyForwardTransform (dados.data());
                        const double binHz = sr / n;
                        double total = 0.0, fora = 0.0;
                        for (int q = (int) (20.0 / binHz); q < n / 2; ++q)
                        {
                            const double f = q * binHz, e = (double) dados[(size_t) q] * dados[(size_t) q];
                            total += e;
                            if (std::abs (f - std::round (f / hz) * hz) > 40 * binHz)
                                fora += e;
                        }
                        const double a = 10.0 * std::log10 (juce::jmax (1.0e-30, fora / juce::jmax (1.0e-30, total)));
                        pior = juce::jmax (pior, a);
                        std::printf (" %6.1f", a);
                    }
                    std::printf ("  pior %6.1f\n", pior);
                }
            }
    }

    // A saída do amp (a frase, cada canal e variação, Drive 2 / 4 / 8, 4x e 2x) num ficheiro de floats
    // (BactoneTeste --amp-despeja f): para confirmar, com dois executáveis, que uma mudança deixa o som
    // igual amostra a amostra (só no mesmo compilador).
    inline void despeja (double sr, int bloco, const juce::File& f, bool semSeguidor = false)
    {
        auto prep = [semSeguidor] (AN& a) { a.semSeguidor (semSeguidor); };
        juce::MemoryBlock m;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                for (bool leve : { false, true })
                    for (float drive : { 2.0f, 4.0f, 8.0f })
                    {
                        const auto y = correCom (c, v, fraseVec (sr), sr, bloco, botoes (drive), leve, prep);
                        m.append (y.data(), y.size() * sizeof (float));
                    }
        f.replaceWithData (m.getData(), m.getSize());
    }

    // O fim de uma nota longa (BactoneTeste --amp-sustain): uma corda solta sozinha 8 s; o nível em janelas de
    // 50 ms. Mostra quando a saída desce 6 / 12 / 20 / 40 dB do início (e a entrada), a descida mais rápida em
    // 50 ms enquanto a nota se ouve (acima de -50 dB) e, com o gate, o nível onde ele corta.
    struct Sustain { double t6 = 0, t12 = 0, t20 = 0, t40 = 0, maxDesce = 0, corte = -200.0; };
    inline Sustain sustain (const Vec& y, double sr)
    {
        const int j = (int) (0.05 * sr);
        std::vector<double> db;
        for (size_t i = 0; i + (size_t) j <= y.size(); i += (size_t) j)
        {
            double e = 0.0;
            for (int k = 0; k < j; ++k)
                e += (double) y[i + (size_t) k] * y[i + (size_t) k];
            db.push_back (10.0 * std::log10 (e / j + 1.0e-30));
        }
        Sustain r;
        const double ref = juce::jmax (db[1], db[2]);
        auto quando = [&] (double abaixo) { for (size_t i = 2; i < db.size(); ++i) if (db[i] < ref - abaixo) return (double) i * 0.05; return 99.0; };
        r.t6 = quando (6.0); r.t12 = quando (12.0); r.t20 = quando (20.0); r.t40 = quando (40.0);
        for (size_t i = 3; i < db.size(); ++i)
        {
            if (db[i - 1] > ref - 50.0)
                r.maxDesce = juce::jmax (r.maxDesce, db[i - 1] - db[i]);
            if (db[i - 1] - db[i] > 12.0 && r.corte < -150.0)
                r.corte = db[i - 1] - ref;
        }
        return r;
    }

    inline void mostraSustain (double sr, int bloco)
    {
        const char* vn[] = { "A", "B" };
        for (double hz : { 196.0, 330.0 })
        {
            juce::AudioBuffer<float> b (1, (int) (8.0 * sr));
            b.clear();
            juce::Random rng (7);
            sintetica::dedilha (b, sr, 0.0, hz, 8.0, 0.5f, 0.0f, rng);
            Vec x (b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples());
            const auto e = sustain (x, sr);
            std::printf ("Nota de %.0f Hz, 8 s: segundos até descer 6 / 12 / 20 / 40 dB, a descida mais rápida em 50 ms (dB), o corte do gate (dB do início)\n", hz);
            std::printf ("  entrada            %5.2f %5.2f %5.2f %5.2f  %5.1f\n", e.t6, e.t12, e.t20, e.t40, e.maxDesce);
            for (int c = 0; c < AN::numCanais; ++c)
                for (int v = 0; v < AN::numVariantes; ++v)
                    for (float drive : { 5.0f, 8.0f, 10.0f })
                        for (bool gate : { false, true })
                        {
                            if (gate && c != 2)
                                continue;
                            auto bt = botoes (drive);
                            bt.gate = gate;
                            const auto s2 = sustain (corre (c, x, sr, bloco, bt, false, v), sr);
                            std::printf ("  %-6s %s D%-2.0f %s %5.2f %5.2f %5.2f %5.2f  %5.1f  %s\n", nomes[c], vn[v], drive, gate ? "gate" : "    ",
                                         s2.t6, s2.t12, s2.t20, s2.t40, s2.maxDesce, s2.corte > -150.0 ? juce::String (s2.corte, 1).toRawUTF8() : "-");
                        }
        }
    }

    // O aliasing de cada canal e variação com o Drive a 10, notas agudas (1318 Hz = Mi da casa 24) e senos
    // de 3 a 9 kHz, a 4x e a 2x (BactoneTeste --amp-aliasing).
    inline void mostraAliasing (double sr)
    {
        const char* vn[] = { "A", "B" };
        static const double todos[] = { 1318.5, 2637.0, 3001.0, 4567.0, 7777.0, 9000.0 };
        std::vector<double> hzs (std::begin (todos), std::end (todos));
        if (auto* e = std::getenv ("TD_HZ"))
            hzs = { std::atof (e) };
        const int so = std::getenv ("TD_CANAL") != nullptr ? std::atoi (std::getenv ("TD_CANAL")) : -1;
        std::printf ("Aliasing (dB) com o Drive a 10: 1318 / 2637 / 3001 / 4567 / 7777 / 9000 Hz\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                for (bool leve : { false, true })
                {
                    if (so >= 0 && so != c * 2 + v)
                        continue;
                    std::printf ("  %-7s %s %s", nomes[c], vn[v], leve ? "2x" : "4x");
                    for (double hz : hzs)
                        std::printf (" %6.1f", aliasingNativo (c, sr, hz, 10.0f, leve, v));
                    std::printf ("  | até 16 kHz:");
                    for (double hz : hzs)
                        std::printf (" %6.1f", aliasingNativo (c, sr, hz, 10.0f, leve, v, 16000.0));
                    std::printf ("\n");
                }
    }

    // As medidas que mais mudam ao mexer no circuito, depressa (BactoneTeste --amp-rapido).
    inline void mostraRapido (double sr, int bloco)
    {
        std::printf ("Aliasing (Drive 10, 3001 / 4567 Hz), CPU (us/256), volume da frase D0/D4/D10, THD 220 Hz todo/-12/-20 (D4 e D8):\n");
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %-7s 4x %6.1f %6.1f  2x %6.1f %6.1f | CPU %5.1f %5.1f | vol %6.1f %6.1f %6.1f | THD",
                         nomes[c], aliasingNativo (c, sr, 3001.0, 10.0f, false), aliasingNativo (c, sr, 4567.0, 10.0f, false),
                         aliasingNativo (c, sr, 3001.0, 10.0f, true), aliasingNativo (c, sr, 4567.0, 10.0f, true),
                         usPorBlocoNativo (c, sr, bloco, false), usPorBlocoNativo (c, sr, bloco, true),
                         volumeNativo (c, sr, bloco, 0.0f), volumeNativo (c, sr, bloco, 4.0f), volumeNativo (c, sr, bloco, 10.0f));
            for (float drive : { 4.0f, 8.0f })
                for (double nivel : { 0.0, -12.0, -20.0 })
                    std::printf (" %5.1f", thdDb (c, sr, bloco, drive, 0.5f * (float) juce::Decibels::decibelsToGain (nivel)));
            std::printf ("\n");
        }
    }

    inline void mostraMedidas (double sr, int bloco)
    {
        std::printf ("Amp nativo: THD (dB) de um Lá de 220 Hz, entrada 0 / -12 / -20 dB do volume todo (picos a -6 dBFS):\n");
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %-7s", nomes[c]);
            for (float drive : { 2.0f, 4.0f, 6.0f, 8.0f, 10.0f })
            {
                std::printf ("  D%-2.0f", drive);
                for (double nivel : { 0.0, -12.0, -20.0 })
                    std::printf (" %6.1f", thdDb (c, sr, bloco, drive, 0.5f * (float) juce::Decibels::decibelsToGain (nivel)));
            }
            std::printf ("\n");
        }
        const double a1 = volumeNam ("wavenet_a1_standard.nam", sr, bloco), a2 = volumeNam ("A2.nam", sr, bloco);
        std::printf ("Volume da frase (volume K, dB): NAM A1 standard %.1f, NAM A2 %.1f\n", a1, a2);
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %-7s Drive 0..10:", nomes[c]);
            for (float drive : { 0.0f, 2.0f, 4.0f, 6.0f, 8.0f, 10.0f })
                std::printf (" %6.1f", volumeNativo (c, sr, bloco, drive));
            std::printf ("\n");
        }
        std::printf ("CPU por bloco de 256 a 48 kHz (us): NAM A1 standard %.1f, NAM A2 %.1f\n",
                     usPorBlocoNam ("wavenet_a1_standard.nam", sr, bloco), usPorBlocoNam ("A2.nam", sr, bloco));
        for (int c = 0; c < AN::numCanais; ++c)
            std::printf ("  %-7s 4x %.1f, 2x (poupança) %.1f\n", nomes[c], usPorBlocoNativo (c, sr, bloco, false), usPorBlocoNativo (c, sr, bloco, true));
        std::printf ("Aliasing com o Drive a 10 (dB, senos de 3001 / 4567 Hz), 4x e 2x:\n");
        for (int c = 0; c < AN::numCanais; ++c)
            std::printf ("  %-7s 4x %.1f / %.1f, 2x %.1f / %.1f\n", nomes[c],
                         aliasingNativo (c, sr, 3001.0, 10.0f, false), aliasingNativo (c, sr, 4567.0, 10.0f, false),
                         aliasingNativo (c, sr, 3001.0, 10.0f, true), aliasingNativo (c, sr, 4567.0, 10.0f, true));
        std::printf ("Condensador de brilho: agudos a 3 / 6 kHz contra 200 Hz (dB, -60 dBFS), Drive 1 / 2 / 4 / 6 / 8 / 10:\n");
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %-7s", nomes[c]);
            for (float drive : { 1.0f, 2.0f, 4.0f, 6.0f, 8.0f, 10.0f })
                std::printf ("  %5.1f %5.1f", agudosDb (c, sr, bloco, drive, 3000.0), agudosDb (c, sr, bloco, drive, 6000.0));
            std::printf ("\n");
        }
        std::printf ("Andar de potência, resposta com pouco sinal (dB contra 1 kHz a meio) a 50 / 90 / 300 / 1k / 3k / 5k / 8k Hz:\n");
        struct Caso { const char* nome; float p, r; };
        const Caso casos[] = { { "a meio", 5, 5 }, { "Presença 0", 0, 5 }, { "Presença 10", 10, 5 }, { "Ressonância 0", 5, 0 }, { "Ressonância 10", 5, 10 } };
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %s\n", nomes[c]);
            for (const auto& k : casos)
            {
                std::printf ("    %-15s", k.nome);
                for (double hz : { 50.0, 90.0, 300.0, 1000.0, 3000.0, 5000.0, 8000.0 })
                    std::printf (" %5.1f", respostaPotencia (c, sr, bloco, hz, k.p, k.r));
                std::printf ("\n");
            }
        }
        std::printf ("Andar de potência, H2 / H3 contra a fundamental (dB) a 50, 100 e 1000 Hz:\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (float amp : { 0.05f, 0.2f, 0.5f, 1.0f })
            {
                std::printf ("  %-7s amplitude %.2f:", nomes[c], amp);
                for (double hz : { 50.0, 100.0, 1000.0 })
                    std::printf ("  %4.0f Hz %6.1f %6.1f", hz, harmonicoPotencia (c, sr, bloco, hz, amp, 2), harmonicoPotencia (c, sr, bloco, hz, amp, 3));
                std::printf ("\n");
            }
        std::printf ("Tone stack (dB a 100 / 400 / 1000 / 3000 Hz):\n");
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %s\n", nomes[c]);
            const float pos[] = { 0.0f, 5.0f, 10.0f };
            for (int qual = 0; qual < 3; ++qual)
            {
                std::printf ("    %s:", qual == 0 ? "Graves" : qual == 1 ? "Médios" : "Agudos");
                for (float p : pos)
                {
                    const float g = qual == 0 ? p : 5.0f, m = qual == 1 ? p : 5.0f, t = qual == 2 ? p : 5.0f;
                    std::printf ("  %2.0f:", p);
                    for (double hz : { 100.0, 400.0, 1000.0, 3000.0 })
                        std::printf (" %6.1f", ampnativo::respostaTone (c, g, m, t, hz));
                }
                std::printf ("\n");
            }
        }
    }

    inline double toqueV (int c, int v, double sr, int bloco, float d) { return toque (c, v, sr, bloco, d).nivel; }

    // O ataque da palhetada (BactoneTeste --amp-ataque; v0.54, o utilizador: «falta ataque na palhetada,
    // sobretudo com mais ganho»). Um power chord de Mi grave palhetado forte; à saída do amp (sem cabine):
    //   pico   = o maior RMS de 3 ms nos primeiros 60 ms, contra o RMS médio de 150 a 350 ms (dB): quanto o
    //            golpe da palheta sobressai da nota;
    //   brilho = a parte dos 2 a 6 kHz nos primeiros 25 ms, contra a mesma parte de 150 a 350 ms (dB): o
    //            «estalo» da palheta;
    //   toque  = o forte contra o fraco (-14 dB) à saída (a folga, como no --amp-corpo).
    struct Ataque { double pico = 0.0, brilho = 0.0; };

    inline Vec powerChord (double sr, float pico = 0.5f)
    {
        auto acorde = nota (sr, 40, 0.35f);
        const auto quinta = nota (sr, 47, 0.25f);
        float mx = 1.0e-6f;
        for (size_t i = 0; i < acorde.size(); ++i)
        {
            acorde[i] += quinta[i];
            mx = juce::jmax (mx, std::abs (acorde[i]));
        }
        for (auto& v : acorde)
            v *= pico / mx;
        return acorde;
    }

    inline Ataque mede (const Vec& y, double sr)
    {
        // O início: a primeira amostra acima de 1 % do pico (a nota começa aos 20 ms, mais o atraso do amp).
        float mx = 1.0e-9f;
        for (auto v : y)
            mx = juce::jmax (mx, std::abs (v));
        size_t i0 = 0;
        while (i0 < y.size() && std::abs (y[i0]) < 0.01f * mx)
            ++i0;
        auto rmsDe = [&] (size_t a, size_t n)
        {
            double s = 0.0;
            for (size_t i = a; i < a + n && i < y.size(); ++i)
                s += (double) y[i] * y[i];
            return 10.0 * std::log10 (s / (double) juce::jmax ((size_t) 1, n) + 1.0e-30);
        };
        const size_t w3 = (size_t) (0.003 * sr);
        double picoDb = -300.0;
        for (size_t a = i0; a + w3 < i0 + (size_t) (0.06 * sr); a += w3 / 3)
            picoDb = juce::jmax (picoDb, rmsDe (a, w3));
        const size_t s0 = i0 + (size_t) (0.15 * sr), sn = (size_t) (0.2 * sr);
        Ataque r;
        r.pico = picoDb - rmsDe (s0, sn);
        // Os 2 a 6 kHz: um passa-banda simples (dois passa-altos e dois passa-baixos de um polo).
        Vec banda (y.size());
        {
            const double ah = std::exp (-juce::MathConstants<double>::twoPi * 2000.0 / sr), al = std::exp (-juce::MathConstants<double>::twoPi * 6000.0 / sr);
            double h1 = 0.0, h2 = 0.0, l1 = 0.0, l2 = 0.0, x1 = 0.0, y1 = 0.0;
            for (size_t i = 0; i < y.size(); ++i)
            {
                const double x = y[i];
                h1 = ah * (h1 + x - x1);
                x1 = x;
                h2 = ah * (h2 + h1 - y1);
                y1 = h1;
                l1 += (1.0 - al) * (h2 - l1);
                l2 += (1.0 - al) * (l1 - l2);
                banda[i] = (float) l2;
            }
        }
        auto fracao = [&] (size_t a, size_t n)
        {
            double sb = 0.0, st = 1.0e-30;
            for (size_t i = a; i < a + n && i < y.size(); ++i)
            {
                sb += (double) banda[i] * banda[i];
                st += (double) y[i] * y[i];
            }
            return 10.0 * std::log10 (sb / st + 1.0e-30);
        };
        r.brilho = fracao (i0, (size_t) (0.025 * sr)) - fracao (s0, sn);
        return r;
    }

    inline void mostraAtaque (double sr, int bloco)
    {
        // TD_VOLS=1: só o volume de cada canal do Drive 5 ao 10 (a tabela 'subidaDb' do AmpNativo.cpp).
        if (std::getenv ("TD_VOLS"))
        {
            for (int c = 0; c < AN::numCanais; ++c)
                for (int v = 0; v < AN::numVariantes; ++v)
                {
                    std::printf ("  { ");
                    for (int d = 4; d <= 10; ++d)
                        std::printf ("%.2f%s", volumeNativo (c, sr, bloco, (float) d, v), d < 10 ? ", " : "");
                    std::printf (" },   // %s %c\n", nomes[c], v == 0 ? 'A' : 'B');
                }
            return;
        }
        const auto x = powerChord (sr);
        const auto e = mede (x, sr);
        std::printf ("Ataque (power chord de Mi palhetado forte; pico = golpe contra a nota, brilho = 2-6 kHz no ataque contra a nota, toque = forte contra fraco):\n");
        std::printf ("  guitarra            pico %5.1f  brilho %5.1f\n", e.pico, e.brilho);
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                if (const char* so = std::getenv ("TD_CORPO"))
                    if (juce::String (so) != juce::String (c) + "," + juce::String (v))
                        continue;
                std::printf ("  %-6s %c", nomes[c], v == 0 ? 'A' : 'B');
                for (float d : { 3.0f, 5.0f, 7.0f, 10.0f })
                {
                    const auto a = mede (corre (c, x, sr, bloco, botoes (d), false, v), sr);
                    std::printf ("  | D%-2.0f pico %5.1f brilho %5.1f toque %4.1f", d, a.pico, a.brilho, toqueV (c, v, sr, bloco, d));
                }
                std::printf ("\n");
            }
        // No processador (com a coluna de origem e o master de origem): o pico da frase e quantas amostras
        // passam dos 0,9 (onde o limitador da saída começa a dobrar), com o Drive a 5 e a 10.
        std::printf ("  No processador (frase, coluna de origem): pico / amostras acima de 0,9\n");
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %-6s", nomes[c]);
            for (float d : { 5.0f, 10.0f })
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "amp", (float) c);
                p.setNativeAmp (c, true);
                p.prepareToPlay (sr, bloco);
                liga (p, "gain", d);
                liga (p, "master", -20.0f);   // longe do limitador: o pico verdadeiro é este + 20 dB
                const auto y = processaFrase (p, sr, bloco);
                float mx = 0.0f;
                int acima = 0;
                for (int i = 0; i < y.getNumSamples(); ++i)
                {
                    const float a = std::abs (y.getSample (0, i));
                    mx = juce::jmax (mx, a);
                    acima += a > 0.09f ? 1 : 0;
                }
                int onde = 0;
                for (int i = 0; i < y.getNumSamples(); ++i)
                    if (std::abs (y.getSample (0, i)) >= mx) { onde = i; break; }
                float mx2 = 0.0f;
                for (int i = (int) (0.5 * sr); i < y.getNumSamples(); ++i)
                    mx2 = juce::jmax (mx2, std::abs (y.getSample (0, i)));
                std::printf ("  | D%-2.0f pico %+5.1f dBFS aos %.3f s, depois de 0,5 s %+5.1f, K %.1f", d, 20.0 + juce::Decibels::gainToDecibels (mx), onde / sr,
                             20.0 + juce::Decibels::gainToDecibels (mx2), 20.0 + sintetica::volumeK (y, 0, sr));
            }
            std::printf ("\n");
        }
        // O golpe depois da cadeia toda (coluna de origem e o limitador da saída), com o Drive a 10: com o
        // master a 0 dB e a -10 dB (aqui o limitador quase não atua).
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 0.0f);
            juce::String erro;
            p.loadNamModel (0, juce::File (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam"), erro);
            p.prepareToPlay (sr, bloco);
            liga (p, "master", -20.0f);
            const auto y = processaFrase (p, sr, bloco);
            std::printf ("  NAM A1 standard: pico %+5.1f dBFS, volume K %.1f (master 0)\n", 20.0 + juce::Decibels::gainToDecibels (y.getMagnitude (0, 0, y.getNumSamples())),
                         20.0 + sintetica::volumeK (y, 0, sr));
        }
        std::printf ("  Golpe (pico) do power chord no processador, Drive 10, master 0 / -10 dB:");
        for (int c = 0; c < AN::numCanais; ++c)
        {
            std::printf ("  %s", nomes[c]);
            for (float m : { 0.0f, -10.0f })
            {
                BactoneProcessor p;
                p.setPlayConfigDetails (1, 2, sr, bloco);
                liga (p, "amp", (float) c);
                p.setNativeAmp (c, true);
                p.prepareToPlay (sr, bloco);
                liga (p, "gain", 10.0f);
                liga (p, "master", m);
                juce::AudioBuffer<float> di (1, (int) x.size());
                std::copy (x.begin(), x.end(), di.getWritePointer (0));
                const auto y = processaDI (p, di, bloco);
                Vec s ((size_t) y.getNumSamples());
                std::copy (y.getReadPointer (0), y.getReadPointer (0) + y.getNumSamples(), s.begin());
                std::printf (" %5.1f", mede (s, sr).pico);
            }
        }
        std::printf ("\n");
    }

    // O corpo de cada canal (BactoneTeste --amp-corpo; para afinar à mão, sem verificações): com o
    // Drive de 0 a 10, o volume da frase (K), o THD de um Lá de 220 Hz e o equilíbrio das bandas de um
    // power chord de Mi grave (dB de cada banda contra o total): com o ganho alto não pode ficar fino.
    inline void mostraCorpo (double sr, int bloco)
    {
        const int ordem = 13, n = 1 << ordem;
        juce::dsp::FFT fft (ordem);
        const double bandas[][2] = { { 60, 150 }, { 150, 400 }, { 400, 1200 }, { 1200, 3500 }, { 3500, 8000 } };
        auto espetro = [&] (const Vec& y, double* sai)
        {
            std::vector<double> pot ((size_t) n / 2, 0.0);
            std::vector<float> buf ((size_t) n * 2);
            for (size_t pos = (size_t) (0.05 * sr); pos + (size_t) n <= y.size(); pos += (size_t) n / 2)
            {
                std::fill (buf.begin(), buf.end(), 0.0f);
                for (int i = 0; i < n; ++i)
                    buf[(size_t) i] = y[pos + (size_t) i] * (float) (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / n));
                fft.performFrequencyOnlyForwardTransform (buf.data());
                for (int i = 0; i < n / 2; ++i)
                    pot[(size_t) i] += (double) buf[(size_t) i] * buf[(size_t) i];
            }
            double total = 1.0e-30;
            for (int i = 1; i < n / 2; ++i)
                total += pot[(size_t) i];
            for (int b = 0; b < 5; ++b)
            {
                double e = 1.0e-30;
                for (int i = (int) (bandas[b][0] * n / sr); i < (int) (bandas[b][1] * n / sr); ++i)
                    e += pot[(size_t) i];
                sai[b] = 10.0 * std::log10 (e / total);
            }
        };
        // O power chord: Mi2 + Si2, palhetado forte.
        auto acorde = nota (sr, 40, 0.35f);
        const auto quinta = nota (sr, 47, 0.25f);
        for (size_t i = 0; i < acorde.size(); ++i)
            acorde[i] += quinta[i];
        std::printf ("Corpo (bandas do power chord, dB contra o total: 60-150 / 150-400 / 400-1.2k / 1.2-3.5k / 3.5-8k):\n");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                for (float d : { 0.0f, 3.0f, 5.0f, 7.0f, 10.0f })
                {
                    // TD_CORPO="c,v": só esse canal e variação.
                    if (const char* so = std::getenv ("TD_CORPO"))
                        if (juce::String (so) != juce::String (c) + "," + juce::String (v))
                            continue;
                    const auto y = corre (c, acorde, sr, bloco, botoes (d), false, v);
                    double bd[5];
                    espetro (y, bd);
                    // THD com a guitarra a -20 dB (o ganho) e a folga: quanto da diferença de 14 dB entre
                    // palhetar fraco e forte chega à saída.
                    std::printf ("  %-6s %c D%-4.0f vol %6.1f  THD %6.1f / -20 dB %6.1f  folga %5.1f  acorde %6.1f | %6.1f %6.1f %6.1f %6.1f %6.1f\n", nomes[c], v == 0 ? 'A' : 'B', d,
                                 volumeNativo (c, sr, bloco, d, v), thdDb (c, sr, bloco, d, 0.5f, v), thdDb (c, sr, bloco, d, 0.05f, v),
                                 toqueV (c, v, sr, bloco, d), volumeVec (y, sr), bd[0], bd[1], bd[2], bd[3], bd[4]);
                }
    }
}

static void testaAmpNativo (double sr, int bloco)
{
    using namespace testeAmpNativo;
    std::printf ("\n--- v0.41: amp nativo (Clean, Crunch, Lead) ---\n");

    // 1. A dinâmica: o THD de um Lá com o volume todo e com o volume da guitarra a -12 e -20 dB.
    {
        auto t = [&] (int c, float drive, double nivel) { return thdDb (c, sr, bloco, drive, 0.5f * (float) juce::Decibels::decibelsToGain (nivel)); };
        const double c0 = t (0, 4.0f, 0.0), c20 = t (0, 4.0f, -20.0);
        const double k0 = t (1, 5.0f, 0.0), k12 = t (1, 5.0f, -12.0), k20 = t (1, 5.0f, -20.0);
        const double l0 = t (2, 6.0f, 0.0), l20 = t (2, 6.0f, -20.0);
        std::printf ("      THD (dB) volume todo / -20 dB: Clean D4 %.1f / %.1f, Crunch D5 %.1f / %.1f (-12 dB: %.1f), Lead D6 %.1f / %.1f\n",
                     c0, c20, k0, k20, k12, l0, l20);
        verifica (c20 < -40.0 && c0 > -40.0 && c0 < -15.0, "amp nativo: o Clean com o Drive a 4 é limpo com a guitarra baixa e só quebra um pouco a tocar forte");
        verifica (k12 < k0 - 3.0 && k20 < k0 - 10.0, "amp nativo: o Crunch reage ao volume da guitarra (limpa 3 dB a -12 dB e 10 dB a -20 dB)");
        verifica (l0 > -12.0 && l20 > -20.0, "amp nativo: o Lead satura muito, mesmo com o volume da guitarra a -20 dB");
        // (v0.52: 5 dB, eram 6: com mais ganho e mais graves, pedidos pelo utilizador, limpa um pouco menos)
        verifica (l20 < l0 - 5.0, "amp nativo: o Lead limpa um pouco com o volume da guitarra (5 dB de THD ou mais entre todo e -20 dB)");

        // Com o volume todo o Lead comprime (sustain); depois de um ataque forte, a corrente de grelha
        // carrega o acoplamento de V2 e o bias desloca-se (blocking), e volta em poucas dezenas de ms.
        const auto r = recuperacao (2, sr, 6.0f, 1);
        std::printf ("      Lead D6: o forte (0 dB) só %.1f dB acima do fraco (-20 dB); bias de V2 deslocado %.2f V no fim do ataque, %.2f V 50 ms depois; nível 5 ms depois %.1f dB\n",
                     r.forteFraco, r.desvio, r.desvio50, r.buraco);
        verifica (r.forteFraco < 3.0, "amp nativo: o Lead com o Drive a 6 continua a comprimir (sustain: 20 dB menos à entrada, menos de 3 dB à saída)");
        verifica (r.desvio > 0.3 && std::abs (r.desvio50) < 0.2 * r.desvio, "amp nativo: blocking no Lead: o bias desloca-se depois de um ataque forte e recupera em menos de 50 ms");
        verifica (c0 < k0 && k0 < l0 + 3.0, "amp nativo: Clean, Crunch e Lead por ordem de ganho");
    }

    // 2. O tone stack: a resposta analógica (Yeh e Smith) e a do amp a sério, com pouco sinal (linear).
    {
        bool mexe = true;
        for (int c = 0; c < AN::numCanais; ++c)
        {
            mexe = mexe && ampnativo::respostaTone (c, 10.0f, 5.0f, 5.0f, 100.0) > ampnativo::respostaTone (c, 0.0f, 5.0f, 5.0f, 100.0) + 3.0;
            mexe = mexe && ampnativo::respostaTone (c, 5.0f, 5.0f, 10.0f, 3000.0) > ampnativo::respostaTone (c, 5.0f, 5.0f, 0.0f, 3000.0) + 3.0;
            mexe = mexe && ampnativo::respostaTone (c, 5.0f, 10.0f, 5.0f, 700.0) > ampnativo::respostaTone (c, 5.0f, 0.0f, 5.0f, 700.0) + 3.0;
        }
        verifica (mexe, "amp nativo: os Graves, os Médios e os Agudos mexem no tone stack de todos os canais (3 dB ou mais)");
        const double cavado = ampnativo::respostaTone (0, 5.0f, 5.0f, 5.0f, 400.0)
                            - 0.5 * (ampnativo::respostaTone (0, 5.0f, 5.0f, 5.0f, 100.0) + ampnativo::respostaTone (0, 5.0f, 5.0f, 5.0f, 3000.0));
        const double plano = ampnativo::respostaTone (2, 5.0f, 5.0f, 5.0f, 700.0)
                           - 0.5 * (ampnativo::respostaTone (2, 5.0f, 5.0f, 5.0f, 100.0) + ampnativo::respostaTone (2, 5.0f, 5.0f, 5.0f, 3000.0));
        std::printf ("      Tone stack a meio: médios do Clean %.1f dB abaixo dos extremos, do Lead %.1f dB\n", -cavado, -plano);
        verifica (cavado < -6.0 && plano > cavado + 4.0, "amp nativo: o Clean tem os médios cavados a meio e o Lead fica com mais médios");

        // O amp digital segue a resposta analógica: os Graves de 0 a 10 a 100 Hz e os Agudos a 3 kHz,
        // com um seno a -50 dBFS e o Drive a 2 (tudo linear), no Crunch.
        auto nivelSeno = [&] (float graves, float agudos, double hz)
        {
            AN::Botoes b = botoes (2.0f);
            b.graves = graves;
            b.agudos = agudos;
            const auto y = corre (1, seno (sr, hz, 1.0, 0.003f), sr, bloco, b);
            return 10.0 * std::log10 (energia (y, y.size() / 2, hz, sr) + 1.0e-30);
        };
        const double dG = nivelSeno (10.0f, 5.0f, 100.0) - nivelSeno (0.0f, 5.0f, 100.0);
        const double dA = nivelSeno (5.0f, 10.0f, 3000.0) - nivelSeno (5.0f, 0.0f, 3000.0);
        const double eG = ampnativo::respostaTone (1, 10.0f, 5.0f, 5.0f, 100.0) - ampnativo::respostaTone (1, 0.0f, 5.0f, 5.0f, 100.0);
        const double eA = ampnativo::respostaTone (1, 5.0f, 5.0f, 10.0f, 3000.0) - ampnativo::respostaTone (1, 5.0f, 5.0f, 0.0f, 3000.0);
        std::printf ("      Crunch, Graves 0 -> 10 a 100 Hz: %.1f dB (analógico %.1f); Agudos 0 -> 10 a 3 kHz: %.1f dB (analógico %.1f)\n", dG, eG, dA, eA);
        verifica (std::abs (dG - eG) < 1.5 && std::abs (dA - eA) < 1.5, "amp nativo: o tone stack digital segue o analógico (1,5 dB)");
    }

    // 2a. O condensador de brilho do Clean B e do Crunch B: mais agudos com o Drive baixo, nenhuns a mais
    // a 10. Desde a v0.46 os A não o têm (eram 8 a 12 dB mais brilhantes acima dos 3 kHz do que os NAM
    // de referência, docs/dsp/05-amp-nativo.md): neles os agudos não mudam com o Drive, como no Lead.
    {
        const double c2 = agudosDb (0, sr, bloco, 2.0f, 3000.0, 1), c8 = agudosDb (0, sr, bloco, 8.0f, 3000.0, 1), c10 = agudosDb (0, sr, bloco, 10.0f, 3000.0, 1);
        const double k2 = agudosDb (1, sr, bloco, 2.0f, 3000.0, 1), k10 = agudosDb (1, sr, bloco, 10.0f, 3000.0, 1);
        const double a2 = agudosDb (0, sr, bloco, 2.0f, 3000.0), a10 = agudosDb (0, sr, bloco, 10.0f, 3000.0);
        const double l2 = agudosDb (2, sr, bloco, 2.0f, 3000.0), l10 = agudosDb (2, sr, bloco, 10.0f, 3000.0);
        std::printf ("      Agudos a 3 kHz contra 200 Hz, Drive 2 / 8 / 10: Clean B %.1f / %.1f / %.1f dB; Crunch B Drive 2 / 10 %.1f / %.1f; "
                     "Clean A %.1f / %.1f; Lead %.1f / %.1f\n", c2, c8, c10, k2, k10, a2, a10, l2, l10);
        // (o Lead com o Drive a 10 já satura com este seno pequeno e perde agudos: fica só como medida.)
        verifica (c2 > c8 + 3.0 && c8 > c10 + 2.0 && k2 > k10 + 4.0 && std::abs (a2 - a10) < 1.0,
                  "amp nativo: o condensador de brilho (Clean B e Crunch B) dá mais agudos com o Drive baixo e nenhuns a mais a 10 (o Clean A não o tem)");
    }

    // 2a'. A curva do Drive (v0.43): de 4 para cima a de sempre (os presets soam igual); abaixo, o
    // volume desce no máximo 5 dB até ao 0 (antes 17 a 22 dB) e sempre a descer.
    {
        bool igual = true, sobe = true, pertoDe4 = true;
        for (float b = 4.0f; b <= 10.0f; b += 0.25f)
        {
            const double t = b / 10.0;
            igual = igual && ampnativo::posicaoDrive (b) == 0.003 + 0.997 * (std::pow (81.0, t) - 1.0) / 80.0;
        }
        for (float b = 0.0f; b < 10.0f; b += 0.05f)
            sobe = sobe && ampnativo::posicaoDrive (b + 0.05f) > ampnativo::posicaoDrive (b);
        juce::String txt;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                double antes = -300.0, v4 = 0.0, v0 = 0.0;
                for (float d : { 0.0f, 1.0f, 2.0f, 3.0f, 4.0f })
                {
                    const double vol = volumeNativo (c, sr, bloco, d, v);
                    sobe = sobe && vol > antes;
                    antes = vol;
                    (d == 0.0f ? v0 : v4) = vol;
                }
                pertoDe4 = pertoDe4 && v4 - v0 <= 5.0;
                txt << " " << nomes[c] << (v == 0 ? " A " : " B ") << juce::String (v0 - v4, 1);
            }
        std::printf ("      Volume com o Drive a 0 contra 4 (dB):%s\n", txt.toRawUTF8());
        verifica (igual, "amp nativo: a curva do Drive de 4 para cima é a de sempre (os presets soam igual)");
        verifica (sobe && pertoDe4, "amp nativo: com o Drive a 0 o volume fica no máximo 5 dB abaixo do de 4, sempre a subir com o botão");
    }

    // 2b. O andar de potência: a carga do altifalante com a realimentação (a Ressonância e a Presença
    // tiram realimentação onde a impedância dele sobe), o transformador que satura nos graves e o
    // cruzamento do push-pull.
    {
        bool ress = true, pres = true, carga = true, trafo = true, cruz = true;
        juce::String txt;
        for (int c = 0; c < AN::numCanais; ++c)
        {
            const double r90 = respostaPotencia (c, sr, bloco, 90.0, 5.0f, 10.0f) - respostaPotencia (c, sr, bloco, 90.0, 5.0f, 0.0f);
            const double r1k = respostaPotencia (c, sr, bloco, 1000.0, 5.0f, 10.0f) - respostaPotencia (c, sr, bloco, 1000.0, 5.0f, 0.0f);
            const double p5k = respostaPotencia (c, sr, bloco, 5000.0, 10.0f, 5.0f) - respostaPotencia (c, sr, bloco, 5000.0, 0.0f, 5.0f);
            const double p1k = respostaPotencia (c, sr, bloco, 1000.0, 10.0f, 5.0f) - respostaPotencia (c, sr, bloco, 1000.0, 0.0f, 5.0f);
            const double pico = respostaPotencia (c, sr, bloco, 90.0, 5.0f, 5.0f) - respostaPotencia (c, sr, bloco, 300.0, 5.0f, 5.0f);
            const double subida = respostaPotencia (c, sr, bloco, 5000.0, 5.0f, 5.0f);
            const double h50 = harmonicoPotencia (c, sr, bloco, 50.0, 0.2f, 3), h100 = harmonicoPotencia (c, sr, bloco, 100.0, 0.2f, 3);
            const double x1 = harmonicoPotencia (c, sr, bloco, 1000.0, 0.05f, 3), x2 = harmonicoPotencia (c, sr, bloco, 1000.0, 0.2f, 3);
            txt << "\n        " << nomes[c] << ": Ressonância 0 -> 10 a 90 Hz +" << juce::String (r90, 1) << " dB, Presença 0 -> 10 a 5 kHz +"
                << juce::String (p5k, 1) << " dB; coluna: 90 Hz " << juce::String (pico, 1) << " dB acima dos 300, 5 kHz "
                << juce::String (subida, 1) << " dB acima de 1 kHz; H3 (0,2) a 50 / 100 Hz " << juce::String (h50, 1) << " / "
                << juce::String (h100, 1) << "; H3 a 1 kHz com 0,05 / 0,2 " << juce::String (x1, 1) << " / " << juce::String (x2, 1);
            ress = ress && r90 > 1.5 && std::abs (r1k) < 0.5;
            pres = pres && p5k > 1.5 && std::abs (p1k) < 0.5;
            carga = carga && pico > 2.0 && subida > 1.5;
            trafo = trafo && h50 > h100 + 6.0;
            cruz = cruz && x1 > x2 + 5.0 && x1 < -30.0;
        }
        std::printf ("      Andar de potência:%s\n", txt.toRawUTF8());
        verifica (ress, "amp nativo: a Ressonância sobe os graves da coluna (1,5 dB ou mais a 90 Hz) sem mexer a 1 kHz");
        verifica (pres, "amp nativo: a Presença sobe os agudos (1,5 dB ou mais a 5 kHz; menos no Crunch, que tem pouca realimentação) sem mexer a 1 kHz");
        verifica (carga, "amp nativo: a tensão no altifalante segue a impedância dele (pico nos graves, subida nos agudos)");
        verifica (trafo, "amp nativo: o transformador de saída satura nos graves (o H3 a 50 Hz 6 dB ou mais acima do de 100 Hz)");
        verifica (cruz, "amp nativo: o cruzamento do push-pull pesa mais com pouco sinal, e é pequeno");

        // Depois de tocar muito forte, o silêncio fica silêncio (a realimentação não oscila).
        bool calado = true;
        for (int c = 0; c < AN::numCanais; ++c)
        {
            auto x = seno (sr, 82.0, 1.5, 1.0f);
            std::fill (x.begin() + (std::ptrdiff_t) (sr * 0.5), x.end(), 0.0f);
            AN::Botoes b = botoesPotencia (0.0f, 0.0f);
            b.drive = 10.0f;
            b.potencia = 10.0f;
            const auto y = corre (c, x, sr, bloco, b);
            float resto = 0.0f;
            for (size_t i = (size_t) (sr * 1.3); i < y.size(); ++i)
                resto = juce::jmax (resto, std::abs (y[i]));
            calado = calado && resto < 1.0e-3f;
        }
        verifica (calado, "amp nativo: depois de tocar forte, o silêncio fica silêncio (a realimentação não oscila)");
    }

    // 2b. As variações (v0.42): B soa diferente de A em cada canal, ao mesmo volume com o Drive a 4.
    {
        double piorVol = 0.0;
        juce::String txt;
        for (int c = 0; c < AN::numCanais; ++c)
        {
            const double d = volumeNativo (c, sr, bloco, 4.0f, 1) - volumeNativo (c, sr, bloco, 4.0f, 0);
            txt << nomes[c] << " " << juce::String (d, 1) << "  ";
            piorVol = juce::jmax (piorVol, std::abs (d));
        }
        std::printf ("      Variação B contra A, volume da frase com o Drive a 4 (dB): %s\n", txt.toRawUTF8());
        verifica (piorVol < 1.0, "amp nativo: a variação B de cada canal soa ao volume da A com o Drive a 4 (±1 dB)");

        const double cA = thdDb (0, sr, bloco, 4.0f, 0.5f, 0), cB = thdDb (0, sr, bloco, 4.0f, 0.5f, 1);
        const double cmA = respostaAmp (0, sr, bloco, 400.0, 0), cmB = respostaAmp (0, sr, bloco, 400.0, 1);
        std::printf ("      Clean A/B: THD com o Drive a 4 %.1f / %.1f dB, 400 Hz contra 1 kHz %.1f / %.1f dB\n", cA, cB, cmA, cmB);
        verifica (cB > cA + 6.0 && cmB > cmA + 5.0, "amp nativo: o Clean B parte mais cedo e tem mais médios do que o A (redondo, médios cavados)");

        const double kA = thdDb (1, sr, bloco, 4.0f, 0.5f, 0), kB = thdDb (1, sr, bloco, 4.0f, 0.5f, 1);
        const double kgA = respostaAmp (1, sr, bloco, 60.0, 0), kgB = respostaAmp (1, sr, bloco, 60.0, 1);
        std::printf ("      Crunch A/B: THD com o Drive a 4 %.1f / %.1f dB, 60 Hz contra 1 kHz %.1f / %.1f dB\n", kA, kB, kgA, kgB);
        verifica (kB > kA + 3.0 && kgB < kgA - 6.0, "amp nativo: o Crunch B tem mais ganho e graves mais apertados do que o A (clássico)");

        const double lA = thdDb (2, sr, bloco, 4.0f, 0.5f * 0.251f, 0), lB = thdDb (2, sr, bloco, 4.0f, 0.5f * 0.251f, 1);
        const double lgA = respostaAmp (2, sr, bloco, 100.0, 0), lgB = respostaAmp (2, sr, bloco, 100.0, 1);
        std::printf ("      Lead A/B: THD com o Drive a 4 e a guitarra a -12 dB %.1f / %.1f dB, 100 Hz contra 1 kHz %.1f / %.1f dB\n", lA, lB, lgA, lgB);
        verifica (lB < lA - 2.0 && lgB > lgA + 6.0, "amp nativo: o Lead B (vintage) tem menos ganho e graves mais soltos do que o A (moderno, apertado)");
    }

    // 2c. O ruído das válvulas (v0.42): a 0, silêncio digital; a 10, chiado e zumbido de um amp real.
    {
        bool silencio = true;
        float picoSilencio = 0.0f;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                for (bool leve : { false, true })
                {
                    bool exato = false;
                    ruidoAmp (c, sr, bloco, 10.0f, 0.0f, 0.0f, v, leve, 0.0, &exato, &picoSilencio);
                    silencio = silencio && exato;
                }
        std::printf ("      Sem guitarra, Chiado e Zumbido a 0: pico %.1f dBFS\n",
                     20.0 * std::log10 ((double) picoSilencio + 1.0e-30));
        verifica (silencio, "amp nativo: sem guitarra e com o Chiado e o Zumbido a 0 sai silêncio (abaixo de -140 dBFS; todos os canais e variações, 4x e 2x)");

        double chMin = 0.0, chMax = -300.0, zuMin = 0.0, zuMax = -300.0;
        bool desce = true, comDrive = true;
        juce::String txt;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                const double ch4 = ruidoAmp (c, sr, bloco, 4.0f, 10.0f, 0.0f, v), ch10 = ruidoAmp (c, sr, bloco, 10.0f, 10.0f, 0.0f, v);
                const double ch = juce::jmax (ch4, ch10), zu = juce::jmax (ruidoAmp (c, sr, bloco, 4.0f, 0.0f, 10.0f, v),
                                                                         ruidoAmp (c, sr, bloco, 10.0f, 0.0f, 10.0f, v));
                txt << nomes[c] << (v == 0 ? " A " : " B ") << juce::roundToInt (ch4) << "/" << juce::roundToInt (ch10) << "/" << juce::roundToInt (zu) << "  ";
                chMin = juce::jmin (chMin, ch);
                chMax = juce::jmax (chMax, ch);
                zuMin = juce::jmin (zuMin, zu);
                zuMax = juce::jmax (zuMax, zu);
                desce = desce && ruidoAmp (c, sr, bloco, 10.0f, 5.0f, 0.0f, v) < ch10 - 10.0;
                if (c == 2)
                    comDrive = comDrive && ch10 > ch4 + 10.0;
            }
        std::printf ("      Ruído com o botão a 10 (dBFS; chiado com o Drive a 4 / a 10 / zumbido, o mais alto): %s\n", txt.toRawUTF8());
        verifica (chMin > -80.0 && chMax < -65.0 && zuMin > -80.0 && zuMax < -65.0,
                  "amp nativo: com o Chiado ou o Zumbido a 10, o ruído fica entre -80 e -65 dBFS (o pior Drive de cada canal)");
        verifica (desce && comDrive, "amp nativo: o chiado desce com o botão (a 5, 10 dB ou mais abaixo) e o Drive amplifica-o (no Lead, 10 dB ou mais)");

        // O zumbido: 50 Hz e os harmónicos (100 Hz o mais forte, da retificação).
        double soma = 0.0;
        for (double hz : { 50.0, 100.0, 150.0, 200.0, 300.0 })
            soma += std::pow (10.0, ruidoAmp (1, sr, bloco, 4.0f, 0.0f, 10.0f, 0, false, hz) / 10.0);
        const double h100 = ruidoAmp (1, sr, bloco, 4.0f, 0.0f, 10.0f, 0, false, 100.0), h50 = ruidoAmp (1, sr, bloco, 4.0f, 0.0f, 10.0f, 0, false, 50.0);
        std::printf ("      Zumbido (Crunch): 50, 100, 150, 200 e 300 Hz levam %.0f %% da energia (100 Hz %.1f dB, 50 Hz %.1f dB)\n", 100.0 * soma, h100, h50);
        verifica (soma > 0.9 && h100 > h50, "amp nativo: o zumbido é 50 Hz com harmónicos (o de 100 Hz o mais forte)");
    }

    // 2d. O boost à frente do pré e o gate do Lead (v0.42).
    {
        auto nivel = [&] (int c, double hz, bool boost, float drive)
        {
            AN::Botoes b = botoes (drive);
            b.boost = boost;
            b.boostDb = 12.0f;
            const auto y = corre (c, seno (sr, hz, 0.6, 0.0005f), sr, bloco, b);
            return 10.0 * std::log10 (energia (y, y.size() / 2, hz, sr) + 1.0e-30);
        };
        const double m1500 = nivel (0, 1500.0, true, 1.0f) - nivel (0, 1500.0, false, 1.0f);
        const double g100 = nivel (0, 100.0, true, 1.0f) - nivel (0, 100.0, false, 1.0f);
        AN::Botoes comBoost = botoes (4.0f);
        comBoost.boost = true;
        comBoost.boostDb = 12.0f;
        auto thdCom = [&] (int c, const AN::Botoes& b)
        {
            const auto y = corre (c, seno (sr, 220.0, 1.0, 0.5f), sr, bloco, b);
            const size_t inicio = y.size() / 2;
            double h = 0.0;
            for (int k = 2; k <= 20; ++k)
                h += energia (y, inicio, k * 220.0, sr);
            return 10.0 * std::log10 ((h + 1.0e-30) / (energia (y, inicio, 220.0, sr) + 1.0e-30));
        };
        const double cSem = thdDb (0, sr, bloco, 4.0f, 0.5f), cCom = thdCom (0, comBoost);
        std::printf ("      Boost a +12 dB (Clean, pouco sinal): 1,5 kHz %+.1f dB, 100 Hz %+.1f dB; THD com o Drive a 4 %.1f -> %.1f dB\n", m1500, g100, cSem, cCom);
        verifica (std::abs (m1500 - 12.0) < 1.5 && g100 < 3.0 && cCom > cSem + 6.0,
                  "amp nativo: o boost sobe os médios e os agudos (12 dB a 1,5 kHz, quase nada a 100 Hz) e empurra o pré");
        AN::Botoes desligado = botoes (4.0f);
        desligado.boostDb = 12.0f;
        desligado.gateLimiarDb = -80.0f;
        verifica (corre (0, fraseVec (sr), sr, bloco, desligado) == corre (0, fraseVec (sr), sr, bloco, botoes (4.0f)),
                  "amp nativo: com o boost e o gate desligados, o som é o de antes (amostra a amostra)");

        // O gate do Lead: uma nota que decai 60 dB em 3 s (de -6 dBFS), depois silêncio; Drive 8 e o
        // chiado a 10. O limiar a -60 dB: a nota passa igual até a guitarra chegar perto do fecho.
        const int n = (int) (4.0 * sr);
        Vec nota ((size_t) n, 0.0f);
        for (int i = 0; i < (int) (3.0 * sr); ++i)
            nota[(size_t) i] = 0.5f * (float) std::pow (10.0, -3.0 * i / (3.0 * sr)) * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr);
        auto comGate = [&] (int c, const Vec& x, bool gate)
        {
            AN::Botoes b = botoes (8.0f);
            b.chiado = 10.0f;
            b.gate = gate;
            b.gateLimiarDb = -60.0f;
            return corre (c, x, sr, bloco, b);
        };
        auto janela = [&] (const Vec& y, double t)
        {
            const size_t i0 = (size_t) (t * sr), w = (size_t) (0.05 * sr);
            double soma = 0.0;
            for (size_t i = i0; i < i0 + w; ++i)
                soma += (double) y[i] * y[i];
            return 10.0 * std::log10 (soma / (double) w + 1.0e-300);
        };
        const auto sem = comGate (2, nota, false), com = comGate (2, nota, true);
        double desvio = 0.0;
        for (double t = 0.2; t < 2.9; t += 0.1)   // até a guitarra estar a -63 dB (entre os dois limiares)
            desvio = juce::jmax (desvio, std::abs (janela (com, t) - janela (sem, t)));
        const double depoisSem = janela (sem, 3.5), depoisCom = janela (com, 3.5);
        std::printf ("      Gate do Lead: a nota que decai passa igual até -63 dB (desvio %.2f dB); depois, o chiado %.1f -> %.1f dBFS\n", desvio, depoisSem, depoisCom);
        verifica (desvio < 0.5 && depoisCom < depoisSem - 40.0, "amp nativo: o gate do Lead não corta o fim das notas e cala o chiado do pré quando se pára");

        // Histerese: com a guitarra a -63 dB (entre fechar, -66, e abrir, -60) fica como estava.
        Vec meio ((size_t) (2.0 * sr), 0.0f), depoisDeTocar ((size_t) (3.0 * sr), 0.0f);
        for (size_t i = 0; i < meio.size(); ++i)
            meio[i] = 0.000708f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr);
        for (size_t i = 0; i < depoisDeTocar.size(); ++i)
            depoisDeTocar[i] = (i < (size_t) sr ? 0.3f : 0.000708f) * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / sr);
        const auto fechado = comGate (2, meio, true), fechadoSem = comGate (2, meio, false);
        const auto aberto = comGate (2, depoisDeTocar, true), abertoSem = comGate (2, depoisDeTocar, false);
        const double dFechado = janela (fechado, 1.5) - janela (fechadoSem, 1.5), dAberto = janela (aberto, 2.5) - janela (abertoSem, 2.5);
        std::printf ("      Gate do Lead a -63 dB: sem ter aberto %.1f dB, depois de tocar %.1f dB (contra sem gate)\n", dFechado, dAberto);
        verifica (dFechado < -40.0 && std::abs (dAberto) < 0.5, "amp nativo: o gate do Lead tem histerese (entre os limiares não muda de estado)");
        verifica (comGate (0, nota, true) == comGate (0, nota, false), "amp nativo: o gate é só do Lead (no Clean e no Crunch não faz nada)");

        // v0.55: a cauda da nota. Uma corda solta sozinha no Lead A, Drive 10: com o gate antigo a nota estava a
        // -30 dB quando ele fechava, 7 dB em 50 ms; agora desce no máximo 5 dB em 50 ms e, depois, cala.
        {
            juce::AudioBuffer<float> cb (1, (int) (6.0 * sr));
            cb.clear();
            juce::Random rng (7);
            sintetica::dedilha (cb, sr, 0.0, 196.0, 6.0, 0.5f, 0.0f, rng);
            const Vec corda (cb.getReadPointer (0), cb.getReadPointer (0) + cb.getNumSamples());
            auto bt = botoes (10.0f);
            bt.gate = true;
            const auto y = corre (2, corda, sr, bloco, bt);
            const auto s2 = sustain (y, sr);
            double fim = 0.0, ref = 0.0;
            for (size_t i = (size_t) (0.05 * sr); i < (size_t) (0.15 * sr); ++i)
                ref = juce::jmax (ref, (double) std::abs (y[i]));
            for (size_t i = (size_t) (4.0 * sr); i < y.size(); ++i)
                fim = juce::jmax (fim, (double) std::abs (y[i]));
            const double fimDb = juce::Decibels::gainToDecibels (fim / ref, -300.0);
            std::printf ("      Gate do Lead A, Drive 10, cauda de uma corda solta: a descida mais rápida %.1f dB em 50 ms; depois de 4 s %.0f dB\n", s2.maxDesce, fimDb);
            verifica (s2.maxDesce < 5.0 && fimDb < -100.0, "amp nativo: o gate do Lead deixa morrer a cauda das notas (no máximo 5 dB em 50 ms) e cala depois");
        }
    }

    // 3. O aliasing com o Drive a 10 (4x de origem; 2x na poupança de CPU).
    {
        double pior = -300.0, pior2 = -300.0;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                for (double hz : { 3001.0, 4567.0 })
                {
                    pior = juce::jmax (pior, aliasingNativo (c, sr, hz, 10.0f, false, v));
                    const double a2 = aliasingNativo (c, sr, hz, 10.0f, true, v);
                    pior2 = juce::jmax (pior2, a2);
                }
        std::printf ("      Aliasing com o Drive a 10, o pior dos três canais (A e B): 4x %.1f dB, 2x %.1f dB\n", pior, pior2);
        verifica (pior < -65.0, "amp nativo: pouco aliasing a 4x com o Drive a 10 (abaixo de -65 dB com senos de 3 e 4,5 kHz)");
        verifica (pior2 < -52.0, "amp nativo: e na poupança de CPU (2x) abaixo de -52 dB (v0.45; antes -50)");
        // v0.45: no Crunch B o 2.º andar (o que desloca a polarização) vai a 4x também na poupança: o
        // aliasing a 2x desceu de -50 para perto de -60 dB.
        const double crunchB = juce::jmax (aliasingNativo (1, sr, 3001.0, 10.0f, true, 1), aliasingNativo (1, sr, 4567.0, 10.0f, true, 1));
        std::printf ("      Aliasing do Crunch B a 2x: %.1f dB\n", crunchB);
        verifica (crunchB < -58.0, "amp nativo: o Crunch B na poupança de CPU com aliasing abaixo de -58 dB (o andar da polarização a 4x)");

        // v0.55: o que se ouve (até aos 16 kHz) com notas agudas (Mi da casa 24 e uma oitava acima) e um
        // seno de 7,7 kHz: os andares que mais distorcem correm ao dobro (8x de origem, 4x na poupança).
        // Antes: 4x -75,6 dB no Crunch A e -69,7 no Crunch B; 7,7 kHz -64,5; 2x -59 no Crunch A.
        double notas4 = -300.0, notas2 = -300.0, agudo4 = -300.0;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                for (double hz : { 1318.5, 2637.0 })
                {
                    notas4 = juce::jmax (notas4, aliasingNativo (c, sr, hz, 10.0f, false, v, 16000.0));
                    notas2 = juce::jmax (notas2, aliasingNativo (c, sr, hz, 10.0f, true, v, 16000.0));
                }
                agudo4 = juce::jmax (agudo4, aliasingNativo (c, sr, 7777.0, 10.0f, false, v, 16000.0));
            }
        std::printf ("      Aliasing audível (até 16 kHz), Drive 10: notas agudas 4x %.1f dB, 2x %.1f dB; 7,7 kHz a 4x %.1f dB\n", notas4, notas2, agudo4);
        verifica (notas4 < -80.0 && agudo4 < -72.0, "amp nativo: com notas agudas e o Drive a 10, aliasing audível abaixo de -80 dB a 4x (e de -72 dB com um seno de 7,7 kHz)");
        verifica (notas2 < -66.0, "amp nativo: e na poupança de CPU abaixo de -66 dB com notas agudas (v0.55: os andares que distorcem mais a 4x)");
    }

    // 3b. A poupança de CPU (v0.42): só os andares que distorcem a 2x, o 1.º andar (e o Drive, e no
    // Clean o tone stack) à taxa de fora. Soa como a 4x (volume e oitavas até aos 8 kHz) e gasta menos.
    {
        auto oitavas = [&] (const Vec& y, double out[8])
        {
            const int ordem = 18, n = 1 << ordem;
            std::vector<float> f ((size_t) n * 2, 0.0f);
            for (int i = 0; i < juce::jmin (n, (int) y.size()); ++i)
                f[(size_t) i] = y[(size_t) i];
            juce::dsp::FFT (ordem).performFrequencyOnlyForwardTransform (f.data());
            const double bin = sr / n;
            int b = 0;
            for (double centro : { 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0 })
            {
                double e = 0.0;
                for (int k = (int) (centro / 1.414 / bin); k < juce::jmin (n / 2, (int) (centro * 1.414 / bin)); ++k)
                    e += (double) f[(size_t) k] * f[(size_t) k];
                out[b++] = 10.0 * std::log10 (e + 1.0e-30);
            }
        };
        double piorVol = 0.0, piorOitava = 0.0, pior16 = 0.0, soma4 = 0.0, soma2 = 0.0;
        std::printf ("      Poupança de CPU (us por bloco de 256, 4x / 2x; e a 2x contra a 4x: volume, a pior oitava até aos 8 kHz, a de 16 kHz):\n       ");
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                const auto y4 = corre (c, fraseVec (sr), sr, bloco, botoes (6.0f), false, v);
                const auto y2 = corre (c, fraseVec (sr), sr, bloco, botoes (6.0f), true, v);
                const double dv = volumeVec (y2, sr) - volumeVec (y4, sr);
                double o4[8], o2[8], po = 0.0;
                oitavas (y4, o4);
                oitavas (y2, o2);
                for (int k = 0; k < 7; ++k)
                    po = juce::jmax (po, std::abs (o2[k] - o4[k]));
                const double u4 = usPorBlocoNativo (c, sr, bloco, false, v), u2 = usPorBlocoNativo (c, sr, bloco, true, v);
                soma4 += u4;
                soma2 += u2;
                piorVol = juce::jmax (piorVol, std::abs (dv));
                piorOitava = juce::jmax (piorOitava, po);
                pior16 = juce::jmax (pior16, std::abs (o2[7] - o4[7]));
                std::printf (" %s %s %.0f/%.0f (%+.2f dB, %.2f dB, %+.2f dB)", nomes[c], v == 0 ? "A" : "B", u4, u2, dv, po, o2[7] - o4[7]);
            }
        std::printf ("\n");
        verifica (piorVol < 0.3 && piorOitava < 1.0, "amp nativo: na poupança de CPU soa como a 4x (volume ±0,3 dB, cada oitava até aos 8 kHz ±1 dB)");
        // v0.43: o 1.º andar, à taxa de fora, lê a curva direto (o anti-aliasing de 2.ª ordem apagava os 16 kHz, fs / 3).
        verifica (pior16 < 1.5, "amp nativo: na poupança de CPU a oitava dos 16 kHz fica a ±1,5 dB da 4x");
        // v0.52: 50 % (eram 47): com mais ganho, o 2.º andar dos dois Lead também vai a 4x na poupança (sem isso o
        // aliasing a 2x passava de -52 dB); no Windows do GitHub 45,8 % -> 47,9 %.
        verificaTempo (soma2 < 0.50 * soma4, "amp nativo: a poupança de CPU gasta menos de metade do que a 4x (só os andares que distorcem a 2x)");
    }

    // 4. O CPU (bloco de 256 a 48 kHz) contra o de um modelo NAM WaveNet standard.
    {
        const double nam = usPorBlocoNam ("wavenet_a1_standard.nam", sr, bloco);
        double pior = 0.0;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                pior = juce::jmax (pior, usPorBlocoNativo (c, sr, bloco, false, v));
        std::printf ("      CPU por bloco de 256: amp nativo (o pior canal e variação, 4x) %.1f us, NAM WaveNet standard %.1f us\n", pior, nam);
        verificaTempo (pior < 400.0 && pior < nam, "amp nativo: gasta menos do que um NAM WaveNet standard (e menos de 400 us por bloco de 256)");
    }

    // 5. No processador: o volume ao pé de um NAM, a latência, o estado e os presets, e a troca a tocar.
    {
        // O volume da frase sem cabine, com os botões de origem (Drive a 4), contra o modelo A1 standard.
        auto volumeProc = [&] (int canal, bool nativo)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "cab", 0.0f);
            liga (p, "amp", (float) canal);
            juce::String erro;
            if (nativo)
                p.setNativeAmp (canal, true);
            else
                p.loadNamModel (canal, juce::File (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam"), erro);
            p.prepareToPlay (sr, bloco);
            return sintetica::volumeK (processaFrase (p, sr, bloco), 0, sr);
        };
        const double nam = volumeProc (0, false);
        double pior = 0.0;
        juce::String txt;
        for (int c = 0; c < AN::numCanais; ++c)
        {
            const double v = volumeProc (c, true) - nam;
            txt << nomes[c] << " " << juce::String (v, 1) << "  ";
            pior = juce::jmax (pior, std::abs (v));
        }
        std::printf ("      Volume da frase (Drive 4, sem cabine) contra o NAM WaveNet standard: %s\n", txt.toRawUTF8());
        verifica (pior < 3.0, "amp nativo: o volume de cada canal fica perto do de um NAM (±3 dB): trocar não dá saltos");
    }
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const int antes = p.getLatencySamples();
        p.setNativeAmp (1, true);
        const int com = p.getLatencySamples();
        p.setNativeAmp (1, false);
        AN amp;
        amp.prepare (sr, bloco);
        std::printf ("      Latência: sem amp nativo %d, com %d amostras (a do amp nativo, %d, não se diz)\n", antes, com, amp.getLatency (false));
        verifica (com == antes && p.getLatencySamples() == antes && amp.getLatency (false) <= 8,
                  "amp nativo: ligá-lo não muda a latência dita ao anfitrião (a dele é de poucas amostras; sem saltos a trocar)");
    }
    {
        // v0.43: «Compensar a latência do amp nativo» (desligada por omissão). Ligada, a latência dita
        // passa a contar as amostras do amp nativo (6 a 4x; 4 a 2x, na poupança), com ou sem ele nos
        // canais; o som direto espera-as e o nativo fica onde estava.
        const auto ficheiro = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste latencia nativo.xml");
        ficheiro.deleteFile();
        struct Clique { int latencia = 0, pico = 0; };
        auto clique = [&] (bool nativo, bool compensa, bool leve)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 0.0f);
            liga (p, "cab", 0.0f);
            p.setAudioSettingsFile (ficheiro);
            p.setNativeLatencyCompensation (compensa);
            p.setPoupanca (leve);
            p.setNativeAmp (0, nativo);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int i = 0; i < 20; ++i) { buf.clear(); p.processBlock (buf, midi); }
            std::vector<float> saida;
            for (int b = 0; b < 4; ++b)
            {
                buf.clear();
                if (b == 0) buf.setSample (0, 0, 0.3f);
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
            const auto pico = std::max_element (saida.begin(), saida.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); });
            return Clique { p.getLatencySamples(), (int) std::distance (saida.begin(), pico) };
        };
        const auto dirSem = clique (false, false, false), dirCom = clique (false, true, false);
        const auto natSem = clique (true, false, false), natCom = clique (true, true, false);
        const auto natSemLeve = clique (true, false, true), natComLeve = clique (true, true, true);
        const auto dirSemLeve = clique (false, false, true), dirComLeve = clique (false, true, true);
        AN amp;
        amp.prepare (sr, bloco);
        const int lat4 = amp.getLatency (false), lat2 = amp.getLatency (true);
        std::printf ("      Compensar a latência do amp nativo: latência %d -> %d (nativo ligado %d -> %d; poupança %d -> %d); "
                     "clique direto %d -> %d, nativo %d -> %d, na poupança direto %d -> %d e nativo a 2x %d -> %d\n",
                     dirSem.latencia, dirCom.latencia, natSem.latencia, natCom.latencia, natSemLeve.latencia, natComLeve.latencia,
                     dirSem.pico, dirCom.pico, natSem.pico, natCom.pico, dirSemLeve.pico, dirComLeve.pico, natSemLeve.pico, natComLeve.pico);
        juce::XmlDocument doc (ficheiro);
        const auto xml = doc.getDocumentElement();
        ficheiro.deleteFile();
        verifica (natSem.latencia == dirSem.latencia && natSemLeve.latencia == dirSemLeve.latencia,
                  "amp nativo: sem a opção de compensar, a latência dita é a de sempre (o amp nativo não conta)");
        verifica (dirCom.latencia == dirSem.latencia + lat4 && natCom.latencia == dirCom.latencia
                      && dirComLeve.latencia == dirSemLeve.latencia + lat2 && natComLeve.latencia == dirComLeve.latencia,
                  "amp nativo: com a opção, a latência dita junta as amostras do amp nativo (6 a 4x, 4 a 2x na poupança), com ou sem ele no canal");
        verifica (dirCom.pico - dirSem.pico == lat4 && natCom.pico == natSem.pico
                      && dirComLeve.pico - dirSemLeve.pico == lat2 && natComLeve.pico == natSemLeve.pico,
                  "amp nativo: com a opção, o som direto espera o amp nativo (4x e 2x) e o nativo fica onde estava (alinhados)");
        verifica (xml != nullptr && xml->getBoolAttribute ("compensarAmpNativo", false) == true,
                  "amp nativo: a opção de compensar a latência fica guardada no ficheiro das definições de áudio");
    }
    {
        // O estado do plugin guarda a escolha; um estado antigo (sem "nativoN") abre com o NAM.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        juce::MemoryBlock antigo;
        p.getStateInformation (antigo);
        p.setNativeAmp (2, true);
        juce::MemoryBlock novo;
        p.getStateInformation (novo);

        BactoneProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bloco);
        q.prepareToPlay (sr, bloco);
        q.setStateInformation (novo.getData(), (int) novo.getSize());
        const bool guardou = q.isNativeAmp (2) && ! q.isNativeAmp (0) && ! q.isNativeAmp (1);
        q.setStateInformation (antigo.getData(), (int) antigo.getSize());
        verifica (guardou && ! q.isNativeAmp (2), "amp nativo: guarda-se no estado do plugin; um estado de antes abre sem ele");

        // Escolher um modelo NAM ou «sem modelo» desliga-o; o modelo que estava volta.
        poeModeloNeutro (q, 0);
        q.setNativeAmp (0, true);
        const bool modeloFica = q.getNamModelFile (0) != juce::File();
        q.setNativeAmp (0, false);
        q.setNativeAmp (0, true);
        poeModeloNeutro (q, 0);
        const bool desligaNoNam = ! q.isNativeAmp (0);
        q.setNativeAmp (1, true);
        q.clearNamModel (1);
        verifica (modeloFica && desligaNoNam && ! q.isNativeAmp (1), "amp nativo: escolher um modelo NAM ou o som direto desliga-o (o modelo do canal fica carregado)");
    }
    {
        // No processador: o chiado sai do amp nativo sem guitarra e o gate (que fecha à saída do amp)
        // corta-o; a 0, a saída fica em silêncio digital.
        auto saida = [&] (float chiado, bool gate)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", 2.0f);
            liga (p, "gain", 8.0f);
            liga (p, "amp_hiss", chiado);
            liga (p, "gate_on", gate ? 1.0f : 0.0f);
            p.setNativeAmp (2, true);
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double soma = 0.0, pico = 0.0;
            int n = 0;
            for (int b = 0; b < (int) (2.0 * sr / bloco); ++b)
            {
                buf.clear();
                p.processBlock (buf, midi);
                if (b > (int) (sr / bloco))
                    for (int i = 0; i < bloco; ++i, ++n)
                    {
                        soma += (double) buf.getSample (0, i) * buf.getSample (0, i);
                        pico = juce::jmax (pico, (double) std::abs (buf.getSample (0, i)));
                    }
            }
            return std::pair<double, double> { 10.0 * std::log10 (soma / n + 1.0e-300), pico };
        };
        const auto [aberto, pa] = saida (10.0f, false);
        const auto [fechado, pf] = saida (10.0f, true);
        const auto [nada, pn] = saida (0.0f, false);
        juce::ignoreUnused (pa, pf);
        std::printf ("      Chiado no processador (Lead, Drive 8, sem guitarra): %.1f dBFS sem gate, %.1f com o gate; com 0: pico %.1g\n", aberto, fechado, pn);
        // Com 0, silêncio: abaixo de -140 dBFS (no Windows o MSVC deixa restos de 1e-38; em Linux sai 0).
        verifica (aberto > -90.0 && fechado < aberto - 20.0 && pn < 1.0e-7,
                  "amp nativo: o chiado passa pelo resto do som e o gate corta-o; com 0 sai silêncio (abaixo de -140 dBFS)");
    }
    {
        // A variação (v0.42): guarda-se no estado e nos presets ("nativoVarN", só a B); um estado ou um
        // preset de antes abre com a A; os presets de fábrica deixam-na como está.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        juce::MemoryBlock antigo;
        p.getStateInformation (antigo);
        const bool semPropriedade = ! p.params.state.hasProperty ("nativoVar0") && p.getNativeVariant (0) == 0;
        p.setNativeAmp (2, true);
        p.setNativeVariant (2, 1);
        juce::MemoryBlock novo;
        p.getStateInformation (novo);
        BactoneProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bloco);
        q.prepareToPlay (sr, bloco);
        q.setStateInformation (novo.getData(), (int) novo.getSize());
        const bool guardou = q.getNativeVariant (2) == 1 && q.getNativeVariant (0) == 0 && q.getNativeVariant (1) == 0;
        q.setStateInformation (antigo.getData(), (int) antigo.getSize());
        const bool antigoA = q.getNativeVariant (2) == 0;

        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste amp nativo variacao");
        pasta.deleteRecursively();
        q.presets.setFolder (pasta);
        q.presets.createFactoryPresetsIfEmpty();
        q.setNativeAmp (1, true);
        q.setNativeVariant (1, 1);
        q.savePreset ("Com B");
        q.setNativeVariant (1, 0);
        q.savePreset ("Com A");
        q.presets.load ("Com B");
        const bool presetB = q.getNativeVariant (1) == 1;
        q.presets.load ("Com A");
        const bool presetA = q.getNativeVariant (1) == 0;
        q.setNativeVariant (1, 1);
        q.presets.load ("Clean Brilhante");
        const bool fabricaFica = q.getNativeVariant (1) == 1 && q.isNativeAmp (1);
        pasta.deleteRecursively();
        verifica (semPropriedade && guardou && antigoA && presetB && presetA && fabricaFica,
                  "amp nativo: a variação A/B guarda-se no estado e nos presets; os de antes abrem com a A e os de fábrica deixam-na");
    }
    {
        // Presets: um preset com modelos e sem amp nativo abre com o NAM; um preset de fábrica (sem
        // modelos) deixa os canais como estão, também o amp nativo; um preset gravado com ele traz-no.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste amp nativo");
        pasta.deleteRecursively();
        p.presets.setFolder (pasta);
        poeModeloNeutro (p, 0);
        p.savePreset ("Com NAM");
        p.setNativeAmp (1, true);
        p.savePreset ("Com nativo");
        p.presets.load ("Com NAM");
        const bool comNam = ! p.isNativeAmp (1) && p.getNamModelFile (0) != juce::File();
        p.presets.load ("Com nativo");
        const bool comNativo = p.isNativeAmp (1);
        const auto fabrica = PresetManager::factoryNames();
        bool fabricaFica = true;
        if (! fabrica.isEmpty())
        {
            p.presets.createFactoryPresetsIfEmpty();
            p.presets.load (fabrica[0]);
            fabricaFica = p.isNativeAmp (1);
        }
        verifica (comNam && comNativo && fabricaFica, "amp nativo: os presets antigos abrem com o NAM; os de fábrica deixam o canal como está; um preset guarda-o");
        pasta.deleteRecursively();
    }
    {
        // Os presets de fábrica com o amp nativo (v0.42) ligam-no no canal que escolhem (o do
        // "amp") e deixam o resto como estava: o modelo NAM desse canal fica carregado e os outros
        // canais não mudam. O ficheiro não traz o "nativoN" (só a marca de fábrica), e o estado
        // depois de carregar já não traz a marca: gravado, fica um preset normal com o nativo.
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste amp nativo fabrica");
        pasta.deleteRecursively();
        bool algum = false, ligam = true, modeloFica = true, outrosFicam = true, semMarca = true, ficheiroLimpo = true;
        for (const auto& f : PresetManager::factoryList())
        {
            if (f.nativo < 0)
                continue;
            algum = true;
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            p.prepareToPlay (sr, bloco);
            p.presets.setFolder (pasta);
            p.presets.createFactoryPresetsIfEmpty();
            poeModeloNeutro (p, f.nativo);
            const auto modelo = p.getNamModelFile (f.nativo);
            if (auto xml = juce::XmlDocument::parse (pasta.getChildFile (juce::String (f.name) + ".bactone")))
                ficheiroLimpo = ficheiroLimpo && ! xml->hasAttribute ("nativo" + juce::String (f.nativo))
                                && xml->getIntAttribute ("nativoFabrica", -1) == f.nativo;
            else
                ficheiroLimpo = false;
            p.presets.load (f.name);
            ligam = ligam && p.isNativeAmp (f.nativo)
                    && (int) std::lround (p.params.getRawParameterValue ("amp")->load()) == f.nativo;
            modeloFica = modeloFica && modelo != juce::File() && p.getNamModelFile (f.nativo) == modelo;
            for (int c = 0; c < 3; ++c)
                if (c != f.nativo)
                    outrosFicam = outrosFicam && ! p.isNativeAmp (c);
            semMarca = semMarca && ! p.params.state.hasProperty ("nativoFabrica");
            // Outro preset de fábrica a seguir (sem nativo) deixa o canal como está.
            p.presets.load ("Clean Brilhante");
            ligam = ligam && p.isNativeAmp (f.nativo);
        }
        verifica (algum && ligam && modeloFica && outrosFicam && semMarca && ficheiroLimpo,
                  "amp nativo: os presets de fábrica com ele ligam-no no canal deles e deixam modelos e outros canais como estavam");
        pasta.deleteRecursively();
    }
    {
        // Trocar NAM <-> Nativo a tocar não estala: o maior salto entre amostras seguidas, com um Lá
        // grave a passar e a troca de 50 em 50 blocos, contra o maior salto sem trocar.
        auto maiorSalto = [&] (bool trocar, bool nativo, bool variacao = false, int variante = 0, int boost = -1)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "cab", 0.0f);
            liga (p, "gate_on", 0.0f);
            poeModeloNeutro (p, 0);
            p.setNativeAmp (0, nativo);
            p.setNativeVariant (0, variante);
            if (boost >= 0)
            {
                liga (p, "amp_boost", (float) boost);
                liga (p, "amp_boost_level", 12.0f);
            }
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            float salto = 0.0f, antes = 0.0f;
            for (int b = 0; b < 600; ++b)
            {
                if (trocar && b > 0 && b % 50 == 0)
                {
                    if (boost >= 0)
                        liga (p, "amp_boost", (b / 50) % 2 == 0 ? (float) boost : (float) (1 - boost));
                    else if (variacao)
                        p.setNativeVariant (0, 1 - p.getNativeVariant (0));
                    else
                        p.setNativeAmp (0, ! p.isNativeAmp (0));
                }
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (b * bloco + i) / sr));
                buf.clear (1, 0, bloco);
                p.processBlock (buf, midi);
                midi.clear();
                for (int i = 0; i < bloco; ++i)
                {
                    const float y = buf.getSample (0, i);
                    if (b > 20)
                        salto = juce::jmax (salto, std::abs (y - antes));
                    antes = y;
                }
            }
            return salto;
        };
        const float semNam = maiorSalto (false, false), semNativo = maiorSalto (false, true), com = maiorSalto (true, false);
        const float semB = maiorSalto (false, true, false, 1), comAB = maiorSalto (true, true, true);
        std::printf ("      Maior salto a trocar A <-> B %.4f (sem trocar: A %.4f, B %.4f)\n", comAB, semNativo, semB);
        verifica (comAB < 1.5f * juce::jmax (semNativo, semB), "amp nativo: trocar a variação A <-> B a tocar não estala (crossfade)");
        const float boostSem = maiorSalto (false, true, false, 0, 1), boostTroca = maiorSalto (true, true, false, 0, 1);
        std::printf ("      Maior salto a ligar e desligar o boost %.4f (sempre ligado %.4f)\n", boostTroca, boostSem);
        verifica (boostTroca < 1.5f * boostSem, "amp nativo: ligar e desligar o boost a tocar não estala (rampa de 10 ms)");
        std::printf ("      Maior salto a trocar NAM <-> Nativo %.4f (sem trocar: NAM %.4f, nativo %.4f)\n", com, semNam, semNativo);
        verifica (com < 1.5f * juce::jmax (semNam, semNativo), "amp nativo: trocar NAM <-> Nativo a tocar não estala (crossfade)");
    }
    // v0.45: o amp mais perto de um verdadeiro. Cada medida com e sem (ver docs/dsp/05-amp-nativo.md).
    {
        const char* vn[] = { "A", "B" };
        // 1. O seguidor de cátodo antes do tone stack (Crunch e Lead): mais 2.º harmónico (a saturação
        // assimétrica: corta mais cedo a descer) e o mesmo volume.
        bool maisH2 = true, mesmoVolume = true;
        for (int c = 1; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                double h2[2], vol[2];
                for (int com = 0; com < 2; ++com)
                {
                    auto prep = [com] (AN& a) { a.semSeguidor (com == 0); };
                    h2[com] = harmonico (correCom (c, v, seno (sr, 220.0, 1.0, 0.5f), sr, bloco, botoes (4.0f), false, prep), sr, 220.0, 2);
                    vol[com] = volumeVec (correCom (c, v, fraseVec (sr), sr, bloco, botoes (4.0f), false, prep), sr);
                }
                std::printf ("      Seguidor de cátodo, %s %s (D4): H2 %.1f -> %.1f dB, volume %.2f -> %.2f\n", nomes[c], vn[v], h2[0], h2[1], vol[0], vol[1]);
                maisH2 = maisH2 && h2[1] > h2[0] + 1.0;
                mesmoVolume = mesmoVolume && std::abs (vol[1] - vol[0]) < 1.0;
            }
        verifica (maisH2 && mesmoVolume, "amp nativo: o seguidor de cátodo (Crunch e Lead) junta 2.º harmónico (+1 dB) sem mudar o volume (1 dB)");

        // 2. O retificador: a válvula cede mais com a nota forte (o nível do fim dela e o do ataque
        // descem); o volume da frase fica a menos de 1 dB.
        bool cede = true, volRet = true;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                const auto d = sagDe (c, v, sr, bloco, 0, 8.0f), t = sagDe (c, v, sr, bloco, 1, 8.0f);
                AN::Botoes b = botoes (4.0f);
                const double v0 = volumeVec (correCom (c, v, fraseVec (sr), sr, bloco, b, false, nullptr), sr);
                b.retificador = 1;
                const double v1 = volumeVec (correCom (c, v, fraseVec (sr), sr, bloco, b, false, nullptr), sr);
                std::printf ("      Retificador, %s %s (D8): díodos ataque %.2f, fim %.2f; válvula %.2f, %.2f dB; volume D4 %+.2f dB\n",
                             nomes[c], vn[v], d.ataque, d.forte, t.ataque, t.forte, v1 - v0);
                cede = cede && t.forte < d.forte - 0.3 && t.ataque < d.ataque - 0.3;
                volRet = volRet && std::abs (v1 - v0) < 1.0;
            }
        verifica (cede && volRet, "amp nativo: o retificador de válvula cede mais (ataque e nota forte 0,3 dB abaixo) e o volume fica (1 dB)");

        // 3. Os tipos de potência: o volume do canal (1 dB); o britânico distorce mais, o americano menos e
        // o classe A pequeno tem mais 2.º harmónico.
        bool volTipos = true, britanico = true, americano = true, classeA = true;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                double vol[AN::numTiposPotencia], thd[AN::numTiposPotencia], h2[AN::numTiposPotencia];
                for (int t = 0; t < AN::numTiposPotencia; ++t)
                {
                    AN::Botoes b = botoes (4.0f);
                    b.tipoPotencia = t;
                    vol[t] = volumeVec (correCom (c, v, fraseVec (sr), sr, bloco, b, false, nullptr), sr);
                    const auto y = correCom (c, v, seno (sr, 220.0, 1.0, 0.5f), sr, bloco, b, false, nullptr);
                    thd[t] = harmonico (y, sr, 220.0, 0);
                    h2[t] = harmonico (y, sr, 220.0, 2);
                    volTipos = volTipos && std::abs (vol[t] - vol[0]) < 1.0;
                }
                std::printf ("      Tipos de potência, %s %s (D4): THD %.1f / %.1f / %.1f / %.1f, H2 %.1f / %.1f / %.1f / %.1f dB\n", nomes[c], vn[v],
                             thd[0], thd[1], thd[2], thd[3], h2[0], h2[1], h2[2], h2[3]);
                std::printf ("      Tipos de potência, %s %s (D4): volume em relação ao do canal %+.2f / %+.2f / %+.2f dB\n", nomes[c], vn[v],
                             vol[1] - vol[0], vol[2] - vol[0], vol[3] - vol[0]);
                britanico = britanico && thd[1] > thd[0];
                americano = americano && thd[2] < thd[0];
                classeA = classeA && h2[3] > h2[0] + 1.5;
            }
        verifica (volTipos, "amp nativo: os tipos de potência ficam com o volume do canal (1 dB, Drive 4)");
        verifica (britanico && americano && classeA,
                  "amp nativo: o britânico distorce mais do que o do canal, o americano menos, e o classe A pequeno tem mais 2.º harmónico");

        // 6. O toque: a mesma nota fraca (-14 dB) e forte. O Clean responde mais do que o Crunch e este mais
        // do que o Lead (a média de A e B, a diferença de nível à saída, Drive 4).
        double resposta[AN::numCanais] {};
        for (int c = 0; c < AN::numCanais; ++c)
        {
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                const auto t = toque (c, v, sr, bloco, 4.0f);
                std::printf ("      Toque, %s %s (D4): forte - fraco %.1f dB (a entrada muda 14), harmónicos a mais %.1f dB\n", nomes[c], vn[v], t.nivel, t.harmonicos);
                resposta[c] += 0.5 * t.nivel;
            }
        }
        verifica (resposta[0] > resposta[1] + 2.0 && resposta[1] > resposta[2] + 2.0,
                  "amp nativo: o toque — o Clean responde mais à palhetada do que o Crunch, e este mais do que o Lead (2 dB)");
    }
    {
        // v0.45: trocar o tipo de potência e o retificador a tocar não estala (crossfade de 40 ms entre
        // dois andares de potência): o maior salto entre amostras seguidas, contra o pior sem trocar.
        auto maiorSalto = [&] (int canal, const char* param, int fixo, int quantos)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "cab", 0.0f);
            liga (p, "gate_on", 0.0f);
            poeModeloNeutro (p, 0);
            liga (p, "amp", (float) canal);
            p.setNativeAmp (canal, true);
            liga (p, param, (float) juce::jmax (0, fixo));
            p.prepareToPlay (sr, bloco);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            float salto = 0.0f, antes = 0.0f;
            for (int b = 0; b < 600; ++b)
            {
                if (fixo < 0 && b > 0 && b % 37 == 0)
                    liga (p, param, (float) ((b / 37) % quantos));
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * (b * bloco + i) / sr));
                buf.clear (1, 0, bloco);
                p.processBlock (buf, midi);
                midi.clear();
                for (int i = 0; i < bloco; ++i)
                {
                    const float y = buf.getSample (0, i);
                    if (b > 20)
                        salto = juce::jmax (salto, std::abs (y - antes));
                    antes = y;
                }
            }
            return salto;
        };
        bool semEstalos = true;
        for (int canal = 0; canal < AN::numCanais; ++canal)
            for (auto [param, quantos] : { std::pair<const char*, int> { "amp_power_type", AN::numTiposPotencia },
                                           std::pair<const char*, int> { "amp_rectifier", AN::numRetificadores } })
            {
                float sem = 0.0f;
                for (int t = 0; t < quantos; ++t)
                    sem = juce::jmax (sem, maiorSalto (canal, param, t, quantos));
                const float com = maiorSalto (canal, param, -1, quantos);
                std::printf ("      Maior salto a trocar %s no canal %d: %.4f (sem trocar, o pior: %.4f)\n", param, canal, com, sem);
                semEstalos = semEstalos && com < 1.5f * sem;
            }
        verifica (semEstalos, "amp nativo: trocar o tipo de potência e o retificador a tocar não estala (crossfade)");
    }
   #if TONEDRAW_CONTA_RESERVAS
    {
        // O processBlock com o amp nativo nos três canais e a trocar NAM <-> Nativo e de canal não
        // reserva memória (o setNativeAmp é da thread da interface: fica fora da contagem).
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        poeModeloNeutro (p, 0);
        p.prepareToPlay (sr, bloco);
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        int reservas = 0;
        for (int b = 0; b < 400; ++b)
        {
            if (b % 40 == 0)
                p.setNativeAmp ((b / 40) % 3, (b / 40) % 2 == 0);
            if (b % 30 == 15)
                p.setNativeVariant ((b / 30) % 3, (b / 60) % 2);
            if (b % 100 == 50)
                liga (p, "amp", (float) ((b / 100) % 3));
            if (b % 25 == 10)
            {
                liga (p, "amp_boost", (float) ((b / 25) % 2));
                liga (p, "amp_gate", (float) ((b / 50) % 2));
                liga (p, "amp_hiss", (float) ((b / 25) % 3) * 5.0f);
                liga (p, "amp_hum", (float) ((b / 75) % 2) * 10.0f);
                liga (p, "amp_power_type", (float) ((b / 25) % AN::numTiposPotencia));   // v0.45
                liga (p, "amp_rectifier", (float) ((b / 50) % 2));
            }
            for (int i = 0; i < bloco; ++i)
                buf.setSample (0, i, 0.2f * (float) std::sin (0.05 * (b * bloco + i)));
            reservasFeitas = 0;
            contaReservas = true;
            p.processBlock (buf, midi);
            contaReservas = false;
            reservas += reservasFeitas;
        }
        verifica (reservas == 0, "amp nativo: o processBlock com ele (e a trocar NAM <-> Nativo) não reserva memória na thread de áudio");
    }

    // v0.54: a resposta à palhetada (o utilizador: «falta ataque na palhetada, sobretudo com mais ganho»).
    // Com o Drive a 10, em todos os canais, o golpe sobressai da nota (antes 3 a 4 dB) e palhetar mais
    // forte sai mais alto (antes até -1,8 dB no Crunch B).
    {
        const auto x = powerChord (sr);
        double piorPico = 100.0, piorToque = 100.0, piorBrilho = 100.0;
        juce::String txt;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
            {
                const auto at = mede (corre (c, x, sr, bloco, botoes (10.0f), false, v), sr);
                const double pico = at.pico;
                piorBrilho = juce::jmin (piorBrilho, at.brilho);
                const double tq = toqueV (c, v, sr, bloco, 10.0f);
                txt << nomes[c] << (v == 0 ? " A " : " B ") << juce::String (pico, 1) << "/" << juce::String (tq, 1) << "  ";
                piorPico = juce::jmin (piorPico, pico);
                piorToque = juce::jmin (piorToque, tq);
            }
        std::printf ("      Drive 10, golpe contra a nota / forte contra fraco (dB): %s\n", txt.toRawUTF8());
        verifica (piorPico > 4.5, "amp nativo: com o Drive a 10 o golpe da palheta sobressai da nota (4,5 dB ou mais em todos os canais)");
        verifica (piorToque > 0.8, "amp nativo: com o Drive a 10 palhetar mais forte sai mais alto em todos os canais");
        // O estalo: os 2 a 6 kHz do golpe acima dos da nota (antes 0,3 dB no Lead B e 1,4 no Crunch B).
        std::printf ("      Drive 10, o estalo do golpe (2-6 kHz contra a nota), o pior canal: %.1f dB\n", piorBrilho);
        verifica (piorBrilho > 1.2, "amp nativo: com o Drive a 10 o golpe da palheta tem mais agudos do que a nota (o estalo, 1,2 dB ou mais)");
        // E o volume do Drive 5 ao 10 sobe pouco (o Clean A subia 10 dB e ia parar ao limitador da saída).
        double piorSubida = 0.0;
        for (int c = 0; c < AN::numCanais; ++c)
            for (int v = 0; v < AN::numVariantes; ++v)
                piorSubida = juce::jmax (piorSubida, volumeNativo (c, sr, bloco, 10.0f, v) - volumeNativo (c, sr, bloco, 5.0f, v));
        std::printf ("      Volume do Drive 5 ao 10, o canal que mais sobe: %+.1f dB\n", piorSubida);
        verifica (piorSubida < 4.0, "amp nativo: do Drive 5 ao 10 o volume sobe menos de 4 dB em todos os canais (o golpe não vai parar ao limitador)");
    }
   #endif
}
