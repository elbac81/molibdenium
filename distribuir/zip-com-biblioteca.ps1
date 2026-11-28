<#
    Tonedraw - faz um zip "com biblioteca" para instalar noutro PC teu: o programa (os ficheiros
    desta pasta) mais os modelos NAM das pastas que escolheres e as tuas IR.

    Usar: duplo clique no ZIP-COM-BIBLIOTECA.bat (pergunta as pastas), ou
        powershell -ExecutionPolicy Bypass -File zip-com-biblioteca.ps1 -Pastas PRS,Marshall,Fender,Mesa

    -Pastas       nomes (ou bocados de nomes) de pastas da biblioteca de modelos: entram os modelos
                  que tenham uma dessas palavras no nome de alguma pasta do caminho (ou no nome do
                  ficheiro, se estiver solto). Sem -Pastas, entram todos.
    -Biblioteca   onde esta a biblioteca (por omissao, Documentos\Tonedraw, com NAM e IR dentro).
    -Programa     a pasta com o Tonedraw.exe e o INSTALAR.bat (por omissao, a deste ficheiro).
    -Saida        o zip a fazer (por omissao, no Ambiente de trabalho).
    -SemIR        nao leva as IR.

    O zip e so para os teus PCs: os modelos e as IR sao de outras pessoas, NAO se publica.
    No outro PC: extrair e correr o INSTALAR.bat (copia a biblioteca para Documentos\Tonedraw,
    sem apagar nem substituir o que la estiver).
#>
param(
    [string[]] $Pastas = @(),
    [string] $Biblioteca = (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Tonedraw'),
    [string] $Programa = (Split-Path -Parent $MyInvocation.MyCommand.Path),
    [string] $Saida = (Join-Path ([Environment]::GetFolderPath('Desktop')) 'Tonedraw-Windows-com-biblioteca.zip'),
    [switch] $SemIR
)

$ErrorActionPreference = 'Stop'
# "PRS, Marshall" numa so palavra (como vem do .bat) tambem serve.
$Pastas = @($Pastas | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne '' })

foreach ($f in @('Tonedraw.exe', 'INSTALAR.bat')) {
    if (-not (Test-Path -LiteralPath (Join-Path $Programa $f))) {
        throw "Falta $f em $Programa. Corre isto na pasta que saiu do zip do Tonedraw."
    }
}
$Nam = Join-Path $Biblioteca 'NAM'
if (-not (Test-Path -LiteralPath $Nam)) { throw "Nao ha modelos em $Nam." }

$Tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("tonedraw-zip-" + [Guid]::NewGuid().ToString('N'))
$Pasta = Join-Path $Tmp 'Tonedraw'
New-Item -ItemType Directory -Force -Path $Pasta | Out-Null
try {
    # O programa: tudo o que esta nesta pasta, menos uma biblioteca que ja ca estivesse.
    Get-ChildItem -LiteralPath $Programa -Force | Where-Object { $_.Name -ne 'Biblioteca' } | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $Pasta -Recurse -Force
    }

    # Os modelos escolhidos, com as mesmas pastas (e o ".cabines" de cada pasta, que guarda o que
    # disseste sobre a cabine de cada modelo).
    $raiz = (Resolve-Path -LiteralPath $Nam).Path.TrimEnd('\')
    $destinoNam = Join-Path $Pasta 'Biblioteca\NAM'
    $contagem = @{}
    foreach ($p in $Pastas) { $contagem[$p] = 0 }
    $total = 0
    $pastasCopiadas = @{}
    foreach ($m in Get-ChildItem -LiteralPath $raiz -Recurse -File -Filter '*.nam') {
        $rel = $m.FullName.Substring($raiz.Length + 1)
        $partes = $rel -split '\\'
        # As pastas do caminho; um modelo solto no topo conta pelo nome do ficheiro.
        $onde = if ($partes.Count -gt 1) { $partes[0..($partes.Count - 2)] } else { @($m.BaseName) }
        $entra = ($Pastas.Count -eq 0)
        foreach ($p in $Pastas) {
            if (@($onde | Where-Object { $_.IndexOf($p, [StringComparison]::OrdinalIgnoreCase) -ge 0 }).Count -gt 0) {
                $entra = $true
                $contagem[$p]++
            }
        }
        if (-not $entra) { continue }
        $para = Join-Path $destinoNam $rel
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $para) | Out-Null
        Copy-Item -LiteralPath $m.FullName -Destination $para
        $pastasCopiadas[(Split-Path -Parent $m.FullName)] = (Split-Path -Parent $para)
        $total++
    }
    foreach ($de in $pastasCopiadas.Keys) {
        $cabines = Join-Path $de '.cabines'
        if (Test-Path -LiteralPath $cabines) { Copy-Item -LiteralPath $cabines -Destination $pastasCopiadas[$de] -Force }
    }
    if ($total -eq 0) { throw "Nenhum modelo com essas pastas ($($Pastas -join ', ')) em $Nam." }

    $nIr = 0
    $Ir = Join-Path $Biblioteca 'IR'
    if (-not $SemIR -and (Test-Path -LiteralPath $Ir)) {
        Copy-Item -LiteralPath $Ir -Destination (Join-Path $Pasta 'Biblioteca\IR') -Recurse
        $nIr = @(Get-ChildItem -LiteralPath (Join-Path $Pasta 'Biblioteca\IR') -Recurse -File | Where-Object { $_.Extension -match '^\.(wav|aif|aiff|flac)$' }).Count
    }

    if (Test-Path -LiteralPath $Saida) { Remove-Item -LiteralPath $Saida -Force }
    $Tar = Join-Path $env:SystemRoot 'System32\tar.exe'
    & $Tar -a -c -f $Saida -C $Tmp 'Tonedraw'
    if ($LASTEXITCODE -ne 0) { throw 'tar falhou' }

    foreach ($p in $Pastas) {
        if ($contagem[$p] -eq 0) { Write-Host "AVISO: nenhuma pasta com '$p' no nome." }
        else { Write-Host ("  {0}: {1} modelos" -f $p, $contagem[$p]) }
    }
    $mb = [math]::Round((Get-Item -LiteralPath $Saida).Length / 1MB, 1)
    Write-Host "Pronto: $Saida ($mb MB, $total modelos e $nIr IR)."
    Write-Host 'So para os teus PCs: NAO publicar (os modelos e as IR sao de outras pessoas).'
}
finally {
    Remove-Item -Recurse -Force -LiteralPath $Tmp -ErrorAction SilentlyContinue
}
