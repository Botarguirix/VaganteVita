# Roadmap de VaganteVita

Actualizado: 17-12-2026. Bitácora de avances: [AVANCES](AVANCES.md). Fuentes: [VIABILIDAD](VIABILIDAD.md), [MAPA_CODIGO](MAPA_CODIGO.md), [ARRANQUE](ARRANQUE.md), [VERIFICADO](VERIFICADO.md).
Leyenda: ✅ visto en la Vita · 🟡 hecho pero sin verificar, o a medias · ⬜ sin empezar.

**Cómo está:** la capa de plataforma está casi cerrada y el prototipo se juega a 60 fps. La reconstrucción del juego original
(fases 2 a 5) **aún no ha empezado**: el prototipo es código propio con valores provisionales, sirve para probar la plataforma y medir.

## Fase 0 — Viabilidad y mapa del código ✅
- ✅ Informe de viabilidad (14-12).
- ✅ Mapa del código con Ghidra y el PDB: 30 566 funciones, ~3,9 MB de x86 del juego por reconstruir.
- ✅ Pseudocódigo exportado: 620 archivos, 4 funciones sin descompilar.
- ✅ Flujo de arranque del original resumido en `ARRANQUE.md`.

## Fase 1 — Capa de plataforma (código propio, publicable) ✅
- ✅ Lectura e índice de `data.vra` del usuario (índice guardado: 41 ms en vez de 3,75 s).
- ✅ Dibujo con vitaGL tras una fachada `sf::` (Sprite, formas, View 480×272 ×2): 1500 sprites a 60 fps.
- ✅ Texto con la fuente del juego; mando y efectos de sonido; música AAC por hardware (0,08 ms por frame).
- ✅ Registro en un hilo del núcleo 1 (quitó el frame perdido de 33 ms).
- ✅ 038: tirón del primer frame del título resuelto (calentamiento durante la carga).
- ✅ 045: `RenderTexture` verificado con el minimapa (3,9 ms al cambiar de piso).
- ✅ 044: lector de `.ini` propio y `ux0:data/vagante/config/config.ini` (juego, vídeo y mando).
- ✅ 044: pools de vitaGL medidos (VRAM 96 MiB, 75,9 libres con el prototipo; RAM 172 MiB).
- ✅ 045/048: **estrategia de texturas decidida**: todo en RGBA no cabe (98,3 MiB); DXT5 cabe (37 MiB) y se ve igual, pero
  comprimir en la consola cuesta 40 s. → En la fase 2, `ResourceManager` carga por acto en RGBA y, si no cabe, DXT5 desde
  una caché comprimida que se genera una sola vez (como VDX4 en Valdis), no al vuelo en cada arranque.
- ✅ Caché de shaders: funciona (no se compila nada). El arranque (~7 s) se va en `vglInit` (4,1 s, carga de `libshacccg`)
  y en el primer dibujo (1,86 s, escondido). **Pendiente de tu permiso:** bajar el código de vitaGL y recompilarla para que
  arranque el compilador solo si falta un shader (−4 s).

## Prototipo jugable (builds 015–032) 🟡
- ✅ Salas reales del acto 1, caballero, rata, limo y murciélago, ataque, vida, muerte, escaleras.
- ✅ Piloto automático que juega solo y mide.
- ✅ Generador propio a tamaño real (10×8 salas).
- ✅ 031: piso siguiente generado en el núcleo 1; cambio de piso 4,6 ms en el hilo principal (antes 25–85 ms), 59,9 fps, frame máx. 16,9 ms.
- ✅ 032: piso 1 a tamaño real, piloto sin bucle, 5 cambios de piso de 3,6–4,9 ms.
- ✅ 034: tirones de ~84 ms resueltos (atlas de la fuente precargado); 0 frames lentos en 3 min.
- ✅ 035: marcas del editor ocultas ("W" = agua; "S" solo aparece en las salas de entrada) y agua dibujada de forma provisional.
- ⬜ Física del agua y tienda (vendrán con `generateWater` y `Shop` del original); el piloto replanifica en cada frame cuando no hay camino.

## Fase 2 — Núcleo del juego (reconstruir desde el pseudocódigo) ⬜
1. 🟡 **Recuperar del PDB las estructuras de las clases**: hecho el lector (13 161 clases) y el ensamblador anotado; primeros valores en [VALORES_ORIGINALES](VALORES_ORIGINALES.md). Ya están los atributos de las 5 clases y la vida y el daño de rata (0: fauna), limo y murciélago, aplicados al prototipo, igual que la aceleración, el rozamiento y las escaleras (build 041). Falta saber qué activa el ×0,7 del salto y cómo se corta el salto al soltar el botón.
2. `ResourceManager`: carga de texturas y sonidos de `data.vra` en el núcleo 2; medir tiempo, RAM y VRAM reales.
3. `GameEngine`, `Entity`/`Unit`, `CollisionSolver` y la BVH.
4. `Config` e `Input` sobre el lector de `.ini`.
5. `Client` sin red, Steam ni ImGui → **título y `MainMenu` originales**.

## Fase 3 — Mundo ⬜
- `Level` y el `LevelGenerator` original en lugar del generador propio.
- Comparar semillas con el PC (misma semilla, mismo piso).
- Hito: primer piso original recorrible.

## Fase 4 — Combate ⬜
- `Player` (258 KB), `Weapon`, `Projectile`, `SpellEntity`, enemigos del acto 1 con valores reales.
- Hito: **primer piso jugable y fiel**, medido en la .48.

## Fase 5 — Contenido ⬜
- Objetos, inventario, `PlayerMenu`, tienda, santuarios, afinidades.
- Jefes (`BossFinal`, `BossWorm`…), resto de actos, guardado.

## Fase 6 — Rendimiento e hilos ⬜
- Núcleos: lógica 0, dibujo 1, carga y generación 2, audio 3.
- Medir los pisos más cargados (enemigos, proyectiles, partículas).
- Recortes previstos: partículas, posproceso, minimapa a medio ritmo; último recurso, lógica a 60 y dibujo a 30.

## Fase 7 — Publicación ⬜
- **Decisión pendiente:** solo versión personal, o publicar la capa de plataforma + un convertidor en el PC del jugador. El código reconstruido no se reparte.
- LiveArea, menú de MODS, repositorio sin datos del juego.

## Herramientas de prueba (en la consola)
- `piloto-*.cfg`: piloto automático. `recorrido-*.cfg`: teletransporte a la salida cada N segundos (Select a mano). `semilla-*.cfg`: mundo fijo.
  Desde el PC: `RECORRIDO=n SEMILLA=n tools/jugar.sh <etiqueta> <capturas> <segundos>`.

## Próximos pasos
1. Cerrar la fase 2.1: corte del salto al soltar el botón y caída máxima del jugador.
2. (Opcional) vitaGL con el compilador de shaders bajo demanda: arranque −4 s.
3. Empezar `ResourceManager` (carga por acto, caché DXT5) y medir la carga completa en la Vita.
