#!/usr/bin/env bash
# Partida automática en la Vita .48 (se ejecuta DENTRO de WSL).
# Uso: jugar.sh <etiqueta> <capturas> <segundos_entre_capturas> [manual]
#   Sin "manual": sube ux0:data/vagante/piloto-<etiqueta>.cfg y juega el piloto automático.
#   Con RECORRIDO=<segundos> en el entorno: sube recorrido-<etiqueta>.cfg; cada piso dura esos segundos y luego el
#   jugador se teletransporta a la salida (aparece en la entrada del siguiente), esté donde esté.
#   Con SEMILLA=<número> en el entorno: sube semilla-<etiqueta>.cfg y el mundo es siempre el mismo (mundo fijo).
#   Con ACTO=1 en el entorno: sube acto-<etiqueta>.cfg (a los 5 s carga todo lo del acto 1 y lo mide).
#   Con JEFE=<1 rey goblin, 2 dragón, 3 gusano> en el entorno: sube jefe-<etiqueta>.cfg (el jefe sale en el piso 1).
#   Con CLASE=<0-4> / ARMA=<nombre> en el entorno: suben clase-<etiqueta>.cfg / arma-<etiqueta>.cfg.
#   Con IDENT=1: pociones, pergaminos y un anillo maldito sin identificar; el piloto los prueba.
#   Con MAGIA=1: cada varita y vara contra tres ratas. Con ROBO=1: tienda sin oro; el piloto roba y el tendero se enfada.
#   Con EQUIPO=1: sube equipo-<etiqueta>.cfg (una pieza de cada ranura y pergaminos; el piloto se los pone y los lee).
#   Con TIENDA=1: sube tienda-<etiqueta>.cfg (tienda y cofre junto al jugador en el piso 1, 150 de oro; el piloto compra).
#   Con CAJAS=1 en el entorno: sube cajas-<etiqueta>.cfg (dibuja las formas de golpe y las cajas de los cuerpos).
#   Con SUBIDA=<ms> en el entorno: sube subida-<etiqueta>.cfg (presupuesto de subida a la GPU por frame; 1 por defecto).
#   Con DXT=1 en el entorno: sube dxt-<etiqueta>.cfg (texturas en DXT5 con caché en ux0).
#   Con "manual": el agente pulsa la secuencia PULSAR="..." (ficheros tools/vita_input/tap_*.json) entre capturas.
set -u
TAG="$1"; N="$2"; EVERY="$3"; MODE="${4:-auto}"
A=~/wsl-agent-momodora48.sh
P=/mnt/d/Proyectos/VaganteVita
OUT=$P/work/capturas/partida_$TAG; mkdir -p "$OUT"
D=ux0:data/vagante
V="vagante-$TAG.vpk"
$A fs mkdir "$D" >/dev/null 2>&1
if [ "$MODE" != "manual" ]; then
  printf '1' > /tmp/vg_piloto; $A fs upload --yes /tmp/vg_piloto "$D/piloto-$TAG.cfg" >/dev/null
fi
if [ -n "${RECURSOS:-}" ]; then
  printf '1' > /tmp/vg_recursos; $A fs upload --yes /tmp/vg_recursos "$D/recursos-$TAG.cfg" >/dev/null
fi
if [ -n "${CAJAS:-}" ]; then
  printf '1' > /tmp/vg_cajas; $A fs upload --yes /tmp/vg_cajas "$D/cajas-$TAG.cfg" >/dev/null
fi
if [ -n "${CLASE:-}" ]; then
  printf '%s' "$CLASE" > /tmp/vg_clase; $A fs upload --yes /tmp/vg_clase "$D/clase-$TAG.cfg" >/dev/null
fi
if [ -n "${ARMA:-}" ]; then
  printf '%s' "$ARMA" > /tmp/vg_arma; $A fs upload --yes /tmp/vg_arma "$D/arma-$TAG.cfg" >/dev/null
fi
if [ -n "${IDENT:-}" ]; then printf '1' > /tmp/vg_ident; $A fs upload --yes /tmp/vg_ident "$D/identificar-$TAG.cfg" >/dev/null; fi
if [ -n "${MAGIA:-}" ]; then printf '1' > /tmp/vg_magia; $A fs upload --yes /tmp/vg_magia "$D/magia-$TAG.cfg" >/dev/null; fi
if [ -n "${ROBO:-}" ]; then printf '1' > /tmp/vg_robo; $A fs upload --yes /tmp/vg_robo "$D/robo-$TAG.cfg" >/dev/null; fi
if [ -n "${EQUIPO:-}" ]; then
  printf '1' > /tmp/vg_equipo; $A fs upload --yes /tmp/vg_equipo "$D/equipo-$TAG.cfg" >/dev/null
fi
if [ -n "${TIENDA:-}" ]; then
  printf '1' > /tmp/vg_tienda; $A fs upload --yes /tmp/vg_tienda "$D/tienda-$TAG.cfg" >/dev/null
fi
if [ -n "${JEFE:-}" ]; then
  printf '%s' "$JEFE" > /tmp/vg_jefe; $A fs upload --yes /tmp/vg_jefe "$D/jefe-$TAG.cfg" >/dev/null
fi
if [ -n "${SUBIDA:-}" ]; then
  printf '%s' "$SUBIDA" > /tmp/vg_subida; $A fs upload --yes /tmp/vg_subida "$D/subida-$TAG.cfg" >/dev/null
fi
if [ -n "${ACTO:-}" ]; then
  printf '1' > /tmp/vg_acto; $A fs upload --yes /tmp/vg_acto "$D/acto-$TAG.cfg" >/dev/null
fi
if [ -n "${DXT:-}" ]; then
  printf '1' > /tmp/vg_dxt; $A fs upload --yes /tmp/vg_dxt "$D/dxt-$TAG.cfg" >/dev/null
fi
if [ -n "${SEMILLA:-}" ]; then
  printf '%s' "$SEMILLA" > /tmp/vg_semilla; $A fs upload --yes /tmp/vg_semilla "$D/semilla-$TAG.cfg" >/dev/null
fi
if [ -n "${RECORRIDO:-}" ]; then
  printf '%s' "$RECORRIDO" > /tmp/vg_recorrido; $A fs upload --yes /tmp/vg_recorrido "$D/recorrido-$TAG.cfg" >/dev/null
fi
$A fs upload --yes "$P/build/vagante.vpk" "$D/$V" >/dev/null
$A app install --yes "$D/$V" --timeout 180 | tail -c 120; echo
$A app launch VGNT00001 >/dev/null
sleep 9
SEQ=(${PULSAR:-})
for i in $(seq -w 1 "$N"); do
  if [ "$MODE" = "manual" ] && [ ${#SEQ[@]} -gt 0 ]; then
    b=${SEQ[$(( (10#$i - 1) % ${#SEQ[@]} ))]}
    $A input submit "$P/tools/vita_input/tap_$b.json" >/dev/null
  else
    sleep "$EVERY"
  fi
  $A screen capture --output "$OUT/f$i.png" >/dev/null
done
$A app close VGNT00001 >/dev/null
sleep 3
[ "$MODE" != "manual" ] && $A fs move "$D/piloto-$TAG.cfg" "$D/usado-$TAG.cfg" >/dev/null 2>&1
[ -n "${SEMILLA:-}" ] && $A fs move "$D/semilla-$TAG.cfg" "$D/usado-semilla-$TAG.cfg" >/dev/null 2>&1
[ -n "${RECORRIDO:-}" ] && $A fs move "$D/recorrido-$TAG.cfg" "$D/usado-recorrido-$TAG.cfg" >/dev/null 2>&1
[ -n "${CAJAS:-}" ] && $A fs move "$D/cajas-$TAG.cfg" "$D/usado-cajas-$TAG.cfg" >/dev/null 2>&1
[ -n "${IDENT:-}" ] && $A fs move "$D/identificar-$TAG.cfg" "$D/usado-identificar-$TAG.cfg" >/dev/null 2>&1
[ -n "${MAGIA:-}" ] && $A fs move "$D/magia-$TAG.cfg" "$D/usado-magia-$TAG.cfg" >/dev/null 2>&1
[ -n "${ROBO:-}" ] && $A fs move "$D/robo-$TAG.cfg" "$D/usado-robo-$TAG.cfg" >/dev/null 2>&1
[ -n "${EQUIPO:-}" ] && $A fs move "$D/equipo-$TAG.cfg" "$D/usado-equipo-$TAG.cfg" >/dev/null 2>&1
[ -n "${TIENDA:-}" ] && $A fs move "$D/tienda-$TAG.cfg" "$D/usado-tienda-$TAG.cfg" >/dev/null 2>&1
[ -n "${CLASE:-}" ] && $A fs move "$D/clase-$TAG.cfg" "$D/usado-clase-$TAG.cfg" >/dev/null 2>&1
[ -n "${ARMA:-}" ] && $A fs move "$D/arma-$TAG.cfg" "$D/usado-arma-$TAG.cfg" >/dev/null 2>&1
[ -n "${JEFE:-}" ] && $A fs move "$D/jefe-$TAG.cfg" "$D/usado-jefe-$TAG.cfg" >/dev/null 2>&1
[ -n "${SUBIDA:-}" ] && $A fs move "$D/subida-$TAG.cfg" "$D/usado-subida-$TAG.cfg" >/dev/null 2>&1
[ -n "${ACTO:-}" ] && $A fs move "$D/acto-$TAG.cfg" "$D/usado-acto-$TAG.cfg" >/dev/null 2>&1
[ -n "${DXT:-}" ] && $A fs move "$D/dxt-$TAG.cfg" "$D/usado-dxt-$TAG.cfg" >/dev/null 2>&1
[ -n "${RECURSOS:-}" ] && $A fs move "$D/recursos-$TAG.cfg" "$D/usado-recursos-$TAG.cfg" >/dev/null 2>&1
$A fs move "$D/port.log" "$D/log_$TAG.txt" >/dev/null
$A fs download "$D/log_$TAG.txt" "$OUT/log.txt" >/dev/null
ls "$OUT" | wc -l
