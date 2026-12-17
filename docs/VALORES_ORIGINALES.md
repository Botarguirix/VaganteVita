# Valores del original recuperados (fase 2.1)

Fecha: 17-12-2026. Método: tipos del PDB con `tools/pdb/pdb_types.py` (lector propio del flujo TPI) + ensamblador de Ghidra
(`tools/ghidra/ExportAsm.java`) anotado con `tools/pdb/anotar_asm.py`, que pone nombre a cada `[this + desplazamiento]`.
Salidas completas en `work/pdb/` (no se suben). Leyenda: ✅ leído en código lineal · ⚠️ sale de una expresión con ramas, revisar a mano.

## Estructuras
- 13 161 clases con sus campos y desplazamientos. Ejemplos: `Entity` 504 bytes (`x` 0xac, `y` 0xb0, `dx` 0xb4, `dy` 0xb8,
  `w` 0xc0, `h` 0xc4, `hp` 0x10c, `maxHp` 0x110), `Unit` 792 (`moveSpeed` 0x220), `Monster` 856, `Player` 31 168.
- El pseudocódigo de Ghidra pierde los desplazamientos (2072 `this->_padding_` solo en `Player.c`); el ensamblador anotado los recupera.

## Mundo y jugador
| Valor | Original | Prototipo | |
|---|---|---|---|
| Gravedad (`Level::gravity`) | 0,16 | 0,16 | ✅ |
| Salto (`Player::jumpSpeed`) | 3,5 | 3,5 | ✅ |
| Vida máxima | atributo[2] × 10 + 50 (mínimo 1); atributo[2] = Vitality según el orden de los menús | 6 | ✅ fórmula |
| `moveSpeed` | atributo[3] × 0,1 + 1,4 | provisional | ✅ fórmula · ⚠️ qué atributo es el [3] |
| Aceleración horizontal (`moveHorizontal`) | 0,1 por frame hasta `moveSpeed` (0,15 en otro caso, 0,3 en otro) | provisional | ⚠️ ramas |
| Escaleras (`moveUp`/`moveDown`) | subir −0,8 (−1,4 en otro caso), bajar 0,8 | provisional | ⚠️ ramas |
| Daño cuerpo a cuerpo | max(0, atr[0]·0,5 + atr[1]·0,25) + 1 + objetos | 1 | ✅ fórmula |
| Esqueleto (modo especial) | vida 100, `moveSpeed` 1,5 | — | ✅ |

## Enemigos del acto 1
| | Caja (w×h) | Vida | Velocidad | Daño | Otros |
|---|---|---|---|---|---|
| Rata | 10×5 | 5 × `healthScaleFactor` (1) | `moveSpeed` 1,1 | ⚠️ no está en el constructor | inmune a pinchos y encanto |
| Limo | 10×7 | ⚠️ no está en el constructor | — | 3–5 | salta cada 80–200 frames |
| Murciélago | 9×10 | ⚠️ se fija por registro, falta leerlo | — | 1–6 | — |
| Todos (`Monster`) | | | | | oro 1–4 (la rata 0), escala de vida y daño 1 |

## Pendiente
- Base de atributos de cada clase (caballero…) y el orden exacto del vector de atributos (STR, DEX, VIT, INT, LUCK según los menús; el [3] da velocidad).
- Vida de limo y murciélago, daño de la rata (buscar en `setLevel`/`step` o en tablas de datos).
- Leer a mano `moveHorizontal`, `jump` y `moveUp` (con ramas) antes de usar sus cifras.
