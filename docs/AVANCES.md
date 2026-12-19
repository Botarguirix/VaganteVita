# Avances de VaganteVita (bitácora)

Se añade una entrada cada vez que hay un avance, y siempre antes de compactar la sesión. Lo más nuevo, arriba.
Detalle de cada prueba en [VERIFICADO](VERIFICADO.md); plan en [ROADMAP](ROADMAP.md); cifras del original en
[VALORES_ORIGINALES](VALORES_ORIGINALES.md).

## 19-12-2026 — Hito 4: daño del jugador y del murciélago medidos (build 147)
- 2.ª sesión manejando el original: dos murciélagos, muertos de un golpe cada uno (golpes de 5 y 7; su vida 5 se confirma).
  El primero dejó 3 de oro. A mí me hicieron 4, 5, 7, 7 y 7.
- Port: el daño propio del jugador (`meleeDamage`, Caballero 3) ya se calculaba pero no se sumaba; ahora se suma a las armas
  de cuerpo a cuerpo (espada de cobre 2–5 → 5–8). Murciélago: 1–6 → 4–9 (lo documentado más 3; provisional, 5 muestras).
- Vita .48 (build 147): jugador 5–8 (media 6,5), goblin 8–9, 59,9 fps; el piloto llega al piso 11 sin morir.
- Sin medir: empuje (A8, A10), rata, limo, el resto de monstruos.

## 19-12-2026 — Hito 4: daño del goblin medido y corregido (build 146)
- Manejé yo el original en el PC: entré al piso 1, di con un goblin y grabé la pelea. Acerté mal (golpeaba hacia el lado
  contrario) y morí, pero el goblin me golpeó 7 veces: 5, 6, 6, 7, 8, 9 y 5 (Caballero sin armadura), ~1 cada 1,1 s.
- Port: el goblin hacía 1–2. Ahora 5 + guion (0–1) + 0..3 = 5–9 (campo nuevo `atkRand`).
- Vita .48 (build 146): 7 aciertos de goblin con 6–9 de daño, 59,9 fps, el piloto sigue pasando pisos (1 muerte).
- Sin medir aún: daño del jugador a monstruos, empuje (A8, A10), rata y limo.

## 19-12-2026 — Hito 4: golpe de espada medido (coincide)
- En el 2.º vídeo, los 5 golpes del Caballero son estocadas idénticas: ~6 frames de preparación, ~12 de pausa y ~15 con la
  hoja fuera; en total ~34 frames (±2, vídeo a 30 fps). El port, que lee el guion de `attacks.json`, da ~31: coincide.
- Esto también descarta que el original vaya «1,5 veces más rápido» en todo: solo cambia la física del salto.
- Sin cambios en el código. El empuje (A8) y el daño (A7) necesitan golpear a un monstruo: no salen en el vídeo.

## 18-12-2026 — Hito 4: primeras medidas del original aplicadas (build 145)
- 2.º vídeo del usuario (sala ancha, cámara casi fija; sigue siendo 30 fps). Salto largo ~28 frames y ~34 px, corto ~18 frames
  y ~24 px, carrera ≥ 1,8 px/frame. Antes: 44 frames de salto y 1,5 de carrera.
- Port: solo el jugador pasa a impulso 5,0, gravedad 0,36, caída máx. 6 y carrera 1,8 (provisional). Monstruos intactos.
- Vita .48: partida normal de 2 min a 59,9 fps; el piloto pasa pisos 2, 4 y 5 (una muerte). Falta ver el salto a mano.
- Pendiente: repetir a 60 fps, golpe (D), empuje, monstruos.

## 18-12-2026 — Hito 4: primer vídeo del original (sin medidas válidas todavía)
- El usuario grabó una partida larga del original (6,8 min, 1280×720, 30 fps; vídeo en `work/pc/clips/`, no versionado):
  piso 1, objetos, tienda y descripciones de armas. Hay ~8 saltos y varios golpes en los primeros 70 s.
- **Resultado:** orden de magnitud solo. Los saltos del original duran ~0,35–0,5 s en el aire (el mío, 0,73 s) y suben
  ~20–30 px de juego (el mío, 38), pero con 30 fps y una cámara que se suaviza no se pueden fijar impulso ni gravedad.
- **No se cambió ningún valor del port.** Para medir bien hace falta 60 fps, y una sala corta en la que la cámara no se
  mueva (o una referencia fija visible junto al personaje).

## 18-12-2026 — Hito 4: primer intento de medir el original en el PC
- Conseguí arrancar el Vagante de Steam desde la consola, empezar una partida con el Caballero y entrar al piso 1, y grabar
  y manejar el juego con scripts (teclas por scancode, ratón, ffmpeg). Detalles en [COMPARAR](COMPARAR.md).
- **Todavía sin medidas fiables:** el seguimiento de la altura del salto por colores falló (cámara en movimiento, sala
  oscura). Una estimación a ojo del salto corto da ~49 px de juego, frente a mis 38; sin confirmar, no se ha tocado nada.
- **Incidente:** un clic mal dado en Opciones → Controles cambió el jugador 1 a mando y el teclado dejó de entrar; se
  corrigió a mano en `input.ini`. Su `savedata.sav` no cambió.

## 18-12-2026 — Hito 4 empieza: lista de comparación con el PC
- `data.vra` ya no tiene más tablas por usar (salas, ataques y paletas están leídas); lo provisional solo se puede
  corregir mirando el juego original en marcha.
- [COMPARAR](COMPARAR.md): 45 puntos (piso 1 primero: salto, carrera, golpe, empuje, cada monstruo, botín; después
  tienda, jefes, clases, magia, equipo e identificar), cada uno con el valor actual y cómo medirlo con una grabación a
  60 fps del PC (ffmpeg disponible para sacar los fotogramas).

## 18-12-2026 — Identificar objetos y objetos malditos (builds 143–144)
- **Sin identificar:** en cada partida, los colores de pociones y pergaminos se barajan; salen como «frasco morada» o
  «pergamino ocre» hasta que se beben o se leen. El equipo del botín llega como «casco ?» y se identifica al ponérselo.
- **Diez pociones:** curar, veneno, magia (todo el maná), cinco que suben un atributo y dos que lo bajan.
- **Pergaminos que faltaban:** identificar (todo lo de la mochila y lo puesto) y quitar maldición.
- **Malditos:** el 15 % del equipo del botín (provisional): resta a un atributo y no se puede quitar ni cambiar.
- **Medido en la .48** (60 fps, frame máximo 20,1 ms), 143 `IDENT=1`: «frasco morada» era veneno; identificar revela
  curar, quitar maldición, el casco y el anillo (DES −2, maldito); el anillo puesto no sale; tras quitar maldición, sí.
  144: partida normal de 2 min sin fallos.
- **Hito 3 cerrado** (todo provisional hasta compararlo con el PC en el hito 4).

## 18-12-2026 — Varitas, maná y el tendero (builds 135–142)
- **Varitas** (`magic.cpp`): cada una con su efecto. Fuego quema, hielo congela, rayo salta a otro monstruo, veneno,
  curar, cavar (rompe roca), salto (atraviesa paredes) y caos (otra al azar). La rota no hace nada. Las varitas tienen
  cargas (4 al empezar, 3–6 si salen de un cofre) y el pergamino de recargar les suma 4.
- **Maná:** barra azul debajo de la vida, 10 + 5·INT; las varas gastan 5 por hechizo y se recupera 2 por segundo. Sin
  maná o sin cargas, suena `not_enough_mana` y sale un aviso. El mago empieza ahora con la vara mágica.
- **Tendero:** sin oro, abajo en un pedestal avisa; abajo otra vez antes de 3 s, robas. Robarle, golpearle o dispararle
  lo enfada: se vuelve un monstruo que persigue, dispara tres perdigones y suelta 50 de oro; lo que queda pasa a ser
  gratis.
- **Arreglado por el camino:** los hechizos pasaban por encima de las ratas (caja más alta); el mago se quedaba sin
  cargas a los 4 hechizos.
- **Medido en la .48** (60 fps, frame máximo 19,9 ms):
  - 138 `MAGIA=1`: las 12 varitas y varas, rayo en cadena, hielo, 6 teselas cavadas, salto de 96 px por el túnel,
    sin cargas, recargar y sin maná;
  - 139–140 `ROBO=1`: robo de una poción, el tendero se enfada, persigue y dispara;
  - 142 mago en partida normal: 41 hechizos, 18 aciertos, sin maná 47 veces y vuelta a lanzar.

## 18-12-2026 — Equipo y pergaminos (builds 130–134)
- **Equipo:** 7 ranuras del PDB (casco, amuleto, armadura, guantes, dos anillos, botas) y 96 piezas con su sprite de
  `items-armor.png`. Dan defensa o un atributo (FUE, DES, VIT, INT…), que cambian la vida, el daño y los hechizos. La
  defensa reduce el daño recibido (provisional). Se pone con X en la mochila; con X sobre la fila de arriba, se quita.
- **Pergaminos:** revelar (cofres, objetos y tienda en el minimapa), encantar (arma +1 o pieza +1), teletransporte, caos
  y salto. Recargar, quitar maldición e identificar todavía no tienen sobre qué actuar.
- **Mochila:** fila de equipo encima de las 8 casillas; línea de defensa, vida y atributos. Marcador: «arma +N · Def N».
- **Botín y tienda:** ahora también equipo y pergaminos.
- **Medido en la .48** (60 fps, frame máximo 20,4 ms):
  - 130 `EQUIPO=1`: siete piezas puestas, defensa 6, FUE 4, INT 4, vida máxima 110; encantar → «sword +1»; revelar,
    salto, caos y teletransporte; con defensa 6, 5 de daño recibido en vez de 9;
  - 131 `TIENDA=1`: el cofre da guantes; la tienda vende botas y un pergamino de encantar;
  - 134 misma semilla: mismo botín, y el piloto se pone los guantes al cogerlos.
- **Roadmap:** ahora con una tabla de hitos (1–9).

## 18-12-2026 — Objetos, mochila y tienda (builds 111–129)
- **Cofres:** salen de los sitios «Chest» de las salas de `rooms.json` (hasta 4 por piso, provisional); se abren con
  abajo y dan oro y, a veces, una poción o un arma.
- **Oro:** lo sueltan la mitad de los monstruos, los cofres y los jefes; se recoge tocándolo y se ve en el marcador.
- **Objetos:** pociones de curar, vitalidad y fuerza (tipos de `Item::ItemType`) y las armas de `attacks.json`. Se
  recogen con abajo.
- **Mochila:** 8 casillas. Triángulo la abre; X bebe o equipa (el arma que llevabas vuelve a la mochila); círculo tira.
- **Tienda:** tendero, cartel y tres pedestales con precio, en la tesela de tienda de la sala de entrada (todas las de
  entrada del acto 1 la llevan), en el piso de antes del jefe. Se compra con abajo si hay oro.
- **Piloto:** se desvía a por el oro y los cofres cercanos a su altura, y bebe la poción de curar con poca vida.
- **Arreglo:** la cruceta tenía arriba y abajo invertidos (PovY es +100 arriba en `Window.cpp`): afectaba a escaleras y a
  Select + abajo. Solo funcionaba bien la palanca.
- **Medido en la .48** (60 fps, frame máximo 17–20 ms):
  - 114–116 `TIENDA=1`: cofre abierto (oro y arma), tres compras, mochila, arma equipada y poción bebida;
  - 123: el piloto se desvía 40 px a por una moneda;
  - 124 partida normal: 20 de oro soltado y 16 recogido, tiendas en los pisos 2 y 5;
  - 129 a mano (toques inyectados): tres compras con abajo y una poción bebida desde la mochila.

## 18-12-2026 — Todas las armas y cinco clases (builds 103–110)
- **Armas:** las 48 de `attacks.json` se pueden llevar (menos las de lanzar y las de monstruos). El tipo sale de
  `type-flags` (enum `TypeFlags` del PDB) y de él, el guion (emparejamiento propio): tajo, estocada, golpe pesado con
  sus brazos encima, cuerpo a cuerpo, arco y ballesta.
  - Arco y ballesta se tensan mientras se mantiene el botón y disparan al soltar, con el daño del arma (arco 3–7).
  - Varitas y varas lanzan un hechizo (bola de fuego, hielo o proyectil mágico; daño provisional por INT).
  - Flechas y hechizos son proyectiles del bando del jugador en la misma lista que los de los monstruos.
- **Clases:** caballero, pícaro, mago, desposeído y maestro de bestias, con sus atributos, su vida (VIT·10 + 50), sus
  sprites y un arma inicial (elegida por mí). Se elige en el título con izquierda/derecha; la vida y el arma se ven
  en el marcador.
- **Pruebas:** `CLASE=n`, `ARMA=nombre` o `ARMA=ciclo` (cambia de arma cada 4 s). L/R cambian de arma con el mando.
- **Problema de compilación:** `vita-elf-create` volvió a caerse (0xC0000374). Causa real: el segmento de código medía
  0xff8fc, justo por debajo de 1 MiB, y los datos del módulo que añade la herramienta lo pasaban por encima del
  segmento siguiente (0x81100000). Un relleno de 8 KB que sí se usa (`kRelleno`, `main.cpp`) lleva el código a
  0x101814 y los datos a 0x81120000. Anotado en `_VitaComun`.
- **Arreglos por el camino:** en `cajas-*.cfg` el «quieto 30 s» borraba también el ataque; el piloto con arco solo
  apunta de pie y con el blanco a la vista.
- **Medido en la .48** (60 fps en todas):
  - 106 maestro de bestias en cajas: 11 tensados, 10 flechas, 4 aciertos;
  - 107 mago: 3 hechizos, 3 aciertos, 2 bajas;
  - 110 `ARMA=ciclo`: recorre espadas, armas pesadas, sin arma y varitas; 46 hechizos y 17 aciertos.
- **Sin verificar:** L/R con el mando de verdad; el agente inyecta R (0x200) y el juego no lo ve, igual con L1/R1.

## 18-12-2026 — Lista de entidades y jefes del acto 1 (builds 098–102)
- **Lista de entidades:** jugador, monstruos y proyectiles tienen una base común (`Actor`: cuerpo, vida, bando, golpe en
  curso). Cada frame van a una sola lista y un único bucle resuelve los golpes entre bandos; el del jugador y el del
  goblin ya no tienen código aparte. Un golpe toca una vez a cada objetivo (`Attack::serial`).
- **Jefes del acto 1**, con sus sprites y sonidos y todo provisional (vida, tiempos, daño, dónde salen):
  - rey goblin: ruge, anda, salta y pisa, carga con el hacha, llama goblins;
  - dragón: duerme, vuela, escupe bolas de fuego y se lanza en picado;
  - gusano: sale de la roca, la atraviesa, escupe ácido y embiste.
  - Salen cada tercer piso junto a la salida, que queda cerrada (roja) hasta derrotarlos. Barra de vida con su nombre.
- **Proyectiles** (`Shot`) en la misma lista: bola de fuego y ácido.
- **Pruebas:** `JEFE=1|2|3 tools/jugar.sh` pone el jefe en el piso 1 y el piloto va a por él.
- **Arreglos por el camino:** la fuente no tiene tildes (el nombre del jefe, sin ellas); el piloto ya no abandona el
  piso con el jefe vivo en `jefe-*.cfg`; el recorrido no reintenta la salida cerrada en cada frame.
- **Medido en la .48** (todo a 60 fps, frame máx. 17–20 ms como antes):
  - 098 rey goblin: llama 2 goblins, 10 aciertos, muere a los 18 s de combate;
  - 099 dragón: 15 bolas de fuego, 5 aciertos; solo se le alcanza tras el picado;
  - 100 gusano: atraviesa la roca con su cuerpo; mata al jugador a los 28 s; la partida vuelve a empezar bien;
  - 101–102 recorrido normal: el goblin y el jugador golpean por el bucle común; el rey sale en el piso 3, la salida
    queda cerrada y se abre al derrotarlo (22 s); en el piso 6 sale el dragón.

## 18-12-2026 — Colores de palettes.json y tres monstruos más del acto 1 (builds 094–097)
- **Roadmap:** las fases 3 y 4 ya no hablan de traducir el `LevelGenerator` ni el `Player` originales; ahora son
  generador propio sobre `rooms.json` y combate propio sobre `attacks.json`.
- **`game/palette.*`:** lee `palettes.json` (50 grupos, 115 paletas, 51 ms) y aplica una variante: cambia cada color
  de «default» por el del mismo índice, comparando solo el RGB (el limo es semitransparente) y conservando la
  transparencia de cada píxel.
  - Los colores de «default» coinciden exactos con los píxeles de los sprites (comprobado en el PC: murciélago, goblin,
    acechador y bombardero al 100 %; el limo, solo en RGB).
  - **Primer intento:** recolorear al empezar el piso costaba 39,5 ms en el hilo principal (frame de 51 ms).
  - **Arreglo:** las 27 texturas de variantes se preparan en el núcleo 1 mientras se ve el título (64 ms); al empezar el
    piso solo se suben a la GPU, en 0,7–1,1 ms, y el cambio de piso vuelve a 8,2 ms.
- **Monstruos por peso** en la tabla: rata 6, limo 6, murciélago 4, goblin 4, acechador 2, bombardero 2, mimo 1
  (provisional). Variante de color al azar: campeón 5 %, otra 25 %.
- **Monstruos nuevos**, con sus sprites y sonidos (`lurker_chomp1`, `ceiling_bomber_explode1`, `mimic_awaken1`) y todo
  provisional:
  - acechador escondido en el suelo que muerde hacia arriba;
  - bombardero que cuelga del techo, cae y explota;
  - mimo que parece un cofre, despierta y salta.
  - El goblin suena (`goblin_hurt`) al recibir un golpe.
- **Medido en la .48:**
  - 094 (normal): salen los 7 tipos (7 ratas, 8 limos, 7 murciélagos, 6 goblins, 3 acechadores, 3 bombarderos, 2 mimos);
    5 con variante de color; un bombardero explotó y acertó; 60 fps; lógica 0,02 ms.
  - 095 (normal, variantes en el núcleo 1): recoloreado 0,7 ms, frame máx. 19,8 ms (como antes).
  - 096 (cajas): 20 mordiscos del acechador y 2 explosiones de bombardero; 17 aciertos.
  - 097 (cajas, primera variante forzada): el goblin «black» sale azul oscuro; el mimo cerrado se ve como un cofre.
- **Sin ver aún:** el mimo despertando y saltando (0 despertares en las pruebas); el limo y el murciélago de color en
  una captura; el acechador mordiendo, que en las capturas apenas se distingue del suelo.

## 18-12-2026 — Hito 3, paso 3: monstruos por tabla y el goblin ataca desde attacks.json (builds 090–093)
- **Lista de monstruos** generada desde tu copia (`work/monstruos/MONSTRUOS.md`, no se sube): 60 tipos con clase, campos,
  sprites, paletas, ataques y sonidos.
- **Tabla de monstruos** (`kMonsters` en `proto.cpp`): vida, caja, daño por contacto, velocidad y ataque por tipo, en vez de
  valores sueltos en el código. Rata, limo y murciélago con sus valores documentados; el goblin, provisional.
- **Goblin nuevo**, con sus 6 sprites:
  - patrulla, persigue al jugador si lo ve a su altura, salta escalones;
  - ataca con `goblin-stab` de `attacks.json`, por el mismo `Attack` y la misma prueba de polígono que el caballero.
    El sprite y la forma de golpe salen del guion (5 fotogramas clave, 18 frames).
  - El golpe del jugador interrumpe su ataque.
- `cajas-*.cfg` ahora también: formas de golpe de los monstruos (azul; magenta cuando golpea), dos goblins junto al
  jugador al empezar el piso, el jugador quieto 30 s y los goblins atacando sin pausa.
- **Medido en la .48:**
  - 090 (normal): 9 goblins en el piso; 3 ataques, 1 acierto de 1 de daño; 60 fps; lógica 0,04 ms.
  - 092 (cajas): 65 ataques, 31 aciertos, daño 1–2.
  - 093 (cajas, sin pausa): la forma de golpe coincide con la hoja del sprite; la punta avanza 5, 4 y 4 px, igual en
    el dibujo que en los datos.
- **Pendiente:** comparar en el PC la vida, la velocidad y el daño del goblin, y el desfase de 6 px del cuerpo durante el
  ataque. Los atascos del piloto («sin camino») ya venían de antes (055–087).

## 18-12-2026 — Hito 3 empieza: motor propio, combate desde attacks.json (builds 088–089)
- **Diseño** en [MOTOR](MOTOR.md): motor propio, sin traducir el original, sobre tus datos y las cifras documentadas.
  Lo que es interpretación propia queda marcado como provisional.
- **Tablas del juego encontradas** al final de `data.vra`, además de `rooms.json`:
  - `attacks.json`: 31 guiones de ataque con fotogramas clave (duración, postura del arma, fotograma del sprite, si golpea,
    carga, formas de golpe) y 48 armas (sprite, ancla, duración, polígonos con daño, empuje y aturdimiento);
  - `palettes.json`: 50 grupos de paletas de los monstruos (variantes de color).
- **`game/combat.*`** (código propio):
  - `GameData` lee `attacks.json` en el núcleo 1 mientras se ve el título (102 ms);
  - `Attack` reproduce un guion con un arma (postura interpolada, formas de golpe en el mundo);
  - prueba de polígono contra caja por ejes separadores.
- **El golpe del caballero** ya es `player-swing` con la espada (`sword`):
  - el sprite del caballero sigue los fotogramas del guion;
  - la espada se dibuja desde `items-weapons.png`, girada en la mano;
  - el daño sale de la forma de golpe de la espada (2–5).
  - Duración provisional: `per-frame-duration` × `weapon-duration-factor`, unos 31 frames.
- `cajas-*.cfg` / `CAJAS=1`: dibuja las formas de golpe (amarillo; rojo cuando golpea) y las cajas de los cuerpos; el piloto
  golpea sin parar.
- **Problema de compilación resuelto:** `vita-elf-create` se cerraba (0xC0000374) con ciertas disposiciones del ejecutable,
  no por un código concreto. Con `-ffunction-sections -fdata-sections -Wl,--gc-sections` desaparece, y el ejecutable
  ocupa 56 KB menos.
- **Medido en la .48:** daño 3–5 en los golpes del piloto; 60 fps; lógica 0,02–0,08 ms por frame con la CPU a 444 MHz.

## 18-12-2026 — Caché de sonidos, subida de 3 ms y relojes al máximo (builds 080–087)
- **Caché de sonidos** por grupo en `ux0:data/vagante/cache/snd/<grupo>.vsn`. Siempre activa, sin pérdida, y se rehace sola
  si cambia `data.vra`. Formato propio:
  - diferencias por canal en bloques de 64 muestras, con los bits justos por bloque: el 51 % del PCM;
  - zlib dejaba un 49 %, pero en la Vita descomprimirlo costaba 1,3 s (081).
  - Desempaquetar lee 32 bits de golpe y separa mono y estéreo (de 1,1 s a 0,65 s).
  - Comprobado muestra a muestra contra los `.wav`: **0 distintos** de 133, en 080–087.
- **El límite era la subida a la GPU:** con 1 ms por frame, subir las 2001 imágenes (~310 ms de trabajo) se reparte en
  ~5 s, aunque el hilo de carga acabe antes.
  - Con 3 ms por frame (085), el acto carga en 3,2 s con el mismo frame máximo.
  - `pump` usa ahora 3 ms por defecto; `subida-*.cfg` / `SUBIDA=n` lo cambia para pruebas.
- **Relojes al máximo** (decisión del usuario): CPU 444, GPU 222, bus 222, xbar 166 MHz. Antes iba a 333/111.
  - Se bajarán poco a poco al final.
  - Prioridad: que la lógica concuerde y terminar el juego al 100 %; después, afinar.
- **Medido en la .48 (086 DXT5, 087 RGBA), con los relojes al máximo:**
  - acto 1 entero: **2,74 s** desde las cachés (antes 5,4 s); 8,8 s en RGBA (antes 11,8 s);
  - música del título a los **2,07 s** (antes 2,36);
  - liberar el acto: 0,22 s, frame máx. 19,6 ms;
  - frame máx. durante la carga 19,8–20,6 ms, 60 fps, 0 cortes.
- Sigue la pausa de unos 2,3 s del final de la prueba, pero es la comprobación de sonidos: solo existe en `acto-*.cfg`.

## 18-12-2026 — Liberación por partes y corte de audio al arrancar (builds 073–079)
- **Corte de audio:** no venía de la caché. Al arrancar la música, `playMusicAac` la activaba con el anillo vacío, y el
  primer bloque del mezclador lo contaba como corte. Por eso salía 1 corte en los primeros 5 s en 17 partidas (018–072).
  - Ahora se descodifican 4 tramas antes de activarla (12,4 ms, ~93 ms de margen).
  - El mezclador ya no espera al cerrojo de la música cuando no hay OGG sonando.
  - Resultado: **0 cortes en 073–079**.
- **Liberar el acto sin tirón:** `res::release()` solo anota el prefijo (0,06 ms), y `get()`/`sound()` dejan de dar esos
  recursos al momento. `pump()`, con el mismo límite de 1 ms por frame, hace el resto:
  - quita los recursos de las tablas, con un cursor que sigue en el frame siguiente;
  - destruye las texturas;
  - borra los sonidos 100 ms después de callarlos (`audio::stopBuffer`).
- Por el camino:
  - en 073, destruir por partes dejó la liberación en 28 ms;
  - en 076, contar por grupo la subió a 36 ms (recorrer 30 veces las tablas cuesta 19,7 ms).
  - Al final se recorren las tablas una sola vez para todos los prefijos.
- **Medido en la .48 (078 DXT5, 079 RGBA):** 2092 liberadas en 0,85–0,88 s, **frame máx. 17,6 ms** (antes 62 ms). La VRAM
  vuelve a su nivel (78,2 MiB libres en DXT5, 74,9 en RGBA).

## 18-12-2026 — Acto 1 completo cargado con el ResourceManager (builds 070–072)
- Prueba nueva `acto-*.cfg` / `ACTO=1` en `jugar.sh`: a los 5 s de partida pide todo lo que usaría el acto 1 (cuevas),
  estimado por los nombres de `data.vra`:
  - las 6 clases (peor caso, 4 jugadores), interfaz, objetos, efectos, decorados, trampas, proyectiles y santuarios;
  - rata, limo, murciélago, goblin, rey goblin, lurker, gusano, dragón bebé, bombardero, mimic y tendero;
  - los sonidos del jugador, del menú, varios, del acto 1 y los sueltos de `gfx/` y `sfx/`.
  En total, **2153 recursos** (2020 imágenes y 133 sonidos).
- **Medido en la .48, jugando con el piloto:**

  | Modo | Tiempo | VRAM libre | Texturas en VRAM | Frame máx. | Cortes |
  |---|---|---|---|---|---|
  | RGBA (070) | 11,8 s | 32,0 de 96 MiB | 51,8 MiB | 21,7 ms | 0 |
  | DXT5 creando caché (071) | 20,8 s (comprimir 6,8 s, escribir 3,4 s) | 52,6 MiB | 16,7 MiB | 19,4 ms | 0 |
  | **DXT5 desde la caché (072)** | **5,4 s** (12,8 MiB de caché en 1,5 s; sonidos 2,3 s) | **52,6 MiB** | 16,7 MiB | 21,0 ms | 1 |

  - En las tres, 60 fps durante la carga; solo 2–3 frames de 20–22 ms.
  - El pool RAM de vitaGL no cambia (25,5 de 62 MiB libres): las texturas van a VRAM. **64 MiB bastan.**
  - Heap +15 MiB por los sonidos en PCM (27,3 de 160 MiB usados).
- **A mejorar:**
  - Liberar el acto de golpe cuesta 45 ms (frame de 62 ms). Habrá que hacerlo tras una pantalla de carga o por partes.
  - Los sonidos (2,3 s) son ahora lo más lento con la caché; se podrían guardar ya convertidos.
  - Hubo 1 corte de audio en 072, al empezar a leer la caché a la vez que la música; la causa no está comprobada.

## 18-12-2026 — El prototipo carga con el ResourceManager (builds 067–069)
- **Texturas y sonidos del prototipo** (20 imágenes y 8 efectos) ya no se cargan en el hilo principal: se piden al
  `ResourceManager` como grupos con nombre (`res::requestFiles`: «proto/titulo», «proto/texturas», «proto/sonidos») y se
  enlazan sin copiarlos (`sf::Texture::fromResource`, `sf::SoundBuffer::fromResource`).
- El título se pide primero y se espera (`res::waitFor`); el resto se carga en el núcleo 2 mientras se ve el título, después
  del calentamiento y de la música. La partida empieza cuando todo está enlazado; si algo faltara, se carga a la antigua.
- Los archivos pedidos así quedan fijos: `release()` por prefijo no los borra, y si un grupo vuelve a traer algo que ya
  estaba se queda lo de antes (el juego tiene sus punteros; un sonido puede estar sonando).
- Contador nuevo en el registro: «efectos N/M sonados» (sonados hasta el final / lanzados).
- `tools/jugar.sh` acepta `DXT=1` (sube `dxt-<etiqueta>.cfg`).
- **Medido en la .48:**
  - RGBA (067): todo listo 1,28 s después de empezar el juego; música del título a los **2,36 s** (antes 2,72).
  - DXT5 primera vez (068): 2,09 s, escribe 2 cachés; **desde la caché (069): 1,01 s**, 19 de 20 imágenes en DXT5.
  - 60 fps, frame máx. 18,0–20,3 ms (el de 20,3 es el cambio al primer piso en RGBA), 0 cortes, 0 fallos.
  - **Sonidos desde `res::sound` sonando:** 101–107 efectos sonados hasta el final en 70 s de partida.
  - Pool RAM de vitaGL: 25,5 de 62 MiB libres con el prototipo (36,5 usados, igual que antes).

## 18-12-2026 — ResourceManager: sonidos y caché DXT5 (builds 061–066)
- **Sonidos:** el `ResourceManager` carga también los `.wav` de cada grupo a PCM en el núcleo 2 (`res::sound`, listo para
  `audio::play`). Prueba con `sfx/player`, `sfx/menu` y `sfx/enemy/act1`: 87 sonidos, 7,1 MiB, 1,2 s.
- **Compresor DXT5 propio** (`port/src/dxt.*`): por bloque toma los dos colores más alejados (bien para pixel art) y alfa de
  8 niveles. Se sube ya comprimido con `glCompressedTexImage2D` (vitaGL lo reordena para la GPU).
- **Caché DXT5 por grupo** en `ux0:data/vagante/cache/dxt/<grupo>.vdx`: se crea la primera vez y después se lee de una vez.
  Se rehace sola si cambia algún archivo de `data.vra`. Imágenes con lados no múltiplos de 4: RGBA dentro de la misma caché.
- **Medido en la .48** (708 recursos: 621 imágenes + 87 sonidos, jugando):
  - RGBA: 3,7 s; VRAM 58,5 MiB libres.
  - DXT5 la primera vez: 8,7 s (comprimir 3,4 s, escribir la caché 1,5 s).
  - **DXT5 desde la caché: 1,8 s** (5 MiB en 0,6 s + sonidos); VRAM **68,9** MiB libres (10 MiB en vez de 25,3).
  - Frame máx. durante la carga 18,4–19,5 ms; 0 cortes de audio en todas.
- **A la vista (066 frente a 064):** el título, el caballero, los objetos y los decorados en DXT5 se ven como en RGBA; solo
  cambian algunos bloques sueltos.
- Lección: el reloj del juego y el de las capturas de `jugar.sh` no van alineados (el arranque varía unos segundos);
  para comparar a ojo, dejar lo que se quiere ver en pantalla bastante tiempo.

## 18-12-2026 — Live Area y fase 2: hitos 1 y 2 (builds 056–060)
- **Live Area** con las imágenes del usuario: icono, fondo, botón de inicio y `pic0` (PNG de 8 bits con paleta). Vista en la
  .48. Para ver los cambios hay que cerrar la Live Area abierta (despegar la esquina) y volver a abrirla; `content-rev` subido.
- **Hito 1 cerrado:** lo que faltaba (corte del salto al soltar, caída máxima) se queda con diseño propio; no se leen más
  funciones descompiladas para la lógica del juego.
- **Hito 2, `ResourceManager` (`port/src/resources.*`, código propio):** hilo en el núcleo 2 (prioridad 180) que recorre el
  índice de `data.vra`, lee (`sceIoPread`, ya se puede leer desde dos hilos) y descodifica; el hilo principal sube a la GPU
  ~1 ms por frame y las imágenes grandes por franjas de 32 KiB. Prueba `recursos-*.cfg` / `RECURSOS=1` (060): 621 imágenes
  (clase, interfaz, objetos, efectos, decorados; 17,3 MiB) en **3,0 s jugando**, frame máx. 19,4 ms, 0 cortes; leer 1,5 s y
  descodificar 0,95 s en el núcleo 2; VRAM 75,9 → 58,5 MiB libres. Antes (056–058): frames de 20–61 ms por subir de golpe y por
  recorrer el índice en el hilo principal.
- **Hito 3 (`GameEngine`, entidades, colisiones):** en pausa hasta decidir el enfoque (ver ROADMAP).

## 17-12-2026 — Arranque: de 7,1 s a 2,7 s hasta la música del título (builds 049–055)
- **vitaGL propia** (`tools/vitagl/compilar.sh` + `vitagl_vagante.patch`; baja vitaGL ee07531 a `work/vitagl`, LGPL-3.0):
  compilador de shaders bajo demanda, sin logotipo de arranque y con marcas de tiempo dentro de `vglInit`.
- **El compilador no era el culpable** (−0,4 s). Las marcas (052) muestran que los 3,7 s eran **reservar RAM**: ~17 ms por MiB
  (172 MiB del pool RAM 3,06 s, 26 MiB de PHYCONT 0,46 s). El prototipo usa 36,5 MiB del pool RAM y nada de PHYCONT.
  → pool RAM de 64 MiB (`[video] ram_vitagl` en config.ini) y sin PHYCONT/CDLG: `vglInit` 3,75 s → **1,26 s** (053).
- **El primer dibujo esperaba ~1,9 s** justo hasta que el núcleo 1 terminaba rooms.json y el primer piso, también con el hilo
  principal fijo en el núcleo 0 y el recolector de vitaGL en el núcleo 2. Causa probable: el hilo de carga reserva memoria sin
  parar y el principal no consigue el cerrojo de `malloc`. → calentamiento y música **antes** de lanzar la carga: calentamiento
  1869 → **19 ms**, música en marcha a los **2,72 s** (055). Con la carga en marcha, el título va a 60,6 fps (máx. 16,8 ms), 0 cortes.
- Hilo principal fijado al núcleo 0.

## 17-12-2026 — Fase 1 cerrada (builds 044–048)
- DXT5 comprobado a la vista (048): el prototipo se ve igual que en RGBA. Estrategia: carga por acto en RGBA y caché DXT5
  generada una vez (fase 2, `ResourceManager`).
- Nuevo modo de prueba `dxt-*.cfg`. Lección del agente: subir un archivo del mismo tamaño a la misma ruta dejó el anterior.
- Pendiente opcional (necesita permiso de descarga): vitaGL con el compilador de shaders bajo demanda, −4 s de arranque.

## 17-12-2026 — Fase 1: cierre de la capa de plataforma
- **Lector de `.ini` propio** (`port/src/ini.h/.cpp`): secciones, comentarios, booleanos sí/no, coma decimal. Primera vez crea
  `ux0:data/vagante/config/config.ini` con `[juego]` piloto/semilla/recorrido, `[video]` minimapa/dxt, `[mando]` saltar/atacar.
  **Visto en la .48 (044):** se creó y se leyeron 7 valores. Los `-*.cfg` de prueba siguen mandando sobre él.
- **Pools de vitaGL medidos** (`gfx::logPools`): VRAM 96 MiB (75,9 libres con el prototipo), RAM 172 MiB (135,5 libres),
  PHYCONT 26 MiB, CDLG 0. Se registran al cargar, cada minuto y al salir.
- **`RenderTexture` verificado:** minimapa del piso (100×64, un píxel por tesela) en la esquina superior derecha, con el
  jugador y la salida. Primera versión (6400 quads) costaba 13–16 ms al cambiar de piso → frames de 26 ms; rehecho como
  imagen de 100×64 + un sprite al `RenderTexture`: **visto en la 045, 3,9 ms**; frame máximo de 16,9 ms, 0 cortes.
- **Texturas:** todas las imágenes de `data.vra` en RGBA **no caben**: entraron 1754 de 2393 (79,8 MiB) antes de dejar 4 MiB
  de VRAM. Con DXT5 (`[video] dxt = 1`, vitaGL comprime al vuelo) **caben las 2393** (98,3 MiB en RGBA → 37,1 MiB, quedan 27 MiB
  de VRAM), pero comprimir en la consola cuesta **40 s** (RGBA: 13,7 s para el 73 %). vitaGL devuelve la VRAM unos frames
  después de borrar (70 ms).
- **Arranque:** `vglInitExtended` tarda **4122 ms** porque arranca el compilador de shaders (`libshacccg`), aunque los shaders de
  función fija se leen de la caché `ux0:data/shader_cache/v31` (ningún archivo nuevo: no se compila nada). Los 1,86 s del
  calentamiento son el **primer dibujo de cualquier tipo** (rectángulo sin textura), no de texturas; quedan escondidos tras
  rooms.json en el núcleo 1. Quitar los 4,1 s exige una vitaGL que arranque el compilador solo si falta un shader.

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
