# Variantes baratas para a página das misturas.
import d1, d6
from base import *
# D1c: Grafite com as cores próprias dos pedais (ícone, estado e barra).
escreve('d1c', pagina('D1c Grafite com cores', d1.F, d1.CSS + '''
.ped.on .ico,.ped.on .st{color:var(--pc)}
.ped.on .bar{background:var(--pc)}
.ped.sel{outline-color:var(--tx)}
''', d1.corpo))
# D6i: Desenho com letra normal no texto e mono só nos números.
FI = d6.F + fonte('inter', 'Inter', [400, 500, 600])
escreve('d6i', pagina('D6i Desenho com Inter', FI, d6.CSS + '''
body{font-family:Inter,sans-serif}
.it,.slot b,.btn,.tabs b,.busca,.modelo strong,.gt h2,.modos b,.cr b,.looper b{font-family:Inter,sans-serif;letter-spacing:0}
''', d6.corpo))
# D6bi: o mesmo em grafite, sem grelha (para a tela de design).
escreve('d6bi', pagina('D6bi Desenho em grafite com Inter', FI, d6.CSSB + '''
body{font-family:Inter,sans-serif}
.it,.slot b,.btn,.tabs b,.busca,.modelo strong,.gt h2,.modos b,.cr b,.looper b{font-family:Inter,sans-serif;letter-spacing:0}
''', d6.corpo))

# ---------- Grafite com cores, com quatro tipos de botão rotativo à escolha (16/12/2026) ----------
# a = anel com o número dentro (o do Grafite); b = disco com ponteiro (o do Vidro 2.0);
# c = botão de aparelho, com volume e escala; d = coroa de luzes à volta de uma tampa.
CORES = '.ped.on .ico,.ped.on .st{color:var(--pc)} .ped.on .bar{background:var(--pc)} .ped.sel{outline-color:var(--tx)}'
# O patch ativo quase branco e com brilho, como um LED aceso (pedido do utilizador, 16/12/2026).
CORES += (' .slot.sel{background:radial-gradient(ellipse at 50% 40%,#f4f6f9 0%,#e6e9ee 60%,#d3d8df 100%);border-color:#eef1f4;'
          'box-shadow:0 0 6px rgba(235,243,255,.30),0 0 14px rgba(210,225,255,.10),inset 0 0 6px rgba(255,255,255,.6)}'
          ' .slot.sel b{color:#101317} .slot.sel i{color:#525a63}')
# Com o ponteiro, o valor deixa de caber dentro do botão: passa para baixo do nome.
VALOR = ('.kb-w{gap:3px} .kb-w .kb{margin-bottom:3px}'
         ' .kv{display:block;font:500 12px JBM,monospace;color:var(--tx2);font-variant-numeric:tabular-nums}'
         ' .kb-w.pri .kv{font-size:13px;font-weight:700;color:var(--tx)} .kb-w.zero .kv{color:var(--mu)}'
         ' .gk .kv{font-size:13px;color:var(--tx)}')
DEFS_HW = ('<radialGradient id="gk1" cx="36%" cy="28%" r="82%"><stop offset="0" stop-color="#59616a"/><stop offset=".55" stop-color="#262b31"/><stop offset="1" stop-color="#0c0e10"/></radialGradient>'
           '<linearGradient id="gk2" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3c434b"/><stop offset="1" stop-color="#1a1e22"/></linearGradient>')
def grafite_k(nome, titulo, ek, ds, dg, css='', defs=''):
    corpo = topo('#e8eaed', ek) + lado() + d1.amp(ek, ds) + filas(d1.pedal) + d1.cab() + gaveta(ek, dg) + patches() + rodape()
    escreve(nome, pagina(titulo, d1.F, d1.CSS + CORES + css, corpo, defs))
grafite_k('d1ka', 'Grafite com cores · anel com número', 'num', (74, 60, 50), 72)
grafite_k('d1kb', 'Grafite com cores · disco com ponteiro', 'arc', (70, 56, 46), 66, VALOR)
grafite_k('d1kc', 'Grafite com cores · botão de aparelho', 'hw', (74, 60, 50), 72, VALOR + ' :root{--ktick:#6f7780;--kpont:#f2f4f6}', DEFS_HW)
grafite_k('d1kd', 'Grafite com cores · coroa de luzes', 'led', (74, 60, 50), 72, VALOR + ' :root{--trk:#30363d}')

# ---------- O mesmo com o painel lateral fechado (16/12/2026) ----------
# Fica uma tira com «›» para abrir, os separadores na vertical e o preset que está a tocar;
# tudo o resto chega-se à esquerda e ganha a largura. Os pedais espaçam-se mais.
import base
FECHADO = (' .lado.fech{width:52px;padding:10px 0 12px;align-items:center;gap:12px}'
           ' .abre{font-style:normal;font-size:18px;color:var(--tx2);width:34px;height:34px;border:1px solid var(--ln);border-radius:6px;display:flex;align-items:center;justify-content:center}'
           ' .vt{display:flex;flex-direction:column;gap:3px;background:var(--bg);border-radius:6px;padding:3px}'
           ' .vt b,.vp{writing-mode:vertical-rl;transform:rotate(180deg)}'
           ' .vt b{font-size:12px;font-weight:600;padding:10px 7px;border-radius:4px;color:var(--mu)}'
           ' .vt b.on{background:var(--up2);color:var(--tx)}'
           ' .vp{margin-top:auto;font-size:13px;font-weight:600;color:var(--tx);padding:12px 6px;border-radius:5px;background:var(--acf);box-shadow:inset 0 -2px 0 var(--ac)}'
           ' .amp{left:87px;width:1488px} .rl{left:86px} .add{left:845px}'
           ' .gav,.pat,.rod{left:82px;width:1498px}')
def lado_fechado():
    return ('<div class="z lado fech box"><i class="abre">›</i><div class="vt"><b class="on">Presets</b><b>NAM</b><b>IR</b></div>'
            '<div class="vp">%s</div></div>' % PRESETS[SEL_PRESET])
def grafite_fechado(nome, titulo, ek, ds, dg, css='', defs=''):
    antes = base.PX
    base.PX = [125 + 180 * k for k in range(5)]
    corpo = topo('#e8eaed', ek) + lado_fechado() + d1.amp(ek, ds) + filas(d1.pedal) + d1.cab() + gaveta(ek, dg) + patches() + rodape()
    base.PX = antes
    escreve(nome, pagina(titulo, d1.F, d1.CSS + CORES + css + FECHADO, corpo, defs))
grafite_fechado('d1ka-f', 'Grafite com cores · anel com número · painel fechado', 'num', (74, 60, 50), 72)
grafite_fechado('d1kc-f', 'Grafite com cores · botão de aparelho · painel fechado', 'hw', (74, 60, 50), 72, VALOR + ' :root{--ktick:#6f7780;--kpont:#f2f4f6}', DEFS_HW)

# ---------- Para a entrevista antes de passar ao programa (16/12/2026) ----------
# O que o programa de hoje tem e a maquete não: o fundo de madeira, a letra Rajdhani e a tira vermelha grossa.
import base64, os
_mad = base64.b64encode(open(os.path.join(AQUI, '../../../../Source/Pedais/fundo_madeira.jpg'), 'rb').read()).decode()
MADEIRA = (' body{background:linear-gradient(rgba(0,0,0,.8),rgba(0,0,0,.8)),url(data:image/jpeg;base64,%s) center/cover}'
           ' .tlogo{background:var(--pn);border:1px solid var(--ln)}' % _mad)
FR = d1.F + fonte('rajdhani', 'Rajdhani', [500, 600, 700])
RAJ = ' *{font-family:Rajdhani,sans-serif !important} body{font-size:14px} .it,.btn,.slot b,.cr b{font-size:15px} .kl{font-size:13px}'
VERMELHA = ' .ped.on .bar{background:#e5383b;height:6px}'
def grafite_x(nome, titulo, css, f=None):
    corpo = topo('#e8eaed', 'num') + lado() + d1.amp('num', (74, 60, 50)) + filas(d1.pedal) + d1.cab() + gaveta('num', 72) + patches() + rodape()
    escreve(nome, pagina(titulo, f or d1.F, d1.CSS + CORES + css, corpo))
grafite_x('e-madeira', 'Grafite sobre a madeira', MADEIRA)
grafite_x('e-rajdhani', 'Grafite com a letra Rajdhani', RAJ, FR)
grafite_x('e-vermelha', 'Grafite com a tira vermelha', VERMELHA)

# ---------- Final, com as respostas da entrevista (16/12/2026) ----------
# Fundo liso, letra Rajdhani, tira vermelha grossa nos pedais ligados, botão de aparelho de origem
# (o anel com número fica à escolha nas Definições), patch ativo como um LED.
corpo = topo('#e8eaed', 'hw') + lado() + d1.amp('hw', (74, 60, 50)) + filas(d1.pedal) + d1.cab() + gaveta('hw', 72) + patches() + rodape()
escreve('final', pagina('Grafite com cores · final', FR, d1.CSS + CORES + VALOR + ' :root{--ktick:#6f7780;--kpont:#f2f4f6}' + RAJ + VERMELHA, corpo, DEFS_HW))
