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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    const double sr = 48000.0;
    const int bloco = 256;

    // BactoneTeste.exe --captura janela.png [largura altura]: desenha a janela para um PNG.
    if (argc >= 3 && juce::String (argv[1]) == "--captura")
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        if (argc >= 5)
            editor->setSize (juce::String (argv[3]).getIntValue(), juce::String (argv[4]).getIntValue());
        const auto imagem = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File destino (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        destino.deleteFile();
        juce::FileOutputStream saida (destino);
        juce::PNGImageFormat png;
        const bool ok = saida.openedOk() && png.writeImageToStream (imagem, saida);
        std::printf ("%s %s (%d x %d)\n", ok ? "Captura gravada em" : "Falhou a captura:", destino.getFullPathName().toRawUTF8(),
                     imagem.getWidth(), imagem.getHeight());
        return ok ? 0 : 1;
    }

    // BactoneTeste.exe --processa entrada.wav saida.wav [preset.bactone] [id=valor ...]
    // Passa uma gravação (por exemplo uma DI do Gravar DI) pela cadeia toda e grava o resultado.
    if (argc >= 4 && juce::String (argv[1]) == "--processa")
    {
        const auto cwd = juce::File::getCurrentWorkingDirectory();
        const juce::File entrada (cwd.getChildFile (argv[2])), saida (cwd.getChildFile (argv[3]));
        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> leitor (formatos.createReaderFor (entrada));
        if (leitor == nullptr)
        {
            std::printf ("Não deu para ler %s\n", entrada.getFullPathName().toRawUTF8());
            return 1;
        }
        const double taxa = leitor->sampleRate;
        const int n = (int) leitor->lengthInSamples, cauda = (int) (2.0 * taxa), blocoP = 512;

        BactoneProcessor p;
        for (int a = 4; a < argc; ++a)
        {
            const juce::String arg (argv[a]);
            if (arg.containsChar ('='))
            {
                const auto id = arg.upToFirstOccurrenceOf ("=", false, false);
                if (p.params.getParameter (id) == nullptr)
                {
                    std::printf ("Parâmetro desconhecido: %s\n", id.toRawUTF8());
                    return 1;
                }
                liga (p, id.toRawUTF8(), arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
            }
            else if (auto xml = juce::XmlDocument::parse (cwd.getChildFile (arg)))
            {
                juce::MemoryBlock estado;
                juce::AudioProcessor::copyXmlToBinary (*xml, estado);
                p.setStateInformation (estado.getData(), (int) estado.getSize());
            }
            else
            {
                std::printf ("Não deu para ler o preset %s\n", arg.toRawUTF8());
                return 1;
            }
        }
        p.setPlayConfigDetails (1, 2, taxa, blocoP);
        p.prepareToPlay (taxa, blocoP);

        juce::AudioBuffer<float> tudo ((int) leitor->numChannels, n);
        leitor->read (&tudo, 0, n, 0, true, true);
        juce::AudioBuffer<float> resultado (2, n + cauda), buf (2, blocoP);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < n + cauda; pos += blocoP)
        {
            const int k = juce::jmin (blocoP, n + cauda - pos);
            buf.setSize (2, k, false, false, true);
            buf.clear();
            if (pos < n)
                buf.copyFrom (0, 0, tudo, 0, pos, juce::jmin (k, n - pos));   // canal 1 da gravação
            midi.clear();
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                resultado.copyFrom (ch, pos, buf, ch, 0, k);
        }

        saida.deleteFile();
        juce::WavAudioFormat wav;
        auto stream = std::make_unique<juce::FileOutputStream> (saida);
        std::unique_ptr<juce::AudioFormatWriter> escritor (stream->openedOk() ? wav.createWriterFor (stream.get(), taxa, 2, 24, {}, 0) : nullptr);
        if (escritor == nullptr)
        {
            std::printf ("Não deu para escrever %s\n", saida.getFullPathName().toRawUTF8());
            return 1;
        }
        stream.release();
        escritor->writeFromAudioSampleBuffer (resultado, 0, resultado.getNumSamples());
        const auto m = mede (resultado, 0);
        std::printf ("Processado: %s (%.1f s, pico %.3f, RMS %.4f)\n", saida.getFullPathName().toRawUTF8(),
                     resultado.getNumSamples() / taxa, m.pico, m.rms);
        return 0;
    }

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

    {
        // A IR muda mesmo o som? Uma IR com um eco a 50 ms (dois impulsos iguais):
        // se for aplicada, cada clique à entrada aparece duas vezes à saída.
        const auto irFile = pastaTeste.getChildFile ("eco.wav");
        const int eco = (int) (sr * 0.05);
        {
            juce::AudioBuffer<float> ir (1, eco + 1);
            ir.clear();
            ir.setSample (0, 0, 0.5f);
            ir.setSample (0, eco, 0.5f);
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (irFile), sr, 1, 24, {}, 0));
            writer->writeFromAudioSampleBuffer (ir, 0, ir.getNumSamples());
        }

        // Clean com Gain 0 e um clique pequeno: o amp fica quase linear.
        auto ecoRelativo = [&] (bool comIr)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "gain", 0.0f);
            p.prepareToPlay (sr, bloco);
            if (comIr)
                p.loadImpulseResponse (irFile);

            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            auto umBloco = [&] (bool clique)
            {
                buf.clear();
                if (clique) buf.setSample (0, 0, 0.05f);
                p.processBlock (buf, midi);
            };

            // 0,5 s de silêncio com pausas: a IR é preparada noutra thread e entra com uma transição de 50 ms.
            for (int i = 0; i < (int) (sr * 0.5) / bloco; ++i)
            {
                if (i % 20 == 0) juce::Thread::sleep (20);
                umBloco (false);
            }

            std::vector<float> saida;
            for (int pos = 0; pos < eco * 2; pos += bloco)
            {
                umBloco (pos == 0);
                for (int i = 0; i < bloco; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
            auto pico = [&] (int de, int ate)
            {
                float m = 0.0f;
                for (int i = juce::jmax (0, de); i < ate && i < (int) saida.size(); ++i)
                    m = juce::jmax (m, std::abs (saida[(size_t) i]));
                return m;
            };
            const int lat = p.getLatencySamples();
            return pico (eco - 100, eco + lat + 400) / juce::jmax (1.0e-9f, pico (0, lat + 400));
        };

        const float semIr = ecoRelativo (false), comIr = ecoRelativo (true);
        std::printf ("      Eco a 50 ms (relativo ao clique): cabine simulada %.3f, IR com eco %.3f\n", semIr, comIr);
        verifica (semIr < 0.05f, "IR: sem IR, a cabine simulada não tem eco a 50 ms");
        verifica (comIr > 0.5f, "IR: a IR carregada é mesmo aplicada (o eco aparece)");
    }

    {
        // NAM: um modelo real (WaveNet "standard" dos exemplos do NAM) dá som válido e corre em tempo real.
        const juce::File exemplo (juce::String (BACTONE_NAM_EXEMPLOS) + "/wavenet_a1_standard.nam");
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "amp", 1.0f);
        p.prepareToPlay (sr, bloco);

        juce::String erro;
        const bool carregou = p.loadNamModel (1, exemplo, erro);
        verifica (carregou, "NAM: carrega um modelo WaveNet .nam");
        if (! carregou) std::printf ("      erro: %s\n", erro.toRawUTF8());
        verifica (p.getNamModelName (1) == "wavenet_a1_standard", "NAM: mostra o nome do modelo do canal Crunch");
        verifica (p.getNamModelName (0).isEmpty(), "NAM: o canal Clean continua sem modelo");

        const auto inicio = juce::Time::getMillisecondCounterHiRes();
        const auto m = corre (p, sr, bloco, 2.0, true, 0);
        const double fator = (juce::Time::getMillisecondCounterHiRes() - inicio) / 2000.0;
        std::printf ("      NAM WaveNet: pico %.3f, RMS %.4f; 2 s de áudio processados em %.0f%% do tempo real\n",
                     m.pico, m.rms, fator * 100.0);
        verifica (m.finito && m.rms > 0.0001, "NAM: som válido com o modelo");
        verifica (m.pico <= 1.0f, "NAM: modelo sem informação de volume não passa de 1,0 à saída (limitador)");
        verifica (fator < 0.5, "NAM: a cadeia inteira corre a menos de metade do tempo real");
    }

    {
        // NAM: o modelo é mesmo usado? Um modelo "Linear" com um eco a 50 ms (o pré-amp interno não tem eco).
        const auto modelo = pastaTeste.getChildFile ("eco.nam");
        const int eco = (int) (sr * 0.05);
        {
            juce::String pesos;
            for (int i = 0; i <= eco; ++i)
                pesos << (i == 0 || i == eco ? "0.5" : "0") << (i < eco ? "," : "");
            pastaTeste.createDirectory();
            modelo.replaceWithText ("{\"version\": \"0.5.4\", \"architecture\": \"Linear\", \"sample_rate\": 48000,"
                                    " \"config\": {\"receptive_field\": " + juce::String (eco + 1) + ", \"bias\": false},"
                                    " \"weights\": [" + pesos + "]}");
        }

        auto ecoRelativo = [&] (bool comModelo, int canal)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "amp", (float) canal);
            liga (p, "gain", 5.0f);
            liga (p, "cab", 0.0f);
            p.prepareToPlay (sr, bloco);
            juce::String erro;
            if (comModelo && ! p.loadNamModel (0, modelo, erro))
                std::printf ("      erro: %s\n", erro.toRawUTF8());

            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            for (int i = 0; i < 20; ++i) { buf.clear(); p.processBlock (buf, midi); }

            std::vector<float> saida;
            for (int pos = 0; pos < eco * 2; pos += bloco)
            {
                buf.clear();
                if (pos == 0) buf.setSample (0, 0, 0.05f);
                p.processBlock (buf, midi);
                for (int i = 0; i < bloco; ++i)
                    saida.push_back (buf.getSample (0, i));
            }
            auto pico = [&] (int de, int ate)
            {
                float mx = 0.0f;
                for (int i = juce::jmax (0, de); i < ate && i < (int) saida.size(); ++i)
                    mx = juce::jmax (mx, std::abs (saida[(size_t) i]));
                return mx;
            };
            const int lat = p.getLatencySamples();
            return pico (eco - 100, eco + lat + 400) / juce::jmax (1.0e-9f, pico (0, lat + 400));
        };

        const float interno = ecoRelativo (false, 0), comModelo = ecoRelativo (true, 0), outroCanal = ecoRelativo (true, 1);
        std::printf ("      Eco a 50 ms: pré-amp interno %.3f, modelo no Clean %.3f, canal Crunch (sem modelo) %.3f\n",
                     interno, comModelo, outroCanal);
        verifica (interno < 0.05f, "NAM: sem modelo, o pré-amp interno não tem eco");
        verifica (comModelo > 0.5f, "NAM: com o modelo no canal, o modelo é mesmo usado (o eco aparece)");
        verifica (outroCanal < 0.05f, "NAM: o modelo do Clean não afeta o Crunch");

        // Estado guardado e modelo inválido.
        BactoneProcessor p;
        juce::String erro;
        p.loadNamModel (2, modelo, erro);
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        verifica (q.getNamModelName (2) == "eco", "NAM: o estado guardado volta a carregar o modelo do canal");

        const auto lixo = pastaTeste.getChildFile ("lixo.nam");
        lixo.replaceWithText ("isto nao e um modelo");
        verifica (! p.loadNamModel (0, lixo, erro) && erro.isNotEmpty(), "NAM: um ficheiro inválido dá erro, sem rebentar");
        p.clearNamModel (2);
        verifica (p.getNamModelName (2).isEmpty(), "NAM: 'Sem modelo' volta ao pré-amp interno");
    }

    {
        // Tonestack modelado: cada botão mexe na sua zona, e o filtro é estável em todos os extremos.
        using amp::StackType;
        for (auto tipo : { StackType::fender, StackType::marshall })
        {
            const char* nome = tipo == StackType::fender ? "Fender" : "Marshall";
            auto db = [&] (float b, float m, float t, double hz)
            {
                return juce::Decibels::gainToDecibels (amp::ToneStack::magnitude (tipo, sr, b, m, t, hz));
            };
            const double graves = db (10, 5, 5, 100) - db (0, 5, 5, 100);
            const double medios = db (5, 10, 5, 700) - db (5, 0, 5, 700);
            const double agudos = db (5, 5, 10, 4000) - db (5, 5, 0, 4000);
            std::printf ("      Tonestack %s: Graves +%.1f dB a 100 Hz, Médios +%.1f dB a 700 Hz, Agudos +%.1f dB a 4 kHz\n",
                         nome, graves, medios, agudos);
            // Num tonestack passivo os botões interagem e a gama de cada um é moderada (não é um EQ):
            // basta que cada um suba claramente a sua zona (> 3 dB).
            verifica (graves > 3.0 && medios > 3.0 && agudos > 3.0,
                      (juce::String ("tonestack ") + nome + ": cada botão sobe a sua zona (> 3 dB)").toRawUTF8());

            bool estavel = true;
            for (float b : { 0.0f, 10.0f })
                for (float m : { 0.0f, 10.0f })
                    for (float t : { 0.0f, 10.0f })
                    {
                        amp::ToneStack ts;
                        ts.prepare (sr);
                        ts.setControls (tipo, b, m, t);
                        std::vector<float> x ((size_t) sr, 0.0f);
                        x[0] = 1.0f;
                        ts.process (x.data(), (int) x.size());
                        float cauda = 0.0f;
                        for (size_t i = x.size() - 1000; i < x.size(); ++i)
                            cauda = juce::jmax (cauda, std::abs (x[i]));
                        estavel = estavel && std::isfinite (cauda) && cauda < 1.0e-4f;
                    }
            verifica (estavel, (juce::String ("tonestack ") + nome + ": estável com os botões nos extremos").toRawUTF8());
        }

        // Presença e Profundidade, pelo processador inteiro (Clean com Gain 0: quase linear).
        auto nivelEm = [&] (const char* id, float valor, double hz)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, bloco);
            liga (p, "gain", 0.0f);
            liga (p, "cab", 0.0f);
            liga (p, id, valor);
            p.prepareToPlay (sr, bloco);
            const int total = (int) (sr * 0.5);
            juce::AudioBuffer<float> buf (2, bloco);
            juce::MidiBuffer midi;
            double soma = 0.0;
            int contados = 0;
            for (int pos = 0; pos < total; pos += bloco)
            {
                buf.clear();
                for (int i = 0; i < bloco; ++i)
                    buf.setSample (0, i, (float) (0.02 * std::sin (juce::MathConstants<double>::twoPi * hz * (pos + i) / sr)));
                p.processBlock (buf, midi);
                if (pos > total / 2)
                    for (int i = 0; i < bloco; ++i, ++contados)
                        soma += juce::square ((double) buf.getSample (0, i));
            }
            return juce::Decibels::gainToDecibels (std::sqrt (soma / contados));
        };
        const double presenca = nivelEm ("presence", 10.0f, 5000.0) - nivelEm ("presence", 0.0f, 5000.0);
        const double profundidade = nivelEm ("depth", 10.0f, 90.0) - nivelEm ("depth", 0.0f, 90.0);
        std::printf ("      Presença 0 -> 10: %+.1f dB a 5 kHz; Profundidade 0 -> 10: %+.1f dB a 90 Hz\n", presenca, profundidade);
        verifica (presenca > 6.0, "power amp: a Presença sobe os agudos");
        verifica (profundidade > 6.0, "power amp: a Profundidade sobe os graves");

        BactoneProcessor p;
        p.applyMidiCC (17, 127);
        verifica (p.params.getRawParameterValue ("presence")->load() > 9.9f, "MIDI: CC 17 (fader 4) controla a Presença");
    }

    // --- Arpejador ---

    // Acorde de guitarra sintético: cada corda com 10 harmónicos que decaem (os agudos mais depressa).
    auto acorde = [&] (std::initializer_list<int> notas, double segundos, bool distorcido, int semente)
    {
        const int n = (int) (sr * segundos);
        std::vector<float> x ((size_t) n, 0.0f);
        juce::Random r (semente);
        for (int nota : notas)
        {
            const double f0 = 440.0 * std::pow (2.0, (nota - 69) / 12.0);
            for (int h = 1; h <= 10; ++h)
            {
                const double fase = r.nextDouble() * juce::MathConstants<double>::twoPi;
                for (int i = 0; i < n; ++i)
                {
                    const double t = i / sr;
                    x[(size_t) i] += (float) (std::exp (-t * (1.5 + 0.3 * h)) / h * std::sin (juce::MathConstants<double>::twoPi * f0 * h * t + fase));
                }
            }
        }
        float pico = 0.0f;
        for (float v : x) pico = juce::jmax (pico, std::abs (v));
        for (auto& v : x)
        {
            v *= 0.3f / pico;
            if (distorcido)
                v = 0.3f * std::tanh (v * 20.0f) / std::tanh (6.0f);   // distorção forte
        }
        return x;
    };

    struct Caso { const char* nome; std::initializer_list<int> notas; };
    const Caso casos[] = {
        { "C",  { 48, 52, 55, 60, 64 } },
        { "Am", { 45, 52, 57, 60, 64 } },
        { "E",  { 40, 47, 52, 56, 59, 64 } },
        { "G",  { 43, 47, 50, 55, 59, 67 } },
        { "D",  { 50, 57, 62, 66 } },
        { "Em", { 40, 47, 52, 55, 59, 64 } },
        { "G7", { 43, 47, 50, 53, 59, 67 } },
        { "A5", { 45, 52, 57 } },
    };

    {
        arp::ChordDetector detetor;
        detetor.prepare (sr);
        int certosLimpo = 0, certosDistorcido = 0;
        juce::String linhaLimpo, linhaDistorcido;
        int semente = 1;
        for (const auto& c : casos)
        {
            for (bool dist : { false, true })
            {
                const auto x = acorde (c.notas, 0.3, dist, semente++);
                const int inicio = (int) (0.1 * sr), comprimento = (int) (0.15 * sr);
                const auto encontrado = detetor.analyse (x.data() + inicio, comprimento);
                const bool certo = encontrado.getName() == c.nome;
                (dist ? certosDistorcido : certosLimpo) += certo ? 1 : 0;
                (dist ? linhaDistorcido : linhaLimpo) << c.nome << "->" << encontrado.getName() << (certo ? "" : "(X)") << " ";
            }
        }
        std::printf ("      Acordes, som limpo:      %s\n", linhaLimpo.toRawUTF8());
        std::printf ("      Acordes, som distorcido: %s\n", linhaDistorcido.toRawUTF8());
        verifica (certosLimpo == (int) std::size (casos), "arpejador: identifica os 8 acordes com som limpo");
        verifica (certosDistorcido >= (int) std::size (casos) - 2, "arpejador: com distorção forte, acerta pelo menos 6 de 8");
    }

    {
        // De ponta a ponta: três ataques de Lá menor a 120 BPM, depois um Mi maior, depois desligar.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "arp_on", 1.0f);
        p.prepareToPlay (sr, bloco);

        const int total = (int) (sr * 7.0);
        std::vector<float> guitarra ((size_t) total, 0.0f);
        auto poe = [&] (std::initializer_list<int> notas, double quando, int semente)
        {
            const auto x = acorde (notas, 3.0, false, semente);
            const int inicio = (int) (quando * sr);
            for (size_t i = 0; i < x.size() && inicio + (int) i < total; ++i)
                guitarra[(size_t) inicio + i] += x[i];
        };
        poe ({ 45, 52, 57, 60, 64 }, 0.2, 11);
        poe ({ 45, 52, 57, 60, 64 }, 0.7, 12);
        poe ({ 45, 52, 57, 60, 64 }, 1.2, 13);
        poe ({ 40, 47, 52, 56, 59, 64 }, 4.0, 14);

        struct Nota { double t; int nota; };
        std::vector<Nota> notas;
        bool todasDesligadas = false;
        float bpmAos2s = 0.0f;
        juce::String acordeAos2s, acordeAos5s;
        juce::AudioBuffer<float> buf (2, bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += bloco)
        {
            if (pos >= (int) (6.0 * sr) && pos < (int) (6.0 * sr) + bloco)
                liga (p, "arp_on", 0.0f);
            buf.clear();
            for (int i = 0; i < bloco && pos + i < total; ++i)
                buf.setSample (0, i, guitarra[(size_t) (pos + i)]);
            midi.clear();
            p.processBlock (buf, midi);
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn())
                    notas.push_back ({ (pos + meta.samplePosition) / sr, m.getNoteNumber() });
                if (m.isAllNotesOff())
                    todasDesligadas = true;
            }
            if (pos <= (int) (2.0 * sr) && pos + bloco > (int) (2.0 * sr))
            {
                bpmAos2s = p.getArpStatus().bpm;
                acordeAos2s = p.getArpStatus().chord.getName();
            }
            if (pos <= (int) (5.0 * sr) && pos + bloco > (int) (5.0 * sr))
                acordeAos5s = p.getArpStatus().chord.getName();
        }

        std::printf ("      Arpejo: %.1f BPM, acorde %s; depois do novo ataque: %s; %d notas tocadas\n",
                     bpmAos2s, acordeAos2s.toRawUTF8(), acordeAos5s.toRawUTF8(), (int) notas.size());
        verifica (std::abs (bpmAos2s - 120.0f) < 2.0f, "arpejador: três ataques a 0,5 s dão 120 BPM");
        verifica (acordeAos2s == "Am", "arpejador: identifica o Lá menor tocado");
        verifica (! notas.empty() && std::abs (notas.front().t - 1.7) < 0.02,
                  "arpejador: o arpejo começa no tempo a seguir ao 3.º ataque");

        bool espacamento = notas.size() > 4;
        for (size_t i = 1; i < notas.size(); ++i)
            espacamento = espacamento && std::abs ((notas[i].t - notas[i - 1].t) - 0.25) < 0.002;
        verifica (espacamento, "arpejador: as notas vêm em colcheias certas (0,25 s a 120 BPM)");

        bool soLaMenor = true, subida = true, soMiMaior = true, depoisDeDesligar = false;
        int contadas = 0;
        for (size_t i = 0; i < notas.size(); ++i)
        {
            const int pc = notas[i].nota % 12;
            if (notas[i].t < 4.1)
            {
                soLaMenor = soLaMenor && (pc == 9 || pc == 0 || pc == 4);
                if (contadas < 3 && i + 1 < notas.size())
                    subida = subida && notas[i + 1].nota > notas[i].nota;
                ++contadas;
            }
            if (notas[i].t > 4.6 && notas[i].t < 6.0)
                soMiMaior = soMiMaior && (pc == 4 || pc == 8 || pc == 11);
            if (notas[i].t > 6.02)
                depoisDeDesligar = true;
        }
        verifica (soLaMenor && subida, "arpejador: toca Lá, Dó, Mi a subir");
        verifica (acordeAos5s == "E" && soMiMaior, "arpejador: um acorde novo (Mi maior) troca as notas e mantém o andamento");
        verifica (todasDesligadas && ! depoisDeDesligar, "arpejador: desligar para as notas e manda 'all notes off'");
    }

    // --- v0.7: afinador, pedais novos, chorus, pedal de expressão, pads, botões por canal, Tap ---

    auto seno = [&] (double hz, double segundos, float amplitude)
    {
        std::vector<float> x ((size_t) (sr * segundos));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        return x;
    };

    // Energia de uma frequência num sinal (algoritmo de Goertzel).
    auto energiaEm = [&] (const std::vector<float>& x, size_t inicio, double hz)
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
    };

    {
        // Afinador: senos e notas de guitarra com harmónicos.
        struct CasoAfinador { const char* nome; std::vector<float> sinal; int nota; float cents; };
        std::vector<CasoAfinador> casosAfinador;
        casosAfinador.push_back ({ "Mi grave (82,41 Hz)", seno (82.407, 0.5, 0.2f), 40, 0.0f });
        casosAfinador.push_back ({ "La (110 Hz)", seno (110.0, 0.5, 0.2f), 45, 0.0f });
        casosAfinador.push_back ({ "Mi agudo (329,63 Hz)", seno (329.63, 0.5, 0.2f), 64, 0.0f });
        casosAfinador.push_back ({ "La +10 cents", seno (110.0 * std::pow (2.0, 10.0 / 1200.0), 0.5, 0.2f), 45, 10.0f });
        casosAfinador.push_back ({ "Re -20 cents", seno (146.832 * std::pow (2.0, -20.0 / 1200.0), 0.5, 0.2f), 50, -20.0f });
        casosAfinador.push_back ({ "Mi grave de guitarra", acorde ({ 40 }, 0.5, false, 77), 40, 0.0f });
        casosAfinador.push_back ({ "Sol de guitarra", acorde ({ 55 }, 0.5, false, 78), 55, 0.0f });

        bool todos = true;
        for (auto& c : casosAfinador)
        {
            tuner::PitchTracker afinador;
            afinador.prepare (sr);
            afinador.push (c.sinal.data(), (int) c.sinal.size());
            const auto r = afinador.analyse();
            const bool certo = r.valid && r.midiNote == c.nota && std::abs (r.cents - c.cents) < 2.0f;
            std::printf ("      Afinador, %s: %s %.2f Hz, %+.1f cents%s\n", c.nome,
                         r.valid ? arp::noteName (r.midiNote, true).toRawUTF8() : "-", r.hz, r.cents, certo ? "" : "  (X)");
            todos = todos && certo;
        }
        verifica (todos, "afinador: nota certa e erro abaixo de 2 cents (senos e notas de guitarra)");

        tuner::PitchTracker silencio;
        silencio.prepare (sr);
        std::vector<float> zeros ((size_t) sr / 4, 0.0f);
        silencio.push (zeros.data(), (int) zeros.size());
        verifica (! silencio.analyse().valid, "afinador: em silêncio não mostra nota");

        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "tuner_on", 1.0f);
        p.prepareToPlay (sr, bloco);
        corre (p, sr, bloco, 0.1, true, 0);
        const auto mudo = corre (p, sr, bloco, 0.5, true, 0);
        verifica (mudo.pico < 1.0e-6f, "afinador: ligado, a saída fica em silêncio");
    }

    {
        // Octaver: um Lá a 220 Hz deve ganhar um Lá a 110 Hz (só a oitava, sem som direto).
        fx::Octaver oct;
        oct.prepare (sr);
        auto x = seno (220.0, 1.0, 0.2f);
        for (size_t i = 0; i < x.size(); i += (size_t) bloco)
            oct.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), true, 1.0f, 0.0f);
        const double e110 = energiaEm (x, x.size() / 2, 110.0), e220 = energiaEm (x, x.size() / 2, 220.0);
        std::printf ("      Octaver: 110 Hz %.1f dB acima dos 220 Hz\n", 10.0 * std::log10 (e110 / e220));
        verifica (e110 > 4.0 * e220, "octaver: a nota sai uma oitava abaixo");

        // Fuzz: sem NaN, com muitos harmónicos, e desligado não mexe no som.
        fx::Fuzz fz;
        fz.prepare (sr, bloco);
        auto y = seno (110.0, 1.0, 0.1f);
        for (size_t i = 0; i < y.size(); i += (size_t) bloco)
        {
            float* canais[] = { y.data() + i };
            juce::dsp::AudioBlock<float> parte (canais, 1, juce::jmin ((size_t) bloco, y.size() - i));
            fz.process (parte, true, 8.0f, 5.0f, 5.0f);
        }
        float picoFuzz = 0.0f;
        bool finito = true;
        for (float v : y) { picoFuzz = juce::jmax (picoFuzz, std::abs (v)); finito = finito && std::isfinite (v); }
        const double f1 = energiaEm (y, y.size() / 2, 110.0);
        double harmonicos = 0.0;
        for (int h = 2; h <= 7; ++h)
            harmonicos += energiaEm (y, y.size() / 2, 110.0 * h);
        std::printf ("      Fuzz: pico %.3f, harmónicos %.1f dB em relação à fundamental\n", picoFuzz, 10.0 * std::log10 (harmonicos / f1));
        verifica (finito && picoFuzz < 1.0f && picoFuzz > 0.02f, "fuzz: som válido, sem picos");
        verifica (harmonicos > 0.1 * f1, "fuzz: distorce (harmónicos fortes)");

        fx::Fuzz desligado;
        desligado.prepare (sr, bloco);
        auto z = seno (110.0, 0.1, 0.1f);
        const auto original = z;
        float* canal[] = { z.data() };
        juce::dsp::AudioBlock<float> parte (canal, 1, (size_t) bloco);
        desligado.process (parte, false, 8.0f, 5.0f, 5.0f);
        bool igual = true;
        for (int i = 0; i < bloco; ++i)
            igual = igual && z[(size_t) i] == original[(size_t) i];
        verifica (igual, "fuzz: desligado, o som passa sem mudanças");

        // Wah: com o pedal atrás passam os graves, à frente os agudos.
        auto ganhoWah = [&] (double hz, float posicao)
        {
            fx::Wah w;
            w.prepare (sr);
            auto s = seno (hz, 0.5, 0.1f);
            for (size_t i = 0; i < s.size(); i += (size_t) bloco)
                w.process (s.data() + i, (int) juce::jmin ((size_t) bloco, s.size() - i), true, posicao);
            return energiaEm (s, s.size() / 2, hz);
        };
        const bool graves = ganhoWah (400.0, 0.0f) > 4.0 * ganhoWah (400.0, 1.0f);
        const bool agudos = ganhoWah (2000.0, 1.0f) > 4.0 * ganhoWah (2000.0, 0.0f);
        verifica (graves && agudos, "wah: o pedal varre o filtro dos graves para os agudos");
    }

    {
        // Chorus, pedais novos e wah na cadeia toda.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        liga (p, "chorus_on", 1.0f);
        liga (p, "oct_on", 1.0f);
        liga (p, "fuzz_on", 1.0f);
        liga (p, "expr_mode", 2.0f);   // wah
        p.prepareToPlay (sr, bloco);
        const auto todos = corre (p, sr, bloco, 1.0, true, 0);
        std::printf ("      Chorus + octaver + fuzz + wah: pico %.3f, RMS %.4f\n", todos.pico, todos.rms);
        verifica (todos.finito && todos.rms > 0.001 && todos.pico < 1.0f, "chorus, octaver, fuzz e wah ligados: som válido");

        BactoneProcessor v;
        v.setPlayConfigDetails (1, 2, sr, bloco);
        v.prepareToPlay (sr, bloco);
        const double cheio = corre (v, sr, bloco, 0.5, true, 0).rms;
        v.applyMidiCC (11, 0);   // pedal de volume todo atrás
        corre (v, sr, bloco, 0.1, true, 0);
        const double fechado = corre (v, sr, bloco, 0.5, true, 0).rms;
        verifica (fechado < cheio * 0.01, "pedal de expressão (CC 11): em Volume, todo atrás fica em silêncio");
        liga (v, "expr_invert", 1.0f);
        v.applyMidiCC (11, 0);
        verifica (v.params.getRawParameterValue ("expr")->load() > 99.0f, "pedal de expressão: Inverter troca o sentido");
    }

    {
        // Pads do MiniLab (notas 36 a 40), CC 24/25 e rotativos.
        BactoneProcessor p;
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        for (int nota = 36; nota <= 40; ++nota)
            p.applyMidiNote (nota, 0);
        const bool ligados = valor ("boost_on") > 0.5f && valor ("oct_on") > 0.5f && valor ("fuzz_on") > 0.5f
                          && valor ("reverb_on") > 0.5f && valor ("delay_on") > 0.5f;
        p.applyMidiNote (38, 0);
        verifica (ligados && valor ("fuzz_on") < 0.5f, "MIDI: os pads 1 a 5 (notas 36 a 40) alternam Boost, Octaver, Fuzz, Reverb e Delay");
        p.applyMidiCC (25, 127);
        const bool desligouOct = valor ("oct_on") < 0.5f;
        p.applyMidiCC (24, 127);
        verifica (desligouOct && valor ("oct_on") > 0.5f, "MIDI: CC 24/25 ligam e desligam o Octaver");
        p.applyMidiCC (71, 127);
        p.applyMidiCC (76, 0);
        verifica (valor ("fuzz_drive") > 9.9f && valor ("oct_level") < 0.1f, "MIDI: CC 71 (Fuzz) e CC 76 (Oitava)");
    }

    {
        // Botões por canal: cada canal lembra-se dos seus.
        BactoneProcessor p;
        auto valor = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        auto canal = [&] (int amp) { liga (p, "amp", (float) amp); p.syncChannelKnobs(); };
        canal (0);
        liga (p, "gain", 2.0f);
        liga (p, "treble", 8.0f);
        canal (2);
        const bool leadPorOmissao = std::abs (valor ("gain") - 4.0f) < 0.01f;
        liga (p, "gain", 9.0f);
        canal (0);
        const bool cleanVolta = std::abs (valor ("gain") - 2.0f) < 0.01f && std::abs (valor ("treble") - 8.0f) < 0.01f;
        canal (2);
        const bool leadVolta = std::abs (valor ("gain") - 9.0f) < 0.01f;
        verifica (leadPorOmissao && cleanVolta && leadVolta, "botões por canal: trocar de canal guarda e repõe Gain e EQ");

        // O estado guardado leva os botões dos três canais.
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        BactoneProcessor q;
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        liga (q, "amp", 0.0f);
        q.syncChannelKnobs();
        verifica (std::abs (q.params.getRawParameterValue ("gain")->load() - 2.0f) < 0.01f,
                  "botões por canal: ficam guardados no estado");

        liga (p, "per_channel", 0.0f);
        liga (p, "gain", 6.0f);
        canal (1);
        verifica (std::abs (valor ("gain") - 6.0f) < 0.01f, "botões por canal: desligado, os botões são partilhados");
    }

    // Arpejador sozinho, com um Lá menor num instante e opções à escolha.
    struct NotaArp { double t; int nota; };
    auto arpeja = [&] (arp::Arpeggiator::Settings s, std::vector<double> taps, double quandoAcorde, double segundos,
                       float* bpmFinal, arp::Arpeggiator::TempoSource* fonte)
    {
        arp::Arpeggiator a;
        a.prepare (sr, bloco);
        const int total = (int) (sr * segundos);
        std::vector<float> guitarra ((size_t) total, 0.0f);
        const auto x = acorde ({ 45, 52, 57, 60, 64 }, 2.5, false, 99);
        const int inicio = (int) (quandoAcorde * sr);
        for (size_t i = 0; i < x.size() && inicio + (int) i < total; ++i)
            guitarra[(size_t) inicio + i] = x[i];

        std::vector<NotaArp> notas;
        std::vector<float> saida ((size_t) bloco);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += bloco)
        {
            const int n = juce::jmin (bloco, total - pos);
            for (double t : taps)
                if ((int) (t * sr) >= pos && (int) (t * sr) < pos + n)
                    a.tap ((int) (t * sr) - pos);
            midi.clear();
            std::fill (saida.begin(), saida.end(), 0.0f);
            a.process (guitarra.data() + pos, saida.data(), n, midi, s);
            for (const auto meta : midi)
                if (meta.getMessage().isNoteOn())
                    notas.push_back ({ (pos + meta.samplePosition) / sr, meta.getMessage().getNoteNumber() });
        }
        if (bpmFinal != nullptr) *bpmFinal = a.getStatus().bpm;
        if (fonte != nullptr) *fonte = a.getStatus().source;
        return notas;
    };

    {
        // Tap a 120 BPM (0,2 s e 0,7 s) e um só acorde a 1,0 s.
        arp::Arpeggiator::Settings s;
        s.enabled = true;
        float bpm = 0.0f;
        arp::Arpeggiator::TempoSource fonte {};
        const auto notas = arpeja (s, { 0.2, 0.7 }, 1.0, 3.0, &bpm, &fonte);
        bool espacadas = notas.size() > 4;
        for (size_t i = 1; i < notas.size(); ++i)
            espacadas = espacadas && std::abs ((notas[i].t - notas[i - 1].t) - 0.25) < 0.002;
        std::printf ("      Tap: %.1f BPM, %d notas, a primeira aos %.3f s\n", bpm, (int) notas.size(), notas.empty() ? 0.0 : notas.front().t);
        verifica (std::abs (bpm - 120.0f) < 1.0f && fonte == arp::Arpeggiator::TempoSource::tap,
                  "arpejador: duas batidas de Tap dão o andamento");
        verifica (! notas.empty() && std::abs (notas.front().t - 1.5) < 0.03 && espacadas,
                  "arpejador: com Tap, basta tocar o acorde uma vez (começa no tempo seguinte)");

        // Andamento do anfitrião (DAW) a 90 BPM: colcheias de 1/3 s.
        arp::Arpeggiator::Settings h;
        h.enabled = true;
        h.hostBpm = 90.0;
        const auto notasDaw = arpeja (h, {}, 0.5, 3.0, &bpm, &fonte);
        bool espacadasDaw = notasDaw.size() > 4;
        for (size_t i = 1; i < notasDaw.size(); ++i)
            espacadasDaw = espacadasDaw && std::abs ((notasDaw[i].t - notasDaw[i - 1].t) - 60.0 / 90.0 / 2.0) < 0.002;
        verifica (espacadasDaw && fonte == arp::Arpeggiator::TempoSource::host, "arpejador: segue o andamento do anfitrião (90 BPM)");

        // Padrão aleatório: só notas do acorde, nunca a mesma duas vezes seguidas.
        h.pattern = arp::Arpeggiator::Pattern::random;
        const auto aleatorias = arpeja (h, {}, 0.5, 4.0, nullptr, nullptr);
        bool soAcorde = aleatorias.size() > 6, semRepetir = true;
        for (size_t i = 0; i < aleatorias.size(); ++i)
        {
            const int pc = aleatorias[i].nota % 12;
            soAcorde = soAcorde && (pc == 9 || pc == 0 || pc == 4);
            if (i > 0)
                semRepetir = semRepetir && aleatorias[i].nota != aleatorias[i - 1].nota;
        }
        verifica (soAcorde && semRepetir, "arpejador: padrão aleatório usa só o acorde e não repete notas seguidas");

        // Duas oitavas: depois do acorde, o mesmo uma oitava acima.
        h.pattern = arp::Arpeggiator::Pattern::twoOctaves;
        const auto oitavas = arpeja (h, {}, 0.5, 4.0, nullptr, nullptr);
        bool sobeOitava = oitavas.size() >= 8;
        for (size_t i = 4; i < 8 && i < oitavas.size(); ++i)
            sobeOitava = sobeOitava && oitavas[i].nota == oitavas[i - 4].nota + 12;
        verifica (sobeOitava, "arpejador: padrão Duas oitavas repete o acorde uma oitava acima");
    }

    // --- v0.8: compressor, looper, metrónomo, gravador ---

    {
        // Compressor: a diferença entre uma nota forte e uma fraca diminui.
        auto saidaComp = [&] (float amplitude, bool on)
        {
            fx::Compressor c;
            c.prepare (sr);
            auto x = seno (220.0, 0.6, amplitude);
            for (size_t i = 0; i < x.size(); i += (size_t) bloco)
                c.process (x.data() + i, (int) juce::jmin ((size_t) bloco, x.size() - i), on, 8.0f, 5.0f);
            double soma = 0.0;
            for (size_t i = x.size() / 2; i < x.size(); ++i)
                soma += (double) x[i] * x[i];
            return 10.0 * std::log10 (soma / (double) (x.size() / 2));
        };
        const double antes = 20.0 * std::log10 (0.5 / 0.05);
        const double depois = saidaComp (0.5f, true) - saidaComp (0.05f, true);
        std::printf ("      Compressor: diferença forte/fraco %.1f dB -> %.1f dB\n", antes, depois);
        verifica (depois < antes - 8.0, "compressor: aperta a diferença entre notas fortes e fracas");
        verifica (std::abs (fx::Compressor::gainDb (-40.0f, -20.0f, 4.0f)) < 1.0e-6f
                  && std::abs (fx::Compressor::gainDb (0.0f, -20.0f, 4.0f) + 15.0f) < 1.0e-4f,
                  "compressor: abaixo do limiar não mexe; 20 dB acima a 4:1 baixa 15 dB");

        BactoneProcessor p;
        p.applyMidiNote (41, 0);
        verifica (p.params.getRawParameterValue ("comp_on")->load() > 0.5f, "MIDI: o pad 6 (nota 41) liga o compressor");
    }

    {
        // Looper: grava 0,5 s, fecha o loop, e o mesmo som volta a cada 0,5 s.
        loop::Looper l;
        l.prepare (sr, 60.0);
        const int meio = (int) (0.5 * sr);
        auto frase = seno (330.0, 0.5, 0.2f);
        std::vector<float> io ((size_t) bloco);
        std::vector<float> saida;
        int gravadas = 0;
        l.press();   // começa a gravar
        for (int pos = 0; pos < (int) (2.0 * sr); pos += bloco)
        {
            for (int i = 0; i < bloco; ++i)
                io[(size_t) i] = (pos + i < meio) ? frase[(size_t) (pos + i)] : 0.0f;
            if (pos <= meio && pos + bloco > meio && gravadas == 0)
            {
                // fecha o loop exatamente no início do bloco que passa os 0,5 s
                gravadas = 1;
            }
            if (pos == (meio / bloco + (meio % bloco != 0 ? 1 : 0)) * bloco)
                l.press();
            l.process (io.data(), bloco, 1.0f);
            saida.insert (saida.end(), io.begin(), io.end());
        }
        const double comp = l.getLengthSeconds();
        std::printf ("      Looper: loop de %.3f s, estado %d\n", comp, (int) l.getState());
        const int len = (int) std::round (comp * sr);
        bool repete = len > 0 && l.getState() == loop::Looper::State::playing;
        for (int i = 1000; i < 5000 && repete; ++i)
            repete = std::abs (saida[(size_t) (len + i)] - frase[(size_t) i]) < 1.0e-5f
                  && std::abs (saida[(size_t) (2 * len + i)] - frase[(size_t) i]) < 1.0e-5f;
        verifica (std::abs (comp - 0.5) < 0.01 && repete, "looper: grava e repete o loop, sempre igual");

        // Sobrepor: o loop passa a ter as duas camadas.
        l.press();   // sobrepor
        auto camada = seno (440.0, 0.5, 0.1f);
        std::vector<float> antes (saida.end() - len, saida.end());
        int k = 0;
        for (int pos = 0; pos < len; pos += bloco)
        {
            const int nb = juce::jmin (bloco, len - pos);
            for (int i = 0; i < nb; ++i, ++k)
                io[(size_t) i] = camada[(size_t) k];
            l.process (io.data(), nb, 1.0f);
        }
        l.press();   // volta a tocar
        std::vector<float> depoisSob ((size_t) len, 0.0f);
        for (int pos = 0; pos < len; pos += bloco)
        {
            const int nb = juce::jmin (bloco, len - pos);
            std::fill (io.begin(), io.end(), 0.0f);
            l.process (io.data(), nb, 1.0f);
            std::copy (io.begin(), io.begin() + nb, depoisSob.begin() + pos);
        }
        const double e330 = energiaEm (depoisSob, 0, 330.0), e440 = energiaEm (depoisSob, 0, 440.0);
        verifica (e330 > 0.0 && e440 > 0.1 * e330, "looper: sobrepor junta uma camada nova ao loop");

        l.stop();
        std::fill (io.begin(), io.end(), 0.0f);
        for (int r = 0; r < 10; ++r)
            l.process (io.data(), bloco, 1.0f);
        float picoParado = 0.0f;
        std::fill (io.begin(), io.end(), 0.0f);
        l.process (io.data(), bloco, 1.0f);
        for (float v : io) picoParado = juce::jmax (picoParado, std::abs (v));
        l.clear();
        l.process (io.data(), bloco, 1.0f);
        verifica (picoParado < 1.0e-6f && l.getState() == loop::Looper::State::empty,
                  "looper: Parar silencia e Apagar esvazia o loop");
    }

    {
        // Metrónomo a 120 BPM: um clique a cada 0,5 s.
        loop::Metronome m;
        m.prepare (sr);
        juce::AudioBuffer<float> b (2, bloco);
        std::vector<double> cliques;
        float anterior = 0.0f;
        for (int pos = 0; pos < (int) (2.1 * sr); pos += bloco)
        {
            b.clear();
            m.process (b, bloco, true, 120.0, 0.5f);
            for (int i = 0; i < bloco; ++i)
            {
                const float v = std::abs (b.getSample (0, i));
                if (v > 0.05f && anterior <= 0.05f && (cliques.empty() || (pos + i) / sr - cliques.back() > 0.1))
                    cliques.push_back ((pos + i) / sr);
                anterior = v;
            }
        }
        bool certos = cliques.size() == 5;
        for (size_t i = 1; i < cliques.size(); ++i)
            certos = certos && std::abs ((cliques[i] - cliques[i - 1]) - 0.5) < 0.001;
        verifica (certos, "metrónomo: cliques a cada 0,5 s a 120 BPM");
    }

    {
        // Gravador: 1 s de áudio dá um .wav de DI com 1 s e um de som estéreo.
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GuitarForIdiotsTesteGravacao");
        pasta.deleteRecursively();
        juce::String erro;
        const bool comecou = p.recorder.start (pasta, sr, 2, erro);
        corre (p, sr, bloco, 1.0, true, 0);
        p.recorder.stop();

        juce::AudioFormatManager formatos;
        formatos.registerBasicFormats();
        const auto ficheiros = pasta.findChildFiles (juce::File::findFiles, false, "*.wav");
        bool di = false, som = false;
        for (const auto& f : ficheiros)
            if (std::unique_ptr<juce::AudioFormatReader> r (formatos.createReaderFor (f)); r != nullptr)
            {
                const bool umSegundo = std::abs ((double) r->lengthInSamples - sr) < bloco;
                if (f.getFileName().endsWith ("DI.wav")) di = umSegundo && r->numChannels == 1;
                if (f.getFileName().endsWith ("Som.wav")) som = umSegundo && r->numChannels == 2;
            }
        std::printf ("      Gravador: %d ficheiros em %s\n", ficheiros.size(), pasta.getFullPathName().toRawUTF8());
        verifica (comecou && di && som, "gravador: grava a DI (mono) e o som (estéreo) com a duração certa");
        pasta.deleteRecursively();
    }

    pastaTeste.deleteRecursively();

    std::printf (falhas == 0 ? "\nTodos os testes passaram.\n" : "\n%d teste(s) falharam.\n", falhas);
    return falhas == 0 ? 0 : 1;
}
