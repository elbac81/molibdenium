#pragma once

// (v1.27) O teste de esforço e os estados guardados estragados. Nasceram na volta a fundo de 31/12/2026, fora do projeto, e acharam um
// erro de memória que já estava na 1.26 (a corda dedilhada do Synth nas notas muito graves) e 55 reservas de memória na thread de áudio
// (a tabela dos acordes do arpejador). Ficam aqui para correrem a cada alteração: em Linux contam as reservas, e no fluxo «Memória» do
// GitHub correm com os verificadores de memória.
namespace testeEsforco
{
    // Números ao acaso iguais em todas as máquinas (as distribuições da biblioteca de C++ mudam de compilador para compilador).
    struct Acaso
    {
        std::mt19937 motor;
        explicit Acaso (unsigned semente) : motor (semente) {}
        float u() { return (float) (motor() >> 8) * (1.0f / 16777216.0f); }
        int entre (int a, int b) { return a + (int) (motor() % (unsigned) (b - a + 1)); }
    };

    // Parâmetros ao acaso (todos, de um a seis de cada vez, pedais a ligar e a desligar, a ordem das filas a mudar) com uma guitarra a
    // passar, em blocos de 1 a 512 amostras. O som tem de ser sempre válido e dentro do limitador, a thread de áudio não pode reservar
    // memória, e com tudo de volta à origem o som tem de morrer. Com 'comNam', os modelos de exemplo no amp, no pedal e no outboard.
    inline void corre (unsigned semente, double segundos, double sr, bool comNam)
    {
        Acaso acaso (semente);
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, 512);
        bool carregou = true;
        if (comNam)
        {
            juce::String erro;
            const juce::File pasta (BACTONE_NAM_EXEMPLOS);
            carregou = p.loadNamModel (0, pasta.getChildFile ("wavenet_a1_standard.nam"), erro) && p.loadNamModel (1, pasta.getChildFile ("wavenet_a1_standard.nam"), erro);
            carregou = p.loadCapturaOd (pasta.getChildFile ("wavenet_a1_standard.nam"), erro) && carregou;
            carregou = p.loadOutboard (0, pasta.getChildFile ("wavenet_a1_standard.nam"), erro) && carregou;
        }
        p.prepareToPlay (sr, 512);
        std::vector<juce::RangedAudioParameter*> ps, ons;
        for (auto* q : p.getParameters())
            if (auto* w = dynamic_cast<juce::RangedAudioParameter*> (q))
            {
                ps.push_back (w);
                if (w->paramID.endsWith ("_on"))
                    ons.push_back (w);
            }
        juce::String agora, antes;
        auto poe = [&agora] (juce::RangedAudioParameter* q, float v)
        {
            q->setValueNotifyingHost (v);
            agora << q->paramID << "=" << juce::String (q->convertFrom0to1 (q->getValue()), 3) << " ";
        };
        // A guitarra: palhetadas de 1 a 6 notas; de vez em quando silêncio, ruído no máximo, contínua ou um valor minúsculo.
        struct Nota { double f, t, amp, cai; };
        std::vector<Nota> notas;
        notas.reserve (32);
        juce::int64 proxima = 0, fimEspecial = 0, proximoEspecial = (juce::int64) (4.0 * sr), pos = 0;
        int especial = 0;
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        midi.ensureSize (4096);   // (como um anfitrião: a lista dos eventos já vem com lugar)
        const int tamanhos[] { 64, 64, 64, 64, 64, 64, 64, 64, 32, 128, 256, 512, 16, 1, 7, 441, 480, 100 };
        const auto total = (juce::int64) (segundos * sr);
        int ateMudar = 0, blocos = 0, reservas = 0, blocosComReservas = 0;
        float pico = 0.0f;
        bool valido = true;
        juce::String ondeFalhou, ondeReservou;
        while (pos < total && valido)
        {
            if (--ateMudar <= 0)
            {
                ateMudar = acaso.entre (1, 40);
                antes = agora;
                agora.clear();
                const int quantos = acaso.entre (1, 6);
                for (int k = 0; k < quantos; ++k)
                {
                    float v = acaso.u();
                    const float r = acaso.u();
                    v = r < 0.15f ? 0.0f : r < 0.3f ? 1.0f : v;
                    poe (ps[(size_t) acaso.entre (0, (int) ps.size() - 1)], v);
                }
                if (acaso.u() < 0.3f && ! ons.empty())
                {
                    auto* q = ons[(size_t) acaso.entre (0, (int) ons.size() - 1)];
                    poe (q, q->getValue() > 0.5f ? 0.0f : 1.0f);
                }
                if (acaso.u() < 0.03f)
                {
                    juce::StringArray todos, frente, loop;
                    for (auto* s : BactoneProcessor::pedaisFrente)
                        todos.add (s);
                    for (auto* s : BactoneProcessor::pedaisLoop)
                        todos.add (s);
                    for (int i = todos.size() - 1; i > 0; --i)
                        todos.strings.swap (i, acaso.entre (0, i));
                    const int corte = acaso.entre (0, todos.size());
                    for (int i = 0; i < todos.size(); ++i)
                        (i < corte ? frente : loop).add (todos[i]);
                    p.setPedalOrders (frente, loop);
                    agora << "ORDEM(" << corte << ") ";
                }
            }
            const int n = tamanhos[acaso.entre (0, (int) std::size (tamanhos) - 1)];
            for (int i = 0; i < n; ++i)
            {
                const juce::int64 t = pos + i;
                if (t >= proximoEspecial)
                {
                    const float r = acaso.u();
                    especial = r < 0.5f ? 1 : r < 0.65f ? 2 : r < 0.8f ? 3 : 4;
                    fimEspecial = t + (juce::int64) (sr * (especial == 1 ? 0.5 + 2.5 * acaso.u() : 0.25));
                    proximoEspecial = t + (juce::int64) (sr * (3.0 + 6.0 * acaso.u()));
                    notas.clear();
                }
                if (especial != 0 && t >= fimEspecial)
                    especial = 0;
                if (t >= proxima)
                {
                    const int q = acaso.entre (1, 6);
                    if (notas.size() > 10)
                        notas.erase (notas.begin(), notas.begin() + q);
                    for (int k = 0; k < q; ++k)
                    {
                        const float a = acaso.u(), b = acaso.u();
                        notas.push_back ({ 82.4 * std::exp2 (acaso.entre (0, 46) / 12.0), 0.0, 0.03 + 0.5 * a * b, 0.8 + 3.0 * acaso.u() });
                    }
                    const float a = acaso.u(), b = acaso.u();
                    proxima = t + (juce::int64) (sr * (0.08 + 1.2 * a * b));
                }
                double x = 0.0;
                for (auto& o : notas)
                {
                    const double w = juce::MathConstants<double>::twoPi * o.f * o.t;
                    x += o.amp * std::exp (-o.t * o.cai) * juce::jmin (1.0, o.t * 500.0) * (std::sin (w) + 0.5 * std::sin (2.0 * w + 1.0) + 0.3 * std::sin (3.0 * w + 2.0) + 0.15 * std::sin (5.0 * w));
                    o.t += 1.0 / sr;
                }
                float s = (float) juce::jlimit (-1.0, 1.0, x);
                if (especial == 1)      s = 0.0f;
                else if (especial == 2) s = 2.0f * acaso.u() - 1.0f;
                else if (especial == 3) s = 0.5f;
                else if (especial == 4) s = 1.0e-30f;
                buf.setSample (0, i, s);
                buf.setSample (1, i, 0.0f);
            }
            juce::AudioBuffer<float> vista (buf.getArrayOfWritePointers(), 2, n);
            midi.clear();
           #if TONEDRAW_CONTA_RESERVAS
            reservasFeitas = 0;
            contaReservas = blocos > 300;   // (os primeiros blocos aquecem: rampas, a IR e os modelos a chegar)
           #endif
            p.processBlock (vista, midi);
           #if TONEDRAW_CONTA_RESERVAS
            contaReservas = false;
            if (blocos > 300 && reservasFeitas > 0)
            {
                reservas += reservasFeitas;
                if (++blocosComReservas <= 3)
                    ondeReservou << reservasFeitas << " aos " << juce::String ((double) pos / sr, 2) << " s depois de [" << agora << "] ";
            }
           #endif
            for (int c = 0; c < 2 && valido; ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float v = vista.getSample (c, i);
                    if (! std::isfinite (v))
                    {
                        valido = false;
                        ondeFalhou << "aos " << juce::String ((double) pos / sr, 2) << " s, bloco de " << n << ": [" << agora << "] antes: [" << antes << "]";
                        break;
                    }
                    pico = juce::jmax (pico, std::abs (v));
                }
            ++blocos;
            pos += n;
        }
        // Tudo à origem e 8 s de silêncio: o som tem de morrer.
        for (auto* q : ps)
            q->setValueNotifyingHost (q->getDefaultValue());
        float resto = 0.0f;
        const int blocosDeSilencio = (int) (8.0 * sr / 64.0);
        for (int k = 0; k < blocosDeSilencio && valido; ++k)
        {
            buf.clear();
            juce::AudioBuffer<float> vista (buf.getArrayOfWritePointers(), 2, 64);
            midi.clear();
            p.processBlock (vista, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 64; ++i)
                {
                    valido = valido && std::isfinite (vista.getSample (c, i));
                    if (k > blocosDeSilencio * 7 / 8)
                        resto = juce::jmax (resto, std::abs (vista.getSample (c, i)));
                }
        }
        std::printf ("      Esforço (semente %u, %.0f s a %.0f Hz%s): %d blocos, %d parâmetros, pico %.2f, no fim %.1e, reservas de memória no áudio %d%s%s\n",
                     semente, segundos, sr, comNam ? ", com modelos" : "", blocos, (int) ps.size(), pico, resto,
                     reservas, ondeReservou.isNotEmpty() ? (" (" + ondeReservou + ")").toRawUTF8() : "", ondeFalhou.isNotEmpty() ? ("; SOM INVÁLIDO " + ondeFalhou).toRawUTF8() : "");
        verifica (valido && carregou && pico <= 1.2f, "esforço (v1.27): com os parâmetros todos ao acaso, o som é sempre válido e não passa do limitador");
        verifica (resto < 1.0e-3f, "esforço (v1.27): com tudo de volta à origem, o som morre (nada fica preso)");
        verifica (reservas == 0, "esforço (v1.27): com os parâmetros todos ao acaso, a thread de áudio não reserva memória");
    }

    // Estados guardados estragados: parte-se de um estado verdadeiro, com tudo mexido, e estraga-se (valores absurdos, atributos a
    // menos, bocados cortados ou repetidos, bytes trocados, cortado a meio, lixo puro). Carrega-se e processa-se som: tem de ser válido.
    inline void estados (unsigned semente, int quantos)
    {
        Acaso acaso (semente);
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, 48000.0, 256);
        p.prepareToPlay (48000.0, 256);
        for (auto* q : p.getParameters())
            q->setValueNotifyingHost (acaso.u());
        juce::MemoryBlock base;
        p.getStateInformation (base);
        const auto xml = juce::AudioProcessor::getXmlFromBinary (base.getData(), (int) base.getSize());
        const auto texto = xml != nullptr ? xml->toString() : juce::String();
        const char* absurdos[] { "nan", "inf", "-inf", "1e30", "-1e30", "", "-1", "999999", "0.5", "abc", "1e-40", "2147483648", "-2147483649", "9", "true",
                                 "COMPRESSOR,COMPRESSOR,??,,,DELAY", "{}", "<a>", "\xc3\xa7\xc3\xa3o" };
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        int invalidos = 0, carregados = 0;
        for (int k = 0; k < quantos; ++k)
        {
            juce::MemoryBlock m;
            const int tipo = acaso.entre (0, 9);
            if (xml != nullptr && tipo < 7)
            {
                auto t = texto;
                const int vezes = acaso.entre (1, 12);
                for (int v = 0; v < vezes; ++v)
                {
                    const int a = t.indexOf (acaso.entre (0, juce::jmax (0, t.length() - 2)), "=\"");
                    const int b = a >= 0 ? t.indexOf (a + 2, "\"") : -1;
                    if (b < 0)
                        continue;
                    const int o = acaso.entre (0, 24);
                    if (o < 19)      t = t.substring (0, a + 2) + juce::String::fromUTF8 (absurdos[o]) + t.substring (b);
                    else if (o < 21) t = t.substring (0, a) + t.substring (b + 1);
                    else if (o < 23) t = t.substring (0, b) + t.substring (juce::jmin (t.length(), b + acaso.entre (10, 4000)));
                    else             t = t.substring (0, b) + t.substring (a, juce::jmin (t.length(), b + acaso.entre (10, 2000))) + t.substring (b);
                }
                if (auto x = juce::parseXML (t))
                    juce::AudioProcessor::copyXmlToBinary (*x, m);
                else
                    m.append (t.toRawUTF8(), t.getNumBytesAsUTF8());
            }
            else
            {
                m = base;
                if (tipo == 7)
                    for (int v = acaso.entre (1, 40); v > 0; --v)
                        static_cast<char*> (m.getData())[acaso.entre (0, (int) m.getSize() - 1)] = (char) acaso.entre (0, 255);
                else if (tipo == 8)
                    m.setSize ((size_t) acaso.entre (0, (int) m.getSize()));
                else
                {
                    m.setSize ((size_t) acaso.entre (0, 4096));
                    for (size_t i = 0; i < m.getSize(); ++i)
                        static_cast<char*> (m.getData())[i] = (char) acaso.entre (0, 255);
                }
            }
            p.setStateInformation (m.getData(), (int) m.getSize());
            ++carregados;
            bool valido = true;
            for (int b = 0; b < 12 && valido; ++b)
            {
                for (int i = 0; i < 256; ++i)
                {
                    const double t = (b * 256 + i) / 48000.0;
                    buf.setSample (0, i, (float) (0.3 * std::sin (juce::MathConstants<double>::twoPi * 196.0 * t) + 0.2 * std::sin (juce::MathConstants<double>::twoPi * 311.0 * t)));
                    buf.setSample (1, i, 0.0f);
                }
                midi.clear();
                p.processBlock (buf, midi);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i)
                        valido = valido && std::isfinite (buf.getSample (c, i));
            }
            invalidos += valido ? 0 : 1;
            juce::MemoryBlock volta;
            p.getStateInformation (volta);   // (guardar depois de carregar lixo também não pode falhar)
        }
        std::printf ("      Estados estragados (semente %u): %d carregados, %d com som inválido\n", semente, carregados, invalidos);
        verifica (xml != nullptr && carregados == quantos && invalidos == 0, "estados (v1.27): um estado guardado estragado carrega-se sem deitar o programa abaixo e o som fica válido");
    }

    // Na bateria de todos os dias: curto. «BactoneTeste --esforco [semente segundos taxa [nam]]» e «--estados [semente quantos]» para mais.
    inline void testes()
    {
        corre (1, 12.0, 48000.0, false);
        corre (2, 8.0, 44100.0, false);
        corre (3, 8.0, 96000.0, false);
        corre (4, 8.0, 48000.0, true);
        corre (5, 5.0, 192000.0, false);
        estados (1, 200);
    }
}
