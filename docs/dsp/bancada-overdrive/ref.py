# Circuito de referência (overdrive de médios clássico) no ngspice: resposta em frequência e transitório.
import subprocess, numpy as np, os, tempfile
BASE = r'''* Overdrive de medios classico: andar de corte + tom
.param rdrive={rdrive}
.param tone={tone}
.model D914 D(Is=2.52n Rs=0.568 N=1.752 Cjo=4p M=0.4 tt=20n)
.subckt opamp p n out
B1 0 x I = 53u*tanh((V(p)-V(n))*1m/53u)
Rx x 0 100meg
Cx x 0 53p
Dp x cp DCL
Dn cn x DCL
Vcp cp 0 3.5
Vcn cn 0 -3.5
E1 out 0 x 0 1
.model DCL D(Is=1e-12 N=0.05)
.ends
{fonte}
C1 in a1 0.02u
R1 a1 0 510k
E1 b1 0 a1 0 1
C2 b1 np {c2}
R2 np 0 10k
XU1 np nm o1 opamp
Rg nm ng 4.7k
Cg ng 0 0.047u
Rf o1 nm {{rdrive}}
Cf o1 nm 51p
{diodos}
Rs o1 na 1k
Cs na 0 {cs}
XU2 na nm2 o2 opamp
Rfb o2 nm2 1k
Rta na nw {{20k*tone + 1}}
Rtb nw nm2 {{20k*(1-tone) + 1}}
Rz nw nz 220
Cz nz 0 0.22u
.control
set noaskquit
{analise}
quit
.endc
.end
'''
def curvaA(t): return (81.0**t - 1.0)/80.0   # a do código: 10 % a meio
# O Apertado (variante nossa do mesmo circuito): acoplamento que corta os graves (180 Hz), menos ganho, tom mais aberto.
APERTADO = dict(c2=1.0/(2*np.pi*10e3*180.0), cs=0.1e-6, rf0=10e3, rfp=250e3)
def netlist(drive, tone, fonte, analise, diodos=True, taper=curvaA, c2=1e-6, cs=0.22e-6, rf0=51e3, rfp=500e3):
    rd = rf0 + rfp*taper(drive)
    return BASE.format(rdrive=rd, tone=tone, fonte=fonte, analise=analise, c2=c2, cs=cs,
                       diodos='D1 o1 nm D914\nD2 nm o1 D914' if diodos else '')
def corre(net, saida):
    with tempfile.NamedTemporaryFile('w', suffix='.cir', delete=False, dir='.') as f:
        f.write(net); nome = f.name
    r = subprocess.run(['ngspice','-b',nome], capture_output=True, text=True)
    os.unlink(nome)
    if not os.path.exists(saida): raise RuntimeError(r.stdout[-2000:] + r.stderr[-2000:])
    d = np.loadtxt(saida); os.unlink(saida); return d
def ac(drive, tone, taper=curvaA, **kw):
    d = corre(netlist(drive, tone, 'Vin in 0 dc 0 ac 1', 'ac dec 60 20 20k\nwrdata ac.txt vdb(o1) vdb(o2)', taper=taper, **kw), 'ac.txt')
    return d[:,0], d[:,1], d[:,3]      # f, corte (dB), corte+tom (dB)
def tran(x, sr, drive, tone, os_=8, taper=curvaA, **kw):
    # x em volts à taxa sr; devolve o1 e o2 à taxa sr (amostrado nos mesmos instantes)
    t = np.arange(len(x))/sr
    np.savetxt('in.txt', np.c_[t, x], fmt='%.9e')
    fonte = 'a1 %v([in]) fsrc\n.model fsrc filesource (file="in.txt" amploffset=[0] amplscale=[1] timeoffset=0 timescale=1 timerelative=false amplstep=false)'
    h = 1.0/(sr*os_)
    an = f'tran {h:.6e} {t[-1]:.6e} 0 {h:.6e}\nlinearize\nwrdata tr.txt v(o1) v(o2)'
    d = corre(netlist(drive, tone, fonte, an, taper=taper, **kw), 'tr.txt')
    tt = d[:,0]
    return np.interp(t, tt, d[:,1]), np.interp(t, tt, d[:,3])
if __name__ == '__main__':
    for dr in (0, 0.25, 0.5, 0.75, 1.0):
        f, a, b = ac(dr, 0.5)
        i = lambda hz: np.argmin(abs(f-hz))
        print(f'Drive {dr*10:4.1f}: corte 100 Hz {a[i(100)]:5.1f}  720 Hz {a[i(720)]:5.1f}  1 kHz {a[i(1000)]:5.1f}  3 kHz {a[i(3000)]:5.1f}  8 kHz {a[i(8000)]:5.1f} dB | com tom(5): 100 {b[i(100)]:5.1f}  720 {b[i(720)]:5.1f}  1k {b[i(1000)]:5.1f}  3k {b[i(3000)]:5.1f}  8k {b[i(8000)]:5.1f}')
    for tn in (0, 0.25, 0.5, 0.75, 1.0):
        f, a, b = ac(0.5, tn)
        i = lambda hz: np.argmin(abs(f-hz))
        print(f'Tom {tn*10:4.1f} (rel. ao corte): 300 Hz {b[i(300)]-a[i(300)]:5.1f}  720 {b[i(720)]-a[i(720)]:5.1f}  1.5k {b[i(1500)]-a[i(1500)]:5.1f}  3k {b[i(3000)]-a[i(3000)]:5.1f}  6k {b[i(6000)]-a[i(6000)]:5.1f}  10k {b[i(10000)]-a[i(10000)]:5.1f} dB')
