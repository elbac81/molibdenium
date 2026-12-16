import numpy as np, json, ref, td, proto, scipy.signal as ss
sr = 48000
fs = np.round(np.geomspace(60, 12000, 28)).astype(int)
out = {'f': fs.tolist()}
for tom, tn in ((0, 0.0), (5, 0.5), (10, 1.0)):
    r = td.resposta(fs, voz=3, drive=5, tom=tom)
    f, a, b = ref.ac(0.5, tn)
    c = np.interp(fs, f, b)
    i1k = np.argmin(abs(fs - 1000))
    # protótipo: resposta de sinal pequeno pelo mesmo método (seno pequeno)
    p = []
    n = sr//2; t = np.arange(n)/sr
    for fr in fs:
        y = proto.pedal(1e-4*np.sin(2*np.pi*fr*t), sr, 0.5, tn, 8)
        m = slice(n//2, n)
        p.append(20*np.log10(2*abs(np.mean(y[m]*np.exp(-2j*np.pi*fr*t[m])))/1e-4))
    p = np.array(p)
    out[f'hoje{tom}'] = np.round(r - r[i1k], 2).tolist()
    out[f'circ{tom}'] = np.round(c - c[i1k], 2).tolist()
    out[f'proto{tom}'] = np.round(p - p[i1k], 2).tolist()
json.dump(out, open('curvas.json', 'w'))
print(json.dumps(out)[:600])
print('max |proto - circ| Tom 5:', np.max(np.abs(np.array(out['proto5']) - np.array(out['circ5']))))
