# Os materiais dos amps, feitos por contas (sem fotografias de ninguém): tolex, panos de grelha, chapa furada
# e metal escovado. Cada um sai num mosaico que se repete sem costura.
import os
import numpy as np
from PIL import Image
os.makedirs('tex', exist_ok=True)
N = 512
rng = np.random.default_rng(11)
fx = np.fft.fftfreq(N)[:, None]; fy = np.fft.fftfreq(N)[None, :]

def suave(sx, sy=None, seed=None):
    """Ruído branco alisado (gaussiano), periódico: serve de relevo."""
    r = (np.random.default_rng(seed) if seed is not None else rng).standard_normal((N, N))
    sy = sx if sy is None else sy
    F = np.fft.fft2(r) * np.exp(-2 * (np.pi ** 2) * ((sy * fx) ** 2 + (sx * fy) ** 2))
    o = np.real(np.fft.ifft2(F)); return o / o.std()

def luz(h, forca=1.0, dx=-0.35, dy=-0.9):
    """Luz rasante de cima e um pouco da esquerda sobre o relevo h."""
    gy = np.roll(h, -1, 0) - np.roll(h, 1, 0); gx = np.roll(h, -1, 1) - np.roll(h, 1, 1)
    return np.clip(0.5 + forca * (dx * gx + dy * gy), 0, 1)

def cor(base, s, claro=None, k=0.55):
    base = np.array(base, float)[None, None, :]
    c = base * (1 - k + 2 * k * s[..., None])
    if claro is not None:
        e = np.clip((s - 0.72) / 0.28, 0, 1)[..., None] ** 2
        c = c * (1 - e) + np.array(claro, float)[None, None, :] * e
    return np.clip(c, 0, 255).astype(np.uint8)

def grava(nome, a):
    Image.fromarray(a).save(f'tex/{nome}.png')

# ---- tolex: couro de grão miúdo (dois tamanhos de grão) com luz rasante
def tolex(nome, base, claro, seed, grao=2.6, forca=1.25):
    h = suave(grao, seed=seed) + 0.45 * suave(grao * 0.45, seed=seed + 1) + 0.25 * suave(grao * 3, seed=seed + 2)
    h = np.tanh(h * 0.9)                       # grãos achatados, com vales estreitos
    s = luz(h, forca) * 0.85 + 0.15 * (0.5 + 0.5 * np.tanh(h))
    grava(nome, cor(base, s, claro, 0.5))
tolex('tolex-preto', (30, 30, 32), (96, 96, 100), 3, forca=0.95)
tolex('tolex-castanho', (88, 56, 35), (150, 106, 74), 5, grao=2.9, forca=0.8)
tolex('tolex-creme', (214, 200, 166), (246, 240, 222), 7, grao=2.9, forca=0.9)

# ---- pano de grelha: fios tecidos (um por cima, um por baixo), cada fio com a sua cor
def pano(nome, passo, cor_fio, seed, brilho=0.55, fundo=(12, 10, 8)):
    r = np.random.default_rng(seed)
    y, x = np.mgrid[0:N, 0:N]
    n = N // passo
    cu = (x % passo) / passo; cv = (y % passo) / passo          # posição dentro do fio
    iu = (x // passo) % n; iv = (y // passo) % n
    perfil = lambda t: np.sin(np.pi * t) ** 0.8                   # o fio é redondo: claro ao meio
    cima_urd = ((iu + iv) % 2 == 0)                               # a urdidura (vertical) passa por cima?
    # ondulação: o fio que vai por cima é mais claro a meio da passagem
    a_urd = perfil(cu) * (0.55 + 0.45 * np.sin(np.pi * cv)); a_tra = perfil(cv) * (0.55 + 0.45 * np.sin(np.pi * cu))
    c_urd = cor_fio('u', iu, r); c_tra = cor_fio('t', iv, r)     # cores por fio (n x 3)
    img = np.where(cima_urd[..., None], c_urd[iu] * a_urd[..., None], c_tra[iv] * a_tra[..., None])
    img = img * (1 - brilho) + img * brilho * (0.6 + 0.8 * np.where(cima_urd, a_urd, a_tra)[..., None])
    img += (suave(1.2, seed=seed + 9) * 5)[..., None]             # pelo do fio
    img = np.maximum(img, np.array(fundo, float)[None, None, :] * 0.0)
    grava(nome, np.clip(img, 0, 255).astype(np.uint8))

def fio_trigo(qual, i, r):
    n = len(np.unique(i)); n = max(n, int(i.max()) + 1)
    base = np.tile(np.array([[214, 184, 128]], float), (n, 1)) + r.normal(0, 9, (n, 1)) * np.array([[1, 0.9, 0.7]])
    if qual == 't':                                               # na trama: um fio castanho de três em três
        base[::3] = np.array([150, 108, 62]) + r.normal(0, 8, (len(base[::3]), 1))
    else:
        base[1::4] = np.array([236, 214, 164]) + r.normal(0, 6, (len(base[1::4]), 1))
    return base
pano('pano-trigo', 8, fio_trigo, 21)

def fio_sal(qual, i, r):
    n = int(i.max()) + 1
    base = np.tile(np.array([[38, 38, 40]], float), (n, 1)) + r.normal(0, 4, (n, 1))
    if qual == 't':
        base[::2] = np.array([138, 135, 126]) + r.normal(0, 12, (len(base[::2]), 1))   # fios claros alternados
    else:
        base[::4] = np.array([96, 94, 88]) + r.normal(0, 8, (len(base[::4]), 1))
    return base
pano('pano-sal', 16, fio_sal, 31, brilho=0.5)

def fio_preto(qual, i, r):
    n = int(i.max()) + 1
    return np.tile(np.array([[46, 46, 50]], float), (n, 1)) + r.normal(0, 5, (n, 1))
pano('pano-preto', 8, fio_preto, 41, brilho=0.6)

# ---- metal escovado: riscos compridos na horizontal
def escovado(nome, base, amp, seed, claro=None):
    r = np.random.default_rng(seed)
    t = np.zeros((N, N))
    for larg, peso in ((180, 1.0), (48, 0.6), (9, 0.25)):
        n = r.standard_normal((N, N + larg)); c = np.cumsum(n, axis=1)
        t += peso * (c[:, larg:] - c[:, :-larg]) / np.sqrt(larg)
    t += 0.6 * r.standard_normal((N, 1))
    t = (t - t.mean()) / t.std()
    # para repetir sem costura na horizontal, mistura as pontas
    m = 40; w = np.linspace(0, 1, m)[None, :]
    t[:, :m] = t[:, :m] * w + t[:, -m:][:, ::-1][:, ::-1] * 0 + (1 - w) * np.roll(t, m, 1)[:, :m]
    c = np.array(base, float)[None, None, :] + (t * amp)[..., None] * np.array([1, 0.97, 0.9])[None, None, :]
    grava(nome, np.clip(c, 0, 255).astype(np.uint8))
escovado('metal-ouro', (201, 163, 86), 9, 51)
escovado('metal-preto', (30, 31, 34), 4.5, 52)
escovado('metal-aco', (150, 154, 160), 9, 53)
escovado('metal-latao', (176, 140, 74), 8, 54)

# ---- esmalte marfim: liso, com um pico muito fino
e = np.array([236, 226, 198], float)[None, None, :] + (suave(0.7, seed=61) * 1.6 + suave(6, seed=62) * 1.2)[..., None]
grava('esmalte-marfim', np.clip(e, 0, 255).astype(np.uint8))

# ---- chapa furada: furos redondos desalinhados; o que está por trás vê-se pelos furos (alfa)
def furada(nome, passo, raio, seed):
    y, x = np.mgrid[0:N, 0:N].astype(float)
    py = passo * 0.866
    linha = np.floor(y / py); cx = (x + (linha % 2) * passo / 2) % passo - passo / 2; cy = y % py - py / 2
    d = np.hypot(cx, cy)
    furo = np.clip((raio - d) / 1.2 + 0.5, 0, 1)                 # 1 dentro do furo
    aro = np.clip(1 - np.abs(d - raio - 1.0) / 1.6, 0, 1)        # o rebordo do furo apanha luz em cima
    sombra = np.clip(-cy / raio, -1, 1)
    t = suave(40, 0.8, seed=seed) * 3
    g = 34 + t + 26 * aro * (0.5 + 0.5 * sombra) - 10 * aro * (0.5 - 0.5 * sombra)
    rgb = np.stack([g, g, g * 1.04], -1)
    a = 255 * (1 - furo)
    Image.fromarray(np.dstack([np.clip(rgb, 0, 255), a]).astype(np.uint8), 'RGBA').save(f'tex/{nome}.png')
furada('chapa-furada', 512 / 24, 512 / 24 * 0.33, 71)
print('feito')
