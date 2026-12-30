#pragma once

// (v1.23) O EQ paramétrico: sinos dinâmicos, cortes de 24 dB, inclinação, nível, «Achar aspereza» e os sons prontos. BactoneTeste --eq.

static void testaEqLuxo (double sr, int bloco)
{
    using E = fx::ParametricEq;
    using Vec = std::vector<float>;
    auto dB = [] (double v) { return 20.0 * std::log10 (v + 1.0e-12); };
    auto corre = [&] (Vec x, const E::Settings& s, std::vector<float>* abre = nullptr, int sino = 0)
    {
        E e;
        e.prepare (sr);
        Vec nada ((size_t) (0.2 * sr), 0.0f);
        for (int p = 0; p < (int) nada.size(); p += bloco) e.process (nada.data() + p, juce::jmin (bloco, (int) nada.size() - p), true, s);
        for (int p = 0; p < (int) x.size(); p += bloco)
        {
            e.process (x.data() + p, juce::jmin (bloco, (int) x.size() - p), true, s);
            if (abre != nullptr) abre->push_back (e.getAtua (sino));
        }
        return x;
    };
    auto nivel = [&] (const Vec& x, double hz, double de, double dura) { double a = 0.0, b = 0.0; const int i0 = (int) (de * sr), n = (int) (dura * sr); for (int i = i0; i < i0 + n; ++i) { const double j = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i - i0) / n), w = juce::MathConstants<double>::twoPi * hz * i / sr; a += j * x[(size_t) i] * std::cos (w); b += j * x[(size_t) i] * std::sin (w); } return 4.0 * std::sqrt (a * a + b * b) / n; };

    // 1. A resposta medida é a que se desenha, com tudo ligado (cortes de 24 dB, inclinação e nível).
    {
        E::Settings s;
        s.hpHz = 120.0f; s.lpHz = 6000.0f; s.corte24 = 1.0f; s.inclinaDb = 3.0f; s.nivelDb = -2.0f; s.midDb = 5.0f; s.mid2Db = -4.0f;
        double pior = 0.0;
        for (const double hz : { 60.0, 120.0, 400.0, 800.0, 2000.0, 6000.0, 9000.0 })
        {
            const auto y = corre (testeBoost::seno (sr, hz, 1.2, 0.1f), s);
            pior = juce::jmax (pior, std::abs (dB (nivel (y, hz, 0.4, 0.7) / 0.1) - E::responseDb (sr, s, hz)));
        }
        E::Settings c12, c24;
        c12.hpHz = c24.hpHz = 200.0f;
        c24.corte24 = 1.0f;
        const double cai12 = E::responseDb (sr, c12, 50.0), cai24 = E::responseDb (sr, c24, 50.0), quina = E::responseDb (sr, c24, 200.0);
        std::printf ("      EQ paramétrico: o som e a curva diferem %.3f dB; duas oitavas abaixo do corte %.1f dB (12) e %.1f dB (24), na quina %.2f dB\n", pior, cai12, cai24, quina);
        verifica (pior < 0.1 && std::abs (cai12 + 24.0) < 0.5 && std::abs (cai24 + 48.0) < 0.5 && std::abs (quina + 3.0) < 0.1, "EQ paramétrico (v1.23): os cortes de 24 dB, a inclinação e o nível fazem o que a curva mostra");
    }
    // 2. O sino dinâmico: a palhetada normal passa quase inteira, a que salta leva o corte; e o volume da guitarra não conta.
    {
        auto mede = [&] (float volume)
        {
            Vec x ((size_t) (12.0 * sr), 0.0f);
            for (int n = 0; n < 24; ++n)   // de meio em meio segundo; as duas últimas 10 dB mais fortes nos 3 kHz
                for (int i = 0; i < (int) (0.5 * sr); ++i)
                {
                    const double t = i / sr, w = juce::MathConstants<double>::twoPi * t;
                    x[(size_t) (n * (int) (0.5 * sr) + i)] = volume * (float) (std::exp (-2.0 * t) * juce::jmin (1.0, t / 0.002) * (0.3 * std::sin (220.0 * w) + (n >= 22 ? 0.095 : 0.03) * std::sin (3000.0 * w)));
                }
            E::Settings s;
            s.mid2Hz = 3000.0f; s.mid2Db = -9.0f; s.mid2Q = 1.4f; s.mid2Din = 1.0f;
            const auto y = corre (x, s);
            auto corte = [&] (double de) { return dB (nivel (y, 3000.0, de, 0.2) / nivel (x, 3000.0, de, 0.2)); };
            return std::array<double, 3> { corte (9.05), corte (11.05), dB (nivel (y, 220.0, 11.05, 0.2) / nivel (x, 220.0, 11.05, 0.2)) };
        };
        const auto a = mede (1.0f), b = mede (0.1f);
        std::printf ("      Sino dinâmico de -9 dB: palhetada normal %.1f dB, a áspera %.1f dB (20 dB mais baixo: %.1f e %.1f), o fundo %.2f dB\n", a[0], a[1], b[0], b[1], a[2]);
        verifica (a[0] > -5.0 && a[1] < -7.5 && std::abs (a[0] - b[0]) < 0.2 && std::abs (a[1] - b[1]) < 0.2 && std::abs (a[2]) < 0.3,
                  "EQ paramétrico (v1.23): o sino dinâmico corta a palhetada áspera e quase deixa a normal, a qualquer volume");
    }
    // 3. Achar a aspereza: uma guitarra com uma ressonância posta de propósito; e nada a dizer de um som liso.
    {
        auto acha = [&] (float hz, float db)
        {
            juce::Random al (7);
            Vec x ((size_t) (8.0 * sr));
            float z1 = 0.0f;
            for (auto& v : x) { z1 += 0.05f * ((al.nextFloat() * 2.0f - 1.0f) - z1); v = z1; }   // ruído a descer 6 dB por oitava, como um amp
            E::Settings s;
            s.midHz = hz; s.midDb = db; s.midQ = 4.0f;
            x = corre (x, s);
            fx::EspectroEq e;
            fx::AchaAspereza a;
            a.comeca();
            std::array<float, fx::EspectroEq::bandas> v {};
            for (int p = 0; p + fx::EscutaEq::tamanho <= (int) x.size(); p += fx::EscutaEq::tamanho) { e.analisa (x.data() + p, sr, v); a.junta (v); }
            return a.resultado();
        };
        const auto um = acha (2300.0f, 8.0f), dois = acha (4100.0f, 6.0f), liso = acha (1000.0f, 0.0f);
        std::printf ("      Achar aspereza: posta a 2300 Hz, achada a %.0f (corte %.1f dB); posta a 4100, achada a %.0f (%.1f dB); num som liso salta %.1f dB\n", um.hz, um.corteDb, dois.hz, dois.corteDb, liso.saltaDb);
        verifica (um.ha && dois.ha && ! liso.ha && std::abs (std::log2 (um.hz / 2300.0f)) < 0.17f && std::abs (std::log2 (dois.hz / 4100.0f)) < 0.17f && um.corteDb < -4.0f,
                  "EQ paramétrico (v1.23): acha a ressonância a menos de um tom e não inventa nenhuma num som liso");
    }
    // 4. Os sons prontos: põem-se, reconhecem-se, e o Plano é mesmo plano.
    {
        BactoneProcessor p;
        p.prepareToPlay (sr, bloco);
        bool ok = p.somEqAgora() == 0;
        for (int i = (int) BactoneProcessor::sonsEq().size() - 1; i >= 0; --i)
        {
            p.aplicaSomEq (i);
            ok = ok && p.somEqAgora() == i;
        }
        for (const auto& [id, v] : BactoneProcessor::sonsEq().front().valores)
            ok = ok && std::abs (p.params.getParameter (id)->getValue() - p.params.getParameter (id)->getDefaultValue()) < 0.001f;
        verifica (ok, "EQ paramétrico (v1.23): os seis sons prontos põem-se e reconhecem-se; o Plano repõe tudo");
    }
    // 5. O ecrã: com som a passar vê-se o espectro, um ponto arrastado mexe na frequência e no ganho, e «Achar aspereza» põe o corte sozinho.
    {
        BactoneProcessor p;
        p.prepareToPlay (sr, bloco);
        stage::CurvaViva c (p);
        c.setBounds (0, 0, 560, 160);
        auto rato = [&] (juce::Point<float> onde, juce::Point<float> inicio, bool arrastou)
        {
            const auto agora = juce::Time::getCurrentTime();
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), onde, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, agora, inicio, agora, 1, arrastou);
        };
        auto v = [&] (const char* id) { return p.params.getRawParameterValue (id)->load(); };
        const auto de = c.pontoDe (2);
        c.mouseDown (rato (de, de, false));
        c.mouseDrag (rato (de.translated (-60.0f, 30.0f), de, true));
        c.mouseUp (rato (de.translated (-60.0f, 30.0f), de, true));
        const float hz = v ("peq_mid_freq"), db = v ("peq_mid_gain");
        const bool arrasta = hz > 300.0f && hz < 500.0f && db < -5.0f && db > -8.0f && std::abs (v ("peq_low_gain")) < 0.001f && std::abs (v ("peq_mid2_gain")) < 0.001f;
        c.mouseDoubleClick (rato (c.pontoDe (2), c.pontoDe (2), false));
        // (no ARM do Mac, passar o valor de origem de 0..1 para dB não dá zero exato)
        const bool repoe = std::abs (v ("peq_mid_gain")) < 0.001f && std::abs (v ("peq_mid_freq") - hz) < 1.0f;

        const auto antes = c.createComponentSnapshot (c.getLocalBounds());
        c.procuraAspereza();
        juce::Random al (5);
        float z1 = 0.0f;
        E ressoa;
        ressoa.prepare (sr);
        E::Settings s;
        s.midHz = 3000.0f; s.midDb = 9.0f; s.midQ = 4.0f;
        Vec x ((size_t) bloco);
        for (int i = 0; i < (int) (9.0 * sr / bloco); ++i)
        {
            for (auto& a : x) { z1 += 0.05f * ((al.nextFloat() * 2.0f - 1.0f) - z1); a = z1; }
            ressoa.process (x.data(), bloco, true, s);
            p.escutaEq.junta (x.data(), bloco);
            if (i % 3 == 0)
                c.refresh();
        }
        const auto depois = c.createComponentSnapshot (c.getLocalBounds());
        if (const auto f = juce::SystemStats::getEnvironmentVariable ("TONEDRAW_FOTO_EQ", {}); f.isNotEmpty())
        {
            juce::FileOutputStream o { juce::File (f) };
            juce::PNGImageFormat().writeImageToStream (depois, o);
        }
        int mudaram = 0;
        for (int xx = 0; xx < depois.getWidth(); xx += 4)
            for (int y = 0; y < depois.getHeight(); y += 4)
                mudaram += depois.getPixelAt (xx, y) != antes.getPixelAt (xx, y) ? 1 : 0;
        std::printf ("      Curva: arrastado para %.0f Hz e %.1f dB; a aspereza posta a 3000 Hz ficou cortada a %.0f Hz com %.1f dB\n", hz, db, v ("peq_mid2_freq"), v ("peq_mid2_gain"));
        verifica (arrasta && repoe, "EQ paramétrico (v1.23): arrastar um ponto da curva mexe na frequência e no ganho dele, e dois toques repõem o ganho");
        verifica (! c.aProcurar() && mudaram > 500 && std::abs (std::log2 (v ("peq_mid2_freq") / 3000.0f)) < 0.17f && v ("peq_mid2_gain") < -3.0f && v ("peq_mid2_din") > 40.0f,
                  "EQ paramétrico (v1.23): a curva mostra o som, e «Achar aspereza» põe sozinho o corte dinâmico no sítio certo");
    }
}
