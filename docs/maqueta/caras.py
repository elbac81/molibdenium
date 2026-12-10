# Maqueta: as caras dos pedais com o fundo escuro dos pedais sem desenho (nomes e desenhos ficam).
import sys, re
import numpy as np
from PIL import Image, ImageFilter, ImageDraw

SRC = '/home/user/molibdenium/Source/Pedais/pedal_%s.jpg'
OUT = '/tmp/claude-0/s/024941170486/scratchpad/maq/cara_%s.png'
W, H = 568, 854          # 2x da arte (284 x 427)
CORPO = 836              # y 418 x 2

def fundo_escuro():
    y = np.arange(H, dtype=np.float32)[:, None] / H
    a = np.array([0x2c, 0x30, 0x38], np.float32)
    b = np.array([0x12, 0x14, 0x17], np.float32)
    d = a[None, None, :] * (1 - y[..., None]) + b[None, None, :] * y[..., None]
    d = np.repeat(d, W, axis=1)
    d[CORPO:] = [0x0a, 0x0b, 0x0d]
    return d

def escovado(semente=7, amp=4.0):
    # Alumínio escovado sem cor nem brilho: ruído esticado na horizontal (duas escalas).
    r = np.random.default_rng(semente)
    t = np.zeros((H, W), np.float32)
    for larg, peso in ((160, 1.0), (40, 0.6)):
        n = r.standard_normal((H, W + larg)).astype(np.float32)
        c = np.cumsum(n, axis=1)
        b = (c[:, larg:] - c[:, :-larg]) / np.sqrt(larg)
        t += peso * b
    t += 0.5 * r.standard_normal((H, 1)).astype(np.float32)   # riscos inteiros
    t /= t.std()
    return t * amp

def caixas(nome):
    # Os discos dos botões e os LED (px 2x), das tabelas do programa.
    txt = open('/home/user/molibdenium/Source/PedaisDesenho.h').read()
    num = r'([\d.]+)f'
    cx = r'\{ ' + ', '.join([num] * 4) + r' \}'
    def bloco(tipo):
        m = re.search(r'%s_%s\[\] = \{(.*?)\n\};' % (tipo, nome), txt, re.S)
        return m.group(1) if m else ''
    discos = [tuple(float(v) * 2 for v in m) for m in re.findall(r'\{ "[^"]*", ' + cx, bloco('botoes'))]
    luzes = [tuple(float(v) * 2 for v in m) for m in re.findall(r'\{ ' + cx + ', 0x', bloco('luzes'))]
    for m in re.findall(r'\{ "[^"]*", ' + cx + ', ' + cx, bloco('chips')):
        luzes.append(tuple(float(v) * 2 for v in m[4:]))
    return discos, luzes

def fundo_local(img, fator=4, tam=21):
    # O fundo de cada sítio: mediana larga numa imagem reduzida, depois aumentada e suavizada.
    p = Image.fromarray(img.astype(np.uint8))
    peq = p.resize((W // fator, H // fator), Image.BILINEAR)
    med = peq.filter(ImageFilter.MedianFilter(tam))
    med = med.resize((W, H), Image.BILINEAR).filter(ImageFilter.GaussianBlur(8))
    return np.asarray(med, np.float32)

def mascara_bordas(nome):
    # 1 onde se pode ter frente; 0 nas bordas (o bisel), nos cantos (parafusos), nos discos dos
    # botões (o botão fica por cima, sem buraco) e nos LED (desenhados à parte).
    m = Image.new('L', (W, H), 0)
    d = ImageDraw.Draw(m)
    d.rounded_rectangle((14, 14, W - 15, CORPO - 12), radius=22, fill=255)
    for cx, cy in ((30, 30), (W - 30, 30), (30, CORPO - 30), (W - 30, CORPO - 30)):
        d.ellipse((cx - 26, cy - 26, cx + 26, cy + 26), fill=0)
    discos, luzes = caixas(nome)
    for (x, y, w, h) in discos:
        cx, cy, r = x + w / 2, y + h / 2, w / 2 * 1.22
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=0)
    for (x, y, w, h) in luzes:
        cx, cy, r = x + w / 2, y + h / 2, w / 2 + 6
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=0)
    return np.asarray(m, np.float32) / 255.0, luzes

CLARO = {   # pedais com letras escuras sobre fundo claro: as letras passam a claras
    'octaver': ((232, 222, 196), False),
    'tremolo': ((226, 230, 236), True),
}

# Onde ficar tudo como está (px 2x): mostradores.
MANTER = {
    'compressor': [(116, 48, 452, 186)],
}

def cara(nome, t0=26.0, t1=78.0):
    img = np.asarray(Image.open(SRC % nome).convert('RGB'), np.float32)
    B = fundo_local(img)
    D = fundo_escuro() + escovado()[..., None]
    borda, luzes = mascara_bordas(nome)
    if nome in CLARO:
        clara, acentos = CLARO[nome]
        lum = img @ [0.3, 0.59, 0.11]
        lb = B @ [0.3, 0.59, 0.11]
        esc = np.clip((lb - lum - 18.0) / 60.0, 0, 1)
        croma = img.max(2) - img.min(2)
        cor = np.clip((croma - 40.0) / 50.0, 0, 1) if acentos else np.zeros_like(lum)
        a = np.maximum(esc, cor) * borda
        F = np.array(clara, np.float32)[None, None, :] * (1 - cor[..., None]) + img * cor[..., None]
        out = D * (1 - a[..., None]) + F * a[..., None]
    else:
        dist = np.sqrt(((img - B) ** 2).sum(2))
        a = np.clip((dist - t0) / (t1 - t0), 0, 1)
        for (x0, y0, x1, y1) in MANTER.get(nome, []):
            a[y0:y1, x0:x1] = 1.0
        a *= borda
        # Onde é frente fica a cor original; nas orlas troca-se o fundo velho pelo novo.
        out = img + (1 - a[..., None]) * (D - B)
        out = np.where(a[..., None] > 0, out, D)
    out = np.clip(out, 0, 255).astype(np.uint8)
    im = Image.fromarray(out)
    if nome == 'boost':
        im = boost_sem_focus(im, D)
    sob = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    ds = ImageDraw.Draw(sob)
    # Os LED apagados: um buraco escuro com um aro ténue.
    for (x, y, w, h) in luzes:
        cx, cy, r = x + w / 2, y + h / 2, w / 2 + 1
        ds.ellipse((cx - r - 1.5, cy - r - 1.5, cx + r + 1.5, cy + r + 1.5), fill=(255, 255, 255, 22))
        ds.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(6, 7, 8, 255))
    # O contorno claro dos pedais sem desenho.
    ds.rounded_rectangle((2, 2, W - 3, CORPO), radius=28, outline=(255, 255, 255, 20), width=2)
    im = Image.alpha_composite(im.convert('RGBA'), sob).convert('RGB')
    return im

def boost_sem_focus(im, D):
    # Tira o FOCUS (nome e buraco) e centra o LEVEL e o TONE nos dois terços.
    arr = np.asarray(im).copy()
    y0, y1 = 96, 246
    blocos = []
    for cx in (100, 284, 468):
        blocos.append(arr[y0:y1, cx - 92:cx + 92].copy())
    arr[y0:y1, 14:W - 14] = np.clip(D[y0:y1, 14:W - 14], 0, 255).astype(np.uint8)
    for bl, nx in ((blocos[0], 190), (blocos[1], 378)):
        arr[y0:y1, nx - 92:nx + 92] = bl
    return Image.fromarray(arr)

if __name__ == '__main__':
    nomes = sys.argv[1:] or ['boost', 'chorus', 'compressor', 'delay', 'eq', 'octaver', 'overdrive', 'reverb', 'tremolo']
    for n in nomes:
        cara(n).save(OUT % n)
    lado = Image.new('RGB', (len(nomes) * 290, 430), (40, 40, 44))
    for i, n in enumerate(nomes):
        lado.paste(Image.open(OUT % n).resize((284, 427)), (i * 290 + 3, 1))
    lado.save('/tmp/claude-0/s/024941170486/scratchpad/maq/caras-todas.png')
