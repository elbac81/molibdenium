@echo off
rem Tonedraw - faz um zip com o programa e os modelos NAM das pastas que escolheres (e as IR),
rem para instalar noutro PC teu. Ver zip-com-biblioteca.ps1.
setlocal
cd /d "%~dp0"
echo.
echo  Tonedraw: zip com a tua biblioteca, para outro PC teu
echo  ----------------------------------------------------
echo  Que pastas de modelos NAM entram? Nomes separados por virgulas
echo  (basta um bocado do nome). Enter = PRS,Marshall,Fender,Mesa
echo  Escreve * para levar todas.
echo.
set "PASTAS=PRS,Marshall,Fender,Mesa"
set /p "PASTAS=  Pastas: "
if "%PASTAS%"=="*" set "PASTAS="
echo.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0zip-com-biblioteca.ps1" -Pastas "%PASTAS%"
if errorlevel 1 echo. & echo  Nao deu: ve a mensagem acima.
echo.
pause
