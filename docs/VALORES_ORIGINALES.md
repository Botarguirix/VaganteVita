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
| Aceleración horizontal (`moveHorizontal`) | suelo 0,6; girando en el suelo 0,2; aire 0,25; agua 0,1; tope ±`moveSpeed` | igual | ✅ |
| Rozamiento (`Player::step`) | cada frame ×0,8 en el suelo, ×0,9 en el aire (×0,85 en el agua) | igual | ✅ |
| Escaleras (`moveUp`/`moveDown`) | subir 0,8, bajar 0,8 (el −1,4 es de otra rama, que coloca a otra entidad) | igual | ✅ |
| Salto (`Player::jump`) | 3,5 hacia arriba; ×1,2 saliendo de una voltereta; ×0,7 con un indicador local sin identificar | 3,5 | ✅ base |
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
| Rata | 10×5 | 5 × `healthScaleFactor` (1) | 1,1 (1,6 tras recibir daño) | 0 (fauna del entorno, no ataca) | inmune a pinchos y encanto |
| Limo | 10×7 | 9 × `healthScaleFactor` (variantes mayores) | 0,2 (1,8 en otra variante) | 3–5 | salta cada 80–200 frames |
| Murciélago | 9×10 | 5 × `healthScaleFactor` | 0,4–0,8 | 1–6 | — |
| Todos (`Monster`) | | | | | oro 1–4 (la rata 0), escala de vida y daño 1 |

## Pendiente
- Qué variante de limo usa cada valor (9 de vida y velocidad 0,2 frente a 1,8).
- Qué activa el ×0,7 del salto y cómo corta el original el salto al soltar el botón (el prototipo lo limita a −1).
- Caída máxima del jugador.
