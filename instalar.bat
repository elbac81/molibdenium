@echo off
rem Instala o Guitar for Idiots depois de compilado (compilar.bat):
rem   1. cria um atalho "Guitar for Idiots" no ambiente de trabalho;
rem   2. copia o plugin VST3 para C:\Program Files\Common Files\VST3 (pede permissao de administrador).
chcp 65001 >nul
cd /d "%~dp0"

set "APP=%~dp0build\Bactone_artefacts\Release\Standalone\Guitar for Idiots.exe"
set "VST=%~dp0build\Bactone_artefacts\Release\VST3\Guitar for Idiots.vst3"

if not exist "%APP%" (
    echo Ainda nao foi compilado. Corre primeiro o compilar.bat.
    pause
    exit /b 1
)

echo A criar o atalho no ambiente de trabalho...
powershell -NoProfile -Command ^
  "$d = [Environment]::GetFolderPath('Desktop');" ^
  "$s = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $d 'Guitar for Idiots.lnk'));" ^
  "$s.TargetPath = $env:APP; $s.WorkingDirectory = (Split-Path $env:APP); $s.Save()"
if errorlevel 1 (echo   Falhou o atalho.) else (echo   Atalho criado.)

echo.
choice /m "Copiar tambem o plugin VST3 para a pasta dos plugins (precisa de administrador)"
if errorlevel 2 goto fim

powershell -NoProfile -Command ^
  "Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile','-Command',('Copy-Item -Recurse -Force -LiteralPath ''' + $env:VST + ''' -Destination ''C:\Program Files\Common Files\VST3\''')"
if exist "C:\Program Files\Common Files\VST3\Guitar for Idiots.vst3" (
    echo   Plugin copiado para C:\Program Files\Common Files\VST3
) else (
    echo   O plugin nao foi copiado.
)

:fim
echo.
echo Pronto.
pause
