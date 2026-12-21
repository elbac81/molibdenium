#!/usr/bin/env bash
# Tonedraw - envia os zips da versao (Tonedraw-Windows.zip e Tonedraw-codigo-fonte.zip) para
# /download/ do tonedraw.com, por FTP.
#
# Corre no GitHub (.github/workflows/versao.yml), depois de o Windows do GitHub montar os zips com
# o montar-zip.ps1. Cada zip vai primeiro com um nome provisorio e so depois troca de nome (quem
# descarrega a meio do envio continua a receber o zip antigo, inteiro). No fim confere que o site
# serve cada zip com o tamanho certo.
#
# Uso: bash distribuir/publicar-zips.sh <pasta com os zips>
# Variaveis:
#   FTP_HOST, FTP_USERNAME, FTP_PASSWORD   a conta de FTP do tonedraw.com (secrets do repositorio)
#   SITE            o endereco publico (por omissao https://tonedraw.com)
#   PUBLICAR_SEM_TLS=1   so para os testes com um servidor de FTP local
set -euo pipefail

PASTA="${1:?Uso: publicar-zips.sh <pasta com os zips>}"
SITE="${SITE:-https://tonedraw.com}"
ZIPS=(Tonedraw-Windows.zip Tonedraw-Setup.exe Tonedraw-codigo-fonte.zip)   # (o Setup.exe desde 13/12/2026)
# ENVIAR="a.zip b.zip": outros ficheiros (o fluxo «Modelos livres» manda só a cópia dos modelos).
if [ -n "${ENVIAR:-}" ]; then read -ra ZIPS <<< "$ENVIAR"; fi
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

for z in "${ZIPS[@]}"; do
  [ -s "$PASTA/$z" ] || { echo "::error::Falta $PASTA/$z (o montar-zip.ps1 correu?)."; exit 1; }
done

# --- 1. A conta de FTP (como no publicar-site.sh) ------------------------------------------
if [ -z "${FTP_HOST:-}" ] || [ -z "${FTP_USERNAME:-}" ] || [ -z "${FTP_PASSWORD:-}" ]; then
  echo "::error::Faltam os secrets TONEDRAW_FTP_HOST, TONEDRAW_FTP_USERNAME e TONEDRAW_FTP_PASSWORD (Settings > Secrets and variables > Actions): os zips nao foram enviados."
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
ftp() { curl --silent $CIFRA --user "${FTP_USERNAME}:${FTP_PASSWORD}" "$@"; }

# --- 2. Qual e a pasta do site no FTP (como no publicar-site.sh) ----------------------------
base=""; achou=""; i=0
for cand in "" "public_html" "domains/tonedraw.com/public_html"; do
  i=$((i + 1)); pref="${cand:+${cand}/}"
  marca="sonda-publicacao-$(date +%s)-$RANDOM-$i.txt"; echo "$marca" > "$TMP/$marca"
  ftp --max-time 60 --ftp-create-dirs -T "$TMP/$marca" "ftp://${FTP_HOST}/${pref}${marca}" 2>/dev/null || { echo "Tentativa $i: a pasta nao existe."; continue; }
  visto=$(curl --silent --max-time 20 -H 'Cache-Control: no-cache' "${SITE}/${marca}?n=$RANDOM" || true)
  ftp --max-time 60 "ftp://${FTP_HOST}/" -Q "DELE ${pref}${marca}" >/dev/null 2>&1 || true
  if [ "$visto" = "$marca" ]; then base="$pref"; achou=1; break; fi
  echo "Tentativa $i: o ficheiro de teste nao aparece no site."
done
if [ -z "$achou" ]; then
  echo "::error::Nenhuma pasta desta conta de FTP aparece em ${SITE}/."
  exit 1
fi
echo "Pasta do site no FTP: ${base:-a entrada da conta}"

# --- 3. Enviar: nome provisorio e depois o nome certo -----------------------------------------
for z in "${ZIPS[@]}"; do
  provisorio="${z}.a-enviar"
  echo "A enviar: download/$z ($(du -h "$PASTA/$z" | cut -f1))"
  ftp --show-error --max-time 900 --ftp-create-dirs -T "$PASTA/$z" "ftp://${FTP_HOST}/${base}download/${provisorio}"
  # O RNFR/RNTO troca o nome; alguns servidores nao deixam por cima de um ficheiro que existe, por
  # isso apaga-se o antigo primeiro (fica sem zip so durante a troca de nome).
  ftp --max-time 60 "ftp://${FTP_HOST}/" -Q "DELE ${base}download/${z}" >/dev/null 2>&1 || true
  ftp --show-error --max-time 60 "ftp://${FTP_HOST}/" -Q "RNFR ${base}download/${provisorio}" -Q "RNTO ${base}download/${z}" >/dev/null
done

# O numero da versao, por ultimo (so depois de os zips la estarem): e o que o programa le para
# dizer "Versao nova".
if [ -s "$PASTA/versao.txt" ]; then
  ftp --show-error --max-time 60 --ftp-create-dirs -T "$PASTA/versao.txt" "ftp://${FTP_HOST}/${base}download/versao.txt"
  echo "download/versao.txt: $(tr '\n' ' ' < "$PASTA/versao.txt")"
fi

# --- 4. Conferir que o site serve cada zip com o tamanho certo --------------------------------
falhou=""
for z in "${ZIPS[@]}"; do
  local_bytes=$(wc -c < "$PASTA/$z" | tr -d ' ')
  site_bytes=""
  for tentativa in 1 2 3 4 5 6; do
    cabecalho=$(curl --silent --head --max-time 30 -H 'Cache-Control: no-cache' "${SITE}/download/${z}?n=$RANDOM" || true)
    codigo=$(printf '%s' "$cabecalho" | head -n 1 | awk '{print $2}')
    site_bytes=$(printf '%s' "$cabecalho" | tr -d '\r' | awk 'tolower($1)=="content-length:" {print $2}' | tail -n 1)
    [ "$codigo" = "200" ] && [ "$site_bytes" = "$local_bytes" ] && break
    sleep 10
  done
  if [ "$site_bytes" = "$local_bytes" ]; then
    echo "${SITE}/download/${z}: ${site_bytes} bytes, igual ao enviado."
  else
    echo "::warning::${SITE}/download/${z} responde ${codigo:-?} com ${site_bytes:-?} bytes (enviados ${local_bytes}); o CDN pode demorar uns minutos."
    falhou=1
  fi
done
[ -z "$falhou" ] && echo "Zips publicados." || echo "Zips enviados; confirmar no site daqui a uns minutos."
