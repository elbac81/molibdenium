<#
    Tonedraw - instalador com janela (13/12/2026; antes era tudo no INSTALAR.bat, numa consola).
    O INSTALAR.bat abre-o escondido. Faz o mesmo de sempre:
      1. copia o programa para a pasta dos programas do utilizador (sem administrador);
      2. a biblioteca de modelos NAM e de IR, se vier no zip ("com biblioteca"), para Documentos\Tonedraw,
         sem apagar nem substituir nada;
      3. atalhos no ambiente de trabalho e no menu Iniciar; tira as versoes com os nomes antigos;
      4. o plugin VST3 para C:\Program Files\Common Files\VST3 (o Windows pede autorizacao, so se o plugin mudou).
    Na janela nao ha perguntas nem botoes: instala logo e no fim abre o Tonedraw.
    Os textos em portugues se o Windows estiver em portugues, senao em ingles.

    -Silencioso: sem janela (para os testes do GitHub). -Destino e -Vst3: outras pastas. -ComVst: copia o plugin.
    Este ficheiro tem de ficar em UTF-8 com BOM (o PowerShell 5 do Windows le-o assim com os acentos certos).
#>
param(
    [switch]$Silencioso,
    [switch]$ComVst,
    [string]$Destino = (Join-Path $env:LOCALAPPDATA 'Programs\Tonedraw'),
    [string]$Vst3 = 'C:\Program Files\Common Files\VST3',
    [string]$Documentos = [Environment]::GetFolderPath('MyDocuments'),
    [switch]$SemAtalhos
)
$ErrorActionPreference = 'Stop'
$Origem = Split-Path -Parent $MyInvocation.MyCommand.Path
$Exe = Join-Path $Origem 'Tonedraw.exe'

# --- Textos ---
$pt = (Get-UICulture).TwoLetterISOLanguageName -eq 'pt'
function T ($emPt, $emEn) { if ($pt) { $emPt } else { $emEn } }

# --- O trabalho: cada passo chama $Passo com o texto e a percentagem. ---
function Instala ($Passo, $comPlugin) {
    if (-not (Test-Path -LiteralPath $Exe)) {
        throw (T 'Não encontro o Tonedraw.exe ao lado deste ficheiro. Descompacta o zip todo primeiro (botão direito no zip, «Extrair tudo»).' `
                 "Can't find Tonedraw.exe next to this file. Extract the whole zip first (right-click the zip, ""Extract All"").")
    }
    & $Passo (T 'A copiar o programa…' 'Copying the program…') 10
    New-Item -ItemType Directory -Force -Path $Destino | Out-Null
    try {
        Copy-Item -Force -LiteralPath $Exe -Destination $Destino
    } catch {
        throw (T 'Não deu para copiar o programa. Se o Tonedraw estiver aberto, fecha-o e tenta outra vez.' `
                 "Couldn't copy the program. If Tonedraw is open, close it and try again.")
    }
    foreach ($f in @('Tonedraw-NAM-AVX2.dll', 'LEIA-ME.txt', 'LICENCAS.txt', 'LICENSE-AGPL-3.0.txt', 'DESINSTALAR.bat')) {
        $c = Join-Path $Origem $f
        if (Test-Path -LiteralPath $c) { Copy-Item -Force -LiteralPath $c -Destination $Destino }
    }
    # Tira a marca de "descarregado da Internet", para o Windows não perguntar sempre.
    Get-ChildItem -LiteralPath $Destino | Unblock-File -ErrorAction SilentlyContinue

    $bib = Join-Path $Origem 'Biblioteca'
    if ((Test-Path -LiteralPath $bib) -and $Documentos) {
        & $Passo (T 'A copiar a tua biblioteca de modelos NAM e de IR…' 'Copying your NAM and IR library…') 30
        $alvo = Join-Path $Documentos 'Tonedraw'
        # O programa só passa a pasta antiga para Documentos\Tonedraw quando esta não existe: como a
        # biblioteca a vai criar, a cópia faz-se aqui primeiro.
        if (-not (Test-Path -LiteralPath $alvo)) {
            foreach ($velha in @('Molibdenium', 'Guitar for Idiots')) {
                $v = Join-Path $Documentos $velha
                if (Test-Path -LiteralPath $v) { Robocopia $v $alvo @(); break }
            }
        }
        foreach ($sub in @('NAM', 'IR')) {
            $s = Join-Path $bib $sub
            if (Test-Path -LiteralPath $s) { Robocopia $s (Join-Path $alvo $sub) @('/XC', '/XN', '/XO') }
        }
    }

    if (-not $SemAtalhos) {
        & $Passo (T 'A criar os atalhos…' 'Creating the shortcuts…') 60
        $app = Join-Path $Destino 'Tonedraw.exe'
        $sh = New-Object -ComObject WScript.Shell
        foreach ($pasta in @([Environment]::GetFolderPath('Desktop'), [Environment]::GetFolderPath('Programs'))) {
            Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $pasta 'Guitar for Idiots.lnk'), (Join-Path $pasta 'Molibdenium.lnk')
            $s = $sh.CreateShortcut((Join-Path $pasta 'Tonedraw.lnk'))
            $s.TargetPath = $app
            $s.WorkingDirectory = $Destino
            $s.Save()
        }
    }
    # As versões com os nomes antigos: os presets passam para Documentos\Tonedraw quando o programa abrir.
    foreach ($velho in @(@('Guitar for Idiots', 'Guitar for Idiots.exe'), @('Molibdenium', 'Molibdenium.exe'))) {
        $p = Join-Path $env:LOCALAPPDATA ('Programs\' + $velho[0])
        if (Test-Path -LiteralPath (Join-Path $p $velho[1])) { Remove-Item -Recurse -Force -LiteralPath $p -ErrorAction SilentlyContinue }
    }

    $plugin = $null
    if ($comPlugin) {
        & $Passo (T 'A instalar o plugin VST3…' 'Installing the VST3 plugin…') 80
        $plugin = CopiaPlugin
    }
    & $Passo (T 'Pronto.' 'Done.') 100
    return $plugin
}

# robocopy de uma pasta para outra (sem janela). 'extra': as opções de não substituir.
function Robocopia ($de, $para, $extra) {
    $argumentos = @("`"$de`"", "`"$para`"", '/E') + $extra + @('/NFL', '/NDL', '/NJH', '/NJS', '/NP')
    $p = Start-Process -FilePath 'robocopy.exe' -ArgumentList $argumentos -WindowStyle Hidden -PassThru
    while (-not $p.HasExited) { Espera }
}

# O plugin vai para a pasta comum dos VST3, que pede administrador. Tira também o plugin com os nomes
# antigos (os dois juntos aparecem repetidos no programa de gravação). Devolve $true se ficou lá.
function CopiaPlugin {
    $vst = Join-Path $Origem 'Tonedraw.vst3'
    if (-not (Test-Path -LiteralPath $vst)) { return $false }
    $q = { param($s) "'" + ($s -replace "'", "''") + "'" }
    $cmd = "New-Item -ItemType Directory -Force -Path $(& $q $Vst3) | Out-Null; " +
           "Remove-Item -Recurse -Force -ErrorAction SilentlyContinue -LiteralPath $(& $q (Join-Path $Vst3 'Guitar for Idiots.vst3')), $(& $q (Join-Path $Vst3 'Molibdenium.vst3')); " +
           "Copy-Item -Recurse -Force -LiteralPath $(& $q $vst) -Destination $(& $q ($Vst3 + '\')); " +
           "Get-ChildItem -Recurse -LiteralPath $(& $q (Join-Path $Vst3 'Tonedraw.vst3')) | Unblock-File"
    # Já lá está igual (reinstalar a mesma versão): nada a fazer, nem a pergunta do Windows.
    $bin = 'Contents\x86_64-win\Tonedraw.vst3'
    $la = Join-Path (Join-Path $Vst3 'Tonedraw.vst3') $bin
    if ((Test-Path -LiteralPath $la) -and (Test-Path -LiteralPath (Join-Path $vst $bin)) -and
        (Get-FileHash -LiteralPath $la).Hash -eq (Get-FileHash -LiteralPath (Join-Path $vst $bin)).Hash) { return $true }
    $podeEscrever = $false
    try {
        New-Item -ItemType Directory -Force -Path $Vst3 -ErrorAction Stop | Out-Null
        $teste = Join-Path $Vst3 ('.tonedraw-' + [Guid]::NewGuid().ToString('N'))
        Set-Content -LiteralPath $teste -Value 'x' -ErrorAction Stop
        Remove-Item -LiteralPath $teste
        $podeEscrever = $true
    } catch { }
    try {
        if ($podeEscrever) {
            Invoke-Expression $cmd   # já tem permissão (por exemplo, uma pasta de testes)
        } else {
            $p = Start-Process powershell -Verb RunAs -WindowStyle Hidden -PassThru -ArgumentList '-NoProfile', '-Command', $cmd
            while (-not $p.HasExited) { Espera }
        }
    } catch { }   # disse que não à autorização
    return (Test-Path -LiteralPath (Join-Path $Vst3 'Tonedraw.vst3'))
}

function Espera { if ($script:janela) { [System.Windows.Forms.Application]::DoEvents() }; Start-Sleep -Milliseconds 40 }

# --- Sem janela (testes) ---
if ($Silencioso) {
    $script:janela = $false
    $r = Instala { param($t, $pc) Write-Host "[$pc%] $t" } $ComVst
    if ($ComVst -and -not $r) { throw 'O plugin não foi copiado.' }
    exit 0
}

# --- A janela: instala logo ao abrir, sem perguntas nem botões (pedido do utilizador, 13/12/2026:
#     «sem ter que clicar em nada»). O plugin VST3 vai sempre; a única pergunta é a do próprio
#     Windows para escrever na pasta comum dos VST3, e só se o plugin mudou. No fim abre o Tonedraw. ---
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()
$script:janela = $true

$fundo = [System.Drawing.Color]::FromArgb(18, 19, 22)
$linha = [System.Drawing.Color]::FromArgb(44, 46, 52)
$texto = [System.Drawing.Color]::FromArgb(238, 235, 228)
$cinza = [System.Drawing.Color]::FromArgb(140, 141, 148)
$ambar = [System.Drawing.Color]::FromArgb(240, 194, 75)
$vermelho = [System.Drawing.Color]::FromArgb(240, 110, 100)
$letra = 'Segoe UI'
$letraFina = 'Segoe UI Semilight'

$f = New-Object System.Windows.Forms.Form
$f.Text = T 'Instalar o Tonedraw' 'Install Tonedraw'
$f.ClientSize = New-Object System.Drawing.Size(520, 300)
$f.FormBorderStyle = 'None'
$f.StartPosition = 'CenterScreen'
$f.BackColor = $fundo
$f.ForeColor = $texto
$f.ShowInTaskbar = $true
$f.Font = New-Object System.Drawing.Font($letra, 10)
try { if (Test-Path -LiteralPath $Exe) { $f.Icon = [System.Drawing.Icon]::ExtractAssociatedIcon($Exe) } } catch { }

# Cantos redondos e sombra do Windows 11 (no Windows 10 fica com cantos direitos).
try {
    Add-Type -Namespace Tonedraw -Name Dwm -MemberDefinition '[DllImport("dwmapi.dll")] public static extern int DwmSetWindowAttribute(System.IntPtr h, int a, ref int v, int s);' -ErrorAction Stop
    $f.Add_HandleCreated({ $v = 2; [void][Tonedraw.Dwm]::DwmSetWindowAttribute($f.Handle, 33, [ref]$v, 4) })
} catch { }
# Um fio à volta (no Windows 10, sem a sombra, a janela não se perdia no fundo).
$f.Add_Paint({ param($s, $e) $e.Graphics.DrawRectangle((New-Object System.Drawing.Pen($linha)), 0, 0, $f.ClientSize.Width - 1, $f.ClientSize.Height - 1) })

# Arrastar a janela por qualquer sítio.
$script:arrasto = $null
$f.Add_MouseDown({ param($s, $e) if ($e.Button -eq 'Left') { $script:arrasto = $e.Location } })
$f.Add_MouseUp({ $script:arrasto = $null })
$f.Add_MouseMove({ param($s, $e) if ($script:arrasto) { $f.Left += $e.X - $script:arrasto.X; $f.Top += $e.Y - $script:arrasto.Y } })

function Rotulo ($txt, $x, $y, $w, $h, $tam, $cor, $fonte) {
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $txt
    $l.Location = New-Object System.Drawing.Point($x, $y)
    $l.Size = New-Object System.Drawing.Size($w, $h)
    $l.Font = New-Object System.Drawing.Font($fonte, $tam)
    $l.ForeColor = $cor
    $l.BackColor = [System.Drawing.Color]::Transparent
    $f.Controls.Add($l)
    return $l
}

# Fechar (×), discreto, no canto.
$fechar = Rotulo ([string][char]0x2715) 482 10 28 28 11 $cinza $letra
$fechar.TextAlign = 'MiddleCenter'
$fechar.Cursor = [System.Windows.Forms.Cursors]::Hand
$fechar.Add_MouseEnter({ $fechar.ForeColor = $texto })
$fechar.Add_MouseLeave({ $fechar.ForeColor = $cinza })
$fechar.Add_Click({ $f.Close() })

# O ícone do programa, o nome e a versão (a do Tonedraw.exe).
$icone = New-Object System.Windows.Forms.PictureBox
$icone.Location = New-Object System.Drawing.Point(36, 40)
$icone.Size = New-Object System.Drawing.Size(56, 56)
$icone.SizeMode = 'Zoom'
try { if (Test-Path -LiteralPath $Exe) { $icone.Image = ([System.Drawing.Icon]::ExtractAssociatedIcon($Exe)).ToBitmap() } } catch { }
$f.Controls.Add($icone)
$versao = ''
try { $versao = (Get-Item -LiteralPath $Exe).VersionInfo.ProductVersion } catch { }
Rotulo 'Tonedraw' 106 36 360 44 24 $texto $letraFina | Out-Null
Rotulo ($(if ($versao) { (T 'versão ' 'version ') + $versao } else { '' })) 109 78 360 22 9.5 $cinza $letra | Out-Null

# O que está a fazer, a barra (fina, âmbar) e, no fim, a dica da primeira vez.
$estado = Rotulo (T 'A preparar…' 'Getting ready…') 36 140 448 28 13 $texto $letraFina
$calha = New-Object System.Windows.Forms.Panel
$calha.Location = New-Object System.Drawing.Point(36, 178)
$calha.Size = New-Object System.Drawing.Size(448, 4)
$calha.BackColor = $linha
$f.Controls.Add($calha)
$enchido = New-Object System.Windows.Forms.Panel
$enchido.Location = New-Object System.Drawing.Point(0, 0)
$enchido.Size = New-Object System.Drawing.Size(0, 4)
$enchido.BackColor = $ambar
$calha.Controls.Add($enchido)
$detalhe = Rotulo '' 36 196 448 84 9.5 $cinza $letra

# A barra anda devagar até ao valor do passo, para não saltar.
$script:alvo = 0
$relogio = New-Object System.Windows.Forms.Timer
$relogio.Interval = 15
$relogio.Add_Tick({
    $w = $enchido.Width; $a = [int]($calha.Width * $script:alvo / 100)
    if ($w -lt $a) { $enchido.Width = [Math]::Min($a, $w + [Math]::Max(2, [int](($a - $w) / 6))) }
})
$relogio.Start()

$passo = { param($t, $pc) $estado.Text = $t; $script:alvo = [Math]::Min(100, $pc); [System.Windows.Forms.Application]::DoEvents() }

$f.Add_Shown({
    $fechar.Visible = $false   # a meio, fechar deixava a instalação a meio
    [System.Windows.Forms.Application]::DoEvents()
    try {
        $plugin = Instala $passo $true
        $script:alvo = 100
        $fechar.Visible = $true
        $estado.Text = T 'Instalado.' 'Installed.'
        $estado.ForeColor = $ambar
        $sobre = if ($plugin) { T 'O plugin VST3 também ficou instalado.' 'The VST3 plugin is installed too.' } `
                 else { T 'O plugin VST3 ficou de fora (o Windows não deu autorização); para tocar não faz falta.' "The VST3 plugin was left out (Windows didn't give permission); you don't need it to play." }
        $dica = T "Na primeira vez: «Placa de som», em cima à direita, e desmarca «Mute audio input»." `
                  'The first time: "Sound card", top right, and untick "Mute audio input".'
        $detalhe.Text = "$sobre`n$dica`n`n" + (T 'A abrir o Tonedraw…' 'Opening Tonedraw…')
        # Uns segundos para se ler, e abre o Tonedraw sozinho.
        $fim = (Get-Date).AddSeconds(4)
        while ((Get-Date) -lt $fim -and $f.Visible) { Espera }
        if ($f.Visible) {
            try { Start-Process -FilePath (Join-Path $Destino 'Tonedraw.exe') -WorkingDirectory $Destino } catch { }
            $f.Close()
        }
    } catch {
        $fechar.Visible = $true
        $estado.Text = T 'Não deu para instalar.' "Couldn't install."
        $estado.ForeColor = $vermelho
        $enchido.BackColor = $vermelho
        $detalhe.ForeColor = $texto
        $detalhe.Text = $_.Exception.Message
    }
})

[void]$f.ShowDialog()
