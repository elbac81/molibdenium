# v0.91: as tabelas do Nível das distorções e das linhas novas dos díodos (Pedais.cpp). Com o Nível a 5,
# a meio caminho entre a guitarra sintética e uma DI verdadeira (a do utilizador, fora do git; caminho no
# 1.º argumento; os modos a medir nos seguintes, de origem 6 7 8): o que falta em cada ponto é -(volume na sintética + volume na DI)/2. Correr com as
# linhas a zero.
import sys, numpy as np, scipy.io.wavfile as w
from concurrent.futures import ThreadPoolExecutor
import td
g = np.load(td.os.path.join(td.D, 'sintetica.npy')).astype(np.float64)
sr, d = w.read(sys.argv[1]); d = d / (2**31 if d.dtype == np.int32 else 32768.0 if d.dtype == np.int16 else 1.0)
d = (d if d.ndim == 1 else d[:, 0])[: 20 * sr]
def vol(x, **kw):
    y = td.od(x, **kw)
    return 20 * np.log10(np.std(y[4800:]) / np.std(x[4800:]))
def falta(**kw): return -(vol(g, **kw) + vol(d, **kw)) / 2
DR = (0, 2.5, 5, 7.5, 10)
VS = tuple(map(int, sys.argv[2:])) or (6, 7, 8)
def linha(f): return '{ ' + ', '.join(f'{x:.1f}f' for x in f) + ' }'
with ThreadPoolExecutor(8) as ex:
    tab = {(v, dio): [ex.submit(falta, voz=v, drive=dr, diodo=dio) for dr in DR] for v in (3, 4, 5) for dio in (4, 5, 6)} if VS == (6, 7, 8) else {}
    tab.update({(v, dio): [ex.submit(falta, voz=v, drive=dr, diodo=dio) for dr in DR] for v in VS for dio in range(7)})
    gr = {(v, gv, dr): ex.submit(falta, voz=v, drive=dr, graves=gv) for v in VS for gv in (0, 5, 10) for dr in (2.5, 7.5)}
    al = {(v, a, dr): ex.submit(falta, voz=v, drive=dr, alim=a) for v in VS for a in (0, 1) for dr in DR}
    for v, nome in ((3, 'Classico'), (4, 'Duro'), (5, 'Apertado')) if tab.get((3, 4)) else ():
        print(nome, 'díodos 4-6:', ', '.join(linha([f.result() for f in tab[v, dio]]) for dio in (4, 5, 6)))
    for v in VS:
        print(td.VOZES[v], '{', ',\n  '.join(linha([f.result() for f in tab[v, dio]]) for dio in range(7)), '}')
    for v in VS:
        print(f'gravesDb[{v}] = {{', linha([gr[v, 0, x].result() - gr[v, 5, x].result() for x in (2.5, 7.5)]), ',',
              linha([gr[v, 10, x].result() - gr[v, 5, x].result() for x in (2.5, 7.5)]), '}')
        print(f'alim18Db[{v}] =', linha([al[v, 1, x].result() - al[v, 0, x].result() for x in DR]))
