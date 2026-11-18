@echo off
rem Guitar for Idiots - instalador do zip (nao precisa de compilar nada).
rem   1. copia o programa para a pasta dos programas do teu utilizador (sem administrador);
rem   2. cria atalhos no ambiente de trabalho e no menu Iniciar;
rem   3. se quiseres, copia o plugin VST3 para C:\Program Files\Common Files\VST3 (pede administrador).
chcp 65001 >nul
cd /d "%~dp0"

set "ORIGEM=%~dp0"
set "DESTINO=%LOCALAPPDATA%\Programs\Guitar for Idiots"

if not exist "%ORIGEM%Guitar for Idiots.exe" (
    echo Nao encontro o "Guitar for Idiots.exe" ao lado deste ficheiro.
    rem Dentro de um bloco if, os parenteses do texto levam ^ (senao fecham o bloco).
    echo Descompacta o zip todo primeiro ^(botao direito no zip, "Extrair tudo"^).
    pause
    exit /b 1
)

echo A instalar o Guitar for Idiots em:
echo   %DESTINO%
if not exist "%DESTINO%" mkdir "%DESTINO%"
copy /y "%ORIGEM%Guitar for Idiots.exe" "%DESTINO%\" >nul || goto erro
copy /y "%ORIGEM%LEIA-ME.txt" "%DESTINO%\" >nul
copy /y "%ORIGEM%LICENCAS.txt" "%DESTINO%\" >nul
copy /y "%ORIGEM%DESINSTALAR.bat" "%DESTINO%\" >nul
rem Tira a marca de "descarregado da Internet", para o Windows nao perguntar sempre.
powershell -NoProfile -Command "Get-ChildItem -LiteralPath $env:DESTINO | Unblock-File" >nul 2>&1

echo A criar os atalhos...
powershell -NoProfile -Command ^
  "$app = Join-Path $env:DESTINO 'Guitar for Idiots.exe';" ^
  "$sh = New-Object -ComObject WScript.Shell;" ^
  "foreach ($pasta in @([Environment]::GetFolderPath('Desktop'), [Environment]::GetFolderPath('Programs'))) {" ^
  "  $s = $sh.CreateShortcut((Join-Path $pasta 'Guitar for Idiots.lnk'));" ^
  "  $s.TargetPath = $app; $s.WorkingDirectory = $env:DESTINO; $s.Save() }"
if errorlevel 1 (echo   Falhou um atalho.) else (echo   Atalhos criados: ambiente de trabalho e menu Iniciar.)

echo.
echo O plugin VST3 serve para usar o Guitar for Idiots dentro de um programa de gravacao
echo (Reaper, Cubase, Ableton Live...). Para tocar sem esses programas nao faz falta.
choice /m "Copiar tambem o plugin VST3 (precisa de administrador)"
if errorlevel 2 goto fim

set "VST=%ORIGEM%Guitar for Idiots.vst3"
powershell -NoProfile -Command ^
  "Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile','-Command',('New-Item -ItemType Directory -Force ''C:\Program Files\Common Files\VST3'' | Out-Null; Copy-Item -Recurse -Force -LiteralPath ''' + $env:VST + ''' -Destination ''C:\Program Files\Common Files\VST3\''; Get-ChildItem -Recurse -LiteralPath ''C:\Program Files\Common Files\VST3\Guitar for Idiots.vst3'' | Unblock-File')"
if exist "C:\Program Files\Common Files\VST3\Guitar for Idiots.vst3" (
    echo   Plugin copiado para C:\Program Files\Common Files\VST3
) else (
    echo   O plugin nao foi copiado.
)

:fim
echo.
echo Pronto. Abre o "Guitar for Idiots" pelo atalho no ambiente de trabalho.
echo Na primeira vez: Options (canto de cima, a esquerda) - escolhe a placa de som, a entrada da guitarra e as saidas,
echo e desmarca "Mute audio input" (a entrada comeca silenciada, para evitar microfonia).
pause
exit /b 0

:erro
echo Nao deu para copiar o programa. Se o Guitar for Idiots estiver aberto, fecha-o e tenta outra vez.
pause
exit /b 1
