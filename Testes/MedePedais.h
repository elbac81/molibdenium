#pragma once

// BactoneTeste --mede-pedais [PEDAL...] [parametro=valor...]: cada pedal em números (v1.08), sem amp nem coluna: quanto muda o volume ao ligar
// (guitarra fraca, normal e forte), a distorção de um tom puro, o ruído, e quanto muda o som cada botão, do mínimo ao máximo.

namespace medePedais
{
    constexpr double sr = 48000.0;
    constexpr int bloco = 128;

    inline std::vector<float> guitarraA (float db)
    {
        auto x = volumenam::guitarra (sr);
        const float g = juce::Decibels::decibelsToGain (db - (float) volumenam::mede (x, sr, false));
        for (auto& v : x)
            v *= g;
        return x;
    }

    inline std::unique_ptr<BactoneProcessor> novo()
    {
        auto p = std::make_unique<BactoneProcessor>();
        p->setPlayConfigDetails (1, 2, sr, bloco);
        p->prepareToPlay (sr, bloco);
        liga (*p, "gate_on", 0.0f);
        return p;
    }

    // O som (esquerda e direita) da 2.ª volta: a 1.ª enche as caudas e assenta os botões.
    inline std::array<std::vector<float>, 2> toca (BactoneProcessor& p, const std::vector<float>& x, int voltas = 2)
    {
        std::array<std::vector<float>, 2> y;
        juce::AudioBuffer<float> b (2, bloco);
        juce::MidiBuffer midi;
        for (int v = 0; v < voltas; ++v)
        {
            y[0].clear();
            y[1].clear();
            for (size_t i = 0; i + (size_t) bloco <= x.size(); i += (size_t) bloco)
            {
                b.copyFrom (0, 0, x.data() + i, bloco);
                b.clear (1, 0, bloco);
                p.processBlock (b, midi);
                midi.clear();
                for (int c = 0; c < 2; ++c)
                    y[(size_t) c].insert (y[(size_t) c].end(), b.getReadPointer (c), b.getReadPointer (c) + bloco);
            }
        }
        return y;
    }

    inline double volume (const std::array<std::vector<float>, 2>& y)
    {
        double s = 0.0;
        for (const auto& c : y)
            s += 0.5 * std::pow (10.0, volumenam::mede (c, sr, false) / 10.0);
        return 10.0 * std::log10 (s + 1.0e-20);
    }

    // As bandas de terço de oitava (80 Hz a 8 kHz), e mais quanto o volume oscila (de 50 em 50 ms) e a diferença entre os lados.
    inline std::vector<double> retrato (const std::array<std::vector<float>, 2>& y)
    {
        constexpr int ordem = 14, n = 1 << ordem;
        juce::dsp::FFT fft (ordem);
        std::vector<double> bandas (21, 0.0);
        for (const auto& c : y)
            for (size_t de = 0; de + (size_t) n <= c.size(); de += (size_t) n / 2)
            {
                std::vector<float> f ((size_t) n * 2, 0.0f);
                for (int i = 0; i < n; ++i)
                    f[(size_t) i] = c[de + (size_t) i] * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) n));
                fft.performRealOnlyForwardTransform (f.data(), true);
                for (int k = 1; k < n / 2; ++k)
                {
                    const double hz = k * sr / n;
                    const int banda = (int) std::floor (3.0 * std::log2 (hz / 80.0) + 0.5);
                    if (banda >= 0 && banda < (int) bandas.size())
                        bandas[(size_t) banda] += f[(size_t) (2 * k)] * f[(size_t) (2 * k)] + f[(size_t) (2 * k + 1)] * f[(size_t) (2 * k + 1)];
                }
            }
        for (auto& b : bandas)
            b = 10.0 * std::log10 (b + 1.0e-9);
        return bandas;
    }

    // Quanto dois sons diferem: a maior banda, ou a diferença amostra a amostra (dB abaixo do som) para o que só muda no tempo.
    inline juce::String diferenca (const std::array<std::vector<float>, 2>& a, const std::array<std::vector<float>, 2>& b, double& maior)
    {
        const auto ra = retrato (a), rb = retrato (b);
        const double topo = *std::max_element (ra.begin(), ra.end());
        maior = 0.0;
        for (size_t i = 0; i < ra.size(); ++i)
            if (juce::jmax (ra[i], rb[i]) > topo - 45.0)
                maior = juce::jmax (maior, std::abs (ra[i] - rb[i]));
        double d = 0.0, s = 0.0;
        for (size_t c = 0; c < 2; ++c)
            for (size_t i = 0; i < juce::jmin (a[c].size(), b[c].size()); ++i)
            {
                d += (a[c][i] - b[c][i]) * (double) (a[c][i] - b[c][i]);
                s += a[c][i] * (double) a[c][i];
            }
        return juce::String (volume (b) - volume (a), 1) + "/" + juce::String (maior, 1) + "/" + juce::String (10.0 * std::log10 ((d + 1.0e-20) / (s + 1.0e-20)), 0);
    }

    inline double distorcao (BactoneProcessor& p, double hz)
    {
        std::vector<float> x ((size_t) (sr * 1.5));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = 0.126f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / sr);
        const auto y = toca (p, x)[0];
        auto pot = [&] (double f)
        {
            double re = 0.0, im = 0.0;
            const size_t de = y.size() / 3, n = y.size() - de;
            for (size_t i = 0; i < n; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) n), t = juce::MathConstants<double>::twoPi * f * (double) i / sr;
                re += w * y[de + i] * std::cos (t);
                im += w * y[de + i] * std::sin (t);
            }
            return re * re + im * im;
        };
        double h = 0.0;
        for (int k = 2; k <= 10; ++k)
            h += pot (hz * k);
        return 10.0 * std::log10 (h / (pot (hz) + 1.0e-20) + 1.0e-15);
    }

    inline void mede (juce::StringArray quais)
    {
        std::vector<std::pair<juce::String, float>> fixos;   // (por exemplo reverb_mix=100, para ouvir só a cauda)
        for (int i = quais.size(); --i >= 0;)
            if (quais[i].containsChar ('='))
            {
                fixos.push_back ({ quais[i].upToFirstOccurrenceOf ("=", false, false), quais[i].fromFirstOccurrenceOf ("=", false, false).getFloatValue() });
                quais.remove (i);
            }
        const std::vector<float> fraca = guitarraA (-34.0f), normal = guitarraA (-25.0f), forte = guitarraA (-17.0f);
        std::vector<float> ruido ((size_t) sr);
        juce::Random r (99);
        for (auto& v : ruido)
            v = (r.nextFloat() * 2.0f - 1.0f) * juce::Decibels::decibelsToGain (-80.0f);
        auto rms = [] (const std::vector<float>& x) { double s = 0.0; for (const float v : x) s += v * (double) v; return 10.0 * std::log10 (s / (double) x.size() + 1.0e-20); };
        auto direto = novo();
        const std::array<double, 3> sem { volume (toca (*direto, fraca)), volume (toca (*direto, normal)), volume (toca (*direto, forte)) };
        const double ruidoSem = rms (toca (*direto, ruido)[0]);
        for (const auto& id : BactoneProcessor::pedaisDasFilas())
        {
            if (! quais.isEmpty() && ! quais.contains (id))
                continue;
            const juce::String on = BactoneProcessor::pedalOnParam (id);
            const juce::String prefixo = id == "EQ" ? "geq7_" : on.upToLastOccurrenceOf ("on", false, false);
            auto com = [&] (const juce::String& param, float normalizado)
            {
                auto p = novo();
                for (const auto& [f, v] : fixos)
                    liga (*p, f.toRawUTF8(), v);
                if (param.isNotEmpty())
                    p->params.getParameter (param)->setValueNotifyingHost (normalizado);
                liga (*p, on.toRawUTF8(), 1.0f);
                return p;
            };
            const auto base = toca (*com ({}, 0.0f), normal);
            std::printf ("== %-12s ligar: fraca %+5.1f, normal %+5.1f, forte %+5.1f dB; distorcao 110 Hz %4.0f dB, 440 Hz %4.0f dB; ruido %+5.1f dB\n", id.toRawUTF8(),
                         volume (toca (*com ({}, 0.0f), fraca)) - sem[0], volume (base) - sem[1], volume (toca (*com ({}, 0.0f), forte)) - sem[2],
                         distorcao (*com ({}, 0.0f), 110.0), distorcao (*com ({}, 0.0f), 440.0), rms (toca (*com ({}, 0.0f), ruido)[0]) - ruidoSem);
            for (auto* q : direto->getParameters())
            {
                auto* par = dynamic_cast<juce::RangedAudioParameter*> (q);
                if (par == nullptr || ! par->getParameterID().startsWith (prefixo) || par->getParameterID() == on)
                    continue;
                const auto pid = par->getParameterID();
                double a = 0.0, b = 0.0;
                juce::String linha;
                if (auto* escolha = dynamic_cast<juce::AudioParameterChoice*> (par))
                    for (int i = 0; i < escolha->choices.size(); ++i)
                    {
                        const auto d = diferenca (base, toca (*com (pid, par->convertTo0to1 ((float) i)), normal), a);
                        linha << "  " << i << ":" << d;
                        b = juce::jmax (b, a);
                    }
                else
                {
                    linha << "  min " << diferenca (base, toca (*com (pid, 0.0f), normal), a) << "  max " << diferenca (base, toca (*com (pid, 1.0f), normal), b);
                    b = juce::jmax (a, b);
                }
                std::printf ("   %-18s%s%s\n", pid.toRawUTF8(), linha.toRawUTF8(), b < 1.0 ? "   <-- quase nao muda" : "");
            }
            std::fflush (stdout);
        }
    }
}
