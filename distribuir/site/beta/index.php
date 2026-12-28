<?php
// tonedraw.com/beta — a página dos beta testers: os lugares que faltam, o pedido de convite (o email; o dono
// recebe-o e manda o convite) e, para quem já aceitou um, o código para o programa, o uso que o programa contou e o feedback.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

$eu = bt_eu();
$aviso = '';

// --- O que o tester faz na sua página ---
if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $acao = (string) ($_POST['acao'] ?? '');
    if ($acao === 'sair') { if (bt_token_ok()) bt_sair(); bt_ir('./'); }
    // Pedir um convite: só o email (o nome e duas linhas, se quiser). Sem sessão nem cookies.
    if ($acao === 'pedir') {
        $deFora = !in_array((string) ($_SERVER['HTTP_SEC_FETCH_SITE'] ?? 'same-origin'), ['same-origin', 'none'], true);
        $cfg = bt_config();
        if ($deFora || !bt_pronto() || !$cfg['aberto']) bt_ir('./?m=closed#join');
        if (!empty($_POST['site'])) bt_ir('./?m=asked#join');            // a armadilha: um campo que as pessoas não veem
        if (!bt_form_ok((string) ($_POST['t0'] ?? ''))) bt_ir('./?m=expired#join');
        if (empty($_POST['aceito'])) bt_ir('./?m=accept#join');
        $email = bt_email_limpo((string) ($_POST['email'] ?? ''));
        if ($email === '') bt_ir('./?m=email#join');
        if (!bt_limite('pedir|' . bt_ip(), BT_PEDIDOS_HORA, 3600)) bt_ir('./?m=slow#join');
        $limpa = fn (string $x, int $n) => mb_substr(trim(preg_replace('/[\x00-\x08\x0B\x0C\x0E-\x1F]/', '', str_replace("\r", '', $x)) ?? ''), 0, $n);
        $nome = $limpa(str_replace("\n", ' ', (string) ($_POST['nome'] ?? '')), 120);
        $texto = $limpa((string) ($_POST['texto'] ?? ''), 600);
        $novo = bt_alterar_pedidos(function (array &$l) use ($email, $nome, $texto) {
            foreach ($l as $p) if (($p['email'] ?? '') === $email) return false;   // já pediu: a resposta é a mesma, sem dizer a quem pergunta
            foreach (bt_testers() as $t) if (($t['email'] ?? '') === $email) return false;
            // Os pedidos sem convite (ou recusados) com mais de seis meses saem.
            $l = array_values(array_filter($l, fn ($p) => !in_array($p['estado'] ?? '', ['novo', 'recusado'], true) || (int) ($p['t'] ?? 0) > time() - 183 * 86400));
            if (count($l) >= BT_PEDIDOS_MAX) return false;
            $l[] = ['id' => bin2hex(random_bytes(8)), 'email' => $email, 'nome' => $nome, 'texto' => $texto, 't' => time(), 'estado' => 'novo'];
            return true;
        });
        if ($novo) bt_avisar('Tonedraw: pedido de convite', "Pediu um convite: $email" . ($nome !== '' ? " ($nome)" : '') . ($texto !== '' ? "\n\n$texto" : '') . "\n\nPara convidar: " . bt_base() . 'admin.php#pedidos');
        bt_ir('./?m=asked#join');
    }
    // Entrar sem o link do convite: o email e o código de beta (o que está colado no programa).
    if ($acao === 'entrar') {
        if (!bt_limite('entrar|' . bt_ip(), 20, 3600)) bt_ir('./?m=slow#signin');
        $email = bt_email_limpo((string) ($_POST['email'] ?? ''));
        $codigo = bt_codigo_limpo((string) ($_POST['codigo'] ?? ''));
        $quem = null;
        if ($email !== '' && $codigo !== '') foreach (bt_testers() as $t) if (($t['email'] ?? '') === $email && hash_equals((string) $t['codigo'], $codigo)) $quem = $t;
        if ($quem === null) bt_ir('./?m=nomatch#signin');
        bt_sessao(true);
        session_regenerate_id(true);
        $_SESSION['bt_id'] = $quem['id'];
        bt_ir('./');
    }
    if ($eu === null || !bt_token_ok()) bt_ir('./?m=expired');
    if ($acao === 'feedback') {
        $texto = trim(str_replace("\r", '', (string) ($_POST['texto'] ?? '')));
        if (mb_strlen($texto) < 10) bt_ir('./?m=short#feedback');
        $texto = mb_substr($texto, 0, BT_FEEDBACK_MAX);
        if (!bt_limite('fb|' . $eu['id'] . '|' . gmdate('Y-m-d'), BT_FEEDBACK_DIA, 86400)) bt_ir('./?m=slow#feedback');
        bt_alterar(function (array &$l) use ($eu, $texto) {
            foreach ($l as &$t) if ($t['id'] === $eu['id']) $t['feedback'][] = ['t' => time(), 'texto' => $texto, 'de' => 'site'];
        });
        bt_avisar("Tonedraw: feedback do n.º {$eu['lugar']}", "{$eu['nome']} <{$eu['email']}> escreveu:\n\n$texto\n\n" . bt_base() . 'admin.php?t=' . $eu['id']);
        bt_ir('./?m=thanks#feedback');
    }
    if ($acao === 'apagar' && !empty($_POST['certo'])) {
        bt_alterar(function (array &$l) use ($eu) {
            $l = array_values(array_filter($l, fn ($t) => $t['id'] !== $eu['id']));
        });
        bt_esquecer_pedido($eu['id'], (string) $eu['email']);
        bt_avisar("Tonedraw: o n.º {$eu['lugar']} saiu", "{$eu['nome']} apagou a inscrição. O lugar ficou livre.");
        bt_sair();
        bt_ir('./?m=deleted');
    }
    bt_ir('./');
}

$mensagens = [
    'welcome' => ['ok', 'You&#39;re in. Your place is saved: here is what to do next.'],
    'asked' => ['ok', 'Thank you. Your request was sent. If you get an invite, it arrives by email, from a person: it can take a few days.'],
    'thanks' => ['ok', 'Thank you. Your feedback was sent.'],
    'deleted' => ['ok', 'Your sign-up and everything we kept about it were deleted.'],
    'full' => ['erro', 'All 100 places are taken. Tonedraw is still free to download.'],
    'closed' => ['erro', 'Invites are closed for now.'],
    'invite' => ['erro', 'That invite link is not valid any more. Ask for a new one.'],
    'email' => ['erro', 'That doesn&#39;t look like an email address.'],
    'nomatch' => ['erro', 'That email and code don&#39;t match a beta tester.'],
    'accept' => ['erro', 'Tick the box to accept the conditions first.'],
    'short' => ['erro', 'Write a little more: at least a sentence.'],
    'slow' => ['erro', 'Too many tries. Wait a while and try again.'],
    'expired' => ['erro', 'That took too long. Try again.'],
];
$m = $mensagens[(string) ($_GET['m'] ?? '')] ?? null;
$l = bt_lugares();
$pronto = bt_pronto();
$cfg = bt_config();
$aberto = $pronto && $cfg['aberto'] && $l['livres'] > 0;

bt_cabecalho('Tonedraw beta testers: the first 100 keep it free, forever', 'Ask for an invite to be one of the first 100 Tonedraw beta testers. Use it, tell us what you think, and keep every future version free.');
if ($m) echo '<div class="wrap"><p class="aviso aviso--' . $m[0] . '" role="status">' . $m[1] . '</p></div>';

if ($eu !== null) {
    // ------------------------------------------------------------------ a página de quem já se inscreveu
    $u = bt_uso($eu);
    $token = bt_token();
    echo '<section class="wrap abertura beta-topo"><p class="sobre">Beta tester</p><h1>You are number <span>' . (int) $eu['lugar'] . ' of ' . BT_TOTAL . '.</span></h1>';
    echo '<p class="resumo">Signed in as <strong>' . bt_e($eu['email']) . '</strong>. Use Tonedraw, send feedback, and every future version and edition stays free for you.</p></section>';

    echo '<section class="wrap beta-passos"><div class="cartao"><h2>1. Link the program</h2>';
    echo '<p>This is your beta code. In Tonedraw, open <strong>Options › Beta tester</strong> and paste it.</p>';
    echo '<p class="codigo"><code id="codigo">' . bt_e($eu['codigo']) . '</code> <button type="button" class="botao botao--pequeno" data-copiar="codigo">Copy</button></p>';
    echo '<p class="nota">Don&#39;t have Tonedraw yet? <a href="../#install">Download it here</a>. The code is yours: don&#39;t share it.</p></div>';

    echo '<div class="cartao"><h2>2. Play</h2>';
    if ($u['dias'] === 0) {
        echo '<p>Nothing yet. Once the program is linked, it tells us on which days it was used and for how long. That is how we know who really tested it.</p>';
    } else {
        echo '<dl class="numeros"><div><dt>Days used</dt><dd>' . $u['dias'] . '</dd></div><div><dt>Time open</dt><dd>' . bt_tempo($u['aberto']) . '</dd></div><div><dt>Time playing</dt><dd>' . bt_tempo($u['tocado']) . '</dd></div></dl>';
        echo '<p class="nota">Last seen on ' . bt_e($u['ultimo']) . ($u['versao'] !== '' ? ', version ' . bt_e($u['versao']) : '') . '.</p>';
    }
    echo '</div>';

    echo '<div class="cartao" id="feedback"><h2>3. Tell us what you think</h2>';
    echo '<p>What works, what doesn&#39;t, what is missing. Short is fine.</p>';
    echo '<form method="post"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="feedback">';
    echo '<label class="escondido" for="texto">Your feedback</label><textarea id="texto" name="texto" rows="5" maxlength="' . BT_FEEDBACK_MAX . '" required placeholder="Write here"></textarea>';
    echo '<button class="botao botao--pequeno">Send feedback</button></form>';
    $meus = array_reverse($eu['feedback'] ?? []);
    if ($meus) {
        echo '<h3>Sent so far (' . count($meus) . ')</h3><ul class="enviados">';
        foreach (array_slice($meus, 0, 20) as $f) echo '<li><time>' . gmdate('Y-m-d', (int) $f['t']) . '</time> ' . nl2br(bt_e($f['texto'])) . '</li>';
        echo '</ul>';
    }
    echo '</div></section>';

    echo '<section class="wrap beta-conta"><form method="post"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="sair"><button class="ligacao">Sign out</button></form>';
    echo '<details><summary>Delete my sign-up</summary><form method="post"><input type="hidden" name="token" value="' . $token . '"><input type="hidden" name="acao" value="apagar">';
    echo '<p>This deletes your name, email, usage and feedback, and frees your place for someone else. It can&#39;t be undone.</p>';
    echo '<label><input type="checkbox" name="certo" value="1" required> Yes, delete everything</label> <button class="botao botao--pequeno botao--perigo">Delete</button></form></details></section>';
} else {
    // ------------------------------------------------------------------ a página de quem chega
    echo '<section class="wrap abertura beta-topo"><p class="sobre">Beta testers</p><h1>The first 100 keep Tonedraw <span>free, forever.</span></h1>';
    echo '<p class="resumo">Tonedraw is free while it is in beta. Become a beta tester by invite, <strong>really use it and tell us what you think</strong>, and you keep every future version and edition free, for as long as Tonedraw exists.</p>';
    echo '<div class="contador" aria-live="polite"><strong id="livres">' . $l['livres'] . '</strong><span>of ' . BT_TOTAL . ' places left</span></div></section>';

    echo '<section class="wrap beta-passos"><div class="cartao"><h2>How it works</h2><ol>';
    echo '<li><strong>Ask for an invite</strong> with your email address. If you are picked, the invite arrives by email: open it and you get a number and a beta code.</li>';
    echo '<li><strong>Paste the code</strong> in Tonedraw, in Options › Beta tester. From then on the program tells us on which days you used it and for how long. Nothing else.</li>';
    echo '<li><strong>Send feedback</strong> from this page or from the program: what works, what doesn&#39;t, what is missing.</li>';
    echo '</ol><p class="nota">Testers who never use the program or never send feedback lose their place, and it goes to someone else.</p></div>';

    echo '<div class="cartao" id="join"><h2>' . ($l['livres'] > 0 ? 'Ask for an invite' : 'All places are taken') . '</h2>';
    if ($l['livres'] <= 0) {
        echo '<p>The 100 places are gone. Tonedraw is still free to <a href="../#install">download</a>.</p>';
    } elseif (!$pronto || !$cfg['aberto']) {
        echo '<p>Invites open soon. Meanwhile, <a href="../#install">download Tonedraw</a> and start playing.</p>';
    } else {
        echo '<form method="post"><input type="hidden" name="acao" value="pedir"><input type="hidden" name="t0" value="' . bt_form_t0() . '">';
        echo '<label>Your email<input type="email" name="email" required maxlength="200" autocomplete="email" placeholder="you@example.com"></label>';
        echo '<label>Your name (optional)<input type="text" name="nome" maxlength="120" autocomplete="name"></label>';
        echo '<label>What do you play, and with what? (optional)<textarea name="texto" rows="3" maxlength="600" placeholder="Guitar, audio interface, the music you play"></textarea></label>';
        echo '<label class="armadilha" aria-hidden="true">Leave this empty<input type="text" name="site" tabindex="-1" autocomplete="off"></label>';
        echo '<label class="aceito"><input type="checkbox" name="aceito" value="1" required> <span>I have read the <a href="#privacy">conditions and the privacy notice</a> below and I agree.</span></label>';
        echo '<button class="botao">Ask for an invite</button></form>';
        echo '<p class="nota">A person reads every request. Asking does not take a place: the counter goes down when an invite is sent.</p>';
    }
    echo '<details class="ja" id="signin"><summary>Already a beta tester? Sign in</summary><form method="post"><input type="hidden" name="acao" value="entrar">';
    echo '<p class="nota">Open the link in your invite email, or use your email and your beta code (the one you pasted in the program).</p>';
    echo '<label>Your email<input type="email" name="email" required maxlength="200" autocomplete="email"></label>';
    echo '<label>Your beta code<input type="text" name="codigo" required maxlength="24" autocomplete="off" placeholder="TD-XXXX-XXXX-XXXX"></label>';
    echo '<button class="botao botao--pequeno">Sign in</button></form></details>';
    echo '</div></section>';
}
?>
<section class="wrap beta-privacidade" id="privacy">
  <h2>Conditions and privacy</h2>
  <div class="perguntas">
    <div><h3>What you get</h3><p>If you are one of the first 100 beta testers, use Tonedraw during the beta and send feedback at least once, every future version and edition of Tonedraw is free for you, for as long as Tonedraw exists. The offer is personal and tied to your sign-up.</p></div>
    <div><h3>What we ask</h3><p>That you really use the program and tell us what you think. If the program is never linked or used, or no feedback ever arrives, the place can be given to someone else.</p></div>
    <div><h3>What we keep</h3><p>From your request: your email address and, if you write them, your name and what you tell us. No password, no account anywhere else. From the program, only after you paste your code: the days it was used, the minutes it was open and the minutes with guitar signal, its version and your Windows version. And the feedback you write.</p></div>
    <div><h3>What we never see</h3><p>What you play, your recordings, presets, NAM models, IRs, backing tracks or any file on your computer. Without a beta code the program sends nothing about you.</p></div>
    <div><h3>Why, and for how long</h3><p>To know who the 100 testers are and whether they tested (your consent, which you can withdraw). We keep it while you are a beta tester and, if you earn the free versions, for as long as that right lasts.</p></div>
    <div><h3>Your rights</h3><p>You can see everything on your page here, and delete it all with one button: &#8220;Delete my sign-up&#8221;. The data stays on Tonedraw&#39;s own server and is not shared or sold. This page uses one cookie, only when you accept an invite or sign in, to keep you signed in. A request that gets no invite is deleted after six months, or sooner if you ask.<?php
      echo $cfg['contacto'] !== '' ? ' Questions: <a href="mailto:' . bt_e($cfg['contacto']) . '">' . bt_e($cfg['contacto']) . '</a>.' : ' Questions: use the feedback box on your page.';
    ?> You can also complain to your data protection authority (in Portugal, the CNPD).</p></div>
  </div>
</section>
<script>
// Copiar o código; e o contador acerta-se sozinho sem recarregar a página.
document.addEventListener('click', function (e) {
  var b = e.target.closest('[data-copiar]');
  if (!b) return;
  var t = document.getElementById(b.dataset.copiar).textContent;
  (navigator.clipboard ? navigator.clipboard.writeText(t) : Promise.reject()).then(function () { b.textContent = 'Copied'; }, function () { b.textContent = 'Select and copy'; });
});
(function () {
  var el = document.getElementById('livres');
  if (!el) return;
  setInterval(function () {
    if (document.hidden) return;
    fetch('api.php?a=lugares', { cache: 'no-store' }).then(function (r) { return r.json(); }).then(function (d) { if (typeof d.livres === 'number') el.textContent = d.livres; }).catch(function () {});
  }, 30000);
})();
</script>
<?php bt_rodape();
