# As tabelas de referência dos testes (Testes/TesteOverdrive.h, parte da v0.88), tiradas do ngspice:
# o ganho de sinal pequeno de cada circuito (dB, volts por volt) e a distorção harmónica de um Lá.
# Imprime-as já em C++. Demora uns minutos.
import numpy as np, ref, ref_t, td
from concurrent.futures import ProcessPoolExecutor
sr = 48000
FS = (100, 300, 720, 1500, 3000, 6000)
PONTOS = ((0, 5), (5, 0), (5, 5), (5, 10), (10, 5))      # Drive, Tom
AMPS = (0.5, 0.125, 0.05)                                 # da escala toda (x 4,3611 V)
def resposta(v, dr, tn):
    if v == 2:
        f, a, o7, s = ref_t.ac(dr / 10, tn / 10, diodos=True)
    else:
        f, o1, a = ref.ac(dr / 10, tn / 10, **(ref.APERTADO if v == 5 else {}))
    return [float(np.interp(np.log(h), np.log(f), a)) for h in FS]
def thd(v, dr, amp):
    t = np.arange(sr) / sr
    x = amp * td.VOLTS * np.sin(2 * np.pi * 220 * t)
    y = ref_t.tran(x, sr, dr / 10, 0.5)[0] if v == 2 else ref.tran(x, sr, dr / 10, 0.5, **(ref.APERTADO if v == 5 else {}))[1]
    return float(td.thd(y[sr // 2:], 220, sr))
if __name__ == '__main__':
    import os; os.chdir(td.D)
    nomes = {3: 'OD::classico', 5: 'OD::apertado', 2: 'OD::transparente'}
    print('// frequências:', FS)
    for v in (3, 5, 2):
        for dr, tn in PONTOS:
            print(f'            {{ {nomes[v]}, {dr}.0f, {tn}.0f, {{ ' + ', '.join(f'{x:.2f}' for x in resposta(v, dr, tn)) + ' } },')
    for v in (3, 5, 2):
        for dr in (5, 10):
            print(f'            {{ {nomes[v]}, {dr}.0f, {{ ' + ', '.join(f'{thd(v, dr, a):.1f}' for a in AMPS) + ' } },')
