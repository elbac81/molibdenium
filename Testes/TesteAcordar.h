#pragma once

// (v1.27) O Delay e o Reverb limpam-se aos poucos enquanto estão calados, para que ligá-los não custe um bloco pesado (limpavam tudo de
// uma vez ao acordar: 0,2 ms e 0,1 ms a 48 kHz, 1 ms a 192 kHz). Acordar limpo aos poucos tem de soar exatamente como acordar e limpar tudo.
static void testaAcordar (double sr, int bloco)
{
    juce::ignoreUnused (bloco);
    const double doisPi = juce::MathConstants<double>::twoPi;
    auto frase = [&] (float* x, int n, juce::int64 pos)
    {
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) (pos + i) / sr, u = std::fmod (t, 0.31);
            x[i] = (float) (0.3 * std::sin (doisPi * 196.0 * t) * std::exp (-u * 9.0) + 0.1 * std::sin (doisPi * 523.0 * t) * std::exp (-u * 14.0));
        }
    };
    // O Delay e o Delay ao contrário: toca, desliga, a cauda morre e adormece; acorda logo (limpa tudo de uma vez), a meio da limpeza e
    // depois dela (com a fita limpa e a tabela feita a dormir). As três saídas, iguais ao bit.
    {
        auto corre = [&] (int tipo, int blocosADormir, bool& dormiu)
        {
            fx::Delay d;
            fx::DelayReverso rev;
            d.prepare (sr);
            rev.prepare (sr);
            fx::Delay::Ajustes aj;
            aj.tipo = tipo;
            aj.repeticoes = 0.3f;
            aj.modulacao = 0.4f;
            aj.cabeca2 = 0.75f;
            aj.cabeca2Nivel = 0.5f;
            std::vector<float> e (64), dd (64), saida;
            juce::int64 pos = 0;
            auto passo = [&] (bool entra, bool som, bool guarda)
            {
                if (som)
                    frase (e.data(), 64, pos);
                else
                    std::fill (e.begin(), e.end(), 0.0f);
                dd = e;
                aj.entra = entra;
                d.ajusta (aj);
                d.processa (e.data(), dd.data(), 64);
                rev.ajusta (aj.tempoMs, aj.repeticoes, aj.mistura, aj.corteAgudos, entra);
                rev.processa (e.data(), dd.data(), 64);
                pos += 64;
                if (guarda)
                {
                    saida.insert (saida.end(), e.begin(), e.end());
                    saida.insert (saida.end(), dd.begin(), dd.end());
                }
            };
            for (int k = 0; k < 400; ++k)
                passo (true, true, false);
            int k = 0;
            for (; k < (int) (12.0 * sr / 64.0) && ! (d.parado() && rev.parado()); ++k)
                passo (false, false, false);
            dormiu = d.parado() && rev.parado();
            for (int q = 0; q < blocosADormir; ++q)
                passo (false, false, false);
            pos = 0;
            for (int q = 0; q < 600; ++q)
                passo (true, true, true);
            return saida;
        };
        bool iguais = true, dormem = true;
        for (int tipo : { (int) fx::Delay::tipoFita, (int) fx::Delay::tipoAnalogico, (int) fx::Delay::tipoDigital })
        {
            bool d0 = false, d1 = false, d2 = false;
            const auto logo = corre (tipo, 0, d0), aMeio = corre (tipo, 3, d1), limpo = corre (tipo, 400, d2);
            dormem = dormem && d0 && d1 && d2;
            iguais = iguais && logo == aMeio && logo == limpo && ! logo.empty();
        }
        verifica (dormem && iguais, "delay (v1.27): acordar com a fita limpa aos poucos soa igual ao bit a acordar e limpar tudo");
    }
    // O Reverb: limpo de uma vez ou aos poucos, o que sai a seguir é igual ao bit, em todos os modos.
    {
        bool iguais = true, acaba = true;
        int passosMax = 0;
        for (int modo = 0; modo < fx::ReverbAlgoritmico::numModos; ++modo)
        {
            auto corre = [&] (bool aosPoucos)
            {
                fx::ReverbAlgoritmico r;
                r.prepare (sr, 64);
                fx::ReverbAlgoritmico::Ajustes a;
                a.modo = modo;
                std::vector<float> x (64), l (64), d (64), saida;
                juce::int64 pos = 0;
                for (int k = 0; k < 300; ++k, pos += 64)
                {
                    frase (x.data(), 64, pos);
                    r.process (x.data(), x.data(), l.data(), d.data(), 64, a);
                }
                if (aosPoucos)
                {
                    int passos = 1;
                    while (! r.limpaAosPoucos() && passos < 1000)
                        ++passos;
                    acaba = acaba && passos < 1000;
                    passosMax = juce::jmax (passosMax, passos);
                }
                else
                    r.reset();
                pos = 0;
                for (int k = 0; k < 300; ++k, pos += 64)
                {
                    frase (x.data(), 64, pos);
                    r.process (x.data(), x.data(), l.data(), d.data(), 64, a);
                    saida.insert (saida.end(), l.begin(), l.end());
                    saida.insert (saida.end(), d.begin(), d.end());
                }
                return saida;
            };
            iguais = iguais && corre (false) == corre (true);
        }
        std::printf ("      Reverb limpo aos poucos: %d blocos no máximo\n", passosMax);
        verifica (iguais && acaba && passosMax <= 64, "reverb (v1.27): limpo aos poucos (uma peça por bloco) soa igual ao bit ao limpo de uma vez");
    }
    // No processador: ligar o Delay e o Reverb depois de calados uns segundos não reserva memória nem deixa restos do que soou antes.
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, 64);
        liga (p, "gate_on", 0.0f);
        p.prepareToPlay (sr, 64);
        juce::AudioBuffer<float> buf (2, 64);
        juce::MidiBuffer midi;
        juce::int64 pos = 0;
        auto passo = [&] (bool som)
        {
            buf.clear();
            if (som)
                frase (buf.getWritePointer (0), 64, pos);
            pos += 64;
            midi.clear();
            p.processBlock (buf, midi);
            return buf.getMagnitude (0, 64);
        };
        auto volta = [&]
        {
            // liga os dois, toca, desliga, espera que se calem, e mede o que sai em silêncio logo depois de voltar a ligar
            liga (p, "delay_on", 1.0f);
            liga (p, "reverb_on", 1.0f);
            for (int k = 0; k < 600; ++k)
                passo (true);
            liga (p, "delay_on", 0.0f);
            liga (p, "reverb_on", 0.0f);
            for (int k = 0; k < (int) (14.0 * sr / 64.0); ++k)
                passo (false);
            liga (p, "delay_on", 1.0f);
            liga (p, "reverb_on", 1.0f);
            float resto = 0.0f;
            for (int k = 0; k < 400; ++k)
                resto = juce::jmax (resto, passo (false));
            return resto;
        };
        const float r1 = volta(), r2 = volta();
        std::printf ("      Delay e Reverb ligados outra vez em silêncio: sai %.2e e %.2e\n", r1, r2);
        verifica (r1 < 1.0e-5f && r2 < 1.0e-5f, "delay e reverb (v1.27): voltar a ligar depois de calados não traz restos do que soou antes");
    }
    // (v1.27) A Mola a qualquer taxa: os passa-tudo da dispersão atrasavam sempre uma amostra, e a 96 kHz a mola tinha metade da
    // dispersão, uma oitava acima (o eco mais forte de cada banda chegava 1,6 a 2,7 ms mais cedo do que a 48 kHz). Um estalo, a 48 e a
    // 96 kHz: na banda dos 600 Hz e na dos 1200, o eco mais forte chega ao mesmo tempo (a menos de 0,8 ms).
    {
        auto chegada = [] (double taxa, float banda)
        {
            fx::ReverbAlgoritmico r;
            r.prepare (taxa, 64);
            fx::ReverbAlgoritmico::Ajustes a;
            a.modo = fx::ReverbAlgoritmico::modoMola;
            juce::dsp::IIR::Filter<float> f1, f2;
            f1.coefficients = f2.coefficients = juce::dsp::IIR::Coefficients<float>::makeBandPass (taxa, banda, 2.0f);
            std::vector<float> x (64, 0.0f), l (64), d (64);
            double maior = 0.0, quando = 0.0, env = 0.0;
            const double k = 1.0 - std::exp (-1.0 / (0.002 * taxa));
            for (int b = 0; b < (int) (0.35 * taxa / 64.0); ++b)
            {
                std::fill (x.begin(), x.end(), 0.0f);
                if (b == 4)
                    x[0] = 0.5f;
                r.process (x.data(), x.data(), l.data(), d.data(), 64, a);
                for (int i = 0; i < 64; ++i)
                {
                    const float y = f2.processSample (f1.processSample (l[(size_t) i]));
                    env += k * (std::abs ((double) y) - env);
                    if (env > maior)
                    {
                        maior = env;
                        quando = (double) ((b - 4) * 64 + i) / taxa;
                    }
                }
            }
            return quando * 1000.0;
        };
        const double a6 = chegada (48000.0, 600.0f), b6 = chegada (96000.0, 600.0f), a12 = chegada (48000.0, 1200.0f), b12 = chegada (96000.0, 1200.0f);
        std::printf ("      Mola: o eco mais forte chega aos %.1f / %.1f ms (600 Hz, a 48 e a 96 kHz) e aos %.1f / %.1f ms (1200 Hz)\n", a6, b6, a12, b12);
        verifica (std::abs (a6 - b6) < 0.8 && std::abs (a12 - b12) < 0.8, "reverb (v1.27): a Mola tem a mesma dispersão a 48 e a 96 kHz");
    }
}
