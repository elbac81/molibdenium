<?php
// tonedraw.com/beta — a página dos beta testers: os lugares que faltam, a inscrição com o Google e, para quem
// já se inscreveu, o código para o programa, o uso que o programa contou e o feedback.
declare(strict_types=1);
require __DIR__ . '/_lib.php';

$eu = bt_eu();
$aviso = '';

// --- O que o tester faz na sua página ---
if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $acao = (string) ($_POST['acao'] ?? '');
    if ($acao === 'sair') { if (bt_token_ok()) bt_sair(); bt_ir('./'); }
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
        bt_tranca(fn () => bt_copias_esquecer($eu['id']));
        bt_avisar("Tonedraw: o n.º {$eu['lugar']} saiu", "{$eu['nome']} apagou a inscrição. O lugar ficou livre.");
        bt_sair();
        bt_ir('./?m=deleted');
    }
    bt_ir('./');
}

$mensagens = [
    'welcome' => ['ok', 'You&#39;re in. Your place is saved: here is what to do next.'],
    'thanks' => ['ok', 'Thank you. Your feedback was sent.'],
    'deleted' => ['ok', 'Your sign-up and everything we kept about it were deleted.'],
    'full' => ['erro', 'All 100 places are taken. Tonedraw is still free to download.'],
    'closed' => ['erro', 'Sign-ups are closed for now.'],
    'notyet' => ['erro', 'That Google account isn&#39;t signed up yet. Tick the box and choose &#8220;Sign up with Google&#8221;.'],
    'accept' => ['erro', 'Tick the box to accept the conditions first.'],
    'short' => ['erro', 'Write a little more: at least a sentence.'],
    'slow' => ['erro', 'Too many tries. Wait a while and try again.'],
    'expired' => ['erro', 'That took too long. Try again.'],
    'cancelled' => ['erro', 'The Google sign-in was cancelled.'],
    'google' => ['erro', 'Google didn&#39;t confirm the account. Try again.'],
];
$m = $mensagens[(string) ($_GET['m'] ?? '')] ?? null;
$l = bt_lugares();
$pronto = bt_google_pronto();
$cfg = bt_config();
$aberto = $pronto && $cfg['aberto'] && $l['livres'] > 0;

bt_cabecalho('Tonedraw beta testers: the first 100 keep it free, forever', 'Sign up as one of the first 100 Tonedraw beta testers. Use it, tell us what you think, and keep every future version free.');
if ($m) echo '<div class="wrap"><p class="aviso aviso--' . $m[0] . '" role="status">' . $m[1] . '</p></div>';

if ($eu !== null) {
    // ------------------------------------------------------------------ a página de quem já se inscreveu
    $u = bt_uso($eu);
    $token = bt_token();
    echo '<section class="wrap abertura beta-topo"><p class="sobre">Beta tester</p><h1>You are number <span>' . (int) $eu['lugar'] . ' of ' . BT_TOTAL . '.</span></h1>';
    echo '<p class="resumo">Signed in as <strong>' . bt_e($eu['nome'] !== '' ? $eu['nome'] : $eu['email']) . '</strong>. Use Tonedraw, send feedback, and every future version and edition stays free for you.</p></section>';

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
    echo '<p class="resumo">Tonedraw is free while it is in beta. Sign up as a beta tester, <strong>really use it and tell us what you think</strong>, and you keep every future version and edition free, for as long as Tonedraw exists.</p>';
    echo '<div class="contador" aria-live="polite"><strong id="livres">' . $l['livres'] . '</strong><span>of ' . BT_TOTAL . ' places left</span></div></section>';

    echo '<section class="wrap beta-passos"><div class="cartao"><h2>How it works</h2><ol>';
    echo '<li><strong>Sign up</strong> with your Google account. You get a number and a beta code.</li>';
    echo '<li><strong>Paste the code</strong> in Tonedraw, in Options › Beta tester. From then on the program tells us on which days you used it and for how long. Nothing else.</li>';
    echo '<li><strong>Send feedback</strong> from this page or from the program: what works, what doesn&#39;t, what is missing.</li>';
    echo '</ol><p class="nota">Testers who never use the program or never send feedback lose their place, and it goes to someone else.</p></div>';

    echo '<div class="cartao" id="join"><h2>' . ($l['livres'] > 0 ? 'Take a place' : 'All places are taken') . '</h2>';
    if (!$pronto || (!$cfg['aberto'] && $l['livres'] > 0)) {
        echo '<p>Sign-ups open soon. Meanwhile, <a href="../#install">download Tonedraw</a> and start playing.</p>';
        if ($pronto) echo '<form method="post" action="google.php" class="ja"><input type="hidden" name="acao" value="entrar"><span>Already signed up?</span> <button class="ligacao">Sign in with Google</button></form>';
    } else {
        if ($aberto) {
            echo '<form method="post" action="google.php"><input type="hidden" name="acao" value="inscrever">';
            echo '<label class="aceito"><input type="checkbox" name="aceito" value="1" required> <span>I have read the <a href="#privacy">conditions and the privacy notice</a> below and I agree.</span></label>';
            echo '<button class="botao">Sign up with Google</button></form>';
        } else {
            echo '<p>The 100 places are gone. Tonedraw is still free to <a href="../#install">download</a>.</p>';
        }
        echo '<form method="post" action="google.php" class="ja"><input type="hidden" name="acao" value="entrar"><span>Already signed up?</span> <button class="ligacao">Sign in with Google</button></form>';
    }
    echo '</div></section>';
}
?>
<section class="wrap beta-privacidade" id="privacy">
  <h2>Conditions and privacy</h2>
  <div class="perguntas">
    <div><h3>What you get</h3><p>If you are one of the first 100 beta testers, use Tonedraw during the beta and send feedback at least once, every future version and edition of Tonedraw is free for you, for as long as Tonedraw exists. The offer is personal and tied to your sign-up.</p></div>
    <div><h3>What we ask</h3><p>That you really use the program and tell us what you think. If the program is never linked or used, or no feedback ever arrives, the place can be given to someone else.</p></div>
    <div><h3>What we keep</h3><p>From Google: your name, your email address and Google&#39;s number for your account. Nothing else: no contacts, no files, no password. From the program, only after you paste your code: the days it was used, the minutes it was open and the minutes with guitar signal, its version and your Windows version. And the feedback you write.</p></div>
    <div><h3>What we never see</h3><p>What you play, your recordings, presets, NAM models, IRs, backing tracks or any file on your computer. Without a beta code the program sends nothing about you.</p></div>
    <div><h3>Why, and for how long</h3><p>To know who the 100 testers are and whether they tested (your consent, which you can withdraw). We keep it while you are a beta tester and, if you earn the free versions, for as long as that right lasts.</p></div>
    <div><h3>Your rights</h3><p>You can see everything on your page here, and delete it all with one button: &#8220;Delete my sign-up&#8221;. The data stays on Tonedraw&#39;s own server and is not shared or sold. This page uses one cookie, only when you sign up or sign in, to keep you signed in.<?php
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
