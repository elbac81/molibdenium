#!/bin/bash
# Prepara a bancada do Overdrive (Linux): compila a bancada_od contra o build/linux (ver o CLAUDE.md,
# «Testes em Linux») e gera a guitarra sintética dos testes. Precisa de: ngspice, python3 com numpy,
# scipy e numba (pip install numpy scipy numba; apt-get install ngspice).
set -e
cd "$(dirname "$0")"
B=$(cd ../../../build/linux 2>/dev/null && pwd) || { echo "Falta o build/linux: compilar primeiro o BactoneTeste."; exit 1; }
DEF=$(grep -A6 'Testes/Teste.cpp.o:' "$B/build.ninja" | sed -n 's/^  DEFINES = //p')
INC=$(grep -A6 'Testes/Teste.cpp.o:' "$B/build.ninja" | sed -n 's/^  INCLUDES = //p')
eval "g++ -O2 -std=gnu++20 -fPIE -flto -w $DEF $INC -I../../../Source -c bancada_od.cpp -o bancada_od.o"
g++ -O2 -flto=4 -w bancada_od.o "$B/Bactone_artefacts/Release/libTonedraw_SharedCode.a" -lfontconfig -lfreetype -lasound \
    -lrt -ldl -lpthread "$B/libnam_core.a" "$B/libTonedrawLetras.a" "$B/libTonedrawPedais.a" -o bancada_od
(ulimit -s 16384; "$B/BactoneTeste" --sintetica sintetica.wav)
python3 - <<'PY'
import numpy as np, scipy.io.wavfile as w
sr, y = w.read('sintetica.wav')
y = y.astype(np.float64) / (2**31 if y.dtype == np.int32 else 32768.0 if y.dtype == np.int16 else 1.0)
np.save('sintetica.npy', y if y.ndim == 1 else y[:, 0])
print('guitarra sintética:', len(y)/sr, 's a', sr, 'Hz')
PY
echo "Pronto: python3 compara.py | partes.py | ruido.py | curvas.py"
