// Prototipo jugable de VaganteVita (código propio). Todo el arte, las salas y el sonido se leen en tiempo de
// ejecución del data.vra del usuario; el VPK no lleva nada del juego. Lo marcado "provisional" está pendiente de
// comparar con el original en el PC.
#pragma once
#include "../sf/Graphics.hpp"
#include "../sf/Text.hpp"
#include "../sf/Audio.hpp"
#include "../sf/Window.hpp"
#include "combat.h"
#include <map>
#include <memory>
#include <cstdint>
#include <vector>

namespace proto {

const int TILE = 16, ROOM_W = 10, ROOM_H = 8;
enum TileType { Empty = 0, Solid = 1, Ladder = 3, Spikes = 4, Platform = 6, Shop = 8, Water = 9 };

struct Tile { int8_t type = Empty; int16_t layer[5] = {-1, -1, -1, -1, -1}; };

// Mando lógico: lo rellena el mando real o el piloto automático.
struct Pad { bool left = false, right = false, up = false, down = false, jump = false, attack = false; };

class Level {
public:
    bool build(int act, int gridW, int gridH, uint32_t seed);
    int w() const { return w_; }
    int h() const { return h_; }
    bool solid(int tx, int ty) const;
    bool platform(int tx, int ty) const;
    bool spikes(int tx, int ty) const;
    bool ladder(int tx, int ty) const;
    bool node(int tx, int ty) const { return standable(tx, ty) || ladder(tx, ty); }
    bool standable(int tx, int ty) const;   // libre en (x,y) (el jugador mide 14 px < 1 tesela), suelo debajo, sin pinchos
    void drawLayers(sf::RenderTarget& t, const sf::FloatRect& view, int from, int to) const;
    void drawSpikes(sf::RenderTarget& t, const sf::FloatRect& view) const;
    void drawWater(sf::RenderTarget& t, const sf::FloatRect& view, float time) const;
    sf::Vector2f spawn() const { return spawn_; }
    sf::Vector2f exit() const { return exit_; }
    unsigned roomsUsed() const { return rooms_; }
    std::vector<sf::Vector2i> floorCells() const;
    void reach(sf::Vector2i from, std::vector<int>& prev, const std::vector<std::pair<int, int>>* banned = nullptr,
               int stopAt = -1) const;
    int gridW() const { return gw_; }
    int gridH() const { return gh_; }
    unsigned repairs = 0;
private:
    int w_ = 0, h_ = 0, gw_ = 0, gh_ = 0;
    std::vector<Tile> t_;
    sf::Vector2f spawn_, exit_;
    unsigned rooms_ = 0;
};

// Cuerpo con caja alineada a ejes; pos = centro de los pies.
struct Body {
    sf::Vector2f pos, vel;
    float hw = 4, hh = 12;
    bool onGround = false, hitWall = false;
    void move(const Level& lv, float f, bool dropThrough = false);
    sf::FloatRect box() const { return sf::FloatRect(pos.x - hw, pos.y - hh, hw * 2, hh); }
};

class Player {
public:
    void reset(sf::Vector2f p);
    void step(const Level& lv, const Pad& pad, float frames);
    void draw(sf::RenderTarget& t) const;
    bool attacking() const { return atk.hitting(); }   // el tramo actual del guion golpea (attacks.json)
    game::Attack atk;                                   // golpe en curso: player-swing + espada, de attacks.json
    Body b;
    bool facingLeft = false, jumpHeld = false, attackHeld = false, climbing = false;
    float animT = 0, idleT = 0, attackT = -1, hurtT = 0, dropT = 0;
    int hp = 100, maxHp = 100, attackId = 0;   // caballero: VIT 5 → 5·10 + 50 (Player::updateStats)
    int meleeDamage = 3;                       // caballero: STR 3·0,5 + DEX 2·0,25 + 1
    bool justJumped = false, justLanded = false, justSwung = false;
};

// Monstruos: un tipo por clase del original (Entity::EntityType), con su ficha en una tabla (kMonsters, proto.cpp).
enum EnemyKind { Rat, Slime, Bat, Goblin, Lurker, DiveBomber, Mimic, NumKinds };
struct MonsterDef {
    const char* name;
    int hp;                   // vida con healthScaleFactor 1
    float hw, hh;             // media anchura y altura de la caja
    int minDmg, maxDmg;       // daño por contacto (0: no hace daño al tocar)
    float speed;
    const char* attack;       // guion de attacks.json, o nullptr
    bool provisional;         // valores propios, sin medir en el original
    const char* palGroup;     // grupo de palettes.json, o nullptr
    int weight;               // peso al repartir los monstruos de un piso (provisional)
};
const MonsterDef& monsterDef(EnemyKind k);
struct Enemy {
    EnemyKind kind;
    Body b;
    int hp = 2, dir = 1, lastHit = -1, minDmg = 1, maxDmg = 1;
    float t = 0, hurtT = 0, deadT = -1, anim = 0, atkCool = 0;
    bool awake = false, atkDone = false;
    int pal = 0, state = 0;   // pal: variante de color (palettes.json); state: fase propia del monstruo
    float stateT = 0;
    game::Attack atk;         // ataque en curso (attacks.json), por el mismo camino que el del jugador
};

// Piloto automático: busca un camino entre casillas donde se puede estar de pie (andar, saltar, caer) hasta la
// salida, lo sigue y ataca a lo que tenga delante. Sirve para jugar partidas enteras sin manos y medir.
class Autopilot {
public:
    bool plan(const Level& lv, sf::Vector2f from, sf::Vector2f to);
    Pad drive(const Level& lv, const Player& p, const std::vector<Enemy>& en, float frames);
    size_t pathLen() const { return path_.size(); }
    void newFloor() { banned_.clear(); stuckFloor = 0; bestLeft_ = (size_t)-1; progressT = 0; }
    unsigned stuckFloor = 0;   // atascos en este piso
    unsigned replans = 0, stuck = 0, noPath = 0, offPath = 0;
private:
    std::vector<sf::Vector2i> path_;
    std::vector<std::pair<int, int>> banned_;   // aristas (casilla origen, destino) que no supo recorrer
    size_t next_ = 0;
    float stuckT = 0, jumpCool = 0, swingCool = 0, ignoreT = 0, progressT = 0;
    size_t bestLeft_ = (size_t)-1;   // lo menos que ha faltado de camino desde el último atasco
    sf::Vector2f lastPos_, goal_;
};

class Game {
public:
    bool init(bool autoplay);
    void frame(float dt);
    sf::RenderWindow window;
    float logicMs = 0, drawMs = 0, swapMs = 0;
    sf::Vector2f playerPos() const { return player_.b.pos; }
    bool playerOnGround() const { return player_.b.onGround; }
    int playerHp() const { return player_.hp; }
    unsigned floorNum() const { return floor_; }
    unsigned kills = 0, deaths = 0, floorsCleared = 0, hitsTaken = 0, floorsRejected = 0;
    unsigned enemiesAlive() const;
    int lastHitDamage = 0;   // daño del último golpe del jugador (registro)
    unsigned hitsDealt = 0, damageDealt = 0, dmgMinSeen = 999, dmgMaxSeen = 0;   // golpes del jugador (registro)
    unsigned monsterSwings = 0, monsterHits = 0, monsterDmgMin = 999, monsterDmgMax = 0;   // ataques de monstruos (registro)
    unsigned spawned[NumKinds] = {};                                                       // monstruos creados por tipo
    unsigned variants = 0, recolored = 0;      // monstruos con variante de color en el piso; texturas recoloreadas
    float recolorMs = 0;
    unsigned lurkerBites = 0, bomberBlasts = 0, mimicWakes = 0, specialHits = 0;   // registro de los monstruos nuevos
    bool autoplay = false;
    void (*debugOverlay)() = nullptr;   // se llama justo antes de presentar el frame
    uint32_t fixedSeed = 0;   // mundo fijo (semilla-*.cfg): misma semilla en cada arranque y al reiniciar tras morir
    bool showHitboxes = false;            // cajas-*.cfg: dibuja las formas de golpe y las cajas de los cuerpos
    bool showMinimap = true;              // config.ini [video] minimapa
    int jumpButton = 0, attackButton = 2;  // config.ini [mando]: índices de botón (cruz 0, círculo 1, cuadrado 2…)
    float tourSecs = 0;   // modo recorrido (recorrido-*.cfg): segundos por piso antes de teletransportar a la salida
    Autopilot bot;
private:
    enum State { Title, Playing, Dead } state_ = Title;
    void newFloor();
    void spawnEnemies(uint32_t seed);
    void stepEnemies(float f);
    void drawEnemies();
    void hurtPlayer(int dmg, float fromX);
    void buildMinimap();
    sf::RenderTexture minimap_;   // un píxel por tesela; se pinta una vez por piso (prueba de RenderTexture, fase 1)
    sf::Texture minimapTiles_;
    bool minimapOk_ = false;
    Level level_;
    Player player_;
    std::vector<Enemy> enemies_;
    std::vector<std::vector<sf::Vector2f>> hitPolys_;     // formas de golpe del jugador en este frame (mundo)
    std::vector<const game::HitShape*> hitShapes_;
    std::vector<std::vector<sf::Vector2f>> mPolys_;       // formas de golpe de un monstruo (temporal)
    std::vector<const game::HitShape*> mShapes_;
    std::map<std::pair<const sf::Texture*, int>, std::unique_ptr<sf::Texture>> recolor_;   // (textura, variante) → copia
    const sf::Texture& tex(const sf::Texture& base, int pal) const;
    void prepareVariants();
    void stepSpecial(Enemy& e, sf::Vector2f d, const sf::FloatRect& pb, float f);
    void drawHitboxes();
    sf::View view_{sf::FloatRect(0, 0, 480, 272)};
    sf::Font font_;
    sf::Text text_;
    sf::Texture title_;
    sf::Music music_;
    sf::SoundBuffer sJump_, sLand_, sConfirm_, sSwing_, sHitE_, sHurt_, sSlimeDie_, sBatHurt_, sLurk_, sBoom_, sMimic_, sGobHurt_;
    sf::Sound jump_, land_, confirm_, swing_, hitE_, hurt_, die_, batHurt_, lurk_, boom_, mimicS_, gobHurt_;
    uint32_t seed_ = 1, restartSeed_ = 1, dmgRng_ = 0x9e3779b9;
    unsigned floor_ = 0;
    bool prevAttackTest_ = false;
    bool prevX_ = false, prevStart_ = false, prevSelect_ = false;
    float titleT_ = 0, deadT_ = 0, floorT_ = 0;
    bool resReady_ = false;   // texturas y sonidos del prototipo ya enlazados desde el ResourceManager
    uint64_t resT0_ = 0;
    bool bindResources();
};

struct Assets {
    sf::Texture tiles[5];
    sf::Texture idle, walk, jump, fall, swing, slash, spikes, climb, exitDoor;
    sf::Texture ratRun, ratDead, slimeStand, slimeJump, bat;
    sf::Texture gobStand, gobWalk, gobJump, gobAttack, gobHurt, gobDead;
    sf::Texture lurkAttack, lurkRetract, lurkDead, bombHang, bombFall, bombExplode, mimic, mimicTransform, mimicActive, mimicHurt;
    sf::Texture weapons;   // gfx/items/items-weapons.png (hoja de armas de attacks.json)
    void request();                  // las pide al ResourceManager (núcleo 2)
    bool bind(bool loadMissing);     // las enlaza si ya están; loadMissing: las que falten, a la antigua (hilo principal)
};
Assets& assets();
void startRoomsLoad();
bool roomsReady();

}  // namespace proto
