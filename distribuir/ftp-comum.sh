# Tonedraw - a ligacao FTP dos dois envios (publicar-site.sh e publicar-zips.sh, que o incluem com 'source').
#
# O servidor do tonedraw.com as vezes nao responde durante uns segundos (22/12/2026: «Connection timed out»), e isso
# deixava o lancamento a meio. Agora cada passo repete-se sozinho, com pausas cada vez maiores, quando a falha e da
# ligacao. Um utilizador ou password errados (curl 67), ou uma pasta que nao existe, nao se repetem: nao iam passar.
#
# Precisa de: FTP_HOST, FTP_USERNAME, FTP_PASSWORD e TMP. FTP_PAUSAS="15 30 60 120" muda as pausas (nos testes, 0).

FTP_PAUSAS="${FTP_PAUSAS:-15 30 60 120}"

# As falhas do curl que sao da rede ou do servidor ocupado (e podem passar a seguir).
falha_de_ligacao() {
  case "$1" in 5|6|7|8|12|13|16|18|28|30|35|52|55|56) return 0 ;; *) return 1 ;; esac
}

# repete <comando...>: corre-o ate correr bem ou ate a falha nao ser da ligacao. Devolve o ultimo codigo.
repete() {
  local pausa codigo
  for pausa in $FTP_PAUSAS fim; do
    codigo=0; "$@" || codigo=$?
    [ "$codigo" = 0 ] && return 0
    falha_de_ligacao "$codigo" || return "$codigo"
    [ "$pausa" = fim ] && return "$codigo"
    echo "O FTP falhou (curl $codigo): repete-se daqui a ${pausa} s." >&2
    sleep "$pausa"
  done
}

sonda() {
  curl --silent --show-error --connect-timeout 20 --max-time 30 --list-only "$@" \
    "ftp://${FTP_HOST}/" --user "${FTP_USERNAME}:${FTP_PASSWORD}" >/dev/null 2>"$TMP/sonda.txt"
}

# Escolhe a cifra. Sem validar o certificado, so se a ligacao com ele falhar por outra razao que nao o servidor em baixo
# ou a conta errada (o certificado do FTP deste alojamento nao e do tonedraw.com).
tenta_ligar() {
  local codigo=0
  if [ "${PUBLICAR_SEM_TLS:-}" = "1" ]; then
    sonda || return $?
    CIFRA=""; echo "Ligacao sem cifra (so nos testes)."; return 0
  fi
  sonda --ssl-reqd || codigo=$?
  if [ "$codigo" = 0 ]; then CIFRA="--ssl-reqd"; echo "Ligacao cifrada (FTPS)."; return 0; fi
  case "$codigo" in 6|7|28|67) return "$codigo" ;; esac   # servidor em baixo ou conta errada: nao e do certificado
  sonda --ssl-reqd --insecure || return $?
  CIFRA="--ssl-reqd --insecure"; echo "Ligacao cifrada (FTPS), sem validar o certificado."
}

liga_ftp() {
  local codigo=0
  repete tenta_ligar || codigo=$?
  [ "$codigo" = 0 ] && return 0
  # (23/12/2026) O servidor pode nao responder so a esta maquina do GitHub: na v1.05 as repeticoes falharam todas e noutra
  # maquina passou logo. Com OUTRA_MAQUINA=1 o trabalho acaba bem e diz ao fluxo para o seguinte tentar (outra=sim).
  if [ "${OUTRA_MAQUINA:-}" = 1 ] && falha_de_ligacao "$codigo"; then
    echo "::warning::O FTP nao respondeu a esta maquina (curl $codigo): passa-se a outra."
    echo "outra=sim" >> "${GITHUB_OUTPUT:-/dev/null}"
    exit 0
  fi
  echo "::error::O FTP do tonedraw.com nao aceitou a ligacao: $(cat "$TMP/sonda.txt")"
  echo "  curl 6 = servidor errado; 67 = utilizador ou password errados. Ver os secrets TONEDRAW_FTP_*."
  return 1
}

# Um comando de FTP, uma vez so / a repetir. (um --max-time dado por quem chama vale mais do que este)
# shellcheck disable=SC2086
ftp_uma_vez() { curl --silent $CIFRA --connect-timeout 20 --max-time 180 --user "${FTP_USERNAME}:${FTP_PASSWORD}" "$@"; }
ftp() { repete ftp_uma_vez "$@"; }
