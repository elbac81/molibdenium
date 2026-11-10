#!/bin/sh
# Compila o Guitar for Idiots no Mac: Audio Unit (AU), VST3 e aplicação autónoma, num só
# programa para os Macs com chip Apple e com Intel (macOS 11 ou mais recente).
#
# Precisa, uma vez:
#   1. das ferramentas da Apple:  xcode-select --install
#   2. do CMake:                  brew install cmake   (o Homebrew instala-se em https://brew.sh)
#
# Uso: abre o Terminal nesta pasta e corre  ./compilar.sh
# A primeira vez demora mais (descarrega o JUCE e o NAM).
set -e
cd "$(dirname "$0")"

if ! command -v cmake >/dev/null 2>&1; then
    echo "Falta o CMake. Instala-o com 'brew install cmake' (ver https://brew.sh) ou de https://cmake.org"
    exit 1
fi
if ! xcode-select -p >/dev/null 2>&1; then
    echo "Faltam as ferramentas da Apple. Corre 'xcode-select --install' e volta a tentar."
    exit 1
fi

cmake -B build-mac -DCMAKE_BUILD_TYPE=Release
cmake --build build-mac --config Release -j "$(sysctl -n hw.ncpu)"

ART="build-mac/Bactone_artefacts/Release"
echo
echo "Pronto:"
echo "  Aplicação: $ART/Standalone/Guitar for Idiots.app"
echo "  Plugin AU: $ART/AU/Guitar for Idiots.component"
echo "  VST3:      $ART/VST3/Guitar for Idiots.vst3"
echo "  Testes:    build-mac/BactoneTeste"
echo
echo "Para instalar: ./instalar.sh"
