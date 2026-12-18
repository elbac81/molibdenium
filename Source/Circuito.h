#pragma once

// O motor de circuito (v0.88): resolve um circuito pequeno amostra a amostra, a partir da lista das
// suas peças, em vez de o imitar com filtros postos uns atrás dos outros.
//
// As peças: resistências, condensadores, amplificadores operacionais ideais, fontes de tensão (as
// entradas) e uma só peça não linear por sistema: um par de díodos em antiparalelo, ou um amp. op.
// que bate nas linhas de alimentação. Um pedal com mais de uma peça não linear parte-se em sistemas
// ligados nas saídas dos amp. op. (que não se carregam uns aos outros).
//
// O método é o da análise nodal modificada com a regra do trapézio, reduzida a um sistema de estados
// (o método nodal «DK» de D. Yeh, "Automated Physical Modeling of Nonlinear Audio Circuits for
// Real-Time Audio Effects", IEEE TASLP 2010, e de M. Holters e U. Zölzer, "Physical Modelling of a
// Wah-Wah Effect Pedal as a Case Study for Application of the Nodal DK Method to Circuits with
// Variable Parts", DAFx-11), escrito de raiz a partir dos artigos:
//   - cada condensador troca-se por uma condutância g = 2C/T com uma fonte de corrente h (a sua
//     história: h = g·v + i da amostra anterior); o estado do sistema é um h por condensador;
//   - a rede que sobra é linear: resolve-se uma vez (eliminação de Gauss) para as entradas, as
//     histórias e a peça não linear, e ficam as matrizes do passo:
//         p = Dh·h + Du·u                 (o que a rede pede à peça não linear)
//         díodos:        v + K·i(v) = p   (uma equação escalar: o Newton do fx::Diodos)
//         amp. op.:      o = corte (p/K)  (a saída que anula v+ - v-, ou a linha de alimentação)
//         y = Lh·h + Lu·u + Ld·z          (as saídas; z é a corrente dos díodos ou a saída do amp. op.)
//         h = A·h + B·u + Cd·z            (as histórias novas)
// Quando um botão mexe, as matrizes fazem-se outra vez (fora do ciclo das amostras); nada aqui
// reserva memória: tudo tem tamanho fixo.
//
// Anti-aliasing: a peça não linear é uma função de p sem memória, e por isso pode entrar no passo a
// sua média entre a amostra anterior e esta (a antiderivada: F(p) - F(p anterior) sobre a diferença;
// ver Adaa.h), em vez do valor no instante. A parte linear das saídas leva a média das duas amostras
// (o mesmo meio passo de atraso). Dois modos: a média só nas saídas (o amp. op. que satura: o laço
// dele usa o valor exato) ou também nas histórias (os díodos). Medido com o teste do aliasing do
// Overdrive (TesteOverdrive.h), com a sobreamostragem a 4x: o do Transparente desce de -35 para
// -62 dB e o do Clássico de -47 para -72 dB, sem perder a parecença com o ngspice.
//
// Conferido contra o ngspice na bancada (docs/dsp/bancada-overdrive: circuito.py é esta mesma conta
// em Python, ref.py e ref_t.py os circuitos de referência).

#include <cmath>
#include <algorithm>

namespace fx::circuito
{
    constexpr int maxEstados = 8, maxEntradas = 3, maxSaidas = 3, maxNos = 24, maxDim = 32, maxRes = 40, maxAmps = 3;
    // O vetor do passo: as histórias, as entradas e a peça não linear, seguidos (12 números).
    constexpr int largura = maxEstados + maxEntradas + 1, colU = maxEstados, colZ = maxEstados + maxEntradas;

    // A lista das peças. Os nós são números: 0 é a massa; no() dá um nó novo.
    struct Rede
    {
        struct Peca { int a = 0, b = 0; double v = 0.0; bool euler = false; };
        struct Amp { int mais = 0, menos = 0, saida = 0; };
        enum NaoLinear { nenhuma = 0, diodos = 1, saturacao = 2 };

        Peca res[maxRes], cap[maxEstados];
        Amp amps[maxAmps];
        int fontes[maxEntradas] {}, saidas[maxSaidas] {};
        int nRes = 0, nCap = 0, nAmps = 0, nFontes = 0, nSaidas = 0, nNos = 0;
        int tipo = nenhuma, nlA = 0, nlB = 0, nlSaida = 0;

        int no() { return nNos < maxNos ? ++nNos : nNos; }
        void r (int a, int b, double ohms) { if (nRes < maxRes) res[nRes++] = { a, b, ohms }; }
        void c (int a, int b, double farads) { if (nCap < maxEstados) cap[nCap++] = { a, b, farads, false }; }
        // v0.91: um condensador pela regra de Euler implícita (em vez do trapézio): para os muito
        // rápidos (o integrador dentro de um amp. op. com 1 a 3 MHz de banda), que com o trapézio
        // ficariam a oscilar à metade da taxa de amostragem quando o amp. op. bate nas linhas.
        void cEuler (int a, int b, double farads) { if (nCap < maxEstados) cap[nCap++] = { a, b, farads, true }; }
        void fonte (int n) { if (nFontes < maxEntradas) fontes[nFontes++] = n; }   // v(n) = a entrada seguinte
        void ampop (int mais, int menos, int saida) { if (nAmps < maxAmps) amps[nAmps++] = { mais, menos, saida }; }
        // O par de díodos: a corrente i(v) vai de a para b, com v = v(a) - v(b).
        void parDeDiodos (int a, int b) { tipo = diodos; nlA = a; nlB = b; }
        // O amp. op. que bate nas linhas (um por sistema): a saída é o que a realimentação pedir, até ao limite.
        void ampopQueSatura (int mais, int menos, int saida) { tipo = saturacao; nlA = mais; nlB = menos; nlSaida = saida; }
        void saida (int n) { if (nSaidas < maxSaidas) saidas[nSaidas++] = n; }
    };

    // As matrizes do passo, para um período de amostragem T. Cada linha multiplica o vetor
    // [histórias | entradas | peça não linear]: W dá as histórias novas, Y as saídas (a última coluna
    // é o que a peça não linear lhes soma) e D o p (sem a última coluna).
    struct Sistema
    {
        int nS = 0, nU = 0, nY = 0, tipo = Rede::nenhuma;
        alignas (32) double W[maxEstados][largura] {};
        alignas (32) double Y[maxSaidas][largura] {};
        alignas (32) double D[largura] {};
        double K = 0.0, invK = 0.0;
        double farads[maxEstados] {};

        // false se a rede não tiver solução (um nó solto, por exemplo): o sistema fica como estava.
        bool monta (const Rede& rede, double T)
        {
            const int N = rede.nNos, nf = rede.nFontes, na = rede.nAmps, sat = rede.tipo == Rede::saturacao ? 1 : 0;
            const int n = N + nf + na + sat;
            const int estados = rede.nCap, colunas = nf + estados + 1;
            if (n > maxDim || n <= 0 || T <= 0.0)
                return false;
            double M[maxDim][maxDim] {};
            double X[maxDim][maxEntradas + maxEstados + 1] {};
            double g[maxEstados] {};
            auto condutancia = [&M] (int a, int b, double y)
            {
                if (a > 0) M[a - 1][a - 1] += y;
                if (b > 0) M[b - 1][b - 1] += y;
                if (a > 0 && b > 0) { M[a - 1][b - 1] -= y; M[b - 1][a - 1] -= y; }
            };
            for (int i = 0; i < rede.nRes; ++i)
                condutancia (rede.res[i].a, rede.res[i].b, 1.0 / std::max (1.0e-3, rede.res[i].v));
            for (int j = 0; j < estados; ++j)
            {
                // trapézio: g = 2C/T e h = 2g·v - h; Euler implícito: g = C/T e h = g·v
                g[j] = (rede.cap[j].euler ? 1.0 : 2.0) * rede.cap[j].v / T;
                condutancia (rede.cap[j].a, rede.cap[j].b, g[j]);
                // a história do condensador: uma corrente a entrar em a e a sair de b
                if (rede.cap[j].a > 0) X[rede.cap[j].a - 1][nf + j] = 1.0;
                if (rede.cap[j].b > 0) X[rede.cap[j].b - 1][nf + j] = -1.0;
            }
            for (int k = 0; k < nf; ++k)
            {
                const int no = rede.fontes[k];
                if (no <= 0) return false;
                M[no - 1][N + k] = -1.0;
                M[N + k][no - 1] = 1.0;
                X[N + k][k] = 1.0;
            }
            for (int k = 0; k < na; ++k)
            {
                const auto& a = rede.amps[k];
                if (a.saida <= 0) return false;
                M[a.saida - 1][N + nf + k] = 1.0;                       // a corrente que a saída dá
                if (a.mais > 0) M[N + nf + k][a.mais - 1] = 1.0;        // v+ = v-
                if (a.menos > 0) M[N + nf + k][a.menos - 1] = -1.0;
            }
            const int ultima = colunas - 1;
            if (rede.tipo == Rede::diodos)
            {
                if (rede.nlA > 0) X[rede.nlA - 1][ultima] = -1.0;       // a corrente dos díodos sai de a e entra em b
                if (rede.nlB > 0) X[rede.nlB - 1][ultima] = 1.0;
            }
            else if (sat)
            {
                if (rede.nlSaida <= 0) return false;
                M[rede.nlSaida - 1][n - 1] = -1.0;                      // a saída é uma fonte de valor z
                M[n - 1][rede.nlSaida - 1] = 1.0;
                X[n - 1][ultima] = 1.0;
            }

            // Eliminação de Gauss com pivô parcial, com os lados direitos todos de uma vez.
            for (int col = 0; col < n; ++col)
            {
                int piv = col;
                double maior = std::abs (M[col][col]);
                for (int l = col + 1; l < n; ++l)
                    if (std::abs (M[l][col]) > maior) { maior = std::abs (M[l][col]); piv = l; }
                if (! (maior > 1.0e-14))
                    return false;
                if (piv != col)
                {
                    for (int k = col; k < n; ++k) std::swap (M[col][k], M[piv][k]);
                    for (int k = 0; k < colunas; ++k) std::swap (X[col][k], X[piv][k]);
                }
                const double inv = 1.0 / M[col][col];
                for (int l = col + 1; l < n; ++l)
                {
                    const double f = M[l][col] * inv;
                    if (f == 0.0) continue;
                    for (int k = col + 1; k < n; ++k) M[l][k] -= f * M[col][k];
                    for (int k = 0; k < colunas; ++k) X[l][k] -= f * X[col][k];
                }
            }
            for (int l = n - 1; l >= 0; --l)
            {
                const double inv = 1.0 / M[l][l];
                for (int k = 0; k < colunas; ++k)
                {
                    double s = X[l][k];
                    for (int m = l + 1; m < n; ++m) s -= M[l][m] * X[m][k];
                    X[l][k] = s * inv;
                }
            }

            auto tensao = [&X] (int a, int b, int col) { return (a > 0 ? X[a - 1][col] : 0.0) - (b > 0 ? X[b - 1][col] : 0.0); };
            nS = estados; nU = nf; nY = rede.nSaidas; tipo = rede.tipo;
            for (auto& linha : W) std::fill (std::begin (linha), std::end (linha), 0.0);
            for (auto& linha : Y) std::fill (std::begin (linha), std::end (linha), 0.0);
            std::fill (std::begin (D), std::end (D), 0.0);
            for (int j = 0; j < nS; ++j)
            {
                const auto& c = rede.cap[j];
                farads[j] = c.v;
                const double m = c.euler ? 1.0 : 2.0, menos = c.euler ? 0.0 : 1.0;
                for (int k = 0; k < nS; ++k) W[j][k] = m * g[j] * tensao (c.a, c.b, nf + k) - (j == k ? menos : 0.0);
                for (int k = 0; k < nU; ++k) W[j][colU + k] = m * g[j] * tensao (c.a, c.b, k);
                W[j][colZ] = m * g[j] * tensao (c.a, c.b, ultima);
            }
            for (int y = 0; y < nY; ++y)
            {
                for (int k = 0; k < nS; ++k) Y[y][k] = tensao (rede.saidas[y], 0, nf + k);
                for (int k = 0; k < nU; ++k) Y[y][colU + k] = tensao (rede.saidas[y], 0, k);
                Y[y][colZ] = tensao (rede.saidas[y], 0, ultima);
            }
            K = 0.0;
            if (tipo != Rede::nenhuma)
            {
                for (int k = 0; k < nS; ++k) D[k] = tensao (rede.nlA, rede.nlB, nf + k);
                for (int k = 0; k < nU; ++k) D[colU + k] = tensao (rede.nlA, rede.nlB, k);
                K = -tensao (rede.nlA, rede.nlB, ultima);
                if (! (K > 1.0e-12))
                    return false;
            }
            invK = K > 0.0 ? 1.0 / K : 0.0;
            return true;
        }
    };

    // O produto de uma linha pelo vetor do passo, em quatro somas lado a lado (o compilador faz delas
    // contas em paralelo sem ter de trocar a ordem das somas).
    inline double ponto (const double* r, const double* x) noexcept
    {
        const double a0 = r[0] * x[0] + r[4] * x[4] + r[8] * x[8];
        const double a1 = r[1] * x[1] + r[5] * x[5] + r[9] * x[9];
        const double a2 = r[2] * x[2] + r[6] * x[6] + r[10] * x[10];
        const double a3 = r[3] * x[3] + r[7] * x[7] + r[11] * x[11];
        return (a0 + a1) + (a2 + a3);
    }

    // O amp. op. a bater nas linhas de alimentação: a direito até 90 % e um joelho curto até ±v.
    inline double linhas (double x, double v, double joelho = 0.9) noexcept
    {
        const double k = joelho * v, a = std::abs (x);
        if (a <= k)
            return x;
        const double y = k + (v - k) * std::tanh ((a - k) / (v - k));
        return x < 0.0 ? -y : y;
    }
    // A antiderivada das linhas (par): x²/2 até ao joelho; depois k²/2 + k·(|x| - k) + (v - k)²·ln cosh.
    inline double linhasAntiderivada (double x, double v, double joelho = 0.9) noexcept
    {
        const double k = joelho * v, a = std::abs (x);
        if (a <= k)
            return 0.5 * x * x;
        const double t = (a - k) / (v - k);
        return 0.5 * k * k + k * (a - k) + (v - k) * (v - k) * (t + std::log1p (std::exp (-2.0 * t)) - 0.6931471805599453);
    }

    // As duas de uma vez (v0.91): uma exponencial e um logaritmo, em vez de tangente, exponencial e
    // logaritmo (tanh t = (1 - e)/(1 + e) com e = e^(-2t)).
    inline void linhasEAntiderivada (double x, double v, double joelho, double& y, double& F) noexcept
    {
        const double k = joelho * v, a = std::abs (x);
        if (a <= k)
        {
            y = x;
            F = 0.5 * x * x;
            return;
        }
        const double t = (a - k) / (v - k), e = std::exp (-2.0 * t);
        const double yy = k + (v - k) * (1.0 - e) / (1.0 + e);
        y = x < 0.0 ? -yy : yy;
        F = 0.5 * k * k + k * (a - k) + (v - k) * (v - k) * (t + std::log1p (e) - 0.6931471805599453);
    }

    // Um sistema a correr: as matrizes, o vetor do passo (com as histórias dos condensadores) e o
    // que a média da peça não linear precisa da amostra anterior.
    template <typename Curva>
    struct Andar
    {
        enum Media { semMedia = 0, nasSaidas = 1, nasHistorias = 2 };

        Sistema s;
        alignas (32) double x[largura] {};
        double v = 0.0, dvdp = 0.0, d2vdp2 = 0.0;   // a tensão dos díodos na amostra anterior, a inclinação e a curvatura (o palpite do Newton)
        double linha = 3.3;    // a linha de alimentação do amp. op. que satura
        double joelho = 0.9;   // onde começa a curvar (fração da linha)
        int media = semMedia;
        double pAntes = 0.0, fAntes = 0.0, linAntes[maxSaidas] {};
        bool pronto = false;

        void reset()
        {
            std::fill (std::begin (x), std::end (x), 0.0);
            std::fill (std::begin (linAntes), std::end (linAntes), 0.0);
            v = dvdp = d2vdp2 = pAntes = fAntes = 0.0;
        }
        // No fim de cada bloco: uma história muito pequena vai a zero (números desnormalizados são lentos).
        void fimDoBloco() { for (int j = 0; j < maxEstados; ++j) if (std::abs (x[j]) < 1.0e-30) x[j] = 0.0; }

        // Troca as matrizes (um botão mexeu). Um condensador que mudou de valor guarda a carga:
        // a história, que é quase toda g·v, acompanha o valor novo. Depois de chamar, quem tem a
        // curva dos díodos configura-a com o K novo e chama acertaMedia.
        bool atualiza (const Rede& rede, double T)
        {
            double antes[maxEstados];
            const int n = s.nS;
            std::copy (std::begin (s.farads), std::end (s.farads), antes);
            if (! s.monta (rede, T))
                return false;
            if (pronto && n == s.nS)
                for (int j = 0; j < n; ++j)
                    if (antes[j] > 0.0 && antes[j] != s.farads[j])
                        x[j] *= s.farads[j] / antes[j];
            pronto = true;
            return true;
        }
        // A antiderivada no p da amostra anterior, com a curva (e o K) de agora.
        void acertaMedia (const Curva& curva)
        {
            if (s.tipo == Rede::diodos)
            {
                double w = 0.0;
                fAntes = curva.antiderivadaPerto (pAntes, v, w, dvdp, d2vdp2);
            }
            else if (s.tipo == Rede::saturacao)
                fAntes = linhasAntiderivada (pAntes * s.invK, linha, joelho);
        }

        // Uma amostra: u (as entradas) e y (as saídas). curva: o fx::Diodos já configurado com K.
        inline void passo (const double* u, double* y, const Curva& curva) noexcept
        {
            const int nS = s.nS, nU = s.nU, nY = s.nY;
            for (int k = 0; k < nU; ++k)
                x[colU + k] = u[k];
            x[colZ] = 0.0;
            double z = 0.0, zMedia = 0.0;   // a peça não linear no instante, e a sua média desde a amostra anterior
            if (s.tipo == Rede::diodos)
            {
                const double p = ponto (s.D, x), vAntes = v, dp = p - pAntes;
                // O palpite: a série de v(p) até à 2.ª ordem (a curvatura não pesa mais de metade da inclinação).
                const double curv = std::max (-0.5 * dvdp, std::min (0.5 * dvdp, 0.5 * dp * d2vdp2));
                const double f = curva.antiderivadaPerto (p, vAntes + dp * (dvdp + curv), v, dvdp, d2vdp2);
                z = (p - v) * s.invK;
                const double vMedia = std::abs (dp) > 1.0e-6 ? (f - fAntes) / dp : 0.5 * (v + vAntes);
                zMedia = (0.5 * (p + pAntes) - vMedia) * s.invK;
                pAntes = p;
                fAntes = f;
            }
            else if (s.tipo == Rede::saturacao)
            {
                const double p = ponto (s.D, x), q = p * s.invK, qAntes = pAntes * s.invK;
                double f = 0.0;
                linhasEAntiderivada (q, linha, joelho, z, f);
                const double dq = q - qAntes;
                zMedia = std::abs (dq) > 1.0e-6 ? (f - fAntes) / dq : linhas (0.5 * (q + qAntes), linha, joelho);
                pAntes = p;
                fAntes = f;
            }
            const bool comMedia = media != semMedia && s.tipo != Rede::nenhuma;
            for (int j = 0; j < nY; ++j)
            {
                const double lin = ponto (s.Y[j], x);
                y[j] = comMedia ? 0.5 * (lin + linAntes[j]) + s.Y[j][colZ] * zMedia : lin + s.Y[j][colZ] * z;
                linAntes[j] = lin;
            }
            x[colZ] = media == nasHistorias ? zMedia : z;
            double novo[maxEstados];
            for (int j = 0; j < nS; ++j)
                novo[j] = ponto (s.W[j], x);
            for (int j = 0; j < nS; ++j)
                x[j] = novo[j];
        }
    };
}
