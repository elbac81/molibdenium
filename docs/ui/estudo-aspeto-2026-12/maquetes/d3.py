# D3 «Bancada»: hardware estilizado (a escola dos plugins de marca). Amp com painel, pedais vistos de cima.
from base import *
F = fonte('barlow-condensed', 'BarlowC', [500, 600, 700]) + fonte('barlow', 'Barlow', [400, 500, 600])
RUIDO = "url(\"data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='160' height='160'><filter id='n'><feTurbulence type='fractalNoise' baseFrequency='.9' numOctaves='2' stitchTiles='stitch'/><feColorMatrix values='0 0 0 0 1  0 0 0 0 1  0 0 0 0 1  0 0 0 .5 0'/></filter><rect width='160' height='160' filter='url(%23n)'/></svg>\")"
DEFS = ('<radialGradient id="gk1" cx="38%" cy="30%" r="80%"><stop offset="0" stop-color="#4a4a4a"/><stop offset=".55" stop-color="#1c1c1c"/><stop offset="1" stop-color="#050505"/></radialGradient>'
        '<linearGradient id="gk2" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#353535"/><stop offset="1" stop-color="#121212"/></linearGradient>')
CSS = '''
:root{--tx:#ece5d6;--tx2:#bdb5a4;--mu:#968e7f;--ac:#f3ead6;--ok:#57d38c;--rec:#ff4a3d;--ln:#34302a;--marfim:#e9e0cb;
 --trk:#34302a;--kac:#f3ead6;--kdisc:#1c1c1c;--kborda:#000;--kpont:#f3ead6;--ktick:#8a8172}
body{background:radial-gradient(1200px 640px at 58% 28%,#2d261e,#17130f 62%,#0e0c0a);color:var(--tx);font-family:Barlow,sans-serif;font-weight:500;font-size:13px}
body:after{content:"";position:absolute;inset:0;background:RUIDO;opacity:.07;pointer-events:none;mix-blend-mode:overlay}
.box{background:linear-gradient(180deg,#24211d,#1a1815);border:1px solid #050505;border-radius:7px;box-shadow:0 14px 26px rgba(0,0,0,.5),inset 0 1px 0 rgba(255,255,255,.07)}
.lab{font:600 12px BarlowC;letter-spacing:.14em;text-transform:uppercase;color:var(--mu)}
.btn{height:36px;padding:0 16px;display:flex;align-items:center;gap:8px;border:1px solid #050505;border-radius:5px;background:linear-gradient(180deg,#34302b,#211e1a);box-shadow:inset 0 1px 0 rgba(255,255,255,.10),0 3px 6px rgba(0,0,0,.4);font:600 14px BarlowC;letter-spacing:.08em;text-transform:uppercase}
.btn.pri{background:linear-gradient(180deg,#f3ead6,#d5cab0);color:#1a1712;flex:1;justify-content:center}
.btn.rec i{width:9px;height:9px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#ff9a8f,#e02a1c);box-shadow:0 0 8px #ff4a3d}
.tlogo{display:flex;flex-direction:column;justify-content:center;padding:0 14px;gap:6px;border:none;background:none;box-shadow:none}
.ver{font:500 12px BarlowC;color:var(--mu);letter-spacing:.1em;text-transform:uppercase}
.ttuner{display:flex;align-items:center;gap:18px;padding:0 22px}
.tbar{flex:1;height:10px;border-radius:2px;background:#0a0908;position:relative;box-shadow:inset 0 1px 3px #000}
.tz{position:absolute;left:44%;width:12%;top:0;bottom:0;background:#1f5a3a}
.tc{position:absolute;left:50%;top:-6px;bottom:-6px;width:2px;background:var(--marfim)}
.tnote{font:600 22px BarlowC;color:var(--mu);width:24px;text-align:center}
.tbpm{display:flex;align-items:center;gap:10px;padding:0 16px}
.bpm{font:700 26px BarlowC;flex:1;color:#ff5a4d;text-shadow:0 0 10px rgba(255,74,61,.6);background:#0a0706;border-radius:3px;padding:2px 8px;text-align:center;box-shadow:inset 0 1px 4px #000}
.tap{font:600 12px BarlowC;letter-spacing:.14em;text-transform:uppercase;color:var(--tx2)}
.tout{display:flex;align-items:center;gap:10px;padding:0 14px}
.outc{flex:1;display:flex;flex-direction:column;gap:5px}
.outl{display:flex;justify-content:space-between;align-items:baseline}
.outl b{font:600 15px BarlowC}
.meter{height:6px;border-radius:1px;background:#0a0908;overflow:hidden;box-shadow:inset 0 1px 2px #000}
.meter i{display:block;height:100%;background:linear-gradient(90deg,#57d38c 78%,#e7c64a 92%)}
.lado{padding:10px 10px 12px;display:flex;flex-direction:column}
.tabs{display:flex;align-items:center;gap:4px}
.tabs b{flex:1;text-align:center;font:600 13px BarlowC;letter-spacing:.14em;text-transform:uppercase;padding:8px 0;color:var(--mu);border-radius:4px;background:#141210;box-shadow:inset 0 1px 3px #000}
.tabs b.on{color:#1a1712;background:linear-gradient(180deg,#f3ead6,#d5cab0);box-shadow:none}
.recolhe{font-style:normal;color:var(--mu);font-size:18px;padding:0 6px}
.busca{margin-top:10px;height:34px;border-radius:4px;padding:0 12px;display:flex;align-items:center;color:var(--mu);font-size:14px;background:#0e0c0b;box-shadow:inset 0 1px 4px #000}
.cab-l{margin:16px 10px 6px;font:600 12px BarlowC;letter-spacing:.14em;text-transform:uppercase;color:var(--mu)}
.lista{flex:1}
.it{height:34px;display:flex;align-items:center;padding:0 10px;border-radius:4px;font-size:15px}
.it.sel{background:linear-gradient(180deg,#f3ead6,#d9ceb4);color:#1a1712;font-weight:600}
.lado-b{display:flex;gap:8px}
.btn.ic{width:40px;padding:0;justify-content:center}
/* o amp: tolex à volta, painel marfim */
.amp{background:linear-gradient(180deg,#1b1917,#0e0d0c);border-radius:10px;padding:12px;border:1px solid #000;box-shadow:0 18px 30px rgba(0,0,0,.6),inset 0 1px 0 rgba(255,255,255,.08)}
.amp:before{content:"";position:absolute;inset:5px;border:1.5px solid rgba(233,224,203,.28);border-radius:7px;pointer-events:none}
.face{position:absolute;inset:14px;border-radius:4px;background:linear-gradient(180deg,#f1e9d6,#e3d9c1 55%,#d2c7ac);box-shadow:inset 0 1px 0 #fff,inset 0 -2px 4px rgba(0,0,0,.25),0 2px 5px rgba(0,0,0,.6);display:flex;align-items:center;padding:0 24px;gap:22px;color:#1c1913;--ktick:#2b2720;--kpont:#f3ead6}
.joia{width:22px;height:22px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#ffb3a8,#e2281a 55%,#7a0d06);box-shadow:0 0 14px rgba(255,60,40,.75),0 0 0 3px #b9ae93,0 0 0 4px #5d5645}
.canais{display:flex;flex-direction:column;gap:5px;width:104px}
.canais b{display:flex;align-items:center;gap:8px;font:700 14px BarlowC;letter-spacing:.14em;text-transform:uppercase;color:#6d6656}
.canais b i{width:26px;height:14px;border-radius:2px;background:linear-gradient(180deg,#2a2a2a,#0c0c0c);box-shadow:0 1px 2px rgba(0,0,0,.6),inset 0 1px 0 rgba(255,255,255,.2)}
.canais b.on{color:#1c1913}
.canais b.on i{background:linear-gradient(180deg,#ff6a5c,#c21c10);box-shadow:0 0 8px rgba(255,60,40,.7)}
.placa{flex:1;height:92px;border-radius:3px;background:linear-gradient(180deg,#141312,#0a0908);box-shadow:inset 0 2px 6px #000,0 1px 0 rgba(255,255,255,.6);display:flex;align-items:center;padding:0 20px;gap:10px;color:var(--marfim)}
.placa div{flex:1}
.placa small{display:block;font:600 12px BarlowC;letter-spacing:.2em;text-transform:uppercase;color:#968e7f;margin-bottom:2px}
.placa strong{font:700 32px BarlowC;letter-spacing:.06em;text-transform:uppercase}
.placa em{font-style:normal;display:block;font:500 13px BarlowC;letter-spacing:.1em;text-transform:uppercase;color:#968e7f}
.nav{width:30px;height:30px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#fff,#b9b9b9 45%,#6a6a6a);box-shadow:0 2px 4px #000;display:flex;align-items:center;justify-content:center;color:#222;font-size:15px;font-weight:700}
.aks{display:flex;gap:10px;align-items:flex-end}
.kb-w{display:flex;flex-direction:column;align-items:center;gap:1px}
.kl{font:700 13px BarlowC;letter-spacing:.14em;text-transform:uppercase}
.kv{font:600 13px BarlowC;opacity:.7}
.rl span{font:600 12px BarlowC;letter-spacing:.16em;text-transform:uppercase;color:var(--mu)}
/* pedais vistos de cima */
.ped{border-radius:10px;background:linear-gradient(165deg,color-mix(in srgb,var(--pc) 82%,#fff),var(--pc) 45%,color-mix(in srgb,var(--pc) 62%,#000));border:1px solid rgba(0,0,0,.75);box-shadow:0 12px 16px rgba(0,0,0,.55),inset 0 1px 0 rgba(255,255,255,.45),inset 0 -3px 5px rgba(0,0,0,.3);display:flex;flex-direction:column;align-items:center;padding-top:10px}
.pk{display:flex;gap:14px}
.pk i{width:17px;height:17px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#555,#0a0a0a);box-shadow:0 2px 2px rgba(0,0,0,.5);position:relative}
.pk i:after{content:"";position:absolute;left:7.5px;top:2px;width:2px;height:6px;background:#f3ead6;border-radius:1px;transform-origin:1px 6.5px;transform:rotate(var(--r))}
.ped .nm{margin-top:9px;font:700 14px BarlowC;letter-spacing:.1em;color:#141210;background:rgba(243,234,214,.88);padding:1px 8px;border-radius:2px}
.ped .led{margin-top:8px;width:8px;height:8px;border-radius:50%;background:#3a0e0a;box-shadow:inset 0 1px 1px rgba(0,0,0,.6)}
.ped .fs{margin-top:7px;width:30px;height:30px;border-radius:50%;background:radial-gradient(circle at 35% 28%,#fff,#c4c4c4 40%,#6c6c6c 78%,#3a3a3a);box-shadow:0 3px 4px rgba(0,0,0,.55),0 0 0 3px rgba(0,0,0,.22)}
.ped.off{filter:saturate(.22) brightness(.62)}
.ped.on .led{background:radial-gradient(circle at 35% 30%,#ffd0c8,#ff3b2c);box-shadow:0 0 10px 2px rgba(255,70,50,.85)}
.ped.sel{outline:2px solid var(--marfim);outline-offset:3px}
.add{border:1.5px dashed #5d5645;border-radius:10px;color:var(--mu);font-size:22px}
/* coluna */
.cab{background:linear-gradient(180deg,#1b1917,#0e0d0c);border-radius:10px;padding:12px 14px 12px;display:flex;flex-direction:column;gap:9px;border:1px solid #000}
.cabh{display:flex;align-items:center;justify-content:space-between}
.cabh b{font:700 15px BarlowC;letter-spacing:.2em;text-transform:uppercase}
.cabh span{display:flex;align-items:center;gap:7px;font:600 12px BarlowC;color:var(--tx2);letter-spacing:.14em}
.cabh span i{width:10px;height:10px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#ffb3a8,#e2281a);box-shadow:0 0 10px rgba(255,60,40,.8)}
.cgs{flex:1;display:flex;gap:8px}
.cg{flex:1;border-radius:5px;border:1px solid #000;padding:6px;display:flex;flex-direction:column;gap:5px;background:#131110;box-shadow:inset 0 1px 0 rgba(255,255,255,.08)}
.grelha{flex:1;border-radius:3px;position:relative;overflow:hidden;background:repeating-linear-gradient(45deg,rgba(0,0,0,.55) 0 2px,transparent 2px 4px),repeating-linear-gradient(-45deg,rgba(0,0,0,.55) 0 2px,transparent 2px 4px),linear-gradient(180deg,#6b5a3f,#4a3d2a);box-shadow:inset 0 0 0 1.5px rgba(233,224,203,.45),inset 0 3px 8px rgba(0,0,0,.6)}
.grelha svg{position:absolute;inset:0;margin:auto;color:rgba(0,0,0,.38)}
.cg small{font:700 12px BarlowC;letter-spacing:.16em;text-transform:uppercase;color:var(--mu);text-align:center}
.cg b{font:600 13px BarlowC;letter-spacing:.04em;text-align:center;background:linear-gradient(180deg,#d9cfb6,#b8ad92);color:#1c1913;border-radius:2px;padding:2px 0}
.cg:not(.on){filter:saturate(.3) brightness(.62)}
.cg.on{box-shadow:0 0 0 1.5px var(--marfim)}
.cg.on small{color:var(--tx)}
.cabb{display:flex;gap:8px}
.cabb .btn{flex:1;justify-content:center;height:30px;font-size:13px;padding:0}
.cabb .btn.on{background:linear-gradient(180deg,#f3ead6,#d5cab0);color:#1a1712}
/* gaveta: o pedal escolhido, grande */
.gav{background:linear-gradient(170deg,#b9c2cf,#98a2b0 45%,#737c89);border-radius:10px;border:1px solid #000;box-shadow:0 18px 28px rgba(0,0,0,.6),inset 0 1px 0 rgba(255,255,255,.6),inset 0 -4px 8px rgba(0,0,0,.3);display:flex;padding:0 30px;align-items:center;gap:30px;color:#14171b;--ktick:#22262c;--kpont:#f3ead6}
.gh{width:250px;display:flex;flex-direction:column;gap:12px}
.gt{display:flex;align-items:center;gap:12px}
.gt h2{font:700 34px BarlowC;letter-spacing:.08em;text-transform:uppercase}
.on-pill{display:flex;align-items:center;gap:7px;font:700 13px BarlowC;letter-spacing:.14em;text-transform:uppercase;color:#f3ead6;background:#14171b;border-radius:3px;padding:3px 10px}
.on-pill i{width:9px;height:9px;border-radius:50%;background:radial-gradient(circle at 35% 30%,#ffd0c8,#ff3b2c);box-shadow:0 0 8px rgba(255,70,50,.9)}
.modos{display:grid;grid-template-columns:1fr 1fr;gap:3px;background:#14171b;padding:4px;border-radius:4px;box-shadow:inset 0 2px 5px #000}
.modos b{height:28px;display:flex;align-items:center;justify-content:center;border-radius:2px;font:600 14px BarlowC;letter-spacing:.08em;text-transform:uppercase;color:#8d96a3}
.modos b.on{background:linear-gradient(180deg,#f3ead6,#d5cab0);color:#14171b}
.gk{flex:1;display:flex;justify-content:space-between;border-left:1.5px solid rgba(20,23,27,.35);padding-left:30px}
.gk .kl{font-size:14px}
.pat{display:flex;gap:8px;padding:12px}
.slot{flex:1;border-radius:4px;padding:9px 12px;display:flex;flex-direction:column;justify-content:space-between;background:#0c0b0a;box-shadow:inset 0 2px 5px #000,0 1px 0 rgba(255,255,255,.06)}
.slot i{font:600 13px BarlowC;color:var(--mu);font-style:normal;letter-spacing:.1em}
.slot b{font:600 17px BarlowC;letter-spacing:.06em;text-transform:uppercase}
.slot.vazio b{color:#5d5645}
.slot.sel{background:linear-gradient(180deg,#f3ead6,#d5cab0);color:#1a1712;box-shadow:0 0 16px rgba(243,234,214,.25)}
.slot.sel i{color:#6d6656}
.slot.save{flex:.8;align-items:center;justify-content:center;background:none;box-shadow:none;border:1.5px dashed #5d5645}
.slot.save b{color:var(--tx2)}
.meter.w{width:150px}.meter.w2{width:80px}.meter.w2 i{background:var(--tx2)}
.esp{flex:1}
.looper{width:300px;height:36px;border:1px solid #050505;border-radius:5px;background:#0c0b0a;box-shadow:inset 0 2px 5px #000;display:flex;align-items:center;gap:10px;padding:0 12px 0 8px}
.looper .play{width:22px;height:22px;border-radius:50%;background:radial-gradient(circle at 35% 28%,#fff,#c4c4c4 40%,#6c6c6c);position:relative}
.looper .play:after{content:"";position:absolute;left:8px;top:6.5px;border-left:7px solid #222;border-top:4.5px solid transparent;border-bottom:4.5px solid transparent}
.looper b{font:600 14px BarlowC;letter-spacing:.14em;text-transform:uppercase}
.lt{flex:1;height:3px;background:#2a2622}
.looper span{font:600 14px BarlowC;color:var(--tx2)}
'''.replace('RUIDO', RUIDO)
import random
random.seed(7)
def pedal(nome, ligado, cor, fam):
    ks = ''.join('<i style="--r:%ddeg"></i>' % random.randint(-120, 120) for _ in range(3 if len(nome) > 6 else 2))
    return '<div class="pk">%s</div><span class="nm">%s</span><i class="led"></i><i class="fs"></i>' % (ks, nome)
def amp():
    can = ''.join('<b class="%s"><i></i>%s</b>' % ('on' if c == 'Crunch' else '', c) for c in ('Clean', 'Crunch', 'Lead'))
    ks = ''
    for n, v, val in AMP_KNOBS:
        pri = n in ('Drive', 'Master'); sec = n == 'Gate'
        ks += kbloco('hw', n, v, val, 74 if pri else (52 if sec else 62))
    return ('<div class="z amp"><div class="face"><i class="joia"></i><div class="canais">%s</div><div class="placa"><div><small>NAM model</small><strong>Brit 59 4x12</strong></div><span class="nav">‹</span><span class="nav">›</span></div><div class="aks">%s</div></div></div>' % (can, ks))
def cab():
    def alt(n):
        if n == 2: cs = [(30, 34), (72, 34)]; h = 68
        else: cs = [(30, 26), (72, 26), (30, 68), (72, 68)]; h = 94
        return '<svg width="102" height="%d" viewBox="0 0 102 %d" fill="currentColor">%s</svg>' % (h, h, ''.join('<circle cx="%d" cy="%d" r="18"/>' % c for c in cs))
    g = ''.join('<div class="cg %s"><small>%s</small><div class="grelha">%s</div><b>%s</b></div>' % ('on' if i == SEL_CAB else '', c, alt(2 if ir.startswith('2') else 4), ir) for i, (c, ir) in enumerate(CABS))
    return '<div class="z cab box"><div class="cabh"><b>Cabinet</b><span><i></i>ON</span></div><div class="cgs">%s</div><div class="cabb"><div class="btn">Choose IR</div><div class="btn">Import IR</div><div class="btn on">Per channel</div></div></div>' % g
corpo = topo('#ece5d6', 'hw') + lado() + amp() + filas(pedal) + cab() + gaveta('hw', 76) + patches() + rodape()
escreve('d3', pagina('D3 Bancada', F, CSS, corpo, DEFS))
