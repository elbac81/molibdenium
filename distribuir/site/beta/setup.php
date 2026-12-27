<?php
// tonedraw.com/beta — a primeira configuração, só para o dono: abre com a chave (?k=…), que não está em lado
// nenhum do site (aqui só o sha256 dela). Escreve-se o cliente do Google e entra-se com a conta que fica dona.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

$hash = getenv('TONEDRAW_BETA_SETUP_HASH') ?: BT_SETUP_HASH;
bt_sessao();
// Depois de haver dono, a chave deixa de abrir a página: só o dono, com a sessão dele (a chave passou pelo endereço e o resumo dela é público).
$haDono = bt_config()['donos'] !== [];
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

$dito = '';
if ($_SERVER['REQUEST_METHOD'] === 'POST' && bt_token_ok()) {
    $id = trim((string) ($_POST['google_id'] ?? ''));
    $segredo = trim((string) ($_POST['google_secret'] ?? ''));
    if (!preg_match('/^[0-9A-Za-z._-]{20,200}$/', $id)) $dito = 'O ID do cliente não parece certo (acaba em .apps.googleusercontent.com).';
    else {
        bt_tranca(function () use ($id, $segredo) {
            $c = bt_config();
            $c['google_id'] = $id;
            if ($segredo !== '') $c['google_secret'] = $segredo;
            bt_gravar('config', $c);
        });
        $dito = bt_google_pronto() ? 'Guardado. Falta entrar com a sua conta do Google, em baixo.' : 'Guardado o ID. Falta o segredo do cliente.';
    }
}
$c = bt_config();
bt_cabecalho('Tonedraw beta: configuração');
echo '<section class="wrap beta-admin"><h1>Configuração dos beta testers</h1>';
if ($dito !== '') echo '<p class="aviso aviso--ok" role="status">' . bt_e($dito) . '</p>';
echo '<div class="cartao"><h2>1. O cliente do Google</h2>';
echo '<p>Na Google Cloud (console.cloud.google.com): criar um projeto, em «APIs e serviços › Ecrã de consentimento OAuth» escolher «Externo», dar o nome Tonedraw e publicar; em «Credenciais» criar um «ID de cliente OAuth» do tipo «Aplicação Web» com este URI de redirecionamento autorizado:</p>';
echo '<p class="codigo"><code>' . bt_e(bt_google_volta()) . '</code></p>';
echo '<form method="post"><input type="hidden" name="token" value="' . bt_token() . '">';
echo '<label>ID do cliente<input type="text" name="google_id" value="' . bt_e($c['google_id']) . '" required autocomplete="off"></label>';
echo '<label>Segredo do cliente' . ($c['google_secret'] !== '' ? ' (já está guardado; em branco fica o mesmo)' : '') . '<input type="password" name="google_secret" autocomplete="off"' . ($c['google_secret'] === '' ? ' required' : '') . '></label>';
echo '<button class="botao botao--pequeno">Guardar</button></form></div>';
echo '<div class="cartao"><h2>2. A sua conta</h2>';
if (bt_google_pronto()) echo '<p>Entre com a conta do Google que vai gerir os beta testers. Fica como dona, e as inscrições novas e o feedback avisam esse email.</p><p><a class="botao botao--pequeno" href="google.php?dono=1">Entrar com o Google como dono</a></p>';
else echo '<p>Primeiro guarde o cliente do Google, em cima.</p>';
echo '<p class="nota">Donos agora: ' . count($c['donos']) . '. Esta página fecha-se sozinha meia hora depois de aberta com a chave.</p></div></section>';
bt_rodape();
