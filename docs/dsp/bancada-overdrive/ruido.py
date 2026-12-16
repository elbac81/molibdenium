# Quanto ruído cada voz levanta: a relação sinal/ruído à saída contra a da entrada.
# Entrada: a guitarra sintética (a tocar) e, à parte, ruído branco a -93 dBFS RMS (o piso medido com o humbucker).
import numpy as np, scipy.signal as ss, td, proto
sr = 48000; g = np.load('sintetica.npy')
rng = np.random.default_rng(1)
ruido = rng.standard_normal(sr*2); ruido *= 10**(-93/20)/np.sqrt(np.mean(ruido**2))
def pesoA(x):
    # ponderação A (IEC 61672), por filtro digital
    f1, f2, f3, f4 = 20.598997, 107.65265, 737.86223, 12194.217
    num = [(2*np.pi*f4)**2 * 10**(1.9997/20), 0, 0, 0, 0]
    den = np.polymul([1, 4*np.pi*f4, (2*np.pi*f4)**2], [1, 4*np.pi*f1, (2*np.pi*f1)**2])
    den = np.polymul(np.polymul(den, [1, 2*np.pi*f3]), [1, 2*np.pi*f2])
    b, a = ss.bilinear(num, den, sr); return ss.lfilter(b, a, x)
db = lambda x: 10*np.log10(np.mean(x**2) + 1e-30)
snr_in = db(pesoA(g)) - db(pesoA(ruido)[sr//2:])
print(f'Entrada: guitarra {db(g):.1f} dBFS RMS, ruído -93,0 dBFS; relação (A) {snr_in:.1f} dB')
print('Perda de relação sinal/ruído (dB, ponderação A) e nível do ruído à saída (dBFS, A), Tom 5, Nível 5:')
for v in range(5):
    linha = f'{td.VOZES[v]:>13}:'
    for dr in (2.5, 5, 7.5, 10):
        s = td.od(g, sr, voz=v, drive=dr); n = td.od(ruido, sr, voz=v, drive=dr)[sr//2:]
        linha += f'  Drive {dr:4}: {snr_in - (db(pesoA(s)) - db(pesoA(n))):5.1f} ({db(pesoA(n)):6.1f})'
    print(linha)
linha = '  Circuito ref:'
for dr in (2.5, 5, 7.5, 10):
    s = proto.pedal(g, sr, dr/10, 0.5, 8); n = proto.pedal(ruido, sr, dr/10, 0.5, 8)[sr//2:]
    linha += f'  Drive {dr:4}: {snr_in - (db(pesoA(s)) - db(pesoA(n))):5.1f} (  —   )'
print(linha)
# o mesmo com os díodos (Clássico) e a guitarra fraca (split: -15 dB) para ver o pior caso
print('Clássico por díodo, Drive 7.5:')
for dname, d in (('Silício', 0), ('Germânio', 1), ('LED', 2), ('Assimétrico', 3)):
    s = td.od(g, sr, voz=3, drive=7.5, diodo=d); n = td.od(ruido, sr, voz=3, drive=7.5, diodo=d)[sr//2:]
    print(f'  {dname:>12}: perda {snr_in - (db(pesoA(s)) - db(pesoA(n))):5.1f} dB')
