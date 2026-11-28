<#
    Testa o zip-com-biblioteca.ps1 com um programa e uma biblioteca de faz de conta (corre no
    Windows do GitHub, ver .github/workflows/windows.yml). Sai com erro se alguma coisa falhar.
#>
$ErrorActionPreference = 'Stop'
$Aqui = Split-Path -Parent $MyInvocation.MyCommand.Path
$T = Join-Path ([System.IO.Path]::GetTempPath()) ("teste-zip-" + [Guid]::NewGuid().ToString('N'))
$Prog = Join-Path $T 'prog'
$Lib = Join-Path $T 'lib'
function Ficheiro ($caminho) {
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $caminho) | Out-Null
    Set-Content -LiteralPath $caminho -Value 'x'
}
foreach ($f in @('Tonedraw.exe', 'INSTALAR.bat', 'LEIA-ME.txt', 'Tonedraw.vst3\Contents\x86_64-win\Tonedraw.vst3', 'Biblioteca\NAM\velho.nam')) {
    Ficheiro (Join-Path $Prog $f)
}
foreach ($f in @('NAM\PRS\Archon\Clean.nam', 'NAM\PRS\Archon\Lead.nam', 'NAM\PRS\Archon\.cabines',
                 'NAM\Marshall JCM800\Crunch.nam', 'NAM\Amps\Fender\Twin\Twin.nam', 'NAM\Mesa Boogie\Rectifier.nam',
                 'NAM\ENGL\Powerball.nam', 'NAM\Soldano\SLO.nam', 'NAM\marshall solto.nam', 'NAM\outro solto.nam',
                 'IR\Marshall\1960.wav', 'IR\notas.txt')) {
    Ficheiro (Join-Path $Lib $f)
}
$Zip = Join-Path $T 'saida.zip'
& (Join-Path $Aqui 'zip-com-biblioteca.ps1') -Pastas 'PRS, marshall', 'Fender', 'Mesa', 'NaoExiste' -Biblioteca $Lib -Programa $Prog -Saida $Zip
if (-not (Test-Path -LiteralPath $Zip)) { throw 'O zip nao foi feito.' }
$Fora = Join-Path $T 'fora'
New-Item -ItemType Directory -Force -Path $Fora | Out-Null
& (Join-Path $env:SystemRoot 'System32\tar.exe') -x -f $Zip -C $Fora
if ($LASTEXITCODE -ne 0) { throw 'Nao deu para abrir o zip.' }
$R = Join-Path $Fora 'Tonedraw'
$tem = @('Tonedraw.exe', 'INSTALAR.bat', 'Tonedraw.vst3\Contents\x86_64-win\Tonedraw.vst3',
         'Biblioteca\NAM\PRS\Archon\Clean.nam', 'Biblioteca\NAM\PRS\Archon\Lead.nam', 'Biblioteca\NAM\PRS\Archon\.cabines',
         'Biblioteca\NAM\Marshall JCM800\Crunch.nam', 'Biblioteca\NAM\Amps\Fender\Twin\Twin.nam',
         'Biblioteca\NAM\Mesa Boogie\Rectifier.nam', 'Biblioteca\NAM\marshall solto.nam', 'Biblioteca\IR\Marshall\1960.wav')
$naoTem = @('Biblioteca\NAM\ENGL\Powerball.nam', 'Biblioteca\NAM\Soldano\SLO.nam', 'Biblioteca\NAM\outro solto.nam', 'Biblioteca\NAM\velho.nam')
$erros = @()
foreach ($f in $tem)    { if (-not (Test-Path -LiteralPath (Join-Path $R $f))) { $erros += "falta $f" } }
foreach ($f in $naoTem) { if (Test-Path -LiteralPath (Join-Path $R $f))       { $erros += "nao devia ter $f" } }
Remove-Item -Recurse -Force -LiteralPath $T -ErrorAction SilentlyContinue
if ($erros.Count -gt 0) { throw ("zip-com-biblioteca: " + ($erros -join '; ')) }
Write-Host 'OK     zip-com-biblioteca: leva o programa, so as pastas pedidas e as IR'
