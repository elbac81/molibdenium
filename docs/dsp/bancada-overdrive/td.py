# O Overdrive do Tonedraw (o código a sério, pela bancada_od) a partir do Python.
import subprocess, numpy as np, os, re, threading
D = os.path.dirname(os.path.abspath(__file__))
VOZES = ['Suave', 'Médios', 'Transparente', 'Clássico', 'Corte duro', 'Apertado', 'Rato', 'Laranja', 'Setenta', 'Azul', 'Aberto', 'Discreto', 'Natural', 'Britânica', 'Metal']
VOLTS = 4.3611   # os volts da escala toda numa placa de 12 dBu (fx::Overdrive::voltsOrigem)
def od(x, sr=48000, voz=3, drive=5, tom=5, nivel=5, graves=5, q=2, diodo=0, medios=5, mediosHz=800, mistura=1.0, aperto=720, alim=0, volts=VOLTS, corte=12000, brilho=5, serie=0, onde=0, amp=0, lows=1, tipotom=0, tomgraves=5, ganho=1, limpo=0):
    k = f'{os.getpid()}_{threading.get_ident()}'   # um par de ficheiros por processo e por thread
    a, b = os.path.join(D, f'_e{k}.f32'), os.path.join(D, f'_s{k}.f32')
    np.asarray(x, dtype=np.float32).tofile(a)
    r = subprocess.run([os.path.join(D, 'bancada_od'), a, b, str(sr), str(voz), str(drive), str(tom), str(nivel), str(graves), str(q), str(diodo), str(medios), str(mediosHz), str(mistura), str(aperto), str(alim), str(volts), str(corte), str(brilho), str(serie), str(onde), str(amp), str(lows), str(tipotom), str(tomgraves), str(ganho), str(limpo)], capture_output=True, text=True)
    if r.returncode: raise RuntimeError(r.stdout + r.stderr)
    lat = int(re.search(r'latencia (\d+)', r.stdout).group(1))
    y = np.fromfile(b, dtype=np.float32).astype(np.float64)
    os.unlink(a); os.unlink(b)
    return np.r_[y[lat:], np.zeros(lat)]
def resposta(fs, sr=48000, amp=1e-4, **kw):
    # resposta de sinal pequeno (dB) nas frequências fs: um seno de cada vez, amplitude 'amp'
    out = []
    n = sr // 2
    t = np.arange(n) / sr
    for f in fs:
        y = od(amp * np.sin(2*np.pi*f*t), sr, **kw)
        m = slice(n//2, n)
        c = 2*np.abs(np.mean(y[m]*np.exp(-2j*np.pi*f*t[m])))
        out.append(20*np.log10(c/amp + 1e-30))
    return np.array(out)
def thd(y, hz, sr):
    n = len(y); t = np.arange(n)/sr; w = np.hanning(n)
    e = lambda f: abs(np.sum(y*w*np.exp(-2j*np.pi*f*t)))**2
    return 10*np.log10(sum(e(k*hz) for k in range(2, 21) if k*hz < 0.45*sr)/e(hz))
def esr(y, o, alinhar=True):
    # O erro (dB) entre o pedal (y) e a referência (o) depois de acertar o volume e, com alinhar, o
    # atraso que sobra (frações de amostra: a sobreamostragem e a média por antiderivada atrasam o
    # pedal menos de uma amostra, e isso sozinho dava -20 dB de «erro»). Devolve (erro, atraso).
    def erro(a):
        k = np.dot(a, o)/np.dot(a, a); return 10*np.log10(np.sum((k*a - o)**2)/np.sum(o**2))
    if not alinhar: return erro(y), 0.0
    Y = np.fft.rfft(y); w = 2*np.pi*np.fft.rfftfreq(len(y))
    desl = lambda d: np.fft.irfft(Y*np.exp(1j*w*d), len(y))      # adianta d amostras
    ds = np.arange(-2.0, 2.001, 0.05)
    es = [erro(desl(d)) for d in ds]
    i = int(np.argmin(es)); return es[i], ds[i]
if __name__ == '__main__':
    fs = [50, 100, 200, 400, 720, 1000, 2000, 3000, 5000, 8000]
    print('Sinal pequeno (ganho em dB, Tom 5, Nível 5):   ' + '  '.join(f'{f:>5}' for f in fs))
    for v in range(len(VOZES)):
        for dr in (0, 5, 10):
            r = resposta(fs, voz=v, drive=dr)
            print(f'{VOZES[v]:>13} Drive {dr:2}: ' + '  '.join(f'{a:5.1f}' for a in r))
