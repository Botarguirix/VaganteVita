#!/bin/bash
# Rehace la vitaGL parcheada de VaganteVita en work/vitagl/ (no se sube al repo: work/ está en .gitignore).
# Uso: C:/msys64/usr/bin/bash -lc "/d/Proyectos/VaganteVita/tools/vitagl/compilar.sh"
# - Baja vitaGL (github.com/Rinnegatamante/vitaGL, LGPL-3.0) en el commit ee07531, la versión instalada en VitaSDK.
# - Aplica vitagl_vagante.patch: compilador de shaders bajo demanda (LAZY_SHADER_COMPILER=1) y marcas de tiempo del
#   arranque (vgl_init_marks / vgl_mem_marks, que gfx.cpp registra).
# - Compila sin logotipo de arranque (NO_SPLASHSCREEN=1). port/CMakeLists.txt la usa si existe libvitaGL.a.
set -e
export VITASDK=${VITASDK:-/c/vitasdk}; export PATH=$VITASDK/bin:$PATH
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; D="$ROOT/work/vitagl"
if [ ! -d "$D/.git" ]; then
  mkdir -p "$D" && cd "$D" && git init -q && git remote add origin https://github.com/Rinnegatamante/vitaGL.git
  git fetch -q --depth 1 origin ee075319f1a3220db2fd12f67ff69591e7db2ccc && git checkout -q FETCH_HEAD
  git apply "$ROOT/tools/vitagl/vitagl_vagante.patch"
fi
cd "$D" && make NO_DEBUG=1 LAZY_SHADER_COMPILER=1 NO_SPLASHSCREEN=1 -j8 >/dev/null && ls -la libvitaGL.a
