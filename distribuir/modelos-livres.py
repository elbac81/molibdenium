#!/usr/bin/env python3
# Descarrega do Tone3000 os modelos que vêm no instalador (v0.99; pedido do utilizador: «abrir o
# programa e já ter NAM»). A lista está em modelos-livres.json: só tones com licença CC0 ou CC-BY
# (podem ir no instalador; a CC-BY pede o nome do autor, que vai no CREDITOS.txt) e só a versão
# NAM2 (A2), ou a A1 nos que não têm A2. Os modelos não vão para o git.
#
#   python distribuir/modelos-livres.py <pasta de saída>
#       Vai buscar a cópia que está no site (tonedraw.com/download/Tonedraw-Modelos-Livres.zip),
#       confere cada ficheiro pelo SHA-256 da lista e escreve o CREDITOS.txt. É o que o fluxo
#       «Versão» faz; o montar-zip.ps1 põe-nos depois no instalador.
#
# A cópia do site fez-se uma vez (21/12/2026) a partir do Tone3000; o modo que usava a API saiu
# depois (está no histórico do git). Os ficheiros não mudam: a lista tem o SHA-256 de cada um.
#
# A pasta fica com NAM\Tone3000 (livres)\<tipo>\<tone>\*.nam, IR\Tone3000 (livres)\<tone>\*.wav e
# o CREDITOS.txt.
import hashlib, io, json, os, re, sys, time, urllib.error, urllib.request, zipfile

COPIA = 'https://tonedraw.com/download/Tonedraw-Modelos-Livres.zip'

TIPOS = {'amp': 'Amplificadores', 'amp-cab': 'Amplificador e coluna', 'full-rig': 'Amplificador e coluna',
         'pedal': 'Pedais', 'outboard': 'Estúdio', 'experimental': 'Outros', 'cab': 'Colunas'}

def limpo(nome):
    return re.sub(r'[<>:"/\\|?*\x00-\x1f]+', '_', nome).strip(' .')[:90] or 'modelo'

def pasta_do_tone(saida, tone):
    ir = tone['formato'] == 'ir'
    base = os.path.join(saida, 'IR' if ir else 'NAM', 'Tone3000 (livres)')
    return os.path.join(base, limpo(tone['titulo'])) if ir else os.path.join(base, TIPOS.get(tone['gear'], 'Outros'), limpo(tone['titulo']))

def nomes_neutros(lista):
    """Os nomes sem marcas (v1.02; pedido do utilizador): {'NAM': {caminho: nome}, 'IR': {...}}. As pastas dos
    tones também ("caminho/" -> nome), para a árvore da lista. Os ficheiros não mudam: o programa
    mostra estes nomes no lugar dos dos metadados (Biblioteca.cpp, ".nomes-de-origem")."""
    todos = {'NAM': {}, 'IR': {}}
    for tone in lista['tones']:
        if 'neutro' not in tone:
            continue
        parte = 'IR' if tone['formato'] == 'ir' else 'NAM'
        nomes = todos[parte]
        pasta = os.path.relpath(pasta_do_tone('', tone), parte).replace(os.sep, '/')
        nomes[pasta + '/'] = tone['neutro']
        vistos = set()
        for i, m in enumerate(sorted(tone['modelos'], key=lambda m: m['nome'].lower()), 1):
            nome = tone['neutro']
            if len(tone['modelos']) > 1:
                resto = os.path.splitext(m['nome'])[0]
                for de, para in tone.get('tirar', []):
                    resto = re.sub(de, para, resto)
                resto = re.sub(r'\s+', ' ', resto.replace('_', ' ').replace('A1 Conversion', 'A1')).strip(' -')
                nome += ' ' + (resto or str(i))
            if nome in vistos:
                nome += f' ({i})'
            vistos.add(nome)
            nomes[pasta + '/' + limpo(m['nome'])] = nome
    return todos

def escreve_nomes(saida, lista):
    for parte, nomes in nomes_neutros(lista).items():
        with open(os.path.join(saida, parte, '.nomes-de-origem'), 'w', encoding='utf-8', newline='\n') as f:
            f.write(''.join(f'{c}\t{n}\n' for c, n in nomes.items()))

def escreve_creditos(saida, lista):
    creditos = [f"{t['titulo']}\n    autor: {t['autor']} · licença: {t['licenca_nome']}\n    {t['url']}\n" for t in lista['tones']]
    with open(os.path.join(saida, 'CREDITOS.txt'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write('Modelos NAM e IR que vêm com o Tonedraw\n'
                '=======================================\n\n'
                'Descarregados do TONE3000 (https://www.tone3000.com/). Cada um é do seu autor e tem a\n'
                'licença indicada: CC0 1.0 (domínio público, https://creativecommons.org/publicdomain/zero/1.0/)\n'
                'ou CC BY 4.0 (uso livre com o nome do autor, https://creativecommons.org/licenses/by/4.0/).\n'
                'Os ficheiros não foram alterados. No Tonedraw os modelos aparecem com nomes alterados, sem\n'
                'as marcas (os de origem são os títulos em baixo). As marcas são dos respetivos donos, que não\n'
                'têm ligação ao Tonedraw nem o apoiam; servem aqui só para dizer o que foi capturado.\n\n' + '\n'.join(creditos))

def confere(saida, lista):
    """Os ficheiros todos, com o tamanho e o SHA-256 da lista. Devolve os que faltam ou estão mal."""
    maus = []
    for tone in lista['tones']:
        pasta = pasta_do_tone(saida, tone)
        for m in tone['modelos']:
            f = os.path.join(pasta, limpo(m['nome']))
            if not os.path.isfile(f) or os.path.getsize(f) != m['bytes'] or hashlib.sha256(open(f, 'rb').read()).hexdigest() != m['sha256']:
                maus.append(f)
    return maus

def do_site(saida, lista):
    print('A descarregar ' + COPIA)
    dados = None
    for tentativa in range(5):
        try:
            with urllib.request.urlopen(urllib.request.Request(COPIA, headers={'User-Agent': 'Tonedraw-instalador', 'Cache-Control': 'no-cache'}), timeout=600) as r:
                dados = r.read()
            break
        except (urllib.error.URLError, TimeoutError) as e:
            print(f'tentativa {tentativa + 1}: {e}')
            time.sleep(20)
    if dados is None:
        sys.exit('Não deu para descarregar a cópia dos modelos do site.')
    with zipfile.ZipFile(io.BytesIO(dados)) as z:
        for nome in z.namelist():
            destino = os.path.normpath(os.path.join(saida, nome))
            if not destino.startswith(os.path.normpath(saida) + os.sep):
                sys.exit('Caminho estranho no zip: ' + nome)
        z.extractall(saida)

# Os mesmos nomes vão dentro do programa (v1.05): quem o atualiza por ele próprio não recebe a pasta dos modelos.
NO_PROGRAMA = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source', 'NomesDeOrigem.txt')

def nomes_do_programa(lista):
    return ''.join(f'{c}\t{n}\n' for nomes in nomes_neutros(lista).values() for c, n in nomes.items())

def main():
    if sys.argv[1:] == ['--nomes']:
        lista = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'modelos-livres.json'), encoding='utf-8'))
        with open(NO_PROGRAMA, 'w', encoding='utf-8', newline='\n') as f:
            f.write(nomes_do_programa(lista))
        return
    if len(sys.argv) != 2:
        sys.exit('uso: modelos-livres.py <pasta de saída>')
    saida = sys.argv[1]
    os.makedirs(saida, exist_ok=True)
    lista = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'modelos-livres.json'), encoding='utf-8'))
    if open(NO_PROGRAMA, encoding='utf-8').read() != nomes_do_programa(lista):
        sys.exit('Source/NomesDeOrigem.txt não é o da lista: corre modelos-livres.py --nomes')
    do_site(saida, lista)
    escreve_creditos(saida, lista)
    escreve_nomes(saida, lista)
    maus = confere(saida, lista)
    if maus:
        print('\n'.join('mal: ' + m for m in maus[:20]))
        sys.exit(f'{len(maus)} ficheiros em falta ou diferentes da lista.')
    total = sum(len(t['modelos']) for t in lista['tones'])
    print(f"Pronto: {len(lista['tones'])} tones, {total} ficheiros conferidos.")

if __name__ == '__main__':
    main()
