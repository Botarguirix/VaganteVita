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
| Vida máxima | VIT × 10 + 50 (mínimo 1) → **caballero 100** | 6 | ✅ |
| `moveSpeed` | SPD × 0,1 + 1,4 → **caballero 1,5** | provisional | ✅ |
| Aceleración horizontal (`moveHorizontal`) | 0,1 por frame hasta `moveSpeed` (0,15 en otro caso, 0,3 en otro) | provisional | ⚠️ ramas |
| Escaleras (`moveUp`/`moveDown`) | subir −0,8 (−1,4 en otro caso), bajar 0,8 | provisional | ⚠️ ramas |
| Daño cuerpo a cuerpo | max(0, STR·0,5 + DEX·0,25) + 1 + objetos → **caballero 3** | 1 | ✅ |
| Esqueleto (modo especial) | vida 100, `moveSpeed` 1,5 | — | ✅ |

## Atributos de clase (`PlayerCustomizer::setStartingAttributes`)
Orden del enum `Player::PlayerStat`: STR, DEX, VIT, SPD, STA, INT, LUK. Clases (`Player::PlayerClass`): KNIGHT 0, ROGUE 1, MAGE 2,
DEPRIVED 3, BEASTMASTER 4, SKELETON 5.

| Clase | STR | DEX | VIT | SPD | STA | INT | LUK |
|---|---|---|---|---|---|---|---|
| Caballero | 3 | 2 | 5 | 1 | 0 | 3 | 0 |
| Pícaro | 1 | 4 | 3 | 1 | 0 | 3 | 1 |
| Mago | 0 | 2 | 1 | 1 | 0 | 10 | 0 |
| Desposeído | 3 | 4 | 5 | 1 | 3 | 4 | 1 |
| Maestro de bestias | 3 | 2 | 2 | 1 | 1 | 1 | 1 |

El trasfondo elegido (campo de 1 byte en `Player+0x824`) suma o resta después (p. ej. trasfondo 1: STR +2, INT −2).

## Enemigos del acto 1
| | Caja (w×h) | Vida | Velocidad | Daño | Otros |
|---|---|---|---|---|---|
| Rata | 10×5 | 5 × `healthScaleFactor` (1) | 1,1 (1,6 tras recibir daño) | ⚠️ no está en sus funciones | inmune a pinchos y encanto |
| Limo | 10×7 | 9 × `healthScaleFactor` (variantes mayores) | 0,2 (1,8 en otra variante) | 3–5 | salta cada 80–200 frames |
| Murciélago | 9×10 | 5 × `healthScaleFactor` | 0,4–0,8 | 1–6 | — |
| Todos (`Monster`) | | | | | oro 1–4 (la rata 0), escala de vida y daño 1 |

## Pendiente
- Daño de la rata (no se fija en sus funciones: puede venir de `Unit`/`Monster` o de `attacks.json`).
- Qué variante de limo usa cada valor (9 de vida y velocidad 0,2 frente a 1,8).
- Leer a mano `moveHorizontal`, `jump` y `moveUp` (con ramas) antes de usar sus cifras.
