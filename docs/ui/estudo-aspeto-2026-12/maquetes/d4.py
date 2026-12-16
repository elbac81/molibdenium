# D4 «Instrumento»: claro, tipo hardware minimalista. Um só destaque, ecrãs pretos, teclas com degrau.
from base import *
F = fonte('space-grotesk', 'SG', [400, 500, 600, 700]) + fonte('dm-mono', 'DMM', [400, 500])
CSS = '''
:root{--bg:#d8d5ce;--pn:#e9e7e1;--cap:#f7f6f2;--ln:#bdb9b0;--deg:#b3afa6;--tx:#171717;--tx2:#4c4944;--mu:#66625b;--ac:#ff4f1a;--ok:#178a4a;--ecra:#111111;--ecratx:#f4f2ec;
 --trk:#c6c2b9;--kac:var(--ac);--kdisc:#f7f6f2;--kborda:#a8a49b;--kpont:#171717;--ksombra:#b3afa6}
body{background:var(--bg);color:var(--tx);font-family:SG,sans-serif;font-weight:500;font-size:13px}
.box{background:var(--pn);border:1px solid var(--ln);border-radius:8px}
.lab{font:500 11px DMM;letter-spacing:.04em;text-transform:lowercase;color:var(--mu)}
.btn{height:34px;padding:0 16px;display:flex;align-items:center;gap:8px;border:1px solid var(--ln);border-radius:5px;background:var(--cap);box-shadow:0 2px 0 var(--deg);font-weight:600;font-size:13px}
.btn.pri{background:var(--tx);border-color:var(--tx);color:#fff;box-shadow:0 2px 0 #555;flex:1;justify-content:center}
.btn.rec i{width:9px;height:9px;border-radius:50%;background:var(--ac)}
.tlogo{display:flex;flex-direction:column;justify-content:center;padding:0 14px;gap:6px;border:none;background:none}
.ver{font:400 11px DMM;color:var(--mu)}
.ttuner{display:flex;align-items:center;gap:18px;padding:0 20px;background:var(--ecra);border-color:#000}
.ttuner .lab{color:#9a968d}
.tbar{flex:1;height:2px;background:#3a3a3a;position:relative}
.tz{position:absolute;left:44%;width:12%;top:-5px;bottom:-5px;border-left:1px solid #6a6a6a;border-right:1px solid #6a6a6a}
.tc{position:absolute;left:50%;top:-9px;bottom:-9px;width:2px;background:var(--ac)}
.tnote{font:500 20px DMM;color:#9a968d;width:24px;text-align:center}
.tbpm{display:flex;align-items:center;gap:10px;padding:0 14px}
.bpm{font:500 22px DMM;flex:1;background:var(--ecra);color:var(--ecratx);border-radius:4px;padding:5px 0;text-align:center}
.tap{font:600 12px SG;text-transform:lowercase;border:1px solid var(--ln);border-radius:5px;padding:6px 10px;background:var(--cap);box-shadow:0 2px 0 var(--deg)}
.tout{display:flex;align-items:center;gap:12px;padding:0 14px}
.outc{flex:1;display:flex;flex-direction:column;gap:5px}
.outl{display:flex;justify-content:space-between;align-items:baseline}
.outl b{font:500 13px DMM}
.meter{height:5px;background:#cbc7be;overflow:hidden}
.meter i{display:block;height:100%;background:var(--tx)}
.lado{padding:10px 10px 12px;display:flex;flex-direction:column}
.tabs{display:flex;align-items:center;gap:6px}
.tabs b{flex:1;text-align:center;font-size:13px;font-weight:600;padding:7px 0;border-radius:5px;color:var(--tx2);border:1px solid var(--ln);background:var(--cap);box-shadow:0 2px 0 var(--deg)}
.tabs b.on{background:var(--tx);color:#fff;border-color:var(--tx);box-shadow:none;transform:translateY(2px)}
.recolhe{font-style:normal;color:var(--mu);font-size:18px;padding:0 4px}
.busca{margin-top:12px;height:34px;border:1px solid var(--ln);border-radius:5px;padding:0 12px;display:flex;align-items:center;color:var(--mu);font-size:13px;background:#f3f1ec}
.cab-l{margin:16px 10px 6px;font:500 11px DMM;text-transform:lowercase;color:var(--mu)}
.lista{flex:1}
.it{height:34px;display:flex;align-items:center;padding:0 10px;border-radius:4px;font-size:14px}
.it.sel{background:var(--tx);color:#fff}
.it.sel:after{content:"";margin-left:auto;width:8px;height:8px;border-radius:50%;background:var(--ac)}
.lado-b{display:flex;gap:8px}
.btn.ic{width:38px;padding:0;justify-content:center}
.amp{display:flex;align-items:center;padding:0 24px;gap:24px}
.seg{display:flex;flex-direction:column;gap:7px;width:112px}
.seg b{height:30px;display:flex;align-items:center;padding:0 12px;border-radius:5px;font-size:13px;font-weight:600;text-transform:lowercase;border:1px solid var(--ln);background:var(--cap);box-shadow:0 2px 0 var(--deg)}
.seg b i{width:8px;height:8px;border-radius:50%;margin-left:auto;border:1.5px solid #9d998f}
.seg b.on{background:var(--tx);color:#fff;border-color:var(--tx);box-shadow:none;transform:translateY(2px)}
.seg b.on i{background:var(--ac);border-color:var(--ac)}
.modelo{flex:1;height:110px;background:var(--ecra);border-radius:6px;padding:0 22px;display:flex;align-items:center;gap:12px;color:var(--ecratx)}
.modelo div{flex:1}
.modelo small{display:block;font:400 11px DMM;text-transform:lowercase;color:var(--ac);margin-bottom:8px}
.modelo strong{font:500 27px DMM;letter-spacing:-.02em}
.modelo em{font:400 12px DMM;font-style:normal;display:block;margin-top:8px;color:#9a968d}
.nav{width:34px;height:34px;border:1px solid #3a3a3a;border-radius:5px;display:flex;align-items:center;justify-content:center;color:#c9c5bc;font-size:16px}
.aks{display:flex;gap:14px;align-items:flex-end}
.kb-w{display:flex;flex-direction:column;align-items:center;gap:2px}
.kl{font-size:13px;font-weight:600;text-transform:lowercase}
.kv{font:400 12px DMM;color:var(--tx2)}
.rl span{font:500 11px DMM;text-transform:lowercase;color:var(--mu)}
.ped{border-radius:7px;border:1px solid var(--ln);background:var(--cap);box-shadow:0 3px 0 var(--deg);padding:12px 12px 0;display:flex;flex-direction:column}
.ped .ico{color:var(--tx2)}
.ped .led{position:absolute;right:13px;top:14px;width:10px;height:10px;border-radius:50%;border:1.5px solid #9d998f}
.ped .nm{margin-top:auto;margin-bottom:13px;font-size:14px;font-weight:600;text-transform:lowercase;color:var(--tx2)}
.ped.on{background:#1a1a1a;border-color:#1a1a1a;box-shadow:0 1px 0 #555;transform:translateY(2px)}
.ped.on .ico,.ped.on .nm{color:#fff}
.ped.on .led{background:var(--ac);border-color:var(--ac)}
.ped.sel{outline:2px solid var(--ac);outline-offset:3px}
.add{border:1px dashed #9d998f;border-radius:7px;color:var(--mu);font-size:20px}
.cab{padding:14px 16px;display:flex;flex-direction:column;gap:9px}
.cabh{display:flex;align-items:center;justify-content:space-between}
.cabh b{font-size:14px;font-weight:700;text-transform:lowercase}
.cabh span{display:flex;align-items:center;gap:7px;font:500 11px DMM;color:var(--tx2);text-transform:lowercase}
.cabh span i{width:9px;height:9px;border-radius:50%;background:var(--ac)}
.cgs{flex:1;display:flex;gap:9px}
.cg{flex:1;border:1px solid var(--ln);border-radius:6px;background:var(--cap);box-shadow:0 2px 0 var(--deg);display:flex;flex-direction:column;align-items:center;justify-content:space-between;padding:8px 6px 0;overflow:hidden}
.cg small{font-size:12px;font-weight:600;text-transform:lowercase;color:var(--tx2)}
.cg svg{color:#8e8a81}
.cg b{align-self:stretch;margin:0 -6px;text-align:center;font:400 12px DMM;background:#dcd9d2;color:var(--tx2);padding:5px 0}
.cg.on{border-color:var(--tx);box-shadow:none;transform:translateY(2px)}
.cg.on small{color:var(--tx)}.cg.on svg{color:var(--tx)}
.cg.on b{background:var(--ecra);color:var(--ecratx)}
.cabb{display:flex;gap:8px;padding-bottom:2px}
.cabb .btn{flex:1;justify-content:center;height:30px;font-size:12px;padding:0}
.cabb .btn.on{background:var(--tx);color:#fff;border-color:var(--tx);box-shadow:none}
.gav{display:flex;padding:0 28px;align-items:center;gap:32px}
.gh{width:250px;display:flex;flex-direction:column;gap:14px}
.gt{display:flex;align-items:center;gap:12px}
.gt h2{font-size:30px;font-weight:700;text-transform:lowercase;letter-spacing:-.02em}
.on-pill{display:flex;align-items:center;gap:6px;font:500 11px DMM;text-transform:lowercase;color:#fff;background:var(--tx);border-radius:4px;padding:4px 9px}
.on-pill i{width:8px;height:8px;border-radius:50%;background:var(--ac)}
.modos{display:grid;grid-template-columns:1fr 1fr;gap:6px 6px}
.modos b{height:28px;display:flex;align-items:center;justify-content:center;border-radius:5px;font-size:13px;font-weight:600;text-transform:lowercase;border:1px solid var(--ln);background:var(--cap);box-shadow:0 2px 0 var(--deg)}
.modos b.on{background:var(--ac);color:#fff;border-color:var(--ac);box-shadow:none;transform:translateY(2px)}
.gk{flex:1;display:flex;justify-content:space-between;border-left:1px solid var(--ln);padding-left:32px}
.gk .kl{font-size:14px}.gk .kv{font-size:13px}
.kb-w.zero .kv{color:var(--mu)}
.pat{display:flex;gap:9px;padding:12px 12px 14px}
.slot{flex:1;border:1px solid var(--ln);border-radius:6px;padding:9px 12px;display:flex;flex-direction:column;justify-content:space-between;background:var(--cap);box-shadow:0 3px 0 var(--deg)}
.slot i{font:500 20px DMM;color:var(--tx);font-style:normal;line-height:1}
.slot b{font-size:14px;font-weight:600}
.slot.vazio{background:none;box-shadow:none;border-style:dashed;border-color:#9d998f}
.slot.vazio i,.slot.vazio b{color:var(--mu);font-weight:400}
.slot.sel{background:var(--tx);border-color:var(--tx);color:#fff;box-shadow:0 1px 0 #555;transform:translateY(2px)}
.slot.sel i{color:var(--ac)}
.slot.save{flex:.8;align-items:center;justify-content:center;background:none;box-shadow:none;border-style:dashed;border-color:#9d998f}
.slot.save b{color:var(--tx2);text-transform:lowercase}
.meter.w{width:150px}.meter.w2{width:80px}
.esp{flex:1}
.looper{width:300px;height:36px;border-radius:5px;background:var(--ecra);color:var(--ecratx);display:flex;align-items:center;gap:10px;padding:0 12px 0 8px}
.looper .play{width:22px;height:22px;border-radius:50%;background:var(--ac);position:relative}
.looper .play:after{content:"";position:absolute;left:8.5px;top:6.5px;border-left:7px solid #fff;border-top:4.5px solid transparent;border-bottom:4.5px solid transparent}
.looper b{font-size:13px;font-weight:600;text-transform:lowercase}
.lt{flex:1;height:2px;background:#3a3a3a}
.looper span{font:400 12px DMM;color:#9a968d}
'''
def pedal(nome, ligado, cor, fam):
    return '%s<i class="led"></i><span class="nm">%s</span>' % (icone(nome, 26), nome.lower() if nome != 'EQ' else 'eq')
def amp():
    seg = ''.join('<b class="%s">%s<i></i></b>' % ('on' if c == 'Crunch' else '', c) for c in ('Clean', 'Crunch', 'Lead'))
    ks = ''
    for n, v, val in AMP_KNOBS:
        pri = n in ('Drive', 'Master'); sec = n == 'Gate'
        ks += kbloco('te', n, v, val, 74 if pri else (50 if sec else 60))
    return ('<div class="z amp box"><div class="seg">%s</div><div class="modelo"><div><small>amp · nam model</small><strong>Brit 59 4x12</strong><em>crunch · 48 kHz · calibrated</em></div><span class="nav">‹</span><span class="nav">›</span></div><div class="aks">%s</div></div>' % (seg, ks))
def cab():
    def cx(n):
        if n == 2: cs = [(27, 27), (63, 27)]; h = 54
        else: cs = [(27, 25), (63, 25), (27, 61), (63, 61)]; h = 86
        return '<svg width="90" height="%d" viewBox="0 0 90 %d" fill="none" stroke="currentColor" stroke-width="1.5">%s</svg>' % (h, h, ''.join('<circle cx="%d" cy="%d" r="15"/><circle cx="%d" cy="%d" r="5"/>' % (x, y, x, y) for x, y in cs))
    g = ''.join('<div class="cg %s"><small>%s</small>%s<b>%s</b></div>' % ('on' if i == SEL_CAB else '', c, cx(2 if ir.startswith('2') else 4), ir) for i, (c, ir) in enumerate(CABS))
    return '<div class="z cab box"><div class="cabh"><b>cabinet</b><span><i></i>on</span></div><div class="cgs">%s</div><div class="cabb"><div class="btn">Choose IR</div><div class="btn">Import IR</div><div class="btn on">Per channel</div></div></div>' % g
corpo = topo('#171717', 'te', sub='0.87 · guitar modeler') + lado() + amp() + filas(pedal) + cab() + gaveta('te', 70) + patches() + rodape()
escreve('d4', pagina('D4 Instrumento', F, CSS, corpo))
