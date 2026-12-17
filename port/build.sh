#!/bin/bash
# Compila el VPK. Uso (desde PowerShell o Git Bash): C:/msys64/usr/bin/bash -lc "/d/Proyectos/VaganteVita/port/build.sh"
set -e
export VITASDK=/c/vitasdk; export PATH=$VITASDK/bin:/ucrt64/bin:/usr/bin:$PATH
cd "$(dirname "$0")"
cmake -S . -B ../build -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
ninja -C ../build
ls -la ../build/vagante.vpk
