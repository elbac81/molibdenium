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
#   python distribuir/modelos-livres.py --api <pasta de saída> [<zip>]
#       Descarrega-os do Tone3000 pela API (chave secreta em TONE3000_KEY) e, com <zip>, faz a cópia
#       para o site. Só serve para fazer essa cópia: o programa e a «Versão» já não usam a API.
#
# A pasta fica com NAM\Tone3000 (livres)\<tipo>\<tone>\*.nam, IR\Tone3000 (livres)\<tone>\*.wav e
# o CREDITOS.txt.
import hashlib, io, json, os, re, sys, time, urllib.error, urllib.request, zipfile

COPIA = 'https://tonedraw.com/download/Tonedraw-Modelos-Livres.zip'

API = 'https://www.tone3000.com/api/v1'
TIPOS = {'amp': 'Amplificadores', 'amp-cab': 'Amplificador e coluna', 'full-rig': 'Amplificador e coluna',
         'pedal': 'Pedais', 'outboard': 'Estúdio', 'experimental': 'Outros', 'cab': 'Colunas'}

def pedido(url, chave, binario=False):
    cab = {'User-Agent': 'Tonedraw-instalador'}
    if url.startswith(API):
        cab['Authorization'] = 'Bearer ' + chave
    for tentativa in range(6):
        time.sleep(0.65)   # a API aceita 100 pedidos por minuto
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers=cab), timeout=90) as r:
                dados = r.read()
                return dados if binario else json.loads(dados)
        except urllib.error.HTTPError as e:
            if e.code == 429 or e.code >= 500:
                time.sleep(15 * (tentativa + 1))
                continue
            raise
        except urllib.error.URLError:
            time.sleep(10)
    raise RuntimeError('Sem resposta: ' + url)

def limpo(nome):
    return re.sub(r'[<>:"/\\|?*\x00-\x1f]+', '_', nome).strip(' .')[:90] or 'modelo'

def pasta_do_tone(saida, tone):
    ir = tone['formato'] == 'ir'
    base = os.path.join(saida, 'IR' if ir else 'NAM', 'Tone3000 (livres)')
    return os.path.join(base, limpo(tone['titulo'])) if ir else os.path.join(base, TIPOS.get(tone['gear'], 'Outros'), limpo(tone['titulo']))

def escreve_creditos(saida, lista):
    creditos = [f"{t['titulo']}\n    autor: {t['autor']} · licença: {t['licenca_nome']}\n    {t['url']}\n" for t in lista['tones']]
    with open(os.path.join(saida, 'CREDITOS.txt'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write('Modelos NAM e IR que vêm com o Tonedraw\n'
                '=======================================\n\n'
                'Descarregados do TONE3000 (https://www.tone3000.com/). Cada um é do seu autor e tem a\n'
                'licença indicada: CC0 1.0 (domínio público, https://creativecommons.org/publicdomain/zero/1.0/)\n'
                'ou CC BY 4.0 (uso livre com o nome do autor, https://creativecommons.org/licenses/by/4.0/).\n'
                'Os ficheiros não foram alterados. Os nomes das marcas são dos respetivos donos e servem só\n'
                'para dizer o que foi capturado.\n\n' + '\n'.join(creditos))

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

def da_api(saida, lista):
    chave = os.environ.get('TONE3000_KEY', '')
    if not chave:
        sys.exit('Falta a chave da API do Tone3000 (TONE3000_KEY).')
    for tone in lista['tones']:
        pasta = pasta_do_tone(saida, tone)
        os.makedirs(pasta, exist_ok=True)
        for m in tone['modelos']:
            destino = os.path.join(pasta, limpo(m['nome']))
            if os.path.exists(destino) and os.path.getsize(destino) == m['bytes']:
                continue
            info = pedido(f"{API}/models/{m['id']}", chave)
            with open(destino, 'wb') as f:
                f.write(pedido(info['model_url'], chave, binario=True))

def main():
    args = sys.argv[1:]
    api = bool(args) and args[0] == '--api'
    if api:
        args = args[1:]
    if not 1 <= len(args) <= (2 if api else 1):
        sys.exit('uso: modelos-livres.py [--api] <pasta de saída> [<zip>]')
    saida = args[0]
    os.makedirs(saida, exist_ok=True)
    lista = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'modelos-livres.json'), encoding='utf-8'))
    (da_api if api else do_site)(saida, lista)
    escreve_creditos(saida, lista)
    maus = confere(saida, lista)
    if maus:
        print('\n'.join('mal: ' + m for m in maus[:20]))
        sys.exit(f'{len(maus)} ficheiros em falta ou diferentes da lista.')
    total = sum(len(t['modelos']) for t in lista['tones'])
    print(f"Pronto: {len(lista['tones'])} tones, {total} ficheiros conferidos.")
    if api and len(args) == 2:
        with zipfile.ZipFile(args[1], 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for raiz, _, ficheiros in os.walk(saida):
                for f in sorted(ficheiros):
                    caminho = os.path.join(raiz, f)
                    z.write(caminho, os.path.relpath(caminho, saida).replace(os.sep, '/'))
        print(f'Cópia para o site: {args[1]} ({os.path.getsize(args[1]) // 1048576} MB)')

if __name__ == '__main__':
    main()
