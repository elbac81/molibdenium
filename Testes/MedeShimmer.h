#pragma once

// BactoneTeste --mede-shimmer: quanto a cauda do Shimmer sobe de oitava, pelo botão Shimmer (v1.08).

namespace medeShimmer
{
    using R = fx::ReverbAlgoritmico;
    inline std::vector<float> passa (const std::vector<float>& x, const R::Ajustes& a, double sr = 48000.0)
    {
        R rv;
        rv.prepare (sr, 128);
        std::vector<float> l (x.size()), r (x.size());
        for (size_t i = 0; i < x.size(); i += 128)
            rv.process (x.data() + i, x.data() + i, l.data() + i, r.data() + i, (int) juce::jmin ((size_t) 128, x.size() - i), a);
        return l;
    }
    // A potência (dB) à volta de uma nota (±3 %: o transpositor espalha-a um pouco).
    inline double nota (const std::vector<float>& y, double hz, double t0, double t1, double sr = 48000.0)
    {
        double total = 0.0;
        for (double f = hz * 0.97; f <= hz * 1.03; f += 1.0 / (t1 - t0))
        {
            double re = 0.0, im = 0.0;
            const size_t de = (size_t) (t0 * sr), ate = juce::jmin (y.size(), (size_t) (t1 * sr));
            double c = 1.0, s = 0.0;
            const double w = juce::MathConstants<double>::twoPi * f / sr, cw = std::cos (w), sw = std::sin (w);
            for (size_t i = de; i < ate; ++i)
            {
                const double h = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) (i - de) / (double) (ate - de));
                re += h * y[i] * c;
                im += h * y[i] * s;
                const double n = c * cw - s * sw;
                s = s * cw + c * sw;
                c = n;
            }
            total += re * re + im * im;
        }
        return 10.0 * std::log10 (total + 1.0e-30);
    }
    inline void mede()
    {
        const double sr = 48000.0;
        std::vector<float> n ((size_t) (sr * 6.0), 0.0f);
        for (size_t i = 0; i < (size_t) (sr * 1.0); ++i)
            n[i] = 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 330.0 * (double) i / sr) * (float) juce::jmin (1.0, (double) i / 2400.0, (sr - (double) i) / 2400.0);
        const auto guitarra = volumenam::guitarra (sr);
        std::vector<float> g;
        for (int k = 0; k < 6; ++k)
            g.insert (g.end(), guitarra.begin(), guitarra.end());
        for (const float tam : { 0.3f, 0.5f, 1.0f })
        {
            R::Ajustes hall;
            hall.tamanho = tam;
            const double vHall = volumenam::mede (passa (g, hall), sr, false);
            for (const float q : { 0.0f, 0.3f, 0.65f, 1.0f })
            {
                R::Ajustes a = hall;
                a.modo = R::modoShimmer;
                a.oitava = q;
                const auto y = passa (n, a);
                std::printf ("tam %3.0f botao %3.0f:", tam * 100.0f, q * 100.0f);
                for (const auto& [t0, t1] : { std::pair<double, double> { 0.5, 1.0 }, { 1.1, 1.9 }, { 2.0, 3.0 }, { 4.0, 5.0 } })
                {
                    const double b = nota (y, 330.0, t0, t1);
                    std::printf ("  | %.1fs %5.1f %5.1f %5.1f", t0, nota (y, 660.0, t0, t1) - b, nota (y, 1320.0, t0, t1) - b, nota (y, 2640.0, t0, t1) - b);
                }
                auto longo = g;
                longo.resize ((size_t) (sr * 30.0), 0.0f);
                const auto c = passa (longo, a);
                float pico = 0.0f, fim = 0.0f;
                for (size_t i = 0; i < c.size(); ++i)
                    (i < g.size() ? pico : i > (size_t) (sr * 28.0) ? fim : pico) = juce::jmax ((i > (size_t) (sr * 28.0) ? fim : pico), std::abs (c[i]));
                std::printf ("  | vol %+.1f pico %.2f fim %.5f\n", volumenam::mede (passa (g, a), sr, false) - vHall, pico, fim);
                std::fflush (stdout);
            }
        }
    }
}
