#!/usr/bin/env python3
# Descarrega do Tone3000 os modelos que vêm no instalador (v0.99; pedido do utilizador: «abrir o
# programa e já ter NAM»). A lista está em modelos-livres.json: só tones com licença CC0 ou CC-BY
# (podem ir no instalador; a CC-BY pede o nome do autor, que vai no CREDITOS.txt) e só a versão
# NAM2 (A2), ou a A1 nos que não têm A2. Os modelos não vão para o git: o fluxo «Versão» corre
# isto com a chave secreta da API (secret TONE3000_KEY) e o montar-zip.ps1 põe-nos no instalador.
#
#   python distribuir/modelos-livres.py <pasta de saída>
#
# A pasta fica com NAM\Tone3000 (livres)\<tipo>\<tone>\*.nam, IR\Tone3000 (livres)\<tone>\*.wav e
# o CREDITOS.txt. O que já lá estiver (com o mesmo tamanho) não se volta a descarregar.
import json, os, re, sys, time, urllib.error, urllib.request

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

def main():
    if len(sys.argv) != 2:
        sys.exit('uso: modelos-livres.py <pasta de saída>')
    chave = os.environ.get('TONE3000_KEY', '')
    if not chave:
        sys.exit('Falta a chave da API do Tone3000 (TONE3000_KEY).')
    saida = sys.argv[1]
    lista = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'modelos-livres.json'), encoding='utf-8'))
    creditos, total = [], 0
    for tone in lista['tones']:
        ir = tone['gear'] == 'cab' or tone.get('formato') == 'ir'
        base = os.path.join(saida, 'IR' if ir else 'NAM', 'Tone3000 (livres)')
        pasta = os.path.join(base, limpo(tone['titulo'])) if ir else os.path.join(base, TIPOS.get(tone['gear'], 'Outros'), limpo(tone['titulo']))
        os.makedirs(pasta, exist_ok=True)
        for m in tone['modelos']:
            destino = os.path.join(pasta, limpo(m['nome']))
            if os.path.exists(destino) and os.path.getsize(destino) == m['bytes']:
                continue
            info = pedido(f"{API}/models/{m['id']}", chave)
            dados = pedido(info['model_url'], chave, binario=True)
            if len(dados) != m['bytes']:
                print(f"aviso: {m['nome']} tem {len(dados)} bytes (esperava {m['bytes']})")
            with open(destino, 'wb') as f:
                f.write(dados)
            total += 1
        creditos.append(f"{tone['titulo']}\n    autor: {tone['autor']} · licença: {tone['licenca_nome']}\n    {tone['url']}\n")
    with open(os.path.join(saida, 'CREDITOS.txt'), 'w', encoding='utf-8', newline='\r\n') as f:
        f.write('Modelos NAM e IR que vêm com o Tonedraw\n'
                '=======================================\n\n'
                'Descarregados do TONE3000 (https://www.tone3000.com/). Cada um é do seu autor e tem a\n'
                'licença indicada: CC0 1.0 (domínio público, https://creativecommons.org/publicdomain/zero/1.0/)\n'
                'ou CC BY 4.0 (uso livre com o nome do autor, https://creativecommons.org/licenses/by/4.0/).\n'
                'Os ficheiros não foram alterados. Os nomes das marcas são dos respetivos donos e servem só\n'
                'para dizer o que foi capturado.\n\n' + '\n'.join(creditos))
    print(f'Pronto: {len(lista["tones"])} tones, {total} ficheiros descarregados agora.')

if __name__ == '__main__':
    main()
