@echo off
rem Compila o Guitar for Idiots (VST3 + aplicação autónoma) em Release.
cd /d "%~dp0"
cmake -B build -G "Visual Studio 17 2022" -A x64 || goto erro
cmake --build build --config Release || goto erro
echo.
echo Pronto:
echo   Aplicacao: build\Bactone_artefacts\Release\Standalone\Guitar for Idiots.exe
echo   Plugin:    build\Bactone_artefacts\Release\VST3\Guitar for Idiots.vst3
pause
exit /b 0
:erro
echo.
echo A compilacao falhou.
pause
exit /b 1
