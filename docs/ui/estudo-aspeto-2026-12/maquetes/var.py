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
