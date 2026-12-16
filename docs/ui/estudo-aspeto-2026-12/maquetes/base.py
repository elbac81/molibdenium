# Maquetes das direções de redesign: a mesma estrutura do Palco (1600x940), um aspeto por direção.
import math, base64, re, os
AQUI = os.path.dirname(os.path.abspath(__file__))
# As letras vêm dos pacotes @fontsource (todas SIL OFL 1.1): correr `npm install` nesta pasta.
FS = os.environ.get('TONEDRAW_FONTES', AQUI + '/node_modules/@fontsource')

def fonte(pacote, familia, pesos, estilo='normal'):
    css = ''
    for p in pesos:
        f = f'{FS}/{pacote}/files/{pacote}-latin-{p}-{estilo}.woff2'
        b = base64.b64encode(open(f, 'rb').read()).decode()
        css += "@font-face{font-family:'%s';font-weight:%d;font-style:%s;src:url(data:font/woff2;base64,%s) format('woff2')}\n" % (familia, p, estilo, b)
    return css

LOGO = open(AQUI + '/../../../../distribuir/site/logo.svg').read()
def logo(cor, corte=None, w=150):
    s = LOGO.replace('#ECE8E0', cor).replace('<svg ', '<svg width="%d" ' % w, 1)
    s = re.sub(r'role="img" aria-label="[^"]*"', '', s)
    return s

# ---------- geometria ----------
def pol(cx, cy, r, a):   # a em graus, 0 = para cima, sentido dos ponteiros
    t = math.radians(a)
    return cx + r * math.sin(t), cy - r * math.cos(t)
def arco(cx, cy, r, a0, a1):
    x0, y0 = pol(cx, cy, r, a0); x1, y1 = pol(cx, cy, r, a1)
    g = 1 if abs(a1 - a0) > 180 else 0
    return 'M%.2f %.2f A%.2f %.2f 0 %d 1 %.2f %.2f' % (x0, y0, r, r, g, x1, y1)

def botao(estilo, v, d=52, txt=''):
    """Um potenciómetro em SVG. v de 0 a 1; d = diâmetro da caixa."""
    c = d / 2; a = -135 + 270 * v; o = []
    if estilo == 'arc':        # disco + arco de valor + ponteiro (plano)
        r = c - 3
        o.append('<path d="%s" style="fill:none;stroke:var(--trk);stroke-width:3;stroke-linecap:round"/>' % arco(c, c, r, -135, 135))
        if v > 0.005: o.append('<path d="%s" style="fill:none;stroke:var(--kac);stroke-width:3;stroke-linecap:round"/>' % arco(c, c, r, -135, a))
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" style="fill:var(--kdisc);stroke:var(--kborda);stroke-width:1"/>' % (c, c, r - 5))
        x0, y0 = pol(c, c, (r - 5) * .35, a); x1, y1 = pol(c, c, (r - 5) * .86, a)
        o.append('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" style="stroke:var(--kpont);stroke-width:2.4;stroke-linecap:round"/>' % (x0, y0, x1, y1))
    elif estilo == 'num':      # só arco, valor escrito dentro
        r = c - 3
        o.append('<path d="%s" style="fill:none;stroke:var(--trk);stroke-width:4;stroke-linecap:round"/>' % arco(c, c, r, -135, 135))
        if v > 0.005: o.append('<path d="%s" style="fill:none;stroke:var(--kac);stroke-width:4;stroke-linecap:round"/>' % arco(c, c, r, -135, a))
        x1, y1 = pol(c, c, r, a)
        o.append('<circle cx="%.2f" cy="%.2f" r="3.2" style="fill:var(--kpont)"/>' % (x1, y1))
        o.append('<text x="%.1f" y="%.1f" text-anchor="middle" class="kn">%s</text>' % (c, c + d * .085, txt))
    elif estilo == 'solid':    # anel grosso e número grande (palco)
        r = c - 5
        o.append('<path d="%s" style="fill:none;stroke:var(--trk);stroke-width:7"/>' % arco(c, c, r, -135, 135))
        if v > 0.005: o.append('<path d="%s" style="fill:none;stroke:var(--kac);stroke-width:7"/>' % arco(c, c, r, -135, a))
        o.append('<text x="%.1f" y="%.1f" text-anchor="middle" class="kn">%s</text>' % (c, c + d * .1, txt))
    elif estilo == 'hw':       # botão de hardware estilizado
        r = c - 7
        for i in range(11):
            t = -135 + 27 * i
            x0, y0 = pol(c, c, r + 3, t); x1, y1 = pol(c, c, r + (6.5 if i % 5 == 0 else 5), t)
            o.append('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" style="stroke:var(--ktick);stroke-width:%s;stroke-linecap:round"/>' % (x0, y0, x1, y1, '1.6' if i % 5 == 0 else '1'))
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="rgba(0,0,0,.45)"/>' % (c + .6, c + 2.2, r + .5))
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="url(#gk1)"/>' % (c, c, r))
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="url(#gk2)" stroke="rgba(255,255,255,.10)" stroke-width=".8"/>' % (c, c, r * .72))
        x0, y0 = pol(c, c, r * .18, a); x1, y1 = pol(c, c, r * .92, a)
        o.append('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" style="stroke:var(--kpont);stroke-width:2.6;stroke-linecap:round"/>' % (x0, y0, x1, y1))
    elif estilo == 'te':       # disco claro com sombra de degrau e ponteiro escuro
        r = c - 6
        o.append('<path d="%s" style="fill:none;stroke:var(--trk);stroke-width:2.5;stroke-linecap:round"/>' % arco(c, c, r + 3.5, -135, 135))
        if v > 0.005: o.append('<path d="%s" style="fill:none;stroke:var(--kac);stroke-width:2.5;stroke-linecap:round"/>' % arco(c, c, r + 3.5, -135, a))
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" style="fill:var(--ksombra)"/>' % (c, c + 2, r - 1))
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" style="fill:var(--kdisc);stroke:var(--kborda);stroke-width:1"/>' % (c, c, r - 1))
        x0, y0 = pol(c, c, (r - 1) * .30, a); x1, y1 = pol(c, c, (r - 1) * .84, a)
        o.append('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" style="stroke:var(--kpont);stroke-width:2.6;stroke-linecap:round"/>' % (x0, y0, x1, y1))
    elif estilo == 'line':     # desenho a traço: círculo, ponteiro e escala
        r = c - 8
        for i in range(11):
            t = -135 + 27 * i
            x0, y0 = pol(c, c, r + 3.5, t); x1, y1 = pol(c, c, r + (7 if i % 5 == 0 else 5.5), t)
            o.append('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" style="stroke:var(--ktick);stroke-width:1"/>' % (x0, y0, x1, y1))
        if v > 0.005: o.append('<path d="%s" style="fill:none;stroke:var(--kac);stroke-width:2.6;stroke-linecap:round"/>' % arco(c, c, r, -135, a))
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" style="fill:none;stroke:var(--kborda);stroke-width:1.2"/>' % (c, c, r))
        x0, y0 = pol(c, c, 0, a); x1, y1 = pol(c, c, r, a)
        o.append('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" style="stroke:var(--kpont);stroke-width:1.6;stroke-linecap:round"/>' % (c, c, x1, y1))
        o.append('<circle cx="%.1f" cy="%.1f" r="1.8" style="fill:var(--kpont)"/>' % (c, c))
    elif estilo == 'led':      # coroa de luzes à volta de uma tampa com marca
        r = c - 3.4; n = 15; ult = int(round(v * (n - 1)))
        for i in range(n):
            x, y = pol(c, c, r, -135 + 270.0 * i / (n - 1))
            o.append('<circle cx="%.2f" cy="%.2f" r="%.2f" style="fill:var(%s)"/>' % (x, y, max(1.6, d * .033), '--kac' if (v > 0.005 and i <= ult) else '--trk'))
        rc = r - max(7.0, d * .15)
        o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" style="fill:var(--kdisc);stroke:var(--kborda);stroke-width:1"/>' % (c, c, rc))
        x0, y0 = pol(c, c, rc * .42, a); x1, y1 = pol(c, c, rc * .84, a)
        o.append('<line x1="%.2f" y1="%.2f" x2="%.2f" y2="%.2f" style="stroke:var(--kpont);stroke-width:2.4;stroke-linecap:round"/>' % (x0, y0, x1, y1))
    return '<svg class="kb" width="%d" height="%d" viewBox="0 0 %d %d">%s</svg>' % (d, d, d, d, ''.join(o))

# ---------- ícones dos efeitos (traço, caixa 24x24) ----------
IC = {
 'COMPRESSOR': '<path d="M3 12h7M7 9l3 3-3 3M21 12h-7M17 9l-3 3 3 3"/><path d="M12 5v14" opacity=".45"/>',
 'OCTAVER':    '<path d="M3 8q2.25-6 4.5 0t4.5 0 4.5 0 4.5 0"/><path d="M3 17q4.5-8 9 0t9 0"/>',
 'OVERDRIVE':  '<path d="M2.5 12l3-6h4.5l4 12h4.5l3-6"/>',
 'BOOST':      '<path d="M12 18V5M7 10l5-5 5 5M6 20.5h12"/>',
 'EQ':         '<path d="M6 4v16M12 4v16M18 4v16" opacity=".5"/><circle cx="6" cy="9" r="2.2" class="ch"/><circle cx="12" cy="15" r="2.2" class="ch"/><circle cx="18" cy="7.5" r="2.2" class="ch"/>',
 'CHORUS':     '<path d="M3 9.5q3-6 6 0t6 0 6 0"/><path d="M3 16q3-6 6 0t6 0 6 0" opacity=".6"/>',
 'TREMOLO':    '<path d="M2.5 12l2-2 2 5 2-9 2 13 2-13 2 9 2-5 2 2 1 0"/>',
 'DELAY':      '<path d="M4.5 4.5v15M10 7v10M15 9.2v5.6M19.5 10.8v2.4"/>',
 'REVERB':     '<path d="M6.5 8.5a5 5 0 0 1 0 7M11 5.5a9.5 9.5 0 0 1 0 13M15.5 3a13.5 13.5 0 0 1 0 18"/><circle cx="3.6" cy="12" r="1.3" class="ch"/>',
}
def icone(nome, s=24):
    return '<svg class="ico" width="%d" height="%d" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round">%s</svg>' % (s, s, IC[nome])

# ---------- conteúdo (igual em todas as direções) ----------
PRESETS = ['Up and Down Arpeggio','Bass One Octave Down','Boost and Dark Delay','Bright Clean','Clean with Post EQ','Parallel Compressor','Classic Crunch','Dark Delay with Ducking','Fuzz with Octave','Lead with Delay','Lead with Auto Gate','Dirty Classic Octave','Octave Chords','Ambient Pad','Hall Pad for Hold','Square Synth']
SEL_PRESET = 6
AMP_KNOBS = [('Gate', .18, '-68.0'), ('Drive', .40, '4.00'), ('Bass', .50, '5.00'), ('Mid', .50, '5.00'), ('Treble', .50, '5.00'), ('Master', .72, '0.0')]
# nome, ligado, cor de origem do pedal, família (para as cores por categoria)
PEDAIS1 = [('COMPRESSOR', True, '#4a90d9', 'din'), ('OCTAVER', False, '#a46ad8', 'pitch'), ('OVERDRIVE', True, '#d9763a', 'drive'), ('BOOST', False, '#e0c13a', 'drive2')]
PEDAIS2 = [('EQ', False, '#aab0b8', 'eq'), ('CHORUS', True, '#3ac4c4', 'mod'), ('TREMOLO', False, '#d95d8a', 'mod2'), ('DELAY', True, '#9aa4b2', 'delay'), ('REVERB', True, '#5b7fe0', 'rev')]
SEL_PEDAL = 'DELAY'
GAV_KNOBS = [('Mix', .25, '25.0'), ('Feedback', .35, '35.0'), ('Time', .52, '380'), ('Tape', .35, '35.0'), ('Low cut', .30, '100'), ('High cut', .50, '4000'), ('Width', .50, '50.0'), ('Diffusion', 0, '0.0'), ('Ducking', 0, '0.0')]
MODOS = ['Free', '1/4', 'Dotted 1/8', '1/8', '1/8 triplet', '1/16']
PATCHES = ['Clean Chords', 'Crunch Riff', 'Lead Solo', 'Ambient Pad', '', '', '', '']
SEL_PATCH = 1
CABS = [('Clean', '2x12 Open back'), ('Crunch', '4x12 Closed'), ('Lead', '4x12 Dark')]
SEL_CAB = 1

PX = [333 + 150 * k for k in range(5)]
PY = [264, 402]; PW, PH = 121, 125

CSS_BASE = '''
*{box-sizing:border-box;margin:0;padding:0}
html,body{width:1600px;height:940px;overflow:hidden}
body{position:relative;font-size:13px;-webkit-font-smoothing:antialiased}
.z{position:absolute}
svg{display:block}
.tlogo{left:10px;top:10px;width:180px;height:70px}
.ttuner{left:197px;top:12px;width:989px;height:68px}
.tbpm{left:1196px;top:12px;width:154px;height:68px}
.tout{left:1362px;top:12px;width:214px;height:68px}
.lado{left:22px;top:90px;width:260px;height:838px}
.amp{left:295px;top:93px;width:1280px;height:157px}
.rl{left:294px;width:22px;height:125px;display:flex;align-items:center;justify-content:center}
.rl span{transform:rotate(-90deg);white-space:nowrap}
.ped{position:absolute;width:121px;height:125px}
.add{position:absolute;left:933px;top:264px;width:52px;height:125px;display:flex;align-items:center;justify-content:center}
.cab{left:1168px;top:265px;width:407px;height:260px}
.gav{left:290px;top:545px;width:1290px;height:197px}
.pat{left:290px;top:750px;width:1290px;height:122px}
.rod{left:290px;top:886px;width:1290px;height:42px;display:flex;align-items:center;gap:10px}
.kn{font-variant-numeric:tabular-nums}
'''

def pagina(titulo, css_fontes, css, corpo, defs=''):
    return '<!doctype html><html lang="pt"><head><meta charset="utf-8"><title>%s</title><style>%s%s%s</style></head><body><svg width="0" height="0" style="position:absolute"><defs>%s</defs></svg>%s</body></html>' % (titulo, css_fontes, CSS_BASE, css, defs, corpo)

# ---------- zonas genéricas (o aspeto vem do CSS de cada direção) ----------
def kbloco(estilo, nome, v, val, d, extra=''):
    dentro = val if estilo in ('num', 'solid') else ''
    return '<div class="kb-w %s">%s<span class="kl">%s</span><span class="kv">%s</span></div>' % (extra, botao(estilo, v, d, dentro), nome, val)

def topo(cor_logo, estilo_k, w_logo=150, sub='0.87 · guitar modeler'):
    return ('<div class="z tlogo box">%s<div class="ver">%s</div></div>' % (logo(cor_logo, w=w_logo), sub)
      + '<div class="z ttuner box"><span class="lab">Tuner</span><div class="tbar"><i class="tz"></i><i class="tc"></i></div><span class="tnote">–</span></div>'
      + '<div class="z tbpm box"><span class="lab">BPM</span><b class="bpm">120</b><span class="tap">Tap</span></div>'
      + '<div class="z tout box">%s<div class="outc"><div class="outl"><span class="lab">Output</span><b>0.0 dB</b></div><div class="meter"><i style="width:62%%"></i></div><div class="meter"><i style="width:58%%"></i></div></div></div>' % botao(estilo_k if estilo_k not in ('num', 'solid') else 'arc', .7, 46))

def lado():
    its = ''.join('<div class="it%s">%s</div>' % (' sel' if i == SEL_PRESET else '', p) for i, p in enumerate(PRESETS))
    return ('<div class="z lado box"><div class="tabs"><b class="on">Presets</b><b>NAM</b><b>IR</b><i class="recolhe">‹</i></div>'
            '<div class="busca">Search…</div><div class="cab-l">Factory</div><div class="lista">%s</div>'
            '<div class="lado-b"><div class="btn pri">+ Save</div><div class="btn ic">···</div></div></div>' % its)

def gaveta(estilo_k, d=64, titulo='Delay'):
    modos = ''.join('<b class="%s">%s</b>' % ('on' if i == 0 else '', m) for i, m in enumerate(MODOS))
    ks = ''.join(kbloco(estilo_k, n, v, val, d, 'zero' if v == 0 else '') for n, v, val in GAV_KNOBS)
    return ('<div class="z gav box"><div class="gh"><div class="gt"><h2>%s</h2><span class="on-pill"><i></i>On</span></div><div class="modos">%s</div></div><div class="gk">%s</div></div>' % (titulo, modos, ks))

def patches():
    s = ''
    for i, p in enumerate(PATCHES):
        cl = 'slot' + (' sel' if i == SEL_PATCH else '') + ('' if p else ' vazio')
        s += '<div class="%s"><i>%d</i><b>%s</b></div>' % (cl, i + 1, p or 'empty')
    return '<div class="z pat box">%s<div class="slot save"><b>+ Save</b></div></div>' % s

def rodape():
    return ('<div class="z rod"><span class="lab">Input</span><div class="meter w"><i style="width:44%"></i></div><span class="lab">CPU 4%</span><div class="meter w2"><i style="width:9%"></i></div><div class="esp"></div>'
            '<div class="looper"><i class="play"></i><b>Looper</b><div class="lt"></div><span class="kn">0:00</span></div>'
            '<div class="btn">Combo</div><div class="btn">Live mode</div><div class="btn rec"><i></i>Record DI</div><div class="btn">Options</div></div>')

def filas(pedal_fn, add_html='+', cor_fn=None):
    cf = cor_fn or (lambda p: p[2])
    o = '<div class="z rl r1" style="top:%dpx"><span>In front</span></div><div class="z rl r2" style="top:%dpx"><span>In the loop</span></div>' % (PY[0], PY[1])
    for k, p in enumerate(PEDAIS1):
        o += '<div class="ped %s %s" style="left:%dpx;top:%dpx;--pc:%s">%s</div>' % ('on' if p[1] else 'off', 'sel' if p[0] == SEL_PEDAL else '', PX[k], PY[0], cf(p), pedal_fn(*p))
    o += '<div class="add">%s</div>' % add_html
    for k, p in enumerate(PEDAIS2):
        o += '<div class="ped %s %s" style="left:%dpx;top:%dpx;--pc:%s">%s</div>' % ('on' if p[1] else 'off', 'sel' if p[0] == SEL_PEDAL else '', PX[k], PY[1], cf(p), pedal_fn(*p))
    return o

def escreve(nome, html):
    open(AQUI + '/' + nome + '.html', 'w').write(html)
    print(nome, len(html) // 1024, 'KB')
