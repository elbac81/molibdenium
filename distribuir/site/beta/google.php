<?php
// tonedraw.com/beta — a ida ao Google e a volta: inscreve (se houver lugar), entra, ou faz do dono o dono.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

if (!bt_google_pronto()) bt_ir('./');

// A volta do Google.
if (isset($_GET['code']) || isset($_GET['error'])) {
    if (!bt_sessao() || empty($_SESSION['bt_estado']) || !hash_equals((string) $_SESSION['bt_estado'], (string) ($_GET['state'] ?? ''))) bt_ir('./?m=expired');
    $quer = (string) ($_SESSION['bt_quer'] ?? 'entrar');
    unset($_SESSION['bt_estado'], $_SESSION['bt_quer']);
    if (isset($_GET['error'])) bt_ir('./?m=cancelled');
    $quem = bt_google_quem((string) $_GET['code']);
    if ($quem === null) bt_ir('./?m=google');
    session_regenerate_id(true);
    unset($_SESSION['bt_id']);   // a conta pode ser outra
    $_SESSION['bt_sub'] = $quem['sub'];

    // O dono: só logo a seguir à página da configuração, aberta com a chave.
    if ($quer === 'dono') {
        if ((int) ($_SESSION['bt_setup'] ?? 0) < time() - 1800) bt_ir('./?m=expired');
        bt_tranca(function () use ($quem) {
            $c = bt_config();
            if (!in_array($quem['sub'], $c['donos'], true)) $c['donos'][] = $quem['sub'];
            if ($c['avisar'] === '') $c['avisar'] = $quem['email'];
            bt_gravar('config', $c);
        });
        unset($_SESSION['bt_setup']);
        bt_ir('admin.php');
    }

    // Já inscrito: entra. Senão, inscreve-se se foi isso que pediu e ainda há lugar.
    $r = bt_alterar(function (array &$l) use ($quem, $quer) {
        foreach ($l as $t) if (($t['sub'] ?? '') === $quem['sub']) return ['id' => $t['id'], 'novo' => false];
        if ($quer !== 'inscrever') return ['id' => '', 'm' => 'notyet'];
        if (!bt_config()['aberto']) return ['id' => '', 'm' => 'closed'];
        if (count($l) >= BT_TOTAL) return ['id' => '', 'm' => 'full'];
        $lugares = array_column($l, 'lugar');
        $codigos = array_column($l, 'codigo');
        $lugar = 1;
        while (in_array($lugar, $lugares, true)) $lugar++;
        do { $codigo = bt_codigo_novo(); } while (in_array($codigo, $codigos, true));
        $novo = ['id' => bin2hex(random_bytes(8)), 'sub' => $quem['sub'], 'nome' => $quem['nome'], 'email' => $quem['email'],
                 'lugar' => $lugar, 'criado' => time(), 'codigo' => $codigo, 'uso' => new stdClass(), 'feedback' => [], 'notas' => '', 'qualifica' => false];
        $l[] = $novo;
        return ['id' => $novo['id'], 'novo' => true, 'lugar' => $lugar];
    });
    if ($r['id'] === '') {
        if (bt_dono()) bt_ir('admin.php');
        bt_ir('./?m=' . $r['m']);
    }
    $_SESSION['bt_id'] = $r['id'];
    if (!empty($r['novo'])) {
        $l = bt_lugares();
        bt_avisar("Tonedraw: beta tester n.º {$r['lugar']}", "Inscreveu-se: {$quem['nome']} <{$quem['email']}>\nLugar {$r['lugar']}; faltam {$l['livres']} de {$l['total']}.\n\n" . bt_base() . 'admin.php');
        bt_ir('./?m=welcome');
    }
    bt_ir('./');
}

// A ida: inscrever (com as condições aceites), entrar, ou o dono a seguir à configuração.
$quer = isset($_GET['dono']) ? 'dono' : (string) ($_POST['acao'] ?? '');
if (!in_array($quer, ['inscrever', 'entrar', 'dono'], true)) bt_ir('./');
// Só o formulário desta página inscreve: um formulário noutro site não o faz por ninguém.
$deFora = !in_array((string) ($_SERVER['HTTP_SEC_FETCH_SITE'] ?? 'same-origin'), ['same-origin', 'none'], true)
          || (isset($_SERVER['HTTP_ORIGIN']) && rtrim((string) $_SERVER['HTTP_ORIGIN'], '/') !== rtrim(substr(bt_base(), 0, (int) strpos(bt_base(), '/', 8)), '/'));
if ($quer !== 'dono' && $deFora) bt_ir('./');
if ($quer === 'inscrever' && empty($_POST['aceito'])) bt_ir('./?m=accept#join');
if (!bt_limite('google|' . bt_ip(), 30, 3600)) bt_ir('./?m=slow');
bt_sessao(true);
if ($quer === 'dono' && (int) ($_SESSION['bt_setup'] ?? 0) < time() - 1800) bt_ir('./');
$_SESSION['bt_estado'] = bin2hex(random_bytes(16));
$_SESSION['bt_quer'] = $quer;
bt_ir(bt_google_url($_SESSION['bt_estado']));
