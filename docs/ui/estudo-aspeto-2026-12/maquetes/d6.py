# D6 «Desenho»: identidade própria. Tudo a traço, como um desenho técnico sobre papel azul-escuro.
from base import *
F = fonte('ibm-plex-mono', 'Plex', [400, 500, 600])
CSS = '''
:root{--bg:#0b1321;--tr:#a9c4ee;--tr2:#56698a;--tx:#eaf1ff;--tx2:#aebedb;--mu:#8296b8;--ac:#ffffff;--ok:#6fe3a5;--rec:#ff7a7a;
 --trk:transparent;--kac:#ffffff;--kborda:#a9c4ee;--kpont:#ffffff;--ktick:#56698a}
body{background-color:var(--bg);background-image:linear-gradient(rgba(150,185,255,.085) 1px,transparent 1px),linear-gradient(90deg,rgba(150,185,255,.085) 1px,transparent 1px),linear-gradient(rgba(150,185,255,.04) 1px,transparent 1px),linear-gradient(90deg,rgba(150,185,255,.04) 1px,transparent 1px);background-size:100px 100px,100px 100px,20px 20px,20px 20px;background-position:-1px -1px;color:var(--tx);font-family:Plex,monospace;font-weight:400;font-size:13px}
.box{background:rgba(11,19,33,.82);border:1px solid rgba(169,196,238,.42);border-radius:2px}
.box:before{content:attr(data-t);position:absolute;left:14px;top:-8px;background:var(--bg);padding:0 8px;font-size:11px;font-weight:500;letter-spacing:.12em;text-transform:uppercase;color:var(--tr)}
.lado:before{content:"01 · library"}.amp:before{content:"02 · amplifier"}.cab:before{content:"04 · cabinet"}.gav:before{content:"05 · selected pedal"}.pat:before{content:"06 · patches"}
.box:after{content:"";position:absolute;right:-5px;bottom:-5px;width:10px;height:10px;border-right:1px solid var(--tr);border-bottom:1px solid var(--tr)}
.lab{font-size:11px;font-weight:500;letter-spacing:.12em;text-transform:uppercase;color:var(--mu)}
.btn{height:34px;padding:0 14px;display:flex;align-items:center;gap:8px;border:1px solid rgba(169,196,238,.5);border-radius:2px;font-weight:500;font-size:12px;letter-spacing:.06em;text-transform:uppercase;background:rgba(11,19,33,.82)}
.btn.pri{background:var(--tx);border-color:var(--tx);color:var(--bg);font-weight:600;flex:1;justify-content:center}
.btn.rec{border-color:var(--rec);color:var(--rec)}
.btn.rec i{width:8px;height:8px;border-radius:50%;border:1.5px solid var(--rec)}
.tlogo{display:flex;flex-direction:column;justify-content:center;padding:0 14px;gap:6px;border:none;background:none}
.tlogo:before,.tlogo:after,.ttuner:before,.tbpm:before,.tout:before{display:none}
.ver{font-size:11px;color:var(--mu);letter-spacing:.04em}
.ttuner{display:flex;align-items:center;gap:18px;padding:0 20px}
.tbar{flex:1;height:14px;position:relative;background:repeating-linear-gradient(90deg,var(--tr2) 0 1px,transparent 1px 2.5%);border-bottom:1px solid var(--tr2)}
.tz{position:absolute;left:44%;width:12%;top:-3px;bottom:0;border-left:1px solid var(--ok);border-right:1px solid var(--ok);background:rgba(111,227,165,.10)}
.tc{position:absolute;left:50%;top:-8px;bottom:-4px;width:1.5px;background:#fff}
.tnote{font-size:20px;font-weight:500;color:var(--mu);width:24px;text-align:center}
.tbpm{display:flex;align-items:center;gap:10px;padding:0 16px}
.bpm{font-size:22px;font-weight:600;flex:1}
.tap{font-size:11px;font-weight:500;letter-spacing:.12em;text-transform:uppercase;border:1px solid rgba(169,196,238,.5);padding:6px 9px;color:var(--tx2)}
.tout{display:flex;align-items:center;gap:8px;padding:0 14px}
.outc{flex:1;display:flex;flex-direction:column;gap:5px}
.outl{display:flex;justify-content:space-between;align-items:baseline}
.outl b{font-size:13px;font-weight:500}
.meter{height:6px;border:1px solid var(--tr2);overflow:hidden}
.meter i{display:block;height:100%;background:repeating-linear-gradient(90deg,var(--ok) 0 3px,transparent 3px 5px)}
.lado{padding:18px 10px 12px;display:flex;flex-direction:column}
.tabs{display:flex;align-items:center;gap:0;border-bottom:1px solid var(--tr2)}
.tabs b{flex:1;text-align:center;font-size:12px;font-weight:500;letter-spacing:.1em;text-transform:uppercase;padding:8px 0;color:var(--mu);border:1px solid transparent;border-bottom:none;margin-bottom:-1px}
.tabs b.on{color:var(--tx);border-color:var(--tr2);background:var(--bg)}
.recolhe{font-style:normal;color:var(--mu);font-size:16px;padding:0 8px}
.busca{margin-top:12px;height:34px;border-bottom:1px solid var(--tr2);padding:0 10px;display:flex;align-items:center;color:var(--mu);font-size:13px}
.cab-l{margin:16px 10px 6px;font-size:11px;font-weight:500;letter-spacing:.12em;text-transform:uppercase;color:var(--mu)}
.lista{flex:1}
.it{height:34px;display:flex;align-items:center;padding:0 10px;font-size:13px;color:var(--tx2)}
.it.sel{color:#fff;font-weight:600;border:1px solid #fff;background:rgba(255,255,255,.06)}
.it.sel:before{content:"▸";margin-right:8px}
.lado-b{display:flex;gap:8px}
.btn.ic{width:38px;padding:0;justify-content:center}
.amp{display:flex;align-items:center;padding:8px 26px 0;gap:26px}
.seg{display:flex;flex-direction:column;gap:9px;width:120px}
.seg b{display:flex;align-items:center;gap:10px;font-size:13px;font-weight:500;letter-spacing:.1em;text-transform:uppercase;color:var(--mu)}
.seg b i{width:14px;height:14px;border-radius:50%;border:1.2px solid var(--tr2)}
.seg b.on{color:#fff;font-weight:600}
.seg b.on i{border-color:#fff;background:radial-gradient(circle,#fff 0 3.5px,transparent 4px)}
.modelo{flex:1;height:104px;border:1px solid var(--tr2);padding:0 22px;display:flex;align-items:center;gap:12px;background:repeating-linear-gradient(135deg,rgba(169,196,238,.07) 0 1px,transparent 1px 7px)}
.modelo div{flex:1}
.modelo small{display:block;font-size:11px;font-weight:500;letter-spacing:.12em;text-transform:uppercase;color:var(--tr);margin-bottom:8px}
.modelo strong{font-size:27px;font-weight:600;letter-spacing:-.01em}
.modelo em{font-style:normal;display:block;margin-top:8px;font-size:12px;color:var(--mu)}
.nav{width:34px;height:34px;border:1px solid rgba(169,196,238,.5);display:flex;align-items:center;justify-content:center;color:var(--tx2);font-size:15px;background:var(--bg)}
.aks{display:flex;gap:10px;align-items:flex-end}
.kb-w{display:flex;flex-direction:column;align-items:center;gap:1px}
.kl{font-size:12px;font-weight:500;letter-spacing:.08em;text-transform:uppercase;color:var(--tx2)}
.kv{font-size:13px;font-weight:600;color:#fff}
.kb-w.zero .kv{color:var(--mu)}
.rl span{font-size:11px;font-weight:500;letter-spacing:.14em;text-transform:uppercase;color:var(--mu)}
.ped svg{position:absolute;inset:0}
.ped .cx{fill:none;stroke:var(--tr2);stroke-width:1.2}
.ped .tx{fill:var(--mu);font:500 12px Plex;letter-spacing:.06em}
.ped .ld{fill:none;stroke:var(--tr2);stroke-width:1.2}
.ped.on .cx{stroke:color-mix(in srgb,var(--pc) 70%,#fff);stroke-width:1.5}
.ped.on .corpo{fill:color-mix(in srgb,var(--pc) 16%,transparent)}
.ped.on .tx{fill:#fff;font-weight:600}
.ped.on .ld{fill:color-mix(in srgb,var(--pc) 60%,#fff);stroke:none}
.ped.on .ft{stroke:color-mix(in srgb,var(--pc) 70%,#fff)}
.ped.sel:before,.ped.sel:after{content:"";position:absolute;width:12px;height:12px;border:2px solid #fff}
.ped.sel:before{left:-6px;top:-6px;border-right:none;border-bottom:none}
.ped.sel:after{right:-6px;bottom:-6px;border-left:none;border-top:none}
.ped.sel{outline:1px dashed rgba(255,255,255,.55);outline-offset:5px}
.add{border:1px dashed var(--tr2);color:var(--mu);font-size:20px}
.cab{padding:20px 14px 12px;display:flex;flex-direction:column;gap:9px}
.cabh{display:none}
.cgs{flex:1;display:flex;gap:9px}
.cg{flex:1;border:1px solid var(--tr2);display:flex;flex-direction:column;align-items:center;justify-content:space-between;padding:8px 6px 8px}
.cg small{font-size:11px;font-weight:500;letter-spacing:.12em;text-transform:uppercase;color:var(--mu)}
.cg svg{color:var(--tr2)}
.cg b{font-size:12px;font-weight:500;color:var(--mu)}
.cg.on{border-color:#fff;background:rgba(255,255,255,.05)}
.cg.on small,.cg.on b{color:#fff}.cg.on svg{color:#fff}
.cabb{display:flex;gap:8px}
.cabb .btn{flex:1;justify-content:center;height:30px;font-size:11px;padding:0}
.cabb .btn.on{border-color:#fff;color:#fff;background:rgba(255,255,255,.08)}
.gav{display:flex;padding:8px 28px 0;align-items:center;gap:30px}
.gh{width:254px;display:flex;flex-direction:column;gap:14px}
.gt{display:flex;align-items:center;gap:12px}
.gt h2{font-size:26px;font-weight:600;letter-spacing:.02em;text-transform:uppercase}
.on-pill{display:flex;align-items:center;gap:6px;font-size:11px;font-weight:600;letter-spacing:.12em;text-transform:uppercase;color:var(--ok);border:1px solid var(--ok);padding:3px 9px}
.on-pill i{width:7px;height:7px;border-radius:50%;background:var(--ok)}
.modos{display:grid;grid-template-columns:1fr 1fr;gap:0;border:1px solid var(--tr2)}
.modos b{height:28px;display:flex;align-items:center;justify-content:center;font-size:12px;font-weight:500;color:var(--tx2);border-right:1px solid var(--tr2);border-bottom:1px solid var(--tr2)}
.modos b:nth-child(2n){border-right:none}.modos b:nth-child(n+5){border-bottom:none}
.modos b.on{background:var(--tx);color:var(--bg);font-weight:600}
.gk{flex:1;display:flex;justify-content:space-between;border-left:1px dashed var(--tr2);padding-left:28px}
.pat{display:flex;gap:9px;padding:18px 12px 12px}
.slot{flex:1;border:1px solid var(--tr2);padding:8px 10px;display:flex;flex-direction:column;justify-content:space-between}
.slot i{font-size:12px;font-weight:500;color:var(--mu);font-style:normal}
.slot i:before{content:"no. "}
.slot b{font-size:13px;font-weight:600}
.slot.vazio{border-style:dashed}
.slot.vazio b{color:var(--mu);font-weight:400}
.slot.sel{border-color:#fff;background:var(--tx);color:var(--bg)}
.slot.sel i{color:#3d4f6e}
.slot.save{flex:.8;align-items:center;justify-content:center;border-style:dashed}
.slot.save b{font-weight:500;color:var(--tx2)}
.meter.w{width:150px}.meter.w2{width:80px}.meter.w2 i{background:repeating-linear-gradient(90deg,var(--tx2) 0 3px,transparent 3px 5px)}
.esp{flex:1}
.looper{width:300px;height:34px;border:1px solid rgba(169,196,238,.5);display:flex;align-items:center;gap:10px;padding:0 12px 0 8px;background:rgba(11,19,33,.82)}
.looper .play{width:20px;height:20px;border-radius:50%;border:1.2px solid var(--tx);position:relative}
.looper .play:after{content:"";position:absolute;left:7px;top:5px;border-left:6px solid var(--tx);border-top:4px solid transparent;border-bottom:4px solid transparent}
.looper b{font-size:12px;font-weight:500;letter-spacing:.1em;text-transform:uppercase}
.lt{flex:1;height:1px;background:var(--tr2)}
.looper span{font-size:12px;color:var(--tx2)}
'''
import random
random.seed(11)
def pedal(nome, ligado, cor, fam):
    nk = 3 if len(nome) > 7 else 2
    xs = [36, 60.5, 85] if nk == 3 else [45, 76]
    ks = ''
    for x in xs:
        a = random.randint(-120, 120); x1, y1 = pol(x, 24, 8.5, a)
        ks += '<circle class="cx" cx="%.1f" cy="24" r="8.5"/><line class="cx" x1="%.1f" y1="24" x2="%.2f" y2="%.2f"/>' % (x, x, x1, y1)
    return ('<svg viewBox="0 0 121 125"><rect class="cx corpo" x="1" y="1" width="119" height="123" rx="9"/>%s'
            '<line class="cx" x1="14" y1="44" x2="107" y2="44" stroke-dasharray="2 3"/>'
            '<text class="tx" x="60.5" y="63" text-anchor="middle">%s</text>'
            '<circle class="ld" cx="60.5" cy="77" r="3.2"/>'
            '<circle class="cx ft" cx="60.5" cy="100" r="13"/><circle class="cx ft" cx="60.5" cy="100" r="8"/></svg>') % (ks, nome)
def amp():
    seg = ''.join('<b class="%s"><i></i>%s</b>' % ('on' if c == 'Crunch' else '', c) for c in ('Clean', 'Crunch', 'Lead'))
    ks = ''
    for n, v, val in AMP_KNOBS:
        pri = n in ('Drive', 'Master'); sec = n == 'Gate'
        ks += kbloco('line', n, v, val, 78 if pri else (56 if sec else 66))
    return ('<div class="z amp box"><div class="seg">%s</div><div class="modelo"><div><small>NAM model</small><strong>Brit 59 4x12</strong><em>crunch · 48 kHz · calibrated</em></div><span class="nav">‹</span><span class="nav">›</span></div><div class="aks">%s</div></div>' % (seg, ks))
def cab():
    def cx(n):
        if n == 2: cs = [(27, 27), (63, 27)]; h = 54
        else: cs = [(27, 25), (63, 25), (27, 61), (63, 61)]; h = 86
        return '<svg width="90" height="%d" viewBox="0 0 90 %d" fill="none" stroke="currentColor" stroke-width="1.2">%s</svg>' % (h, h, ''.join('<circle cx="%d" cy="%d" r="15"/><circle cx="%d" cy="%d" r="10" stroke-dasharray="1.5 2.5"/><circle cx="%d" cy="%d" r="4.5"/>' % (x, y, x, y, x, y) for x, y in cs))
    g = ''.join('<div class="cg %s"><small>%s</small>%s<b>%s</b></div>' % ('on' if i == SEL_CAB else '', c, cx(2 if ir.startswith('2') else 4), ir) for i, (c, ir) in enumerate(CABS))
    return '<div class="z cab box"><div class="cabh"></div><div class="cgs">%s</div><div class="cabb"><div class="btn">Choose IR</div><div class="btn">Import IR</div><div class="btn on">Per channel</div></div></div>' % g
tag3 = '<div class="z" style="left:333px;top:246px;font-size:11px;font-weight:500;letter-spacing:.12em;text-transform:uppercase;color:var(--tr);background:var(--bg);padding:0 8px;display:none">03 · signal chain</div>'
corpo = topo('#eaf1ff', 'line') + lado() + amp() + filas(pedal) + cab() + gaveta('line', 74) + patches() + rodape()
CSSB = CSS + ''':root{--bg:#111315;--tr:#c9ced6;--tr2:#555c66;--tx:#f0f2f4;--tx2:#b6bcc4;--mu:#8a929c}
body{background-image:none}
.box{background:rgba(17,19,21,.9);border-color:rgba(201,206,214,.34)}
.btn,.looper{background:#111315;border-color:rgba(201,206,214,.4)}.nav{border-color:rgba(201,206,214,.4)}.tap{border-color:rgba(201,206,214,.4)}
.modelo{background:repeating-linear-gradient(135deg,rgba(201,206,214,.06) 0 1px,transparent 1px 7px)}
.slot.sel i{color:#555c66}'''
escreve('d6', pagina('D6 Desenho', F, CSS, corpo))
escreve('d6b', pagina('D6b Desenho em grafite', F, CSSB, corpo))
