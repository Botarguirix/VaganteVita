# Vagante en PS Vita — informe de viabilidad

Fecha: 14-12-2026. Hecho solo en el PC, leyendo la copia del usuario (sin ejecutar el juego ni tocar la Vita).
Método: [_VitaComun/conocimiento/01](../../_VitaComun/conocimiento/01_ARRANQUE_DE_PROYECTO.md) y la experiencia de Rivals of Aether (traducción de un `.exe` x86).
Leyenda: ✅ medido · ⚠️ estimación.

## Veredicto
**Viable, con riesgo medio. 60 fps: probable en una partida de 1 jugador, no garantizado.** Es el mejor candidato «nativo» visto hasta ahora:
mismo camino que Rivals (traducir el `.exe` a ARM), pero con **12 veces menos código**, **símbolos completos (PDB)** y sin la máquina virtual de GameMaker.

## 1. Copia del juego ✅
| Dato | Valor |
|---|---|
| Steam App ID / build | 323220 / 7394542 (ejecutable compilado el 20-09-2021) |
| Ruta | `D:\SteamLibrary\steamapps\common\vagante` (169 MB) |
| `vagante.exe` | 8,3 MB, PE32 (x86 de 32 bits), MSVC 2019 (linker 14.28) · SHA-256 `9af1d8cc204aca2be94f597af21ced50d77d09c1ff8f998def5f2920c3c4624c` |
| `vagante.pdb` | **65 MB de símbolos de depuración** · SHA-256 `e738e83884808d674a993f6df9c18a644f4484df95c89a8509faaf494de95efb` |
| `data.vra` | 100 MB: un único flujo zlib → 125 MB · SHA-256 `3ff6d1a4d17ff3c0f7865d328c916887dc0f9030cd60fdcfdcd7e455f7b9958f` |

## 2. Motor ✅
- **Motor propio en C++** («projectrogue»), 237 archivos `.cpp` propios (enemigos, jefes, afinidades, niveles, GUI, red), sobre:
  - **SFML** enlazada de forma estática (ventana, sprites, `RenderTexture`, `VertexArray`, shaders) → **OpenGL** (`OPENGL32.dll`).
  - **OpenAL** (`openal32.dll`) para el sonido; OGG para música (21) y WAV para efectos (220).
  - boost (`property_tree` para los `.ini`), Dear ImGui (editores de niveles y armas), Concurrency Runtime de MSVC (hilos), Steamworks (logros, lobbies, red), DirectInput/XInput.
- Física propia: `CollisionSolver`, `BoundingVolumeHierarchy`, `ConvexBody`. Generación procedural (`LevelGenerator`, `rooms.json`).
- **Un solo shader**: `postprocessing.frag`, una corrección de gamma (con `gamma=1` no hace nada). Sin iluminación por shader.
- El propio juego ya trae interruptores útiles en `config/*.ini`: `particlesEnabled`, `postProcessingEnabled`, `useVertexArrays`, `viewZoom`.

### Código ✅
| Medida | Vagante | Rivals (referencia) |
|---|---|---|
| `.text` | 6,0 MB | 83,7 MiB |
| Instrucciones x86 | **1,85 millones** | 22,3 millones |
| Coma flotante | SSE escalar (`movss/mulss/addss`, ~145 000); x87 casi nulo (2370) | SSE2 + `fstp` |
| Métodos con nombre en el PDB | 5201 en 293 clases (257 de SFML, 118 de ImGui) | sin nombres salvo `gml_*` |
| `lock` (atómicas, `shared_ptr`) | 14 847 | — |

## 3. Datos ✅
- 2395 PNG (arte de píxeles), ninguno mayor de 1024×1024; **24,6 Mpx → 98 MB en RGBA si se cargara todo**. Hay que cargar por zona
  o comprimir (paleta de 8 bits o DXT) para quedar bajo los ~112 MiB de VRAM. ⚠️ No se midió cuánto usa un nivel.
- Audio pequeño (WAV + OGG): sin problema.
- Resolución: el juego dibuja una vista de ~480×270 escalada (con `viewZoom`). **En la Vita, 960×544 con zoom 2 da 480×272: la misma vista que el PC a 1080p**, píxel perfecto.

## 4. Caminos
| Camino | Trabajo | Riesgo | Comentario |
|---|---|---|---|
| **A. Traducir el `.exe` x86 → C → ARM** (herramienta de Rivals: `x86c.py`) y sustituir SFML, OpenAL, Steam y Win32 por código propio de Vita | Medio | Medio | **Recomendado.** Con el PDB se sabe qué función es cada una: las 257 de SFML se cambian por versiones nativas sobre vitaGL (como el runtime de Rivals). Estimación ⚠️: ~2,2 MB x86 → ~7–8 MB ARM (×1,2 como en Rivals) |
| B. Decompilar con el PDB (Ghidra) y reconstruir C++ a mano | Muy alto | Alto | 237 archivos; mucho más lento que A |
| C. Reimplementación limpia (como ftl-psp) | Enorme | Bajo legal, alto de tiempo | No existe un proyecto así para Vagante |

Publicación (ver [16](../../_VitaComun/conocimiento/16_CONVERTIDOR_EN_PC.md)): el código traducido deriva del juego, así que **no se puede repartir**.
Lo público sería el runtime + un convertidor que traduzca y compile en el PC del jugador (necesitaría VitaSDK) o solo una versión personal. Decidirlo al empezar.

## 5. ¿60 fps?
**Por qué es probable (⚠️):**
- La lógica es C++ compilado, no GML con valores variantes como Rivals; aun así Rivals llegó a 57,5 img/s en 1 contra 1 a 444 MHz con código traducido.
- La GPU dibuja una vista de 480×272 con sprites de píxeles, sin luces ni shaders reales: muy por debajo de lo que ya va a 60 en Valdis.
- Partida normal en la Vita: **1 jugador** (la Vita tiene un solo mando; el online se quita). El cooperativo local solo tendría sentido en PS TV.

**Riesgos que pueden impedirlo:**
1. Pisos avanzados con muchos enemigos, proyectiles y partículas (CPU).
2. Coste de las 14 847 operaciones atómicas y de `std::map`/`shared_ptr` traducidos.
3. `RenderTexture` (minimapa, transiciones): cambios de render target son caros en vitaGL (lección de Momodora: tope y reutilización).
4. Hilos del Concurrency Runtime: hay que emularlos o volverlos síncronos.
5. Excepciones C++ (boost las lanza al leer `.ini`): el traductor de Rivals aún no las soporta → sustituir esas funciones.

**Recortes y atajos permitidos (regla del usuario) que ya se ven posibles:**
| Recorte | Cómo | Efecto esperado |
|---|---|---|
| Partículas | `particlesEnabled=false` (el juego ya lo tiene) o tope por frame | CPU y GPU |
| Posproceso | `postProcessingEnabled=false` o `gamma=1` → se ahorra un pase de pantalla completa | GPU, ~1 render target menos |
| Texto de combate, tooltips | Opciones existentes (`cumulativeCombatText`, `enableInGameTooltips`) | CPU/GPU leves |
| Editor, ImGui, red, Steam | Quitar del todo | Menos código y memoria |
| Minimapa | Redibujar a medio ritmo | GPU |
| Lógica | Funciones calientes reescritas a mano (colisiones, BVH) con el PDB como guía, como los «atajos nativos» de Momodora | CPU |
| Lógica a 60 y dibujo a 30 | Último recurso, solo si la lógica sigue a 60 | — |

## 6. Primeros hitos propuestos
1. **Mapa del código con el PDB**: lista de funciones por clase, cuáles son SFML/OpenAL/Win32/Steam (a sustituir) y cuáles del juego (a traducir).
2. Medir el original en el PC: ms por frame de lógica y dibujo en un piso avanzado (cuánto margen hay).
3. Traducir todo el `.exe` con `x86c.py` y compilarlo para la Vita (tamaño ARM real).
4. Runtime mínimo: SFML sobre vitaGL, archivos desde `data.vra`, entrada, sin sonido → **pantalla de título en la Vita**.
5. Primer piso jugable y medición de fps; después audio, recortes y menú MODS.

## Qué falta saber (no medido)
- Frame time del original y número de entidades en los pisos más cargados.
- VRAM real por nivel.
- Si el juego usa excepciones C++ o RTTI en partes calientes.
- Cuánto tarda la generación procedural de un piso en la Vita (pantallas de carga).

## Anexo (14-12-2026): repositorio existente Botarguirix/Vagante2Vita
- Ruta elegida allí (10-10-2026): **reconstruir a mano** el C++ desde el pseudocódigo de Ghidra (30 568 funciones decompiladas) + PDB; la traducción x86 se descartó «sin prototipo».
- Estado (último commit 20-10-2026, VPK 02.03): intro + ACT_ONE (3 pisos) con generación reconstruida, enemigos, jefes **provisionales**, melee y arco; ~237 KB de C en `vita/src`, 49 pruebas, 60+ herramientas Python.
- **Dibuja por software**: compone en RAM a 640×360 y copia al framebuffer (`sceDisplaySetFrameBuf`), sin GPU. Medido en Vita: 9,8 fps (006) → ~58–59 fps solo caminando por la intro (015–016). Desde entonces **sin medición en hardware**; Vita3K falla al arrancar.
- Sin paridad exacta: faltan los demás actos, la mayoría de jefes, objetos, afinidades, tienda…
- Desde entonces existe el traductor x86 de Rivals: cambia la conclusión de «traducir no es viable».
