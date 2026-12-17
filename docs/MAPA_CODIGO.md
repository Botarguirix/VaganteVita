# Mapa del código de Vagante (Ghidra 12.2 + PDB)

Fecha: 17-12-2026. Proyecto Ghidra: `D:\Proyectos\GHIDRA\Vagante`. Lista completa: `work/ghidra/out/functions.tsv` (no se sube).
Script: `tools/ghidra/ExportMap.java` (`analyzeHeadless ... -postScript ExportMap.java <salida> [decomp]`).

## Funciones (30 566)
| Grupo | Funciones | Tamaño x86 | Qué hacer en Vita |
|---|---|---|---|
| CRT / STL de MSVC | 20 340 | 954 KB | Nada: lo da la libstdc++ de VitaSDK |
| **Juego** (586 clases) | 6 697 | 3 788 KB | **Reconstruir en C++** |
| Sin nombre (`FUN_`) | 1 928 | 597 KB | Revisar: casi todo plantillas y CRT en línea |
| boost | 676 | 194 KB | Sustituir (`property_tree`/.ini → lector propio sin excepciones) |
| SFML | 631 | 106 KB | Sustituir por capa propia sobre sceGxm |
| ImGui | 191 | 116 KB | Quitar (solo editores) |
| rapidjson | 49 | 12 KB | Reutilizar la librería (MIT, solo cabeceras) |
| Steam / red | 40 | 8 KB | Quitar |

Del juego se pueden quitar ~327 KB (editores de niveles y armas, cliente/servidor en red). Quedan **~3,9 MB de x86 por reconstruir**.

## Clases más grandes del juego (KB de x86)
Player 258 · funciones globales 246 · Client 117 (quitar) · Level 105 · Projectile 98 · SpellEntity 94 · LevelGenerator 90 ·
ResourceManager 87 · LevelEditor 72 (quitar) · Item 70 · PlayerMenu 69 · BossFinal 62 · Server 58 (quitar) · Weapon 56 · Entity 50 ·
Shrine 46 · Inventory 46 · WeaponEditor 43 (quitar) · Input 41 · GameEngine 38.

## Avisos del análisis
- El PDB se cargó entero (PdbUniversalAnalyzer). Algunas estructuras no se alinearon (streams de `std`, `rapidjson::GenericValue`,
  `GuiFriendBrowser`, `Achievements`): revisar a mano los desplazamientos de esas clases.

## Pseudocódigo (17-12-2026)
`work/ghidra/out/decomp/`: 620 archivos (uno por clase o espacio de nombres), 60 MB, 30 552 funciones, **4 fallos** de decompilación.

## Plan de reconstrucción (camino B)
Todo lo que sale del juego (pseudocódigo, C++ reconstruido) vive en `work/` y es de uso personal: no se publica.
Los datos se leen en la consola desde la copia del usuario (`data.vra`), nunca se incluyen en el repo.
1. **Capa de plataforma** (código propio, publicable): `sf::` mínimo sobre sceGxm (sprites por lotes, `VertexArray`, texto, vistas,
   1-2 `RenderTexture` reutilizadas), audio propio con NEON (< 1 ms/frame), entrada, archivos `data.vra`, temporizador delta.
2. **Núcleo del juego**: `GameEngine`, `ResourceManager`, `Entity`/`Unit`, colisiones (`CollisionSolver`, BVH) → pantalla de título.
3. **Mundo**: `Level`, `LevelGenerator`, `rooms.json` → primer piso navegable. Comparar semillas con el PC (misma generación).
4. **Combate**: `Player`, `Weapon`, `Projectile`, `SpellEntity`, enemigos → primer piso jugable y medición en la Vita.
5. Objetos, inventario, tienda, santuarios, afinidades, jefes (`BossFinal`, `BossWorm`...), resto de actos, guardado.
6. Hilos: lógica (núcleo 0), dibujo/envío GPU (núcleo 1), carga y generación de pisos (núcleo 2), audio (núcleo 3 con CapUnlocker).
