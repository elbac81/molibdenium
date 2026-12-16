# D1 «Grafite»: plano, monocromático, um só destaque. Letra Inter + JetBrains Mono para os valores.
from base import *
F = fonte('inter', 'Inter', [400, 500, 600, 700]) + fonte('jetbrains-mono', 'JBM', [500, 700])
CSS = '''
:root{--bg:#0f1113;--pn:#16191c;--up:#1e2226;--up2:#262b30;--ln:#2a2f35;--tx:#e8eaed;--tx2:#aab1b9;--mu:#828a93;--ac:#5ab4ff;--acf:#12283a;--ok:#3ecf8e;--rec:#ff6b6b;
 --trk:#2a2f35;--kac:var(--ac);--kdisc:#1e2226;--kborda:#343a41;--kpont:#e8eaed}
body{background:var(--bg);color:var(--tx);font-family:Inter,sans-serif}
.box{background:var(--pn);border:1px solid var(--ln);border-radius:8px}
.lab{font-size:11px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:var(--mu)}
.btn{height:34px;padding:0 16px;display:flex;align-items:center;gap:8px;border:1px solid var(--ln);border-radius:6px;background:var(--pn);font-weight:500;font-size:13px;color:var(--tx)}
.btn.pri{background:var(--ac);border-color:var(--ac);color:#06131f;font-weight:600;flex:1;justify-content:center}
.btn.rec i{width:8px;height:8px;border-radius:50%;background:var(--rec)}
.kn{font-family:JBM,monospace;font-weight:500;fill:var(--tx);font-size:12px}
/* topo */
.tlogo{display:flex;flex-direction:column;justify-content:center;padding:0 14px;gap:6px;border:none;background:none}
.ver{font-size:11px;color:var(--mu);letter-spacing:.02em}
.ttuner{display:flex;align-items:center;gap:18px;padding:0 20px}
.tbar{flex:1;height:8px;border-radius:4px;background:var(--up);position:relative}
.tz{position:absolute;left:44%;width:12%;top:0;bottom:0;background:#23404f;border-radius:4px}
.tc{position:absolute;left:50%;top:-5px;bottom:-5px;width:2px;background:var(--tx2)}
.tnote{font:600 20px JBM;color:var(--mu);width:24px;text-align:center}
.tbpm{display:flex;align-items:center;gap:10px;padding:0 16px}
.bpm{font:700 22px JBM;flex:1}
.tap{font-size:11px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;border:1px solid var(--ln);border-radius:5px;padding:6px 9px;color:var(--tx2)}
.tout{display:flex;align-items:center;gap:12px;padding:0 14px}
.outc{flex:1;display:flex;flex-direction:column;gap:5px}
.outl{display:flex;justify-content:space-between;align-items:baseline}
.outl b{font:500 13px JBM}
.meter{height:5px;border-radius:3px;background:var(--up);overflow:hidden}
.meter i{display:block;height:100%;background:var(--ok)}
/* lado */
.lado{padding:10px 10px 12px;display:flex;flex-direction:column}
.tabs{display:flex;align-items:center;gap:2px;background:var(--bg);border-radius:6px;padding:3px}
.tabs b{flex:1;text-align:center;font-size:12px;font-weight:600;padding:7px 0;border-radius:4px;color:var(--mu)}
.tabs b.on{background:var(--up2);color:var(--tx)}
.recolhe{font-style:normal;color:var(--mu);font-size:18px;padding:0 8px}
.busca{margin-top:10px;height:34px;border:1px solid var(--ln);border-radius:6px;padding:0 12px;display:flex;align-items:center;color:var(--mu);font-size:13px;background:var(--bg)}
.cab-l{margin:16px 10px 6px;font-size:11px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:var(--mu)}
.lista{flex:1}
.it{height:34px;display:flex;align-items:center;padding:0 10px;border-radius:5px;font-size:14px;color:var(--tx)}
.it.sel{background:var(--acf);color:#fff;box-shadow:inset 2px 0 0 var(--ac)}
.lado-b{display:flex;gap:8px}
.btn.ic{width:38px;padding:0;justify-content:center;letter-spacing:1px}
/* amp */
.amp{display:flex;align-items:center;padding:0 26px;gap:26px}
.seg{display:flex;flex-direction:column;gap:4px;width:118px}
.seg b{height:34px;display:flex;align-items:center;padding:0 12px;border-radius:5px;font-size:13px;font-weight:600;color:var(--mu);border:1px solid transparent}
.seg b.on{background:var(--up2);color:var(--tx);border-color:#3a4149}
.seg b i{width:7px;height:7px;border-radius:50%;margin-right:9px;background:var(--ln)}
.seg b.on i{background:var(--ac)}
.modelo{flex:1;height:112px;background:var(--bg);border:1px solid var(--ln);border-radius:6px;padding:0 22px;display:flex;align-items:center;gap:14px}
.modelo div{flex:1}
.modelo small{display:block;font-size:11px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:var(--mu);margin-bottom:6px}
.modelo strong{font-size:26px;font-weight:600;letter-spacing:-.01em}
.modelo em{font-style:normal;display:block;margin-top:6px;font-size:12px;color:var(--tx2)}
.nav{width:34px;height:34px;border:1px solid var(--ln);border-radius:6px;display:flex;align-items:center;justify-content:center;color:var(--tx2);font-size:16px}
.aks{display:flex;gap:16px;align-items:flex-end}
.kb-w{display:flex;flex-direction:column;align-items:center;gap:6px}
.kl{font-size:12px;font-weight:500;color:var(--tx2)}
.kv{display:none}
.kb-w.pri .kn{font-size:15px;font-weight:700}
.kb-w.pri .kl{color:var(--tx);font-weight:600}
.kb-w.sec .kn{font-size:11px}
.kb-w.zero .kn{fill:var(--mu)}
/* filas */
.rl span{font-size:11px;font-weight:600;letter-spacing:.08em;text-transform:uppercase;color:var(--mu)}
.ped{border-radius:8px;border:1px solid var(--ln);padding:12px 12px 0;display:flex;flex-direction:column}
.ped .ico{color:var(--mu)}
.ped .st{position:absolute;right:12px;top:14px;font-size:10px;font-weight:700;letter-spacing:.08em;color:var(--mu)}
.ped .nm{margin-top:auto;margin-bottom:14px;font-size:14px;font-weight:600;color:var(--mu)}
.ped .bar{position:absolute;left:12px;right:12px;bottom:0;height:3px;border-radius:2px 2px 0 0;background:transparent}
.ped.on{background:var(--up);border-color:#353b42}
.ped.on .ico{color:var(--ac)}
.ped.on .nm{color:var(--tx)}
.ped.on .st{color:var(--ac)}
.ped.on .bar{background:var(--ac)}
.ped.sel{outline:2px solid var(--ac);outline-offset:2px}
.add{border:1px dashed #3a4149;border-radius:8px;color:var(--mu);font-size:20px}
/* coluna */
.cab{padding:14px 16px;display:flex;flex-direction:column;gap:8px}
.cabh{display:flex;align-items:center;justify-content:space-between;margin-bottom:2px}
.cabh b{font-size:13px;font-weight:600}
.cabh span{display:flex;align-items:center;gap:7px;font-size:11px;font-weight:600;color:var(--ok);letter-spacing:.06em}
.cabh span i{width:7px;height:7px;border-radius:50%;background:var(--ok)}
.cr{flex:1;display:flex;align-items:center;gap:12px;padding:0 12px;border:1px solid var(--ln);border-radius:6px}
.cr svg{color:var(--mu)}
.cr small{width:58px;font-size:11px;font-weight:600;letter-spacing:.06em;text-transform:uppercase;color:var(--mu)}
.cr b{flex:1;font-size:14px;font-weight:500}
.cr.on{background:var(--up);border-color:#353b42;box-shadow:inset 2px 0 0 var(--ac)}
.cr.on small,.cr.on svg{color:var(--ac)}
.cabb{display:flex;gap:8px;margin-top:2px}
.cabb .btn{flex:1;justify-content:center;height:32px;font-size:12px}
.cabb .btn.on{border-color:var(--ac);color:var(--ac)}
/* gaveta */
.gav{display:flex;padding:0 28px;align-items:center;gap:34px}
.gh{width:250px;display:flex;flex-direction:column;gap:14px}
.gt{display:flex;align-items:center;gap:12px}
.gt h2{font-size:22px;font-weight:600;letter-spacing:-.01em}
.on-pill{display:flex;align-items:center;gap:6px;font-size:11px;font-weight:700;letter-spacing:.06em;text-transform:uppercase;color:var(--ok);border:1px solid #1f5c43;background:#11261e;border-radius:20px;padding:4px 10px}
.on-pill i{width:7px;height:7px;border-radius:50%;background:var(--ok)}
.modos{display:grid;grid-template-columns:1fr 1fr;gap:4px;background:var(--bg);padding:4px;border-radius:7px}
.modos b{height:30px;display:flex;align-items:center;justify-content:center;border-radius:4px;font-size:13px;font-weight:500;color:var(--tx2)}
.modos b.on{background:var(--ac);color:#06131f;font-weight:600}
.gk{flex:1;display:flex;justify-content:space-between;border-left:1px solid var(--ln);padding-left:34px}
.gk .kl{font-size:13px;color:var(--tx)}
.gk .kn{font-size:14px}
/* patches */
.pat{display:flex;gap:8px;padding:12px}
.slot{flex:1;border:1px solid var(--ln);border-radius:6px;padding:10px 12px;display:flex;flex-direction:column;justify-content:space-between;background:var(--bg)}
.slot i{font:500 12px JBM;color:var(--mu);font-style:normal}
.slot b{font-size:14px;font-weight:600}
.slot.vazio{background:none;border-style:dashed}
.slot.vazio b{color:var(--mu);font-weight:400}
.slot.sel{background:var(--acf);border-color:var(--ac)}
.slot.sel i{color:var(--ac)}
.slot.save{flex:.8;align-items:center;justify-content:center;border-style:dashed}
.slot.save b{font-weight:500;color:var(--tx2)}
/* rodapé */
.meter.w{width:150px}.meter.w2{width:80px}.meter.w2 i{background:var(--tx2)}
.esp{flex:1}
.looper{width:300px;height:36px;border:1px solid var(--ln);border-radius:6px;background:var(--pn);display:flex;align-items:center;gap:10px;padding:0 12px 0 8px}
.looper .play{width:22px;height:22px;border-radius:50%;border:1.5px solid var(--tx2);position:relative}
.looper .play:after{content:"";position:absolute;left:8px;top:5.5px;border-left:7px solid var(--tx2);border-top:4.5px solid transparent;border-bottom:4.5px solid transparent}
.looper b{font-size:13px;font-weight:600}
.lt{flex:1;height:3px;border-radius:2px;background:var(--up2)}
.looper span{font:500 12px JBM;color:var(--tx2)}
'''
def pedal(nome, ligado, cor, fam):
    n = nome.capitalize() if nome != 'EQ' else 'EQ'
    return '%s<span class="st">%s</span><span class="nm">%s</span><i class="bar"></i>' % (icone(nome, 26), 'ON' if ligado else 'OFF', n)
def amp(ek='num', ds=(74, 60, 50)):   # ek = tipo de botão rotativo; ds = diâmetros (principal, normal, pequeno)
    seg = ''.join('<b class="%s"><i></i>%s</b>' % ('on' if c == 'Crunch' else '', c) for c in ('Clean', 'Crunch', 'Lead'))
    ks = ''
    for n, v, val in AMP_KNOBS:
        pri = n in ('Drive', 'Master'); sec = n == 'Gate'
        ks += kbloco(ek, n, v, val, ds[0] if pri else (ds[2] if sec else ds[1]), 'pri' if pri else ('sec' if sec else ''))
    return ('<div class="z amp box"><div class="seg">%s</div><div class="modelo"><div><small>Amp · NAM model</small><strong>Brit 59 4x12</strong><em>Crunch · 48 kHz · calibrated</em></div><span class="nav">‹</span><span class="nav">›</span></div><div class="aks">%s</div></div>' % (seg, ks))
def cab():
    alt = '<svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.6"><rect x="3.5" y="3.5" width="17" height="17" rx="2.5"/><circle cx="12" cy="12" r="4.6"/><circle cx="12" cy="12" r="1.3"/></svg>'
    rs = ''.join('<div class="cr %s">%s<small>%s</small><b>%s</b></div>' % ('on' if i == SEL_CAB else '', alt, c, ir) for i, (c, ir) in enumerate(CABS))
    return '<div class="z cab box"><div class="cabh"><b>Cabinet</b><span><i></i>ON</span></div>%s<div class="cabb"><div class="btn">Choose IR</div><div class="btn">Import IR</div><div class="btn on">Per channel</div></div></div>' % rs
corpo = topo('#e8eaed', 'arc') + lado() + amp() + filas(pedal) + cab() + gaveta('num', 72) + patches() + rodape()
escreve('d1', pagina('D1 Grafite', F, CSS, corpo))
