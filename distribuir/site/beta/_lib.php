<?php
// tonedraw.com/beta — os 100 beta testers (pedido do utilizador, 27/12/2026: «os primeiros 100 beta testers
// passam a ter para sempre de graça… tem que se inscrever por Google… eu preciso saber se usam e dão feedback»).
// PHP simples com os dados em ficheiros, na pasta dados/ (só no servidor: nunca vai para o git). Prefixo bt_.
// Nada de segredos aqui: o cliente do Google escreve-o o dono na página setup.php e fica em dados/config.php.
declare(strict_types=1);

const BT_TOTAL = 100;                 // os lugares
const BT_SETUP_HASH = 'db9d7ac4a408bab79ed9f5d3ce32b336f11a2020133ded93217732e5c13f7861';     // sha256 da chave da primeira configuração (a chave só o dono a tem)
const BT_SESSAO_DIAS = 30;
const BT_FEEDBACK_MAX = 4000;         // letras de cada mensagem
const BT_FEEDBACK_DIA = 10;           // mensagens por pessoa e por dia
const BT_MIN_DIA = 1440;              // minutos que cabem num dia

// --- Os dados ---------------------------------------------------------------------------------------------
function bt_dir(): string
{
    static $d = null;
    if ($d !== null) return $d;
    $d = getenv('TONEDRAW_BETA_DADOS') ?: (__DIR__ . '/dados');
    if (!is_dir($d)) @mkdir($d, 0755, true);
    if (!is_file("$d/.htaccess")) @file_put_contents("$d/.htaccess", "Require all denied\nDeny from all\n");
    if (!is_file("$d/index.html")) @file_put_contents("$d/index.html", '');
    if (!is_dir("$d/sessoes")) @mkdir("$d/sessoes", 0700, true);
    return $d;
}
// Cada ficheiro é um .php que não corre (a guarda em cima) com o JSON por baixo.
const BT_GUARDA = "<?php exit; ?>\n";
function bt_ler(string $nome, $omissao = [])
{
    $f = bt_dir() . "/$nome.php";
    if (!is_file($f)) return $omissao;
    $t = (string) @file_get_contents($f);
    if (strncmp($t, BT_GUARDA, strlen(BT_GUARDA)) === 0) $t = substr($t, strlen(BT_GUARDA));
    $v = json_decode($t, true);
    return is_array($v) ? $v : $omissao;
}
// O ficheiro existe mas não se lê ou não é o que devia: não se grava por cima (apagava o que lá está).
function bt_estragado(string $nome): bool
{
    $f = bt_dir() . "/$nome.php";
    if (!is_file($f)) return false;
    $t = @file_get_contents($f);
    if ($t === false) return true;
    if (strncmp($t, BT_GUARDA, strlen(BT_GUARDA)) === 0) $t = substr($t, strlen(BT_GUARDA));
    return !is_array(json_decode($t, true));
}
function bt_falhou(): void
{
    http_response_code(503);
    header('Retry-After: 300');
    header('Content-Type: text/plain; charset=UTF-8');
    exit('Tonedraw beta is temporarily unavailable. Please try again later.');
}
function bt_gravar(string $nome, array $v): bool
{
    $f = bt_dir() . "/$nome.php";
    // Uma cópia por dia do que lá estava (as últimas 14).
    if (is_file($f)) {
        $c = bt_dir() . '/copias';
        if (!is_dir($c)) @mkdir($c, 0700, true);
        $hoje = "$c/$nome-" . gmdate('Y-m-d') . '.php';
        if (!is_file($hoje)) {
            @copy($f, $hoje);
            $todas = glob("$c/$nome-*.php") ?: [];
            sort($todas);
            foreach (array_slice($todas, 0, max(0, count($todas) - 14)) as $velha) @unlink($velha);
        }
    }
    $tmp = $f . '.' . bin2hex(random_bytes(4)) . '.tmp';
    $json = json_encode($v, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES | JSON_PRETTY_PRINT | JSON_INVALID_UTF8_SUBSTITUTE);
    if ($json === false || @file_put_contents($tmp, BT_GUARDA . $json) === false || !@rename($tmp, $f)) {
        @unlink($tmp);
        return false;
    }
    return true;
}
// Uma coisa de cada vez: quem mexe nos dados passa por aqui.
function bt_tranca(callable $f)
{
    $h = @fopen(bt_dir() . '/tranca.lock', 'c');
    if ($h) flock($h, LOCK_EX);
    try { return $f(); }
    finally { if ($h) { flock($h, LOCK_UN); fclose($h); } }
}
function bt_config(): array
{
    return bt_ler('config') + ['google_id' => '', 'google_secret' => '', 'donos' => [], 'contacto' => '', 'avisar' => '', 'aberto' => false];   // as inscrições abre-as o dono, na página dele
}
function bt_google_pronto(): bool
{
    $c = bt_config();
    return $c['google_id'] !== '' && $c['google_secret'] !== '';
}
function bt_testers(): array { return bt_ler('testers'); }
// Muda a lista dentro da tranca: $f recebe-a por referência e devolve o que quiser.
function bt_alterar(callable $f)
{
    return bt_tranca(function () use ($f) {
        if (bt_estragado('testers')) bt_falhou();
        $l = bt_testers();
        $antes = $l;
        $r = $f($l);
        if ($l !== $antes && !bt_gravar('testers', array_values($l))) bt_falhou();
        return $r;
    });
}
// Quem apaga a inscrição sai também das cópias dos últimos dias.
function bt_copias_esquecer(string $id): void
{
    foreach (glob(bt_dir() . '/copias/testers-*.php') ?: [] as $f) {
        $t = (string) @file_get_contents($f);
        if (strncmp($t, BT_GUARDA, strlen(BT_GUARDA)) === 0) $t = substr($t, strlen(BT_GUARDA));
        $l = json_decode($t, true);
        if (!is_array($l)) continue;
        $fica = array_values(array_filter($l, fn ($x) => ($x['id'] ?? '') !== $id));
        if (count($fica) === count($l)) continue;
        $json = json_encode($fica, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES | JSON_PRETTY_PRINT | JSON_INVALID_UTF8_SUBSTITUTE);
        if ($json !== false) @file_put_contents($f, BT_GUARDA . $json, LOCK_EX);
    }
}
function bt_tester(string $id): ?array
{
    foreach (bt_testers() as $t) if (($t['id'] ?? '') === $id) return $t;
    return null;
}
function bt_lugares(?array $l = null): array
{
    $tomados = count($l ?? bt_testers());
    return ['total' => BT_TOTAL, 'tomados' => min(BT_TOTAL, $tomados), 'livres' => max(0, BT_TOTAL - $tomados)];
}

// --- O código de cada tester (é o que o programa manda para dizer quem é) ---------------------------------------
function bt_codigo_novo(): string
{
    $letras = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';   // sem I, O, 0 e 1, que se confundem
    $c = '';
    for ($i = 0; $i < 12; $i++) $c .= $letras[random_int(0, 31)];
    return 'TD-' . substr($c, 0, 4) . '-' . substr($c, 4, 4) . '-' . substr($c, 8, 4);
}
// Como a pessoa o escrever (minúsculas, espaços, sem traços): fica «TD-XXXX-XXXX-XXXX» ou vazio.
function bt_codigo_limpo(string $s): string
{
    $s = strtoupper(preg_replace('/[^A-Za-z0-9]/', '', $s) ?? '');
    if (strncmp($s, 'TD', 2) === 0 && strlen($s) === 14) $s = substr($s, 2);
    if (strlen($s) !== 12) return '';
    return 'TD-' . substr($s, 0, 4) . '-' . substr($s, 4, 4) . '-' . substr($s, 8, 4);
}

// --- Sessão, quem é, formulários ---------------------------------------------------------------------------
function bt_https(): bool
{
    // No domínio próprio é sempre HTTPS (o .htaccess obriga), mesmo que o servidor atrás do CDN não o diga.
    if (preg_match('/^(www\.)?tonedraw\.com$/i', (string) ($_SERVER['HTTP_HOST'] ?? ''))) return true;
    return (!empty($_SERVER['HTTPS']) && $_SERVER['HTTPS'] !== 'off') || (($_SERVER['HTTP_X_FORWARDED_PROTO'] ?? '') === 'https');
}
function bt_base(): string   // «https://tonedraw.com/beta/»
{
    $host = $_SERVER['HTTP_HOST'] ?? 'tonedraw.com';
    if (!preg_match('/^(tonedraw\.com|127\.0\.0\.1(:\d+)?|localhost(:\d+)?)$/', $host)) $host = 'tonedraw.com';
    $pasta = rtrim(str_replace('\\', '/', dirname($_SERVER['SCRIPT_NAME'] ?? '/beta/x')), '/');
    return (bt_https() ? 'https' : 'http') . "://$host$pasta/";
}
// A sessão só se abre a quem já tem o cookie, ou quando é precisa ($criar): quem só visita não leva cookies.
function bt_sessao(bool $criar = false): bool
{
    if (session_status() === PHP_SESSION_ACTIVE) return true;
    if (!$criar) {
        // Só a quem tem uma sessão que existe: um cookie inventado não cria ficheiros.
        $id = (string) ($_COOKIE['tonedraw_beta'] ?? '');
        if (!preg_match('/^[A-Za-z0-9,-]{20,128}\z/', $id) || !is_file(bt_dir() . "/sessoes/sess_$id")) return false;
    }
    $pasta = rtrim(str_replace('\\', '/', dirname($_SERVER['SCRIPT_NAME'] ?? '/beta/x')), '/') . '/';
    session_name('tonedraw_beta');
    session_save_path(bt_dir() . '/sessoes');
    ini_set('session.gc_maxlifetime', (string) (BT_SESSAO_DIAS * 86400));
    ini_set('session.use_strict_mode', '1');
    session_set_cookie_params(['lifetime' => BT_SESSAO_DIAS * 86400, 'path' => $pasta, 'secure' => bt_https(), 'httponly' => true, 'samesite' => 'Lax']);
    return @session_start();
}
function bt_sair(): void
{
    if (!bt_sessao()) return;
    $_SESSION = [];
    $p = session_get_cookie_params();
    setcookie(session_name(), '', ['expires' => time() - 3600, 'path' => $p['path'], 'secure' => $p['secure'], 'httponly' => true, 'samesite' => 'Lax']);
    session_destroy();
}
function bt_eu(): ?array      // o tester desta sessão
{
    if (!bt_sessao() || empty($_SESSION['bt_id'])) return null;
    return bt_tester((string) $_SESSION['bt_id']);
}
function bt_dono(): bool      // a conta Google desta sessão é a do dono
{
    if (!bt_sessao() || empty($_SESSION['bt_sub'])) return false;
    return in_array((string) $_SESSION['bt_sub'], bt_config()['donos'], true);
}
function bt_token(): string
{
    bt_sessao(true);
    if (empty($_SESSION['bt_token'])) $_SESSION['bt_token'] = bin2hex(random_bytes(16));
    return $_SESSION['bt_token'];
}
function bt_token_ok(): bool
{
    return bt_sessao() && !empty($_SESSION['bt_token']) && hash_equals($_SESSION['bt_token'], (string) ($_POST['token'] ?? ''));
}
function bt_e(?string $s): string { return htmlspecialchars((string) $s, ENT_QUOTES | ENT_SUBSTITUTE, 'UTF-8'); }
function bt_ir(string $para): void { header('Location: ' . $para, true, 303); exit; }
// O endereço de quem pede (no alojamento, o REMOTE_ADDR já é o do visitante). Em IPv6 conta a rede (/64): cada casa tem milhões de endereços.
function bt_ip(): string
{
    $ip = (string) ($_SERVER['REMOTE_ADDR'] ?? '?');
    if (strpos($ip, ':') !== false && ($b = @inet_pton($ip)) !== false && strlen($b) === 16) return bin2hex(substr($b, 0, 8)) . '::/64';
    return $ip;
}
// Limite de pedidos: verdadeiro se ainda pode (e conta este).
function bt_limite(string $chave, int $max, int $segundos): bool
{
    return bt_tranca(function () use ($chave, $max, $segundos) {
        $l = bt_ler('limites');
        $agora = time();
        foreach ($l as $k => $v) if (($v['ate'] ?? 0) < $agora) unset($l[$k]);
        $k = hash('sha256', $chave);
        if (!isset($l[$k])) $l[$k] = ['n' => 0, 'ate' => $agora + $segundos];
        $l[$k]['n']++;
        $pode = $l[$k]['n'] <= $max;
        if (count($l) > 5000) {   // um teto: ficam as que acabam mais tarde
            uasort($l, fn ($a, $b) => ($b['ate'] ?? 0) <=> ($a['ate'] ?? 0));
            $l = array_slice($l, 0, 4000, true);
        }
        bt_gravar('limites', $l);
        return $pode;
    });
}

// --- Google (só «quem é»: openid, email e nome) ----------------------------------------------------------------
function bt_google_base(): array
{
    $falso = getenv('TONEDRAW_BETA_GOOGLE');   // nos testes: um Google de faz de conta
    if ($falso) return ['auth' => "$falso?p=auth", 'token' => "$falso?p=token"];
    return ['auth' => 'https://accounts.google.com/o/oauth2/v2/auth', 'token' => 'https://oauth2.googleapis.com/token'];
}
function bt_google_volta(): string { return bt_base() . 'google.php'; }
function bt_google_url(string $estado): string
{
    $c = bt_config();
    $b = bt_google_base();
    return $b['auth'] . (strpos($b['auth'], '?') === false ? '?' : '&') . http_build_query([
        'client_id' => $c['google_id'], 'redirect_uri' => bt_google_volta(), 'response_type' => 'code',
        'scope' => 'openid email profile', 'state' => $estado, 'prompt' => 'select_account',
    ]);
}
function bt_http_post(string $url, array $campos): ?array
{
    $corpo = http_build_query($campos);
    if (function_exists('curl_init')) {
        $h = curl_init($url);
        curl_setopt_array($h, [CURLOPT_POST => true, CURLOPT_POSTFIELDS => $corpo, CURLOPT_RETURNTRANSFER => true, CURLOPT_TIMEOUT => 15]);
        $r = curl_exec($h);
        curl_close($h);
    } else {
        $r = @file_get_contents($url, false, stream_context_create(['http' => [
            'method' => 'POST', 'header' => "Content-Type: application/x-www-form-urlencoded\r\n", 'content' => $corpo, 'timeout' => 15, 'ignore_errors' => true]]));
    }
    $v = is_string($r) ? json_decode($r, true) : null;
    return is_array($v) ? $v : null;
}
// Troca o código que o Google devolveu por quem é: ['sub', 'email', 'nome'] ou null.
function bt_google_quem(string $code): ?array
{
    $c = bt_config();
    $r = bt_http_post(bt_google_base()['token'], [
        'code' => $code, 'client_id' => $c['google_id'], 'client_secret' => $c['google_secret'],
        'redirect_uri' => bt_google_volta(), 'grant_type' => 'authorization_code',
    ]);
    $partes = explode('.', (string) ($r['id_token'] ?? ''));
    if (count($partes) !== 3) return null;
    // O id_token veio agora mesmo do Google por HTTPS, pedido por nós: confere-se a quem se destina e a validade.
    $d = json_decode((string) base64_decode(strtr($partes[1], '-_', '+/')), true);
    if (!is_array($d)) return null;
    $deQuem = in_array($d['iss'] ?? '', ['https://accounts.google.com', 'accounts.google.com'], true) || getenv('TONEDRAW_BETA_GOOGLE');
    if (!$deQuem || ($d['aud'] ?? '') !== $c['google_id'] || (int) ($d['exp'] ?? 0) < time()) return null;
    if (empty($d['sub']) || empty($d['email']) || empty($d['email_verified'])) return null;
    return ['sub' => (string) $d['sub'], 'email' => mb_substr((string) $d['email'], 0, 200), 'nome' => mb_substr(trim((string) ($d['name'] ?? '')), 0, 120)];
}

// --- Email ao dono (inscrição nova, feedback) -------------------------------------------------------------------
function bt_avisar(string $assunto, string $texto): void
{
    $para = bt_config()['avisar'];
    if ($para === '' || !filter_var($para, FILTER_VALIDATE_EMAIL)) return;
    $dir = getenv('TONEDRAW_BETA_MAIL_DIR');
    if ($dir) { @file_put_contents($dir . '/' . microtime(true) . '.txt', "Para: $para\nAssunto: $assunto\n\n$texto"); return; }
    $cab = "From: Tonedraw <no-reply@tonedraw.com>\r\nContent-Type: text/plain; charset=UTF-8\r\n";
    @mail($para, '=?UTF-8?B?' . base64_encode($assunto) . '?=', $texto, $cab);
}

// --- O uso que o programa conta --------------------------------------------------------------------------------
// $t['uso'] = { 'AAAA-MM-DD': { a: minutos aberto, t: minutos a tocar, v: versão } }
function bt_uso(array $t): array
{
    $dias = 0; $aberto = 0; $tocado = 0; $ultimo = ''; $versao = '';
    foreach (($t['uso'] ?? []) as $dia => $u) {
        $dias++;
        $aberto += (int) ($u['a'] ?? 0);
        $tocado += (int) ($u['t'] ?? 0);
        if ($dia > $ultimo) { $ultimo = $dia; $versao = (string) ($u['v'] ?? ''); }
    }
    return ['dias' => $dias, 'aberto' => $aberto, 'tocado' => $tocado, 'ultimo' => $ultimo, 'versao' => $versao];
}
function bt_tempo(int $min): string
{
    if ($min < 60) return $min . ' min';
    return intdiv($min, 60) . ' h ' . str_pad((string) ($min % 60), 2, '0', STR_PAD_LEFT);
}

// --- A moldura das páginas (o estilo é o do site) ----------------------------------------------------------------
function bt_cabecalho(string $titulo, string $descricao = ''): void
{
    header('Content-Type: text/html; charset=UTF-8');
    header('Cache-Control: no-store');
    header('X-Frame-Options: DENY');
    header('Referrer-Policy: strict-origin-when-cross-origin');
    echo '<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">';
    echo '<title>' . bt_e($titulo) . '</title>';
    if ($descricao !== '') echo '<meta name="description" content="' . bt_e($descricao) . '">';
    echo '<link rel="icon" href="../favicon.ico"><link rel="stylesheet" href="../assets/estilo.css?v=8"><link rel="stylesheet" href="beta.css?v=2">';
    echo '</head><body><header class="wrap topo"><a href="../" aria-label="Tonedraw, home"><img src="../logo.svg" width="494" height="116" alt="Tonedraw, guitar modeler"></a>';
    echo '<nav aria-label="Sections"><a href="../">Home</a><a href="./">Beta testers</a><a href="../#install">Download</a></nav></header><main>';
}
function bt_rodape(): void
{
    echo '</main><footer class="wrap rodape"><span>Tonedraw · guitar modeler</span><span><a href="./#privacy">Privacy</a></span></footer></body></html>';
}
