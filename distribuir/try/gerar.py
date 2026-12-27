#!/usr/bin/env python3
# Tonedraw - faz as imagens da página «Try the interface» do site (distribuir/site/try/), tiradas do programa verdadeiro.
#   python3 distribuir/try/gerar.py build/linux/BactoneTeste
# O programa de testes fotografa o Palco em cada estado (--captura) e diz onde está cada coisa (--mapa); daqui saem
# a imagem de base, um recorte de cada pedal (ligado/desligado, aberto ou não), a gaveta de cada pedal, o amp de cada
# canal, o separador BACKING TRACKS e o ecrã de juntar um pedal, mais o dados.json com as zonas onde se toca.
# Correr a cada versão que mude o aspeto (precisa do Pillow e das letras do site: TONEDRAW_LETRAS, como nas capturas).
import json, os, subprocess, sys, tempfile
from PIL import Image, ImageChops

BT = os.path.abspath(sys.argv[1])
RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SAIDA = os.path.join(RAIZ, 'distribuir', 'site', 'try')
IMG = os.path.join(SAIDA, 'img')
W, H = 1600, 940
ON = {'COMPRESSOR': 'comp_on', 'OCTAVER': 'oct_on', 'OVERDRIVE': 'od_on', 'PEDAL NAM': 'nam_on', 'BOOST': 'boost_on',
      'EQ': 'geq_on', 'CHORUS': 'chorus_on', 'TREMOLO': 'trem_on', 'DELAY': 'delay_on', 'REVERB': 'reverb_on'}
NOMES = {'COMPRESSOR': 'Compressor', 'OCTAVER': 'Octaver', 'OVERDRIVE': 'Overdrive', 'PEDAL NAM': 'NAM Pedal', 'BOOST': 'Boost',
         'EQ': 'EQ', 'CHORUS': 'Chorus', 'TREMOLO': 'Tremolo', 'DELAY': 'Delay', 'REVERB': 'Reverb'}
DE_ORIGEM = ['COMPRESSOR', 'OVERDRIVE', 'CHORUS', 'DELAY', 'REVERB']   # os ligados ao abrir a página
TMP = tempfile.mkdtemp()
os.makedirs(IMG, exist_ok=True)
for f in os.listdir(IMG):
    os.remove(os.path.join(IMG, f))

def captura(nome, *args):
    png, mapa = os.path.join(TMP, nome + '.png'), os.path.join(TMP, nome + '.json')
    cmd = [BT, '--captura', png, str(W), str(H), '--estilo', 'pedaleira', '--lingua', 'en', '--maquete', '--nam-exemplos',
           '--ambiente', 'grafite', '--youtube-falso', 'rig', *args, '--niveis', '-9', '-8', '--mapa', mapa]
    env = dict(os.environ, TONEDRAW_LETRAS=os.environ.get('TONEDRAW_LETRAS', 'Anton|JetBrains Mono'))
    for _ in range(8):   # (o aviso do limitador acende às vezes nas capturas: repete até sair sem ele)
        subprocess.run(['bash', '-c', 'ulimit -s 16384; exec "$@"', '-'] + cmd, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=120, cwd=TMP)
        im = Image.open(png).convert('RGB')
        r, _, b = im.crop((int(W * 0.82), 10, int(W * 0.95), 80)).split()
        if ImageChops.subtract(r, b).getextrema()[1] < 60:
            break
    return im, json.load(open(mapa))

def todos(valor, canal=1):
    args = ['--canal', str(canal)]
    for p in ON.values():
        args += ['--param', f'{p}={valor}']
    return args

def grava(im, nome, q=84):
    im.save(os.path.join(IMG, nome + '.webp'), 'WEBP', quality=q, method=6)

def chave(pedal):
    return pedal.lower().replace(' ', '-')

# --- O Palco: cada pedal aberto, com todos ligados e com todos desligados ---
fotos = {}
mapa = None
ligar = {}   # o ON da gaveta muda de sítio com o nome do pedal
for aberto in ON:
    for v in (0, 1):
        fotos[(aberto, v)], m = captura(f'{chave(aberto)}-{v}', *todos(v), '--abre', aberto)
        mapa = mapa or m
        ligar[aberto] = m['ligar']
base = fotos[('DELAY', 0)]
grava(base, 'base', 82)
for pedal, r in mapa['pedais'].items():
    caixa = (r[0] - 1, r[1] - 1, r[0] + r[2] + 1, r[1] + r[3] + 1)
    outro = 'REVERB' if pedal == 'DELAY' else 'DELAY'
    for v in (0, 1):
        grava(fotos[(outro, v)].crop(caixa), f'p-{chave(pedal)}-{v}')
        grava(fotos[(pedal, v)].crop(caixa), f'p-{chave(pedal)}-{v}-aberto')
        g = mapa['gaveta']
        grava(fotos[(pedal, v)].crop((g[0], g[1], g[0] + g[2], g[1] + g[3])), f'g-{chave(pedal)}-{v}')

# --- O amp e a coluna de cada canal: a faixa que muda entre eles ---
canais = [captura(f'canal-{c}', *todos(0, c), '--abre', 'DELAY')[0] for c in range(3)]
topo = min(r[1] for r in mapa['pedais'].values()) - 2
dif = ImageChops.add(ImageChops.difference(canais[0], canais[1]), ImageChops.difference(canais[0], canais[2])).crop((0, 0, W, topo)).getbbox()
faixa = (dif[0] - 2, dif[1] - 2, dif[2] + 2, dif[3] + 2)
for c in range(3):
    grava(canais[c].crop(faixa), f'canal-{c}')

# --- O separador BACKING TRACKS e o ecrã de juntar um pedal ---
faixas, _ = captura('faixas', '--faixas')
grava(faixas, 'faixas', 82)
_, mj = captura('juntar', '--juntar', '0', 'PHASER')
juntar = {}
for pedal in mj['juntar']['itens']:
    im, m = captura('juntar-' + chave(pedal), '--juntar', '0', pedal)
    grava(im, 'juntar-' + chave(pedal), 80)
    juntar[pedal] = chave(pedal)

dados = {
    'w': W, 'h': H,
    'pedais': [{'id': p, 'chave': chave(p), 'nome': NOMES[p], 'zona': [r[0] - 1, r[1] - 1, r[2] + 2, r[3] + 2], 'ligado': p in DE_ORIGEM, 'ligar': ligar[p]}
               for p, r in mapa['pedais'].items()],
    'gaveta': mapa['gaveta'], 'canais': mapa['canais'],
    'faixaCanal': [faixa[0], faixa[1], faixa[2] - faixa[0], faixa[3] - faixa[1]],
    'abaRig': mapa['abaRig'], 'abaFaixas': mapa['abaFaixas'], 'abaYoutube': mapa['abaYoutube'], 'mais': mapa['mais'][0],
    'juntar': {'itens': mj['juntar']['itens'], 'fechar': mj['juntar'].get('fechar', []), 'imagens': juntar},
}
json.dump(dados, open(os.path.join(SAIDA, 'dados.json'), 'w'), separators=(',', ':'))
total = sum(os.path.getsize(os.path.join(IMG, f)) for f in os.listdir(IMG))
print(f'{len(os.listdir(IMG))} imagens, {total // 1024} KB, em {IMG}')
