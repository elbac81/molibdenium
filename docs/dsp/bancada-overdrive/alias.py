# Aliasing (dB): energia fora dos harmónicos de um seno, sobre a energia total (como o teste).
import numpy as np, td, sys
def alias(voz, q, hz=4567.0, nivel_=0.3, drive=10, sr=48000, **kw):
    n = sr; t = np.arange(n)/sr
    y = td.od(nivel_*np.sin(2*np.pi*hz*t), sr, voz=voz, drive=drive, q=q, **kw)[n//4:]
    w = np.hanning(len(y)); Y = np.abs(np.fft.rfft(y*w))**2; f = np.fft.rfftfreq(len(y), 1/sr)
    harm = np.zeros_like(Y, bool)
    for k in range(1, int(sr/2/hz)+1): harm |= np.abs(f - k*hz) < 30
    return 10*np.log10(Y[~harm & (f > 20)].sum()/Y.sum())
if __name__ == '__main__':
    for v in map(int, sys.argv[1:] or [6, 7, 8]):
        print(td.VOZES[v], ' '.join(f'{q}:{alias(v, q):.1f}' for q in (0, 2, 3, 4)))
