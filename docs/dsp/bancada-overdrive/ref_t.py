# Circuito de referência do Transparente (limpo somado ao cortado, germânio à massa) no ngspice.
# Valores do esquema publicado em J. Chowdhury, arXiv 2009.02833, fig. 10 e 11. A massa do sinal é a
# referência de 4,5 V. Os díodos são os de germânio do código (Diodos::configura).
import subprocess, numpy as np, os, tempfile
BASE = r'''* Overdrive transparente: tampao, andar de ganho, corte a massa, somador e tom
.model DGE1 D(Is=1.5u N=1.6)
.model DGE2 D(Is=3u N=1.75)
.subckt opamp p n out params: linha=3.3
B1 0 x I = 689u*tanh((V(p)-V(n))*1m/689u)
Rx x 0 100meg
Cx x 0 53p
Dp x cp DCL
Dn cn x DCL
Vcp cp 0 {{linha}}
Vcn cn 0 {{-linha}}
E1 out 0 x 0 1
.model DCL D(Is=1e-12 N=0.05)
.ends
{fonte}
R1 in n1 10k
C1 n1 p3 0.1u
R2 p3 0 1meg
XU1A p3 b b opamp linha={linha}
C3 b n1g 0.1u
R6 n1g p 10k
C5 n1g p 68n
Rgat p 0 {gat}
Rgab q0 0 {gab}
R10 q0 q 2k
R11 q m 15k
C7 q m 82n
R12 m o7 422k
C8 m o7 390p
XU1B p m o7 opamp linha={linha}
R7 n1g x16 1.5k
C16 x16 0 1u
R19 x16 sum 15k
C9 o7 d9 1u
R13 d9 d 1k
{diodos}
C10 d e 1u
R16 e sum 47k
C11 e j11 2.2n
R15 j11 f 22k
R5 b g 5.1k
C4 b g 68n
R8 g 0 1.5k
C6 g h 390n
R9 h 0 1k
Rgbt g f {gat}
Rgbb f 0 {gab}
R17 f sum 27k
C12 f j12 27n
R18 j12 sum 12k
XU2A 0 sum s opamp linha=10
R20 sum s 392k
C13 sum s 820p
R22 s tm 100k
R24 tm t 100k
R21 s rvb 1.8k
Rtb rvb w {tb}
Rta w rvt {ta}
R23 rvt t 4.7k
C14 w tm 3.9n
XU2B 0 tm t opamp linha=10
C15 t o15 4.7u
R25 o15 lv 560
Rlv lv 0 10k
.control
set noaskquit
{analise}
quit
.endc
.end
'''
def netlist(ganho, tom, fonte, analise, diodos=True, linha=3.3):
    return BASE.format(gat=100e3*ganho + 1, gab=100e3*(1-ganho) + 1, tb=10e3*(1-tom) + 1, ta=10e3*tom + 1,
                       fonte=fonte, analise=analise, linha=linha,
                       diodos='D2 d 0 DGE1\nD3 0 d DGE2' if diodos else '')
def corre(net, saida):
    with tempfile.NamedTemporaryFile('w', suffix='.cir', delete=False, dir='.') as f:
        f.write(net); nome = f.name
    r = subprocess.run(['ngspice', '-b', nome], capture_output=True, text=True)
    os.unlink(nome)
    if not os.path.exists(saida): raise RuntimeError(r.stdout[-3000:] + r.stderr[-3000:])
    d = np.loadtxt(saida); os.unlink(saida); return d
def ac(ganho, tom, diodos=False):
    d = corre(netlist(ganho, tom, 'Vin in 0 dc 0 ac 1', 'ac dec 60 20 20k\nwrdata act.txt vdb(lv) vdb(o7) vdb(s)', diodos=diodos), 'act.txt')
    return d[:, 0], d[:, 1], d[:, 3], d[:, 5]      # f, saída (dB), andar de ganho, somador
def tran(x, sr, ganho, tom, os_=8, linha=3.3):
    t = np.arange(len(x)) / sr
    np.savetxt('in.txt', np.c_[t, x], fmt='%.9e')
    fonte = 'a1 %v([in]) fsrc\n.model fsrc filesource (file="in.txt" amploffset=[0] amplscale=[1] timeoffset=0 timescale=1 timerelative=false amplstep=false)'
    h = 1.0 / (sr * os_)
    an = f'tran {h:.6e} {t[-1]:.6e} 0 {h:.6e}\nlinearize\nwrdata trt.txt v(lv) v(o7) v(d)'
    d = corre(netlist(ganho, tom, fonte, an, linha=linha), 'trt.txt')
    tt = d[:, 0]
    return np.interp(t, tt, d[:, 1]), np.interp(t, tt, d[:, 3]), np.interp(t, tt, d[:, 5])
if __name__ == '__main__':
    for g in (0, 0.25, 0.5, 0.75, 1.0):
        f, a, o7, s = ac(g, 0.5)
        i = lambda hz: np.argmin(abs(f - hz))
        print(f'Ganho {g*10:4.1f} (sem díodos): saída 50 Hz {a[i(50)]:5.1f}  100 {a[i(100)]:5.1f}  200 {a[i(200)]:5.1f}  500 {a[i(500)]:5.1f}  1k {a[i(1000)]:5.1f}  3k {a[i(3000)]:5.1f}  8k {a[i(8000)]:5.1f} dB | andar de ganho a 1 kHz {o7[i(1000)]:5.1f} dB')
    for tn in (0, 0.5, 1.0):
        f, a, o7, s = ac(0.0, tn)
        i = lambda hz: np.argmin(abs(f - hz))
        print(f'Tom {tn*10:4.1f} (ganho 0): saída menos somador: 100 Hz {a[i(100)]-s[i(100)]:5.1f}  1k {a[i(1000)]-s[i(1000)]:5.1f}  5k {a[i(5000)]-s[i(5000)]:5.1f}  15k {a[i(15000)]-s[i(15000)]:5.1f} dB')
