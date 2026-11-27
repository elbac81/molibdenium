#!/usr/bin/env bash
# Tonedraw - publica o site (distribuir/site) no tonedraw.com por FTP.
#
# Corre no GitHub (.github/workflows/site.yml), a cada push para o main que mexa em distribuir/site
# e em "Run workflow". Envia sempre a pasta toda (sao poucos ficheiros: assim um envio que falhe
# ou fique para tras acerta-se no seguinte) e apaga do servidor os ficheiros que sairam do git.
# Nunca toca no resto do servidor: os zips de /download/ nao estao no git e ficam como estao.
#
# Variaveis:
#   FTP_HOST, FTP_USERNAME, FTP_PASSWORD   a conta de FTP do tonedraw.com (secrets do repositorio)
#   ANTES, DEPOIS   os commits de antes e de depois do push: o que saiu entre os dois apaga-se
#   SITE            o endereco publico (por omissao https://tonedraw.com)
#   PUBLICAR_SEM_TLS=1   so para os testes com um servidor de FTP local
set -euo pipefail

SITE="${SITE:-https://tonedraw.com}"
ORIGEM="distribuir/site"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

cd "$(git rev-parse --show-toplevel)"

# --- 1. O que se envia e o que se apaga (caminhos dentro de distribuir/site) -----------------
git -c core.quotepath=off ls-files "$ORIGEM" | sed "s#^$ORIGEM/##" > "$TMP/enviar.txt"
: > "$TMP/apagar.txt"
if [ -n "${ANTES:-}" ] && git cat-file -e "${ANTES}^{commit}" 2>/dev/null; then
  git -c core.quotepath=off diff --no-renames --diff-filter=D --name-only "$ANTES" "${DEPOIS:-HEAD}" -- "$ORIGEM" |
    sed "s#^$ORIGEM/##" > "$TMP/apagar.txt"
fi
# A conta do alojamento (.hostinger) nunca vai; o .htaccess vai por ultimo (se partir o site, ve-se logo).
for lista in enviar apagar; do
  grep -v '^\.hostinger/' "$TMP/$lista.txt" > "$TMP/$lista.limpo" || true
  { grep -v -x '\.htaccess' "$TMP/$lista.limpo" || true; grep -x '\.htaccess' "$TMP/$lista.limpo" || true; } > "$TMP/$lista.txt"
done
if [ ! -s "$TMP/enviar.txt" ] && [ ! -s "$TMP/apagar.txt" ]; then
  echo "Nada do site neste envio."; exit 0
fi
echo "A enviar: $(grep -c . "$TMP/enviar.txt" || true) ficheiro(s); a apagar: $(grep -c . "$TMP/apagar.txt" || true)."

# --- 2. A conta de FTP --------------------------------------------------------------------
if [ -z "${FTP_HOST:-}" ] || [ -z "${FTP_USERNAME:-}" ] || [ -z "${FTP_PASSWORD:-}" ]; then
  echo "::error::Faltam os secrets TONEDRAW_FTP_HOST, TONEDRAW_FTP_USERNAME e TONEDRAW_FTP_PASSWORD (Settings > Secrets and variables > Actions): o site nao foi publicado."
  exit 1
fi
limpo() { printf '%s' "$1" | tr -d '\r\n' | sed -E 's/^[[:space:]]+//; s/[[:space:]]+$//'; }
FTP_HOST=$(limpo "$FTP_HOST" | sed -E 's#^[a-zA-Z]+://##; s#/.*$##')
FTP_USERNAME=$(limpo "$FTP_USERNAME")
FTP_PASSWORD=$(printf '%s' "$FTP_PASSWORD" | tr -d '\r\n')
echo "::add-mask::${FTP_HOST}"

sonda() {
  curl --silent --show-error --max-time 30 --list-only "$@" \
    "ftp://${FTP_HOST}/" --user "${FTP_USERNAME}:${FTP_PASSWORD}" >/dev/null 2>"$TMP/sonda.txt"
}
if [ "${PUBLICAR_SEM_TLS:-}" = "1" ]; then
  if sonda; then CIFRA=""; echo "Ligacao sem cifra (so nos testes)."; else echo "ERRO: o servidor de FTP de teste nao respondeu: $(cat "$TMP/sonda.txt")"; exit 1; fi
elif sonda --ssl-reqd; then CIFRA="--ssl-reqd"; echo "Ligacao cifrada (FTPS)."
elif sonda --ssl-reqd --insecure; then CIFRA="--ssl-reqd --insecure"; echo "Ligacao cifrada (FTPS), sem validar o certificado."
else
  echo "::error::O FTP do tonedraw.com nao aceitou a ligacao: $(cat "$TMP/sonda.txt")"
  echo "  curl 6 = servidor errado; 67 = utilizador ou password errados. Ver os secrets TONEDRAW_FTP_*."
  exit 1
fi
# shellcheck disable=SC2086
ftp() { curl --silent $CIFRA --max-time 180 --user "${FTP_USERNAME}:${FTP_PASSWORD}" "$@"; }
estado() { curl --silent --output /dev/null --max-time 30 --write-out '%{http_code}' -H 'Cache-Control: no-cache' "$1" || true; }

# --- 3. Qual e a pasta do site no FTP: envia-se um ficheiro de teste e ve-se onde aparece ---------
# (um nome novo em cada tentativa: o CDN guarda as respostas "nao existe")
base=""; achou=""; i=0
for cand in "" "public_html" "domains/tonedraw.com/public_html"; do
  i=$((i + 1)); pref="${cand:+${cand}/}"
  marca="sonda-publicacao-$(date +%s)-$RANDOM-$i.txt"; echo "$marca" > "$TMP/$marca"
  ftp --ftp-create-dirs -T "$TMP/$marca" "ftp://${FTP_HOST}/${pref}${marca}" 2>/dev/null || { echo "Tentativa $i: a pasta nao existe."; continue; }
  visto=$(curl --silent --max-time 20 -H 'Cache-Control: no-cache' "${SITE}/${marca}?n=$RANDOM" || true)
  ftp "ftp://${FTP_HOST}/" -Q "DELE ${pref}${marca}" >/dev/null 2>&1 || true
  if [ "$visto" = "$marca" ]; then base="$pref"; achou=1; break; fi
  echo "Tentativa $i: o ficheiro de teste nao aparece no site."
done
if [ -z "$achou" ]; then
  echo "::error::Nenhuma pasta desta conta de FTP aparece em ${SITE}/. O que a conta ve na entrada:"
  ftp --list-only "ftp://${FTP_HOST}/" || true
  exit 1
fi
echo "Pasta do site no FTP: ${base:-a entrada da conta}"

# --- 4. Enviar e apagar -------------------------------------------------------------------
antes=$(estado "${SITE}/?n=$RANDOM")
htaccess=""
while IFS= read -r rel; do
  [ -n "$rel" ] || continue
  [ -f "$ORIGEM/$rel" ] || continue
  echo "A enviar: $rel"
  ftp --show-error --ftp-create-dirs -T "$ORIGEM/$rel" "ftp://${FTP_HOST}/${base}${rel}"
  [ "$rel" = ".htaccess" ] && htaccess=1
done < "$TMP/enviar.txt"
while IFS= read -r rel; do
  [ -n "$rel" ] || continue
  echo "A apagar: $rel"
  ftp "ftp://${FTP_HOST}/" -Q "DELE ${base}${rel}" >/dev/null 2>&1 || echo "  (nao havia no servidor)"
done < "$TMP/apagar.txt"

# --- 5. Ver se o site ficou de pe ------------------------------------------------------------
depois=$(estado "${SITE}/?n=$RANDOM")
echo "Pagina inicial: $antes antes, $depois depois."
if [ "$depois" != "200" ] && [ "$antes" = "200" ]; then
  if [ -n "$htaccess" ]; then
    # O .htaccess novo partiu o site: tira-se, para o site voltar, e o envio falha para se ver.
    ftp "ftp://${FTP_HOST}/" -Q "DELE ${base}.htaccess" >/dev/null 2>&1 || true
    echo "::error::A pagina inicial deixou de abrir (${depois}) depois do .htaccess novo: o .htaccess foi tirado do servidor. Agora: $(estado "${SITE}/?n=$RANDOM")."
  else
    echo "::error::A pagina inicial deixou de abrir (${depois}) depois deste envio."
  fi
  exit 1
fi
if [ -f "$ORIGEM/index.html" ]; then
  if curl --silent --max-time 30 -H 'Cache-Control: no-cache' "${SITE}/index.html?n=$RANDOM" | cmp -s - "$ORIGEM/index.html"; then
    echo "A pagina inicial no site e igual a do repositorio."
  else
    echo "::warning::A pagina inicial no site ainda nao e igual a do repositorio (o CDN pode demorar uns minutos)."
  fi
fi
for zip in Tonedraw-Windows.zip Tonedraw-codigo-fonte.zip; do
  z=$(curl --silent --head --output /dev/null --max-time 30 --write-out '%{http_code}' "${SITE}/download/${zip}" || true)
  [ "$z" = "200" ] || echo "::warning::${SITE}/download/${zip} responde ${z}: os zips enviam-se a parte (nao estao no git)."
done
echo "Publicado."
