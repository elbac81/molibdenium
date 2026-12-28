<?php
// tonedraw.com/beta — o que o site e o programa perguntam, em JSON.
//   GET  ?a=lugares                                  os lugares que faltam (para os contadores das páginas)
//   POST ?a=liga      codigo                         o programa confere o código que a pessoa colou
//   POST ?a=uso       codigo, versao, so, aberto, tocado   o programa diz os minutos desde a última vez
//   POST ?a=feedback  codigo, versao, texto          feedback escrito no programa
// O código é a única coisa que diz quem é: o programa não manda mais nada sobre a pessoa nem sobre o computador.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

function bt_json(array $v, int $estado = 200): void
{
    http_response_code($estado);
    header('Content-Type: application/json; charset=UTF-8');
    header('Cache-Control: no-store');
    echo json_encode($v, JSON_UNESCAPED_UNICODE);
    exit;
}

$a = (string) ($_GET['a'] ?? '');
if ($a === 'lugares') { $l = bt_lugares(); bt_json(['total' => $l['total'], 'tomados' => $l['tomados'], 'livres' => $l['livres'], 'aberto' => bt_pronto() && bt_config()['aberto']]); }

if ($_SERVER['REQUEST_METHOD'] !== 'POST' || !in_array($a, ['liga', 'uso', 'feedback'], true)) bt_json(['ok' => false, 'erro' => 'pedido'], 400);
if (!bt_limite('api|' . bt_ip(), 240, 3600)) bt_json(['ok' => false, 'erro' => 'devagar'], 429);

$codigo = bt_codigo_limpo((string) ($_POST['codigo'] ?? ''));
$t = null;
if ($codigo !== '') foreach (bt_testers() as $x) if (hash_equals((string) $x['codigo'], $codigo)) { $t = $x; break; }
if ($t === null) {
    // Códigos errados: poucos por hora de cada endereço, para ninguém os adivinhar à força.
    if (!bt_limite('codigo|' . bt_ip(), 20, 3600)) bt_json(['ok' => false, 'erro' => 'devagar'], 429);
    bt_json(['ok' => false, 'erro' => 'codigo'], 404);
}
$versao = preg_match('/^[0-9][0-9.]{0,11}\z/', (string) ($_POST['versao'] ?? '')) ? (string) $_POST['versao'] : '';

if ($a === 'liga') bt_json(['ok' => true, 'lugar' => (int) $t['lugar'], 'total' => BT_TOTAL]);

if ($a === 'uso') {
    $aberto = max(0, min(BT_MIN_DIA, (int) ($_POST['aberto'] ?? 0)));
    $tocado = max(0, min($aberto, (int) ($_POST['tocado'] ?? 0)));
    $so = mb_substr(preg_replace('/[^A-Za-z0-9 ._-]/', '', (string) ($_POST['so'] ?? '')) ?? '', 0, 40);
    $dia = gmdate('Y-m-d');
    bt_alterar(function (array &$l) use ($t, $dia, $aberto, $tocado, $versao, $so) {
        foreach ($l as &$x) {
            if ($x['id'] !== $t['id']) continue;
            if (!is_array($x['uso'] ?? null)) $x['uso'] = [];
            $u = $x['uso'][$dia] ?? ['a' => 0, 't' => 0, 'v' => ''];
            $u['a'] = min(BT_MIN_DIA, (int) $u['a'] + $aberto);
            $u['t'] = min($u['a'], (int) $u['t'] + $tocado);
            if ($versao !== '') $u['v'] = $versao;
            $x['uso'][$dia] = $u;
            if ($so !== '') $x['so'] = $so;
            $x['visto'] = time();
        }
    });
    bt_json(['ok' => true, 'lugar' => (int) $t['lugar']]);
}

// feedback
$texto = trim(str_replace("\r", '', (string) ($_POST['texto'] ?? '')));
if (mb_strlen($texto) < 10) bt_json(['ok' => false, 'erro' => 'curto'], 400);
$texto = mb_substr($texto, 0, BT_FEEDBACK_MAX);
if (!bt_limite('fb|' . $t['id'] . '|' . gmdate('Y-m-d'), BT_FEEDBACK_DIA, 86400)) bt_json(['ok' => false, 'erro' => 'devagar'], 429);
bt_alterar(function (array &$l) use ($t, $texto, $versao) {
    foreach ($l as &$x) if ($x['id'] === $t['id']) $x['feedback'][] = ['t' => time(), 'texto' => $texto, 'de' => 'programa', 'v' => $versao];
});
bt_avisar("Tonedraw: feedback do n.º {$t['lugar']}", "{$t['nome']} <{$t['email']}> escreveu no programa" . ($versao !== '' ? " ($versao)" : '') . ":\n\n$texto\n\n" . bt_base() . 'admin.php?t=' . $t['id']);
bt_json(['ok' => true]);
