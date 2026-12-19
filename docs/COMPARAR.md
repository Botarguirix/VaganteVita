# Hito 4: qué comparar con el original en el PC

Todo lo que el motor propio tiene como **provisional** ([MOTOR](MOTOR.md)) se compara aquí con el juego original,
el de tu Steam, en el PC. Primero lo que se ve en el piso 1, que es el hito («primer piso jugable y fiel»); después, el
resto. Cada punto dice qué tengo ahora y cómo se mide.

**Cómo medir:** una grabación del PC a 60 fps (OBS o la barra de juego de Windows, Win + Alt + R) de unos segundos por
punto. Yo saco los fotogramas y cuento: frames de un golpe, píxeles de un salto, daño en la barra, etc. Las capturas
sueltas valen para lo que no se mueve (precios, nombres, textos de la mochila). Ni las grabaciones ni las capturas van
al repositorio: se quedan en `work/`.

## Cómo se maneja el original desde la consola (probado, 18-12-2026)
- **Lanzar:** `vagante.exe` desde su carpeta; ventana de 1280×720 y 60 fps (el contador sale arriba a la derecha).
- **Controles de teclado** (`config/input.ini`, por defecto): flechas mover, S saltar, D golpe cuerpo a cuerpo, F arco, A
  hechizo, W cambiar/cancelar, Espacio menú del jugador, E interactuar, Esc pausa. **Cuidado:** si en Opciones →
  Controles se elige «XInput Controller» para el jugador 1, `tryToUseJoystick` pasa a `true` y el teclado deja de
  entrar; se arregla con el juego cerrado, poniéndolo en `false` en `[Controller 0]`.
- **Empezar:** título → «New Game» (un clic) → en el campamento, Espacio abre el panel de clase y otro Espacio lo cierra
  → andar hasta la cueva y mantener la flecha arriba ante el aviso.
- **Medir:** grabar el área de juego con ffmpeg (`gdigrab` a 60 fps, ~56 reales) y sacar los fotogramas con sus tiempos.
  La cámara sigue al jugador y las salas son oscuras, así que la altura del salto no sale bien siguiendo colores: hace
  falta una sala iluminada o medir por tiempo en el aire.
- **Zoom de pantalla:** `viewZoom=1.5454545` en `config.ini`: un píxel de juego son ~1,55 de pantalla.

Leyenda: ⬜ por mirar · ✅ comparado y corregido · ➖ coincide.

## A. Piso 1 (el hito)

### Jugador
| # | Qué | Ahora | Cómo medirlo |
|---|---|---|---|
| A1 | Salto: altura y duración | ✅ medido (provisional ±20 %): impulso 5,0, gravedad 0,36 (largo ~34 px en ~28 frames) | 2.º vídeo del PC, 30 fps; falta repetir a 60 fps |
| A2 | Salto variable al soltar | medido el resultado: toque corto ~24 px en ~18 frames; mi corte (1 px/frame) lo reproduce | dos saltos: botón corto y largo |
| A3 | Carrera: velocidad y frenado | ≥ 1,8 px/frame medido (límite inferior; cámara con retraso); frenado sin medir | grabación andando de pared a pared |
| A4 | Caída máxima | 6 px/frame (mío, sin medir) | caída larga |
| A5 | Escaleras: velocidad | 0,8 px/frame | subir una escalera entera |
| A6 | Golpe de espada: duración | ✅ coincide: medido ~34 frames (±2) contra ~31 de `attacks.json`; estocada: preparación ~6, pausa ~12, hoja fuera ~15; punta ~32 px del cuerpo | 2.º vídeo del PC, 5 golpes al aire |
| A7 | Golpe: daño del jugador | ✅ medido: espada de cobre 2–5 + daño propio del Caballero (3) = 5–8 (golpes de 5 y 7); corregido, antes 2–5 | 2 murciélagos muertos de un golpe (19-12-2026) |
| A8 | Empuje al golpear | 2,2 × `knockback` (mío) | golpear a un limo |
| A9 | Invulnerable tras recibir un golpe | 60 frames | parpadeo tras un golpe |
| A10 | Empuje al recibir un golpe | 2 px/frame de lado, 2 arriba | dejarse golpear por un goblin |
| A11 | Pinchos: daño | 20 | caer en unos pinchos |

### Monstruos del acto 1
| # | Qué | Ahora | Cómo medirlo |
|---|---|---|---|
| A12 | Rata: velocidad, daño (0) | 1,1; no daña | grabación de una rata |
| A13 | Limo: salto, alcance, daño | salta cada 70 frames a < 160 px; 3–5 | dejarse tocar |
| A14 | Murciélago: cuándo despierta, vuelo | daño ✅ medido 4–7 (5 golpes) → 4–9 en el port; vida 5 confirmada (muere de un golpe de 5); despertar y vuelo sin medir | 2 peleas grabadas (19-12-2026) |
| A15 | Goblin: vista, ataque, vida | ✅ daño medido: 5–9 por golpe (antes 1–2, corregido). Ritmo medido ~1,1 s entre aciertos (mío: 50 frames + invulnerabilidad; sin tocar). Vida sin medir | pelea grabada en el PC (19-12-2026) |
| A16 | Acechador | avisa 10 frames, muerde 24; vida 6, daño 3–6 | pisarlo |
| A17 | Bombardero | cae a 140 px; radio 26; 4–8 | pasar por debajo |
| A18 | Mimo | despierta a 30 px; vida 20; 4–8 | abrir un mimo |
| A19 | Colores: cuántos salen de otro color / campeones | 25 % y 5 % (mío) | contar en 2–3 pisos |
| A20 | Desfase del goblin al atacar | el cuerpo, 6 px por detrás de la caja | grabación de cerca |

### Piso, botín y objetos
| # | Qué | Ahora | Cómo medirlo |
|---|---|---|---|
| A21 | Tamaño del piso y número de monstruos | 10×8 salas; ~37 monstruos | minimapa entero + contar |
| A22 | Cofres por piso y qué dan | hasta 4; 5–15 de oro y 50 % un objeto | abrir los de 2–3 pisos |
| A23 | Oro de los monstruos | 50 % sueltan 1–4; un murciélago dio 3 (cabe) | 10 bajas |
| A24 | Poción de curar | la mitad de la vida | beberla con poca vida |
| A25 | Mochila: casillas y si para el juego | 8; no para | abrirla delante de un monstruo |
| A26 | Recoger y comprar: botón | abajo (el oro, tocándolo) | captura de la ayuda en pantalla |

## B. Resto del acto 1

| # | Qué | Ahora | Cómo medirlo |
|---|---|---|---|
| B1 | En qué piso sale la tienda; qué vende y a qué precio | piso de antes del jefe; curar 25, arma 40–70, otra 60 | captura de 2 tiendas |
| B2 | Qué hace el tendero al robarle o golpearle | persigue, 3 perdigones 3–6, vida 60, suelta 50 | (opcional) grabación |
| B3 | En qué piso sale el jefe y dónde | cada tercer piso, junto a la salida | llegar al jefe |
| B4 | Rey goblin: vida, golpes, invocación | vida 80; pisotón 6–10, carga 8–12; 2 goblins | pelea grabada |
| B5 | Dragón | vida 90; 3 bolas 5–8; picado 6–10 | pelea grabada |
| B6 | Gusano | vida 110; ácido 4–7; embestida 8–12; ¿cuerpo golpeable? | pelea grabada |

## C. Clases, armas y magia

| # | Qué | Ahora | Cómo medirlo |
|---|---|---|---|
| C1 | Arma inicial de cada clase | espada, daga, vara mágica, nada, arco | captura al empezar con cada una |
| C2 | Qué guion usa cada tipo de arma (estocada, pesado…) | emparejamiento mío | un golpe con cada tipo |
| C3 | Flecha: velocidad, caída, tensado mínimo | 2 + 4·tensado; 0,03; 25 % | grabación de 3 flechas |
| C4 | Daño de los hechizos | 2–4 + INT/3 | golpes para matar un goblin |
| C5 | Maná: cuánto hay, coste, recuperación | 10 + 5·INT; 5 por hechizo; 2/s | grabación de la barra |
| C6 | Cargas de las varitas; ¿se rompen? | 4 (3–6 del botín); no se rompen | usar una varita hasta vaciarla |
| C7 | Efecto de cada varita | ver MOTOR §9 | una por una |

## D. Equipo, pergaminos e identificar

| # | Qué | Ahora | Cómo medirlo |
|---|---|---|---|
| D1 | Defensa: cuánto reduce | daño × 10 / (10 + defensa) | mismo golpe con y sin armadura |
| D2 | Valores de las piezas | casco/guantes/botas 1–2, armadura 2–4, joyas +1 | capturas de la mochila |
| D3 | Malditos: cuántos y qué restan | 15 %; −1/−2 a un atributo | capturas |
| D4 | Pergaminos: efecto de cada uno | ver MOTOR §8 | leerlos |
| D5 | Identificar: ¿uno o todo? | todo lo de la mochila | leerlo con varias cosas |
| D6 | Pociones: efecto y cuántas hay | 10 tipos (MOTOR §10) | beberlas |
