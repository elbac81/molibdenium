# Protótipo do «motor de circuito»: o andar de corte resolvido como circuito (o condensador dentro do
# laço, com os díodos) e o andar de tom com a equação do circuito. Para medir contra o ngspice.
import numpy as np, scipy.signal as ss
try:
    from numba import njit
except Exception:
    njit = lambda f: f
VT = 0.02585
@njit
def _corte(x, T, Rg, Cg, Rf, Cf, Is, nvt):
    # x: entrada (V) já à taxa alta. Ramo Rg+Cg (linear) e laço Rf || Cf || díodos (Newton), regra do trapézio.
    y = np.empty_like(x)
    vc = 0.0; ic_prev = 0.0     # condensador do ramo à massa
    v = 0.0; f_prev = 0.0       # tensão do laço e a derivada anterior (em amperes)
    kg = T / (2.0 * Cg); kf = T / (2.0 * Cf)
    for n in range(len(x)):
        # ramo Rg-Cg: i = (x - vc)/Rg ; vc' = i/Cg  (trapézio, linear: forma fechada)
        i = (x[n] - vc - kg * ic_prev) / (Rg + kg)
        vc = vc + kg * (i + ic_prev)
        ic_prev = i
        # laço: Cf v' = i - v/Rf - 2 Is sinh(v/nvt)
        a = v + kf * f_prev
        for it in range(50):
            e = np.exp(v / nvt); em = 1.0 / e
            idio = Is * (e - em)
            g = v - a - kf * (i - v / Rf - idio)
            dg = 1.0 + kf * (1.0 / Rf + Is * (e + em) / nvt)
            passo = g / dg
            if passo > 0.1: passo = 0.1          # amortecido: os díodos não deixam saltar
            if passo < -0.1: passo = -0.1
            v -= passo
            if abs(passo) < 1e-9: break
        e = np.exp(v / nvt)
        f_prev = i - v / Rf - Is * (e - 1.0 / e)
        y[n] = x[n] + v
    return y
def tom_coefs(t, sr, Rs=1e3, Cs=0.22e-6, Rz=220.0, Cz=0.22e-6, Rfb=1e3, Rpot=20e3):
    alfa = 1.0 - t
    Rp = Rpot * t * (1.0 - t)
    tz = Cz * (Rz + Rp)
    b = [0.0, tz + Rfb * (1.0 - alfa) * Cz, 1.0]                       # s^2, s^1, s^0
    a = [Rs * Cs * tz, Rs * Cs + tz + Rs * alfa * Cz, 1.0]
    return ss.bilinear(b, a, sr)
def pedal(x, sr, drive, tom, os_=8, taper=None, Is=2.52e-9, n=1.752):
    taper = taper or (lambda t: (81.0**t - 1.0) / 80.0)
    Rf = 51e3 + 500e3 * taper(drive)
    # acoplamentos de entrada (15,6 e 15,9 Hz)
    for fc in (1/(2*np.pi*0.02e-6*510e3), 1/(2*np.pi*1e-6*10e3)):
        b, a = ss.bilinear([1.0, 0.0], [1.0, 2*np.pi*fc], sr)
        x = ss.lfilter(b, a, x)
    xu = ss.resample_poly(x, os_, 1)
    y = _corte(xu.astype(np.float64), 1.0/(sr*os_), 4.7e3, 0.047e-6, Rf, 51e-12, Is, n*VT)
    b, a = tom_coefs(tom, sr*os_)
    y = ss.lfilter(b, a, y)
    return ss.resample_poly(y, 1, os_)
if __name__ == '__main__':
    import ref
    sr = 48000
    g = np.load('sintetica.npy')
    print('Protótipo contra o circuito (ngspice), guitarra sintética, Tom 5:')
    for d in (0.25, 0.5, 1.0):
        o1, o2 = ref.tran(g, sr, d, 0.5)
        for os_ in (4, 8):
            y = pedal(g, sr, d, 0.5, os_)
            k = np.dot(y, o2)/np.dot(y, y)
            esr = 10*np.log10(np.sum((k*y - o2)**2)/np.sum(o2**2))
            print(f'  Drive {d*10:4.1f}, {os_}x: ganho de acerto {20*np.log10(k):+5.2f} dB, erro (ESR) {esr:6.1f} dB')
