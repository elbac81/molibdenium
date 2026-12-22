#!/usr/bin/env python3
# Folha de audição (v1.03): passa uma DI por cada amp, modo do Overdrive, captura e pedal, acerta todos ao
# mesmo volume e faz uma página para ouvir com auscultadores, trocar de som a meio e escrever o que se achou.
#
#   python3 Testes/folha-audicao.py <BactoneTeste> <DI.wav> <pasta dos modelos> <saída> [início] [fim]
#
# A pasta dos modelos é a do distribuir/modelos-livres.py (NAM/ e IR/). Precisa do ffmpeg. A DI e a saída são do
# utilizador: nunca vão para o git. Os volumes medidos antes de acertar (LUFS) vão na página: um som muito acima
# ou abaixo dos outros do grupo é um volume por acertar no programa.
import concurrent.futures, glob, importlib.util, json, os, re, shutil, statistics, subprocess, sys, tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('modelos', os.path.join(AQUI, '..', 'distribuir', 'modelos-livres.py'))
modelos = importlib.util.module_from_spec(spec); spec.loader.exec_module(modelos)

COLUNA = 'DarkDays-Mesa2x12-V30_MIX_Balanced.wav'
LIMPO = 'All 5s Traditional.nam'
# Ficam de fora: o baixo, o acústico, o power amp sozinho, o gravador de fita e o compressor de estúdio.
FORA = re.compile(r'SVT|VHT 2/90|Fishman|Acoustic Simulator|Tandberg|Studer|1176|HM Demon Mix (0|50)$|Centura \(A1|V2 A1 Conversion$(?<!Compact)')
# Dos que têm muitas posições, uma a meio; aqui as escolhidas à mão.
ESCOLHA = {'Two Rock Studio Signature + OX': LIMPO, 'Two Rock Studio Signature (DI)': 'G5', 'Tone King': 'Lead', 'Blue Voodoo': 'Channel 2',
           'Grindstein': 'HM-2ish', 'Orange TH100': 'Dirty'}
VOZES = ['Suave', 'Médios', 'Transparente', 'Clássico', 'Corte duro', 'Apertado', 'Rato', 'Laranja', 'Setenta', 'Azul', 'Aberto', 'Discreto',
         'Natural', 'Britânica', 'Metal']
BOOSTS = [('Boost a 6 dB', 6), ('Boost a 12 dB', 12), ('Boost a 18 dB', 18)]   # só há um som (v0.50): muda o nível
OUTROS = [('Compressor', 'comp_on=1'), ('Fuzz', 'fuzz_on=1'), ('Octaver Clássico', 'oct_on=1 oct_mode=0'), ('Octaver Moderno', 'oct_on=1 oct_mode=1'),
          ('Pitch, oitava acima', 'pitch_on=1'), ('Auto-wah a subir', 'awah_on=1 awah_dir=0'), ('Auto-wah a descer', 'awah_on=1 awah_dir=1'),
          ('Phaser', 'phaser_on=1'), ('Univibe Chorus', 'univibe_on=1 univibe_mode=0'), ('Univibe Vibrato', 'univibe_on=1 univibe_mode=1'),
          ('Chorus', 'chorus_on=1'), ('Tremolo', 'trem_on=1'), ('Slicer', 'slicer_on=1'), ('Synth', 'synth_on=1'), ('Arpeggiator', 'arp_on=1'),
          ('Delay', 'delay_on=1'), ('Delay ping-pong', 'delay_on=1 delay_mode=1')] \
         + [('Reverb ' + n, f'reverb_on=1 reverb_mode={i}') for i, n in enumerate(['Hall', 'Sala', 'Ambiente', 'Mola', 'Plate', 'Shimmer'])]

def main():
    if len(sys.argv) < 5:
        sys.exit('uso: folha-audicao.py <BactoneTeste> <DI.wav> <modelos> <saída> [início] [fim]')
    programa, di, pasta, saida = map(os.path.abspath, sys.argv[1:5])
    de, ate = (float(sys.argv[5]), float(sys.argv[6])) if len(sys.argv) > 6 else (0.0, 1e9)
    os.makedirs(os.path.join(saida, 'sons'), exist_ok=True)
    lista = json.load(open(os.path.join(AQUI, '..', 'distribuir', 'modelos-livres.json'), encoding='utf-8'))
    nomes = modelos.nomes_neutros(lista)['NAM']
    ficheiro = lambda nome: next(f for f in glob.glob(glob.escape(pasta) + '/**/*', recursive=True) if os.path.basename(f) == nome)
    ir, limpo = ficheiro(COLUNA), ficheiro(LIMPO)

    grupos = {'amps': [], 'od': [('Sem pedal', [f'nam:{limpo}'])], 'capturas': [('Sem pedal', [f'nam:{limpo}'])],
              'boost': [('Sem pedal', [f'nam:{limpo}'])], 'pedais': [('Sem pedal', [f'nam:{limpo}'])]}
    for t in lista['tones']:
        if t['formato'] == 'ir' or FORA.search(t['titulo']) or t['gear'] == 'outboard' and 'MP-1' not in t['titulo'] or t['gear'] == 'experimental':
            continue
        ms = sorted((m['nome'] for m in t['modelos']), key=str.lower)
        chave = next((v for k, v in ESCOLHA.items() if k in t['titulo']), '')
        ms = [m for m in ms if chave in m] or ms
        f = os.path.join(modelos.pasta_do_tone(pasta, t), modelos.limpo(ms[len(ms) // 2]))
        nome = nomes.get(os.path.relpath(f, os.path.join(pasta, 'NAM')).replace(os.sep, '/'), t.get('neutro', t['titulo']))
        if t['gear'] == 'pedal':
            grupos['capturas'].append((nome, [f'nam:{limpo}', 'od_on=1', 'od_voice=15', f'captura:{f}']))
        else:
            com_ir = [] if t['gear'] in ('amp-cab', 'full-rig') else [f'ir:{ir}']
            grupos['amps'].append((nome, [f'nam:{f}'] + com_ir))
    grupos['od'] += [(n, [f'nam:{limpo}', 'od_on=1', f'od_voice={i}']) for i, n in enumerate(VOZES)]
    grupos['boost'] += [(n, [f'nam:{limpo}', 'boost_on=1', f'boost_level={db}']) for n, db in BOOSTS]
    grupos['pedais'] += [(n, [f'nam:{limpo}'] + a.split()) for n, a in OUTROS]

    trabalho = tempfile.mkdtemp(prefix='folha-')
    trecho = os.path.join(trabalho, 'di.wav')
    corta = ['ffmpeg', '-v', 'error', '-y', '-i', di, '-ss', str(de)] + (['-to', str(ate)] if ate < 1e9 else [])
    subprocess.run(corta + ['-af', 'afade=t=in:d=0.02', '-c:a', 'pcm_s24le', trecho], check=True)

    def mede(f):
        t = subprocess.run(['ffmpeg', '-nostats', '-i', f, '-af', 'ebur128=peak=true', '-f', 'null', '-'], capture_output=True, text=True).stderr
        t = t[t.rindex('Summary'):]
        return float(re.search(r'I:\s+(-?[\d.]+|-inf) LUFS', t)[1]), float(re.search(r'Peak:\s+(-?[\d.]+|-inf)', t)[1])

    def faz(item):
        grupo, k, nome, args = item
        f = os.path.join(trabalho, f'{grupo}-{k:02d}.wav')
        # Os caminhos com acentos não passam bem na linha de comandos: usa-se uma cópia.
        for i, a in enumerate(args):
            tipo, _, caminho = a.partition(':')
            if caminho and not caminho.isascii():
                args[i] = tipo + ':' + shutil.copy(caminho, os.path.join(trabalho, f'{grupo}-{k:02d}-{i}{os.path.splitext(caminho)[1]}'))
        r = subprocess.run([programa, '--processa', trecho, f] + args, capture_output=True, text=True)
        if r.returncode != 0:
            sys.exit(f'{nome}: {r.stdout}{r.stderr}')
        lufs, pico = mede(f)
        return {'g': grupo, 'n': nome, 'id': f'{grupo}-{k:02d}', 'f': f, 'lufs': lufs, 'pico': pico}

    tudo = [(g, k, n, a) for g, l in grupos.items() for k, (n, a) in enumerate(l)]
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
        sons = list(ex.map(faz, tudo))
        lufs, pico = mede(trecho)
        sons.insert(0, {'g': 'di', 'n': 'A tua DI, sem amp', 'id': 'di', 'f': trecho, 'lufs': lufs, 'pico': pico})
        # O mesmo volume para todos: o maior a que nenhum passa de -1 dBFS.
        alvo = min(-16.0, min(s['lufs'] - s['pico'] - 1.0 for s in sons if s['g'] != 'di'))
        def grava(s):
            subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', s['f'], '-af', f"volume={min(alvo - s['lufs'], -1.0 - s['pico']):.2f}dB", '-ac', '2',
                            '-c:a', 'libmp3lame', '-b:a', '160k', '-map_metadata', '-1', os.path.join(saida, 'sons', s['id'] + '.mp3')], check=True)
        list(ex.map(grava, sons))
    for g in grupos:
        meio = statistics.median(s['lufs'] for s in sons if s['g'] == g)
        for s in sons:
            if s['g'] == g:
                s['db'] = round(s['lufs'] - meio, 1)
    print(f'alvo {alvo:.1f} LUFS, {len(sons)} sons')
    for s in sons:
        print(f"{s['id']:12} {s['lufs']:6.1f} LUFS  pico {s['pico']:6.1f}  {s.get('db', 0):+5.1f}  {s['n']}")
    dados = json.dumps([{k: s[k] for k in ('g', 'n', 'id', 'db') if k in s} for s in sons], ensure_ascii=False)
    pagina = open(os.path.join(AQUI, 'folha-audicao.html'), encoding='utf-8').read().replace('/*SONS*/[]', dados.replace('</', '<\\/'))
    open(os.path.join(saida, 'index.html'), 'w', encoding='utf-8').write(pagina)
    shutil.rmtree(trabalho)

if __name__ == '__main__':
    main()
