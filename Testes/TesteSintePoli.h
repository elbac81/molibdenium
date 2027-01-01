#pragma once

// (v1.26) O Synth polifónico: ouve as notas de um acorde, segue um bend, cala-se com a guitarra, e os sons ficam ao volume dela.
static void testaSintePoli (double sr, int bloco)
{
    const double doisPi = juce::MathConstants<double>::twoPi;
    // Uma corda: harmónicos que morrem (os agudos mais depressa), com um pouco de inarmonicidade.
    auto corda = [&] (std::vector<float>& x, double nota, double de, double dura, double bend = 0.0)
    {
        double fase = 0.0;
        for (int i = (int) (de * sr); i < juce::jmin ((int) x.size(), (int) ((de + dura) * sr)); ++i)
        {
            const double t = i / sr - de, f = 440.0 * std::pow (2.0, (nota + bend * juce::jlimit (0.0, 1.0, (t - 0.4) / 0.3) - 69.0) / 12.0);
            fase += f / sr;
            double y = 0.0;
            for (int h = 1; h <= 12 && h * f < 5000.0; ++h)
                y += std::sin (doisPi * h * fase * std::sqrt (1.0 + 3.0e-5 * h * h)) * std::sin (h * 0.45) / h * std::exp (-t * (0.6 + 0.35 * h));
            x[(size_t) i] += (float) (0.12 * y * juce::jmin (1.0, t * 800.0) * juce::jlimit (0.0, 1.0, (dura - t) * 100.0));
        }
    };
    using O = synth::OuvidoCordas;
    // 1. Os acordes: as notas certas entre 0,1 e 1 s depois da última corda.
    {
        const std::vector<std::vector<int>> acordes { { 40, 47, 52, 56, 59, 64 }, { 45, 52, 57, 60, 64 }, { 50, 57, 62, 66 }, { 43, 47, 50, 55, 59, 67 }, { 48, 52, 55, 60, 64 }, { 40, 47, 52 }, { 57, 60, 64 }, { 45 }, { 64 }, { 76 } };
        int certas = 0, todas = 0, aMais = 0, vezes = 0;
        double demora = 0.0;
        int contaDemora = 0;
        for (const auto& a : acordes)
        {
            std::vector<float> x ((size_t) (1.6 * sr), 0.0f);
            for (size_t c = 0; c < a.size(); ++c)
                corda (x, a[c], 0.2 + 0.008 * (double) c, 1.3);
            O o;
            o.prepare (sr);
            std::vector<double> quando (a.size(), -1.0);
            for (size_t i = 0; i < x.size(); ++i)
                if (o.push (x[i]))
                {
                    const double t = i / sr;
                    for (size_t c = 0; c < a.size(); ++c)
                        if (quando[c] < 0.0 && t > 0.2 && o.aSoar()[(size_t) (a[c] - O::notaMin)] > 0.5f)
                            quando[c] = t - 0.2 - 0.008 * (double) c;
                    if (t < 0.35 || t > 1.2)
                        continue;
                    ++vezes;
                    for (int n = 0; n < O::numNotas; ++n)
                    {
                        const bool e = std::find (a.begin(), a.end(), n + O::notaMin) != a.end(), ouve = o.aSoar()[(size_t) n] > 0.5f;
                        todas += e ? 1 : 0;
                        certas += e && ouve ? 1 : 0;
                        aMais += ! e && ouve ? 1 : 0;
                    }
                }
            for (double q : quando)
                if (q >= 0.0)
                {
                    demora += q;
                    ++contaDemora;
                }
        }
        const double c = 100.0 * certas / todas, m = 100.0 * aMais / todas, d = 1000.0 * demora / juce::jmax (1, contaDemora);
        std::printf ("      Synth polifónico, acordes sintéticos: %.0f %% das notas certas, %.0f %% a mais, ouvidas ao fim de %.0f ms\n", c, m, d);
        verifica (c > 85.0 && m < 20.0 && d < 35.0, "synth (v1.28): ouve as notas de um acorde inteiro, em menos de 35 ms e com poucas a mais");
    }
    // 2. Um bend de um tom: a altura segue-o.
    {
        std::vector<float> x ((size_t) (1.8 * sr), 0.0f);
        corda (x, 64.0, 0.1, 1.6, 2.0);
        O o;
        o.prepare (sr);
        for (size_t i = 0; i < (size_t) (1.2 * sr); ++i)
            o.push (x[i]);
        const float cents = 1200.0f * std::log2 (o.frequencia (66 - O::notaMin) / 369.99f);
        std::printf ("      Synth polifónico, no fim de um bend de um tom: %+.0f cents\n", cents);
        verifica (std::abs (cents) < 12.0f, "synth (v1.26): segue um bend");
    }
    // 3. Todos os sons, no programa inteiro.
    {
        std::vector<float> x ((size_t) (6.0 * sr), 0.0f);
        const int notas[][4] { { 45, 52, 57, 61 }, { 50, 57, 62, 66 }, { 40, 47, 52, 56 } };
        for (int a = 0; a < 3; ++a)
            for (int c = 0; c < 4; ++c)
                corda (x, notas[a][c], 0.1 + 1.2 * a + 0.01 * c, 1.15);
        float nivelDoTeste = -100.0f;   // (v1.27) o Nível, quando o teste o põe
        auto corre = [&] (int som, float mistura, int b)
        {
            BactoneProcessor p;
            p.setPlayConfigDetails (1, 2, sr, b);
            liga (p, "gate_on", 0.0f);
            if (som >= 0)
            {
                p.aplicaSomPoli (som);
                if (nivelDoTeste > -99.0f)
                    liga (p, "synth_nivel", nivelDoTeste);
                liga (p, "synth_mix", mistura);
                liga (p, "synth_on", 1.0f);
            }
            p.prepareToPlay (sr, b);
            juce::AudioBuffer<float> tudo (2, (int) x.size() / b * b), buf (2, b);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < tudo.getNumSamples(); pos += b)
            {
                buf.clear();
                buf.copyFrom (0, 0, x.data() + pos, b);
                p.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch)
                    tudo.copyFrom (ch, pos, buf, ch, 0, b);
            }
            return tudo;
        };
        const auto seco = corre (-1, 0.0f, bloco);
        const double base = sintetica::volumeK (seco, 0, sr);
        bool finitos = true, cala = true, reconhece = true;
        double pior = 0.0, estereo = 0.0;
        juce::String linha, fim;
        for (int s = 0; s < synth::SintePoli::numSons(); ++s)
        {
            const auto y = corre (s, 100.0f, bloco);
            const double v = sintetica::volumeK (y, 0, sr) - base;
            pior = juce::jmax (pior, std::abs (v));
            linha << BactoneProcessor::sonsPoliNomes[s] << " " << juce::String (v, 1) << "  ";
            for (int i = 0; i < y.getNumSamples(); ++i)
            {
                finitos = finitos && std::isfinite (y.getSample (0, i)) && std::abs (y.getSample (0, i)) <= 1.0f;
                estereo = juce::jmax (estereo, (double) std::abs (y.getSample (0, i) - y.getSample (1, i)));
            }
            if (const float resto = y.getMagnitude (0, y.getNumSamples() - (int) (0.05 * sr), (int) (0.05 * sr)); resto >= 0.03f)   // (a cauda do espaço mais comprido, 2,3 s depois da última nota; anda nos 0,024 a 0,027)
            {
                cala = false;
                fim << BactoneProcessor::sonsPoliNomes[s] << " " << juce::String (resto, 3) << "  ";
            }
            BactoneProcessor p;
            reconhece = reconhece && p.somPoliAgora() == -1;
            p.aplicaSomPoli (s);
            reconhece = reconhece && p.somPoliAgora() == s;
        }
        std::printf ("      Synth polifónico, volume contra a guitarra (dB): %s\n", linha.toRawUTF8());
        if (fim.isNotEmpty())
            std::printf ("      ainda soam no fim: %s\n", fim.toRawUTF8());
        verifica (finitos && cala && pior < 4.0, "synth (v1.26): os sons ficam perto do volume da guitarra e calam-se com ela");
        // (v1.28) Os 46 sons entre si, em acordes e em notas soltas (os pads somam as notas de um acorde, os baixos tocam uma só: conta a média).
        // Os guardados, sem o acerto, ficam com o volume que tinham.
        {
            std::vector<float> solo ((size_t) (4.0 * sr), 0.0f);
            const int linhaDoSolo[] { 57, 60, 64, 62, 69, 67, 64, 60 };
            for (int k = 0; k < 8; ++k)
                corda (solo, linhaDoSolo[k], 0.1 + 0.45 * k, 0.43);
            auto volume = [&] (const std::vector<float>& g, int som, bool igual)
            {
                synth::SintePoli s;
                s.prepare (sr);
                synth::SintePoli::Ajustes a;
                a.som = som;
                a.igual = igual;
                juce::AudioBuffer<float> y (2, (int) g.size() / 64 * 64);
                for (int pos = 0; pos < y.getNumSamples(); pos += 64)
                    s.process (g.data() + pos, y.getWritePointer (0, pos), y.getWritePointer (1, pos), 64, a);
                return sintetica::volumeK (y, 0, sr);
            };
            double espalha[2] {}, baixo[2] {};
            for (int igual = 0; igual < 2; ++igual)
            {
                double alto = -200.0, fundo = 200.0;
                for (int s = 0; s < synth::SintePoli::numSons(); ++s)
                {
                    const double v = 0.5 * (volume (x, s, igual > 0) + volume (solo, s, igual > 0));
                    alto = juce::jmax (alto, v);
                    fundo = juce::jmin (fundo, v);
                    if (s == 45)
                        baixo[igual] = v;
                }
                espalha[igual] = alto - fundo;
            }
            const BactoneProcessor deOrigem;
            std::printf ("      entre o som mais alto e o mais baixo, em acordes e notas soltas: %.1f dB (sem o acerto %.1f)\n", espalha[1], espalha[0]);
            verifica (espalha[1] < 5.5 && espalha[1] < espalha[0] - 0.5, "synth (v1.28): os 46 sons ficam mais perto uns dos outros em volume");
            verifica (std::abs (baixo[0] - baixo[1] - 3.0) < 0.1 && deOrigem.params.getRawParameterValue ("synth_igual")->load() < 0.5f, "synth (v1.28): os sons guardados ficam com o volume que tinham");
        }
        std::printf ("      reconhece %d, maior diferença entre os lados %.3f\n", (int) reconhece, estereo);
        verifica (reconhece && estereo > 0.05, "synth (v1.26): os sons escolhem-se e reconhecem-se, e saem em estéreo");
        // (v1.27) O Toque e o Crescer: quanto brilha uma palhetada forte contra uma fraca, e o fim da nota contra o princípio.
        {
            auto brilho = [&] (float forca, float toque, float cresce, double de)
            {
                std::vector<float> g ((size_t) (3.0 * sr), 0.0f);
                corda (g, 57.0, 0.1, 2.8);
                synth::SintePoli s;
                s.prepare (sr);
                synth::SintePoli::Ajustes aj;
                aj.som = 28;   // o Lead clássico
                aj.toque = toque;
                aj.cresce = cresce;
                aj.sustentacao = 1.0f;
                double alto = 0.0, tudo = 0.0, antes = 0.0;
                for (size_t pos = 0; pos + 64 <= g.size(); pos += 64)
                {
                    float x64[64], e[64], d[64];
                    for (int i = 0; i < 64; ++i)
                        x64[i] = forca * g[pos + (size_t) i];
                    s.process (x64, e, d, 64, aj);
                    for (int i = 0; i < 64; ++i)
                    {
                        const double m = 0.5 * (e[i] + d[i]), dif = m - std::exchange (antes, m);
                        if ((double) pos > de * sr && (double) pos < (de + 0.4) * sr)
                        {
                            alto += dif * dif;
                            tudo += m * m;
                        }
                    }
                }
                return 10.0 * std::log10 (alto / tudo);
            };
            const double t0 = brilho (1.0f, 0.0f, 0.0f, 0.2) - brilho (0.15f, 0.0f, 0.0f, 0.2), t5 = brilho (1.0f, 5.0f, 0.0f, 0.2) - brilho (0.15f, 5.0f, 0.0f, 0.2),
                         t10 = brilho (1.0f, 10.0f, 0.0f, 0.2) - brilho (0.15f, 10.0f, 0.0f, 0.2);
            const double fica = brilho (1.0f, 5.0f, 0.0f, 2.2) - brilho (1.0f, 5.0f, 0.0f, 0.2), abre = brilho (1.0f, 5.0f, 10.0f, 2.2) - brilho (1.0f, 5.0f, 10.0f, 0.2);
            std::printf ("      Synth: uma palhetada forte brilha mais do que uma fraca %.1f / %.1f / %.1f dB com o Toque a 0, 5 e 10; do princípio ao fim da nota %+.1f dB, com o Crescer %+.1f\n", t0, t5, t10, fica, abre);
            verifica (std::abs (t0) < 0.6 && t5 > t0 + 0.4 && t10 > t5 + 2.0 && abre > fica + 2.0, "synth (v1.27): o Toque e o Crescer fazem o que dizem");
        }
        // Nos degraus de poupança: o mesmo volume, as mesmas notas, e trocar a meio não estala.
        {
            synth::SintePoli inteiro, leve, troca;
            float saltoI = 0.0f, saltoT = 0.0f, antesI = 0.0f, antesT = 0.0f;
            double eI = 0.0, eL = 0.0;
            for (auto* q : { &inteiro, &leve, &troca })
                q->prepare (sr);
            for (int som : { 1, 30 })
                for (int pos = 0; pos + 64 <= (int) x.size(); pos += 64)
                {
                    float e[3][64], d[64];
                    synth::SintePoli::Ajustes aj;
                    aj.som = som;
                    inteiro.process (x.data() + pos, e[0], d, 64, aj);
                    aj.leve = 2;
                    leve.process (x.data() + pos, e[1], d, 64, aj);
                    aj.leve = (pos / 12800) % 3;
                    troca.process (x.data() + pos, e[2], d, 64, aj);
                    for (int i = 0; i < 64; ++i)
                    {
                        eI += e[0][i] * e[0][i];
                        eL += e[1][i] * e[1][i];
                        saltoI = juce::jmax (saltoI, std::abs (e[0][i] - std::exchange (antesI, e[0][i])));
                        saltoT = juce::jmax (saltoT, std::abs (e[2][i] - std::exchange (antesT, e[2][i])));
                    }
                }
            const double dB = 10.0 * std::log10 (eL / eI);
            std::printf ("      Synth polifónico, no degrau mais leve: %+.1f dB; maior salto entre amostras %.3f inteiro, %.3f a trocar\n", dB, saltoI, saltoT);
            verifica (std::abs (dB) < 1.5 && saltoT < 1.5f * saltoI, "synth (v1.26): os degraus de poupança têm o mesmo volume e trocar entre eles não estala");
        }
        const auto a = corre (0, 60.0f, 64), b = corre (0, 60.0f, 512);
        float dif = 0.0f;
        for (int i = 0; i < juce::jmin (a.getNumSamples(), b.getNumSamples()); ++i)
            dif = juce::jmax (dif, std::abs (a.getSample (0, i) - b.getSample (0, i)));
        verifica (dif < 0.02f, "synth (v1.26): soa igual com blocos de 64 e de 512");
        std::printf ("      Synth polifónico, blocos de 64 contra 512: diferença máxima %.4f\n", dif);
        // (v1.27) As notas muito graves: na 1.26 a corda dedilhada lia fora da sua linha abaixo dos 30 Hz (o Baixo de dedos na oitava de
        // baixo, até ao Lá# grave). Tocados à mão desde a nota MIDI 12, todos os sons dão som válido (o fluxo «Memória» vê o resto), e o
        // Mi grave nesse som e nessa oitava sai nos 20,6 Hz.
        {
            bool validos = true;
            float e[64], d[64];
            synth::SintePoli mao;
            mao.prepare (sr, true);
            for (int som = 0; som < synth::SintePoli::numSons(); ++som)
            {
                synth::SintePoli::Ajustes aj;
                aj.som = som;
                for (int n = 12; n <= 44; n += 2)
                {
                    mao.nota (n, n % 4 == 0 ? 0.9f : 0.3f, (int) (0.03 * sr));
                    for (int k = 0; k < 5; ++k)
                    {
                        mao.process (nullptr, e, d, k % 2 == 0 ? 64 : 37, aj);
                        for (int i = 0; i < 37; ++i)
                            validos = validos && std::isfinite (e[i]) && std::isfinite (d[i]) && std::abs (e[i]) < 4.0f;
                    }
                }
                mao.larga();
            }
            int baixo = -1;
            for (int som = 0; som < synth::SintePoli::numSons(); ++som)
                if (juce::String::fromUTF8 (synth::SintePoli::nomeDoSom (som)) == "Baixo de dedos")
                    baixo = som;
            std::vector<float> g ((size_t) (3.0 * sr), 0.0f), y;
            corda (g, 40.0, 0.1, 2.8);
            synth::SintePoli s;
            s.prepare (sr);
            synth::SintePoli::Ajustes aj;
            aj.som = juce::jmax (0, baixo);
            aj.oitava = -1;
            aj.sustentacao = 1.0f;
            aj.espaco = 0.0f;
            for (size_t pos = 0; pos + 64 <= g.size(); pos += 64)
            {
                s.process (g.data() + pos, e, d, 64, aj);
                for (int i = 0; i < 64; ++i)
                {
                    validos = validos && std::isfinite (e[i]) && std::isfinite (d[i]);
                    y.push_back (0.5f * (e[i] + d[i]));
                }
            }
            // O período, pela autocorrelação entre 1 e 2,5 s (de 15 a 30 Hz).
            const int de = (int) sr, n = (int) (1.5 * sr);
            double melhor = -1.0, energia = 0.0;
            int periodo = 0;
            for (int i = 0; i < n; ++i)
                energia += (double) y[(size_t) (de + i)] * y[(size_t) (de + i)];
            for (int lag = (int) (sr / 30.0); lag <= (int) (sr / 15.0); ++lag)
            {
                double c = 0.0;
                for (int i = 0; i + lag < n; i += 2)
                    c += (double) y[(size_t) (de + i)] * y[(size_t) (de + i + lag)];
                if (c > melhor)
                {
                    melhor = c;
                    periodo = lag;
                }
            }
            const double hz = periodo > 0 ? sr / periodo : 0.0;
            std::printf ("      Synth: o Baixo de dedos na oitava de baixo, no Mi grave: %.2f Hz (certo: 20,60), volume %.1f dB; sons válidos nas notas graves: %d\n",
                         hz, 10.0 * std::log10 (energia / n + 1.0e-12), (int) validos);
            verifica (validos && baixo >= 0 && std::abs (hz / 20.6 - 1.0) < 0.03 && energia / n > 1.0e-5,
                      "synth (v1.27): as cordas dedilhadas nas notas muito graves dão a nota certa (antes liam fora da linha)");
        }
        // (v1.27) O Nível. De origem (-6 dB) o polifónico soa como na 1.26, amostra a amostra; a 0 dB, 6 dB acima. Um Synth novo (posto
        // na fila, ou o «Polifónico» ligado na gaveta) entra a 0 dB; um estado guardado sem o Nível (os da 1.26) fica a -6.
        {
            const auto deOrigem = corre (0, 100.0f, bloco);
            nivelDoTeste = -6.0f;
            const auto menos6 = corre (0, 100.0f, bloco);
            nivelDoTeste = 0.0f;
            const auto zero = corre (0, 100.0f, bloco);
            nivelDoTeste = -12.0f;   // (abaixo do limitador do fim da cadeia, os 6 dB medem-se certos)
            const auto menos12 = corre (0, 100.0f, bloco);
            nivelDoTeste = -100.0f;
            bool igual = true;
            for (int i = 0; i < deOrigem.getNumSamples(); ++i)
                igual = igual && deOrigem.getSample (0, i) == menos6.getSample (0, i) && deOrigem.getSample (1, i) == menos6.getSample (1, i);
            const double sobe = sintetica::volumeK (zero, 0, sr) - sintetica::volumeK (menos6, 0, sr);
            const double seis = sintetica::volumeK (menos6, 0, sr) - sintetica::volumeK (menos12, 0, sr);
            auto nivel = [] (BactoneProcessor& q) { return q.params.getRawParameterValue ("synth_nivel")->load(); };
            auto novo = [] (BactoneProcessor& q) { return q.params.getRawParameterValue ("synth_novo")->load() > 0.5f; };
            BactoneProcessor p;
            p.prepareToPlay (sr, bloco);
            const bool origem = std::abs (nivel (p) + 6.0f) < 0.01f;
            auto editor = abreEditor (p);
            auto* palco = dynamic_cast<BactoneEditor*> (editor.get())->getStageView();
            for (const auto& outro : p.getNaFila (p.filaDe ("SINTETIZADOR")))
                if (p.estaNaFila (outro))
                    palco->removePedal (outro);
            const bool entrou = palco->poePedal ("SINTETIZADOR") && novo (p) && std::abs (nivel (p)) < 0.01f;
            // o antigo, e o «Polifónico» ligado na gaveta
            liga (p, "synth_novo", 0.0f);
            liga (p, "synth_nivel", -6.0f);
            palco->abrePropriedades ("SINTETIZADOR");
            auto& painel = palco->getPainelPropriedades();
            painel.refresh ({}, {});
            bool pilula = false;
            for (auto* c : painel.getChildren())
                if (auto* b = dynamic_cast<stage::PilulaTexto*> (c); b != nullptr && b->getComponentID() == "synth_novo" && b->onClick != nullptr)
                {
                    b->onClick();
                    pilula = novo (p) && std::abs (nivel (p)) < 0.01f;
                    break;
                }
            // um estado como os da 1.26: sem o Nível
            liga (p, "synth_nivel", 3.0f);
            juce::MemoryBlock estado;
            p.getStateInformation (estado);
            auto xml = juce::AudioProcessor::getXmlFromBinary (estado.getData(), (int) estado.getSize());
            int tirados = 0;
            std::function<void (juce::XmlElement&)> tira = [&] (juce::XmlElement& e)
            {
                for (auto* f = e.getFirstChildElement(); f != nullptr;)
                {
                    auto* seguinte = f->getNextElement();
                    if (f->getStringAttribute ("id") == "synth_nivel")
                    {
                        e.removeChildElement (f, true);
                        ++tirados;
                    }
                    else
                        tira (*f);
                    f = seguinte;
                }
            };
            bool antigo = false;
            if (xml != nullptr)
            {
                tira (*xml);
                juce::MemoryBlock semNivel;
                juce::AudioProcessor::copyXmlToBinary (*xml, semNivel);
                BactoneProcessor q;
                q.setStateInformation (semNivel.getData(), (int) semNivel.getSize());
                antigo = tirados == 1 && novo (q) && std::abs (nivel (q) + 6.0f) < 0.01f;
            }
            std::printf ("      Synth, Nível: de origem igual ao bit %d; de -12 para -6 dB sobe %.2f dB e de -6 para 0 dB %.2f (o limitador segura os picos); Synth novo a 0 dB %d, pela pílula %d; estado sem o Nível fica a -6 dB %d\n",
                         (int) igual, seis, sobe, (int) entrou, (int) pilula, (int) antigo);
            verifica (origem && igual && std::abs (seis - 6.0) < 0.1 && sobe > 5.0 && sobe < 6.1, "synth (v1.27): o Nível a -6 dB (de origem) é o volume da 1.26, e a 0 dB fica 6 dB acima");
            verifica (entrou && pilula && antigo, "synth (v1.27): um Synth novo entra a 0 dB e um som guardado sem o Nível fica como era");
        }
        // (v1.27) O mesmo som a qualquer taxa da placa. As constantes «por amostra» davam às cordas dedilhadas +4 a +10 dB nos agudos a
        // 96 kHz. As mesmas notas, tocadas à mão a 48 e a 96 kHz: os agudos (três oitavas, de 1 a 8 kHz) ficam a menos de 3,5 dB.
        {
            auto agudos = [] (int som, double taxa)
            {
                synth::SintePoli s;
                s.prepare (taxa, true);
                synth::SintePoli::Ajustes aj;
                aj.som = som;
                aj.espaco = 0.0f;
                std::array<juce::dsp::IIR::Filter<float>, 6> f;
                for (size_t b = 0; b < 3; ++b)
                    f[2 * b].coefficients = f[2 * b + 1].coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (taxa, 1414.0f * (float) (1 << b), 1.41f);
                std::array<double, 3> e {};
                float l[64], r[64];
                for (int n = 0; n < 16; ++n)
                {
                    s.nota (40 + (n * 7) % 36, 0.8f, (int) (0.4 * taxa));
                    for (int k = 0; k < (int) (0.5 * taxa / 64.0); ++k)
                    {
                        s.process (nullptr, l, r, 64, aj);
                        for (int i = 0; i < 64; ++i)
                            for (size_t b = 0; b < 3; ++b)
                            {
                                const float y = f[2 * b + 1].processSample (f[2 * b].processSample (0.5f * (l[i] + r[i])));
                                e[b] += (double) y * y / taxa;
                            }
                    }
                }
                return e;
            };
            double pior = 0.0;
            juce::String linha;
            for (const char* nome : { "Harpa", "Pizzicato", "Cravo", "Baixo de dedos" })
            {
                int som = 0;
                for (int i = 0; i < synth::SintePoli::numSons(); ++i)
                    if (juce::String::fromUTF8 (synth::SintePoli::nomeDoSom (i)) == nome)
                        som = i;
                const auto a = agudos (som, 48000.0), b = agudos (som, 96000.0), c = agudos (som, 44100.0);
                for (size_t k = 0; k < 3; ++k)
                {
                    const double d96 = 10.0 * std::log10 (b[k] / a[k]), d44 = 10.0 * std::log10 (c[k] / a[k]);
                    pior = juce::jmax (pior, std::abs (d96), std::abs (d44));
                    linha << juce::String (d96, 1) << " ";
                }
                linha << " ";
            }
            std::printf ("      Synth, cordas dedilhadas a 96 kHz contra 48 kHz (dB, 1-2, 2-4 e 4-8 kHz; Harpa, Pizzicato, Cravo, Baixo de dedos): %s; a maior diferença %.1f dB\n", linha.toRawUTF8(), pior);
            verifica (pior < 3.5, "synth (v1.27): as cordas dedilhadas soam o mesmo a 44,1, 48 e 96 kHz (eram +4 a +10 dB nos agudos a 96 kHz)");
        }
    }
}
