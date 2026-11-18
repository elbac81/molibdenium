@echo off
rem Guitar for Idiots - desinstalar. Os teus presets e gravacoes (Documentos\Guitar for Idiots) ficam.
chcp 65001 >nul
choice /m "Desinstalar o Guitar for Idiots"
if errorlevel 2 exit /b 0

powershell -NoProfile -Command ^
  "foreach ($pasta in @([Environment]::GetFolderPath('Desktop'), [Environment]::GetFolderPath('Programs'))) {" ^
  "  Remove-Item -Force -ErrorAction SilentlyContinue (Join-Path $pasta 'Guitar for Idiots.lnk') }"

if exist "C:\Program Files\Common Files\VST3\Guitar for Idiots.vst3" (
    rem Dentro de um bloco if, os parenteses do texto levam ^ (senao fecham o bloco).
    echo A tirar o plugin VST3 ^(pede administrador^)...
    powershell -NoProfile -Command ^
      "Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile','-Command','Remove-Item -Recurse -Force -LiteralPath ''C:\Program Files\Common Files\VST3\Guitar for Idiots.vst3'''"
)

echo Os presets e as gravacoes ficam em Documentos\Guitar for Idiots (apaga-os a mao, se quiseres).
echo Desinstalado.
pause
rem A pasta do programa apaga-se por ultimo: este ficheiro esta dentro dela. O "(goto)" sai do
rem ficheiro antes de o apagar, para o cmd nao o tentar ler depois.
cd /d "%TEMP%"
(goto) 2>nul & rmdir /s /q "%LOCALAPPDATA%\Programs\Guitar for Idiots"
