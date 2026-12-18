# Avances de VaganteVita (bitácora)

Se añade una entrada cada vez que hay un avance, y siempre antes de compactar la sesión. Lo más nuevo, arriba.
Detalle de cada prueba en [VERIFICADO](VERIFICADO.md); plan en [ROADMAP](ROADMAP.md); cifras del original en
[VALORES_ORIGINALES](VALORES_ORIGINALES.md).

## 17-12-2026 — Fase 1: cierre de la capa de plataforma (en curso)
- **Lector de `.ini` propio** (`port/src/ini.h/.cpp`): secciones, comentarios, booleanos sí/no, coma decimal. Primera vez crea
  `ux0:data/vagante/config/config.ini` con `[juego]` piloto/semilla/recorrido, `[video]` minimapa/dxt, `[mando]` saltar/atacar.
  **Visto en la .48 (044):** se creó y se leyeron 7 valores. Los `-*.cfg` de prueba siguen mandando sobre él.
- **Pools de vitaGL medidos** (`gfx::logPools`): VRAM 96 MiB (75,9 libres con el prototipo), RAM 172 MiB (135,5 libres),
  PHYCONT 26 MiB, CDLG 0. Se registran al cargar, cada minuto y al salir.
- **`RenderTexture` verificado:** minimapa del piso (100×64, un píxel por tesela) en la esquina superior derecha, con el
  jugador y la salida. Primera versión (6400 quads) costaba 13–16 ms al cambiar de piso → frames de 26 ms; rehecho como
  imagen de 100×64 + un sprite al `RenderTexture` (build 045, por probar).
- **Texturas:** todas las imágenes de `data.vra` en RGBA **no caben**: entraron 1754 de 2393 (79,8 MiB) antes de dejar 4 MiB
  de VRAM. Hay opción DXT5 (`[video] dxt = 1`, vitaGL comprime al vuelo). Falta medir la pasada DXT5: vitaGL libera la VRAM
  frames después de borrar (corregido en la 045).
- **Arranque:** `vglInitExtended` tarda **4122 ms** porque arranca el compilador de shaders (`libshacccg`), aunque los shaders de
  función fija se leen de la caché `ux0:data/shader_cache/v31`. El primer dibujo con textura sigue tardando ~900 ms: la 045
  lo mide por pasos.

## 17-12-2026 — Recorrido por teletransporte y mundo fijo (builds 042–043)
- Entrada y salida del piso = salas marcadas 256 (entrada) y 512 (salida) en rooms.json, como `LevelGenerator::addStartAndGoal`.
- `recorrido-*.cfg` / `RECORRIDO=n`: a la salida cada n segundos; Select a mano (Select + abajo, a la entrada).
- `semilla-*.cfg` / `SEMILLA=n`: mundo fijo (el original siembra con `GameEngine::levelSeed`). Semilla 777 dos veces = mismos 6 pisos.
- Regla común en `_VitaComun`: usar siempre Ghidra/PDB sobre la copia del usuario.

## 17-12-2026 — Fase 2.1: valores originales (builds 039–041)
- Atributos de las 5 clases (STR, DEX, VIT, SPD, STA, INT, LUK); caballero 100 de vida, velocidad 1,5, daño 3.
- Rata 5 de vida y 0 de daño (fauna), limo 9 y 3–5, murciélago 5 y 1–6.
- Movimiento leído a mano: aceleración 0,6 suelo / 0,2 girando / 0,25 aire; rozamiento ×0,8 suelo / ×0,9 aire; escaleras 0,8.
- El piloto salta para agarrarse a escaleras altas.

## 17-12-2026 — Repositorio y herramientas
- GitHub `Botarguirix/VaganteVita` con el proyecto actual (README bilingüe); del intento anterior solo la referencia útil.
- Lector propio del PDB (`tools/pdb/pdb_types.py`: estructuras, `--buscar`, `--enum`), anotador de ensamblador y `ExportAsm.java`.

## Antes (builds 015–038)
- Prototipo jugable a 60 fps; piso siguiente en el núcleo 1 (cambio de piso ~5 ms); tirones de 84 ms y del título resueltos.
