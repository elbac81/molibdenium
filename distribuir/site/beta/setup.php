<?php
// tonedraw.com/beta — a primeira configuração, só para o dono: abre com a chave (?k=…), que não está em lado
// nenhum do site (aqui só o sha256 dela). Escolhe-se a password do dono e o email que recebe os pedidos de convite.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

$hash = getenv('TONEDRAW_BETA_SETUP_HASH') ?: BT_SETUP_HASH;
bt_sessao();
// Depois de haver dono, a chave deixa de abrir a página: só o dono, com a sessão dele (a chave passou pelo endereço e o resumo dela é público).
$haDono = bt_pronto();
if ($haDono && !bt_dono()) { http_response_code(404); exit; }
if ($haDono && !isset($_GET['k']) && (int) ($_SESSION['bt_setup'] ?? 0) < time() - 1800) $_SESSION['bt_setup'] = time();
$dentro = (int) ($_SESSION['bt_setup'] ?? 0) >= time() - 1800;
if (isset($_GET['k'])) {
    if (!bt_limite('setup|' . bt_ip(), 10, 3600) || !hash_equals($hash, hash('sha256', (string) $_GET['k']))) { http_response_code(404); exit; }
    bt_sessao(true);
    session_regenerate_id(true);
    $_SESSION['bt_setup'] = time();
    bt_ir('setup.php');   // a chave sai do endereço
}
if (!$dentro) { http_response_code(404); exit; }

$dito = ''; $erro = '';
if ($_SERVER['REQUEST_METHOD'] === 'POST' && bt_token_ok()) {
    $p1 = (string) ($_POST['senha'] ?? '');
    $p2 = (string) ($_POST['senha2'] ?? '');
    $avisar = bt_email_limpo((string) ($_POST['avisar'] ?? ''));
    if ($p1 === '' && !$haDono) $erro = 'Falta a password.';
    elseif ($p1 !== '' && mb_strlen($p1) < BT_PASS_MIN) $erro = 'A password tem de ter pelo menos ' . BT_PASS_MIN . ' letras.';
    elseif ($p1 !== $p2) $erro = 'As duas passwords não são iguais.';
    elseif ($avisar === '') $erro = 'Falta o email que recebe os pedidos de convite.';
    else {
        $v = bt_tranca(function () use ($p1, $avisar) {
            $c = bt_config();
            if ($p1 !== '') { $c['senha'] = password_hash($p1, PASSWORD_DEFAULT); $c['senha_v'] = (int) $c['senha_v'] + 1; }
            $c['avisar'] = $avisar;
            if ($c['contacto'] === '') $c['contacto'] = $avisar;
            $c['aberto'] = !empty($_POST['aberto']);
            bt_gravar('config', $c);
            return (int) $c['senha_v'];
        });
        session_regenerate_id(true);
        $_SESSION['bt_dono'] = $v;   // quem configurou fica dentro
        unset($_SESSION['bt_setup']);
        bt_ir('admin.php?m=1');
    }
}
$c = bt_config();
bt_cabecalho('Tonedraw beta: configuração');
echo '<section class="wrap beta-admin"><h1>Configuração dos beta testers</h1>';
if ($erro !== '') echo '<p class="aviso aviso--erro" role="alert">' . bt_e($erro) . '</p>';
echo '<div class="cartao"><h2>' . ($haDono ? 'Mudar a password ou o email' : 'A sua password e o seu email') . '</h2>';
echo '<p>Quem quer testar deixa o email na página. O pedido fica guardado na gestão e chega-lhe um aviso por email; é da gestão que manda cada convite. A gestão abre-se em <strong>' . bt_e(bt_base()) . 'admin.php</strong> com esta password.</p>';
echo '<form method="post"><input type="hidden" name="token" value="' . bt_token() . '">';
echo '<label>Password do dono (pelo menos ' . BT_PASS_MIN . ' letras)' . ($haDono ? '; em branco fica a mesma' : '') . '<input type="password" name="senha" autocomplete="new-password"' . ($haDono ? '' : ' required') . '></label>';
echo '<label>Outra vez<input type="password" name="senha2" autocomplete="new-password"' . ($haDono ? '' : ' required') . '></label>';
echo '<label>Email que recebe os pedidos de convite e o feedback<input type="email" name="avisar" value="' . bt_e($c['avisar']) . '" required></label>';
echo '<label class="aceito"><input type="checkbox" name="aberto" value="1"' . (!$haDono || $c['aberto'] ? ' checked' : '') . '> <span>Aceitar pedidos de convite já (desligado, a página diz «Invites open soon»)</span></label>';
echo '<button class="botao botao--pequeno">Guardar</button></form>';
echo '<p class="nota">Esta página fecha-se sozinha meia hora depois de aberta com a chave. Depois de guardar, a chave deixa de servir: muda-se tudo na gestão, com a password.</p></div></section>';
bt_rodape();
