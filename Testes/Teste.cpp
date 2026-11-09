// Teste automático do Bactone: passa uma nota sintética pela cadeia inteira
// e confirma que a saída é válida (sem NaN, sem silêncio, sem picos absurdos)
// e que o delay e o reverb deixam cauda depois de a nota parar.
#include "../Source/PluginProcessor.h"
#include <cstdio>

namespace
{
    int falhas = 0;

    void verifica (bool ok, const char* descricao)
    {
        std::printf ("%s  %s\n", ok ? "OK   " : "FALHA", descricao);
        if (! ok) ++falhas;
    }

    struct Medida { float pico = 0.0f; double rms = 0.0; bool finito = true; };

    Medida mede (const juce::AudioBuffer<float>& b, int canal)
    {
        Medida m;
        double soma = 0.0;
        const auto* d = b.getReadPointer (canal);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            if (! std::isfinite (d[i])) m.finito = false;
            m.pico = juce::jmax (m.pico, std::abs (d[i]));
            soma += (double) d[i] * d[i];
        }
        m.rms = std::sqrt (soma / b.getNumSamples());
        return m;
    }

    void liga (BactoneProcessor& p, const char* id, float valorReal)
    {
        auto* param = p.params.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (valorReal));
    }

    // Corre 'segundos' de áudio; com nota=true, uma nota de 110 Hz (Lá grave) que decai.
    Medida corre (BactoneProcessor& p, double sr, int bloco, double segundos, bool nota, int canal)
    {
        const int total = (int) (sr * segundos);
        juce::AudioBuffer<float> tudo (2, total), buf (2, bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += bloco)
        {
            const int n = juce::jmin (bloco, total - pos);
            buf.setSize (2, n, false, false, true);
            buf.clear();
            if (nota)
                for (int i = 0; i < n; ++i)
                {
                    const double t = (pos + i) / sr;
                    buf.setSample (0, i, (float) (0.25 * std::exp (-1.5 * t) * std::sin (juce::MathConstants<double>::twoPi * 110.0 * t)));
                }
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                tudo.copyFrom (ch, pos, buf, ch, 0, n);
        }
        return mede (tudo, canal);
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juce;
    const double sr = 48000.0;
    const int bloco = 256;

    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);

        const auto limpo = corre (p, sr, bloco, 1.0, true, 0);
        std::printf ("      Predefinição: pico %.3f, RMS %.4f\n", limpo.pico, limpo.rms);
        verifica (limpo.finito, "predefinição: sem NaN nem infinitos");
        verifica (limpo.rms > 0.001, "predefinição: há som à saída");
        verifica (limpo.pico < 1.0f, "predefinição: não satura a saída (pico < 0 dBFS)");
    }

    {
        // O volume não deve dar saltos ao rodar o Gain (só efeitos desligados).
        double rms[3] {};
        const float ganhos[3] { 0.0f, 5.0f, 10.0f };
        for (int k = 0; k < 3; ++k)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "gain", ganhos[k]);
            p.prepareToPlay (sr, bloco);
            rms[k] = corre (p, sr, bloco, 1.0, true, 0).rms;
        }
        const double db0 = juce::Decibels::gainToDecibels (rms[0]);
        const double db5 = juce::Decibels::gainToDecibels (rms[1]);
        const double db10 = juce::Decibels::gainToDecibels (rms[2]);
        std::printf ("      RMS por Gain: 0 -> %.1f dB, 5 -> %.1f dB, 10 -> %.1f dB\n", db0, db5, db10);
        verifica (std::abs (db10 - db5) < 6.0, "Gain 5 e Gain 10 com volume parecido (< 6 dB)");
        verifica (std::abs (db5 - db0) < 12.0, "Gain 0 e Gain 5 sem salto exagerado (< 12 dB)");
    }

    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "gate_on", 1.0f);
        liga (p, "boost_on", 1.0f);
        liga (p, "gain", 10.0f);
        liga (p, "delay_on", 1.0f);
        liga (p, "delay_mix", 50.0f);
        liga (p, "delay_fb", 60.0f);
        liga (p, "reverb_on", 1.0f);
        liga (p, "reverb_mix", 50.0f);
        p.prepareToPlay (sr, bloco);

        const auto esq = corre (p, sr, bloco, 1.0, true, 0);
        std::printf ("      Tudo ligado, gain 10: pico %.3f, RMS %.4f\n", esq.pico, esq.rms);
        verifica (esq.finito, "tudo ligado: sem NaN nem infinitos");
        verifica (esq.rms > 0.001, "tudo ligado: há som à saída");
        verifica (esq.pico < 1.0f, "tudo ligado: não satura a saída (pico < 0 dBFS)");

        const auto cauda = corre (p, sr, bloco, 0.5, false, 1);
        std::printf ("      Cauda (canal direito, sem nota): RMS %.5f\n", cauda.rms);
        verifica (cauda.finito, "cauda: sem NaN nem infinitos");
        verifica (cauda.rms > 0.0005, "cauda: delay e reverb continuam depois da nota");

        liga (p, "delay_on", 0.0f);
        liga (p, "reverb_on", 0.0f);
        corre (p, sr, bloco, 4.0, false, 0);
        const auto fim = corre (p, sr, bloco, 0.5, false, 0);
        std::printf ("      Depois de desligar os efeitos e esperar 4 s: pico %.5f, RMS %.5f\n", fim.pico, fim.rms);
        verifica (fim.rms < cauda.rms * 0.01, "efeitos desligados: a cauda desce mais de 40 dB em 4 s");
    }

    std::printf (falhas == 0 ? "\nTodos os testes passaram.\n" : "\n%d teste(s) falharam.\n", falhas);
    return falhas == 0 ? 0 : 1;
}
