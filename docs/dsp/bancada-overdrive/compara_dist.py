# As distorções do programa contra o ngspice: resposta de sinal pequeno (forma, em relação a 1 kHz),
# THD de um Lá e a guitarra sintética (erro depois de acertar volume e atraso).
import numpy as np, sys
import scipy.signal as ss
import td, ref_dist as R
MODOS = {'rato': 6, 'laranja': 7, 'setenta': 8, 'azul': 9, 'aberto': 10, 'discreto': 11, 'natural': 12, 'britanica': 13, 'metal': 14}
DIO = {'si': 0, 'ge': 1}
FS = [80, 150, 300, 600, 1000, 2000, 4000, 8000]
def forma(r, fs):
    i = list(fs).index(1000); return r - r[i]
def main(modos=MODOS):
    sr = 48000
    g = np.load('sintetica.npy')
    for m, v in modos.items():
        pior = 0
        for dr in (0, 5, 10):
            for tm in (0, 5, 10):
                kw = dict(volts=1.0)
                rp = forma(td.resposta(FS, sr, voz=v, drive=dr, tom=tm, q=2, **kw), FS)
                f, a = R.ac(m, dr/10, tm/10)
                ra = forma(np.interp(FS, f, a), FS)
                d = np.max(np.abs(rp - ra)); pior = max(pior, d)
                if d > 1.0: print(f'  {m} Drive {dr} Tom {tm}: ' + ' '.join(f'{x:+.1f}' for x in rp - ra))
        print(f'{m}: resposta (forma) pior diferença {pior:.2f} dB')
        for dr in (2.5, 5, 10):
            # guitarra a ~1 V de pico
            x = g / np.max(np.abs(g)) * 1.0
            y = td.od(x / td.VOLTS, sr, voz=v, drive=dr, tom=5, q=2, diodo=7)
            o = R.tran(x, sr, m, dr/10, 0.5)
            # o passa-altos de 20 Hz da saída do pedal (ver compara.py)
            o = ss.lfilter(*ss.butter(1, 20, 'hp', fs=sr), o)
            e, dl = td.esr(y[sr//2:], o[sr//2:])
            print(f'  guitarra Drive {dr}: erro {e:.1f} dB (atraso {dl:+.2f})')
if __name__ == '__main__':
    main({k: MODOS[k] for k in sys.argv[1:]} if len(sys.argv) > 1 else MODOS)
