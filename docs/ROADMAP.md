# Roadmap de VaganteVita

Actualizado: 18-12-2026. Bitácora de avances: [AVANCES](AVANCES.md). Fuentes: [VIABILIDAD](VIABILIDAD.md), [MAPA_CODIGO](MAPA_CODIGO.md), [ARRANQUE](ARRANQUE.md), [VERIFICADO](VERIFICADO.md).
Leyenda: ✅ visto en la Vita · 🟡 hecho pero sin verificar, o a medias · ⬜ sin empezar.

**Cómo está:** la capa de plataforma está cerrada y el motor propio (hito 3) ya tiene combate, monstruos, jefes del acto
1, todas las armas, cinco clases, objetos, mochila, tienda, equipo, pergaminos, varitas con sus efectos, maná y el
tendero que se enfada, identificar y objetos malditos, a 60 fps en la .48. Casi todos los
valores son provisionales hasta compararlos con el PC (hito 4).

## Hitos
| Hito | Qué es | Estado |
|---|---|---|
| 1 | Valores del original (PDB y cifras sueltas) | ✅ |
| 2 | `ResourceManager`: acto 1 entero en 2,74 s, caché DXT5, 0 cortes de audio | ✅ |
| 3 | Motor propio sobre tus datos: combate, monstruos, jefes, armas, clases, objetos, equipo, magia | ✅ (provisional) |
| 4 | **Primer piso jugable y fiel**: lo provisional comparado con el PC y corregido ([COMPARAR](COMPARAR.md)) | 🟡 lista hecha |
| 5 | **Acto 1 completo**: trampas de `rooms.json`, santuarios, agua, tendero, jefe al final del acto | ⬜ |
| 6 | Menús y partida: título y `MainMenu` originales, `Config`/`Input`, `PlayerMenu`, guardado | ⬜ |
| 7 | Actos 2–4, ramas y sus jefes; afinidades | ⬜ |
| 8 | Rendimiento: bajar relojes y afinar con el juego al 100 % | ⬜ |
| 9 | Publicación: LiveArea, repositorio sin datos del juego, decisión sobre qué se reparte | ⬜ |

Dentro del hito 3 (pasos de [MOTOR](MOTOR.md)): ✅ 1 combate · ✅ 2 monstruos por tabla · ✅ 3 colores y monstruos nuevos ·
✅ 4 lista de entidades · ✅ 5 jefes del acto 1 · ✅ 6 armas y clases · ✅ 7 objetos, mochila y tienda · ✅ 8 equipo y
pergaminos · ✅ 9 efectos de cada varita y maná · ✅ 10 el tendero que se enfada, maldiciones e identificar.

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
- ✅ Caché de shaders: funciona (no se compila nada).
- ✅ 049–055: **arranque de 7,1 s a 2,7 s** hasta la música del título: vitaGL propia (`tools/vitagl/compilar.sh`), pool RAM
  de 64 MiB (`[video] ram_vitagl`), sin PHYCONT, y calentamiento + música antes de lanzar la carga del núcleo 1.

## Prototipo jugable (builds 015–032) 🟡
- ✅ Salas reales del acto 1, caballero, rata, limo y murciélago, ataque, vida, muerte, escaleras.
- ✅ Piloto automático que juega solo y mide.
- ✅ Generador propio a tamaño real (10×8 salas).
- ✅ 031: piso siguiente generado en el núcleo 1; cambio de piso 4,6 ms en el hilo principal (antes 25–85 ms), 59,9 fps, frame máx. 16,9 ms.
- ✅ 032: piso 1 a tamaño real, piloto sin bucle, 5 cambios de piso de 3,6–4,9 ms.
- ✅ 034: tirones de ~84 ms resueltos (atlas de la fuente precargado); 0 frames lentos en 3 min.
- ✅ 035: marcas del editor ocultas ("W" = agua; "S" solo aparece en las salas de entrada) y agua dibujada de forma provisional.
- ⬜ Física del agua y tienda (vendrán con `generateWater` y `Shop` del original); el piloto replanifica en cada frame cuando no hay camino.

## Fase 2 — Núcleo del juego (código propio sobre los datos del usuario) 🟡
1. ✅ **Valores del original** (PDB y cifras sueltas): atributos de clase, vida y daño de rata/limo/murciélago, aceleración,
   rozamiento, escaleras y salto. Lo que faltaba (corte del salto al soltar, caída máxima) queda con diseño propio.
2. ✅ **`ResourceManager`** (060): imágenes de `data.vra` en segundo plano en el núcleo 2, subida a la GPU de ~1 ms por
   frame y por franjas; 621 imágenes en 3 s jugando, frame máx. 19,4 ms, 0 cortes.
   ✅ 061–066: sonidos `.wav` y **caché DXT5 propia por grupo** en ux0 (1,8 s y 10 MiB de VRAM en vez de 3,7 s y 25 MiB).
   ✅ 067–069: **el prototipo carga con él** (texturas y sonidos enlazados sin copiar; listo 1,0 s después de empezar con la
   caché DXT5; música del título a los 2,36 s; sonidos verificados en el mezclador).
   ✅ 070–072: **acto 1 completo** (2153 recursos): 5,4 s desde la caché DXT5, 52,6 MiB de VRAM libres, 60 fps, y el
   pool RAM de 64 MiB basta.
   ✅ 073–079: liberar por partes (frame máx. 17,6 ms en vez de 62) y 0 cortes de audio (la música se ceba antes de sonar).
   ✅ 080–087: caché de sonidos sin pérdida, subida de 3 ms por frame y relojes al máximo: **acto 1 entero en 2,74 s**.
3. 🟡 **Motor propio** ([MOTOR](MOTOR.md)): no se traduce el código descompilado; usa tus datos en tiempo de ejecución
   (`rooms.json`, `attacks.json`, `palettes.json`) y las cifras documentadas.
   ✅ 088–089: combate desde `attacks.json` (el golpe del caballero con la espada: postura, sprite, formas de golpe y daño).
   ✅ 090–093: monstruos por tabla (`kMonsters`) y el goblin ataca con `goblin-stab` por el mismo camino.
   ✅ 094–097: colores desde `palettes.json` (preparados en el núcleo 1) y acechador, bombardero y mimo (provisionales).
   ✅ 098–102: **jugador, monstruos y proyectiles en una sola lista de entidades** (base común `Actor`: cuerpo, vida,
   bando y golpe) con un solo bucle de golpes entre bandos; **jefes del acto 1** (rey goblin, dragón, gusano), con
   proyectiles, cada tercer piso junto a la salida, que queda cerrada hasta derrotarlos (todo provisional).
   ✅ 103–110: **todas las armas de `attacks.json`** (tipo por `TypeFlags` del PDB → guion: tajo, estocada, golpe pesado,
   arco y ballesta tensando mientras se mantiene el botón, cuerpo a cuerpo; varitas y varas lanzan un hechizo) y **5
   clases** con sus atributos y sprites (caballero, pícaro, mago, desposeído, maestro de bestias). Flechas y hechizos
   son proyectiles del jugador en la misma lista. Clase en el título (izquierda/derecha); L/R cambian de arma.
   Siguiente: comparar los jefes y las armas con el PC; ver el mimo despierto y los colores del limo y el murciélago.
4. `Config` e `Input` sobre el lector de `.ini`.
5. `Client` sin red, Steam ni ImGui → **título y `MainMenu` originales**.

## Fase 3 — Mundo ⬜ (motor propio, sin traducir el original)
- Generador propio de pisos sobre `rooms.json` (ya en marcha desde la fase 1) afinado hasta parecerse al original:
  tamaños, salas por acto, salida, tiendas, santuarios y trampas.
- Comparar a ojo con el PC (estructura de los pisos, densidad de monstruos); la misma semilla no dará el mismo piso.
- Hito: primer piso recorrible con el aspecto y el ritmo del original.

## Fase 4 — Combate ⬜ (motor propio)
- ✅ Armas, proyectiles y hechizos desde `attacks.json` (103–110; hechizos provisionales). ✅ Jugador, monstruos y
  proyectiles en una sola lista (098). Falta: efectos de cada varita (hielo, rayo, veneno, curar, cavar, teletransporte).
- Monstruos del acto 1 con sus valores medidos y sus variantes de color (`palettes.json`).
- Hito: **primer piso jugable y fiel**, medido en la .48 y comparado con el PC.

## Fase 5 — Contenido 🟡
- 🟡 (111–129) **Objetos, mochila y tienda**, provisionales: cofres en los sitios de `rooms.json`, oro de monstruos y
  cofres, pociones (curar, vitalidad, fuerza) y armas; mochila de 8 casillas (triángulo); tienda con tendero y tres
  pedestales con precio en la entrada del piso de antes del jefe.
- 🟡 (130–134) **Equipo y pergaminos**: 7 ranuras (`Inventory::EquipmentSlots`: casco, amuleto, armadura, guantes, dos
  anillos, botas), 96 piezas de `items-armor.png` con defensa y atributos (`ItemAttribute`), defensa que reduce el daño;
  8 pergaminos (revelar, encantar, teletransporte, caos, salto; recargar, quitar maldición e identificar aún sin efecto).
  Falta: identificar pociones y pergaminos, objetos malditos, `PlayerMenu`.
- 🟡 (135–142) **Varitas, maná y tendero**: cada varita con su efecto (fuego quema, hielo congela, rayo salta a otro
  monstruo, veneno, curar, cavar, salto, caos; la rota no hace nada), cargas (`Weapon::wandCharges`) que el pergamino
  de recargar repone; las varas gastan maná, que se recupera solo. Robar (abajo dos veces sin oro) o golpear al tendero
  lo enfada: persigue, dispara perdigones y suelta oro; lo que queda en los pedestales pasa a ser gratis.
- 🟡 (143–144) **Identificar y malditos**: colores de pociones y pergaminos barajados en cada partida
  (`ItemGenerator::potionProperties`, `scrollProperties`, `identified`); 10 pociones (curar, veneno, magia, cinco que
  suben un atributo y dos que lo bajan); beber o leer da a conocer el tipo; el equipo del botín llega sin identificar
  («casco ?») y a veces maldito (`Item::cursed`): resta, y no se puede quitar hasta leer quitar maldición.
- Santuarios, afinidades.
- Jefes del resto de actos (🟡 los del acto 1, provisionales, 098–102), resto de actos, guardado.

## Fase 6 — Rendimiento e hilos ⬜
- **Orden decidido (18-12-2026):** relojes al máximo (444/222/222/166) mientras se completa el juego. Primero, que la
  lógica concuerde y el juego esté al 100 %; después se afina y se bajan los relojes poco a poco.
- Núcleos: lógica 0, dibujo 1, carga y generación 2, audio 3.
- Medir los pisos más cargados (enemigos, proyectiles, partículas).
- Recortes previstos: partículas, posproceso, minimapa a medio ritmo; último recurso, lógica a 60 y dibujo a 30.

## Fase 7 — Publicación ⬜
- **Decisión pendiente:** solo versión personal, o publicar la capa de plataforma + un convertidor en el PC del jugador. El código reconstruido no se reparte.
- LiveArea, menú de MODS, repositorio sin datos del juego.

## Herramientas de prueba (en la consola)
- `piloto-*.cfg`: piloto automático. `recorrido-*.cfg`: teletransporte a la salida cada N segundos (Select a mano). `semilla-*.cfg`: mundo fijo.
  `dxt-*.cfg`: texturas en DXT5. `recursos-*.cfg`: prueba de carga de grupos del ResourceManager. `acto-*.cfg`: carga
  del acto 1 completo.
  `subida-*.cfg`: ms de subida a la GPU por frame. `cajas-*.cfg`: formas de golpe y cajas visibles (golpe continuo).
  `jefe-*.cfg`: el jefe 1 (rey goblin), 2 (dragón) o 3 (gusano) en el piso 1, y el piloto va a por él.
  `clase-*.cfg`: clase 0–4. `arma-*.cfg`: arma inicial por nombre, o `ciclo` (la siguiente cada 4 s).
  `tienda-*.cfg`: tienda y cofre junto al jugador en el piso 1 y 150 de oro; con el piloto, compra, abre la mochila,
  equipa y bebe. `equipo-*.cfg`: una pieza de cada ranura y pergaminos en la mochila; el piloto se los pone y los lee.
  `magia-*.cfg`: tres ratas y cada varita y vara por turno. `robo-*.cfg`: tienda sin oro; el piloto roba.
  `identificar-*.cfg`: pociones, pergaminos y un anillo maldito sin identificar; el piloto los prueba.
  Desde el PC: `RECORRIDO=n SEMILLA=n DXT=1 RECURSOS=1 ACTO=1 SUBIDA=n JEFE=n CLASE=n ARMA=x TIENDA=1 EQUIPO=1 MAGIA=1 ROBO=1 IDENT=1 tools/jugar.sh <etiqueta> <capturas> <segundos>`.

## Próximos pasos
1. Hito 4: comparar en el PC lo provisional de [MOTOR](MOTOR.md), punto por punto según [COMPARAR](COMPARAR.md) (golpe, empuje, monstruos, jefes, armas, precios,
   botín, defensa) y corregirlo.
2. Hito 5: trampas de `rooms.json` (dardos, rocas, muros que se rompen), santuarios y agua.
