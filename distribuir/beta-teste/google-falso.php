<?php
// Um Google de faz de conta para os testes da inscrição dos beta testers (distribuir/testa-beta.sh).
// Quem «entra» é o que estiver em $TONEDRAW_BETA_QUEM (um JSON: sub, email, name). Nunca vai para o site.
$quem = json_decode((string) @file_get_contents(getenv('TONEDRAW_BETA_QUEM')), true) ?: [];
if (($_GET['p'] ?? '') === 'auth') {
    if (!empty($quem['recusa'])) { header('Location: ' . $_GET['redirect_uri'] . '?error=access_denied&state=' . urlencode($_GET['state'])); exit; }
    file_put_contents(getenv('TONEDRAW_BETA_QUEM') . '.cliente', (string) ($_GET['client_id'] ?? ''));
    header('Location: ' . $_GET['redirect_uri'] . '?code=codigo-' . urlencode((string) ($quem['sub'] ?? '')) . '&state=' . urlencode((string) $_GET['state']));
    exit;
}
if (($_GET['p'] ?? '') === 'token') {
    header('Content-Type: application/json');
    if (($_POST['client_secret'] ?? '') !== 'segredo-de-teste') { http_response_code(401); echo '{"error":"invalid_client"}'; exit; }
    $b = fn ($v) => rtrim(strtr(base64_encode(json_encode($v)), '+/', '-_'), '=');
    $d = ['iss' => 'https://accounts.google.com', 'aud' => $_POST['client_id'] ?? '', 'exp' => time() + 600, 'sub' => $quem['sub'] ?? '',
          'email' => $quem['email'] ?? '', 'email_verified' => $quem['verificado'] ?? true, 'name' => $quem['name'] ?? ''];
    echo json_encode(['id_token' => $b(['alg' => 'none']) . '.' . $b($d) . '.x']);
    exit;
}
http_response_code(404);
