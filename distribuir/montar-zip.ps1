<#
    Tonedraw - monta o zip para instalar noutro PC (sem compilar).

    Usar, depois de compilar em Release (compilar.bat):
        powershell -ExecutionPolicy Bypass -File distribuir\montar-zip.ps1

    Deixa em distribuir\saida\:
        Tonedraw-Windows.zip   (a pasta "Tonedraw" com o programa, o motor NAM com AVX2, o plugin
                                         VST3, INSTALAR.bat, DESINSTALAR.bat, LEIA-ME e LICENCAS)

    Com -ComBiblioteca, deixa tambem em distribuir\saida-pessoal\ o
        Tonedraw-Windows-com-biblioteca.zip: o mesmo, mais a tua biblioteca na pasta "Biblioteca"
        (dos modelos NAM, so os favoritos e o .favoritos; as IR todas); o INSTALAR.bat copia-a
        para os Documentos do outro PC.
        E so para os teus PCs: os modelos e as IR sao de outras pessoas, NAO se publica.
#>
param([switch] $ComBiblioteca)

$ErrorActionPreference = 'Stop'
$Aqui    = Split-Path -Parent $MyInvocation.MyCommand.Path
$Projeto = Split-Path -Parent $Aqui
$Build   = Join-Path $Projeto 'build\Bactone_artefacts\Release'
$Deps    = Join-Path $Projeto 'build\_deps'
$Saida   = Join-Path $Aqui 'saida'
$Pasta   = Join-Path $Saida 'Tonedraw'
$Zip     = Join-Path $Saida 'Tonedraw-Windows.zip'

$App = Join-Path $Build 'Standalone\Tonedraw.exe'
$Vst = Join-Path $Build 'VST3\Tonedraw.vst3'
# O motor NAM com AVX2 (ver Source\NamMotor.h): ao lado do programa e dentro do pacote do VST3.
$Avx2 = Join-Path $Build 'Standalone\Tonedraw-NAM-AVX2.dll'
$Avx2Vst = Join-Path $Vst 'Contents\x86_64-win\Tonedraw-NAM-AVX2.dll'
foreach ($f in @($App, $Vst, $Avx2, $Avx2Vst)) {
    if (-not (Test-Path -LiteralPath $f)) { throw "Falta $f. Compila primeiro em Release." }
}

# O programa tem de levar o runtime do Visual C++ dentro (/MT): noutro PC pode nao estar instalado.
$binarios = @($App, $Avx2) + @(Get-ChildItem -LiteralPath $Vst -Recurse -File -Include '*.vst3', '*.dll' | ForEach-Object FullName)
foreach ($b in $binarios) {
    $texto = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($b))
    if ($texto -match '(?i)VCRUNTIME140|MSVCP140') {
        throw "$b ainda precisa do runtime do Visual C++. Reconfigura o CMake (CMAKE_MSVC_RUNTIME_LIBRARY) e compila de novo."
    }
}

# O programa para Windows leva ASIO (as placas de som de estudio precisam). Sem o ASIO SDK em
# externo\asiosdk o CMake compila sem ele, sem avisar no fim: nao se distribui assim.
$textoApp = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($App))
if ($textoApp -cnotmatch 'ASIO') {   # -c: so em maiusculas ("occasion" nao conta)
    throw "$App foi compilado sem ASIO. Poe o ASIO SDK em externo\asiosdk, corre 'cmake -S . -B build' e compila de novo."
}

if (Test-Path -LiteralPath $Saida) { Remove-Item -Recurse -Force -LiteralPath $Saida }
New-Item -ItemType Directory -Force -Path $Pasta | Out-Null

Copy-Item -LiteralPath $App -Destination $Pasta
Copy-Item -LiteralPath $Avx2 -Destination $Pasta
Copy-Item -LiteralPath $Vst -Destination $Pasta -Recurse

# Os .bat e os .txt com fins de linha do Windows (o cmd falha os goto com fins de linha Unix).
function Copia-CRLF ($origem, $destino) {
    $linhas = [System.IO.File]::ReadAllText($origem) -replace "`r`n", "`n" -split "`n"
    [System.IO.File]::WriteAllText($destino, ($linhas -join "`r`n"), (New-Object System.Text.UTF8Encoding($false)))
}
# ZIP-COM-BIBLIOTECA.bat e zip-com-biblioteca.ps1: para quem quer levar o programa com (parte d)a
# sua biblioteca para outro PC seu, sem compilar.
foreach ($f in @('INSTALAR.bat', 'DESINSTALAR.bat', 'LEIA-ME.txt', 'ZIP-COM-BIBLIOTECA.bat', 'zip-com-biblioteca.ps1')) {
    Copia-CRLF (Join-Path $Aqui $f) (Join-Path $Pasta $f)
}
Copia-CRLF (Join-Path $Projeto 'LICENSE') (Join-Path $Pasta 'LICENSE-AGPL-3.0.txt')
# O instalador com janela: UTF-8 com BOM (o PowerShell 5 do Windows le assim os acentos).
$linhas = [System.IO.File]::ReadAllText((Join-Path $Aqui 'instalar.ps1')) -replace "`r`n", "`n" -split "`n"
[System.IO.File]::WriteAllText((Join-Path $Pasta 'instalar.ps1'), ($linhas -join "`r`n"), (New-Object System.Text.UTF8Encoding($true)))

# LICENCAS.txt: o aviso do projeto e o texto das licencas das bibliotecas que vao dentro do programa.
$partes = @()
$partes += Get-Content -Raw -LiteralPath (Join-Path $Aqui 'LICENCAS-cabecalho.txt')
$licencas = @(
    @('JUCE (https://juce.com)',                         (Join-Path $Deps 'juce-src\LICENSE.md')),
    @('NeuralAmpModelerCore (MIT)',                      (Join-Path $Deps 'nam-src\LICENSE')),
    @('Eigen (MPL 2.0; codigo-fonte em https://gitlab.com/libeigen/eigen)', (Join-Path $Deps 'nam-src\Dependencies\eigen\COPYING.MPL2')),
    @('nlohmann/json (MIT)',                             (Join-Path $Aqui 'licenca-nlohmann-json.txt')),
    @('Exemplo JUCE da API do TONE3000 (MIT)',           (Join-Path $Aqui 'licenca-tone3000-api.txt')),
    @('Rajdhani (SIL Open Font License 1.1)',            (Join-Path $Aqui 'licenca-rajdhani.txt'))
)
foreach ($l in $licencas) {
    if (-not (Test-Path -LiteralPath $l[1])) { throw "Falta a licenca: $($l[1])" }
    $partes += "`n`n==================== $($l[0]) ====================`n`n"
    $partes += Get-Content -Raw -LiteralPath $l[1]
}
$tmp = Join-Path $Saida 'licencas.tmp'
[System.IO.File]::WriteAllText($tmp, ($partes -join ''), (New-Object System.Text.UTF8Encoding($false)))
Copia-CRLF $tmp (Join-Path $Pasta 'LICENCAS.txt')
Remove-Item -LiteralPath $tmp

# Os modelos que vem com o programa (v0.99; ver modelos-livres.py): se o fluxo "Versao" os
# descarregou para distribuir\modelos-livres, ficam em saida\Modelos, so para o instalador
# (Tonedraw-Setup.exe). O zip fica sem eles: e o que a atualizacao dentro do programa descarrega.
$ModelosDe = Join-Path $Aqui 'modelos-livres'
if (Test-Path -LiteralPath (Join-Path $ModelosDe 'CREDITOS.txt')) {
    Copy-Item -LiteralPath $ModelosDe -Destination (Join-Path $Saida 'Modelos') -Recurse
    $mbm = [math]::Round(((Get-ChildItem -LiteralPath $ModelosDe -Recurse -File | Measure-Object Length -Sum).Sum) / 1MB, 1)
    Write-Host "Modelos para o instalador: $mbm MB"
}

# O tar do Windows faz zips com caminhos normais (o Compress-Archive do PowerShell 5.1 grava
# barras invertidas, que no Mac e no Linux ficam mal).
$Tar = Join-Path $env:SystemRoot 'System32\tar.exe'
& $Tar -a -c -f $Zip -C $Saida 'Tonedraw'
if ($LASTEXITCODE -ne 0) { throw 'tar falhou' }
$mb = [math]::Round((Get-Item -LiteralPath $Zip).Length / 1MB, 1)
Write-Host "Pronto: $Zip ($mb MB)"

if ($ComBiblioteca) {
    # O zip pessoal: o mesmo, mais a tua biblioteca de modelos NAM e de IR. Fica numa pasta a parte
    # (saida-pessoal, fora do git), longe dos zips que vao para o site: os modelos e as IR sao de
    # outras pessoas e nao se publicam.
    $Lib = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Tonedraw'
    $SaidaPessoal = Join-Path $Aqui 'saida-pessoal'
    if (Test-Path -LiteralPath $SaidaPessoal) { Remove-Item -Recurse -Force -LiteralPath $SaidaPessoal }
    $PastaPessoal = Join-Path $SaidaPessoal 'Tonedraw'
    New-Item -ItemType Directory -Force -Path $SaidaPessoal | Out-Null
    Copy-Item -Recurse -LiteralPath $Pasta -Destination $PastaPessoal
    $Biblioteca = Join-Path $PastaPessoal 'Biblioteca'
    New-Item -ItemType Directory -Force -Path $Biblioteca | Out-Null
    # Modelos NAM: so os favoritos (o ficheiro .favoritos da biblioteca, um por linha, relativo a
    # pasta NAM ou caminho completo), com as mesmas pastas, e o proprio .favoritos. Sem .favoritos
    # vai a biblioteca toda, como antes. As IR vao todas.
    $NamDe = Join-Path $Lib 'NAM'
    $NamPara = Join-Path $Biblioteca 'NAM'
    $Fav = Join-Path $NamDe '.favoritos'
    if (Test-Path -LiteralPath $Fav) {
        New-Item -ItemType Directory -Force -Path $NamPara | Out-Null
        Copy-Item -LiteralPath $Fav -Destination $NamPara
        foreach ($linha in Get-Content -LiteralPath $Fav -Encoding UTF8) {
            $rel = $linha.Trim()
            if ($rel -eq '') { continue }
            $origem = if ([IO.Path]::IsPathRooted($rel)) { $rel } else { Join-Path $NamDe $rel }
            if (-not (Test-Path -LiteralPath $origem)) { Write-Host "Favorito que ja nao existe: $rel"; continue }
            if ([IO.Path]::IsPathRooted($rel)) { $rel = Split-Path -Leaf $rel }
            $destino = Join-Path $NamPara $rel
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destino) | Out-Null
            Copy-Item -LiteralPath $origem -Destination $destino
        }
    } elseif (Test-Path -LiteralPath $NamDe) {
        Copy-Item -Recurse -LiteralPath $NamDe -Destination $NamPara
    }
    $IrDe = Join-Path $Lib 'IR'
    if (Test-Path -LiteralPath $IrDe) { Copy-Item -Recurse -LiteralPath $IrDe -Destination (Join-Path $Biblioteca 'IR') }
    $nModelos = @(Get-ChildItem -LiteralPath $Biblioteca -Recurse -File -Filter '*.nam').Count
    $nIr = @(Get-ChildItem -LiteralPath (Join-Path $Biblioteca 'IR') -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -match '^\.(wav|aif|aiff|flac)$' }).Count
    $ZipPessoal = Join-Path $SaidaPessoal 'Tonedraw-Windows-com-biblioteca.zip'
    & $Tar -a -c -f $ZipPessoal -C $SaidaPessoal 'Tonedraw'
    if ($LASTEXITCODE -ne 0) { throw 'tar falhou' }
    $mb = [math]::Round((Get-Item -LiteralPath $ZipPessoal).Length / 1MB, 1)
    Write-Host "Pronto: $ZipPessoal ($mb MB, $nModelos modelos e $nIr IR). So para os teus PCs: NAO publicar."
}

# O codigo-fonte (a AGPLv3 obriga a disponibiliza-lo ao lado do programa): os ficheiros do
# projeto (os do git e os novos que o .gitignore nao exclui) e, do ASIO SDK, so a pasta
# 'common' e a licenca (a Steinberg permite redistribui-los nos termos da GPLv3).
# O JUCE e o NAM o CMake descarrega-os do GitHub, nas versoes fixas do CMakeLists.txt.
$Fonte = Join-Path $Saida 'Tonedraw-codigo-fonte'
$ZipFonte = Join-Path $Saida 'Tonedraw-codigo-fonte.zip'
New-Item -ItemType Directory -Force -Path $Fonte | Out-Null
Push-Location $Projeto
try {
    $lista = git -c core.quotepath=off ls-files --cached --others --exclude-standard
    if ($LASTEXITCODE -ne 0) { throw 'git ls-files falhou' }
} finally { Pop-Location }
foreach ($rel in $lista) {
    if ($rel -like 'distribuir/saida/*') { continue }
    # Fora do zip publico: as notas de trabalho (ESTADO.md, CLAUDE.md) e o site (distribuir/site,
    # com a conta do alojamento em .hostinger). Nao fazem parte do codigo do programa.
    if ($rel -in @('ESTADO.md', 'CLAUDE.md')) { continue }
    if ($rel -like 'distribuir/site/*') { continue }
    $de = Join-Path $Projeto $rel
    if (-not (Test-Path -LiteralPath $de -PathType Leaf)) { continue }
    $para = Join-Path $Fonte $rel
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $para) | Out-Null
    Copy-Item -LiteralPath $de -Destination $para
}
$asio = Join-Path $Projeto 'externo\asiosdk'
if (Test-Path -LiteralPath (Join-Path $asio 'common\iasiodrv.h')) {
    $asioDestino = Join-Path $Fonte 'externo\asiosdk'
    New-Item -ItemType Directory -Force -Path $asioDestino | Out-Null
    Copy-Item -Recurse -LiteralPath (Join-Path $asio 'common') -Destination $asioDestino
    # A licenca: LICENSE.txt no SDK de sempre; noutras versoes pode ter outro nome (licen*/LICEN*).
    $licencasAsio = @(Get-ChildItem -LiteralPath $asio -File | Where-Object { $_.Name -match '(?i)licen' })
    if ($licencasAsio.Count -eq 0) { throw "O ASIO SDK em $asio nao tem o ficheiro da licenca (LICENSE.txt)." }
    foreach ($l in $licencasAsio) { Copy-Item -LiteralPath $l.FullName -Destination $asioDestino }
}
& $Tar -a -c -f $ZipFonte -C $Saida 'Tonedraw-codigo-fonte'
if ($LASTEXITCODE -ne 0) { throw 'tar falhou' }
Remove-Item -Recurse -Force -LiteralPath $Fonte
$mb = [math]::Round((Get-Item -LiteralPath $ZipFonte).Length / 1MB, 1)
Write-Host "Pronto: $ZipFonte ($mb MB)"
