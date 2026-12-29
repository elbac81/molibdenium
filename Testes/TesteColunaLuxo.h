#pragma once

// (v1.23) A coluna: o segundo microfone, os cortes, o cone, a sala e a dobra (ColunaLuxo.h). Inclui-se no Teste.cpp depois do TesteArtigos.h;
// BactoneTeste --coluna corre só estes.

#include "../Source/ColunaLuxo.h"

// (v1.23) Os sons prontos do Auto-wah: ao volume da guitarra, com os graves dela, com o filtro a abrir, e a gaveta com quatro botões.
static void testaSonsWah (double sr, int bloco)
{
    auto dB = [] (double v) { return 10.0 * std::log10 (v + 1.0e-20); };
    auto corre = [&] (int som, float& maisAberto)   // som -1: sem o pedal; -2: o pedal com os valores de origem
    {
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        for (auto* q : p.getParameters())
            if (auto* r = dynamic_cast<juce::AudioParameterBool*> (q); r != nullptr && r->getParameterID().endsWith ("_on"))
                r->setValueNotifyingHost (0.0f);
        if (som >= 0)
            p.aplicaSomWah (som);
        if (som != -1)
            p.params.getParameter ("awah_on")->setValueNotifyingHost (1.0f);
        const auto frase = sintetica::frase (sr);
        juce::AudioBuffer<float> b (2, bloco), y (1, frase.getNumSamples());
        y.clear();
        juce::MidiBuffer midi;
        maisAberto = 0.0f;
        for (int pos = 0; pos + bloco <= frase.getNumSamples(); pos += bloco)
        {
            b.clear();
            b.copyFrom (0, 0, frase, 0, pos, bloco);
            p.processBlock (b, midi);
            y.copyFrom (0, pos, b, 0, 0, bloco);
            maisAberto = juce::jmax (maisAberto, p.getWahAbertura());
        }
        return y;
    };
    auto graves = [&] (juce::AudioBuffer<float> y)
    {
        for (int k = 0; k < 2; ++k)
        {
            juce::dsp::IIR::Filter<float> a, b;
            a.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 80.0f);
            b.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, 200.0f);
            for (int i = 0; i < y.getNumSamples(); ++i)
                y.setSample (0, i, b.processSample (a.processSample (y.getSample (0, i))));
        }
        return (double) juce::square (y.getRMSLevel (0, 0, y.getNumSamples()));
    };
    float ab = 0.0f;
    const auto seco = corre (-1, ab);
    const bool parado = ab <= 0.0f;
    const auto origem = corre (-2, ab);
    const double v0 = sintetica::volumeK (seco, 0, sr), g0 = graves (seco), gOrigem = dB (graves (origem) / g0);
    bool ok = parado && BactoneProcessor::sonsWah().size() == 6;
    for (int i = 0; i < (int) BactoneProcessor::sonsWah().size(); ++i)
    {
        const auto y = corre (i, ab);
        const double v = sintetica::volumeK (y, 0, sr) - v0, g = dB (graves (y) / g0);
        std::printf ("      Auto-wah «%s»: volume %+.1f dB, graves %+.1f dB (com os valores de origem %+.1f), abre até %.0f %%\n",
                     BactoneProcessor::sonsWah()[(size_t) i].nome.toRawUTF8(), v, g, gOrigem, 100.0f * ab);
        ok = ok && std::abs (v) < 3.0 && g > gOrigem + 4.0 && ab > 0.7f;
    }
    verifica (ok, "auto-wah (v1.23): os seis sons prontos ficam ao volume da guitarra, guardam os graves dela e o filtro abre");

    BactoneProcessor p;
    p.setPlayConfigDetails (1, 2, sr, bloco);
    p.prepareToPlay (sr, bloco);
    bool escolhe = p.wahDeOrigem() && p.somWahAgora() == -1;
    for (int i = 0; i < (int) BactoneProcessor::sonsWah().size(); ++i)
    {
        p.aplicaSomWah (i);
        p.params.getParameter ("awah_sens")->setValueNotifyingHost (0.9f);   // a Sensibilidade é de quem toca
        escolhe = escolhe && p.somWahAgora() == i && ! p.wahDeOrigem();
    }
    p.params.getParameter ("awah_q")->setValueNotifyingHost (0.0f);
    escolhe = escolhe && p.somWahAgora() == -1;
    verifica (escolhe, "auto-wah (v1.23): o som escolhido vê-se, a Sensibilidade não o tira, e mudar o filtro tira");
}

static void testaColunaLuxo (double sr, int bloco)
{
    using Vec = std::vector<float>;
    auto tom = [&] (double hz, float amp, double s) { return testeBoost::seno (sr, hz, s, amp); };
    auto dB = [] (double v) { return 20.0 * std::log10 (v + 1.0e-12); };
    auto rms = [&] (const Vec& v, double de, double ate) { double s = 0.0; const int a = (int) (de * sr), b = (int) (ate * sr); for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / (b - a)); };
    auto nivel = [&] (const Vec& x, double hz) { double a = 0.0, b = 0.0; const int de = (int) (0.5 * sr), n = (int) sr; for (int i = de; i < de + n; ++i) { const double w = juce::MathConstants<double>::twoPi * hz * i / sr; a += x[(size_t) i] * std::cos (w); b += x[(size_t) i] * std::sin (w); } return 2.0 * std::sqrt (a * a + b * b) / n; };
    auto ruido = [&] (double s) { juce::Random al (7); Vec x ((size_t) (s * sr)); float p = 0.0f; for (auto& v : x) { p += 0.2f * (al.nextFloat() * 2.0f - 1.0f - p); v = 0.6f * p; } return x; };

    // 1. Dois microfones: o segundo atrasado 0,7 ms e ao contrário. Alinhados, somam; a olho, cancelam-se.
    {
        auto ir = [&] (float corte, int atraso, float sinal)
        {
            juce::AudioBuffer<float> r (1, 2048);
            r.clear();
            float a = 0.0f, b = 0.0f;
            const float g = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * corte / (float) sr);
            double e = 0.0;
            for (int i = 0; i + atraso < 2048; ++i)
            {
                a += g * ((i == 0 ? 1.0f : 0.0f) - a);
                b += g * (a - b);
                r.setSample (0, i + atraso, sinal * b);
                e += (double) b * b;
            }
            r.applyGain ((float) (1.0 / std::sqrt (e)));
            return r;
        };
        const auto a = ir (4000.0f, 0, 1.0f), b = ir (2500.0f, (int) (0.0007 * sr), -1.0f);
        const auto junto = fx::DoisMicrofones::junta (a, b, 0.5f, sr);
        auto energia = [] (const juce::AudioBuffer<float>& r) { double e = 0.0; for (int i = 0; i < r.getNumSamples(); ++i) e += (double) r.getSample (0, i) * r.getSample (0, i); return e; };
        auto em = [&] (const juce::AudioBuffer<float>& r, double hz) { double c = 0.0, s = 0.0; for (int i = 0; i < r.getNumSamples(); ++i) { const double w = juce::MathConstants<double>::twoPi * hz * i / sr; c += r.getSample (0, i) * std::cos (w); s += r.getSample (0, i) * std::sin (w); } return std::sqrt (c * c + s * s); };
        juce::AudioBuffer<float> cru (1, 2048);
        for (int i = 0; i < 2048; ++i) cru.setSample (0, i, 0.5f * (a.getSample (0, i) + b.getSample (0, i)));
        double piorJunto = 0.0, piorCru = 0.0;
        for (double hz = 100.0; hz < 4000.0; hz *= 1.03)
        {
            const double espera = 0.5 * (em (a, hz) + em (b, hz));
            piorJunto = juce::jmin (piorJunto, dB (em (junto, hz) / espera));
            piorCru = juce::jmin (piorCru, dB (em (cru, hz) / espera));
        }
        const auto so1 = fx::DoisMicrofones::junta (a, b, 0.0f, sr), so2 = fx::DoisMicrofones::junta (a, b, 1.0f, sr);
        const auto ac = fx::DoisMicrofones::alinha (a, so2, sr);
        std::printf ("      Dois microfones: juntos sem alinhar perdem até %.0f dB numa frequência; alinhados, %.1f dB; energia %.3f; o segundo já alinhado: %d amostras\n", piorCru, piorJunto, energia (junto), ac.avanco);
        verifica (piorCru < -15.0 && piorJunto > -2.0 && std::abs (energia (junto) - 1.0) < 0.001 && std::abs (energia (so2) - 1.0) < 0.001
                      && std::memcmp (so1.getReadPointer (0), a.getReadPointer (0), sizeof (float) * 2048) == 0 && ac.sinal > 0.0f && std::abs (ac.avanco) <= 4,
                  "coluna (v1.23): os dois microfones alinham-se, também ao contrário, e o volume fica igual");
    }
    // 2. Os cortes: 12 dB por oitava, e desligados não mexem.
    {
        auto corre = [&] (Vec x, float baixo, float alto) { fx::CortesColuna c; c.prepare (sr); for (int p = 0; p < (int) x.size(); p += bloco) c.process (x.data() + p, nullptr, juce::jmin (bloco, (int) x.size() - p), baixo, alto); return x; };
        const auto g = tom (50.0, 0.3f, 2.0), m = tom (800.0, 0.3f, 2.0), a = tom (10000.0, 0.3f, 2.0);
        const double g1 = dB (rms (corre (g, 100.0f, 5000.0f), 1.0, 1.9) / rms (g, 1.0, 1.9)), m1 = dB (rms (corre (m, 100.0f, 5000.0f), 1.0, 1.9) / rms (m, 1.0, 1.9)), a1 = dB (rms (corre (a, 100.0f, 5000.0f), 1.0, 1.9) / rms (a, 1.0, 1.9));
        std::printf ("      Cortes a 100 Hz e 5 kHz: 50 Hz %.1f dB, 800 Hz %.2f dB, 10 kHz %.1f dB\n", g1, m1, a1);
        verifica (std::abs (g1 + 12.3) < 0.5 && std::abs (m1) < 0.1 && a1 < -12.0 && a1 > -17.0 && corre (m, 20.0f, 20000.0f) == m, "coluna (v1.23): os cortes tiram 12 dB por oitava e desligados não mexem");
    }
    // 3. O cone: distorce em baixo e quando se toca forte (Yeh e outros: a distorção cai depressa com a frequência).
    {
        auto corre = [&] (Vec x, float q) { fx::ConeColuna c; c.prepare (sr); for (int p = 0; p < (int) x.size(); p += bloco) c.process (x.data() + p, juce::jmin (bloco, (int) x.size() - p), q); return x; };
        auto distorce = [&] (double hz, float amp) { const auto y = corre (tom (hz, amp, 2.0), 1.0f); double h = 0.0; for (int k = 2; k < 8; ++k) h += juce::square (nivel (y, hz * k)); return dB (std::sqrt (h) / nivel (y, hz)); };
        const double b = distorce (82.0, 0.4f), b2 = distorce (82.0, 0.02f), m = distorce (330.0, 0.4f), a = distorce (1000.0, 0.4f);
        const auto x = ruido (3.0);
        const double vol = dB (rms (corre (x, 1.0f), 0.5, 3.0) / rms (x, 0.5, 3.0));
        double pico = 0.0;
        for (float v : corre (tom (60.0, 4.0f, 1.0), 1.0f)) pico = juce::jmax (pico, std::isfinite (v) ? (double) std::abs (v) : 1.0e9);
        std::printf ("      Cone a fundo, harmónicos: 82 Hz forte %.0f dB, fraco %.0f dB; 330 Hz %.0f dB; 1 kHz %.0f dB; volume %+.1f dB; pico com 4,0 à entrada %.1f\n", b, b2, m, a, vol, pico);
        verifica (b > -22.0 && b < -4.0 && b2 < b - 15.0 && m < b - 8.0 && a < m - 8.0 && std::abs (vol) < 3.0 && pico < 40.0 && corre (x, 0.0f) == x, "coluna (v1.23): o cone cede nas notas graves tocadas com força, e só aí");
    }
    // 4. A sala.
    {
        auto corre = [&] (Vec x, float q, Vec& lado) { fx::SalaColuna c; c.prepare (sr); lado.assign (x.size(), 0.0f); for (int p = 0; p < (int) x.size(); p += bloco) c.process (x.data() + p, lado.data() + p, juce::jmin (bloco, (int) x.size() - p), q); return x; };
        Vec impulso ((size_t) (2.0 * sr), 0.0f), lado;
        impulso[(size_t) sr / 2] = 1.0f;   // (o botão já subiu)
        const auto h = corre (impulso, 1.0f, lado);
        double primeira = 0.0;
        for (int i = (int) sr / 2 + 1; i < (int) sr && primeira <= 0.0; ++i) if (std::abs (h[(size_t) i]) > 0.005f) primeira = 1000.0 * (i - (int) sr / 2) / sr;
        const double cedo = rms (h, 0.501, 0.55), tarde = rms (h, 0.9, 0.95);
        const auto x = ruido (4.0);
        const auto y = corre (x, 1.0f, lado);
        const double vol = dB (rms (y, 1.0, 4.0) / rms (x, 1.0, 4.0)), abre = dB (rms (lado, 1.0, 4.0) / rms (y, 1.0, 4.0));
        std::printf ("      Sala a fundo: a primeira parede chega aos %.1f ms, aos 0,4 s está %.0f dB abaixo; volume %+.1f dB; o lado a %.0f dB do meio\n", primeira, dB (tarde / cedo), vol, abre);
        verifica (primeira > 0.5 && primeira < 8.0 && dB (tarde / cedo) < -45.0 && std::abs (vol) < 1.0 && abre > -22.0 && abre < -5.0, "coluna (v1.23): a sala junta reflexões diferentes em cada ouvido, quase sem cauda, e ao mesmo volume");
    }
    // 5. A dobra.
    {
        auto corre = [&] (Vec x, float q, Vec& lado) { fx::DobraColuna c; c.prepare (sr); lado.assign (x.size(), 0.0f); for (int p = 0; p < (int) x.size(); p += bloco) c.process (x.data() + p, lado.data() + p, juce::jmin (bloco, (int) x.size() - p), q); return x; };
        const auto x = tom (440.0, 0.3f, 12.0);
        Vec lado;
        const auto y = corre (x, 1.0f, lado);
        double difEsq = 0.0, mn = 1.0e9, mx = 0.0, antes = -1.0;
        int volta = 0;
        Vec dir (x.size());
        for (size_t i = 0; i < x.size(); ++i) { dir[i] = y[i] - lado[i]; if (i > (size_t) sr) difEsq = juce::jmax (difEsq, (double) std::abs (y[i] + lado[i] - x[i])); }
        // A altura à direita: os zeros a subir, de 20 em 20 voltas.
        for (int i = (int) sr; i < (int) (11.5 * sr); ++i)
            if (dir[(size_t) i - 1] < 0.0f && dir[(size_t) i] >= 0.0f && ++volta % 20 == 0)
            {
                const double t = i - dir[(size_t) i] / (dir[(size_t) i] - dir[(size_t) i - 1]);
                if (antes > 0.0) { const double c = 1200.0 * std::log2 (20.0 * sr / (t - antes) / 440.0); mn = juce::jmin (mn, c); mx = juce::jmax (mx, c); }
                antes = t;
            }
        const auto f = ruido (6.0);
        const auto s = corre (f, 1.0f, lado);
        Vec d2 (f.size());
        for (size_t i = 0; i < f.size(); ++i) d2[i] = s[i] - lado[i];
        const double igual = dB (rms (d2, 1.0, 6.0) / rms (f, 1.0, 6.0)), mono = dB (rms (s, 1.0, 6.0) / rms (f, 1.0, 6.0));
        std::printf ("      Dobra a fundo: à esquerda a guitarra (difere %.6f); à direita anda de %+.0f a %+.0f cents, ao volume %+.1f dB; ouvida em mono %+.1f dB\n", difEsq, mn, mx, igual, mono);
        verifica (difEsq < 1.0e-5 && mn < -3.0 && mx > 3.0 && mn > -25.0 && mx < 25.0 && std::abs (igual) < 0.5 && mono > -4.0, "coluna (v1.23): a dobra põe outra guitarra à direita, a andar uns cents, ao mesmo volume");
    }
    // 6. No programa: o segundo microfone ouve-se, o botão volta a misturar, guarda-se no patch e sai.
    {
        const auto pasta = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("TonedrawTesteColuna");
        pasta.deleteRecursively();
        pasta.createDirectory();
        auto criaIr = [&] (const char* nome, float corte)
        {
            juce::AudioBuffer<float> ir (1, 1024);
            ir.clear();
            juce::dsp::IIR::Filter<float> f;
            f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sr, corte);
            for (int i = 0; i < 1024; ++i) ir.setSample (0, i, f.processSample (i == 0 ? 1.0f : 0.0f));
            gravaWav (pasta.getChildFile (nome), ir, sr);
            return pasta.getChildFile (nome);
        };
        const auto ir1 = criaIr ("a.wav", 6000.0f), ir2 = criaIr ("b.wav", 700.0f);
        juce::String erro;
        BactoneProcessor p;
        p.setPlayConfigDetails (1, 2, sr, bloco);
        p.prepareToPlay (sr, bloco);
        p.loadNamModel (0, criaModeloNam (pasta.getChildFile ("Limpo.nam"), "Limpo", "amp", {}, 0.8), erro);
        p.params.getParameter ("amp")->setValueNotifyingHost (0.0f);
        p.loadImpulseResponse (0, ir1);
        for (auto* q : p.getParameters())   // só o amp e a coluna
            if (auto* r = dynamic_cast<juce::AudioParameterBool*> (q); r != nullptr && r->getParameterID().endsWith ("_on"))
                r->setValueNotifyingHost (0.0f);
        auto poe = [&] (const char* id, float v) { auto* q = p.params.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
        auto agudos = [&] (BactoneProcessor& qual)   // 3,3 kHz contra 330 Hz à saída
        {
            juce::AudioBuffer<float> b (2, bloco);
            juce::MidiBuffer midi;
            Vec y;
            for (int k = 0; k < 4; ++k)   // (a IR prepara-se noutra thread)
            {
                b.clear();
                qual.processBlock (b, midi);
                qual.applyPendingNow();
                juce::Thread::sleep (40);
            }
            for (int pos = 0; pos < (int) (2.0 * sr); pos += bloco)
            {
                for (int i = 0; i < bloco; ++i) b.setSample (0, i, 0.02f * (float) (std::sin (juce::MathConstants<double>::twoPi * 330.0 * (pos + i) / sr) + std::sin (juce::MathConstants<double>::twoPi * 3300.0 * (pos + i) / sr)));
                qual.processBlock (b, midi);
                y.insert (y.end(), b.getReadPointer (0), b.getReadPointer (0) + bloco);
                if (pos % (bloco * 20) == 0) qual.applyPendingNow();
            }
            return dB (nivel (y, 3300.0) / nivel (y, 330.0));
        };
        const double so = agudos (p);
        const bool leu = p.loadSegundaIr (0, ir2);
        const double meio = agudos (p);
        poe ("cab_mix", 100.0f);
        const double segunda = agudos (p);
        juce::MemoryBlock estado;
        p.getStateInformation (estado);
        p.clearSegundaIr (0);
        const double tirada = agudos (p);
        BactoneProcessor q;
        q.setPlayConfigDetails (1, 2, sr, bloco);
        q.prepareToPlay (sr, bloco);
        q.setStateInformation (estado.getData(), (int) estado.getSize());
        const double aberta = agudos (q);
        std::printf ("      No programa, 3,3 kHz contra 330 Hz: um microfone %.1f dB, os dois %.1f, só o segundo %.1f, guardado e aberto %.1f, tirado %.1f\n", so, meio, segunda, aberta, tirada);
        verifica (leu && meio < so - 2.0 && segunda < meio - 6.0 && std::abs (tirada - so) < 0.1 && std::abs (aberta - segunda) < 0.1 && q.getSegundaIrFile (0) == ir2 && p.getSegundaIrFile (0) == juce::File(),
                  "coluna (v1.23): o segundo microfone ouve-se, o botão mistura-o, guarda-se com o som e tira-se");
        pasta.deleteRecursively();
    }
}
