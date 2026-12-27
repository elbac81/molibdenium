<?php
// tonedraw.com/beta — a página do dono: quem se inscreveu, quem usa mesmo o programa (dias, minutos, versão) e o
// feedback de cada um; marcar quem fica com as versões de graça, tirar quem não testou, exportar em CSV.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

if (!bt_dono()) { http_response_code(404); exit; }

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
        bt_alterar(function (array &$l) use ($id) { $l = array_values(array_filter($l, fn ($t) => $t['id'] !== $id)); });
        bt_ir('admin.php?m=2');
    }
    if ($acao === 'config') {
        $contacto = trim((string) ($_POST['contacto'] ?? ''));
        $avisar = trim((string) ($_POST['avisar'] ?? ''));
        bt_tranca(function () use ($contacto, $avisar) {
            $c = bt_config();
            $c['contacto'] = filter_var($contacto, FILTER_VALIDATE_EMAIL) ? $contacto : '';
            $c['avisar'] = filter_var($avisar, FILTER_VALIDATE_EMAIL) ? $avisar : '';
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
if (isset($_GET['m'])) echo '<p class="aviso aviso--ok" role="status">' . ($_GET['m'] === '2' ? 'Tirado. O lugar ficou livre.' : 'Guardado.') . '</p>';
echo '<dl class="numeros"><div><dt>Inscritos</dt><dd>' . $l['tomados'] . ' de ' . BT_TOTAL . '</dd></div><div><dt>Já usaram</dt><dd>' . $usam . '</dd></div><div><dt>Deram feedback</dt><dd>' . $comFeedback . '</dd></div><div><dt>Ficam de graça</dt><dd>' . $ficam . '</dd></div></dl>';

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
if (!$todos) echo '<p>Ainda ninguém se inscreveu.</p>';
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
echo '<label class="aceito"><input type="checkbox" name="aberto" value="1"' . ($cfg['aberto'] ? ' checked' : '') . '> <span>Inscrições abertas (enquanto estiver desligado, a página diz «Sign-ups open soon»)</span></label>';
echo '<label>Email que recebe os avisos (inscrição nova, feedback); vazio = sem avisos<input type="email" name="avisar" value="' . bt_e($cfg['avisar']) . '"></label>';
echo '<label>Email de contacto que aparece na página, na privacidade; vazio = não aparece<input type="email" name="contacto" value="' . bt_e($cfg['contacto']) . '"></label>';
echo '<button class="botao botao--pequeno">Guardar</button></form>';
echo '<form method="post" action="./"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="sair"><button class="ligacao">Sair</button></form></div></section>';
bt_rodape();
