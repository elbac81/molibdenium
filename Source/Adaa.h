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
}
