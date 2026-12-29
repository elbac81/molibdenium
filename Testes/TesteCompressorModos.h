#pragma once

// (v1.23) Os modos do Compressor (CompressorModos.h): Ótico, FET, Clássico e Bandas. BactoneTeste --compressor-modos corre só estes.

static void testaModosDoCompressor (double sr, int bloco)
{
    using M = fx::MotorCompressor;
    using Vec = std::vector<float>;
    static const char* const nomes[] { "Limpo", "Ótico", "FET", "Clássico", "Bandas" };
    auto dB = [] (double v) { return 20.0 * std::log10 (v + 1.0e-12); };
    auto corre = [&] (Vec x, int modo, M::Botoes b, Vec* reducao = nullptr)
    {
        fx::CompressorComModos c;
        c.prepare (sr, bloco);
        Vec nada ((size_t) (0.3 * sr), 0.0f);
        for (int p = 0; p < (int) nada.size(); p += bloco) c.process (nada.data() + p, juce::jmin (bloco, (int) nada.size() - p), true, modo, b);
        for (int p = 0; p < (int) x.size(); p += bloco)
        {
            c.process (x.data() + p, juce::jmin (bloco, (int) x.size() - p), true, modo, b);
            if (reducao != nullptr) reducao->push_back (-c.getGainReductionDb());
        }
        return x;
    };
    auto nivel = [&] (const Vec& x, double hz, double de, double dura) { double a = 0.0, b = 0.0; const int i0 = (int) (de * sr), n = (int) (dura * sr); for (int i = i0; i < i0 + n; ++i) { const double j = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (i - i0) / n), w = juce::MathConstants<double>::twoPi * hz * i / sr; a += j * x[(size_t) i] * std::cos (w); b += j * x[(size_t) i] * std::sin (w); } return 4.0 * std::sqrt (a * a + b * b) / n; };
    auto tom = [&] (double hz, float amp, double s) { return testeBoost::seno (sr, hz, s, amp); };

    // 1. O Limpo, pela caixa nova, é o de sempre, amostra a amostra.
    {
        juce::Random al (3);
        Vec x ((size_t) sr);
        for (auto& v : x) v = 0.4f * (al.nextFloat() * 2.0f - 1.0f);
        Vec a = x, b = x;
        fx::Compressor um;
        um.prepare (sr);
        fx::CompressorComModos dois;
        dois.prepare (sr, bloco);
        for (int p = 0; p < (int) x.size(); p += bloco)
        {
            const int n = juce::jmin (bloco, (int) x.size() - p);
            um.process (a.data() + p, n, true, 7.0f, 6.0f, 3.0f, 200.0f, 0.8f, 100.0f, 4.0f);
            dois.process (b.data() + p, n, true, 0, { 7.0f, 6.0f, 3.0f, 200.0f, 0.8f, 100.0f, 4.0f });
        }
        verifica (a == b, "compressor (v1.23): o modo Limpo é o compressor de sempre, amostra a amostra");
    }
    // 2. O volume e a dinâmica: ligar não muda o volume, e a frase fica mais igual, em todos os modos.
    {
        const auto guitarra = [&]
        {
            auto x = volumenam::guitarra (sr);
            const float g = juce::Decibels::decibelsToGain (-25.0f - (float) volumenam::mede (x, sr, false));
            for (auto& v : x) v *= g;
            return x;
        }();
        const double antes = volumenam::mede (guitarra, sr, false);
        bool ok = true;
        for (int m = 1; m < M::numModos; ++m)
        {
            juce::String conta;
            for (const float s : { 0.0f, 2.0f, 5.0f, 8.0f, 10.0f })
            {
                M::Botoes b;
                b.sustain = s;
                const double v = volumenam::mede (corre (guitarra, m, b), sr, false) - antes;
                conta << juce::String (v, 1) << " ";
                ok = ok && std::abs (v) < 3.5;
            }
            std::printf ("      Compressor %s: ligar muda o volume, Sustain 0, 2, 5, 8 e 10: %sdB\n", nomes[m], conta.toRawUTF8());
        }
        verifica (ok, "compressor (v1.23): ligar qualquer modo deixa a guitarra ao mesmo volume, em todo o Sustain");
    }
    // 3. As cordas graves: o ganho não treme dentro da onda. O que cada um junta é a cor dele.
    {
        double d[M::numModos] {};
        for (int m = 0; m < M::numModos; ++m)
        {
            M::Botoes b;
            b.sustain = 8.0f;
            const auto y = corre (tom (82.4, 0.18f, 3.0), m, b);
            double h = 0.0;
            for (int k = 2; k < 10; ++k) h += juce::square (nivel (y, 82.4 * k, 1.5, 1.2));
            d[m] = dB (std::sqrt (h) / nivel (y, 82.4, 1.5, 1.2));
        }
        std::printf ("      Compressor, harmónicos juntos a 82 Hz: Limpo %.0f, Ótico %.0f, FET %.0f, Clássico %.0f, Bandas %.0f dB\n", d[0], d[1], d[2], d[3], d[4]);
        verifica (d[0] < -90.0 && d[4] < -80.0 && d[1] > -50.0 && d[1] < -30.0 && d[2] > -42.0 && d[2] < -18.0 && d[3] > -45.0 && d[3] < -18.0,
                  "compressor (v1.23): o Ótico, o FET e o Clássico têm cor; as Bandas são limpas nas cordas graves");
    }
    // 4. O Ótico larga em dois tempos, e o segundo é mais lento depois de muito tempo a comprimir.
    {
        auto larga = [&] (double forte)
        {
            auto x = tom (440.0, 0.5f, forte + 3.0);
            for (int i = (int) (forte * sr); i < (int) x.size(); ++i) x[(size_t) i] *= 0.01f;
            Vec r;
            corre (x, M::otico, {}, &r);
            auto em = [&] (double s) { return (double) r[(size_t) ((forte + s) * sr / bloco)]; };
            const double cheio = em (-0.02);
            return std::array<double, 4> { cheio, em (0.12) / cheio, em (0.6) / cheio, em (2.0) / cheio };
        };
        const auto curto = larga (0.15), longo = larga (6.0);
        std::printf ("      Ótico, a redução que resta 0,12 / 0,6 / 2 s depois: nota curta (%.0f dB) %.0f / %.0f / %.0f %%; seis segundos (%.0f dB) %.0f / %.0f / %.0f %%\n",
                     curto[0], 100 * curto[1], 100 * curto[2], 100 * curto[3], longo[0], 100 * longo[1], 100 * longo[2], 100 * longo[3]);
        verifica (longo[1] > 0.4 && longo[1] < 0.72 && longo[2] > 0.3 && longo[3] > 0.15 && longo[3] < 0.5 && curto[2] < 0.15 && curto[3] < 0.1,
                  "compressor (v1.23): o Ótico larga metade logo e o resto devagar, e só depois de muito tempo a comprimir");
    }
    // 5. O ataque: o FET apanha-o num instante; o Clássico deixa passar o estalo da palheta.
    {
        auto passaAtaque = [&] (int m)   // a energia dos primeiros 6 ms contra a da nota já assente
        {
            auto x = tom (660.0, 0.35f, 1.0);
            for (int i = 0; i < (int) (0.2 * sr); ++i) x[(size_t) i] = 0.0f;
            const auto y = corre (x, m, {});
            float cedo = 0.0f, tarde = 0.0f;
            for (int i = (int) (0.2 * sr); i < (int) (0.206 * sr); ++i) cedo += juce::square (y[(size_t) i]) / 0.006f;
            for (int i = (int) (0.6 * sr); i < (int) (0.7 * sr); ++i) tarde += juce::square (y[(size_t) i]) / 0.1f;
            return 0.5 * dB (cedo / tarde);
        };
        const double f = passaAtaque (M::fet), c = passaAtaque (M::classico), o = passaAtaque (M::otico);
        std::printf ("      O ataque passa acima da nota: FET %+.1f dB, Clássico %+.1f dB, Ótico %+.1f dB\n", f, c, o);
        verifica (f < 3.0 && c > f + 2.0 && o > f + 2.0, "compressor (v1.23): o FET apanha o ataque; o Clássico e o Ótico deixam-no passar");
    }
    // 6. As Bandas: um bordão forte por cima de uma nota aguda deixa de a baixar; e somadas são o som inteiro.
    {
        auto baixa = [&] (int m)
        {
            auto x = tom (2600.0, 0.02f, 3.0);
            const auto g = tom (98.0, 0.35f, 3.0);
            for (int i = (int) (1.5 * sr); i < (int) x.size(); ++i) x[(size_t) i] += g[(size_t) i];
            M::Botoes b;
            b.sustain = 7.0f;
            const auto y = corre (x, m, b);
            return dB (nivel (y, 2600.0, 2.2, 0.6) / nivel (y, 2600.0, 0.8, 0.6));
        };
        const double l = baixa (M::limpo), b = baixa (M::bandas);
        double pior = 0.0;
        for (const double hz : { 60.0, 220.0, 700.0, 1800.0, 6000.0 })
        {
            M::Botoes q;
            q.sustain = 0.0f;   // (baixinho: abaixo do limiar nada se comprime)
            const auto y = corre (tom (hz, 0.003f, 1.5), M::bandas, q);
            pior = juce::jmax (pior, std::abs (dB (nivel (y, hz, 0.6, 0.8) / 0.003) - (double) dB (std::pow (10.0, M::compensacaoDb (M::bandas, 0.0f, 0.0f) / 20.0))));
        }
        std::printf ("      Um bordão forte baixa a nota aguda: Limpo %.1f dB, Bandas %.1f dB; as faixas somadas desviam-se %.2f dB\n", l, b, pior);
        verifica (l < -8.0 && b > 0.45 * l && pior < 0.1, "compressor (v1.23): nas Bandas o bordão não baixa as cordas agudas, e as faixas somadas dão o som inteiro");
    }
}
