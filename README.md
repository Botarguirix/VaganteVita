# Vagante PSVITA

**ULTRA IA VIBECODED!**

[Español](#español) · [English](#english)

## Español

Port nativo en desarrollo de *Vagante* (Nuke Nine) a PS Vita. No es un emulador: el juego se está reconstruyendo en C++ sobre una
capa propia de plataforma (vitaGL, audio por hardware, mando) y **todos los datos se leen de la copia legal del usuario**
(`data.vra` de Steam). Este repositorio no contiene nada del juego.

**Versión 0.0.38 (prototipo) · Title ID `VGNT00001` · Estado: capa de plataforma terminada, prototipo jugable a 60 fps,
empezando la reconstrucción del juego original (fase 2).** Todavía **no es jugable** como Vagante.

### Estado (verificado en una PS Vita PCH-1001 a 333 MHz de CPU, sin overclock)
| Parte | Estado |
|---|---|
| Lectura de `data.vra` del usuario (índice guardado: 41 ms) | ✅ |
| Dibujo con vitaGL tras una fachada `sf::` (sprites por lotes, texto TTF, vistas 480×272 ×2) | ✅ |
| Música AAC por hardware (0,08 ms de CPU por frame) y efectos | ✅ |
| Prototipo: salas reales del acto 1, caballero, rata, limo y murciélago, piloto automático para pruebas | ✅ 59,9 fps, frame máx. 16,9 ms |
| Piso siguiente generado en el núcleo 1 (cambio de piso 4,6 ms) | ✅ |
| Sin tirones: atlas de la fuente y shaders precalentados | ✅ |
| Estructuras de clases recuperadas del PDB (13 161 clases) y primeros valores originales | 🟡 |
| `ResourceManager`, `Level`, `LevelGenerator`, `Player`, enemigos, objetos, jefes… del original | ⬜ |

Plan completo: [docs/ROADMAP.md](docs/ROADMAP.md) · Lo visto en la consola: [docs/VERIFICADO.md](docs/VERIFICADO.md).

### 🤖 Proyecto 100 % "vibecoded"
El código, las herramientas y los documentos los escribe una IA (Claude) dirigida por el autor del repositorio, que prueba
cada build en su consola. Solo se marca algo como hecho si se vio funcionando en la Vita.

### ⚠️ Aviso legal
Proyecto de aficionado sin relación con Nuke Nine. Necesitas tu propia copia legal de Vagante. No se distribuyen archivos,
arte, sonido, código descompilado ni nada derivado del juego. El código reconstruido a partir del juego se queda en local
(`work/`, ignorado).

### Versión de Steam necesaria
Steam App ID 323220, build 7394542 (ejecutable del 20-09-2021). Hashes en [docs/VIABILIDAD.md](docs/VIABILIDAD.md).

### Requisitos
PS Vita con HENkaku/Enso, VitaShell, `libshacccg.suprx` y el plugin CapUnlocker (audio en el núcleo 3). Relojes de serie;
subirlos es decisión del usuario (más calor y desgaste).

### Probar el prototipo
1. Compilar (abajo) e instalar `build/vagante.vpk`.
2. Copiar `data.vra` de la carpeta de Steam a `ux0:data/vagante/data.vra`. El primer arranque lo descomprime (~1 min).
3. Música: `tools/musica/convertir_musica.py` la convierte a AAC en el PC desde tu copia y se copia a `ux0:data/vagante/music/`.

Controles del prototipo: stick/cruceta mover, ✕ saltar (abajo + ✕ baja de plataformas), □ atacar, START piso nuevo,
SELECT + START salir.

### Compilar
```bash
C:/msys64/usr/bin/bash -lc "/d/Proyectos/VaganteVita/port/build.sh"
```
Requiere VitaSDK con vitaGL. Salida: `build/vagante.vpk`.

### Herramientas
| Ruta | Qué hace |
|---|---|
| `port/` | Código propio del port: capa de plataforma (`gfx`, `audio`, `vra`, `log`, fachada `sf::`) y prototipo (`game/`) |
| `tools/pdb/pdb_types.py` | Lector propio de tipos del PDB: campos y desplazamientos de cualquier clase |
| `tools/pdb/anotar_asm.py` | Pone nombre de campo y valor a cada escritura del ensamblador exportado |
| `tools/ghidra/ExportMap.java`, `ExportAsm.java` | Scripts de Ghidra headless: mapa de funciones, pseudocódigo y ensamblador |
| `tools/vra/vra_list.py` | Lista o extrae `data.vra` (solo en local) |
| `tools/jugar.sh`, `tools/deploy.sh` | Partidas de prueba en la consola con vita-agent (piloto automático o pulsaciones) |

### Créditos
Vagante © Nuke Nine. VitaSDK, vitaGL (Rinnegatamante), stb_vorbis y stb_truetype (Sean Barrett), libpng, zlib.
Análisis local con Ghidra (NSA).

### Documentación
[ROADMAP](docs/ROADMAP.md) · [VERIFICADO](docs/VERIFICADO.md) · [VIABILIDAD](docs/VIABILIDAD.md) ·
[MAPA_CODIGO](docs/MAPA_CODIGO.md) · [ARRANQUE](docs/ARRANQUE.md) · [VALORES_ORIGINALES](docs/VALORES_ORIGINALES.md)

## English

Work-in-progress native PS Vita port of *Vagante* (Nuke Nine). Not an emulator: the game is being rebuilt in C++ on top of
an own platform layer (vitaGL, hardware audio, controls), and **all game data is read from the user's legal copy**
(`data.vra` from Steam). This repository contains nothing from the game.

**Version 0.0.38 (prototype) · Title ID `VGNT00001` · Status: platform layer done, 60 fps playable prototype, starting the
rebuild of the original game (phase 2).** It is **not yet playable** as Vagante.

- Verified on hardware (PCH-1001, 333 MHz CPU): data.vra reading, vitaGL batching, TTF text, hardware AAC music, a prototype
  with real act-1 rooms and enemies at 59.9 fps, next floor generated on core 1, no hitches.
- In progress: class layouts recovered from the PDB (13,161 classes) and first original values.
- Requirements: HENkaku/Enso, VitaShell, `libshacccg.suprx`, CapUnlocker. Your own legal Steam copy (App 323220, build 7394542).
- Build: VitaSDK + vitaGL, `port/build.sh` → `build/vagante.vpk`. Copy `data.vra` to `ux0:data/vagante/`.
- 100% AI-written ("vibecoded") under the owner's direction; only what was seen working on a Vita is marked as done.
- Fan project, not affiliated with Nuke Nine. No game files or derived code are distributed.

Docs: [ROADMAP](docs/ROADMAP.md) · [VERIFICADO](docs/VERIFICADO.md) (Spanish).
