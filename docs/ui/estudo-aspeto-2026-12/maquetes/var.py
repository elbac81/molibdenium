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
CORES += (' .slot.sel{background:radial-gradient(ellipse at 50% 40%,#ffffff 0%,#f1f4f8 55%,#d9dee5 100%);border-color:#fff;'
          'box-shadow:0 0 0 1px rgba(255,255,255,.9),0 0 12px rgba(235,243,255,.65),0 0 30px rgba(210,225,255,.30),inset 0 0 8px rgba(255,255,255,.9)}'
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
