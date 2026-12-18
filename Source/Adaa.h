#pragma once

#include <cmath>

// Anti-aliasing por antiderivada, de 1.ª ordem (J. Parker, V. Zavalishin e E. Le Bivic,
// "Reducing the aliasing of nonlinear waveshaping using continuous-time convolution", DAFx 2016;
// método publicado, de uso livre). Em vez de f(x[n]), usa a média de f entre x[n-1] e x[n]:
//     y = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]),  F = antiderivada de f.
// Corta muito o aliasing das curvas de saturação, junta meia amostra de atraso e soa igual.
namespace adaa
{
    // log(cosh(x)), sem transbordar para x grandes. É a antiderivada de tanh(x).
    inline double logCosh (double x)
    {
        x = std::abs (x);
        return x + std::log1p (std::exp (-2.0 * x)) - 0.69314718055994531;
    }

    using Curve = double (*) (double);

    // f e F: a curva e a sua antiderivada (em double, para a diferença não perder precisão).
    struct FirstOrder
    {
        double prevX = 0.0, prevF = 0.0;

        void reset (Curve F) { prevX = 0.0; prevF = F (0.0); }

        float process (double x, Curve f, Curve F)
        {
            const double Fx = F (x);
            const double dx = x - prevX;
            const double y = std::abs (dx) > 1.0e-5 ? (Fx - prevF) / dx : f (0.5 * (x + prevX));
            prevX = x;
            prevF = Fx;
            return (float) y;
        }
    };

    // 2.ª ordem (Parker et al., DAFx 2016): usa também a 2.ª antiderivada F2 e corta bem mais o aliasing
    // do que a 1.ª, à custa de uma amostra de atraso. F1 e F2: as duas primitivas de f.
    struct SecondOrder
    {
        double x1 = 0.0, x2 = 0.0, F2x1 = 0.0, F2x2 = 0.0;

        void reset (Curve F2) { x1 = x2 = 0.0; F2x1 = F2x2 = F2 (0.0); }

        float process (double x, Curve f, Curve F1, Curve F2)
        {
            const double F2x = F2 (x);
            auto d1 = [&] (double a, double b, double Fa, double Fb)
            {
                return std::abs (a - b) > 1.0e-4 ? (Fa - Fb) / (a - b) : F1 (0.5 * (a + b));
            };
            const double dx = x - x2;
            const double y = std::abs (dx) > 1.0e-4 ? 2.0 / dx * (d1 (x, x1, F2x, F2x1) - d1 (x1, x2, F2x1, F2x2))
                                                    : f (0.25 * (x + 2.0 * x1 + x2));
            x2 = x1;
            F2x2 = F2x1;
            x1 = x;
            F2x1 = F2x;
            return (float) y;
        }
    };
}
