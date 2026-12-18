# As distorções da v0.91 (Rato, Laranja, Setenta) no ngspice: os mesmos circuitos do
# fx::Overdrive::redesDistorcao, com um amp. op. a sério (largura de banda, velocidade máxima da saída
# e saída presa às linhas) e os díodos com o modelo do SPICE. Antes do circuito, o passa-altos de 70 Hz
# que o pedal põe à entrada das distorções. 1,0 = 1 V.
import numpy as np
from ref import corre, curvaA

AMP = r'''.subckt opamp{n} p n out
B1 0 x I = {i}*tanh((V(p)-V(n))*{gm}/{i})
Rx x 0 100meg
Cx x 0 53p
Dp x cp DCL
Dn cn x DCL
Vcp cp 0 {linha}
Vcn cn 0 -{linha}
E1 out 0 x 0 1
.model DCL D(Is=1e-12 N=0.05)
.ends
'''
DIODOS = {
    'si': '.model DA D(Is=2.52n N=1.752 Rs=0.568 Cjo=4p)\n.model DB D(Is=2.52n N=1.752 Rs=0.568 Cjo=4p)',
    'ge': '.model DA D(Is=1.5u N=1.6 Rs=1)\n.model DB D(Is=3u N=1.75 Rs=1)',
}

def amp(nome, lento, linha=3.4):
    gbw, sr = (1e6, 0.3e6) if lento else (3e6, 13e6)
    return AMP.format(n=nome, i=f'{sr*53e-12:.4e}', gm=f'{2*np.pi*gbw*53e-12:.4e}', linha=linha)

def netlist(modo, drive, tom, fonte, analise, onde='massa', lento=None, diodo='si', ligar_diodos=True):
    if lento is None: lento = modo in ('rato', 'setenta')
    dr, t = drive, tom
    laco = onde in ('laco', 'dois'); massa = onde in ('massa', 'dois')
    L = [f'* {modo}', amp('', lento), amp('r', False), DIODOS[diodo], fonte,
         # o passa-altos de 70 Hz do pedal (ideal)
         f'Chp in0 hp {1/(2*np.pi*70*10e3):.6e}', 'Rhp hp 0 10k', 'Ehp in 0 hp 0 1']
    d = lambda a, b, nome: f'D{nome}1 {a} {b} DA\nD{nome}2 {b} {a} DB' if ligar_diodos else ''
    if modo == 'rato':
        L += ['C1 in n1 22n', 'R1 n1 0 1meg', 'R2 n1 p 1k', 'C2 p 0 1n',
              'XU p nm o1 opamp', f'Rf o1 nm {100e3*curvaA(dr)+1:.6e}', 'Cf o1 nm 100p',
              'Rg1 nm x1 47', 'Cg1 x1 0 2.2u', 'Rg2 nm x2 560', 'Cg2 x2 0 4.7u',
              'C3 o1 q 4.7u', 'R3 q d 1k', 'R4 d f1 1.5k', f'Rfil f1 f {100e3*curvaA(1-t)+1:.6e}', 'C4 f 0 3.3n', 'R5 f 0 1meg']
        out = 'f'
    elif modo == 'laranja':
        L += ['C1 in n1 47n', 'R1 n1 0 470k', 'XB n1 bm b1 opampr', 'Rb b1 bm 47k', 'Cb b1 bm 250p', 'Rbg bm bg 4.7k', 'Cbg bg 0 0.47u',
              'C2 b1 p 47n', 'R2 p 0 100k',
              'XU p nm o1 opamp', f'Rf o1 nm {4.7e3+100e3*curvaA(dr):.6e}', 'Cf o1 nm 100p', 'Rg nm ng 4.7k', 'Cg ng 0 0.47u',
              'C3 o1 q 1u', 'R3 q d 2.2k', 'C4 d 0 10n', 'Rl d lp 6.8k', 'Cl lp 0 0.1u', 'Ch d hn 22n', 'Rh hn 0 6.8k',
              f'Rt1 lp w {20e3*t+1:.6e}', f'Rt2 w hn {20e3*(1-t)+1:.6e}', 'Rw w 0 1meg']
        out = 'w'
    else:
        rg = 4.7e3 + 500e3*curvaA(1-dr)
        L += ['C1 in p 10n', 'R1 p 0 1meg', 'XU p nm o1 opamp', 'Rf o1 nm 1meg', f'Rg nm ng {rg:.6e}', 'Cg ng 0 47n',
              'C3 o1 q 1u', 'R3 q d 10k', f'C4 d 0 {1e-9*10**((0.5-t)*2):.6e}', 'R4 d 0 10k']
        out = 'd'
    if laco: L.append(d('o1', 'nm', 'L'))
    if massa: L.append(d('d', '0', 'M'))
    L += ['.control', 'set noaskquit', analise.replace('OUT', out), 'quit', '.endc', '.end']
    return '\n'.join(L) + '\n'

def ac(modo, drive, tom, **kw):
    d = corre(netlist(modo, drive, tom, 'Vin in0 0 dc 0 ac 1', 'ac dec 60 20 20k\nwrdata ac.txt vdb(OUT)', **kw), 'ac.txt')
    return d[:, 0], d[:, 1]

def tran(x, sr, modo, drive, tom, os_=8, **kw):
    t = np.arange(len(x)) / sr
    np.savetxt('in.txt', np.c_[t, x], fmt='%.9e')
    fonte = 'a1 %v([in0]) fsrc\n.model fsrc filesource (file="in.txt" amploffset=[0] amplscale=[1] timeoffset=0 timescale=1 timerelative=false amplstep=false)'
    h = 1.0 / (sr * os_)
    an = f'tran {h:.6e} {t[-1]:.6e} 0 {h:.6e}\nlinearize\nwrdata tr.txt v(OUT)'
    d = corre(netlist(modo, drive, tom, fonte, an, **kw), 'tr.txt')
    return np.interp(t, d[:, 0], d[:, 1])
