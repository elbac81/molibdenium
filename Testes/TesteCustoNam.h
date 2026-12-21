#pragma once

// Quanto CPU gasta cada tipo de modelo NAM (v0.77, plano do «melhor leitor de NAM»): A2 Full e
// Lite, e os A1 Standard, Lite, Feather e Nano, com blocos de 32 a 256 amostras, a 1x e a 2x
// (sobreamostragem) e, onde houver, nos dois motores (o normal e a DLL AVX2). Os A1 que não vêm
// nos exemplos do NAM fazem-se aqui com a arquitetura do treinador oficial e pesos ao acaso: o
// custo depende da arquitetura, não dos pesos. Inclui-se no Teste.cpp (precisa de 'verifica').
//
// BactoneTeste --custo-nam: a tabela toda (uns 2 min). Nos testes normais: só confere que os
// modelos gerados carregam e dão som, e imprime uma linha curta.

#include "../Source/NamModel.h"
#include "../Source/NamMotor.h"
#include <random>

namespace testeCustoNam
{
    // Uma "layer array" de um WaveNet A1, como no .nam do treinador.
    struct Camada { int entrada, canais, cabeca; std::vector<int> dilatacoes; bool biasCabeca; };

    // Pesos de uma layer array (a ordem não interessa aqui, só o número): mudar de canais, por
    // cada camada a convolução (kernel 3, com bias), a mistura da condição e o 1x1 (com bias), e
    // a cabeça. Confere com o wavenet_a1_standard.nam dos exemplos (13 802 com o head_scale).
    int pesosDe (const Camada& c)
    {
        const int k = 3;
        int n = c.entrada * c.canais;
        n += (int) c.dilatacoes.size() * (k * c.canais * c.canais + c.canais + c.canais + c.canais * c.canais + c.canais);
        n += c.canais * c.cabeca + (c.biasCabeca ? c.cabeca : 0);
        return n;
    }

    int pesosDe (const std::vector<Camada>& camadas)
    {
        int n = 1;   // o head_scale
        for (const auto& c : camadas)
            n += pesosDe (c);
        return n;
    }

    // As arquiteturas A1 do treinador oficial: 'canais' e 'cabeca' de cada uma das duas camadas.
    std::vector<Camada> arquiteturaA1 (int c1, int h1, int c2, bool standard)
    {
        const std::vector<int> d10 { 1, 2, 4, 8, 16, 32, 64, 128, 256, 512 };
        const std::vector<int> d7 { 1, 2, 4, 8, 16, 32, 64 };
        const std::vector<int> d13 { 128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512 };
        return { { 1, c1, h1, standard ? d10 : d7, false }, { c1, c2, 1, standard ? d10 : d13, true } };
    }

    juce::File criaWaveNet (const juce::File& destino, const std::vector<Camada>& camadas)
    {
        juce::Array<juce::var> layers;
        for (const auto& c : camadas)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("input_size", c.entrada);
            o->setProperty ("condition_size", 1);
            o->setProperty ("head_size", c.cabeca);
            o->setProperty ("channels", c.canais);
            o->setProperty ("kernel_size", 3);
            juce::Array<juce::var> d;
            for (int x : c.dilatacoes) d.add (x);
            o->setProperty ("dilations", d);
            o->setProperty ("activation", "Tanh");
            o->setProperty ("gated", false);
            o->setProperty ("head_bias", c.biasCabeca);
            layers.add (juce::var (o));
        }
        auto* config = new juce::DynamicObject();
        config->setProperty ("layers", layers);
        config->setProperty ("head", juce::var());
        config->setProperty ("head_scale", 0.02);

        // Pesos pequenos e fixos (a mesma semente sempre): o modelo fica estável e o som finito.
        std::mt19937 gerador (1234);
        std::normal_distribution<double> normal (0.0, 0.15);
        const int n = pesosDe (camadas);
        juce::String pesos;
        pesos.preallocateBytes ((size_t) n * 10);
        for (int i = 0; i < n; ++i)
            pesos << juce::String (normal (gerador), 5) << (i + 1 < n ? "," : "");

        // O JSON escreve-se à mão para os pesos (um juce::var com 14 000 números é lento).
        auto* modelo = new juce::DynamicObject();
        modelo->setProperty ("version", "0.5.4");
        modelo->setProperty ("architecture", "WaveNet");
        modelo->setProperty ("sample_rate", 48000);
        modelo->setProperty ("config", juce::var (config));
        modelo->setProperty ("weights", "@PESOS@");
        auto texto = juce::JSON::toString (juce::var (modelo), true);
        texto = texto.replace ("\"@PESOS@\"", "[" + pesos + "]");
        destino.getParentDirectory().createDirectory();
        destino.replaceWithText (texto);
        return destino;
    }

    struct Modelo { juce::String nome; juce::File ficheiro; bool lite; };

    std::vector<Modelo> modelos (const juce::File& pasta)
    {
        const juce::File exemplos (BACTONE_NAM_EXEMPLOS);
        return {
            { "A2 Full",     exemplos.getChildFile ("A2.nam"), false },
            { "A2 Lite",     exemplos.getChildFile ("A2.nam"), true },
            { "A1 Standard", exemplos.getChildFile ("wavenet_a1_standard.nam"), false },
            { "A1 Lite",     criaWaveNet (pasta.getChildFile ("a1-lite.nam"), arquiteturaA1 (12, 6, 6, false)), false },
            { "A1 Feather",  criaWaveNet (pasta.getChildFile ("a1-feather.nam"), arquiteturaA1 (8, 4, 4, false)), false },
            { "A1 Nano",     criaWaveNet (pasta.getChildFile ("a1-nano.nam"), arquiteturaA1 (4, 2, 2, false)), false },
            { "Limpo WN",    exemplos.getChildFile ("wavenet.nam"), false },   // dos exemplos: um amp limpo (WaveNet)
            { "Limpo LSTM",  exemplos.getChildFile ("lstm.nam"), false },      // e um LSTM limpo
        };
    }

    // Um sinal parecido com uma guitarra (notas com ataque e decaimento), sempre o mesmo.
    std::vector<float> sinal (int n, double taxa)
    {
        std::vector<float> x ((size_t) n);
        const double notas[] = { 82.4, 110.0, 146.8, 196.0 };
        for (int i = 0; i < n; ++i)
        {
            const double t = i / taxa;
            const int nota = (int) (t / 0.5) % 4;
            const double tn = std::fmod (t, 0.5);
            const double f = notas[nota];
            x[(size_t) i] = (float) (0.3 * std::exp (-tn * 4.0)
                                     * (std::sin (2.0 * juce::MathConstants<double>::pi * f * t)
                                        + 0.4 * std::sin (2.0 * juce::MathConstants<double>::pi * 2.0 * f * t)));
        }
        return x;
    }

    // Percentagem do tempo real (de um núcleo) que 'processa' gasta com o áudio de 'segundos', em
    // blocos de 'bloco'. A melhor de 'vezes' corridas (as outras apanham o PC ocupado).
    template <typename F>
    double percentagem (F&& processa, int bloco, double segundos, int vezes, double taxa = 48000.0)
    {
        const int n = (int) (segundos * taxa);
        const auto x = sinal (n, taxa);
        std::vector<float> buffer ((size_t) bloco);
        double melhor = 1.0e9;
        for (int v = 0; v < vezes; ++v)
        {
            const auto inicio = juce::Time::getHighResolutionTicks();
            for (int i = 0; i + bloco <= n; i += bloco)
            {
                std::copy (x.begin() + i, x.begin() + i + bloco, buffer.begin());
                processa (buffer.data(), bloco);
            }
            const double s = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - inicio);
            melhor = juce::jmin (melhor, s);
        }
        return 100.0 * melhor / segundos;
    }

    // O modelo como o programa o corre (NamModel: sobreamostragem, normalização), no motor que o
    // programa escolhe.
    double custoPrograma (const Modelo& m, int bloco, int fases, double segundos, int vezes)
    {
        juce::String erro;
        auto modelo = NamModel::load (m.ficheiro, 48000.0, bloco, erro, fases, m.lite);
        if (modelo == nullptr)
            return -1.0;
        return percentagem ([&] (float* d, int n) { modelo->process (d, n); }, bloco, segundos, vezes);
    }

    // O motor sozinho, à taxa do modelo (sem reamostrar).
    double custoMotor (const Modelo& m, nam_motor::Motor motor, int bloco, double segundos, int vezes, bool& noMotorPedido)
    {
        juce::String erro;
        auto modelo = nam_motor::carrega (m.ficheiro, erro, motor, m.lite ? 0.0 : 1.0);
        if (modelo == nullptr)
            return -1.0;
        noMotorPedido = modelo->motor() == motor;
        modelo->reset (48000.0, bloco);
        std::vector<float> saida ((size_t) bloco);
        return percentagem ([&] (float* d, int n) { modelo->process (d, saida.data(), n); }, bloco, segundos, vezes);
    }

    // O aliasing de um modelo: um seno de 2994 Hz (511 caixas de 48000/8192 Hz: períodos inteiros na
    // janela, e o que dobra de cima cai fora dos múltiplos de 511) com amplitude 'amp'. Depois de
    // 0,3 s a assentar, a energia fora dos harmónicos (e da tensão contínua) contra a total, em dB.
    double aliasingDb (const juce::File& ficheiro, bool lite, int fases, float amp)
    {
        juce::String erro;
        const int bloco = 64, n = 8192, k = 511, antes = 14400;
        auto modelo = NamModel::load (ficheiro, 48000.0, bloco, erro, fases, lite);
        if (modelo == nullptr)
            return 0.0;
        const int total = antes + n + bloco;
        std::vector<float> x ((size_t) total);
        for (int i = 0; i < total; ++i)
            x[(size_t) i] = amp * (float) std::sin (juce::MathConstants<double>::twoPi * k * i / (double) n);
        for (int i = 0; i + bloco <= total; i += bloco)
            modelo->process (x.data() + i, bloco);
        const float* y = x.data() + antes;
        double media = 0.0;
        for (int i = 0; i < n; ++i) media += y[i];
        media /= n;
        double totalE = 0.0;
        for (int i = 0; i < n; ++i) totalE += (y[i] - media) * (y[i] - media);
        // Goertzel em cada harmónico abaixo do Nyquist: |X|² / (n/2) é a energia dele.
        double harmonicos = 0.0;
        for (int h = 1; h * k < n / 2; ++h)
        {
            const double w = juce::MathConstants<double>::twoPi * h * k / n, c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double s0 = (y[i] - media) + c * s1 - s2;
                s2 = s1;
                s1 = s0;
            }
            harmonicos += (s1 * s1 + s2 * s2 - c * s1 * s2) / (n / 2.0);
        }
        const double resto = juce::jmax (1.0e-30, totalE - harmonicos);
        return 10.0 * std::log10 (resto / juce::jmax (1.0e-30, totalE));
    }

    // Nos testes normais: os modelos gerados carregam e dão som; uma linha com o custo a 64.
    void testes (const juce::File& pasta)
    {
        verifica (pesosDe (arquiteturaA1 (16, 8, 8, true)) == 13802,
                  "custo NAM: a conta dos pesos dá os 13 802 do wavenet_a1_standard.nam dos exemplos");
        juce::String linha;
        for (const auto& m : modelos (pasta))
        {
            juce::String erro;
            auto modelo = NamModel::load (m.ficheiro, 48000.0, 64, erro, 1, m.lite);
            verifica (modelo != nullptr, ("custo NAM: o modelo " + m.nome + " carrega").toRawUTF8());
            if (modelo == nullptr)
            {
                std::printf ("      %s: %s\n", m.nome.toRawUTF8(), erro.toRawUTF8());
                continue;
            }
            auto x = sinal (4800, 48000.0);
            for (int i = 0; i < 4800; i += 64)
                modelo->process (x.data() + i, 64);
            bool finito = true;
            float pico = 0.0f;
            for (float v : x) { finito = finito && std::isfinite (v); pico = juce::jmax (pico, std::abs (v)); }
            verifica (finito && pico > 1.0e-4f, ("custo NAM: o modelo " + m.nome + " dá som finito").toRawUTF8());
            linha << m.nome << " " << juce::String (custoPrograma (m, 64, 1, 0.5, 2), 1) << "%  ";
        }
        std::printf ("      Custo a 1x, blocos de 64 (%% de um núcleo): %s\n", linha.toRawUTF8());
    }

    // BactoneTeste --custo-dois: o programa inteiro com um A2 no canal e outro na captura do Overdrive
    // (v1.02), com os dois em Full ou em Lite. Uns 40 s; correr sem mais nada a trabalhar.
    void tabelaDois()
    {
        const juce::File a2 = juce::File (BACTONE_NAM_EXEMPLOS).getChildFile ("A2.nam");
        std::printf ("O programa inteiro, em %% de um núcleo (o melhor de 3 corridas de 3 s; Qualidade 1x):\n"
                     "   %-34s     64    128    256\n", "bloco");
        struct Caso { const char* nome; bool amp, captura, lite; };
        for (const auto& c : { Caso { "sem modelos", false, false, false }, Caso { "amp A2 Full", true, false, false },
                               Caso { "amp A2 Full + captura A2 Full", true, true, false }, Caso { "amp A2 Lite", true, false, true },
                               Caso { "amp A2 Lite + captura A2 Lite", true, true, true } })
        {
            std::printf ("   %-34s", c.nome);
            for (int b : { 64, 128, 256 })
            {
                BactoneProcessor p;
                p.setNamQualityFile (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste-custo-dois.xml"));
                p.setNamQuality (1);
                p.setNamA2Lite (c.lite);
                p.setPlayConfigDetails (1, 2, 48000.0, b);
                p.prepareToPlay (48000.0, b);
                juce::String erro;
                if (c.amp) p.loadNamModel (0, a2, erro);
                if (c.captura)
                {
                    liga (p, "od_on", 1.0f);
                    liga (p, "od_voice", (float) fx::Overdrive::captura);
                    p.loadCapturaOd (a2, erro);
                }
                juce::AudioBuffer<float> buf (2, b);
                juce::MidiBuffer midi;
                const double pc = percentagem ([&] (float* d, int n)
                {
                    buf.copyFrom (0, 0, d, n);
                    buf.clear (1, 0, n);
                    p.processBlock (buf, midi);
                }, b, 3.0, 3);
                std::printf (" %6.2f", pc);
            }
            std::printf ("\n");
        }
    }

    // BactoneTeste --custo-nam: a tabela toda.
    void tabela (const juce::File& pasta)
    {
        const int blocos[] = { 32, 64, 128, 256 };
        const double segundos = 3.0;
        const int vezes = 3;
        const auto lista = modelos (pasta);
        const bool avx2 = nam_motor::dllAvx2Pronta();

        std::printf ("Custo dos modelos NAM, em %% de um núcleo (o melhor de %d corridas de %.0f s de áudio a 48 kHz).\n"
                     "DLL AVX2: %s.\n\n", vezes, segundos, avx2 ? "sim" : "não (só o motor normal)");

        std::printf ("1) Como o programa o corre (motor %s), 1x e 2x (sobreamostragem):\n", avx2 ? "AVX2" : "normal");
        std::printf ("   %-12s", "bloco");
        for (int b : blocos) std::printf ("  %5d 1x  %5d 2x", b, b);
        std::printf ("\n");
        for (const auto& m : lista)
        {
            std::printf ("   %-12s", m.nome.toRawUTF8());
            for (int b : blocos)
                std::printf ("  %7.2f%%  %7.2f%%", custoPrograma (m, b, 1, segundos, vezes), custoPrograma (m, b, 2, segundos, vezes));
            std::printf ("\n");
        }

        std::printf ("\n3) Aliasing (energia fora dos harmónicos de um seno de 2994 Hz, dB contra o total), 1x e 2x:\n");
        std::printf ("   %-12s  amp 0,1 1x  2x      amp 0,3 1x  2x      amp 1,0 1x  2x\n", "");
        for (const auto& m : lista)
        {
            std::printf ("   %-12s", m.nome.toRawUTF8());
            for (float amp : { 0.1f, 0.3f, 1.0f })
                std::printf ("  %8.1f %7.1f", aliasingDb (m.ficheiro, m.lite, 1, amp), aliasingDb (m.ficheiro, m.lite, 2, amp));
            std::printf ("\n");
        }

        std::printf ("\n2) O motor sozinho, normal%s:\n", avx2 ? " e AVX2" : "");
        std::printf ("   %-12s", "bloco");
        for (int b : blocos) std::printf (avx2 ? "  %4d normal  %4d AVX2" : "  %4d normal", b, b);
        std::printf ("\n");
        for (const auto& m : lista)
        {
            std::printf ("   %-12s", m.nome.toRawUTF8());
            for (int b : blocos)
            {
                bool ok = false;
                std::printf ("  %10.2f%%", custoMotor (m, nam_motor::Motor::normal, b, segundos, vezes, ok));
                if (avx2)
                    std::printf ("  %8.2f%%", custoMotor (m, nam_motor::Motor::avx2, b, segundos, vezes, ok));
            }
            std::printf ("\n");
        }
    }
}
