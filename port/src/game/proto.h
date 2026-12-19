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
#include <string>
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
    bool standable(int tx, int ty) const;
    bool dig(int tx, int ty);               // varita de cavar: quita una tesela de roca (no el borde del piso)   // libre en (x,y) (el jugador mide 14 px < 1 tesela), suelo debajo, sin pinchos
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
    // Entidades de rooms.json de las salas elegidas: cofres ("Chest", con "chestType") y teselas de tienda (tipo 8)
    struct Spot { sf::Vector2f pos; int type; };
    const std::vector<Spot>& chestSpots() const { return chests_; }
    const std::vector<sf::Vector2f>& shopSpots() const { return shops_; }
private:
    std::vector<Spot> chests_;
    std::vector<sf::Vector2f> shops_;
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

// Lo común a todo lo que vive en el piso (jugador, monstruos, jefes, proyectiles): cuerpo, vida, bando y golpe en
// curso. Todos van en una sola lista (Game::actors_) y los golpes entre bandos se resuelven en un mismo bucle
// (Game::resolveStrikes) con la misma prueba de polígono contra caja.
enum Team { TeamPlayer, TeamMonster };
struct Actor {
    int8_t what = 0;                     // 0 jugador, 1 monstruo, 2 proyectil
    Body b;
    Team team = TeamMonster;
    int hp = 1, maxHp = 1;
    float hurtT = 0;                     // > 0: recién golpeado (invulnerable el jugador; parpadeo)
    game::Attack atk;                    // golpe en curso (attacks.json)
    int atkBonus = 0;                    // se suma al daño de la forma que toca (provisional)
    int atkRand = 0;                     // y además 0..atkRand al azar
    unsigned struckSerial = 0;           // golpe (Attack::serial) al que pertenece struck
    std::vector<const Actor*> struck;    // a quién ha tocado ya el golpe en curso (un acierto por golpe y objetivo)
};

// Clases (Player::PlayerClass del PDB) con sus atributos (PlayerCustomizer::setStartingAttributes). La carpeta de sprites
// del maestro de bestias es «ranger». El arma inicial es elección propia (provisional): el kit del original no está medido.
struct ClassDef { const char* name; const char* folder; int str, dex, vit, spd, sta, intel, luk; const char* weapon; };
const int NumClasses = 5;
const ClassDef& classDef(int c);

// Proyectiles: 0 fuego del dragón, 1 ácido del gusano, 2 flecha, 3 proyectil mágico, 4 bola de fuego, 5 rayo de hielo,
// 6 disparo de vara
enum ShotKind { ShotDragonFire, ShotAcid, ShotArrow, ShotMagic, ShotFire, ShotIce, ShotRod, ShotElec, ShotPoison, ShotDig,
                ShotSpacer, ShotWave, ShotPellet };

// Objetos (Item::ItemType del PDB): oro, pociones, pergaminos, armas de attacks.json y equipo. El equipo y los
// pergaminos usan el valor de ItemType tal cual (casco 123 + n, n = 0–15, igual que su sitio en items-armor.png).
enum ItemKind {
    ItemGold = 0, ItemPotionHeal = 6, ItemPotionPoison = 7, ItemPotionMagic = 12, ItemPotionStrUp = 13, ItemPotionIntUp = 14,
    ItemPotionDexUp = 15, ItemPotionLukUp = 16, ItemPotionVitUp = 17, ItemPotionStrDown = 23, ItemPotionVitDown = 27,
    ItemScrollReveal = 34, ItemScrollEnchant, ItemScrollTeleport, ItemScrollChaos, ItemScrollRecharge, ItemScrollUncurse,
    ItemScrollIdentify, ItemScrollJump,                                            // 34–41
    ItemWeapon = 43,
    ItemAmulet = 107, ItemHelmet = 123, ItemRing = 139, ItemShirt = 155, ItemBoots = 171, ItemGloves = 187, ItemEquipEnd = 203
};
// Inventory::EquipmentSlots del PDB
enum EquipSlot { SlotHead, SlotNeck, SlotChest, SlotHands, SlotRing1, SlotRing2, SlotFeet, NumSlots };
// ItemAttribute::AttributeType del PDB: los secundarios STR 84 … LUK 90 (atributos de la clase) y DEFENSE 91
const int AttrStr = 84, AttrLuk = 90, AttrDefense = 91;
struct Item {
    int kind = ItemGold, count = 1;            // oro: count = monedas
    const game::WeaponDef* weapon = nullptr;   // ItemWeapon
    int plus = 0;                              // encantamiento: arma +daño, equipo +defensa
    int def = 0;                               // equipo: defensa (ATTRIBUTE_DEFENSE)
    int attr = 0, attrVal = 0;                 // equipo: un atributo secundario (AttrStr…AttrLuk) y cuánto suma
    Body b;
    float t = 0;
    int price = 0;                             // > 0: en un pedestal de la tienda
    int charges = -1;                          // varitas: cargas que le quedan (-1: no es varita)
    bool identified = true, cursed = false;    // equipo (Item::identified, Item::cursed): sin identificar no se ven sus valores
    bool gone = false;
};
inline bool isEquip(int k) { return k >= ItemAmulet && k < ItemEquipEnd; }
inline bool isScroll(int k) { return k >= ItemScrollReveal && k <= ItemScrollJump; }
inline bool isPotion(int k) { return k > 5 && k < 32; }
int equipSlotOf(int kind);                     // ranura natural (los anillos, SlotRing1)
std::string itemName(const Item& it);
struct Chest { sf::Vector2f pos; int type = 0; bool open = false; float t = 0; };
const int InvSlots = 8;                        // casillas de la mochila (provisional)

class Player : public Actor {
public:
    Player() { team = TeamPlayer; hp = maxHp = 100; }
    void setClass(int c);                      // atributos, vida (VIT·10 + 50, Player::updateStats) y arma inicial
    void setWeapon(const game::WeaponDef* w);
    void reset(sf::Vector2f p);
    void step(const Level& lv, const Pad& pad, float frames);
    void draw(sf::RenderTarget& t) const;
    bool attacking() const { return atk.hitting(); }   // el tramo actual del guion golpea (attacks.json)
    bool facingLeft = false, jumpHeld = false, attackHeld = false, climbing = false;
    float animT = 0, idleT = 0, attackT = -1, dropT = 0;
    int meleeDamage = 3;                       // caballero: STR 3·0,5 + DEX 2·0,25 + 1
    bool justJumped = false, justLanded = false, justSwung = false;
    int cls = 0;
    int str = 0, dex = 0, vit = 0, spd = 0, sta = 0, intel = 0, luk = 0;   // atributos (las pociones los suben)
    Item equip[NumSlots];                      // equipo puesto (Inventory::EquipmentSlots)
    bool worn[NumSlots] = {};
    int bonus[7] = {};                         // lo que suma el equipo a STR…LUK
    int defense = 0;                           // suma de la defensa del equipo (+ encantamientos)
    int weaponPlus = 0;                        // encantamiento del arma en la mano
    int stat(int attr) const;                  // atributo con el equipo (AttrStr…AttrLuk)
    void updateStats();                        // vida máxima, daño y defensa a partir de atributos y equipo
    const game::WeaponDef* weapon = nullptr;
    float castT = -1;                          // varitas y varas: lanzando un hechizo (frames)
    float mp = 0; int maxMp = 0;               // maná (las varas lo gastan; se recupera solo)
    int charges = -1;                          // cargas de la varita en la mano (-1: no es varita)
    bool castNow = false, fizzle = false, noMana = false;   // avisos para Game (soltar el hechizo, sin cargas, sin maná)
    bool released = false;                     // arco: ya se soltó la flecha de este tensado
    unsigned draws = 0, cancels = 0, casts = 0;  // registro: tensados, soltados sin fuerza, hechizos
    struct ShotReq { bool want = false; int kind = 0; sf::Vector2f pos, vel; int minD = 1, maxD = 1; float kb = 0; } shot;
    bool ranged() const { return weapon && (weapon->type & (game::W_BOW | game::W_XBOW)); }
    bool caster() const { return weapon && (weapon->type & (game::W_WAND | game::W_ROD)); }
};

// Monstruos: un tipo por clase del original (Entity::EntityType), con su ficha en una tabla (kMonsters, proto.cpp).
enum EnemyKind { Rat, Slime, Bat, Goblin, Lurker, DiveBomber, Mimic, ShopKeeper, GoblinKing, Dragon, Worm, NumKinds };
const int FirstBoss = GoblinKing;   // los jefes no salen al repartir los monstruos (peso 0)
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
struct Enemy : Actor {
    Enemy() { what = 1; }
    EnemyKind kind = Rat;
    int dir = 1, minDmg = 1, maxDmg = 1;
    float t = 0, deadT = -1, anim = 0, atkCool = 0;
    bool awake = false, atkDone = false, summoned = false;
    int pal = 0, state = 0;   // pal: variante de color (palettes.json); state: fase propia del monstruo
    float stateT = 0;
    float t2 = 0;             // jefes: disparos hechos en la acción en curso
    sf::Vector2f aim;         // jefes: punto al que va o al que apunta
    std::vector<sf::Vector2f> trail;   // gusano: posiciones de la cabeza, para el cuerpo
    float burnT = 0, frozenT = 0, poisonT = 0, dotT = 0;   // estados de las varitas (fuego, hielo, veneno)
};

// Proyectil (bola de fuego del dragón, ácido del gusano): también un Actor, en la misma lista.
struct Shot : Actor {
    Shot() { what = 2; }
    int kind = 0;             // ShotKind
    int minDmg = 1, maxDmg = 1;
    float life = 0, anim = 0, kb = 0;
    int left = 0;             // varita de cavar: teselas que aún puede romper
    bool gone = false;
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
    unsigned playerDraws() const { return player_.draws; }
    unsigned playerCancels() const { return player_.cancels; }
    unsigned playerCasts() const { return player_.casts; }
    const char* playerWeapon() const { return player_.weapon ? player_.weapon->name.c_str() : "-"; }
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
    // lista de entidades: golpes resueltos en el bucle común, por bando del que golpea
    unsigned strikesByPlayer = 0, strikesByMonsters = 0, actorsMax = 0;
    // jefes
    int testBoss = 0;
    int playerClass = 0;                  // clase-*.cfg o el título (izquierda/derecha)
    std::string startWeapon;              // arma-*.cfg: arma inicial en vez de la de la clase
    unsigned playerShots = 0, playerShotHits = 0, weaponSwaps = 0;
    // objetos, inventario y tienda
    int testShop = 0;                     // tienda-*.cfg: tienda junto al jugador en el piso 1 (y 150 de oro)
    int testEquip = 0;                    // equipo-*.cfg: una pieza de cada ranura y pergaminos en la mochila; el piloto los usa
    unsigned scrollsRead = 0, dmgRaw = 0, dmgTaken = 0;   // daño recibido antes y después de la defensa
    // varitas, maná y tendero
    int testMagic = 0;                    // magia-*.cfg: cada varita y vara por turno contra ratas, en el piso 1
    int testSteal = 0;                    // robo-*.cfg: tienda sin oro; el piloto roba y el tendero se enfada
    unsigned spellUses[12] = {}, noCharges = 0, noManaTries = 0, tilesDug = 0, statusTicks = 0, statusHits = 0, chains = 0,
             keeperAngered = 0, keeperKilled = 0, itemsStolen = 0, keeperShots = 0;
    static const char* spellName(int fx);
    // identificar y maldiciones
    int testIdent = 0;                    // identificar-*.cfg: pociones, pergaminos y un anillo maldito sin identificar
    unsigned potionsLearned = 0, scrollsLearned = 0, itemsIdentified = 0, cursedWorn = 0, curseBlocked = 0, uncursed = 0;
    unsigned knownPotions() const;
    unsigned knownScrolls() const;
    int gold = 0;
    unsigned goldPicked = 0, itemsPicked = 0, chestsOpened = 0, chestsPlaced = 0, potionsDrunk = 0, itemsBought = 0,
             itemsEquipped = 0, itemsDropped = 0, shopsPlaced = 0, buyNoGold = 0, goldDropped = 0;
    unsigned invCount() const { return (unsigned)inv_.size(); }
    int playerDefense() const { return player_.defense; }                     // jefe-*.cfg: 1 rey goblin, 2 dragón, 3 gusano en el piso 1, junto al jugador
    unsigned bossesMet = 0, bossesKilled = 0, bossActions = 0, bossHits = 0, shotsFired = 0, shotHits = 0, summons = 0;
    int bossHpLeft = -1;
    float bossFightS = 0;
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
    void resolveStrikes();
    void strike(Actor& from, Actor& to, int dmg, float knockback);
    void hurtEnemy(Enemy& e, int dmg, float kbDir, float knockback, bool byPlayer);
    void spawnBoss(EnemyKind k, sf::Vector2f near);
    void stepBoss(Enemy& e, sf::Vector2f d, const sf::FloatRect& pb, float f);
    void stepShots(float f);
    void fire(int kind, sf::Vector2f from, sf::Vector2f vel, int minDmg, int maxDmg, Team team = TeamMonster, float kb = 0);
    bool hittable(const Actor& t) const;
    void cycleWeapon(int dir);
    float botBowT_ = 0;
    // objetos (items.cpp)
    std::vector<Item> items_, inv_;
    std::vector<Chest> chests_;
    bool shopOn_ = false, keeperLeft_ = false, invOpen_ = false, prevTri_ = false, prevDown_ = false, prevCircle_ = false;
    bool prevInvX_ = false, prevInvL_ = false, prevInvR_ = false, prevInvUD_ = false;
    int shopStage_ = 0, testChest_ = -1;
    sf::Vector2f keeper_;
    std::vector<sf::Vector2f> pedestals_;
    int invSel_ = 0;
    float msgT_ = 0, shopTestT_ = 0, lootT_ = 0;
    std::string msg_;
    uint32_t lootRng_ = 0x2545F491;
    void spawnLoot();
    void placeShop(sf::Vector2f at);
    void dropGold(sf::Vector2f at, int coins);
    void dropItem(Item it, sf::Vector2f at, float vx = 0);
    void randomItem(Item& it, int tier);
    void openChest(Chest& c);
    bool give(const Item& it);            // a la mochila; false si está llena
    void useSlot(int i);                  // beber, leer o equipar
    void wear(int i);                     // ponerse el equipo de la casilla i
    void takeOff(int slot);               // quitarse el de una ranura (a la mochila)
    void readScroll(int i);
    void newRunLooks(uint32_t seed);      // colores de pociones y pergaminos barajados por partida (ItemGenerator::potionProperties)
    void learn(int kind, const char* how);
    void randomPotion(Item& it);
    int identStage_ = 0;
    float identT_ = 0;
    void castSpell();                     // efecto de la varita o vara en la mano (magic.cpp)
    void blink(float dir);
    void shotEffect(Shot& s, Enemy& e, int dmg);   // fuego, hielo, veneno y rayo al tocar
    bool stepStatus(Enemy& e, float f);   // quemado, congelado, envenenado; true: congelado (no actúa)
    void stepKeeper(Enemy& e, sf::Vector2f d, float f);
    void angerKeeper(const char* why);
    bool keeperAngry_ = false;
    float stealT_ = -1, healFxT_ = 0;     // stealT_: aviso de robo en curso (segundos); healFxT_: luz de la varita de curar
    int magicStage_ = 0;
    float magicT_ = 0;
    sf::SoundBuffer sNoMana_;
    sf::Sound noManaS_;
    bool revealed_ = false;               // pergamino de revelar: cofres, objetos y tienda en el minimapa
    void dropSlot(int i);
    void stepItems(float f, const Pad& pad, bool autoPick);
    bool stepInventory();                 // true mientras la mochila está abierta (el jugador no se mueve)
    void drawItems();
    void drawItemIcon(const Item& it, sf::Vector2f center, bool big);
    void drawInventory();
    void say(const std::string& s) { msg_ = s; msgT_ = 2.5f; }
    sf::SoundBuffer sGold_, sChest_, sDrink_, sEquip_, sKeeper_, sArmor_, sJewel_;
    sf::Sound goldS_, chestS_, drinkS_, equipS_, keeperS_, armorS_, jewelS_;
    void drawBoss(const Enemy& e, sf::Color c);
    bool bossAlive() const;
    std::vector<Actor*> actors_;          // jugador, monstruos y proyectiles: se rehace cada frame
    std::vector<Shot> shots_;
    std::vector<Enemy> pendingSpawn_;     // goblins llamados por el rey: entran al terminar el frame
    void buildMinimap();
    sf::RenderTexture minimap_;   // un píxel por tesela; se pinta una vez por piso (prueba de RenderTexture, fase 1)
    sf::Texture minimapTiles_;
    bool minimapOk_ = false;
    Level level_;
    Player player_;
    std::vector<Enemy> enemies_;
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
    // jefes del acto 1
    sf::SoundBuffer sKRoar_, sKStomp_, sKDash_, sKLeap_, sKAxe_, sDFire_, sDDive_, sDDiveEnd_, sDFlap_, sDSnore_, sWScream_, sWSpit_, sWAcid_, sWDeath_;
    sf::Sound kRoar_, kStomp_, kDash_, kLeap_, kAxe_, dFire_, dDive_, dDiveEnd_, dFlap_, dSnore_, wScream_, wSpit_, wAcid_, wDeath_;
    uint32_t seed_ = 1, restartSeed_ = 1, dmgRng_ = 0x9e3779b9;
    unsigned floor_ = 0;
    bool prevAttackTest_ = false;
    bool prevX_ = false, prevStart_ = false, prevSelect_ = false, prevL_ = false, prevR_ = false, prevLeft_ = false, prevRight_ = false;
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
    sf::Texture kStand, kWalk, kPrepHop, kJump, kChargeAtk, kRoar, kHurt, kDead;                  // rey goblin
    sf::Texture dFly, dSpit, dDive, dFall, dLaunch, dHurt, dDead, dSleep, fireball;                // dragón
    sf::Texture wHead, wBody, wSpit;                                                              // gusano
    std::map<std::string, sf::Texture> named;   // por nombre en data.vra: sprites de las clases y de los proyectiles
    const sf::Texture& get(const std::string& name);
    sf::Texture weapons;   // gfx/items/items-weapons.png (hoja de armas de attacks.json)
    void request();                  // las pide al ResourceManager (núcleo 2)
    bool bind(bool loadMissing);     // las enlaza si ya están; loadMissing: las que falten, a la antigua (hilo principal)
};
Assets& assets();
void startRoomsLoad();
bool roomsReady();

}  // namespace proto
