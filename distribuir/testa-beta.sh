#!/usr/bin/env bash
# Tonedraw - testes dos beta testers por convite (distribuir/site/beta).
# Corre aqui: bash distribuir/testa-beta.sh   (precisa de php e curl; os dados ficam numa pasta temporária)
set -uo pipefail
cd "$(git rev-parse --show-toplevel)"
T="$(mktemp -d)"; P1=8141; FALHAS=0
export TONEDRAW_BETA_DADOS="$T/dados" TONEDRAW_BETA_SEM_ESPERA=1
export TONEDRAW_BETA_SETUP_HASH="$(printf 'chave-de-teste' | sha256sum | cut -d' ' -f1)" TONEDRAW_BETA_MAIL_DIR="$T/mail"
mkdir -p "$T/mail"
php -S 127.0.0.1:$P1 -t distribuir/site >"$T/s1.log" 2>&1 & S1=$!
trap 'kill $S1 2>/dev/null; [ -n "${TONEDRAW_BETA_FICA:-}" ] || rm -rf "$T"' EXIT
sleep 1
B="http://127.0.0.1:$P1/beta"
ok()  { echo "OK     $1"; }
mal() { echo "FALHA  $1"; FALHAS=$((FALHAS + 1)); }
ve()  { if eval "$2"; then ok "$1"; else mal "$1"; fi; }
pag() { curl -s -L -b "$T/$1.jar" -c "$T/$1.jar" "${@:2}"; }                 # pag <pessoa> <args do curl>
token() { pag "$1" "$B/${2:-}" | grep -o 'name="token" value="[a-f0-9]*"' | head -1 | cut -d'"' -f4; }
lugares() { curl -s "$B/api.php?a=lugares"; }
t0() { curl -s "$B/" | grep -o 'name="t0" value="[^"]*"' | head -1 | cut -d'"' -f4; }
pede() { curl -s -L -d "acao=pedir" --data-urlencode "t0=$(t0)" "${@}" "$B/"; }  # pede <campos do curl>
dado() { php -r '$l=json_decode(substr(file_get_contents($argv[1]),15),true); foreach($l as $x) if(($x["email"]??"")===$argv[2]) { echo $x[$argv[3]] ?? ""; break; }' "$T/dados/$1.php" "$2" "$3"; }
convida() {  # convida <id do pedido>: devolve o link
  local tk; tk=$(token dono admin.php)
  pag dono -d "token=$tk" -d "acao=convidar" -d "id=$1" -d "enviar=1" "$B/admin.php" | grep -o 'id="link-convite">[^<]*' | cut -d'>' -f2
}
convida_email() { local tk; tk=$(token dono admin.php); pag dono -d "token=$tk" -d "acao=convidar_email" -d "enviar=1" --data-urlencode "email=$1" "$B/admin.php" | grep -o 'id="link-convite">[^<]*' | cut -d'>' -f2; }
codigo_de() { echo "$1" | grep -o 'TD-[A-Z2-9]\{4\}-[A-Z2-9]\{4\}-[A-Z2-9]\{4\}' | head -1; }

# --- Antes da configuração
h=$(curl -s -D "$T/cab.txt" "$B/")
ve "sem dono a página diz que os convites abrem em breve e mostra 100 lugares" '[[ "$h" == *"Invites open soon"* && "$h" == *"<strong id=\"livres\">100</strong>"* && "$h" != *"name=\"acao\" value=\"pedir\""* ]]'
ve "quem só visita não leva cookies" '! grep -qi "^set-cookie" "$T/cab.txt"'
ve "o contador responde em JSON e diz que está fechado" '[[ "$(lugares)" == *"\"livres\":100"* && "$(lugares)" == *"\"aberto\":false"* ]]'
ve "antes da configuração a gestão não existe e um pedido não entra" '[[ "$(curl -s -o /dev/null -w "%{http_code}" "$B/admin.php")" == 404 && "$(pede -d aceito=1 -d email=cedo@example.com)" == *"closed for now"* ]] && [ ! -f "$T/dados/pedidos.php" ]'

# --- A configuração: só com a chave; a password e o email do dono
ve "a configuração não abre sem a chave nem com a chave errada" '[[ "$(curl -s -o /dev/null -w "%{http_code}" "$B/setup.php")" == 404 && "$(curl -s -o /dev/null -w "%{http_code}" "$B/setup.php?k=errada")" == 404 ]]'
h=$(pag dono "$B/setup.php?k=chave-de-teste")
ve "com a chave abre e pede a password e o email" '[[ "$h" == *"Configuração dos beta testers"* && "$h" == *"name=\"senha\""* && "$h" == *"name=\"avisar\""* ]]'
tk=$(token dono setup.php)
h=$(pag dono -d "token=$tk" -d "senha=curta" -d "senha2=curta" -d "avisar=dono@example.com" "$B/setup.php")
ve "uma password curta não serve" '[[ "$h" == *"pelo menos 10 letras"* ]]'
h=$(pag dono -d "token=$tk" -d "senha=password-do-dono-1" -d "senha2=outra-coisa-123" -d "avisar=dono@example.com" "$B/setup.php")
ve "as duas passwords têm de ser iguais" '[[ "$h" == *"não são iguais"* ]]'
h=$(pag dono -d "token=$tk" -d "senha=password-do-dono-1" -d "senha2=password-do-dono-1" -d "avisar=dono@example.com" -d "aberto=1" "$B/setup.php")
ve "guardada a password, quem configurou fica na gestão" '[[ "$h" == *"<h1>Beta testers</h1>"* && "$h" == *"Nenhum pedido por ver"* ]]'
ve "a password não fica escrita em lado nenhum (só o resumo)" '! grep -rq "password-do-dono-1" "$T/dados"'
ve "depois de haver dono a chave já não abre a configuração a mais ninguém; o dono continua a abri-la" '[[ "$(curl -s -o /dev/null -w "%{http_code}" "$B/setup.php?k=chave-de-teste")" == 404 && "$(pag dono "$B/setup.php")" == *"Mudar a password"* ]]'
h=$(curl -s "$B/admin.php")
ve "sem sessão a gestão só mostra a entrada" '[[ "$h" == *"Password do dono"* && "$h" != *"Pedidos de convite"* ]]'
ve "com a password errada não entra" '[[ "$(pag dono2 -d "senha=errada-errada" "$B/admin.php")" == *"não está certa"* ]]'
ve "com a password certa entra noutro computador" '[[ "$(pag dono2 -d "senha=password-do-dono-1" "$B/admin.php")" == *"Pedidos de convite"* ]]'
N_SESS=$(ls "$T/dados/sessoes" | wc -l)
for i in 1 2 3; do curl -s -b "tonedraw_beta=abcdefghijklmnopqrstuvwxyz01234$i" "$B/" >/dev/null; done
ve "um cookie inventado não cria ficheiros de sessão" '[[ "$(ls "$T/dados/sessoes" | wc -l)" == "$N_SESS" ]]'

# --- Pedir um convite
h=$(curl -s -D "$T/cab.txt" "$B/")
ve "com os pedidos abertos a página oferece o formulário, ainda sem cookies" '[[ "$h" == *"Ask for an invite"* && "$h" == *"name=\"acao\" value=\"pedir\""* ]] && ! grep -qi "^set-cookie" "$T/cab.txt"'
ve "sem aceitar as condições o pedido não entra" '[[ "$(pede -d email=ana@example.com)" == *"Tick the box"* ]] && [ ! -f "$T/dados/pedidos.php" ]'
ve "um email que não é um email não entra" '[[ "$(pede -d aceito=1 -d email=isto-nao-e)" == *"look like an email"* ]] && [ ! -f "$T/dados/pedidos.php" ]'
ve "a armadilha: quem preenche o campo escondido não fica guardado" '[[ "$(pede -d aceito=1 -d email=robo@example.com -d site=http://x)" == *"request was sent"* ]] && [ ! -f "$T/dados/pedidos.php" ]'
ve "um formulário com a hora inventada não entra" '[[ "$(curl -s -L -d acao=pedir -d t0=123.abc -d aceito=1 -d email=ana@example.com "$B/")" == *"took too long"* ]] && [ ! -f "$T/dados/pedidos.php" ]'
ve "um formulário noutro site não pede por ninguém" '[[ "$(pede -H "Sec-Fetch-Site: cross-site" -d aceito=1 -d email=fora@example.com)" == *"closed for now"* ]] && [ ! -f "$T/dados/pedidos.php" ]'
h=$(pede -d aceito=1 -d "email=Ana@Example.com" --data-urlencode "nome=Ana Teste" --data-urlencode "texto=Strat e uma Scarlett <b>2i2</b>")
ve "o pedido fica guardado (email em minúsculas), sem gastar lugar e sem cookies" '[[ "$h" == *"request was sent"* && "$(dado pedidos ana@example.com estado)" == novo && "$(lugares)" == *"\"livres\":100"* ]]'
ve "o dono é avisado por email do pedido" 'grep -lq "Pediu um convite: ana@example.com (Ana Teste)" "$T"/mail/*.txt && grep -lq "Para: dono@example.com" "$T"/mail/*.txt'
pede -d aceito=1 -d email=ana@example.com >/dev/null
ve "pedir outra vez com o mesmo email não repete o pedido" '[[ "$(grep -c "\"email\": \"ana@example.com\"" "$T/dados/pedidos.php")" == 1 ]]'
pede -d aceito=1 -d email=rui@example.com --data-urlencode "nome=Rui Teste" >/dev/null
pede -d aceito=1 -d email=l4@example.com >/dev/null; pede -d aceito=1 -d email=l5@example.com >/dev/null
ve "ao sexto pedido da mesma rede numa hora, trava" '[[ "$(pede -d aceito=1 -d email=l6@example.com)" == *"Too many tries"* ]] && ! grep -q "l6@example.com" "$T/dados/pedidos.php"'

# --- O dono convida; o convite; aceitar
h=$(pag dono "$B/admin.php")
ve "a gestão mostra os pedidos, com o que cada um escreveu (sem HTML a correr)" '[[ "$h" == *"ana@example.com"* && "$h" == *"&lt;b&gt;2i2&lt;/b&gt;"* && "$h" == *"<dd>4</dd>"* ]]'
L_ANA=$(convida "$(dado pedidos ana@example.com id)")
ve "convidar faz um link, manda-o por email e o contador desce logo para 99" '[[ "$L_ANA" == "$B/convite.php?c="* && "$(lugares)" == *"\"livres\":99"* ]] && grep -lq "Para: ana@example.com" "$T"/mail/*.txt && grep -lqF "$L_ANA" "$T"/mail/*.txt'
ve "o link não fica guardado (só o resumo)" '! grep -rqF "${L_ANA##*=}" "$T/dados"'
ve "um link de convite inventado não serve" '[[ "$(curl -s -L "$B/convite.php?c=00000000000000000000000000000000")" == *"not valid any more"* ]]'
h=$(pag ana "$L_ANA")
ve "o link abre o convite, com o email de quem foi convidado" '[[ "$h" == *"You are <span>invited.</span>"* && "$h" == *"ana@example.com"* && "$(lugares)" == *"\"livres\":99"* ]]'
ve "sem aceitar as condições não fica tester" '[[ "$(pag ana -d "c=${L_ANA##*=}" "$B/convite.php")" == *"Tick the box"* ]] && [ ! -f "$T/dados/testers.php" ]'
h=$(pag ana -d "c=${L_ANA##*=}" -d "aceito=1" "$B/convite.php")
COD=$(codigo_de "$h")
ve "aceitar dá o número 1 e o código, e o contador fica em 99 (o lugar já estava guardado)" '[[ "$h" == *"number <span>1 of 100"* && -n "$COD" && "$(lugares)" == *"\"livres\":99"* ]]'
ve "o dono é avisado de que o convite foi aceite" 'grep -lq "Aceitou o convite: ana@example.com" "$T"/mail/*.txt'
ve "depois de aceite, o link é a entrada dela na sua página (noutro computador)" '[[ "$(pag ana2 "$L_ANA")" == *"number <span>1 of 100"* ]]'
ve "também entra com o email e o código de beta" '[[ "$(pag ana3 -d acao=entrar -d email=ana@example.com -d "codigo=$COD" "$B/")" == *"number <span>1 of 100"* ]]'
ve "com o código de outro não entra" '[[ "$(pag xis -d acao=entrar -d email=ana@example.com -d "codigo=TD-AAAA-BBBB-CCCC" "$B/")" == *"don&#39;t match"* ]]'
L_RUI=$(convida "$(dado pedidos rui@example.com id)")
L_RUI2=$(convida "$(dado pedidos rui@example.com id)")
ve "um link novo para o mesmo convite deixa o antigo sem efeito e não gasta outro lugar" '[[ "$L_RUI" != "$L_RUI2" && "$(curl -s -L "$L_RUI")" == *"not valid any more"* && "$(curl -s -L "$L_RUI2")" == *"rui@example.com"* && "$(lugares)" == *"\"livres\":98"* ]]'
tk=$(token dono admin.php)
pag dono -d "token=$tk" -d "acao=retirar" -d "id=$(dado pedidos rui@example.com id)" "$B/admin.php" >/dev/null
ve "retirar o convite devolve o lugar e o link deixa de servir" '[[ "$(lugares)" == *"\"livres\":99"* && "$(curl -s -L "$L_RUI2")" == *"not valid any more"* && "$(dado pedidos rui@example.com estado)" == novo ]]'
L_RUI=$(convida "$(dado pedidos rui@example.com id)")
h=$(pag rui -d "c=${L_RUI##*=}" -d "aceito=1" "$B/convite.php")
ve "o segundo fica com o número 2 e um código diferente" '[[ "$h" == *"number <span>2 of 100"* && "$(codigo_de "$h")" != "$COD" && "$(lugares)" == *"\"livres\":98"* ]]'
L_EVA=$(convida_email "eva@example.com")
ve "o dono convida diretamente quem não pediu" '[[ "$L_EVA" == "$B/convite.php?c="* && "$(dado pedidos eva@example.com estado)" == convidado && "$(lugares)" == *"\"livres\":97"* ]]'
tk=$(token dono admin.php)
pag dono -d "token=$tk" -d "acao=recusar" -d "id=$(dado pedidos l4@example.com id)" "$B/admin.php" >/dev/null
ve "recusar um pedido tira-o da lista dos por ver, sem gastar lugar" '[[ "$(dado pedidos l4@example.com estado)" == recusado && "$(lugares)" == *"\"livres\":97"* ]]'

# --- O programa: ligar o código, dizer o uso, mandar feedback
api() { curl -s -o "$T/api.json" -w "%{http_code}" "${@:2}" "$B/api.php?a=$1"; }
ve "o programa confere o código (também escrito em minúsculas e sem traços)" '[[ "$(api liga -d "codigo=$(echo "$COD" | tr -d - | tr A-Z a-z)")" == 200 && "$(cat "$T/api.json")" == *"\"lugar\":1"* ]]'
ve "um código que não existe é recusado" '[[ "$(api liga -d "codigo=TD-AAAA-BBBB-CCCC")" == 404 ]]'
ve "o uso só se aceita por POST com código" '[[ "$(curl -s -o /dev/null -w "%{http_code}" "$B/api.php?a=uso")" == 400 ]]'
api uso -d "codigo=$COD" -d "versao=1.15" -d "so=Windows 11" -d "aberto=50" -d "tocado=30" >/dev/null
api uso -d "codigo=$COD" -d "versao=1.15" -d "aberto=20" -d "tocado=99" >/dev/null
h=$(pag ana "$B/")
ve "o uso soma no dia (70 min aberto) e a tocar nunca passa do aberto" '[[ "$h" == *"<dd>1</dd>"* && "$h" == *"1 h 10"* && "$h" == *"version 1.15"* ]]'
api uso -d "codigo=$COD" -d "versao=<b>" -d "so=<script>" -d "aberto=999999" -d "tocado=5" >/dev/null
ID=$(dado testers ana@example.com id)
h=$(pag dono "$B/admin.php?t=$ID")
ve "um dia não passa de 24 horas e a versão e o Windows só aceitam o que é disso" '[[ "$h" == *"24 h 00"* && "$(grep -o "<script>" <<< "$h" | wc -l)" == 1 && "$h" != *"&lt;script"* && "$h" != *"&lt;b&gt;"* ]]'
ve "feedback curto de mais é recusado" '[[ "$(api feedback -d "codigo=$COD" -d "texto=ok")" == 400 ]]'
ve "o feedback escrito no programa fica guardado e avisa o dono" '[[ "$(api feedback -d "codigo=$COD" -d "versao=1.15" --data-urlencode "texto=O delay analog soa muito bem <b>mesmo</b>.")" == 200 ]] && grep -lq "delay analog" "$T"/mail/*.txt'

# --- O tester na sua página: feedback, apagar
tk=$(token ana)
h=$(pag ana -d "token=$tk" -d "acao=feedback" --data-urlencode "texto=The looper needs an undo button." "$B/")
ve "o feedback escrito no site aparece na página dele, com o do programa (sem HTML a correr)" '[[ "$h" == *"The looper needs an undo button."* && "$h" == *"&lt;b&gt;mesmo&lt;/b&gt;"* && "$h" == *"Sent so far (2)"* ]]'
pag rui -d "token=errado" -d "acao=feedback" --data-urlencode "texto=Isto não devia entrar nunca." "$B/" >/dev/null
ve "um formulário sem o token certo não grava" '! grep -q "Isto não devia entrar" "$T/dados/testers.php"'
ve "cada um só vê o seu código" '[[ "$(pag rui "$B/")" != *"$COD"* ]]'

# --- O dono: a lista, marcar, CSV, tirar
h=$(pag dono "$B/admin.php")
ve "a gestão mostra os dois testers e o convite por aceitar" '[[ "$h" == *"ana@example.com"* && "$h" == *"rui@example.com"* && "$h" == *"<dd>2 de 100</dd>"* && "$h" == *"Convites por aceitar (1)"* ]]'
tk=$(token dono admin.php)
pag dono -d "token=$tk" -d "acao=tester" -d "id=$ID" -d "qualifica=1" --data-urlencode "notas==cmd|calc" "$B/admin.php" >/dev/null
csv=$(pag dono "$B/admin.php?csv=1")
ve "marcar «fica de graça» grava, e o CSV traz os dois sem fórmulas" '[[ "$csv" == *"ana@example.com"* && "$csv" == *"rui@example.com"* && "$csv" == *";sim;"* && "$csv" == *"'"'"'=cmd|calc"* ]]'
ve "um tester não abre a gestão" '[[ "$(pag ana "$B/admin.php")" != *"Pedidos de convite"* ]]'
pag dono -d "token=$tk" -d "acao=tirar" -d "id=$(dado testers rui@example.com id)" -d "certo=1" "$B/admin.php" >/dev/null
ve "tirar um tester devolve o lugar, e o link dele deixa de servir" '[[ "$(lugares)" == *"\"livres\":98"* && "$(curl -s -L "$L_RUI")" == *"not valid any more"* ]] && ! grep -q "rui@example.com" "$T/dados/pedidos.php"'
h=$(pag eva -d "c=${L_EVA##*=}" -d "aceito=1" "$B/convite.php")
ve "quem aceita a seguir fica com o lugar que vagou (o 2)" '[[ "$h" == *"number <span>2 of 100"* ]]'
tk=$(token ana)
pag ana -d "token=$tk" -d "acao=apagar" -d "certo=1" "$B/" >/dev/null
ve "apagar a inscrição tira tudo dela (também o pedido e as cópias), devolve o lugar e o código e o link deixam de servir" '! grep -rq "ana@example.com" "$T/dados/testers.php" "$T/dados/pedidos.php" "$T/dados/copias" && ls "$T/dados/copias"/testers-*.php >/dev/null && [[ "$(lugares)" == *"\"livres\":99"* && "$(api liga -d "codigo=$COD")" == 404 && "$(curl -s -L "$L_ANA")" == *"not valid any more"* ]]'

# --- Os 100 lugares: testers e convites por aceitar
L_ULT=$(convida_email "ultimo@example.com")
php -r '$f=$argv[1]; $t=json_decode(substr(file_get_contents($f),15),true); for($i=count($t);$i<99;$i++){ $n=1; while(in_array($n,array_column($t,"lugar"),true))$n++; $t[]=["id"=>"f$i","nome"=>"F $i","email"=>"f$i@example.com","lugar"=>$n,"criado"=>time(),"codigo"=>"TD-FFFF-FFFF-".str_pad((string)$i,4,"A",STR_PAD_LEFT),"uso"=>new stdClass(),"feedback"=>[],"notas"=>"","qualifica"=>false]; } file_put_contents($f,"<?php exit; ?>\n".json_encode($t));' "$T/dados/testers.php"
ve "com 99 testers e um convite por aceitar o contador fica a zero e a página diz que acabaram" '[[ "$(lugares)" == *"\"livres\":0"* && "$(curl -s "$B/")" == *"All places are taken"* ]]'
tk=$(token dono admin.php)
h=$(pag dono -d "token=$tk" -d "acao=convidar_email" -d "email=tarde@example.com" "$B/admin.php")
ve "o dono não consegue convidar o 101.º" '[[ "$h" == *"Não há lugares livres"* && "$(dado pedidos tarde@example.com estado)" != convidado ]]'
h=$(pag ult -d "c=${L_ULT##*=}" -d "aceito=1" "$B/convite.php")
ve "quem tinha o convite guardado fica com o último lugar" '[[ "$h" == *"of 100"* && "$(lugares)" == *"\"livres\":0"* ]] && grep -q "ultimo@example.com" "$T/dados/testers.php"'
ve "quem já é tester continua a entrar com tudo cheio" '[[ "$(pag eva2 "$L_EVA")" == *"number <span>2 of 100"* ]]'

# --- Códigos à força
for i in $(seq 1 25); do api liga -d "codigo=TD-ZZZZ-ZZZZ-ZZ$((10 + i))" >/dev/null; done
ve "muitos códigos errados seguidos do mesmo endereço ficam travados" '[[ "$(api liga -d "codigo=TD-ZZZZ-ZZZZ-ZZZZ")" == 429 ]]'

# --- Um ficheiro de dados estragado não se grava por cima
cp "$T/dados/pedidos.php" "$T/pedidos.bom"; printf 'lixo' > "$T/dados/pedidos.php"
tk=$(token dono admin.php)
c=$(pag dono -o /dev/null -w "%{http_code}" -d "token=$tk" -d "acao=recusar" -d "id=qualquer" "$B/admin.php")
ve "com a lista dos pedidos ilegível a página para (503) e não a apaga" '[[ "$c" == 503 && "$(cat "$T/dados/pedidos.php")" == lixo ]]'
cp "$T/pedidos.bom" "$T/dados/pedidos.php"
ve "reposta a lista, volta tudo ao que era" '[[ "$(lugares)" == *"\"livres\":0"* ]]'

for f in distribuir/site/beta/*.php; do php -l "$f" >/dev/null 2>&1 || mal "sintaxe: $f"; done
grep -q "PHP \(Warning\|Notice\|Fatal\|Deprecated\)" "$T/s1.log" && { mal "o PHP deixou avisos:"; grep "PHP \(Warning\|Notice\|Fatal\|Deprecated\)" "$T/s1.log" | sort | uniq -c | head -8; }
[ "$FALHAS" = 0 ] && echo "Todos os testes passaram." || echo "$FALHAS teste(s) falharam."
[ "$FALHAS" = 0 ]
