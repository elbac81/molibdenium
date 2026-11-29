@echo off
rem Tonedraw - instalador do zip (nao precisa de compilar nada).
rem   1. copia o programa para a pasta dos programas do teu utilizador (sem administrador);
rem   2. cria atalhos no ambiente de trabalho e no menu Iniciar;
rem   3. se quiseres, copia o plugin VST3 para C:\Program Files\Common Files\VST3 (pede administrador).
rem O Tonedraw chamava-se "Molibdenium" (e antes "Guitar for Idiots"): as versoes com esses nomes sao tiradas.
rem As mensagens saem em portugues e, logo a seguir, em ingles (English).
chcp 65001 >nul
cd /d "%~dp0"

set "ORIGEM=%~dp0"
set "DESTINO=%LOCALAPPDATA%\Programs\Tonedraw"
set "ANTIGO=%LOCALAPPDATA%\Programs\Guitar for Idiots"
set "ANTIGO2=%LOCALAPPDATA%\Programs\Molibdenium"
set "VST3=C:\Program Files\Common Files\VST3"

if not exist "%ORIGEM%Tonedraw.exe" (
    echo Nao encontro o "Tonedraw.exe" ao lado deste ficheiro.
    rem Dentro de um bloco if, os parenteses do texto levam ^ (senao fecham o bloco).
    echo Descompacta o zip todo primeiro ^(botao direito no zip, "Extrair tudo"^).
    echo Can't find "Tonedraw.exe" next to this file.
    echo Extract the whole zip first ^(right-click the zip, "Extract All"^).
    pause
    exit /b 1
)

echo A instalar o Tonedraw em / Installing Tonedraw in:
echo   %DESTINO%
if not exist "%DESTINO%" mkdir "%DESTINO%"
copy /y "%ORIGEM%Tonedraw.exe" "%DESTINO%\" >nul || goto erro
rem O motor NAM mais rapido, para os processadores com AVX2 (sem ele, o programa usa o normal).
if exist "%ORIGEM%Tonedraw-NAM-AVX2.dll" copy /y "%ORIGEM%Tonedraw-NAM-AVX2.dll" "%DESTINO%\" >nul
copy /y "%ORIGEM%LEIA-ME.txt" "%DESTINO%\" >nul
copy /y "%ORIGEM%LICENCAS.txt" "%DESTINO%\" >nul
copy /y "%ORIGEM%LICENSE-AGPL-3.0.txt" "%DESTINO%\" >nul
copy /y "%ORIGEM%DESINSTALAR.bat" "%DESTINO%\" >nul
rem Tira a marca de "descarregado da Internet", para o Windows nao perguntar sempre.
powershell -NoProfile -Command "Get-ChildItem -LiteralPath $env:DESTINO | Unblock-File" >nul 2>&1

rem A tua biblioteca de modelos NAM e de IR, se vier no zip (o "com biblioteca", so para os teus
rem PCs): vai para Documentos\Tonedraw, sem apagar nem substituir nada do que ja la estiver.
if not exist "%ORIGEM%Biblioteca\" goto semBiblioteca
for /f "usebackq delims=" %%d in (`powershell -NoProfile -Command "[Environment]::GetFolderPath('MyDocuments')"`) do set "DOCS=%%d"
if "%DOCS%"=="" goto semBiblioteca
rem O programa so copia a pasta antiga (Molibdenium, Guitar for Idiots) para Documentos\Tonedraw
rem quando esta ainda nao existe: como a biblioteca a vai criar, faz-se aqui essa copia primeiro.
if exist "%DOCS%\Tonedraw\" goto copiaBiblioteca
if exist "%DOCS%\Molibdenium\" robocopy "%DOCS%\Molibdenium" "%DOCS%\Tonedraw" /E /NFL /NDL /NJH /NJS /NP >nul & goto copiaBiblioteca
if exist "%DOCS%\Guitar for Idiots\" robocopy "%DOCS%\Guitar for Idiots" "%DOCS%\Tonedraw" /E /NFL /NDL /NJH /NJS /NP >nul
:copiaBiblioteca
echo A copiar a tua biblioteca de modelos NAM e de IR para / Copying your NAM and IR library to:
echo   %DOCS%\Tonedraw
if exist "%ORIGEM%Biblioteca\NAM\" robocopy "%ORIGEM%Biblioteca\NAM" "%DOCS%\Tonedraw\NAM" /E /XC /XN /XO /NFL /NDL /NJH /NJS /NP >nul
if exist "%ORIGEM%Biblioteca\IR\" robocopy "%ORIGEM%Biblioteca\IR" "%DOCS%\Tonedraw\IR" /E /XC /XN /XO /NFL /NDL /NJH /NJS /NP >nul
echo   Feito: o que ja la estava ficou como estava.
echo   Done: what was already there was left as it was.
:semBiblioteca

echo A criar os atalhos / Creating the shortcuts...
powershell -NoProfile -Command ^
  "$app = Join-Path $env:DESTINO 'Tonedraw.exe';" ^
  "$sh = New-Object -ComObject WScript.Shell;" ^
  "foreach ($pasta in @([Environment]::GetFolderPath('Desktop'), [Environment]::GetFolderPath('Programs'))) {" ^
  "  Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $pasta 'Guitar for Idiots.lnk'), (Join-Path $pasta 'Molibdenium.lnk');" ^
  "  $s = $sh.CreateShortcut((Join-Path $pasta 'Tonedraw.lnk'));" ^
  "  $s.TargetPath = $app; $s.WorkingDirectory = $env:DESTINO; $s.Save() }"
if errorlevel 1 (echo   Falhou um atalho / A shortcut failed.) else (echo   Atalhos criados / Shortcuts created: Desktop, Start menu.)

rem As versoes com os nomes antigos: os presets passam para Documentos\Tonedraw quando o
rem programa abrir; aqui so sai o programa antigo.
if exist "%ANTIGO%\Guitar for Idiots.exe" (
    echo A tirar a versao antiga / Removing the old version ^("Guitar for Idiots"^)...
    rmdir /s /q "%ANTIGO%"
)
if exist "%ANTIGO2%\Molibdenium.exe" (
    echo A tirar a versao antiga / Removing the old version ^("Molibdenium"^)...
    rmdir /s /q "%ANTIGO2%"
)

echo.
echo O plugin VST3 serve para usar o Tonedraw dentro de um programa de gravacao
echo (Reaper, Cubase, Ableton Live...). Para tocar sem esses programas nao faz falta.
echo The VST3 plugin lets you use Tonedraw inside a recording program
echo (Reaper, Cubase, Ableton Live...). You don't need it to play without those programs.
choice /m "Copiar tambem o plugin VST3 / Also copy the VST3 plugin (precisa de administrador / needs administrator)"
if errorlevel 2 goto fim

set "VST=%ORIGEM%Tonedraw.vst3"
rem Tambem tira o plugin com o nome antigo: os dois juntos aparecem repetidos no programa de gravacao.
powershell -NoProfile -Command ^
  "Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile','-Command',('New-Item -ItemType Directory -Force ''' + $env:VST3 + ''' | Out-Null; Remove-Item -Recurse -Force -ErrorAction SilentlyContinue -LiteralPath ''' + $env:VST3 + '\Guitar for Idiots.vst3'', ''' + $env:VST3 + '\Molibdenium.vst3''; Copy-Item -Recurse -Force -LiteralPath ''' + $env:VST + ''' -Destination ''' + $env:VST3 + '\''; Get-ChildItem -Recurse -LiteralPath ''' + $env:VST3 + '\Tonedraw.vst3'' | Unblock-File')"
if exist "%VST3%\Tonedraw.vst3" (
    echo   Plugin copiado para / Plugin copied to %VST3%
) else (
    echo   O plugin nao foi copiado / The plugin was not copied.
)

:fim
echo.
echo Pronto. Abre o "Tonedraw" pelo atalho no ambiente de trabalho.
echo Na primeira vez: botao "Placa de som" (em cima, a direita) - escolhe a placa de som, a entrada da guitarra e as saidas,
echo e desmarca "Mute audio input" (a entrada comeca silenciada, para evitar microfonia).
echo.
echo Done. Open "Tonedraw" from the shortcut on the Desktop.
echo The first time: "Sound card" button (top right) - pick the sound card, the guitar input and the outputs,
echo and untick "Mute audio input" (the input starts muted, to avoid feedback).
echo The language is chosen in Edit - Layout - Portugues / English.
pause
exit /b 0

:erro
echo Nao deu para copiar o programa. Se o Tonedraw estiver aberto, fecha-o e tenta outra vez.
echo Couldn't copy the program. If Tonedraw is open, close it and try again.
pause
exit /b 1
