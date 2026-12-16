# O «Clássico» de hoje contra o circuito de referência (ngspice), com os mesmos sinais (1.0 = 1 V).
import numpy as np, ref, td
sr = 48000
lin = lambda t: t
fs = [100, 200, 400, 720, 1000, 1500, 2000, 3000, 5000, 8000]
print('A. Sinal pequeno, relativo a 1 kHz (dB). Drive 5.')
print('                         ' + ' '.join(f'{f:>6}' for f in fs))
for tom, tn in ((0, 0.0), (5, 0.5), (10, 1.0)):
    r = td.resposta(fs, voz=3, drive=5, tom=tom)
    f, a, b = ref.ac(0.5, tn)
    rr = np.interp(fs, f, b)
    print(f'Tonedraw  Tom {tom:2}: 1k={r[4]:5.1f}  ' + ' '.join(f'{v - r[4]:6.1f}' for v in r))
    print(f'Circuito  Tom {tom:2}: 1k={rr[4]:5.1f}  ' + ' '.join(f'{v - rr[4]:6.1f}' for v in rr))
print()
print('B. THD (dB) à saída do pedal, Drive 5, Tom 5: Tonedraw / circuito')
for hz in (110, 220, 1000, 3000):
    linha = f'{hz:5} Hz:'
    for amp in (0.5, 0.125, 0.05):
        t = np.arange(int(0.3*sr))/sr
        x = amp*np.sin(2*np.pi*hz*t)
        y = td.od(x, sr, voz=3, drive=5, volts=1.0)
        o1, o2 = ref.tran(x, sr, 0.5, 0.5)
        m = slice(len(x)//2, len(x))
        linha += f'   {amp:5.3f} V: {td.thd(y[m], hz, sr):6.1f} / {td.thd(o2[m], hz, sr):6.1f}'
    print(linha)
print()
print('C. Nível de saída (dB re 1 V pico) por nível de entrada, 1 kHz, Tom 5: Tonedraw (Nível 5) / circuito (sem volume)')
for dr, d in ((0, 0.0), (5, 0.5), (10, 1.0)):
    linha = f'Drive {dr:2}:'
    for amp in (0.5, 0.25, 0.125, 0.05, 0.0125, 0.003):
        t = np.arange(int(0.2*sr))/sr
        x = amp*np.sin(2*np.pi*1000*t)
        y = td.od(x, sr, voz=3, drive=dr, volts=1.0)
        o1, o2 = ref.tran(x, sr, d, 0.5)
        m = slice(len(x)//2, len(x))
        rms = lambda v: 20*np.log10(np.sqrt(np.mean(v[m]**2))*np.sqrt(2))
        linha += f'  {20*np.log10(amp):6.1f}: {rms(y):6.1f} / {rms(o2):6.1f}'
    print(linha)
print()
print('D. Guitarra sintética (6 s): erro entre o Tonedraw e o circuito depois de acertar o volume e o atraso (ESR, dB) e diferença por banda')
g = np.load('sintetica.npy')
import scipy.signal as ss
for dr, d in ((2.5, 0.25), (5, 0.5), (10, 1.0)):
    y = td.od(g, sr, voz=3, drive=dr, volts=1.0)
    o1, o2 = ref.tran(g, sr, d, 0.5)
    # o pedal tira a parte contínua com um passa-altos de 20 Hz, que o circuito de referência não tem:
    # a fase dele nos graves, sozinha, dava -20 dB de «erro». A referência passa pelo mesmo filtro.
    o2 = ss.lfilter(*ss.butter(1, 20, 'hp', fs=sr), o2)
    k = np.dot(y, o2)/np.dot(y, y)
    esr, atraso = td.esr(y, o2)
    f, P1 = ss.welch(y*k, sr, nperseg=8192); f, P2 = ss.welch(o2, sr, nperseg=8192)
    bandas = [(60, 150), (150, 400), (400, 1000), (1000, 2500), (2500, 5000), (5000, 10000)]
    dif = [10*np.log10(np.sum(P1[(f>=a)&(f<b)])/np.sum(P2[(f>=a)&(f<b)])) for a, b in bandas]
    print(f'Drive {dr:4}: ganho de acerto {20*np.log10(abs(k)):5.1f} dB, ESR {esr:5.1f} dB (atraso acertado: {atraso:+.2f} amostras); Tonedraw - circuito por banda: ' + '  '.join(f'{a}-{b}: {v:+.1f}' for (a, b), v in zip(bandas, dif)))
