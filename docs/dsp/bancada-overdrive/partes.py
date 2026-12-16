# Quanto vale cada parte: (a) o corte estático de hoje + o tom do circuito; (b) o corte como circuito + o tom de hoje.
import numpy as np, scipy.signal as ss, scipy.optimize as so, ref, proto, td
sr = 48000; g = np.load('sintetica.npy'); os_ = 8
def estatico(x, sr, drive, tom):
    # como o código de hoje: passa-altos 720 Hz, ganho R/4,7k, passa-baixo 1/(2 pi R C), díodos estáticos v + R i(v) = u, + limpo
    R = 51e3 + 500e3*(81.0**drive - 1)/80.0
    for fc in (15.6, 15.9):
        b, a = ss.bilinear([1.0, 0.0], [1.0, 2*np.pi*fc], sr); x = ss.lfilter(b, a, x)
    xu = ss.resample_poly(x, os_, 1); fs = sr*os_
    b, a = ss.bilinear([1.0, 0.0], [1.0, 2*np.pi*720.5], fs); hp = ss.lfilter(b, a, xu)
    b, a = ss.bilinear([1.0], [R*51e-12, 1.0], fs); u = ss.lfilter(b, a, hp*R/4.7e3)
    nvt = 1.752*0.02585; Is = 2.52e-9
    v = np.clip(u, -1, 1)*0.3
    for _ in range(60):
        e = np.exp(np.clip(v/nvt, -60, 60))
        f = v + R*Is*(e - 1/e) - u; df = 1 + R*Is*(e + 1/e)/nvt
        v = v - np.clip(f/df, -0.1, 0.1)
    y = xu + v
    b, a = proto.tom_coefs(tom, fs); y = ss.lfilter(b, a, y)
    return ss.resample_poly(y, 1, os_)
def esr(y, o):
    k = np.dot(y, o)/np.dot(y, y); return 10*np.log10(np.sum((k*y - o)**2)/np.sum(o**2))
for d in (0.25, 0.5, 1.0):
    o1, o2 = ref.tran(g, sr, d, 0.5)
    print(f'Drive {d*10:4.1f}: hoje {esr(td.od(g, sr, voz=3, drive=d*10), o2):6.1f} dB | corte estático (como hoje) + tom do circuito {esr(estatico(g, sr, d, 0.5), o2):6.1f} dB | tudo como circuito {esr(proto.pedal(g, sr, d, 0.5, 8), o2):6.1f} dB')
