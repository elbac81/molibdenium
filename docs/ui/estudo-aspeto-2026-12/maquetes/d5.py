# D5 «Palco»: alto contraste, letra grande, blocos de cor por categoria. Para ler a dois metros.
from base import *
F = fonte('archivo-narrow', 'AN', [500, 600, 700]) + fonte('archivo', 'Archivo', [400, 500, 600, 700])
COR = {'din': '#f5c83a', 'eq': '#f5c83a', 'pitch': '#b98cff', 'drive': '#ff8a3d', 'drive2': '#ff8a3d', 'mod': '#58b4ff', 'mod2': '#58b4ff', 'delay': '#46d68a', 'rev': '#3fd3cf'}
CSS = '''
:root{--tx:#ffffff;--tx2:#c8c8c8;--mu:#8f8f8f;--ln:#2c2c2c;--ok:#46d68a;--rec:#ff5252;--canal:#ff8a3d;
 --trk:#2c2c2c;--kac:#ffffff;--kpont:#fff}
body{background:#000;color:var(--tx);font-family:Archivo,sans-serif;font-weight:500;font-size:15px}
.box{background:#080808;border:1px solid var(--ln);border-radius:4px}
.lab{font:600 13px AN;letter-spacing:.1em;text-transform:uppercase;color:var(--mu)}
.btn{height:38px;padding:0 16px;display:flex;align-items:center;gap:8px;border:1.5px solid #4a4a4a;border-radius:4px;font:600 16px AN;letter-spacing:.06em;text-transform:uppercase}
.btn.pri{background:#fff;border-color:#fff;color:#000;flex:1;justify-content:center}
.btn.rec{border-color:var(--rec);color:var(--rec)}
.btn.rec i{width:10px;height:10px;border-radius:50%;background:var(--rec)}
.kn{font-family:AN;font-weight:700;fill:#fff}
.tlogo{display:flex;flex-direction:column;justify-content:center;padding:0 14px;gap:6px;border:none;background:none}
.ver{font:500 12px AN;color:var(--mu);letter-spacing:.08em;text-transform:uppercase}
.ttuner{display:flex;align-items:center;gap:20px;padding:0 22px}
.tbar{flex:1;height:14px;background:#161616;position:relative}
.tz{position:absolute;left:44%;width:12%;top:0;bottom:0;background:#1d5a3a}
.tc{position:absolute;left:50%;top:-8px;bottom:-8px;width:4px;margin-left:-2px;background:#fff}
.tnote{font:700 34px AN;color:var(--mu);width:30px;text-align:center}
.tbpm{display:flex;align-items:center;gap:10px;padding:0 16px}
.bpm{font:700 34px AN;flex:1}
.tap{font:700 14px AN;letter-spacing:.1em;text-transform:uppercase;border:1.5px solid #4a4a4a;border-radius:4px;padding:7px 10px}
.tout{display:flex;align-items:center;gap:12px;padding:0 14px}
.outc{flex:1;display:flex;flex-direction:column;gap:5px}
.outl{display:flex;justify-content:space-between;align-items:baseline}
.outl b{font:700 18px AN}
.meter{height:7px;background:#161616;overflow:hidden}
.meter i{display:block;height:100%;background:var(--ok)}
.lado{padding:10px 10px 12px;display:flex;flex-direction:column}
.tabs{display:flex;align-items:center;gap:0;border-bottom:1px solid var(--ln)}
.tabs b{flex:1;text-align:center;font:700 15px AN;letter-spacing:.1em;text-transform:uppercase;padding:9px 0;color:var(--mu);border-bottom:3px solid transparent;margin-bottom:-1px}
.tabs b.on{color:#fff;border-color:#fff}
.recolhe{font-style:normal;color:var(--mu);font-size:20px;padding:0 8px}
.busca{margin-top:10px;height:38px;border:1.5px solid #3a3a3a;border-radius:4px;padding:0 12px;display:flex;align-items:center;color:var(--mu);font-size:16px}
.cab-l{margin:14px 10px 4px;font:600 13px AN;letter-spacing:.1em;text-transform:uppercase;color:var(--mu)}
.lista{flex:1}
.it{height:35px;display:flex;align-items:center;padding:0 10px;font-size:17px;font-weight:500}
.it.sel{background:#fff;color:#000;font-weight:700}
.lado-b{display:flex;gap:8px}
.btn.ic{width:42px;padding:0;justify-content:center}
.amp{display:flex;align-items:stretch;padding:0;gap:0;border-left:8px solid var(--canal)}
.seg{display:flex;flex-direction:column;justify-content:center;gap:2px;width:232px;padding:0 22px}
.seg small{display:flex;gap:14px;font:600 14px AN;letter-spacing:.1em;text-transform:uppercase;color:var(--mu)}
.seg strong{font:700 50px AN;letter-spacing:.01em;text-transform:uppercase;color:var(--canal);line-height:1}
.modelo{flex:1;border-left:1px solid var(--ln);border-right:1px solid var(--ln);padding:0 24px;display:flex;align-items:center;gap:12px}
.modelo div{flex:1}
.modelo small{display:block;font:600 13px AN;letter-spacing:.1em;text-transform:uppercase;color:var(--mu);margin-bottom:4px}
.modelo strong{font:700 40px AN;letter-spacing:.01em}
.nav{width:42px;height:42px;border:1.5px solid #4a4a4a;border-radius:4px;display:flex;align-items:center;justify-content:center;font-size:20px}
.aks{display:flex;gap:10px;align-items:flex-end;padding:0 20px 20px}
.kb-w{display:flex;flex-direction:column;align-items:center;gap:3px}
.kl{font:700 14px AN;letter-spacing:.1em;text-transform:uppercase;color:var(--tx2)}
.kv{display:none}
.aks .kn{font-size:19px}
.aks .pri .kn{font-size:24px}
.rl span{font:600 13px AN;letter-spacing:.12em;text-transform:uppercase;color:var(--mu)}
.ped{border-radius:4px;border:2px solid color-mix(in srgb,var(--pc) 55%,#000);background:#070707;padding:11px 12px 0;display:flex;flex-direction:column;color:color-mix(in srgb,var(--pc) 74%,#000)}
.ped .st{position:absolute;right:11px;top:13px;font:700 13px AN;letter-spacing:.1em}
.ped .nm{margin-top:auto;margin-bottom:11px;font:700 17px AN;letter-spacing:0}
.ped.on{background:var(--pc);border-color:var(--pc);color:#000}
.ped.sel{outline:3px solid #fff;outline-offset:3px}
.add{border:2px dashed #4a4a4a;border-radius:4px;color:var(--mu);font-size:24px}
.cab{padding:12px 14px;display:flex;flex-direction:column;gap:7px}
.cabh{display:flex;align-items:center;justify-content:space-between}
.cabh b{font:700 17px AN;letter-spacing:.1em;text-transform:uppercase}
.cabh span{display:flex;align-items:center;gap:7px;font:700 14px AN;color:var(--ok);letter-spacing:.1em}
.cabh span i{width:10px;height:10px;border-radius:50%;background:var(--ok)}
.cr{flex:1;display:flex;align-items:center;gap:12px;padding:0 14px;border:1.5px solid #333;border-radius:4px}
.cr small{width:70px;font:700 14px AN;letter-spacing:.1em;text-transform:uppercase;color:var(--mu)}
.cr b{flex:1;font:700 20px AN}
.cr:not(.on) b{color:var(--tx2);font-weight:600}
.cr.on{background:#fff;border-color:#fff;color:#000}
.cr.on small{color:#000}
.cabb{display:flex;gap:8px}
.cabb .btn{flex:1;justify-content:center;height:34px;font-size:14px;padding:0}
.cabb .btn.on{background:#fff;color:#000;border-color:#fff}
.gav{display:flex;padding:0 26px;align-items:center;gap:30px;border-left:8px solid var(--dc);--kac:var(--dc)}
.gh{width:250px;display:flex;flex-direction:column;gap:12px}
.gt{display:flex;align-items:center;gap:14px}
.gt h2{font:700 44px AN;text-transform:uppercase;line-height:1;color:var(--dc)}
.on-pill{display:flex;align-items:center;gap:6px;font:700 15px AN;letter-spacing:.1em;text-transform:uppercase;color:#000;background:var(--dc);border-radius:3px;padding:3px 10px}
.on-pill i{display:none}
.modos{display:grid;grid-template-columns:1fr 1fr;gap:4px}
.modos b{height:30px;display:flex;align-items:center;justify-content:center;border-radius:3px;font:600 16px AN;border:1.5px solid #333;color:var(--tx2)}
.modos b.on{background:#fff;color:#000;border-color:#fff;font-weight:700}
.gk{flex:1;display:flex;justify-content:space-between;border-left:1px solid var(--ln);padding-left:28px}
.gk .kn{font-size:21px}
.gk .zero .kn{fill:#8f8f8f}
.pat{display:flex;gap:8px;padding:10px}
.slot{flex:1;border:1.5px solid #333;border-radius:4px;padding:8px 12px;display:flex;flex-direction:column;justify-content:space-between}
.slot i{font:700 30px AN;color:#fff;font-style:normal;line-height:1}
.slot b{font:700 18px AN}
.slot.vazio{border-style:dashed}
.slot.vazio i,.slot.vazio b{color:#6a6a6a;font-weight:500}
.slot.sel{background:#fff;border-color:#fff;color:#000}
.slot.sel i{color:#000}
.slot.save{flex:.8;align-items:center;justify-content:center;border-style:dashed}
.slot.save b{color:var(--tx2)}
.meter.w{width:150px}.meter.w2{width:80px}.meter.w2 i{background:#fff}
.esp{flex:1}
.looper{width:300px;height:38px;border:1.5px solid #4a4a4a;border-radius:4px;display:flex;align-items:center;gap:10px;padding:0 12px 0 8px}
.looper .play{width:24px;height:24px;border-radius:50%;background:#fff;position:relative}
.looper .play:after{content:"";position:absolute;left:9.5px;top:7px;border-left:8px solid #000;border-top:5px solid transparent;border-bottom:5px solid transparent}
.looper b{font:700 16px AN;letter-spacing:.1em;text-transform:uppercase}
.lt{flex:1;height:4px;background:#2c2c2c}
.looper span{font:700 16px AN}
'''
def pedal(nome, ligado, cor, fam):
    return '%s<span class="st">%s</span><span class="nm">%s</span>' % (icone(nome, 32), 'ON' if ligado else 'OFF', nome)
def amp():
    ks = ''
    for n, v, val in AMP_KNOBS:
        pri = n in ('Drive', 'Master'); sec = n == 'Gate'
        ks += kbloco('solid', n, v, val, 92 if pri else (64 if sec else 76), 'pri' if pri else '')
    return ('<div class="z amp box"><div class="seg"><small><span>Channel</span></small><strong>Crunch</strong><small style="margin-top:6px"><span>Clean</span><span>Lead</span></small></div><div class="modelo"><div><small>NAM model</small><strong>Brit 59 4x12</strong></div><span class="nav">‹</span><span class="nav">›</span></div><div class="aks">%s</div></div>' % ks)
def cab():
    rs = ''.join('<div class="cr %s"><small>%s</small><b>%s</b></div>' % ('on' if i == SEL_CAB else '', c, ir) for i, (c, ir) in enumerate(CABS))
    return '<div class="z cab box"><div class="cabh"><b>Cabinet</b><span><i></i>ON</span></div>%s<div class="cabb"><div class="btn">Choose IR</div><div class="btn">Import IR</div><div class="btn on">Per channel</div></div></div>' % rs
corpo = topo('#ffffff', 'arc') + lado() + amp() + filas(pedal, cor_fn=lambda p: COR[p[3]]) + cab() + gaveta('solid', 86).replace('class="z gav box"', 'class="z gav box" style="--dc:%s"' % COR['delay']) + patches() + rodape()
CSS += ':root{--kdisc:#111;--kborda:#555}'
escreve('d5', pagina('D5 Palco', F, CSS, corpo))
