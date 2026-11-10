// Teste automático do Bactone: passa uma nota sintética pela cadeia inteira
// e confirma que a saída é válida (sem NaN, sem silêncio, sem picos absurdos)
// e que o delay e o reverb deixam cauda depois de a nota parar.
#include "../Source/PluginProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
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
            liga (p, "amp", 1.0f);   // Crunch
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
        liga (p, "amp", 2.0f);   // Lead: o pior caso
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

    {
        // Os três canais: som válido e volumes na mesma ordem de grandeza.
        double db[3] {};
        bool ok = true;
        for (int amp = 0; amp < 3; ++amp)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", (float) amp);
            liga (p, "gain", 5.0f);
            p.prepareToPlay (sr, bloco);
            const auto m = corre (p, sr, bloco, 1.0, true, 0);
            ok = ok && m.finito && m.pico < 1.0f && m.rms > 0.001;
            db[amp] = juce::Decibels::gainToDecibels (m.rms);
        }
        std::printf ("      RMS por canal (Gain 5): Clean %.1f dB, Crunch %.1f dB, Lead %.1f dB\n", db[0], db[1], db[2]);
        verifica (ok, "canais: os três dão som válido, sem saturar a saída");
        const double maior = juce::jmax (db[0], db[1], db[2]), menor = juce::jmin (db[0], db[1], db[2]);
        verifica (maior - menor < 10.0, "canais: diferença de volume entre canais < 10 dB");
    }

    {
        // MIDI: os mesmos CC que o Rabea.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };

        p.applyMidiCC (21, 127);
        p.applyMidiCC (21, 127);
        verifica (valor ("amp") == 2.0f, "MIDI: CC 21 duas vezes leva de Clean a Lead");
        p.applyMidiCC (21, 127);
        verifica (valor ("amp") == 2.0f, "MIDI: CC 21 no Lead não dá a volta");
        p.applyMidiCC (20, 127);
        verifica (valor ("amp") == 1.0f, "MIDI: CC 20 recua para Crunch");
        p.applyMidiCC (20, 0);
        verifica (valor ("amp") == 1.0f, "MIDI: CC com valor 0 não dispara");

        p.applyMidiCC (22, 127);
        verifica (valor ("boost_on") > 0.5f, "MIDI: CC 22 liga o boost");
        p.applyMidiCC (23, 127);
        verifica (valor ("boost_on") < 0.5f, "MIDI: CC 23 desliga o boost");

        p.applyMidiCC (74, 127);
        verifica (std::abs (valor ("gain") - 10.0f) < 0.02f, "MIDI: CC 74 a 127 põe o Gain no máximo");
        p.applyMidiCC (82, 0);
        verifica (valor ("bass") < 0.02f, "MIDI: CC 82 a 0 põe os Graves no mínimo");

        // Pelo caminho real: uma mensagem MIDI dentro do processBlock.
        juce::AudioBuffer<float> buf (2, bloco);
        buf.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 26, 127), 0);
        p.processBlock (buf, midi);
        verifica (valor ("delay_on") > 0.5f, "MIDI: CC 26 no processBlock liga o delay");
    }

    const auto pastaTeste = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BactoneTeste");
    pastaTeste.deleteRecursively();

    {
        // Presets
        BactoneProcessor p;
        p.presets.setFolder (pastaTeste.getChildFile ("Presets"));
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };

        p.presets.createFactoryPresetsIfEmpty();
        verifica (p.presets.getNames().size() == 3, "presets: cria os 3 presets de fábrica");

        liga (p, "gain", 8.7f);
        verifica (p.presets.save ("Teste"), "presets: guarda um preset");
        liga (p, "gain", 1.0f);
        verifica (p.presets.load ("Teste") && std::abs (valor ("gain") - 8.7f) < 0.02f, "presets: ao carregar, o Gain volta a 8,7");

        verifica (p.presets.load ("Lead com Delay") && valor ("amp") == 2.0f && valor ("delay_on") > 0.5f,
                  "presets: 'Lead com Delay' põe o canal Lead e liga o delay");
        verifica (p.presets.remove ("Teste") && p.presets.getNames().size() == 3, "presets: apaga um preset");
    }

    {
        // Cabine por IR: um ficheiro .wav sintético com a forma de uma coluna (a resposta da
        // cabine simulada), gravado 20 dB mais baixo para testar o ajuste de volume.
        const auto irFile = pastaTeste.getChildFile ("ir_teste.wav");
        pastaTeste.createDirectory();
        {
            const int n = (int) (sr * 0.1);
            juce::AudioBuffer<float> ir (1, n);
            ir.clear();
            ir.setSample (0, 0, 0.1f);
            juce::dsp::AudioBlock<float> block (ir);
            juce::dsp::ProcessContextReplacing<float> ctx (block);
            for (const auto& c : BactoneProcessor::simulatedCabCoefficients (sr))
            {
                juce::dsp::IIR::Filter<float> f;
                *f.coefficients = c;
                f.reset();
                f.process (ctx);
            }
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (irFile), sr, 1, 24, {}, 0));
            writer->writeFromAudioSampleBuffer (ir, 0, n);
        }

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const auto simulada = corre (p, sr, bloco, 0.5, true, 0);
        verifica (p.loadImpulseResponse (irFile), "IR: carrega um ficheiro .wav");
        verifica (p.getImpulseResponseName() == "ir_teste", "IR: mostra o nome do ficheiro");

        // A IR é carregada numa thread própria: dá-lhe tempo enquanto o áudio corre.
        Medida m;
        for (int volta = 0; volta < 5; ++volta)
        {
            juce::Thread::sleep (100);
            m = corre (p, sr, bloco, 0.5, true, 0);
        }
        const double dbSim = juce::Decibels::gainToDecibels (simulada.rms), dbIr = juce::Decibels::gainToDecibels (m.rms);
        std::printf ("      Cabine simulada %.1f dB, com IR %.1f dB (pico %.3f)\n", dbSim, dbIr, m.pico);
        verifica (m.finito && m.rms > 0.001 && m.pico < 1.0f, "IR: som válido com a IR carregada, sem saturar");
        verifica (std::abs (dbIr - dbSim) < 2.0, "IR gravada 20 dB abaixo: volume igual ao da cabine simulada (< 2 dB)");

        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        verifica (q.getImpulseResponseName() == "ir_teste", "IR: o estado guardado volta a carregar a IR");

        p.clearImpulseResponse();
        verifica (p.getImpulseResponseName().isEmpty(), "IR: 'Sem IR' volta à cabine simulada");
    }

    pastaTeste.deleteRecursively();

    std::printf (falhas == 0 ? "\nTodos os testes passaram.\n" : "\n%d teste(s) falharam.\n", falhas);
    return falhas == 0 ? 0 : 1;
}
