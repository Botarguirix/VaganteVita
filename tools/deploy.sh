#!/usr/bin/env bash
# Despliega VaganteVita en la Vita .48 (se ejecuta DENTRO de WSL).
# Uso: deploy.sh <etiqueta> [segundos_en_marcha] [--datos]   (--datos sube también data.vra de la copia del usuario)
set -u
TAG="$1"; WAIT="${2:-25}"; DATOS="${3:-}"
A=~/wsl-agent-momodora48.sh
P=/mnt/d/Proyectos/VaganteVita
OUT=$P/work/capturas; mkdir -p "$OUT"
D=ux0:data/vagante
N="vagante-$TAG.vpk"
$A fs mkdir "$D" >/dev/null 2>&1
if [ "$DATOS" = "--datos" ]; then
  echo "== subir data.vra";  $A fs upload --yes /mnt/d/SteamLibrary/steamapps/common/vagante/data.vra "$D/data.vra" | tail -c 200; echo
fi
echo "== subir $N";  $A fs upload --yes "$P/build/vagante.vpk" "$D/$N" | tail -c 160; echo
echo "== instalar";  $A app install --yes "$D/$N" --timeout 180 | tail -c 300; echo
echo "== lanzar";    $A app launch VGNT00001 | tail -c 160; echo
sleep "$WAIT"
# Pulsaciones opcionales: TAPS="CROSS CROSS" deploy.sh ...
for b in ${TAPS:-}; do $A input submit "$P/tools/vita_input/tap_$b.json" >/dev/null; sleep 1; done
echo "== captura";   $A screen capture --output "$OUT/shot_$TAG.png" | tail -c 120; echo
echo "== cerrar";    $A app close VGNT00001 | tail -c 120; echo
sleep 3
$A fs move "$D/port.log" "$D/log_$TAG.txt" | tail -c 100; echo
$A fs download "$D/log_$TAG.txt" "$OUT/log_$TAG.txt" | tail -c 140; echo
echo "== log"; cut -c1-220 "$OUT/log_$TAG.txt" | head -40
