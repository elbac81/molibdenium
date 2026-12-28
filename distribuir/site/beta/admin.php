<?php
// tonedraw.com/beta — a página do dono (entra-se com a password): os pedidos de convite e os convites enviados, quem
// é tester, quem usa mesmo o programa (dias, minutos, versão) e o feedback de cada um; marcar quem fica com as versões
// de graça, tirar quem não testou, exportar em CSV.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

if (!bt_pronto()) { http_response_code(404); exit; }   // antes da configuração não há nada para ver
if (!bt_dono()) {
    // A entrada do dono: a password escolhida na configuração.
    $erro = '';
    if ($_SERVER['REQUEST_METHOD'] === 'POST') {
        if (!bt_limite('dono|' . bt_ip(), 10, 3600)) $erro = 'Tentativas a mais. Espere uma hora.';
        elseif (password_verify((string) ($_POST['senha'] ?? ''), bt_config()['senha'])) {
            bt_sessao(true);
            session_regenerate_id(true);
            $_SESSION['bt_dono'] = (int) bt_config()['senha_v'];
            bt_ir('admin.php');
        } else $erro = 'A password não está certa.';
    }
    bt_cabecalho('Tonedraw beta: gestão');
    echo '<section class="wrap beta-admin"><h1>Gestão dos beta testers</h1>';
    if ($erro !== '') echo '<p class="aviso aviso--erro" role="alert">' . bt_e($erro) . '</p>';
    echo '<div class="cartao"><form method="post"><label>Password do dono<input type="password" name="senha" required autocomplete="current-password" autofocus></label><button class="botao botao--pequeno">Entrar</button></form></div></section>';
    bt_rodape();
    exit;
}

// Faz (ou refaz) o convite de um pedido: devolve o link, ou '' se não há lugar. O código só existe aqui e no link; guarda-se o resumo.
function bt_admin_convida(string $id): string
{
    $codigo = bin2hex(random_bytes(16));
    $ok = bt_alterar_pedidos(function (array &$l) use ($id, $codigo) {
        foreach ($l as &$p) {
            if ($p['id'] !== $id || ($p['estado'] ?? '') === 'aceite') continue;
            if (($p['estado'] ?? '') !== 'convidado' && count(bt_testers()) + count(array_filter($l, fn ($x) => ($x['estado'] ?? '') === 'convidado')) >= BT_TOTAL) return false;
            $p['estado'] = 'convidado';
            $p['convite'] = hash('sha256', $codigo);
            $p['convidado_t'] = time();
            return true;
        }
        return false;
    });
    return $ok ? bt_base() . 'convite.php?c=' . $codigo : '';
}

if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    if (!bt_token_ok()) bt_ir('admin.php');
    $acao = (string) ($_POST['acao'] ?? '');
    $id = (string) ($_POST['id'] ?? '');
    if ($acao === 'tester') {
        $notas = mb_substr(trim((string) ($_POST['notas'] ?? '')), 0, 2000);
        $qualifica = !empty($_POST['qualifica']);
        bt_alterar(function (array &$l) use ($id, $notas, $qualifica) {
            foreach ($l as &$t) if ($t['id'] === $id) { $t['notas'] = $notas; $t['qualifica'] = $qualifica; }
        });
        bt_ir('admin.php?t=' . rawurlencode($id) . '&m=1');
    }
    if ($acao === 'tirar' && !empty($_POST['certo'])) {
        $quem = bt_tester($id);
        bt_alterar(function (array &$l) use ($id) { $l = array_values(array_filter($l, fn ($t) => $t['id'] !== $id)); });
        if ($quem !== null) bt_esquecer_pedido($id, (string) $quem['email']);
        bt_ir('admin.php?m=2');
    }
    // Os pedidos de convite: convidar (ou fazer um link novo), convidar um email diretamente, recusar, retirar o convite, apagar.
    if ($acao === 'convidar' || $acao === 'convidar_email') {
        if ($acao === 'convidar_email') {
            $email = bt_email_limpo((string) ($_POST['email'] ?? ''));
            if ($email === '') bt_ir('admin.php?m=4#pedidos');
            $id = bt_alterar_pedidos(function (array &$l) use ($email) {
                foreach ($l as $p) if (($p['email'] ?? '') === $email) return (string) $p['id'];
                $l[] = ['id' => bin2hex(random_bytes(8)), 'email' => $email, 'nome' => '', 'texto' => '', 't' => time(), 'estado' => 'novo', 'direto' => true];
                return (string) $l[count($l) - 1]['id'];
            });
        }
        $link = bt_admin_convida($id);
        if ($link === '') bt_ir('admin.php?m=3#pedidos');
        $para = '';
        foreach (bt_pedidos() as $p) if ($p['id'] === $id) $para = (string) $p['email'];
        $enviado = !empty($_POST['enviar']) && bt_mail($para, 'Your Tonedraw beta invite', bt_convite_texto($link), bt_config()['contacto']);
        $_SESSION['bt_convite'] = ['para' => $para, 'link' => $link, 'enviado' => $enviado];   // mostra-se uma vez, a seguir
        bt_ir('admin.php#convite');
    }
    if ($acao === 'recusar' || $acao === 'retirar' || $acao === 'apagar_pedido') {
        bt_alterar_pedidos(function (array &$l) use ($id, $acao) {
            foreach ($l as $k => &$p) {
                if ($p['id'] !== $id || ($p['estado'] ?? '') === 'aceite') continue;
                if ($acao === 'apagar_pedido') { unset($l[$k]); break; }
                $p['estado'] = $acao === 'recusar' ? 'recusado' : 'novo';
                unset($p['convite'], $p['convidado_t']);
            }
            unset($p);
            $l = array_values($l);
        });
        bt_ir('admin.php?m=1#pedidos');
    }
    if ($acao === 'config') {
        $contacto = trim((string) ($_POST['contacto'] ?? ''));
        $avisar = trim((string) ($_POST['avisar'] ?? ''));
        bt_tranca(function () use ($contacto, $avisar) {
            $c = bt_config();
            $c['contacto'] = bt_email_limpo($contacto);
            $c['avisar'] = bt_email_limpo($avisar);
            $c['aberto'] = !empty($_POST['aberto']);
            bt_gravar('config', $c);
        });
        bt_ir('admin.php?m=1#definicoes');
    }
    bt_ir('admin.php');
}

$todos = bt_testers();
usort($todos, fn ($a, $b) => $a['lugar'] <=> $b['lugar']);

if (isset($_GET['csv'])) {
    header('Content-Type: text/csv; charset=UTF-8');
    header('Content-Disposition: attachment; filename="tonedraw-beta-' . gmdate('Y-m-d') . '.csv"');
    $o = fopen('php://output', 'w');
    fwrite($o, "\xEF\xBB\xBF");
    $limpa = fn ($s) => preg_match('/^[=+\-@\t\r]/', (string) $s) ? "'" . $s : (string) $s;   // nada que o Excel leia como fórmula
    fputcsv($o, ['Lugar', 'Nome', 'Email', 'Inscrito', 'Dias de uso', 'Minutos aberto', 'Minutos a tocar', 'Último uso', 'Versão', 'Windows', 'Feedback', 'Fica de graça', 'Notas'], ';', '"', '');
    foreach ($todos as $t) {
        $u = bt_uso($t);
        fputcsv($o, [$t['lugar'], $limpa($t['nome']), $limpa($t['email']), gmdate('Y-m-d', (int) $t['criado']), $u['dias'], $u['aberto'], $u['tocado'], $u['ultimo'], $u['versao'],
                     $limpa($t['so'] ?? ''), count($t['feedback'] ?? []), !empty($t['qualifica']) ? 'sim' : 'não', $limpa($t['notas'] ?? '')], ';', '"', '');
    }
    exit;
}

$l = bt_lugares($todos);
$cfg = bt_config();
$token = bt_token();
$usam = 0; $comFeedback = 0; $ficam = 0;
foreach ($todos as $t) {
    if (bt_uso($t)['dias'] > 0) $usam++;
    if (!empty($t['feedback'])) $comFeedback++;
    if (!empty($t['qualifica'])) $ficam++;
}
bt_cabecalho('Tonedraw beta: gestão');
echo '<section class="wrap beta-admin"><h1>Beta testers</h1>';
$ditos = ['2' => ['ok', 'Tirado. O lugar ficou livre.'], '3' => ['erro', 'Não há lugares livres: os 100 estão dados (testers e convites por aceitar).'], '4' => ['erro', 'Esse email não parece certo.']];
if (isset($_GET['m'])) { $d = $ditos[(string) $_GET['m']] ?? ['ok', 'Guardado.']; echo '<p class="aviso aviso--' . $d[0] . '" role="status">' . $d[1] . '</p>'; }
$pedidos = bt_pedidos();
usort($pedidos, fn ($a, $b) => ($b['t'] ?? 0) <=> ($a['t'] ?? 0));
$novos = array_values(array_filter($pedidos, fn ($p) => ($p['estado'] ?? '') === 'novo'));
$convidados = array_values(array_filter($pedidos, fn ($p) => ($p['estado'] ?? '') === 'convidado'));
$recusados = array_values(array_filter($pedidos, fn ($p) => ($p['estado'] ?? '') === 'recusado'));
echo '<dl class="numeros"><div><dt>Pedidos por ver</dt><dd>' . count($novos) . '</dd></div><div><dt>Convites por aceitar</dt><dd>' . count($convidados) . '</dd></div><div><dt>Testers</dt><dd>' . $l['testers'] . ' de ' . BT_TOTAL . '</dd></div><div><dt>Já usaram</dt><dd>' . $usam . '</dd></div><div><dt>Deram feedback</dt><dd>' . $comFeedback . '</dd></div><div><dt>Ficam de graça</dt><dd>' . $ficam . '</dd></div></dl>';

// O convite acabado de fazer: o link (só se vê agora), para mandar do seu email ou copiar.
if (!empty($_SESSION['bt_convite'])) {
    $cv = $_SESSION['bt_convite'];
    unset($_SESSION['bt_convite']);
    $corpo = bt_convite_texto((string) $cv['link']);
    echo '<div class="cartao" id="convite"><h2>Convite para ' . bt_e($cv['para']) . '</h2>';
    echo '<p>' . (!empty($cv['enviado']) ? 'O servidor mandou-lhe o convite por email. Se quiser, mande-o também do seu email (chega melhor).' : 'O convite está feito. Falta mandá-lo: abra-o no seu email ou copie o link.') . '</p>';
    echo '<p class="codigo"><code id="link-convite">' . bt_e($cv['link']) . '</code> <button type="button" class="botao botao--pequeno" data-copiar="link-convite">Copiar</button></p>';
    echo '<p><a class="botao botao--pequeno" href="mailto:' . bt_e(rawurlencode((string) $cv['para'])) . '?subject=' . bt_e(rawurlencode('Your Tonedraw beta invite')) . '&amp;body=' . bt_e(rawurlencode($corpo)) . '">Abrir no meu email</a></p>';
    echo '<p class="nota">O link só aparece agora (fica guardado só o resumo dele). Se o perder, faça outro em «Novo link»: o antigo deixa de servir.</p></div>';
}

echo '<div class="cartao" id="pedidos"><h2>Pedidos de convite</h2>';
$botao = fn (string $acao, string $id, string $texto, string $extra = '') => '<form method="post" class="em-linha"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="' . $acao . '"><input type="hidden" name="id" value="' . bt_e($id) . '">' . $extra . '<button class="botao botao--pequeno' . ($acao === 'convidar' ? '' : ' botao--linha') . '">' . $texto . '</button></form>';
$enviar = '<input type="hidden" name="enviar" value="1">';
if (!$novos) echo '<p>Nenhum pedido por ver.</p>';
else {
    echo '<div class="rola"><table class="tabela"><thead><tr><th>Quando</th><th>Email</th><th>O que escreveu</th><th></th></tr></thead><tbody>';
    foreach ($novos as $p) {
        echo '<tr><td>' . gmdate('Y-m-d', (int) $p['t']) . '</td><td>' . bt_e($p['email']) . (($p['nome'] ?? '') !== '' ? '<br><small>' . bt_e($p['nome']) . '</small>' : '') . '</td><td>' . nl2br(bt_e($p['texto'] ?? '')) . '</td>';
        echo '<td>' . $botao('convidar', $p['id'], 'Convidar', $enviar) . ' ' . $botao('recusar', $p['id'], 'Recusar') . '</td></tr>';
    }
    echo '</tbody></table></div>';
}
if ($convidados) {
    echo '<h3>Convites por aceitar (' . count($convidados) . '): cada um guarda um lugar</h3><div class="rola"><table class="tabela"><thead><tr><th>Convidado a</th><th>Email</th><th></th></tr></thead><tbody>';
    foreach ($convidados as $p) echo '<tr><td>' . gmdate('Y-m-d', (int) ($p['convidado_t'] ?? $p['t'])) . '</td><td>' . bt_e($p['email']) . '</td><td>' . $botao('convidar', $p['id'], 'Novo link') . ' ' . $botao('retirar', $p['id'], 'Retirar o convite') . '</td></tr>';
    echo '</tbody></table></div>';
}
if ($recusados) {
    echo '<details><summary>Recusados (' . count($recusados) . ')</summary><div class="rola"><table class="tabela"><tbody>';
    foreach ($recusados as $p) echo '<tr><td>' . gmdate('Y-m-d', (int) $p['t']) . '</td><td>' . bt_e($p['email']) . '</td><td>' . $botao('convidar', $p['id'], 'Convidar', $enviar) . ' ' . $botao('apagar_pedido', $p['id'], 'Apagar') . '</td></tr>';
    echo '</tbody></table></div></details>';
}
echo '<form method="post" class="direto"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="convidar_email"><input type="hidden" name="enviar" value="1">';
echo '<label>Convidar alguém que não pediu (o email)<input type="email" name="email" required></label><button class="botao botao--pequeno">Convidar</button></form>';
echo '<p class="nota">«Convidar» faz o link, tenta mandá-lo por email a partir do servidor e mostra-o para o mandar também do seu email. O contador da página desce logo.</p></div>';

// Um tester ao pormenor.
$um = isset($_GET['t']) ? bt_tester((string) $_GET['t']) : null;
if ($um !== null) {
    $u = bt_uso($um);
    echo '<div class="cartao" id="tester"><h2>N.º ' . (int) $um['lugar'] . ' · ' . bt_e($um['nome']) . '</h2>';
    echo '<p><a href="mailto:' . bt_e($um['email']) . '">' . bt_e($um['email']) . '</a> · inscrito a ' . gmdate('Y-m-d', (int) $um['criado']) . ' · código ' . bt_e($um['codigo']) . (isset($um['so']) ? ' · ' . bt_e($um['so']) : '') . '</p>';
    echo '<p>' . ($u['dias'] === 0 ? 'Ainda não ligou o programa.' : 'Usou em <strong>' . $u['dias'] . '</strong> dia(s): ' . bt_tempo($u['aberto']) . ' aberto, ' . bt_tempo($u['tocado']) . ' a tocar. Último: ' . bt_e($u['ultimo']) . ', versão ' . bt_e($u['versao']) . '.') . '</p>';
    $dias = $um['uso'] ?? [];
    if ($dias) {
        krsort($dias);
        echo '<table class="tabela"><thead><tr><th>Dia</th><th>Aberto</th><th>A tocar</th><th>Versão</th></tr></thead><tbody>';
        foreach (array_slice($dias, 0, 60, true) as $dia => $x) echo '<tr><td>' . bt_e((string) $dia) . '</td><td>' . bt_tempo((int) $x['a']) . '</td><td>' . bt_tempo((int) $x['t']) . '</td><td>' . bt_e((string) ($x['v'] ?? '')) . '</td></tr>';
        echo '</tbody></table>';
    }
    echo '<h3>Feedback (' . count($um['feedback'] ?? []) . ')</h3>';
    if (empty($um['feedback'])) echo '<p>Nenhum.</p>';
    else {
        echo '<ul class="enviados">';
        foreach (array_reverse($um['feedback']) as $f) echo '<li><time>' . gmdate('Y-m-d H:i', (int) $f['t']) . '</time> <small>' . bt_e(($f['de'] ?? '') . (isset($f['v']) && $f['v'] !== '' ? ' ' . $f['v'] : '')) . '</small><br>' . nl2br(bt_e($f['texto'])) . '</li>';
        echo '</ul>';
    }
    echo '<form method="post"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="tester"><input type="hidden" name="id" value="' . bt_e($um['id']) . '">';
    echo '<label class="aceito"><input type="checkbox" name="qualifica" value="1"' . (!empty($um['qualifica']) ? ' checked' : '') . '> <span>Fica com as versões de graça para sempre</span></label>';
    echo '<label>Notas (só para si)<textarea name="notas" rows="3" maxlength="2000">' . bt_e($um['notas'] ?? '') . '</textarea></label><button class="botao botao--pequeno">Guardar</button></form>';
    echo '<details><summary>Tirar este tester</summary><form method="post"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="tirar"><input type="hidden" name="id" value="' . bt_e($um['id']) . '">';
    echo '<p>Apaga a inscrição, o uso e o feedback dele, e o lugar volta a ficar livre no contador. Não se desfaz.</p><label><input type="checkbox" name="certo" value="1" required> Sim, tirar</label> <button class="botao botao--pequeno botao--perigo">Tirar</button></form></details></div>';
}

echo '<p class="acoes-admin"><a href="admin.php?csv=1">Descarregar em CSV (Excel)</a></p>';
if (!$todos) echo '<p>Ainda não há testers: os convites aceites aparecem aqui.</p>';
else {
    echo '<div class="rola"><table class="tabela"><thead><tr><th>N.º</th><th>Nome</th><th>Inscrito</th><th>Dias de uso</th><th>A tocar</th><th>Último uso</th><th>Versão</th><th>Feedback</th><th>De graça</th></tr></thead><tbody>';
    foreach ($todos as $t) {
        $u = bt_uso($t);
        echo '<tr' . ($um !== null && $um['id'] === $t['id'] ? ' class="este"' : '') . '><td>' . (int) $t['lugar'] . '</td><td><a href="admin.php?t=' . bt_e($t['id']) . '#tester">' . bt_e($t['nome'] !== '' ? $t['nome'] : $t['email']) . '</a><br><small>' . bt_e($t['email']) . '</small></td>';
        echo '<td>' . gmdate('Y-m-d', (int) $t['criado']) . '</td><td>' . ($u['dias'] ?: '—') . '</td><td>' . ($u['dias'] ? bt_tempo($u['tocado']) : '—') . '</td><td>' . bt_e((string) ($u['ultimo'] ?: '—')) . '</td><td>' . bt_e((string) ($u['versao'] ?: '—')) . '</td>';
        echo '<td>' . (count($t['feedback'] ?? []) ?: '—') . '</td><td>' . (!empty($t['qualifica']) ? 'sim' : '—') . '</td></tr>';
    }
    echo '</tbody></table></div>';
}

echo '<div class="cartao" id="definicoes"><h2>Definições</h2><form method="post"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="config">';
echo '<label class="aceito"><input type="checkbox" name="aberto" value="1"' . ($cfg['aberto'] ? ' checked' : '') . '> <span>Aceitar pedidos de convite (enquanto estiver desligado, a página diz «Invites open soon»)</span></label>';
echo '<label>Email que recebe os avisos (pedido de convite, convite aceite, feedback); vazio = sem avisos<input type="email" name="avisar" value="' . bt_e($cfg['avisar']) . '"></label>';
echo '<label>Email de contacto que aparece na página, na privacidade; vazio = não aparece<input type="email" name="contacto" value="' . bt_e($cfg['contacto']) . '"></label>';
echo '<button class="botao botao--pequeno">Guardar</button></form>';
echo '<p><a href="setup.php">Mudar a password</a></p>';
echo '<form method="post" action="./"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="sair"><button class="ligacao">Sair</button></form></div></section>';
echo "<script>document.addEventListener('click', function (e) { var b = e.target.closest('[data-copiar]'); if (!b) return; var t = document.getElementById(b.dataset.copiar).textContent; (navigator.clipboard ? navigator.clipboard.writeText(t) : Promise.reject()).then(function () { b.textContent = 'Copiado'; }, function () { b.textContent = 'Selecione e copie'; }); });</script>";
bt_rodape();
