# Verificado en hardware (Vita .48, PCH-1001, FW 3.65)

| Fecha | Build | Qué | Resultado |
|---|---|---|---|
| 17-12-2026 | 00.01 (002) | Instala y arranca `VGNT00001` | ✅ |
| 17-12-2026 | 00.01 (002) | Lee `ux0:data/vagante/data.vra` del usuario, descomprime (62 s, solo la 1.ª vez) e indexa 2700 entradas | ✅ |
| 17-12-2026 | 00.01 (002) | `gfx/gui/title.png` dibujado con sceGxm (vita2d), ×2 píxel perfecto | ✅ captura `work/capturas/shot_002.png` |
| 17-12-2026 | 00.01 (002) | 60 fps estables, frame máx. 16,7 ms (solo una textura) | ✅ |
| 17-12-2026 | 00.01 (002) | Memoria: USER_RW libre 156 MiB, CDRAM libre 89 de 112 MiB tras vita2d + título | ✅ |

Relojes en esa prueba: CPU 333 / bus 222 MHz (sin overclock; GPU dormida a 41 MHz).

## Pendiente (no verificado)
- Índice: 3,75 s por miles de lecturas pequeñas → guardar el índice en un archivo y leerlo de una vez.
- Audio, entrada en el juego, cualquier lógica del juego reconstruida.

## 17-12-2026 (tarde) — capa de plataforma
| Build | Qué | Resultado |
|---|---|---|
| 003 | Música `title_theme.ogg` en bucle (stb_vorbis) en el núcleo 3 (CapUnlocker) | ✅ suena según el registro; **1,08–1,27 ms/frame: por encima de 1 ms** [CPU-bound: Vorbis por software] |
| 004 | Índice guardado de `data.vra` | ✅ 41 ms (antes 3,75 s) |
| 004–008 | Batcher propio con shaders de vitashark | ❌ "fatal internal error" incluso con un shader mínimo → se cambia a vitaGL |
| 009 | vitaGL: 3001 quads con color por vértice, 1 llamada | ✅ 60 fps, CPU 2 ms |
| 011 | Fachada `sf::` (Sprite, RectangleShape con contorno, CircleShape, View 480×272 → ×2) | ✅ captura `shot_011.png`; 1500 sprites en 4 llamadas, 60 fps, CPU 6 ms a 333 MHz |

Memoria: vitaGL toma la VRAM y la RAM libres restantes para sus pools (libre tras iniciar: 15 MiB USER_RW, 0 CDRAM);
el heap de newlib es de 160 MiB. Hay que medir el uso real dentro de los pools de vitaGL.
Sin verificar: efecto de sonido con X (nadie lo ha pulsado), RenderTexture, texto/fuentes.
| 012 | Música AAC por hardware (`sceAudiodec`), 32 temas convertidos en el PC con ffmpeg desde la copia del usuario | ✅ se decodifica; el chip tarda ~3,05 ms por trama de 23 ms (espera, no CPU) |
| 013 | Decodificador AAC en su hilo (núcleo 2) + anillo de 370 ms; mezclador en el núcleo 3 | ✅ **audio 0,08 ms de CPU por frame** (antes 1,1–1,3 ms con Vorbis); 1 corte al arrancar (anillo vacío) |
| 014 | `sf::Text`/`sf::Font` con `gfx/font/Tiny_04b.ttf` del usuario (atlas bajo demanda, contorno) | ✅ captura `shot_014.png`, texto nítido a ×2 |
| 014 | `sf::Joystick` (mando de la Vita) + `sf::Sound`: 2 pulsaciones de X enviadas por el agente | ✅ registradas y con sonido `confirm1.wav` lanzado; 60 fps; audio 0,08 ms |
| 014 | `sf::Music` → AAC por hardware | ✅ sin cortes (el anillo ya no arranca vacío al cambiar de ruta) |

## Builds 015–017: prototipo jugable (17-12-2026, .48, 333 MHz CPU sin overclock)
- 015: rooms.json, palettes.json y attacks.json leídos de las tablas del final de data.vra. Piso de 4×3 salas reales del acto 1 dibujado por capas (fondo, lejano, medio, frente y cercano), 60 fps. El sprite del jugador no cargaba por una ruta mal puesta.
- 016: caballero (`knight/1/`) dibujado; rooms.json (359 salas) se lee en el núcleo 1 en 1,18 s mientras se ve el título, y el piso se genera en 0,1 ms. 59,9 fps, 8 llamadas de dibujo, lote de 2,0 ms. Captura: shot_016.png.
- 017: movimiento VISTO en la consola con entrada del agente: x 184→100 al correr a la izquierda, y salto/subida a y 112→96, en suelo. Colisión con paredes y suelo correcta en esta prueba.
- Pendiente de ver: llegar a la puerta de salida y que cree un piso nuevo (falta probarlo a mano), las plataformas de un solo sentido y el salto variable.
- Constantes provisionales: aceleración, velocidad máxima y caja del jugador (la gravedad 0,16 y el salto 3,5 salen del original).
- [CPU-bound] Hay un tirón único de ~1,15 s en el primer frame del título (texturas o atlas de la fuente). Además se pierde un frame (33 ms) cada pocos segundos; la causa no está identificada.

## Builds 018–024: combate y partidas automáticas (17-12-2026, .48, 333 MHz sin overclock)
- Añadido: ataque con Cuadrado (golpe del caballero y tajo), rata, limo y murciélago con sus sprites, vida de 6 puntos con parpadeo de invulnerabilidad, muerte y reinicio, pinchos (en el acto 1 no hay ninguno), escaleras (tesela 3), bajar de plataformas con abajo+X. El agua (tesela 9) se trata como aire.
- Piloto automático (un `ux0:data/vagante/piloto-*.cfg`): busca el camino a la salida por casillas (andar, caer, saltar hasta 2 teselas, escaleras, plataformas) y ataca a lo que tiene delante. Si se atasca, prohíbe ese paso y busca otro camino; tras 6 atascos abandona el piso.
- 023, VISTO: 4 min de partida sola, 30 pisos superados, 65 bajas, 32 golpes recibidos, 5 muertes con reinicio, 59,7 fps estables, lógica 0,02 ms. GIF: work/capturas/partida_023.gif.
- 024, VISTO: partida manual con botones enviados por el agente; correr, saltar y atacar mueven al jugador (x 344→460→340, y 48→144). GIF: partida_024.gif.
- Cómo se arreglaron los fallos:
  - No había camino porque faltaban escaleras y bajar de plataformas.
  - El piloto se quedaba quieto atacando a enemigos de otra altura.
  - Bajar de una plataforma duraba solo un frame (ahora hay un temporizador de 14).
  - Tras morir se repetían los mismos pisos; la semilla se cambia ahora al morir, pero esto aún no se ha comprobado en la consola.
- [CPU-bound] Mi generador provisional deja pisos sin conexión (17 de 60 en simulación); se descartan y se genera otro (0,3–7 ms). Hay que reconstruir el LevelGenerator original.
- Sigue habiendo un frame perdido de 33 ms cada pocos segundos; la causa no está identificada.

## Builds 025–030: generador propio a tamaño real y frame perdido (17-12-2026, .48, 333 MHz)
- Generador propio, no copiado del original: árbol de salas aleatorio sobre la rejilla del acto (acto 1: 10×8 salas, 100×64 teselas, según act_specifications de rooms.json). Entrada arriba y salida abajo con las claves 256/512 de rooms.json; luego comprueba el alcance y repara cambiando salas.
- VISTO: los pisos se generan en 9–72 ms con 0–28 reparaciones; caminos del piloto de 43–165 casillas, calculados en 3–6 ms.
- 030, VISTO: el piloto supera pisos del tamaño real (54 s y 20,6 s), muere y vuelve a empezar con pisos distintos (comprobado el cambio de semilla).
- Frame perdido de 33 ms, RESUELTO y VISTO: lo causaba el registro, que escribía en ux0 desde el hilo principal [bandwidth-bound]. Ahora escribe un hilo en el núcleo 1 cada 250 ms. El frame máximo pasó de 30–43 ms a 16,8 ms en 29 de 34 ventanas de 5 s.
- Pendiente:
  - [CPU-bound] Generar el piso en el hilo principal provoca un tirón de 60–85 ms al cambiar de piso; hay que generar el siguiente piso por adelantado en el núcleo 1.
  - Los valores reales de jugador y enemigos siguen siendo provisionales, porque en el descompilado la estructura de los datos sale mal recuperada (campos "_padding_").
- Banderas del piloto: `piloto-<etiqueta>.cfg`, porque el agente no deja sobrescribir un archivo ni reutilizar un nombre enviado a la papelera.

## Builds 031–032: piso siguiente por adelantado (17-12-2026, .48, 333 MHz)
- El hilo `vg_floor` (núcleo 1, prioridad 150) genera el piso siguiente mientras se juega el actual. También genera el piso 1 durante el título y el piso 1 de la partida nueva durante la pantalla de muerte. Al cambiar de piso, el hilo principal solo intercambia los vectores, coloca a los enemigos y calcula el camino del piloto.
- Las semillas no cambian (seed + piso·7919 + intento·31337). Un piso se descarta si `Level::build` no llega a la salida; antes se usaba `bot.plan`, que podía arrastrar aristas prohibidas del piso anterior.
- `Level::reach` ya no usa una cola `static`, porque ahora lo llaman dos hilos a la vez.
- 031, VISTO: el cambio de piso cuesta 4,6 ms en el hilo principal (antes 25–85 ms). 59,9 fps y frame máximo de 16,8–16,9 ms en todas las ventanas.
- Fallos de la 031:
  - El piso 1 salió de 4×3 salas porque se pidió antes de leer rooms.json. Ahora `buildFloor` espera a que esté leído.
  - El piloto pasó 4 min yendo y viniendo, con 100 desvíos y un solo atasco. El progreso se mide ahora por lo que queda de camino.
- 032, VISTO, 2 min de partida:
  - El piso 1 sale de 100×64 teselas.
  - Los 5 cambios de piso (contando el de después de la muerte) llegaron preparados de antemano, sin espera, y costaron 3,6–4,9 ms. El hilo tarda 9–21 ms en cada piso.
  - El piloto abandona un piso tras 6 atascos, en vez de quedarse en bucle.
- Pendiente:
  - Sin camino, el piloto replanifica en cada frame (607 veces en ~10 s, 1–5 ms cada una) [CPU-bound]. Hay que espaciar los intentos.
  - Siguen apareciendo frames de ~84 ms, unos cada 10–20 s, con la lógica en 0,05 ms: no los causan ni la lógica ni el cambio de piso. Ya ocurría en la 030. Causa sin identificar (¿subida de texturas o del atlas de la fuente en vitaGL?).

## Builds 033–034: tirones de ~84 ms, RESUELTOS (17-12-2026, .48, 333 MHz)
- 033: se registra un desglose de cada frame de más de 40 ms. Todo el tiempo se iba en el lote de dibujo (82–85 ms), sin texturas nuevas: era el atlas de la fuente. Cada carácter nuevo del HUD (el primer "7" de las bajas, por ejemplo) se subía con `tex.update` a una textura que la GPU estaba usando, y vitaGL esperaba [GPU-bound].
- 034, VISTO: el atlas se precarga al arrancar (ASCII + acentos, con y sin contorno, 140 ms). En 3 min, ningún frame lento: frame máximo de 16,8–16,9 ms en las 44 ventanas.
- Regla para la capa: no modificar texturas a mitad de partida; precargar o usar otra página.
- Visto en las capturas, sin resolver: unas "W" y "S" cian sobre algunas teselas (¿marcadores del editor en rooms.json, o el agua que se trata como aire?).
- Pendiente: el primer frame del título sigue tardando 1,83 s, todo en el lote.

## Build 035: marcas del editor y agua (17-12-2026, .48)
- Las "W" y "S" cian son marcas del editor en la capa media: la 160 ("W") está en todas las teselas de agua (tipo 9) y la 161 ("S") en las de tienda (tipo 8). Según `LevelGenerator::addTileEntities`, el original crea un `Shop` en cada tesela de tipo 8 (la marca 161 o 162 elige la variante) y genera el agua con `Level::generateWater`. En los 12 actos de rooms.json solo aparecen la 160 y la 161.
- 035, VISTO: ya no se dibujan las marcas 160–163. El agua es provisional y propia (azul translúcido con oleaje en la superficie, dibujado por delante del jugador). 59,9 fps, frame máximo de 16,8–16,9 ms. Capturas: partida_035/f13.png y f29.png.
- Pendiente: el agua sigue sin física (se cruza como aire) y aún no hay tienda.

## Builds 036–038: tirón del primer frame del título, RESUELTO (17-12-2026, .48)
- 036: el primer `glDrawArrays` con textura tardaba 858 ms (vitaGL prepara el shader de función fija en el primer dibujo con ese estado). El resto, hasta 1,85 s, también se iba dentro del primer lote.
- 037: se dibuja un frame oculto de calentamiento (sprite, texto con contorno, rectángulo y tesela) al terminar de cargar, mientras rooms.json se lee en el núcleo 1 (1,86 s). VISTO: el primer frame visible ya es normal (frame máximo de 16,7 ms en la primera ventana), pero aparecía 1 corte de audio porque la música empezaba antes del bloqueo.
- 038, VISTO: la música empieza después del calentamiento. 0 cortes, frame máximo de 16,8–16,9 ms desde la primera ventana.
- El arranque total no cambia (~7,2 s hasta el título): el tiempo pasa del primer frame a la carga. Para recortarlo habría que guardar los shaders en caché; vitaGL trae `HAVE_SHADER_CACHE`, pero en esta prueba el shader no se leyó de la caché (falta mirarlo).

## Build 039: valores originales en el prototipo (17-12-2026, .48)
- Caballero con 100 de vida (VIT 5), velocidad máxima 1,5 (SPD 1) y 3 de daño cuerpo a cuerpo (STR 3, DEX 2). La vida se ve como barra con la cifra.
- Rata: 5 de vida, caja 10×5, velocidad 1,1, **0 de daño** (es fauna del entorno: no hace daño por contacto). Limo: 9 de vida, caja 10×7, daño 3–5. Murciélago: 5 de vida, caja 9×10, velocidad hasta 0,8, daño 1–6. Pinchos: 20 (provisional).
- VISTO en 9 minutos de piloto automático: 14 pisos, 33 bajas, 21 golpes recibidos, vida de 100 a 21 sin morir. 59,9 fps, frame máximo de 16,9 ms, 0 frames lentos. Captura: partida_039/f2.png.
- Pendiente: 1 corte de audio al arrancar (en la 038 había 0; no se ha mirado). Al final el piloto se queda sin camino y vuelve a planificar en cada frame (más de 1200 veces), como ya se había visto.

## Builds 040–041: movimiento horizontal y escaleras del original (17-12-2026, .48)
- Leído a mano en el ensamblador: `Player::moveHorizontal` acelera 0,6 por frame en el suelo, 0,2 al girar en el suelo, 0,25 en el aire y 0,1 en el agua, con tope en ±`moveSpeed`. `Player::step` frena cada frame ×0,8 en el suelo y ×0,9 en el aire (×0,85 en el agua). Escaleras: se sube y se baja a 0,8. Salto: 3,5 hacia arriba (×1,2 saliendo de una voltereta).
- 040, VISTO: 59,9 fps, frame máximo de 16,9 ms, 0 frames lentos. El piloto se atascaba siempre en el mismo caso (escalera que empieza dos casillas por encima del suelo: pulsaba arriba sin saltar). Ya pasaba en la 039; no lo causa la física nueva.
- 041, VISTO: el piloto salta para agarrarse a esas escaleras; 0 atascos de ese tipo en 3 minutos (7 pisos). 59,9 fps, frame máximo de 16,9 ms, 0 frames lentos, 0 cortes de audio (el corte de la 039 no se repitió). Captura: partida_041/f3.png.
- Pendiente: siguen los atascos del piloto en saltos diagonales largos, y con el piloto sin camino vuelve a planificar en cada frame (más de 2000 veces en 3 minutos).

## Builds 042–043: recorrido por teletransporte y mundo fijo (17-12-2026, .48)
- Entrada y salida del piso: como en el original (`LevelGenerator::addStartAndGoal`), son un suelo dentro de la sala marcada como entrada (clave 256|lados en rooms.json) y otro dentro de la marcada como salida (512|lados). No hay tesela de puerta fija. En los actos 1–4 las salas de entrada llevan teselas de tipo 8 con la marca 161, que no aparecen en ninguna otra sala.
- Recorrido (`ux0:data/vagante/recorrido-*.cfg` con los segundos por piso; `RECORRIDO=n` en `tools/jugar.sh`): pasado ese tiempo el jugador va a la salida, esté donde esté, y aparece en la entrada del piso siguiente. A mano: Select va a la salida; Select + abajo, a la entrada.
- 042, VISTO: un salto cada 20 s (pisos 1→2→3…), 59,9 fps, frame máximo de 16,9 ms, 0 frames lentos, 0 cortes de audio.
- Mundo fijo: el original siembra el generador con `GameEngine::levelSeed` antes de cada `generateFloor`. En el prototipo, `ux0:data/vagante/semilla-*.cfg` con un número (`SEMILLA=n` en `jugar.sh`) fija la semilla al arrancar y al reiniciar tras morir.
- 043a/043b, VISTO: dos arranques con la semilla 777 dan los mismos 6 pisos (mismas reparaciones y mismos enemigos por piso).

## Builds 044–048: cierre de la fase 1 (17-12-2026, .48)
- **config.ini (lector propio de `.ini`)**, VISTO 044: se crea `ux0:data/vagante/config/config.ini` con los valores por defecto y se leen 7 valores ([juego] piloto/semilla/recorrido, [video] minimapa/dxt, [mando] saltar/atacar).
- **Pools de vitaGL**, VISTO: VRAM 96 MiB (75,9 libres con el prototipo), RAM 172 MiB (135,5 libres), PHYCONT 26 MiB, CDLG 0.
- **RenderTexture**, VISTO: minimapa del piso (100×64). 044: 6400 quads tardaban 13–16 ms al cambiar de piso (frames de 26 ms); 045: imagen de 100×64 + un sprite, 3,9 ms, frame máximo de 16,9 ms, 0 cortes.
- **Texturas de data.vra (2393 imágenes)**, VISTO 045: en RGBA no caben (1754 entran en 13,7 s y dejan 4 MiB de VRAM); en DXT5 caben todas (98,3 → 37,1 MiB, quedan 27 MiB) pero comprimir en la consola cuesta 40 s. 048: el prototipo en DXT5 se ve igual que en RGBA (capturas partida_046dxt0/f1 y partida_048dxt1/f1, semilla 777).
- **Arranque**, VISTO: `vglInitExtended` 4,1 s (carga del compilador `libshacccg`); no se compila ningún shader (todos salen de `ux0:data/shader_cache/v31`). El primer dibujo de cualquier tipo tarda 1,86 s y queda escondido tras rooms.json.
- **Agente**: subir dos archivos del mismo tamaño a la misma ruta dejó el contenido anterior (config.ini con dxt 0). Para pruebas, usar archivos `-*.cfg` con nombre nuevo (añadido `dxt-*.cfg`).

## Builds 049–055: arranque (17-12-2026, .48)
- **vitaGL parcheada** (compilador bajo demanda, sin logotipo), VISTO 049–050: arranca y juega igual; `vglInit` 4,15 → 3,74 s.
- **Marcas dentro de vglInit**, VISTO 052: reservar el pool RAM (172 MiB) 3059 ms, PHYCONT (26 MiB) 455 ms, VRAM 67 ms; mapear y heap < 40 ms.
- **Pool RAM de 64 MiB y sin PHYCONT**, VISTO 053: `vglInit` 1262 ms; el prototipo usa 36,5 de 62 MiB del pool RAM. Juego a 60 fps, 0 cortes.
- **Calentamiento y música antes de la carga del núcleo 1**, VISTO 054–055: calentamiento 19 ms (antes 1869), música a los 2,72 s
  (antes 7,06), primer piso listo a los 4,6 s; frame máximo de 16,8–17,2 ms, 0 cortes.
- **No verificado:** que 64 MiB de pool RAM basten al juego completo (se mide con `ResourceManager`); la causa exacta de la espera
  (el cerrojo de `malloc` es la hipótesis; el cambio de orden la evita).

## Builds 056–060 y Live Area (18-12-2026, .48)
- **Live Area**, VISTO: icono en la pantalla de inicio, fondo, botón de inicio (imagen nueva) y botón «Iniciar».
- **ResourceManager**, VISTO 060: 621 imágenes en 3,0 s durante la partida, frame máx. 19,4 ms, 0 cortes de audio, 0 fallos;
  liberar las 621 de golpe: 12,7 ms (frame de 30 ms; en el juego se hará entre actos).
- **No verificado:** carga de sonidos con ResourceManager (solo imágenes por ahora); un acto completo con sus monstruos.

## Builds 061–066: sonidos y caché DXT5 (18-12-2026, .48)
- **Sonidos en ResourceManager**, VISTO (registro): 87 `.wav`, 7,1 MiB PCM en 1,2 s, 0 fallos. **No verificado:** que suenen
  desde `res::sound` (el prototipo aún usa su propia carga).
- **Caché DXT5**, VISTO: primera vez 8,7 s y escribe 5 grupos; segunda vez la lee (5 MiB en 0,6 s) y todo carga en 1,8 s.
  VRAM 68,9 MiB libres frente a 58,5 en RGBA. Se ve igual que RGBA (capturas 064 y 066).
- **Frames y audio** durante la carga: máx. 18,4–19,5 ms, 0 cortes en 061–066.

## Builds 067–069: el prototipo carga con el ResourceManager (18-12-2026, .48)
- **Texturas del prototipo desde el ResourceManager**, VISTO 067 (RGBA) y 069 (DXT5 desde la caché): pisos, caballero,
  ratas, limos, murciélagos, escaleras y título se ven bien (capturas partida_067/f2, partida_069/f2).
- **Tiempos**, VISTO (registro): todo listo 1,28 s (RGBA), 2,09 s (DXT5 creando caché), 1,01 s (DXT5 desde caché) después de
  empezar el juego; música del título a los 2,36–2,40 s. 0 fallos.
- **Sonidos desde `res::sound`**, VISTO (registro): el mezclador suena hasta el final 101–107 efectos en 70 s (contador
  «efectos N/M sonados»). No comprobado de oído.
- **Frames y audio:** 60 fps, frame máx. 18,0–20,3 ms, 0 cortes.
- **No verificado:** un acto completo cargado por grupos (el prototipo solo tiene el acto 1); si 64 MiB de pool RAM bastan al
  juego completo (el prototipo usa 36,5 de 62).

## Builds 070–072: acto 1 completo con el ResourceManager (18-12-2026, .48)
- **Carga del acto 1 entero** (2153 recursos, estimados por nombre), VISTO (registro y capturas partida_070–072):
  - RGBA 11,8 s, VRAM 32 MiB libres;
  - DXT5 creando la caché 20,8 s;
  - DXT5 desde la caché 5,4 s, VRAM 52,6 MiB libres.
  - En todas: 0 fallos, 60 fps, frame máx. 19,4–21,7 ms.
- **Pool RAM de vitaGL de 64 MiB**, VISTO: no se mueve al cargar el acto (25,5 de 62 MiB libres). Basta.
- **Audio:** 0 cortes en 070 y 071; 1 corte en 072 al empezar la carga (causa sin comprobar).
- **Liberar el acto:** 45 ms de golpe (frame de 62 ms); queda pendiente hacerlo por partes o tras una pantalla de carga.
- **No verificado:**
  - que la lista coincida con la que pediría el juego original: es una estimación por nombres, y no lee el código del original;
  - los actos 2 a 4 y el final.

## Builds 073–079: liberación por partes y corte de audio (18-12-2026, .48)
- **Música cebada antes de activarla**, VISTO (registro): 0 cortes en 073, 074, 075, 076, 077, 078 y 079, en RGBA y DXT5,
  con el acto entero cargando. Antes salía 1 corte al arrancar en 17 partidas.
- **Liberación por partes**, VISTO 078–079: pedirla 0,06 ms; 2092 recursos quitados y destruidos en 0,85–0,88 s; frame
  máx. 17,6 ms; la VRAM vuelve a su nivel. Antes: 45 ms de golpe y un frame de 62 ms (070–072).
- **No verificado:** que no suene un efecto ya borrado. Se calla con `stopBuffer` y se borra 100 ms después, pero no he
  provocado el caso a propósito.

## Builds 080–087: caché de sonidos, subida de 3 ms, relojes al máximo (18-12-2026, .48)
- **Caché de sonidos**, VISTO 080–087 (registro):
  - crearla la primera vez cuesta 1,1 s de comprimir y 2,7 s de escribir;
  - después se lee en 1,2 s (7,8 MiB) en vez de 2,4 s desde `data.vra`;
  - los 133 sonidos, idénticos al `.wav` en todas las pasadas.
- **Subida de 3 ms por frame**, VISTO 085–087: acto entero en 2,74 s (DXT5 desde las cachés), frame máx. ≤ 20,6 ms, 60 fps,
  0 cortes.
- **Relojes al máximo**, VISTO 086–087: el registro confirma CPU 444, GPU 222, bus 222 y xbar 166 MHz. Música del título a
  los 2,07 s.
- **No verificado:** batería y temperatura en partidas largas con los relojes al máximo.

## Builds 088–089: hito 3, combate desde attacks.json (18-12-2026, .48)
- **attacks.json leído en la consola**, VISTO (registro): 31 guiones y 48 armas en 102 ms, en el núcleo 1.
- **Golpe `player-swing` con la espada**, VISTO (capturas partida_089 f3, f2 y f6, ampliadas): la espada sale en la mano en
  varias posturas del golpe (echada atrás y en diagonal hacia delante), y la forma de golpe sigue la hoja.
- **Daño desde la forma de la espada**, VISTO (registro): golpes de 3 a 5 (la espada da 2–5; el 2 no ha salido aún).
- **No verificado / provisional:** la duración del golpe y la escala del empuje frente al original; cómo suma el daño
  cuerpo a cuerpo del jugador; el golpe mirando a la izquierda solo se ha visto en una captura.

## Builds 090–093: monstruos por tabla y ataque del goblin (18-12-2026, .48)
- **Goblin en el juego**, VISTO (capturas 091–093): aparece, persigue al jugador y se pone a su lado; sprites de pie, de
  andar y de ataque.
- **Ataque `goblin-stab` desde attacks.json**, VISTO (registro 090: 3 ataques, 1 acierto; 092: 65 ataques, 31 aciertos,
  daño 1–2) y (captura 093 ampliada) la forma de golpe sobre la hoja del sprite, en azul y en magenta al golpear.
- **Rata, limo y murciélago** siguen igual con la tabla nueva, VISTO (registro 090: 12, 9 y 7 en el piso; 60 fps).
- **No verificado / provisional:** vida, caja, velocidad y daño del goblin; su comportamiento; el desfase de 6 px del
  cuerpo durante el ataque.

## Builds 094–097: colores de palettes.json y acechador, bombardero y mimo (18-12-2026, .48)
- **palettes.json leído en la consola**, VISTO (registro): 50 grupos y 115 paletas; 27 texturas de variantes preparadas
  en el núcleo 1 en 64 ms.
- **Variante de color en pantalla**, VISTO (captura 097): el goblin «black» sale azul oscuro.
- **Sin tirón al empezar el piso**, VISTO (registro 095): recoloreado 0,7 ms, cambio de piso 8,2 ms, frame máx. 19,8 ms.
- **Los 7 tipos salen en un piso**, VISTO (registro 094) y **a 60 fps**.
- **Acechador y bombardero atacan**, VISTO (registro 096: 20 mordiscos, 2 explosiones, 17 aciertos).
- **Mimo cerrado**, VISTO (captura 097).
- **No verificado:** el mimo despertando y saltando; el acechador mordiendo en una captura; los colores del limo y del
  murciélago en pantalla. Todo lo del reparto de variantes y los valores de los tres monstruos nuevos es provisional.

## Builds 098–102: lista de entidades y jefes del acto 1 (18-12-2026, .48)
- **Golpes por el bucle común**, VISTO (registro 101–102): golpes del jugador (daño 2–4) y del goblin (`goblin-stab`,
  daño 2) resueltos en `resolveStrikes`; hasta 41 entidades a la vez; 60 fps.
- **Rey goblin**, VISTO (registro y capturas 098): despierta, llama 2 goblins, 25 acciones, 10 aciertos, muere a los 18 s;
  sprite mirando al jugador.
- **Dragón**, VISTO (registro y capturas 099): despierta, vuela, 15 bolas de fuego con 5 aciertos.
- **Gusano**, VISTO (registro y capturas 100): sale de la roca, cuerpo de segmentos, ácido y embestida; mata al jugador.
- **Salida cerrada con el jefe vivo**, VISTO (registro 102): el rey sale en el piso 3 junto a la salida; el piso solo se
  supera al derrotarlo. El dragón sale en el piso 6.
- **No verificado:** el ácido del gusano no acertó ni una vez (17 lanzados); el picado del dragón en una captura; el
  orden de los fotogramas del gusano (se usa el primero, girado). Todos los valores y comportamientos de los jefes son
  provisionales, sin comparar con el PC.

## Builds 103–110: armas y clases (18-12-2026, .48)
- **Clase elegida por `clase-*.cfg`**, VISTO (registro 103, 107): maestro de bestias con 70 de vida y arco; mago con 60 y
  varita de fuego; sprites de la clase en pantalla (captura 106: el maestro de bestias).
- **Arco**, VISTO (registro 106): 11 tensados, 10 flechas, 4 aciertos.
- **Hechizos**, VISTO (registro 107 y 110, captura 110: proyectil mágico): aciertan y matan.
- **Cambio de arma**, VISTO (registro 110, `ARMA=ciclo`): espadas, `sword-black` y `thunder-hammer` (pesadas),
  `unarmed`, varitas; 60 fps.
- **No verificado:** L/R con el mando de verdad (la inyección de R del agente no llega); la postura del arco y del golpe
  pesado en una captura de cerca; la ballesta y el cuerpo a cuerpo en pantalla. Emparejamiento arma → guion, arma
  inicial y daño de los hechizos: provisionales.

## Builds 111–129: objetos, mochila y tienda (18-12-2026, .48)
- **Tienda**, VISTO (capturas 111, 116, 125–128): cartel SHOP, tendero, tres pedestales con precio (25 / 40–70 / 60).
- **Compras**, VISTO (registro 114–116 con el piloto; 129 a mano con abajo): el oro baja y el objeto va a la mochila.
- **Cofre**, VISTO (registro 112–116): se abre y suelta oro y un objeto (una varita, por ejemplo).
- **Mochila**, VISTO (capturas 114, 116, 127): panel con 8 casillas, nombre del objeto; equipar cambia el arma del
  marcador; beber vitalidad sube la vida a 110/110.
- **Oro de monstruos**, VISTO (registro 124): 20 soltado, 16 recogido por el piloto.
- **Cruceta arriba/abajo**, VISTO (129): abajo ya compra; antes la cruceta los tenía invertidos.
- **No verificado:** círculo (tirar) con el mando; pociones de fuerza en el daño; ningún valor comparado con el PC.

## Builds 130–134: equipo y pergaminos (18-12-2026, .48)
- **Equipo puesto**, VISTO (registro y capturas 130): las siete ranuras con su icono; defensa 6; FUE, INT y VIT suben con
  anillos y amuleto (vida máxima 110); marcador «sword +1 · Def 6».
- **Defensa**, VISTO (registro 130): 5 de daño recibido en vez de 9.
- **Pergaminos**, VISTO (registro 130; captura con los cofres en el minimapa): encantar, revelar, salto, caos y
  teletransporte.
- **Botín y tienda con equipo y pergaminos**, VISTO (registro 131 y 134); el piloto se pone lo que recoge (134).
- **No verificado:** quitarse el equipo con X desde el mando; comparar con el PC.

## Builds 135–142: varitas, maná y tendero (18-12-2026, .48)
- **Cada varita y vara**, VISTO (registro 138): fuego, hielo, rayo (con una cadena), veneno, curar (+16), cavar (6
  teselas; túnel en la captura), salto (96 px), caos, rota (nada), vara mágica, espaciadora y de onda.
- **Cargas y maná**, VISTO (registro 138 y 142): sin cargas, el pergamino de recargar deja 4, sin maná, barra azul.
- **Tendero**, VISTO (registro y captura 140): robo con abajo dos veces, se enfada, persigue y dispara (9 perdigones).
- **No verificado:** golpear al tendero tranquilo; matarlo y su oro; los estados de quemado y veneno haciendo daño (en las
  pruebas, el golpe ya mataba a la rata); comparar con el PC.

## Builds 143–144: identificar y objetos malditos (18-12-2026, .48)
- **Nombres ocultos y aspectos barajados**, VISTO (registro 143): «pocion amarilla», «frasco morada», «pergamino ocre»,
  «casco ?», «anillo ?».
- **Beber y leer dan a conocer**, VISTO (registro 143): el frasco morado era veneno (vida 80/100).
- **Identificar**, VISTO (registro 143): 4 objetos identificados, entre ellos el anillo maldito (DES −2).
- **Maldito**, VISTO (registro y captura 143): puesto, DES baja a 0 y no se puede quitar; tras quitar maldición, sale.
- **No verificado:** las pociones de magia, inteligencia, destreza, suerte, debilidad y fragilidad bebidas en la consola;
  un maldito que salga del botín en partida normal; comparar con el PC.
| 18-12-2026 | 145 | Física del jugador medida (salto 5,0/0,36, carrera 1,8): partida normal de 2 min | ✅ 59,9 fps, piloto sigue pasando pisos; no probado a mano |
| 19-12-2026 | 146 | Daño del goblin medido en el original (5–9): partida normal de 2 min | ✅ 7 aciertos de 6–9, 59,9 fps |
| 19-12-2026 | 147 | Daño del jugador (arma + daño propio) y del murciélago medidos en el original | ✅ jugador 5–8, 59,9 fps, piso 11 sin morir |
