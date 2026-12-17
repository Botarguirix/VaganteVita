# Arranque de Vagante (según el pseudocódigo de `main`, 1751 líneas)

Resumen propio del flujo, para reconstruirlo en orden. Direcciones en `work/ghidra/out/functions.tsv`.

## Orden de arranque
1. `Log::init`, reloj.
2. `ResourceManager::initialize` → hilos de carga (texturas y sonidos en cola: `queueLoadTextureTasks`,
   `queueLoadSoundTasks`, `runTasks`) y `finishInitialization`. Mientras, una pantalla de carga (`getNewLoadingTexture`).
3. `EJoystick::initialize`, `Input`, `Config::load`, `Input::load` (archivos `.ini` con boost `property_tree`).
4. `RenderWindow`, cadenas de identificadores (`Entity::initEntityStringIdentifiers`, `ItemAttribute::initAttributeStrings`,
   `Skill::initSkillStringIdentifiers`), `Stats::init`.
5. Steam Workshop / UGC → **quitar**.
6. `Client::Client` (el cliente es el juego local; el servidor y el online se quitan).
7. Bucle: `pollEvent` → `Input` → `EJoystick::update` → `Client::step` → `clear` → `Client::draw` → ImGui (quitar) → `display`.
8. Salida: limpiar `Client`, `EJoystick`, `Config`, `Input`, `ResourceManager`.

## Correspondencia con la capa de Vita
| Juego (PC) | Vita |
|---|---|
| `SFML::Init/ProcessEvent/Update`, `Window::pollEvent` | `sf::vitainput::poll()` una vez por frame; sin eventos de ventana |
| `EJoystick` (DirectInput/XInput) | `sf::Joystick` 0 = mando de la Vita (botones en orden Xbox) |
| `ResourceManager` + hilos MSVC (Concurrency Runtime) | Hilo de carga propio en el núcleo 2, leyendo `data.vra` con el índice guardado |
| `Config::load` / boost `property_tree` | Lector `.ini` propio sin excepciones; `config/` del usuario en `ux0:data/vagante/config` |
| `Client::step/draw` | Igual, con delta time; vista 480×272 escalada ×2 |
| Steam, Workshop, ImGui, `Client::commandLine*` | Fuera |

## Siguiente hito
Reconstruir `ResourceManager` (carga de todas las texturas y sonidos de `data.vra`, medir RAM/VRAM reales) y `Client` hasta
el `MainMenu`. Medir en la .48: tiempo de carga inicial, MiB de texturas y de sonidos.
