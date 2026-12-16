# Protótipo do motor de circuito do Tonedraw (o mesmo método do Source/Circuito.h, em Python):
# uma rede de resistências, condensadores, amp. op. ideais, fontes e um par de díodos; análise nodal
# modificada com a regra do trapézio, reduzida a um sistema de estados (um por condensador) e a uma
# equação escalar para os díodos: v + K·i(v) = p (método nodal «DK», Yeh/Holters-Zölzer).
import numpy as np
try:
    from numba import njit
except Exception:
    njit = lambda f: f
VT = 0.02585

class Rede:
    def __init__(s):
        s.nos = {'0': 0}; s.R = []; s.C = []; s.F = []; s.O = []; s.D = None; s.S = []; s.Sat = None
    def no(s, n):
        n = str(n)
        if n not in s.nos: s.nos[n] = len(s.nos)
        return s.nos[n]
    def r(s, a, b, v): s.R.append((s.no(a), s.no(b), float(v)))
    def c(s, a, b, v): s.C.append((s.no(a), s.no(b), float(v)))
    def fonte(s, n): s.F.append(s.no(n)); return len(s.F) - 1          # v(n) = entrada k
    def ampop(s, mais, menos, saida): s.O.append((s.no(mais), s.no(menos), s.no(saida)))
    def diodos(s, a, b): s.D = (s.no(a), s.no(b))                       # corrente i(v) de a para b
    def ampop_sat(s, mais, menos, saida): s.Sat = (s.no(mais), s.no(menos), s.no(saida))   # o que bate nas linhas
    def saida(s, n): s.S.append(s.no(n)); return len(s.S) - 1
    def monta(s, T):
        N = len(s.nos) - 1; nf = len(s.F); no_ = len(s.O); n = N + nf + no_ + (1 if s.Sat else 0)
        M = np.zeros((n, n))
        def g(a, b, y):
            if a: M[a-1, a-1] += y
            if b: M[b-1, b-1] += y
            if a and b: M[a-1, b-1] -= y; M[b-1, a-1] -= y
        for a, b, v in s.R: g(a, b, 1.0 / v)
        gc = np.array([2.0 * v / T for a, b, v in s.C])
        for (a, b, v), y in zip(s.C, gc): g(a, b, y)
        nS = len(s.C)
        Bu = np.zeros((n, nf)); Bh = np.zeros((n, nS)); Bd = np.zeros((n, 1))
        for k, no in enumerate(s.F):
            M[no-1, N+k] = -1.0; M[N+k, no-1] = 1.0; Bu[N+k, k] = 1.0
        for k, (p, m, o) in enumerate(s.O):
            M[o-1, N+nf+k] = 1.0
            if p: M[N+nf+k, p-1] = 1.0
            if m: M[N+nf+k, m-1] = -1.0
        for j, (a, b, v) in enumerate(s.C):
            if a: Bh[a-1, j] = 1.0
            if b: Bh[b-1, j] = -1.0
        def dif(a, b):
            p = np.zeros(n)
            if a: p[a-1] = 1.0
            if b: p[b-1] = -1.0
            return p
        if s.D: Bd[:, 0] = -dif(*s.D)
        if s.Sat:
            o = s.Sat[2]; M[o-1, n-1] = -1.0; M[n-1, o-1] = 1.0; Bd[n-1, 0] = 1.0
        X = np.linalg.solve(M, np.hstack([Bu, Bh, Bd]))
        Xu, Xh, Xd = X[:, :nf], X[:, nf:nf+nS], X[:, nf+nS]
        Pc = np.array([dif(a, b) for a, b, v in s.C]).reshape(nS, n)
        G2 = 2.0 * gc[:, None]
        m = dict(A=G2 * (Pc @ Xh) - np.eye(nS), B=G2 * (Pc @ Xu), Cd=(G2[:, 0] * (Pc @ Xd)))
        Po = np.array([dif(a, 0) for a in s.S]).reshape(len(s.S), n)
        m.update(Lh=Po @ Xh, Lu=Po @ Xu, Ld=Po @ Xd)
        if s.D or s.Sat:
            pd = dif(*s.D) if s.D else dif(s.Sat[0], s.Sat[1])
            m.update(Dh=pd @ Xh, Du=pd @ Xu, K=-(pd @ Xd))
        else:
            m.update(Dh=np.zeros(nS), Du=np.zeros(nf), K=0.0)
        return m

@njit
def _lncosh(x):
    a = abs(x)
    return a + np.log1p(np.exp(-2.0 * a)) - np.log(2.0)
@njit
def _corte(x, sat):
    kk = 0.9 * sat
    if abs(x) <= kk: return x
    return np.sign(x) * (kk + (sat - kk) * np.tanh((abs(x) - kk) / (sat - kk)))
@njit
def _corte_F(x, sat):       # a antiderivada do corte
    kk = 0.9 * sat; a = abs(x)
    if a <= kk: return 0.5 * x * x
    return 0.5 * kk * kk + kk * (a - kk) + (sat - kk) ** 2 * _lncosh((a - kk) / (sat - kk))
@njit
def _corre(u, A, B, Cd, Dh, Du, K, Lh, Lu, Ld, is1, a1, is2, a2, sat, adaa):
    # adaa: as saídas levam a média da peça não linear entre a amostra anterior e esta (antiderivada),
    # e a parte linear a média das duas amostras (o mesmo meio passo de atraso); os estados usam o valor exato.
    n = u.shape[0]; nS = A.shape[0]; nY = Lh.shape[0]
    h = np.zeros(nS); y = np.zeros((n, nY)); v = 0.0
    pA = 0.0; FA = 0.0; linA = np.zeros(nY)
    for t in range(n):
        ut = u[t]
        z = 0.0; zm = 0.0
        if sat > 0.0:
            q = (Dh @ h + Du @ ut) / K
            z = _corte(q, sat)
            F = _corte_F(q, sat)
            zm = (F - FA) / (q - pA) if abs(q - pA) > 1e-6 else _corte(0.5 * (q + pA), sat)
            pA = q; FA = F
        elif K > 0.0:
            p = Dh @ h + Du @ ut
            for it in range(100):
                e1 = np.exp(v / a1); e2 = np.exp(-v / a2)
                f = v + K * (is1 * (e1 - 1.0) - is2 * (e2 - 1.0)) - p
                df = 1.0 + K * (is1 * e1 / a1 + is2 * e2 / a2)
                d = f / df
                if d > 0.1: d = 0.1
                if d < -0.1: d = -0.1
                v -= d
                if abs(d) < 1e-12: break
            z = (p - v) / K
            # F(p) = integral de v dp = p·v - v²/2 - K·(integral de i dv)
            e1 = np.exp(v / a1); e2 = np.exp(-v / a2)
            F = p * v - 0.5 * v * v - K * (is1 * (a1 * (e1 - 1.0) - v) + is2 * (a2 * (e2 - 1.0) + v))
            if abs(p - pA) > 1e-6:
                vm = (F - FA) / (p - pA)
            else:
                vm = v
            zm = (0.5 * (p + pA) - vm) / K
            pA = p; FA = F
        lin = Lh @ h + Lu @ ut
        if adaa:
            y[t] = 0.5 * (lin + linA) + Ld * zm
        else:
            y[t] = lin + Ld * z
        linA = lin
        h = A @ h + B @ ut + Cd * (zm if adaa == 2 else z)   # 2: a média entra também nos estados
    return y

DIODOS = {  # os do Source/Pedais.cpp (Diodos::configura): (Is, n) de cada lado, e quantos em série do lado negativo
    'silicio': ((2.52e-9, 1.752), (2.52e-9, 1.752), 1.0),
    'germanio': ((1.5e-6, 1.6), (3.0e-6, 1.75), 1.0),
    'led': ((1.0e-18, 1.9), (1.0e-18, 1.9), 1.0),
    'assimetrico': ((2.52e-9, 1.752), (2.52e-9, 1.752), 2.0),
}
def corre(rede, T, u, diodo='silicio', sat=0.0, adaa=False):
    m = rede.monta(T)
    u = np.asarray(u, dtype=np.float64)
    if u.ndim == 1: u = u[:, None]
    (i1, n1), (i2, n2), serie = DIODOS[diodo]
    return _corre(u, m['A'], m['B'], m['Cd'], m['Dh'], m['Du'], float(m['K']), m['Lh'], m['Lu'], m['Ld'],
                  i1, n1 * VT, i2, n2 * VT * serie, float(sat), int(adaa))

def linhas(x, v):
    # o amp. op. a bater nas linhas de alimentação: a direito até 90 % e um joelho curto até ±v
    k = 0.9 * v
    a = np.abs(x)
    return np.where(a <= k, x, np.sign(x) * (k + (v - k) * np.tanh((a - k) / (v - k))))

def curvaA(t): return (81.0 ** t - 1.0) / 80.0
def curvaW(t):  # o potenciómetro de Tom (curva em S: 10 % a um quarto, 50 % a meio, 90 % a três quartos)
    p = np.log(0.2) / np.log(0.5)
    return 0.5 * (2 * t) ** p if t < 0.5 else 1.0 - 0.5 * (2 * (1 - t)) ** p

# --- Clássico: o overdrive de médios (díodos no laço), em dois sistemas com as linhas no meio ---
# O Apertado: classico(..., **APERTADO)
APERTADO = dict(c2=1.0 / (2 * np.pi * 10e3 * 180.0), cs=0.1e-6, rf0=10e3, rfp=250e3)
def classico_redes(drive, tom, aperto=720.0, graves=5.0, rf0=51e3, rfp=500e3, cs=0.22e-6, c2=1e-6):
    a = Rede()
    a.fonte('in')
    a.c('in', 'a1', 0.02e-6); a.r('a1', '0', 510e3); a.ampop('a1', 'b1', 'b1')
    a.c('b1', 'np', c2); a.r('np', '0', 10e3)
    a.ampop('np', 'nm', 'o1')
    a.r('nm', 'ng', 4.7e3); a.c('ng', '0', 1.0 / (2 * np.pi * 4.7e3 * aperto))
    if graves > 5.0:   # Graves acima de 5: som inteiro a entrar no ganho (uma resistência ao lado do condensador)
        b = min(0.75, (graves - 5.0) * 0.15)
        a.r('ng', '0', 4.7e3 * (1.0 - b) / b)
    a.r('o1', 'nm', rf0 + rfp * curvaA(drive)); a.c('o1', 'nm', 51e-12 + 8e-12 + 11.3e-12)   # + os díodos (2 x 4 pF) + a largura de banda do amp. op. (3 MHz: 11,3 pF)
    a.diodos('o1', 'nm'); a.saida('o1')
    b = Rede()
    b.fonte('o1')
    t = min(max(tom, 0.0), 1.0)
    b.r('o1', 'na', 1e3); b.c('na', '0', cs)
    b.ampop('na', 'nm2', 'o2'); b.r('o2', 'nm2', 1e3)
    b.r('na', 'nw', 20e3 * t + 1.0); b.r('nw', 'nm2', 20e3 * (1 - t) + 1.0)
    b.r('nw', 'nz', 220.0); b.c('nz', '0', 0.22e-6); b.saida('o2')
    return a, b
def classico(x, sr, drive, tom, os_=4, diodo='silicio', linha=3.3, adaa=False, **kw):
    import scipy.signal as ss
    a, b = classico_redes(drive, tom, **kw)
    xu = ss.resample_poly(x, os_, 1) if os_ > 1 else np.asarray(x, dtype=np.float64)
    T = 1.0 / (sr * os_)
    o1 = linhas(corre(a, T, xu, diodo, adaa=adaa)[:, 0], linha)
    o2 = corre(b, T, o1)[:, 0]
    return ss.resample_poly(o2, 1, os_) if os_ > 1 else o2

# --- Transparente: limpo somado ao cortado, germânio à massa (valores do esquema publicado) ---
def transparente_redes(ganho, tom):
    g = min(max(ganho, 0.0), 1.0); t = min(max(tom, 0.0), 1.0)
    a = Rede()
    a.fonte('in')
    a.r('in', 'n1', 10e3); a.c('n1', 'p3', 0.1e-6); a.r('p3', '0', 1e6); a.ampop('p3', 'b', 'b')
    a.c('b', 'n1g', 0.1e-6); a.r('n1g', 'p', 10e3); a.c('n1g', 'p', 68e-9)
    a.r('p', '0', 100e3 * g + 1.0); a.r('q0', '0', 100e3 * (1 - g) + 1.0)
    a.r('q0', 'q', 2e3); a.r('q', 'm', 15e3); a.c('q', 'm', 82e-9)
    a.r('m', 'o7', 422e3); a.c('m', 'o7', 390e-12); a.ampop_sat('p', 'm', 'o7')
    a.r('n1g', 'x16', 1.5e3); a.c('x16', '0', 1e-6); a.r('x16', '0', 15e3)   # R19 vai à massa virtual do somador
    a.saida('o7'); a.saida('b'); a.saida('x16')
    b = Rede()
    b.fonte('o7'); b.fonte('b'); b.fonte('x16')
    b.c('o7', 'd9', 1e-6); b.r('d9', 'd', 1e3); b.diodos('d', '0')
    b.c('d', 'e', 1e-6); b.r('e', 'sum', 47e3); b.c('e', 'j11', 2.2e-9); b.r('j11', 'f', 22e3)
    b.r('b', 'g', 5.1e3); b.c('b', 'g', 68e-9); b.r('g', '0', 1.5e3); b.c('g', 'h', 390e-9); b.r('h', '0', 1e3)
    b.r('g', 'f', 100e3 * g + 1.0); b.r('f', '0', 100e3 * (1 - g) + 1.0)
    b.r('f', 'sum', 27e3); b.c('f', 'j12', 27e-9); b.r('j12', 'sum', 12e3)
    b.r('x16', 'sum', 15e3)
    b.ampop('0', 'sum', 's'); b.r('sum', 's', 392e3); b.c('sum', 's', 820e-12)
    b.r('s', 'tm', 100e3); b.r('tm', 't', 100e3); b.r('s', 'rvb', 1.8e3)
    b.r('rvb', 'w', 10e3 * (1 - t) + 1.0); b.r('w', 'rvt', 10e3 * t + 1.0); b.r('rvt', 't', 4.7e3)
    b.c('w', 'tm', 3.9e-9); b.ampop('0', 'tm', 't')
    b.r('t', 'lv', 560.0); b.r('lv', '0', 10e3)   # o condensador de saída (4,7 µF) fica no passa-altos de 20 Hz do pedal
    b.saida('lv')
    return a, b
def transparente(x, sr, ganho, tom, os_=4, linha=3.3, adaa=False):
    import scipy.signal as ss
    a, b = transparente_redes(ganho, tom)
    xu = ss.resample_poly(x, os_, 1) if os_ > 1 else np.asarray(x, dtype=np.float64)
    T = 1.0 / (sr * os_)
    ya = corre(a, T, xu, sat=linha, adaa=adaa)
    y = corre(b, T, ya, 'germanio', adaa=2 if adaa else 0)[:, 0]
    return ss.resample_poly(y, 1, os_) if os_ > 1 else y
