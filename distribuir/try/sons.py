#!/usr/bin/env python3
# Tonedraw - faz os sons da página «Try the interface» (distribuir/site/try/som/): a mesma frase de guitarra passada
# pelo programa verdadeiro em cada combinação de canal e de pedais, para a página tocar o do estado em que está.
#   python3 distribuir/try/sons.py build/linux/BactoneTeste <DI.wav> <pasta dos modelos livres>
# A DI e os modelos NÃO estão no git (a DI é do utilizador; os modelos são os livres do instalador): só vão para o
# site os mp3 já feitos, que ele ouviu e aprovou. Precisa do ffmpeg, do numpy e do scipy.
# Cada som: a frase duas vezes de seguida e fica a segunda (com as caudas do delay e da reverb da primeira), para
# dar a volta sem se notar. O volume de cada canal acerta-se pelo som sem pedais; os pedais ficam como saem.
import itertools, json, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from scipy.io import wavfile

BT, DI, MODELOS = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SAIDA = os.path.join(RAIZ, 'distribuir', 'site', 'try', 'som')
AMP = os.path.join(MODELOS, 'NAM', 'Tone3000 (livres)', 'Amplificadores')
IR = os.path.join(MODELOS, 'IR', 'Tone3000 (livres)', 'Mesa Boogie 2x12 Vintage 30 - Dark Days', 'DarkDays-Mesa2x12-V30_MIX_Balanced.wav')
CANAIS = ['Orange TH100/021000ETH100Clean100WMV6.nam', 'Custom Built 1968 KT66 Plexi/Plexi-red-high-nfb-hi-channel-0.007ESR.nam', 'Cali High Gain/Cali High Gain.nam']
PEDAIS = [('OCTAVER', 'oct_on'), ('OVERDRIVE', 'od_on'), ('CHORUS', 'chorus_on'), ('TREMOLO', 'trem_on'), ('DELAY', 'delay_on'), ('REVERB', 'reverb_on')]
CALADOS = ['comp_on', 'nam_on', 'boost_on', 'geq_on']   # na página ligam-se, mas não entram nos sons
ALVO_DB = -20.0     # o som sem pedais de cada canal (RMS)
TETO = 0.89         # nenhum som passa disto (-1 dB)
TMP = tempfile.mkdtemp()

sr, di = wavfile.read(DI)
assert di.ndim == 1, 'a DI tem de ser mono'
di = di.astype(np.float32) / (1.0 if di.dtype.kind == 'f' else float(np.iinfo(di.dtype).max))
n = len(di)
wavfile.write(os.path.join(TMP, 'di2.wav'), sr, np.concatenate([di, di]).astype(np.float32))

def nome(canal, bits):
    return f'c{canal}-' + ''.join(str(b) for b in bits)

def rende(tarefa):
    canal, bits = tarefa
    wav = os.path.join(TMP, nome(canal, bits) + '.wav')
    args = [f'{p}={b}' for (_, p), b in zip(PEDAIS, bits)] + [f'{p}=0' for p in CALADOS]
    cmd = ['bash', '-c', 'ulimit -s 16384; exec "$@"', '-', BT, '--processa', os.path.join(TMP, 'di2.wav'), wav, 'amp=0',
           'nam:' + os.path.join(AMP, CANAIS[canal]), 'ir:' + IR] + args
    subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300, check=True)
    r, x = wavfile.read(wav)
    x = x.astype(np.float64) / (1.0 if x.dtype.kind == 'f' else float(np.iinfo(x.dtype).max))
    assert r == sr and len(x) >= 2 * n
    os.remove(wav)
    return tarefa, x[n:2 * n]          # a segunda volta

tarefas = [(c, bits) for c in range(len(CANAIS)) for bits in itertools.product((0, 1), repeat=len(PEDAIS))]
with ThreadPoolExecutor(max_workers=3) as ex:
    sons = dict(ex.map(rende, tarefas))

os.makedirs(SAIDA, exist_ok=True)
for f in os.listdir(SAIDA):
    os.remove(os.path.join(SAIDA, f))
resumo = []
for c in range(len(CANAIS)):
    seco = sons[(c, (0,) * len(PEDAIS))]
    ganho = 10 ** (ALVO_DB / 20) / np.sqrt(np.mean(seco ** 2))
    pico = max(np.abs(sons[(c, b)]).max() for (cc, b) in sons if cc == c)
    ganho = min(ganho, TETO / pico)
    resumo.append(f'canal {c}: ganho {20 * np.log10(ganho):+.1f} dB, pico do mais alto {pico * ganho:.2f}')
    for (cc, bits), x in sons.items():
        if cc != c:
            continue
        y = (x * ganho).astype(np.float32)
        wav = os.path.join(TMP, 'x.wav')
        wavfile.write(wav, sr, y)
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', wav, '-ar', '44100', '-codec:a', 'libmp3lame', '-b:a', '64k', '-joint_stereo', '1',
                        os.path.join(SAIDA, nome(c, bits) + '.mp3')], check=True)
json.dump({'volta': n / sr, 'pedais': [p for p, _ in PEDAIS], 'canais': len(CANAIS)}, open(os.path.join(SAIDA, 'som.json'), 'w'), separators=(',', ':'))
total = sum(os.path.getsize(os.path.join(SAIDA, f)) for f in os.listdir(SAIDA))
print('\n'.join(resumo))
print(f'{len(tarefas)} sons de {n / sr:.2f} s, {total // 1024} KB, em {SAIDA}')
