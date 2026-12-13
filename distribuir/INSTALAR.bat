@echo off
rem Tonedraw - instalador do zip (nao precisa de compilar nada). Abre a janela do instalar.ps1, que
rem copia o programa, cria os atalhos e, se quiseres, o plugin VST3 (ver o instalar.ps1).
cd /d "%~dp0"
if not exist "%~dp0instalar.ps1" (
    echo Nao encontro o "instalar.ps1" ao lado deste ficheiro. Descompacta o zip todo primeiro.
    echo Can't find "instalar.ps1" next to this file. Extract the whole zip first.
    pause
    exit /b 1
)
start "" powershell -NoProfile -ExecutionPolicy Bypass -STA -WindowStyle Hidden -File "%~dp0instalar.ps1"
