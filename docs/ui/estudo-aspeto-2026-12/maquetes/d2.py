# D2 «Vidro 2.0»: a evolução do que existe. Um só material (vidro escuro) em tudo, cor só nos pedais.
from base import *
F = fonte('rajdhani', 'Rajdhani', [500, 600, 700]) + fonte('oswald', 'Oswald', [400, 500, 600])
CSS = '''
:root{--tx:#f2f4f6;--tx2:#b4bbc4;--mu:#8a929c;--ac:#4fb3ff;--ok:#34d07f;--rec:#ff6a6a;--ln:rgba(255,255,255,.10);
 --trk:rgba(255,255,255,.10);--kac:#eef2f6;--kdisc:#14171c;--kborda:rgba(255,255,255,.16);--kpont:#ffffff}
body{background:radial-gradient(900px 520px at 16% 0%,rgba(54,104,190,.22),transparent 70%),radial-gradient(800px 520px at 92% 100%,rgba(120,70,190,.16),transparent 70%),radial-gradient(700px 400px at 60% 45%,rgba(40,120,130,.10),transparent 70%),#080a0e;color:var(--tx);font-family:Rajdhani,sans-serif;font-weight:600;font-size:14px}
.box{background:linear-gradient(180deg,rgba(255,255,255,.060),rgba(255,255,255,.026));border:1px solid var(--ln);border-radius:14px;box-shadow:0 12px 30px rgba(0,0,0,.38),inset 0 1px 0 rgba(255,255,255,.07)}
.lab{font-size:12px;font-weight:700;letter-spacing:.12em;text-transform:uppercase;color:var(--mu)}
.btn{height:36px;padding:0 18px;display:flex;align-items:center;gap:8px;border:1px solid var(--ln);border-radius:18px;background:rgba(255,255,255,.04);font-weight:700;font-size:14px;letter-spacing:.03em}
.btn.pri{background:var(--ac);border-color:var(--ac);color:#04121e;flex:1;justify-content:center}
.btn.rec i{width:8px;height:8px;border-radius:50%;background:var(--rec);box-shadow:0 0 8px var(--rec)}
.kn{font-family:Rajdhani;font-weight:700;fill:var(--tx)}
.tlogo{display:flex;flex-direction:column;justify-content:center;padding:0 14px;gap:6px;border:none;background:none;box-shadow:none}
.ver{font-size:12px;color:var(--mu);letter-spacing:.06em}
.ttuner{display:flex;align-items:center;gap:18px;padding:0 22px}
.tbar{flex:1;height:8px;border-radius:4px;background:rgba(255,255,255,.07);position:relative}
.tz{position:absolute;left:44%;width:12%;top:0;bottom:0;background:rgba(52,208,127,.35);border-radius:4px}
.tc{position:absolute;left:50%;top:-6px;bottom:-6px;width:2px;background:#fff}
.tnote{font:500 22px Oswald;color:var(--mu);width:24px;text-align:center}
.tbpm{display:flex;align-items:center;gap:10px;padding:0 18px}
.bpm{font:500 24px Oswald;flex:1}
.tap{font-size:12px;font-weight:700;letter-spacing:.12em;text-transform:uppercase;border:1px solid var(--ln);border-radius:14px;padding:5px 11px;color:var(--tx2)}
.tout{display:flex;align-items:center;gap:12px;padding:0 16px}
.outc{flex:1;display:flex;flex-direction:column;gap:5px}
.outl{display:flex;justify-content:space-between;align-items:baseline}
.outl b{font-size:15px}
.meter{height:5px;border-radius:3px;background:rgba(255,255,255,.08);overflow:hidden}
.meter i{display:block;height:100%;background:var(--ok)}
.lado{padding:12px 12px 14px;display:flex;flex-direction:column}
.tabs{display:flex;align-items:center;gap:2px;border-bottom:1px solid var(--ln);padding-bottom:0}
.tabs b{flex:1;text-align:center;font-size:13px;font-weight:700;letter-spacing:.12em;text-transform:uppercase;padding:9px 0;color:var(--mu);border-bottom:2px solid transparent;margin-bottom:-1px}
.tabs b.on{color:var(--tx);border-color:var(--ac)}
.recolhe{font-style:normal;color:var(--mu);font-size:20px;padding:0 8px}
.busca{margin-top:12px;height:36px;border:1px solid var(--ln);border-radius:18px;padding:0 16px;display:flex;align-items:center;color:var(--mu);font-size:15px;background:rgba(0,0,0,.25)}
.cab-l{margin:16px 12px 6px;font-size:12px;font-weight:700;letter-spacing:.12em;text-transform:uppercase;color:var(--mu)}
.lista{flex:1}
.it{height:34px;display:flex;align-items:center;padding:0 12px;border-radius:10px;font-size:16px;font-weight:600}
.it.sel{background:rgba(79,179,255,.16);box-shadow:inset 0 0 0 1px rgba(79,179,255,.55)}
.lado-b{display:flex;gap:8px}
.btn.ic{width:40px;padding:0;justify-content:center;letter-spacing:1px}
.amp{display:flex;align-items:center;padding:0 30px;gap:30px}
.amp:before{content:"";position:absolute;left:5%;right:5%;top:-1px;height:1px;background:linear-gradient(90deg,transparent,rgba(255,255,255,.55),transparent)}
.seg{display:flex;flex-direction:column;gap:6px;width:120px}
.seg b{height:32px;display:flex;align-items:center;justify-content:center;border-radius:16px;font:500 14px Oswald;letter-spacing:.12em;text-transform:uppercase;color:var(--mu);border:1px solid var(--ln)}
.seg b.on{background:#f2f4f6;color:#0b0d10;border-color:#fff;box-shadow:0 0 18px rgba(255,255,255,.22)}
.modelo{flex:1;height:112px;background:rgba(0,0,0,.34);border:1px solid var(--ln);border-radius:12px;padding:0 24px;display:flex;align-items:center;gap:12px;box-shadow:inset 0 2px 10px rgba(0,0,0,.5)}
.modelo div{flex:1}
.modelo small{display:block;font-size:12px;font-weight:700;letter-spacing:.14em;text-transform:uppercase;color:var(--mu);margin-bottom:4px}
.modelo strong{font:500 30px Oswald;letter-spacing:.01em}
.modelo em{font-style:normal;display:block;margin-top:4px;font-size:14px;color:var(--tx2)}
.nav{width:36px;height:36px;border:1px solid var(--ln);border-radius:50%;display:flex;align-items:center;justify-content:center;color:var(--tx2);font-size:17px;background:rgba(255,255,255,.04)}
.aks{display:flex;gap:18px;align-items:flex-end}
.kb-w{display:flex;flex-direction:column;align-items:center;gap:3px}
.kl{font:500 13px Oswald;letter-spacing:.12em;text-transform:uppercase;color:var(--tx2)}
.kv{font-size:14px;font-weight:700;color:var(--tx)}
.kb-w.pri .kl{color:var(--tx)}
.kb-w.zero .kv{color:var(--mu)}
.rl span{font-size:12px;font-weight:700;letter-spacing:.14em;text-transform:uppercase;color:var(--mu)}
.ped{border-radius:14px;background:rgba(20,22,26,.78);border:1px solid rgba(255,255,255,.09);box-shadow:0 8px 18px rgba(0,0,0,.4);display:flex;align-items:center;justify-content:center;overflow:hidden}
.ped .nm{font:500 15px Oswald;letter-spacing:.09em;color:#80868e;position:relative}
.ped .lz{position:absolute;left:20%;right:20%;bottom:14%;height:3.5px;border-radius:2px;background:#2c3035}
.ped .dot{position:absolute;right:11px;top:11px;width:6px;height:6px;border-radius:50%;background:rgba(255,255,255,.12)}
.ped.on{border-color:color-mix(in srgb,var(--pc) 60%,transparent);background:linear-gradient(0deg,color-mix(in srgb,var(--pc) 36%,rgba(20,22,26,.9)),rgba(20,22,26,.82) 70%)}
.ped.on .nm{color:#fff}
.ped.on .lz{background:var(--pc);box-shadow:0 0 6px var(--pc),0 0 16px var(--pc),0 0 30px color-mix(in srgb,var(--pc) 60%,transparent)}
.ped.on .dot{background:var(--pc);box-shadow:0 0 8px var(--pc)}
.ped.sel{outline:2px solid var(--ac);outline-offset:2px}
.add{border:1px dashed rgba(255,255,255,.2);border-radius:14px;color:var(--mu);font-size:22px}
.cab{padding:14px 16px;display:flex;flex-direction:column;gap:10px}
.cabh{display:flex;align-items:center;justify-content:space-between}
.cabh b{font:500 15px Oswald;letter-spacing:.14em;text-transform:uppercase}
.cabh span{display:flex;align-items:center;gap:7px;font-size:12px;font-weight:700;color:var(--ok);letter-spacing:.12em}
.cabh span i{width:7px;height:7px;border-radius:50%;background:var(--ok);box-shadow:0 0 8px var(--ok)}
.cgs{flex:1;display:flex;gap:8px}
.cg{flex:1;border:1px solid var(--ln);border-radius:12px;background:rgba(0,0,0,.28);display:flex;flex-direction:column;align-items:center;justify-content:space-between;padding:9px 6px 8px}
.cg small{font:500 12px Oswald;letter-spacing:.14em;text-transform:uppercase;color:var(--mu)}
.cg svg{color:rgba(255,255,255,.22)}
.cg b{font-size:14px;font-weight:700;color:var(--tx2)}
.cg.on{border-color:rgba(255,255,255,.7);box-shadow:0 0 18px rgba(255,255,255,.10);background:rgba(255,255,255,.05)}
.cg.on small,.cg.on b{color:#fff}.cg.on svg{color:rgba(255,255,255,.6)}
.cabb{display:flex;gap:8px}
.cabb .btn{flex:1;justify-content:center;height:32px;font-size:13px;padding:0}
.cabb .btn.on{border-color:var(--ac);color:var(--ac)}
.gav{display:flex;padding:0 30px;align-items:center;gap:34px}
.gav:before{content:"";position:absolute;left:3%;right:3%;top:-1px;height:1px;background:linear-gradient(90deg,transparent,rgba(255,255,255,.5),transparent)}
.gh{width:250px;display:flex;flex-direction:column;gap:14px}
.gt{display:flex;align-items:center;gap:12px}
.gt h2{font:500 28px Oswald;letter-spacing:.04em;text-transform:uppercase}
.on-pill{display:flex;align-items:center;gap:6px;font-size:13px;font-weight:700;letter-spacing:.1em;text-transform:uppercase;color:#06150d;background:var(--ok);border-radius:20px;padding:3px 12px}
.on-pill i{width:7px;height:7px;border-radius:50%;background:#06150d}
.modos{display:grid;grid-template-columns:1fr 1fr;gap:4px;background:rgba(0,0,0,.3);padding:4px;border-radius:12px;border:1px solid var(--ln)}
.modos b{height:30px;display:flex;align-items:center;justify-content:center;border-radius:9px;font-size:15px;font-weight:700;color:var(--tx2)}
.modos b.on{background:var(--ac);color:#04121e}
.gk{flex:1;display:flex;justify-content:space-between;border-left:1px solid var(--ln);padding-left:34px}
.gk .kl{font-size:14px;color:var(--tx)}
.pat{display:flex;gap:8px;padding:12px}
.slot{flex:1;border:1px solid var(--ln);border-radius:10px;padding:9px 12px;display:flex;flex-direction:column;justify-content:space-between;background:rgba(0,0,0,.26)}
.slot i{font:500 13px Oswald;color:var(--mu);font-style:normal}
.slot b{font-size:16px;font-weight:700}
.slot.vazio{background:none;border-style:dashed}
.slot.vazio b{color:var(--mu);font-weight:600}
.slot.sel{background:rgba(79,179,255,.16);border-color:var(--ac);box-shadow:0 0 16px rgba(79,179,255,.18)}
.slot.sel i{color:var(--ac)}
.slot.save{flex:.8;align-items:center;justify-content:center;border-style:dashed}
.slot.save b{color:var(--tx2)}
.meter.w{width:150px}.meter.w2{width:80px}.meter.w2 i{background:var(--tx2)}
.esp{flex:1}
.looper{width:300px;height:36px;border:1px solid var(--ln);border-radius:18px;background:rgba(255,255,255,.04);display:flex;align-items:center;gap:10px;padding:0 14px 0 7px}
.looper .play{width:24px;height:24px;border-radius:50%;border:1.5px solid var(--tx2);position:relative}
.looper .play:after{content:"";position:absolute;left:9px;top:6.5px;border-left:7px solid var(--tx2);border-top:4.5px solid transparent;border-bottom:4.5px solid transparent}
.looper b{font-size:14px;letter-spacing:.1em;text-transform:uppercase}
.lt{flex:1;height:3px;border-radius:2px;background:rgba(255,255,255,.1)}
.looper span{font-size:14px;color:var(--tx2)}
'''
def pedal(nome, ligado, cor, fam):
    return '<i class="dot"></i><span class="nm">%s</span><i class="lz"></i>' % nome
def amp():
    seg = ''.join('<b class="%s">%s</b>' % ('on' if c == 'Crunch' else '', c) for c in ('Clean', 'Crunch', 'Lead'))
    ks = ''
    for n, v, val in AMP_KNOBS:
        pri = n in ('Drive', 'Master'); sec = n == 'Gate'
        ks += kbloco('arc', n, v, val, 70 if pri else (46 if sec else 56), 'pri' if pri else '')
    return ('<div class="z amp box"><div class="seg">%s</div><div class="modelo"><div><small>Amp · NAM</small><strong>Brit 59 4x12</strong><em>Crunch · 48 kHz · calibrated</em></div><span class="nav">‹</span><span class="nav">›</span></div><div class="aks">%s</div></div>' % (seg, ks))
def cab():
    def cx(n):
        if n == 2: cs = [(27, 27), (63, 27)]; h = 54
        else: cs = [(27, 25), (63, 25), (27, 61), (63, 61)]; h = 86
        return '<svg width="90" height="%d" viewBox="0 0 90 %d" fill="none" stroke="currentColor" stroke-width="1.4">%s</svg>' % (h, h, ''.join('<circle cx="%d" cy="%d" r="15"/><circle cx="%d" cy="%d" r="5"/>' % (x, y, x, y) for x, y in cs))
    g = ''.join('<div class="cg %s"><small>%s</small>%s<b>%s</b></div>' % ('on' if i == SEL_CAB else '', c, cx(2 if ir.startswith('2') else 4), ir) for i, (c, ir) in enumerate(CABS))
    return '<div class="z cab box"><div class="cabh"><b>Cabinet</b><span><i></i>ON</span></div><div class="cgs">%s</div><div class="cabb"><div class="btn">Choose IR</div><div class="btn">Import IR</div><div class="btn on">Per channel</div></div></div>' % g
corpo = topo('#f2f4f6', 'arc') + lado() + amp() + filas(pedal) + cab() + gaveta('arc', 66) + patches() + rodape()
escreve('d2', pagina('D2 Vidro 2.0', F, CSS, corpo))
