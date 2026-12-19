# Motor propio de VaganteVita (hito 3)

Fecha: 18-12-2026. El motor es **código propio**: no se traduce el código descompilado del original. Se apoya en tres
fuentes:
1. **Los datos del usuario, leídos en la consola**: `data.vra` (imágenes, sonidos), `rooms.json` (salas), `attacks.json`
   (guiones de ataque y armas) y `palettes.json` (variantes de color de los monstruos).
2. **Las cifras ya documentadas** en [VALORES_ORIGINALES](VALORES_ORIGINALES.md) (atributos, vida, física).
3. **Lo que se ve en el juego original** al jugarlo en el PC: tiempos, comportamientos, comparación de capturas.

Todo lo que sea interpretación propia lleva la marca **«provisional»** hasta compararlo con el original en el PC.

## Datos del juego que mueven el motor
| Tabla (final de data.vra) | Contenido | Uso en el motor |
|---|---|---|
| `rooms.json` | salas por acto (10×8 teselas, 6 valores por tesela), tamaños de acto | generador de pisos (ya en uso) |
| `attacks.json` → `attack-scripts` (31) | guiones de ataque: sprite de quien ataca, y fotogramas clave (duración, origen y giro del arma, fotograma del sprite, si golpea, carga, formas de golpe) | `Attack`: anima el ataque y da las formas de golpe de cada momento |
| `attacks.json` → `weapon-properties` (48) | armas: sprite en su hoja, ancla, `per-frame-duration`, formas de golpe (polígonos) con daño, empuje y aturdimiento, datos de proyectil | `WeaponDef` |
| `palettes.json` (50 grupos) | para cada monstruo: texturas y paletas de color (variantes) | variantes de color (más adelante) |

## Piezas
- **`GameData`**: lee y guarda las tablas una vez, al arrancar, en el núcleo 1 (como `rooms.json`).
- **`Attack`**: reproduce un guion de ataque con un arma. Lleva el tiempo, indica el fotograma clave actual, interpola la
  posición y el giro del arma, y da en coordenadas del mundo los polígonos de golpe activos.
  - Convención: origen en los pies de quien ataca (ancla 0,5 / 1); y negativa hacia arriba; mirando a la izquierda se
    refleja en x.
- **Colisiones**: los cuerpos contra las teselas ya están (`Body::move`). Los golpes se comprueban como **polígono contra
  caja** con ejes separadores (SAT). Más adelante habrá una rejilla espacial para entidades contra entidades.
- **Entidades** (✅ 098): base común `Actor` (cuerpo, vida, bando, golpe en curso, a quién ha tocado ya ese golpe).
  `Player`, `Enemy` y `Shot` (proyectil) heredan de ella; cada frame van todos a una lista (`Game::actors_`) y
  `resolveStrikes` prueba cada golpe activo contra todos los del otro bando (polígono contra caja). Los golpes por
  contacto y los proyectiles pasan por la misma función (`strike`), que reparte el daño al jugador o al monstruo.
- **Comportamientos** de los monstruos: diseño propio con los valores documentados, comparado a ojo con el original.

## Interpretaciones provisionales (a comparar con el original)
- **Duración de cada fotograma clave:** `per-frame-duration` del arma × `weapon-duration-factor`, redondeado, mínimo 1
  frame. Por ejemplo, la espada (7) hace el golpe completo en ~31 frames y el hacha (9) en ~40. El campo `frames` (3 en
  todos los de `player-swing`) queda sin uso por ahora.
- **Daño de un golpe:** al azar entre `damage-min` y `damage-max` de la forma que toca. Pendiente: cómo se suma el daño
  cuerpo a cuerpo del jugador (STR·0,5 + DEX·0,25 + 1).
- **Empuje y aturdimiento:** `knockback` y `stun-duration` de la forma; la escala está por calibrar.
- **Interpolación** lineal entre fotogramas clave.

## Orden de trabajo
1. ✅ Este documento.
2. ✅ (builds 088–089) `GameData` + `Attack` + polígono contra caja: el golpe del caballero con la espada sale de los
   datos. Verificado en la .48 con las formas de golpe dibujadas (`cajas-*.cfg`): la forma sigue la hoja en todas las
   posturas, y el daño es 3–5 (espada 2–5).
3. 🟡 (builds 090–093) Monstruos con ficha en una tabla por tipo (`kMonsters`: vida, caja, daño, velocidad, ataque) y
   primer ataque de monstruo desde los datos: el goblin pincha con `goblin-stab` por el mismo `Attack` y la misma prueba
   de polígono que el caballero. Falta: el jugador en la misma lista que los monstruos.
   - **Goblin, provisional:** vida 10, caja 10×13, velocidad 0,9, daño 1 + el del guion (0–1). Comportamiento propio:
     patrulla, persigue si ve al jugador a su altura (150 px), salta escalones y ataca a menos de 22 px.
   - **Desfase a comparar en el PC:** el sprite del ataque (32 px) se ancla en su centro (`weilder-anchor-x` 0,5), y así la
     hoja coincide con la forma de golpe, pero el cuerpo queda 6 px por detrás de la caja.
4. 🟡 (builds 094–097) **Colores** desde `palettes.json`: cada variante cambia los colores de «default» por los del mismo
   índice, comparando solo el RGB (el limo es semitransparente). Se preparan en el núcleo 1 mientras se ve el título;
   al empezar un piso solo se suben (0,7–1,1 ms). Reparto provisional: campeón 5 %, otra variante 25 %, el resto normal;
   el campeón solo cambia de color por ahora.
   **Monstruos nuevos del acto 1**, todo provisional (valores y comportamiento propios):
   - acechador (vida 6, daño 3–6): hierba en el suelo; si el jugador pasa por encima, avisa 10 frames, muerde 24 y se
     retrae; solo se le puede golpear mientras muerde;
   - bombardero (vida 3, daño 4–8): cuelga del techo; si el jugador pasa por debajo (140 px), cae y explota (radio 26 px);
   - mimo (vida 20, daño 4–8 al tocar): cofre que despierta a menos de 30 px o al golpearlo, se transforma (35 frames) y
     salta hacia el jugador.
5. ✅ (builds 098–102) **Lista de entidades** (ver «Piezas») y **jefes del acto 1**. Todo provisional menos los nombres:
   las acciones de cada jefe vienen de los enums del PDB (`GoblinKingActionType`, `DragonActionType`, `BossWorm::Behavior`);
   vida, tiempos, velocidades, daño y dónde salen son míos.
   - **Dónde:** cada tercer piso, en un suelo libre cerca de la salida; la salida queda cerrada (roja) hasta derrotarlo.
     Se turnan rey goblin, dragón y gusano. Barra de vida abajo con su nombre.
   - **Rey goblin** (vida 80, contacto 3–5): ruge al ver al jugador; anda hacia él; salta y pisa (6–10 si el jugador está
     en el suelo a menos de 44 px); levanta el hacha y carga (8–12; contra la pared queda aturdido 40 frames); llama a
     2 goblins (máx. 3 vivos). Sprites de 32×16 con el cuerpo a la izquierda: origen en x 12.
   - **Dragón** (vida 90, contacto 3–5): duerme (ronca); despierta a 80 px o al golpearlo; vuela a 60 px del jugador y
     56 por encima; escupe 3 bolas de fuego (5–8, `projectiles/fireball_small.png`) o se lanza en picado (6–10) y queda
     aturdido en el suelo 60 frames, que es cuando se le alcanza con la espada.
   - **Gusano** (vida 110, cabeza 6–10, cuerpo 3–5): bajo tierra hasta 140 px; atraviesa la roca; ronda, escupe 3 bolas
     de ácido que caen (4–7) y embiste (8–12). El cuerpo son segmentos sobre el rastro de la cabeza; las hojas de 256
     fotogramas de 32×32 aún no sé cómo se ordenan, así que se usa el primero girado.
   - **Pendiente de comparar en el PC:** todo lo anterior; qué bola de fuego usa el dragón; si el gusano tiene cuerpo
     golpeable; en qué piso del acto sale el jefe.
6. ✅ (builds 103–110) **Armas y clases.**
   - **Tipo de arma:** `type-flags` = `WeaponProperties::TypeFlags` del PDB (espada 1, daga 2, varita 4, arco 8,
     ballesta 16, vara 32, cuerpo a cuerpo 64, maza 128, mangual 256). El archivo no dice qué guion usa cada arma; mi
     emparejamiento (provisional): arco → `player-draw-bow`, ballesta → `player-draw-xbow`, cuerpo a cuerpo →
     `player-cqc-up`, daga y lanza → `player-stab`, pesadas → `player-heavy-swing`, el resto → `player-swing`.
   - **Arco y ballesta** (`manual-attack-stop`): mientras se mantiene el botón el guion se para en el último fotograma de
     tensar (`bow-draw-frames`); al soltar sale la flecha con su daño (`projectile-damage-min/max`). Provisional: con
     menos del 25 % de tensado no sale; velocidad 2 + 4 × tensado; cae 0,03 por frame; sprite `projectiles/dart.png`.
   - **Varitas y varas:** no tienen guion; lanzan un hechizo con los sprites «casting» y «cast_released» de la clase.
     Por `wand-type-flags`: fuego → bola de fuego, hielo → rayo de hielo, el resto → proyectil mágico; las varas,
     `magic-rod.png`. Daño provisional 2–4 + INT/3 (mago: 5–7).
   - **Clases** (`Player::PlayerClass`): caballero, pícaro, mago, desposeído, maestro de bestias (carpeta «ranger»),
     con los atributos de `setStartingAttributes` y vida VIT·10 + 50. Los sprites del guion se cambian a la carpeta de
     la clase. Arma inicial elegida por mí: espada, daga, varita de fuego, sin arma, arco.
   - **Pendiente de comparar en el PC:** el emparejamiento arma → guion, el arma inicial de cada clase, el daño de los
     hechizos y la velocidad de las flechas.
7. 🟡 (builds 111–129) **Objetos, mochila y tienda** (`items.cpp`).
   - **Del original:** los tipos (`Item::ItemType` del PDB: oro 0, poción de curar 6, de fuerza 13, de vitalidad 17,
     armas 43–98) y las ranuras de equipo (`Inventory::EquipmentSlots`). Cofres: las entidades «Chest» de cada sala
     de `rooms.json`, con `chestType` 0 (564) o 1 (31). Tienda: la tesela de tipo 8, que en el acto 1 llevan todas las
     salas de entrada (claves 257 y 260). Sprites: `items/potions.png` (celdas de 20 px, grande y pequeña),
     `chest.png` (16 px: cerrado y abierto por tipo), `monster/shopkeeper/idle.png`, `doodads/shop_*.png`,
     `gui/gold_coin.png`, `gui/menu_inventory.png`; sonidos de oro, cofre, poción, equipar y tendero.
   - **Provisional (mío):** hasta 4 cofres por piso; el cofre da 5–15 de oro y la mitad de las veces un objeto (el de
     tipo 1, siempre un arma); la mitad de los monstruos sueltan 1–4 de oro, el mimo un objeto y el jefe 30 de oro y
     un arma; la tienda, solo en el piso de antes del jefe, con poción de curar (25), un arma (40–70) y otra poción
     (60); curar da la mitad de la vida; vitalidad +1 VIT, fuerza +1 STR; el color de cada poción es fijo (el original
     lo baraja); mochila de 8; recoger y comprar con abajo, el oro solo tocándolo; triángulo abre la mochila (X usa,
     círculo tira); la mochila no para el juego.
   - **Pendiente:** el resto de objetos, que el tendero se enfade, y comparar todo lo anterior en el PC.
8. 🟡 (builds 130–134) **Equipo y pergaminos** (`items.cpp`).
   - **Del original:** ranuras `Inventory::EquipmentSlots` (cabeza, cuello, pecho, manos, anillo 1 y 2, pies); tipos
     `Item::ItemType` (amuleto 107, casco 123, anillo 139, armadura 155, botas 171, guantes 187, cada uno + 0–15;
     pergaminos 34–41); atributos `ItemAttribute::AttributeType` (STR 84 … LUK 90, DEFENSE 91). Sprites:
     `items/items-armor.png` (20 px, grande y pequeño, 8 por fila, dos filas por tipo: cascos, amuletos, anillos,
     armaduras, botas, guantes) y `items/scrolls.png` (12 colores); sonidos `equip_armor1` y `equip_jewelry1`.
   - **Provisional (mío):** casco, guantes y botas dan 1–2 de defensa, la armadura 2–4; anillos y amuletos +1 a un
     atributo (y a veces la pieza de defensa también); daño recibido × 10 / (10 + defensa), al menos 1; encantar: +1 al
     daño del arma (también flechas y hechizos) o +1 de defensa a una pieza; teletransporte a un suelo al azar; salto,
     impulso de 7 hacia arriba; revelar marca cofres, objetos y tienda en el minimapa; caos, otro al azar; color fijo de
     cada pergamino; botín: pociones 35 %, pergaminos 25 %, equipo 25 %, armas 15 %; precios: equipo 30 + 10 por punto,
     pergamino 30. El piloto se pone lo que le quepa en una ranura libre.
   - **Pendiente:** quitar maldición e identificar (no hay objetos malditos ni sin identificar); comparar todo en el PC.
9. 🟡 (builds 135–142) **Varitas, maná y tendero** (`magic.cpp`).
   - **Del original:** nombres y tipos de `attacks.json` (wand-fire, -ice, -lightning, -poison, -heal, -dig, -blink,
     -chaos, -broken; rod-magic, -spacer, -wave); campos del PDB `Weapon::wandCharges`, `wandBreakChance`, mana del
     jugador (`spellManaCostReduction`), `ShopKeeper::angry`, `wasJustHurtAngry`, `goldDropMin/Max`. Sprites de
     `projectiles/` (fireball, ice-bolt, poison_spore, magic-missile, spacer-rod, wave-rod, dart), `fx/lightning-ball`,
     `fx/healball`, `monster/shopkeeper/*` y el sonido `not_enough_mana`.
   - **Provisional (mío):** daño base + INT/3 + encantamiento (fuego 3–5, hielo 2–3, rayo 3–6, veneno 1–2, vara 2–4);
     quemado 3 s (1 cada 0,5 s), veneno 5 s (1 cada 0,75 s), congelado 2 s (jefes 0,7 s); el rayo salta a otro
     monstruo a menos de 80 px; curar 10 + 2·INT; cavar rompe 6 teselas (no el borde); salto hasta 96 px al sitio libre
     más lejano; caos, otra al azar. Cargas: 4 al empezar, 3–6 en el botín; recargar +4. Maná 10 + 5·INT, vara 5 por
     hechizo, +2 por segundo. La caja del hechizo va de los pies a la cabeza (si no, no da a las ratas). El mago empieza
     con la vara mágica. Tendero: 60 de vida, 1,6 de velocidad, tres perdigones de 3–6 cada 1,5 s a menos de 150 px,
     contacto 3–6, 50 de oro; se enfada al robarle (abajo dos veces sin oro) o al golpearle o dispararle.
   - **Pendiente:** si la varita se rompe al vaciarse (`wandBreakChance`), los orbes de maná (`ManaOrb`) y comparar todo
     en el PC.
10. 🟡 (builds 143–144) **Identificar y objetos malditos** (`items.cpp`).
   - **Del original:** `ItemGenerator::potionProperties` y `scrollProperties` (aspecto de cada tipo por partida),
     `ItemGenerator::identified` (qué tipos se conocen), `Item::identified`, `cursed`, `permanentCursed`; las pociones
     de `Item::ItemType` (curar 6, veneno 7, magia 12, FUE/INT/DES/SUE/VIT arriba 13–17, FUE abajo 23, VIT abajo 27) y
     los aspectos de `items/potions.png` y `items/scrolls.png`.
   - **Provisional (mío):** 16 aspectos de poción (frascos redondos y cuadrados, 8 colores) y 12 de pergamino, barajados
     con la semilla del mundo; beber o leer da a conocer el tipo; identificar: todo lo de la mochila y lo puesto;
     equipo del botín sin identificar (el de la tienda, sí), 15 % maldito (−1 o −2 a un atributo, −1 de defensa);
     ponérselo lo identifica y, si está maldito, no sale hasta leer quitar maldición (que también quita lo que restaba).
     Efectos: curar la mitad de la vida, veneno −1/5 (no mata), magia todo el maná, las de atributo ±1. El piloto, con
     poca vida, bebe curar si la conoce y, si no, prueba una desconocida.
   - **Pendiente:** `permanentCursed`, armas malditas, comparar en el PC.
