<?php
// tonedraw.com/beta — o link de um convite (?c=<código>): quem o recebeu aceita as condições e fica com um lugar,
// o número e o código para o programa. Depois de aceite, o mesmo link é a entrada dessa pessoa na página dela.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

$c = (string) ($_GET['c'] ?? $_POST['c'] ?? '');
if (!preg_match('/^[a-f0-9]{32}\z/', $c)) { http_response_code(404); exit; }
if (!bt_limite('convite|' . bt_ip(), 60, 3600)) bt_ir('./?m=slow');
$h = hash('sha256', $c);
$pedido = null;
foreach (bt_pedidos() as $p) if (isset($p['convite']) && hash_equals((string) $p['convite'], $h)) { $pedido = $p; break; }
if ($pedido === null) bt_ir('./?m=invite');

// Já aceite: o link é a entrada na página do tester.
if (($pedido['estado'] ?? '') === 'aceite') {
    $t = bt_tester((string) ($pedido['tester'] ?? ''));
    if ($t === null) bt_ir('./?m=invite');
    bt_sessao(true);
    session_regenerate_id(true);
    $_SESSION['bt_id'] = $t['id'];
    bt_ir('./');
}
if (($pedido['estado'] ?? '') !== 'convidado') bt_ir('./?m=invite');

$erro = '';
if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    if (empty($_POST['aceito'])) $erro = 'Tick the box to accept the conditions first.';
    else {
        $r = bt_alterar(function (array &$l) use ($pedido) {
            foreach ($l as $t) if (($t['email'] ?? '') === $pedido['email']) return ['id' => $t['id'], 'novo' => false, 'lugar' => $t['lugar']];
            if (count($l) >= BT_TOTAL) return ['id' => ''];
            $lugares = array_column($l, 'lugar');
            $codigos = array_column($l, 'codigo');
            $lugar = 1;
            while (in_array($lugar, $lugares, true)) $lugar++;
            do { $codigo = bt_codigo_novo(); } while (in_array($codigo, $codigos, true));
            $novo = ['id' => bin2hex(random_bytes(8)), 'nome' => (string) ($pedido['nome'] ?? ''), 'email' => $pedido['email'],
                     'lugar' => $lugar, 'criado' => time(), 'codigo' => $codigo, 'uso' => new stdClass(), 'feedback' => [], 'notas' => '', 'qualifica' => false];
            $l[] = $novo;
            return ['id' => $novo['id'], 'novo' => true, 'lugar' => $lugar];
        });
        if ($r['id'] === '') bt_ir('./?m=full');
        bt_alterar_pedidos(function (array &$l) use ($pedido, $r) {
            foreach ($l as &$p) if ($p['id'] === $pedido['id']) { $p['estado'] = 'aceite'; $p['tester'] = $r['id']; $p['aceite_t'] = time(); }
        });
        bt_sessao(true);
        session_regenerate_id(true);
        $_SESSION['bt_id'] = $r['id'];
        if (!empty($r['novo'])) {
            $l = bt_lugares();
            bt_avisar("Tonedraw: beta tester n.º {$r['lugar']}", "Aceitou o convite: {$pedido['email']}\nLugar {$r['lugar']}; faltam {$l['livres']} de {$l['total']}.\n\n" . bt_base() . 'admin.php');
        }
        bt_ir('./?m=welcome');
    }
}

bt_cabecalho('Your Tonedraw beta invite');
echo '<section class="wrap abertura beta-topo"><p class="sobre">Beta testers</p><h1>You are <span>invited.</span></h1>';
echo '<p class="resumo">This invite is for <strong>' . bt_e($pedido['email']) . '</strong>. Accept it and you take one of the 100 places: use Tonedraw, tell us what you think, and every future version and edition stays free for you.</p></section>';
if ($erro !== '') echo '<div class="wrap"><p class="aviso aviso--erro" role="alert">' . bt_e($erro) . '</p></div>';
echo '<section class="wrap beta-passos"><div class="cartao" id="join"><h2>Take your place</h2>';
echo '<form method="post"><input type="hidden" name="c" value="' . bt_e($c) . '">';
echo '<label class="aceito"><input type="checkbox" name="aceito" value="1" required> <span>I have read the <a href="./#privacy">conditions and the privacy notice</a> and I agree.</span></label>';
echo '<button class="botao">Accept the invite</button></form>';
echo '<p class="nota">Keep the email with this link: it is also how you get back to your page.</p></div></section>';
bt_rodape();
