# As tabelas do Nível dos modos de circuito (Pedais.cpp, Overdrive::process): com o Nível a 5, o volume
# da guitarra sintética fica +0,9 dB acima do som sem pedal. Correr com as tabelas a zero (ou somar ao que
# lá está): imprime o que falta em cada ponto.
import sys, numpy as np
from concurrent.futures import ThreadPoolExecutor
import td
g = np.load(td.os.path.join(td.D, 'sintetica.npy')).astype(np.float64)
def vol(**kw):
    y = td.od(g, **kw)
    return 20 * np.log10(np.std(y[4800:]) / np.std(g[4800:]))
DR = (0, 2.5, 5, 7.5, 10)
def linha(f): return '{ ' + ', '.join(f'{x:.1f}f' for x in f) + ' }'
if __name__ == '__main__':
    with ThreadPoolExecutor(8) as ex:
        tab = {}
        for v in (3, 5):
            for dio in range(4):
                tab[v, dio] = [ex.submit(vol, voz=v, drive=d, diodo=dio) for d in DR]
        tab[2, 0] = [ex.submit(vol, voz=2, drive=d) for d in DR]
        gr = {(v, gv, d): ex.submit(vol, voz=v, drive=d, graves=gv) for v in (2, 3, 5) for gv in (0, 5, 10) for d in (2.5, 7.5)}
        al = {(v, a, d): ex.submit(vol, voz=v, drive=d, alim=a) for v in (2, 3, 5) for a in (0, 1) for d in DR}
        for v, nome in ((3, 'compClassicoDb'), (5, 'compApertadoDb')):
            print(nome, '= {', ', '.join(linha([0.9 - f.result() for f in tab[v, dio]]) for dio in range(4)), '};')
        print('compTransparenteDb =', linha([0.9 - f.result() for f in tab[2, 0]]), ';')
        for v in (2, 3, 5):
            print(f'gravesDb[{v}] = {{', linha([-(gr[v, 0, d].result() - gr[v, 5, d].result()) for d in (2.5, 7.5)]), ',',
                  linha([-(gr[v, 10, d].result() - gr[v, 5, d].result()) for d in (2.5, 7.5)]), '}')
        for v in (2, 3, 5):
            print(f'alim18Db[{v}] =', linha([-(al[v, 1, d].result() - al[v, 0, d].result()) for d in DR]))
