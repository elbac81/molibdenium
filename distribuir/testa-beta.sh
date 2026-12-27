#!/usr/bin/env bash
# Tonedraw - testes da inscrição dos beta testers (distribuir/site/beta), com um Google de faz de conta.
# Corre aqui: bash distribuir/testa-beta.sh   (precisa de php e curl; os dados ficam numa pasta temporária)
set -uo pipefail
cd "$(git rev-parse --show-toplevel)"
T="$(mktemp -d)"; P1=8141; P2=8142; FALHAS=0
export TONEDRAW_BETA_DADOS="$T/dados" TONEDRAW_BETA_GOOGLE="http://127.0.0.1:$P2/google-falso.php" TONEDRAW_BETA_QUEM="$T/quem.json"
export TONEDRAW_BETA_SETUP_HASH="$(printf 'chave-de-teste' | sha256sum | cut -d' ' -f1)" TONEDRAW_BETA_MAIL_DIR="$T/mail"
mkdir -p "$T/mail"
php -S 127.0.0.1:$P1 -t distribuir/site >"$T/s1.log" 2>&1 & S1=$!
php -S 127.0.0.1:$P2 -t distribuir/beta-teste >"$T/s2.log" 2>&1 & S2=$!
trap 'kill $S1 $S2 2>/dev/null; [ -n "${TONEDRAW_BETA_FICA:-}" ] || rm -rf "$T"' EXIT
sleep 1
B="http://127.0.0.1:$P1/beta"
ok()  { echo "OK     $1"; }
mal() { echo "FALHA  $1"; FALHAS=$((FALHAS + 1)); }
ve()  { if eval "$2"; then ok "$1"; else mal "$1"; fi; }
pag() { curl -s -L -b "$T/$1.jar" -c "$T/$1.jar" "${@:2}"; }                 # pag <pessoa> <args do curl>
quem() { printf '{"sub":"%s","email":"%s","name":"%s"}' "$1" "$2" "$3" > "$T/quem.json"; }
token() { pag "$1" "$B/${2:-}" | grep -o 'name="token" value="[a-f0-9]*"' | head -1 | cut -d'"' -f4; }
lugares() { curl -s "$B/api.php?a=lugares"; }

# --- Antes da configuração: a página abre, sem cookies, e a inscrição ainda não está aberta
h=$(curl -s -D "$T/cab.txt" "$B/")
ve "sem Google configurado a página diz que as inscrições abrem em breve e mostra 100 lugares" '[[ "$h" == *"Sign-ups open soon"* && "$h" == *"<strong id=\"livres\">100</strong>"* ]]'
ve "quem só visita não leva cookies" '! grep -qi "^set-cookie" "$T/cab.txt"'
ve "os dados e os ficheiros internos não se leem pela web (a guarda)" '[[ "$(head -c 14 "$T/dados/limites.php" 2>/dev/null || echo "<?php exit; ?>")" == "<?php exit; ?>" ]]'
ve "o contador responde em JSON" '[[ "$(lugares)" == *"\"livres\":100"* && "$(lugares)" == *"\"aberto\":false"* ]]'

# --- A configuração: só com a chave
ve "a configuração não abre sem a chave nem com a chave errada" '[[ "$(curl -s -o /dev/null -w "%{http_code}" "$B/setup.php")" == 404 && "$(curl -s -o /dev/null -w "%{http_code}" "$B/setup.php?k=errada")" == 404 ]]'
h=$(pag dono "$B/setup.php?k=chave-de-teste")
ve "com a chave abre e mostra o endereço de volta para pôr no Google" '[[ "$h" == *"Configuração dos beta testers"* && "$h" == *"/beta/google.php"* ]]'
tk=$(token dono setup.php)
h=$(pag dono -d "token=$tk" --data-urlencode "google_id=1234567890-abcdefghij.apps.googleusercontent.com" -d "google_secret=segredo-de-teste" "$B/setup.php")
ve "guarda o cliente do Google" '[[ "$h" == *"Falta entrar com a sua conta do Google"* ]]'
quem dono-1 dono@example.com "O Dono"
h=$(pag dono "$B/google.php?dono=1")
ve "a conta que entra a seguir fica dona e vai para a gestão" '[[ "$h" == *"<h1>Beta testers</h1>"* && "$h" == *"Ainda ninguém se inscreveu"* ]]'
ve "a gestão não abre a mais ninguém" '[[ "$(curl -s -o /dev/null -w "%{http_code}" "$B/admin.php")" == 404 ]]'
ve "o segredo do Google não aparece em nenhuma página" '! pag dono "$B/setup.php" | grep -q "segredo-de-teste"'
ve "depois de haver dono a chave já não abre a configuração a mais ninguém; o dono continua a abri-la" '[[ "$(curl -s -o /dev/null -w "%{http_code}" "$B/setup.php?k=chave-de-teste")" == 404 && "$(pag dono "$B/setup.php")" == *"Configuração dos beta testers"* ]]'
N_SESS=$(ls "$T/dados/sessoes" | wc -l)
for i in 1 2 3; do curl -s -b "tonedraw_beta=abcdefghijklmnopqrstuvwxyz01234$i" "$B/" >/dev/null; done
ve "um cookie inventado não cria ficheiros de sessão" '[[ "$(ls "$T/dados/sessoes" | wc -l)" == "$N_SESS" ]]'

# --- Inscrever: só depois de o dono abrir as inscrições
quem cedo-1 cedo@example.com "Chegou Cedo"
h=$(pag cedo -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "com o Google configurado as inscrições continuam fechadas até o dono as abrir" '[[ "$(curl -s "$B/")" == *"Sign-ups open soon"* && "$h" == *"closed for now"* && "$(lugares)" == *"\"livres\":100"* && "$(lugares)" == *"\"aberto\":false"* ]]'
tk=$(token dono admin.php)
pag dono -d "token=$tk" -d "acao=config" -d "aberto=1" -d "avisar=dono@example.com" "$B/admin.php" >/dev/null
ve "o dono abre as inscrições e a página passa a oferecê-las" '[[ "$(curl -s "$B/")" == *"Sign up with Google"* && "$(lugares)" == *"\"aberto\":true"* ]]'
quem ana-1 ana@example.com "Ana Teste"
h=$(pag ana -d "acao=inscrever" "$B/google.php")
ve "sem aceitar as condições não se inscreve" '[[ "$h" == *"Tick the box"* && "$(lugares)" == *"\"livres\":100"* ]]'
quem fora-9 fora@example.com "De Fora"
pag fora -H "Origin: https://outro-site.example" -d "acao=inscrever" -d "aceito=1" "$B/google.php" >/dev/null
pag fora -H "Sec-Fetch-Site: cross-site" -d "acao=inscrever" -d "aceito=1" "$B/google.php" >/dev/null
ve "um formulário noutro site não inscreve ninguém" '[[ "$(lugares)" == *"\"livres\":100"* ]] && ! grep -q "fora@example.com" "$T/dados/testers.php" 2>/dev/null'
quem ana-1 ana@example.com "Ana Teste"
h=$(pag ana -d "acao=entrar" "$B/google.php")
ve "entrar sem estar inscrito não inscreve" '[[ "$h" == *"isn&#39;t signed up yet"* && "$(lugares)" == *"\"livres\":100"* ]]'
h=$(pag ana -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "a inscrição dá o número 1, o código e desce o contador para 99" '[[ "$h" == *"number <span>1 of 100"* && "$h" =~ TD-[A-Z2-9]{4}-[A-Z2-9]{4}-[A-Z2-9]{4} && "$(lugares)" == *"\"livres\":99"* ]]'
COD=$(echo "$h" | grep -o 'TD-[A-Z2-9]\{4\}-[A-Z2-9]\{4\}-[A-Z2-9]\{4\}' | head -1)
ve "o dono é avisado por email da inscrição" 'grep -lq "beta tester n.º 1" "$T"/mail/*.txt'
h=$(pag ana -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "inscrever-se outra vez com a mesma conta não gasta outro lugar" '[[ "$h" == *"number <span>1 of 100"* && "$(lugares)" == *"\"livres\":99"* ]]'
quem rui-2 rui@example.com "Rui Teste"
h=$(pag rui -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "o segundo fica com o número 2 e um código diferente" '[[ "$h" == *"number <span>2 of 100"* && "$h" != *"$COD"* && "$(lugares)" == *"\"livres\":98"* ]]'
printf '{"sub":"x-9","email":"x@example.com","name":"X","recusa":true}' > "$T/quem.json"
h=$(pag xis -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "quem cancela no Google não fica inscrito" '[[ "$h" == *"cancelled"* && "$(lugares)" == *"\"livres\":98"* ]]'
printf '{"sub":"y-9","email":"y@example.com","name":"Y","verificado":false}' > "$T/quem.json"
h=$(pag ips -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "um email que o Google não confirmou não fica inscrito" '[[ "$h" == *"didn&#39;t confirm"* && "$(lugares)" == *"\"livres\":98"* ]]'
ve "um pedido de volta do Google com o estado errado não entra" '[[ "$(curl -s -L "$B/google.php?code=codigo-ana-1&state=inventado")" == *"took too long"* ]]'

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
h=$(pag dono "$B/admin.php?t=$(php -r '$t=json_decode(substr(file_get_contents($argv[1]),15),true); echo $t[0]["id"];' "$T/dados/testers.php")")
ve "um dia não passa de 24 horas e a versão e o Windows só aceitam o que é disso" '[[ "$h" == *"24 h 00"* && "$h" != *"<script>"* && "$h" != *"&lt;b&gt;"* ]]'
ve "feedback curto de mais é recusado" '[[ "$(api feedback -d "codigo=$COD" -d "texto=ok")" == 400 ]]'
ve "o feedback escrito no programa fica guardado e avisa o dono" '[[ "$(api feedback -d "codigo=$COD" -d "versao=1.15" --data-urlencode "texto=O delay analog soa muito bem <b>mesmo</b>.")" == 200 ]] && grep -lq "escreveu no programa" "$T"/mail/*.txt'

# --- O tester na sua página: feedback, sair, apagar
tk=$(token ana)
h=$(pag ana -d "token=$tk" -d "acao=feedback" --data-urlencode "texto=The looper needs an undo button." "$B/")
ve "o feedback escrito no site aparece na página dele, com o do programa (sem HTML a correr)" '[[ "$h" == *"The looper needs an undo button."* && "$h" == *"&lt;b&gt;mesmo&lt;/b&gt;"* && "$h" == *"Sent so far (2)"* ]]'
h=$(pag rui -d "token=errado" -d "acao=feedback" --data-urlencode "texto=Isto não devia entrar nunca." "$B/")
ve "um formulário sem o token certo não grava" '! grep -q "Isto não devia entrar" "$T/dados/testers.php"'
ve "cada um só vê o seu código" '[[ "$(pag rui "$B/")" != *"$COD"* ]]'

# --- O dono: a lista, marcar, CSV, tirar
h=$(pag dono "$B/admin.php")
ve "a gestão mostra os dois, quem usou e quem deu feedback" '[[ "$h" == *"Ana Teste"* && "$h" == *"Rui Teste"* && "$h" == *"<dd>2 de 100</dd>"* ]]'
ID=$(php -r '$t=json_decode(substr(file_get_contents($argv[1]),15),true); echo $t[0]["id"];' "$T/dados/testers.php")
tk=$(token dono admin.php)
pag dono -d "token=$tk" -d "acao=tester" -d "id=$ID" -d "qualifica=1" --data-urlencode "notas==cmd|calc" "$B/admin.php" >/dev/null
csv=$(pag dono "$B/admin.php?csv=1")
ve "marcar «fica de graça» grava, e o CSV traz os dois sem fórmulas" '[[ "$csv" == *"Ana Teste"* && "$csv" == *";sim;"* && "$csv" == *"'"'"'=cmd|calc"* ]]'
ve "um tester não abre a gestão" '[[ "$(pag ana -o /dev/null -w "%{http_code}" "$B/admin.php")" == 404 ]]'
ID2=$(php -r '$t=json_decode(substr(file_get_contents($argv[1]),15),true); echo $t[1]["id"];' "$T/dados/testers.php")
pag dono -d "token=$tk" -d "acao=tirar" -d "id=$ID2" -d "certo=1" "$B/admin.php" >/dev/null
ve "tirar um tester devolve o lugar ao contador" '[[ "$(lugares)" == *"\"livres\":99"* ]]'
quem eva-3 eva@example.com "Eva Teste"
h=$(pag eva -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "quem se inscreve a seguir fica com o lugar que vagou (o 2)" '[[ "$h" == *"number <span>2 of 100"* ]]'
tk=$(token ana)
pag ana -d "token=$tk" -d "acao=apagar" -d "certo=1" "$B/" >/dev/null
ve "apagar a inscrição tira tudo dele (também das cópias), devolve o lugar e o código deixa de servir" '! grep -rq "ana@example.com" "$T/dados/testers.php" "$T/dados/copias" && ls "$T/dados/copias"/testers-*.php >/dev/null && [[ "$(lugares)" == *"\"livres\":99"* && "$(api liga -d "codigo=$COD")" == 404 ]]'

# --- Os 100 lugares
php -r '$f=$argv[1]; $t=json_decode(substr(file_get_contents($f),15),true); for($i=count($t);$i<100;$i++){ $n=1; while(in_array($n,array_column($t,"lugar"),true))$n++; $t[]=["id"=>"f$i","sub"=>"s$i","nome"=>"F $i","email"=>"f$i@example.com","lugar"=>$n,"criado"=>time(),"codigo"=>"TD-FFFF-FFFF-".str_pad((string)$i,4,"A",STR_PAD_LEFT),"uso"=>[],"feedback"=>[],"notas"=>"","qualifica"=>false]; } file_put_contents($f,"<?php exit; ?>\n".json_encode($t));' "$T/dados/testers.php"
ve "com 100 inscritos o contador fica a zero e a página diz que acabaram" '[[ "$(lugares)" == *"\"livres\":0"* && "$(curl -s "$B/")" == *"All places are taken"* ]]'
quem tarde-1 tarde@example.com "Chegou Tarde"
h=$(pag tarde -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "o 101.º não entra" '[[ "$h" == *"All 100 places are taken"* ]] && ! grep -q "tarde@example.com" "$T/dados/testers.php"'
quem eva-3 eva@example.com "Eva Teste"
ve "quem já está inscrito continua a entrar com tudo cheio" '[[ "$(pag eva2 -d "acao=entrar" "$B/google.php")" == *"number <span>2 of 100"* ]]'

# --- Códigos à força
for i in $(seq 1 25); do api liga -d "codigo=TD-ZZZZ-ZZZZ-ZZ$((10 + i))" >/dev/null; done
ve "muitos códigos errados seguidos do mesmo endereço ficam travados" '[[ "$(api liga -d "codigo=TD-ZZZZ-ZZZZ-ZZZZ")" == 429 ]]'

# --- Um ficheiro de dados estragado não se grava por cima
cp "$T/dados/testers.php" "$T/testers.bom"; printf 'lixo' > "$T/dados/testers.php"
quem novo-7 novo@example.com "Novo Teste"
c=$(curl -s -L -o /dev/null -w "%{http_code}" -b "$T/novo.jar" -c "$T/novo.jar" -d "acao=inscrever" -d "aceito=1" "$B/google.php")
ve "com a lista dos testers ilegível a página para (503) e não a apaga" '[[ "$c" == 503 && "$(cat "$T/dados/testers.php")" == lixo ]]'
cp "$T/testers.bom" "$T/dados/testers.php"
ve "reposta a lista, volta tudo ao que era" '[[ "$(lugares)" == *"\"livres\":0"* ]]'

for f in distribuir/site/beta/*.php; do php -l "$f" >/dev/null 2>&1 || mal "sintaxe: $f"; done
grep -q "PHP \(Warning\|Notice\|Fatal\|Deprecated\)" "$T/s1.log" && { mal "o PHP deixou avisos:"; grep "PHP \(Warning\|Notice\|Fatal\|Deprecated\)" "$T/s1.log" | sort | uniq -c | head -8; }
[ "$FALHAS" = 0 ] && echo "Todos os testes passaram." || echo "$FALHAS teste(s) falharam."
[ "$FALHAS" = 0 ]
