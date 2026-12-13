<#
    Testa o instalar.ps1 sem janela (corre no Windows do GitHub, ver .github/workflows/windows.yml):
    um programa, um plugin e uma biblioteca de faz de conta, tudo para pastas temporárias.
    Confere também que o ficheiro se lê sem erros no PowerShell 5 do Windows (com a janela).
#>
$ErrorActionPreference = 'Stop'
$Aqui = Split-Path -Parent $MyInvocation.MyCommand.Path
$T = Join-Path ([System.IO.Path]::GetTempPath()) ("teste-instalar-" + [Guid]::NewGuid().ToString('N'))
$Zip = Join-Path $T 'zip'
function Ficheiro ($caminho, $valor = 'x') {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $caminho) | Out-Null
    Set-Content -LiteralPath $caminho -Value $valor
}
foreach ($f in @('Tonedraw.exe', 'Tonedraw-NAM-AVX2.dll', 'LEIA-ME.txt', 'DESINSTALAR.bat',
                 'Tonedraw.vst3\Contents\x86_64-win\Tonedraw.vst3', 'Biblioteca\NAM\novo.nam', 'Biblioteca\NAM\igual.nam', 'Biblioteca\IR\c.wav')) {
    Ficheiro (Join-Path $Zip $f)
}
Copy-Item -LiteralPath (Join-Path $Aqui 'instalar.ps1') -Destination $Zip
# O que já estava nos Documentos não se substitui.
Ficheiro (Join-Path $T 'docs\Tonedraw\NAM\igual.nam') 'meu'

# Lê-se sem erros (PowerShell 5, o que o INSTALAR.bat usa)?
$erros = $null
[System.Management.Automation.Language.Parser]::ParseFile((Join-Path $Zip 'instalar.ps1'), [ref]$null, [ref]$erros) | Out-Null
if ($erros.Count -gt 0) { throw ("instalar.ps1 com erros: " + ($erros | ForEach-Object { $_.Message }) -join '; ') }
& powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "`$e=`$null; [System.Management.Automation.Language.Parser]::ParseFile('$(Join-Path $Zip 'instalar.ps1')', [ref]`$null, [ref]`$e) | Out-Null; if (`$e.Count) { `$e | % Message; exit 1 }"
if ($LASTEXITCODE -ne 0) { throw 'instalar.ps1 com erros no PowerShell 5.' }

& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Zip 'instalar.ps1') -Silencioso -ComVst -SemAtalhos `
    -Destino (Join-Path $T 'prog') -Vst3 (Join-Path $T 'vst3') -Documentos (Join-Path $T 'docs')
if ($LASTEXITCODE -ne 0) { throw "instalar.ps1 saiu com $LASTEXITCODE." }

$falta = @()
foreach ($f in @('prog\Tonedraw.exe', 'prog\Tonedraw-NAM-AVX2.dll', 'prog\DESINSTALAR.bat', 'vst3\Tonedraw.vst3\Contents\x86_64-win\Tonedraw.vst3',
                 'docs\Tonedraw\NAM\novo.nam', 'docs\Tonedraw\IR\c.wav')) {
    if (-not (Test-Path -LiteralPath (Join-Path $T $f))) { $falta += "falta $f" }
}
if ((Get-Content -LiteralPath (Join-Path $T 'docs\Tonedraw\NAM\igual.nam')) -ne 'meu') { $falta += 'substituiu um modelo que já lá estava' }

# Outra vez, com o mesmo plugin: não pode falhar (o plugin igual não se volta a copiar).
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Zip 'instalar.ps1') -Silencioso -ComVst -SemAtalhos `
    -Destino (Join-Path $T 'prog') -Vst3 (Join-Path $T 'vst3') -Documentos (Join-Path $T 'docs')
if ($LASTEXITCODE -ne 0) { $falta += 'a segunda instalação falhou' }

# Sem o Tonedraw.exe ao lado: tem de dar erro, não instalar coisa nenhuma.
Remove-Item -LiteralPath (Join-Path $Zip 'Tonedraw.exe')
# (a mensagem de erro vem pelo stderr: com 'Stop' o PowerShell parava aqui)
$ErrorActionPreference = 'Continue'
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $Zip 'instalar.ps1') -Silencioso -SemAtalhos -Destino (Join-Path $T 'prog2') 2>&1 | Out-Null
$codigo = $LASTEXITCODE
$ErrorActionPreference = 'Stop'
if ($codigo -eq 0) { $falta += 'sem o Tonedraw.exe não deu erro' }

Remove-Item -Recurse -Force -LiteralPath $T -ErrorAction SilentlyContinue
if ($falta.Count -gt 0) { throw ("instalar.ps1: " + ($falta -join '; ')) }
Write-Host 'OK     instalar.ps1: copia o programa, o plugin e a biblioteca (sem substituir), e recusa sem o Tonedraw.exe'
