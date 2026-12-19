// Objetos, cofres, mochila y tienda (código propio). Los tipos salen del PDB (Item::ItemType,
// Inventory::EquipmentSlots); dónde hay cofres y tiendas, de rooms.json ("Chest" con "chestType", teselas de tipo 8);
// los sprites y sonidos, de data.vra. Lo demás es provisional, sin medir en el original: cuántos cofres salen, qué dan,
// cuánto oro sueltan los monstruos, los precios, el efecto de las pociones y el tamaño de la mochila.
#include "proto.h"
#include "../log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace proto {
// Aspecto de cada poción y pergamino en esta partida (como ItemGenerator::potionProperties / scrollProperties del
// original) y si ya se conoce (ItemGenerator::identified). Pociones: 16 aspectos de potions.png (las filas 0–1, frasco
// redondo, y 6–7, frasco cuadrado; 4 colores por fila); pergaminos: los 12 colores de scrolls.png.
static int g_look[64];
static bool g_known[64];
static const char* const kPotionColor[8] = {"roja", "azul", "verde", "naranja", "marron", "turquesa", "morada", "amarilla"};
static const char* const kScrollColor[12] = {"gris", "ocre", "marron", "morado", "rosa", "rojo", "verde", "azul", "lima",
                                             "oliva", "turquesa", "dorado"};
namespace {

uint32_t rnd(uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
int between(uint32_t& s, int a, int b) { return a + (int)(rnd(s) % (unsigned)(b - a + 1)); }

// Las armas que puede llevar el jugador (las mismas que recorre L/R), sin las manos vacías.
const std::vector<const game::WeaponDef*>& usableWeapons() {
    static std::vector<const game::WeaponDef*> v;
    if (v.empty())
        for (auto& w : game::gameData().weapons()) {
            if (w.name.compare(0, 11, "projectile-") == 0 || w.name == "bow-shadow-knight" || w.name == "bone-melee" ||
                w.name == "unarmed") continue;
            if (!(w.type & (game::W_WAND | game::W_ROD)) && !game::gameData().scriptFor(w)) continue;
            v.push_back(&w);
        }
    return v;
}

// Las pociones que hay (Item::ItemType) y sus nombres reales.
const int kPotions[] = {ItemPotionHeal, ItemPotionPoison, ItemPotionMagic, ItemPotionStrUp, ItemPotionIntUp, ItemPotionDexUp,
                        ItemPotionLukUp, ItemPotionVitUp, ItemPotionStrDown, ItemPotionVitDown};
const int kNumPotions = 10;
const char* potionReal(int k) {
    switch (k) {
    case ItemPotionHeal: return "curar"; case ItemPotionPoison: return "veneno"; case ItemPotionMagic: return "magia";
    case ItemPotionStrUp: return "fuerza"; case ItemPotionIntUp: return "inteligencia"; case ItemPotionDexUp: return "destreza";
    case ItemPotionLukUp: return "suerte"; case ItemPotionVitUp: return "vitalidad"; case ItemPotionStrDown: return "debilidad";
    case ItemPotionVitDown: return "fragilidad"; default: return "?";
    }
}

void drawSub(sf::RenderTarget& rt, const sf::Texture& t, sf::IntRect r, sf::Vector2f center, float scale = 1, bool flip = false) {
    sf::Sprite s(t, r);
    s.setOrigin(r.width / 2.f, r.height / 2.f);
    s.setPosition(roundf(center.x), roundf(center.y));
    s.setScale(flip ? -scale : scale, scale);
    rt.draw(s);
}

bool touching(const Body& a, const Body& b) { return a.box().intersects(b.box()); }

// Suelo bajo un punto (cofres de rooms.json, que están en el aire de la sala): pies en el primer suelo debajo.
bool groundBelow(const Level& lv, sf::Vector2f p, sf::Vector2f& feet) {
    int tx = (int)floorf(p.x / TILE), ty = (int)floorf(p.y / TILE);
    for (int k = 0; k < 8; k++)
        if (lv.standable(tx, ty + k)) { feet = sf::Vector2f(tx * TILE + TILE / 2.f, (ty + k + 1) * TILE - 0.01f); return true; }
    return false;
}

}  // namespace

int equipSlotOf(int k) {
    if (k >= ItemGloves) return SlotHands;
    if (k >= ItemBoots) return SlotFeet;
    if (k >= ItemShirt) return SlotChest;
    if (k >= ItemRing) return SlotRing1;
    if (k >= ItemHelmet) return SlotHead;
    return SlotNeck;
}

// Nombres (la fuente no tiene tildes). Equipo: «casco +1 (def 2, FUE +1)».
std::string itemName(const Item& it) {
    static const char* const kScroll[] = {"revelar", "encantar", "teletransporte", "caos", "recargar", "quitar maldicion",
                                          "identificar", "salto"};
    static const char* const kAttr[] = {"FUE", "DES", "VIT", "VEL", "AGU", "INT", "SUE"};
    static const char* const kSlot[] = {"casco", "amuleto", "armadura", "guantes", "anillo", "anillo", "botas"};
    char b[96];
    switch (it.kind) {
    case ItemGold: return "oro";
    case ItemWeapon:
        if (!it.weapon) return "arma";
        if (it.plus) snprintf(b, sizeof b, "%s +%d", it.weapon->name.c_str(), it.plus);
        else snprintf(b, sizeof b, "%s", it.weapon->name.c_str());
        if (it.charges >= 0) snprintf(b + strlen(b), sizeof b - strlen(b), " (%d)", it.charges);   // cargas de la varita
        return b;
    }
    if (isPotion(it.kind)) {
        if (g_known[it.kind]) return std::string("pocion de ") + potionReal(it.kind);
        int l = g_look[it.kind];
        return std::string(l < 8 ? "pocion " : "frasco ") + kPotionColor[l % 8];
    }
    if (isScroll(it.kind)) {
        if (g_known[it.kind]) return std::string("pergamino de ") + kScroll[it.kind - ItemScrollReveal];
        return std::string("pergamino ") + kScrollColor[g_look[it.kind] % 12];
    }
    if (isEquip(it.kind)) {
        std::string s = kSlot[equipSlotOf(it.kind)];
        if (!it.identified) return s + " ?";
        if (it.plus) { snprintf(b, sizeof b, " +%d", it.plus); s += b; }
        std::string d;
        if (it.def) { snprintf(b, sizeof b, "def %d", it.def); d += b; }
        if (it.attr >= AttrStr && it.attr <= AttrLuk) {
            snprintf(b, sizeof b, "%s%s %+d", d.empty() ? "" : ", ", kAttr[it.attr - AttrStr], it.attrVal); d += b;
        }
        if (!d.empty()) s += " (" + d + ")";
        if (it.cursed) s += " maldito";
        return s;
    }
    return "?";
}

// Equipo al azar (provisional): uno de los 16 de su tipo; casco, armadura, guantes y botas dan defensa (la armadura
// más); anillos y amuletos, +1 a un atributo; a veces también la pieza de defensa.
static void randomEquip(Item& it, uint32_t& r) {
    static const int kBase[] = {ItemAmulet, ItemHelmet, ItemRing, ItemShirt, ItemBoots, ItemGloves};
    it.kind = kBase[rnd(r) % 6] + (int)(rnd(r) % 16);
    int s = equipSlotOf(it.kind);
    it.def = s == SlotChest ? between(r, 2, 4) : (s == SlotNeck || s == SlotRing1) ? 0 : between(r, 1, 2);
    if (it.def == 0 || between(r, 0, 99) < 30) { it.attr = AttrStr + (int)(rnd(r) % 7); it.attrVal = 1; }
    it.identified = false;
    // maldito (provisional: 15 %): resta 1–2 a un atributo y 1 de defensa, y no se puede quitar
    if (between(r, 0, 99) < 15) {
        it.cursed = true; it.attr = AttrStr + (int)(rnd(r) % 7); it.attrVal = -between(r, 1, 2); it.def = std::max(0, it.def - 1);
    }
}

// Partida nueva: cada poción y cada pergamino recibe un aspecto distinto al azar y nadie se conoce todavía.
void Game::newRunLooks(uint32_t seed) {
    int looks[16];
    for (int i = 0; i < 16; i++) looks[i] = i;
    for (int i = 15; i > 0; i--) std::swap(looks[i], looks[rnd(seed) % (unsigned)(i + 1)]);
    for (int i = 0; i < kNumPotions; i++) g_look[kPotions[i]] = looks[i];
    int sl[12];
    for (int i = 0; i < 12; i++) sl[i] = i;
    for (int i = 11; i > 0; i--) std::swap(sl[i], sl[rnd(seed) % (unsigned)(i + 1)]);
    for (int k = ItemScrollReveal; k <= ItemScrollJump; k++) g_look[k] = sl[k - ItemScrollReveal];
    for (bool& b : g_known) b = false;
    LOGI("objetos: aspectos barajados (curar = %s, identificar = pergamino %s)", kPotionColor[g_look[ItemPotionHeal] % 8],
         kScrollColor[g_look[ItemScrollIdentify]]);
}
unsigned Game::knownPotions() const { unsigned n = 0; for (int k : kPotions) n += g_known[k]; return n; }
unsigned Game::knownScrolls() const { unsigned n = 0; for (int k = ItemScrollReveal; k <= ItemScrollJump; k++) n += g_known[k]; return n; }
void Game::learn(int kind, const char* how) {
    if (kind < 0 || kind >= 64 || g_known[kind]) return;
    Item it; it.kind = kind;
    std::string before = itemName(it);
    g_known[kind] = true;
    (isPotion(kind) ? potionsLearned : scrollsLearned)++;
    LOGI("identificar: %s era %s (%s)", before.c_str(), itemName(it).c_str(), how);
}
// Poción al azar (provisional): curar 35 %, magia y veneno 10 % cada una, las cinco que suben un atributo 7 %, las dos
// que lo bajan 5 %.
void Game::randomPotion(Item& it) {
    int p = between(lootRng_, 0, 99);
    it.kind = p < 35 ? ItemPotionHeal : p < 45 ? ItemPotionMagic : p < 55 ? ItemPotionPoison : p < 62 ? ItemPotionStrUp
            : p < 69 ? ItemPotionIntUp : p < 76 ? ItemPotionDexUp : p < 83 ? ItemPotionLukUp : p < 90 ? ItemPotionVitUp
            : p < 95 ? ItemPotionStrDown : ItemPotionVitDown;
}

// Objeto al azar (provisional): pociones 35 %, pergaminos 25 %, equipo 25 %, armas 15 %; tier > 0 (cofre grande,
// jefe): arma o equipo.
void Game::randomItem(Item& it, int tier) {
    const auto& ws = usableWeapons();
    it = Item();
    int r = between(lootRng_, 0, 99);
    if (tier > 0) r = between(lootRng_, 0, 1) ? 99 : 70;
    if (r >= 85 && !ws.empty()) {
        it.kind = ItemWeapon; it.weapon = ws[rnd(lootRng_) % ws.size()];
        if ((it.weapon->type & game::W_WAND) && !(it.weapon->type & game::W_ROD))
            it.charges = it.weapon->name == "wand-broken" ? 0 : between(lootRng_, 3, 6);   // provisional
    }
    else if (r >= 60) randomEquip(it, lootRng_);
    else if (r >= 35) it.kind = ItemScrollReveal + (int)(rnd(lootRng_) % 8);
    else randomPotion(it);
    it.count = 1;
}

void Game::dropItem(Item it, sf::Vector2f at, float vx) {
    it.b = Body(); it.b.hw = 4; it.b.hh = 8;
    it.b.pos = at; it.b.vel = sf::Vector2f(vx, -1.5f);
    it.t = 0; it.gone = false;
    items_.push_back(it);
}

void Game::dropGold(sf::Vector2f at, int coins) {
    Item g; g.kind = ItemGold; g.count = coins; goldDropped += coins;
    dropItem(g, at - sf::Vector2f(0, 4), (between(lootRng_, 0, 20) - 10) * 0.04f);
    LOGI("oro: %d soltado en x %.0f y %.0f (jugador x %.0f y %.0f)", coins, at.x, at.y, player_.b.pos.x, player_.b.pos.y);
}

void Game::placeShop(sf::Vector2f at) {
    // tendero en «at» y tres pedestales a un lado, en el mismo suelo (provisional: el original arma la tienda en
    // Level::addTileEntities con una sala propia que aún no se lee)
    int ty = (int)floorf((at.y - 1) / TILE), tx = (int)floorf(at.x / TILE);
    int side = 1;
    for (int k = 1; k <= 4; k++) if (!level_.standable(tx + k, ty)) { side = -1; break; }
    if (side < 0) for (int k = 1; k <= 4; k++) if (!level_.standable(tx - k, ty)) return;   // no cabe: sin tienda
    shopOn_ = true; keeper_ = at; keeperLeft_ = side > 0; shopsPlaced++;
    static const int kPrice[3] = {25, 50, 60};
    for (int i = 0; i < 3; i++) {
        Item it;
        if (i == 0) it.kind = ItemPotionHeal;
        else if (i == 1) { randomItem(it, 1); it.identified = true; }   // el equipo de la tienda se ve (provisional)
        else if (between(lootRng_, 0, 1)) it.kind = ItemScrollReveal + (int)(rnd(lootRng_) % 8);
        else do randomPotion(it); while (it.kind == ItemPotionHeal);
        // precios (provisionales): arma 40–70, equipo 30 + 10 por punto, pergamino 30, pociones 25 y 60
        it.price = it.kind == ItemWeapon ? 40 + 5 * between(lootRng_, 0, 6)
                 : isEquip(it.kind) ? 30 + 10 * (it.def + it.attrVal) : isScroll(it.kind) ? 30 : kPrice[i == 0 ? 0 : 2];
        dropItem(it, sf::Vector2f((tx + side * (i + 2) * 1.f) * TILE + TILE / 2.f, at.y), 0);
        items_.back().b.vel = sf::Vector2f(0, 0);
        pedestals_.push_back(items_.back().b.pos);
    }
    bool tile = false;
    for (auto& s : level_.shopSpots()) tile |= s == at;
    LOGI("tienda: piso %u, tendero en x %.0f y %.0f, %s", floor_, at.x, at.y, tile ? "tesela de tienda de rooms.json" : "sitio propio (provisional)");
}

// Cofres de rooms.json y tienda del piso. Llamado por newFloor después de los monstruos.
void Game::spawnLoot() {
    items_.clear(); chests_.clear(); pedestals_.clear(); shopOn_ = false; testChest_ = -1; keeperAngry_ = false; stealT_ = -1;
    lootRng_ = (seed_ ^ (floor_ * 2654435761u)) | 1;
    // Cofres: de los sitios de las salas elegidas, hasta 4 al azar (provisional)
    std::vector<Level::Spot> spots = level_.chestSpots();
    for (size_t i = spots.size(); i > 1; i--) std::swap(spots[i - 1], spots[rnd(lootRng_) % i]);
    for (auto& s : spots) {
        if (chests_.size() >= 4) break;
        sf::Vector2f feet;
        if (!groundBelow(level_, s.pos + sf::Vector2f(8, 0), feet)) continue;
        bool near = false;
        for (auto& c : chests_) near |= fabsf(c.pos.x - feet.x) < 48 && fabsf(c.pos.y - feet.y) < 32;
        if (near) continue;
        Chest c; c.pos = feet; c.type = s.type; chests_.push_back(c);
    }
    chestsPlaced += (unsigned)chests_.size();
    // Tienda: en el piso de antes del jefe (provisional: cuáles la tienen no está medido). Va en la tesela de tienda (tipo
    // 8), que en rooms.json llevan todas las salas de entrada del acto 1 (claves 257 y 260); sin ella, en un suelo al azar.
    // tienda-*.cfg: junto al jugador en el piso 1, con un cofre al otro lado y oro para comprar.
    if (testShop && floor_ == 1) {
        placeShop(level_.spawn() + sf::Vector2f(24, 0));
        sf::Vector2f feet;
        for (float dx : {-32.f, -48.f, -24.f, -16.f, 72.f, 88.f})
            if (groundBelow(level_, level_.spawn() + sf::Vector2f(dx, -8), feet) && fabsf(feet.y - level_.spawn().y) < 1 &&
                std::none_of(items_.begin(), items_.end(), [&](const Item& it) { return fabsf(it.b.pos.x - feet.x) < 20; }) &&
                fabsf(keeper_.x - feet.x) >= 20) {
                Chest c; c.pos = feet; c.type = 1; chests_.push_back(c); testChest_ = (int)chests_.size() - 1; break;
            }
        gold = testSteal ? 0 : std::max(gold, 150);   // robo-*.cfg: sin oro, para robar
    } else if (floor_ % 3 == 2 && !level_.shopSpots().empty()) placeShop(level_.shopSpots()[0]);
    else if (floor_ % 3 == 2) {
        std::vector<sf::Vector2i> cells = level_.floorCells();
        for (int tries = 0; tries < 40 && !shopOn_ && !cells.empty(); tries++) {
            sf::Vector2i c = cells[rnd(lootRng_) % cells.size()];
            sf::Vector2f at(c.x * TILE + TILE / 2.f, (c.y + 1) * TILE - 0.01f);
            sf::Vector2f ds = at - level_.spawn(), de = at - level_.exit();
            if (fabsf(ds.x) + fabsf(ds.y) < 160 || fabsf(de.x) + fabsf(de.y) < 160) continue;
            placeShop(at);
        }
    }
}

void Game::openChest(Chest& c) {
    if (c.open) return;
    c.open = true; c.t = 0; chestsOpened++; chestS_.play();
    // provisional: 5–15 de oro y la mitad de las veces un objeto; el cofre de tipo 1 (31 de 595 en rooms.json), un arma
    dropGold(c.pos - sf::Vector2f(0, 6), between(lootRng_, 5, 15));
    if (c.type == 1 || between(lootRng_, 0, 1)) {
        Item it; randomItem(it, c.type == 1 ? 1 : 0);
        dropItem(it, c.pos - sf::Vector2f(0, 8), (between(lootRng_, 0, 1) ? 1 : -1) * 0.6f);
    }
    LOGI("cofre: abierto en x %.0f y %.0f (tipo %d)", c.pos.x, c.pos.y, c.type);
}

bool Game::give(const Item& it) {
    if (it.kind == ItemGold) { gold += it.count; goldPicked += it.count; goldS_.play(); return true; }
    if ((int)inv_.size() >= InvSlots) { say("Mochila llena"); return false; }
    Item k = it; k.price = 0; k.gone = false;
    inv_.push_back(k); itemsPicked++;
    LOGI("objeto: %s a la mochila (%u/%d)", itemName(k).c_str(), (unsigned)inv_.size(), InvSlots);
    return true;
}

void Game::useSlot(int i) {
    if (i < 0 || i >= (int)inv_.size()) return;
    Item& it = inv_[i];
    switch (it.kind) {
    // efectos provisionales: curar, la mitad de la vida máxima; veneno, quita una quinta parte (no mata); magia, todo el
    // maná; las de atributo suben o bajan 1
    case ItemPotionHeal: player_.hp = std::min(player_.maxHp, player_.hp + player_.maxHp / 2); break;
    case ItemPotionPoison: player_.hp = std::max(1, player_.hp - player_.maxHp / 5); hurt_.play(); break;
    case ItemPotionMagic: player_.mp = (float)player_.maxMp; break;
    case ItemPotionVitUp: player_.vit++; player_.updateStats(); player_.hp = std::min(player_.maxHp, player_.hp + 10); break;
    case ItemPotionStrUp: player_.str++; player_.updateStats(); break;
    case ItemPotionIntUp: player_.intel++; player_.updateStats(); break;
    case ItemPotionDexUp: player_.dex++; player_.updateStats(); break;
    case ItemPotionLukUp: player_.luk++; player_.updateStats(); break;
    case ItemPotionStrDown: player_.str = std::max(0, player_.str - 1); player_.updateStats(); break;
    case ItemPotionVitDown: player_.vit = std::max(1, player_.vit - 1); player_.updateStats(); break;
    case ItemWeapon: {
        const game::WeaponDef* old = player_.weapon;
        int oldPlus = player_.weaponPlus, oldCharges = player_.charges;
        player_.setWeapon(it.weapon); player_.weaponPlus = it.plus; player_.updateStats(); equipS_.play(); itemsEquipped++;
        if (it.charges >= 0) player_.charges = it.charges;
        LOGI("objeto: equipada %s (deja %s en la mochila)", itemName(it).c_str(), old ? old->name.c_str() : "-");
        say("Equipada: " + itemName(it));
        if (old && old->name != "unarmed") { it.weapon = old; it.plus = oldPlus; it.charges = oldCharges; } else inv_.erase(inv_.begin() + i);
        return;
    }
    default:
        if (isEquip(it.kind)) { wear(i); return; }
        if (isScroll(it.kind)) { readScroll(i); return; }
        return;
    }
    drinkS_.play(); potionsDrunk++;
    learn(it.kind, "al beberla");   // beberla la da a conocer
    LOGI("objeto: bebida %s, vida %d/%d, STR %d, VIT %d", itemName(it).c_str(), player_.hp, player_.maxHp, player_.str, player_.vit);
    say(std::string("Bebes: ") + itemName(it));
    inv_.erase(inv_.begin() + i);
}

// Ponerse el equipo de la casilla i: la pieza que hubiera en esa ranura vuelve a la mochila, a la misma casilla. Los
// anillos van a la primera mano libre (o cambian el de la primera).
void Game::wear(int i) {
    Item it = inv_[i];
    int s = equipSlotOf(it.kind);
    if (s == SlotRing1 && player_.worn[SlotRing1] && (!player_.worn[SlotRing2] || player_.equip[SlotRing1].cursed)) s = SlotRing2;
    if (player_.worn[s] && player_.equip[s].cursed) {   // la pieza maldita puesta no sale
        curseBlocked++; noManaS_.play(); say("No puedes quitarte " + itemName(player_.equip[s]));
        LOGI("equipo: no se puede cambiar %s", itemName(player_.equip[s]).c_str());
        return;
    }
    if (!it.identified) { it.identified = true; itemsIdentified++; }   // ponérselo lo identifica
    if (it.cursed) { cursedWorn++; hurt_.play(); }
    bool had = player_.worn[s];
    Item old = player_.equip[s];
    player_.equip[s] = it; player_.worn[s] = true;
    if (had) inv_[i] = old; else inv_.erase(inv_.begin() + i);
    player_.updateStats(); itemsEquipped++;
    (s == SlotNeck || s == SlotRing1 || s == SlotRing2 ? jewelS_ : armorS_).play();
    LOGI("equipo: puesto %s en la ranura %d (defensa %d, vida %d/%d, FUE %d DES %d INT %d)", itemName(it).c_str(), s,
         player_.defense, player_.hp, player_.maxHp, player_.stat(AttrStr), player_.stat(AttrStr + 1), player_.stat(AttrStr + 5));
    say(it.cursed ? "Maldito! " + itemName(it) : "Te pones: " + itemName(it));
}
void Game::takeOff(int s) {
    if (s < 0 || s >= NumSlots || !player_.worn[s]) return;
    if (player_.equip[s].cursed) {
        curseBlocked++; noManaS_.play(); say("Esta maldito: no te lo puedes quitar");
        LOGI("equipo: no se puede quitar %s", itemName(player_.equip[s]).c_str());
        return;
    }
    if ((int)inv_.size() >= InvSlots) { say("Mochila llena"); return; }
    inv_.push_back(player_.equip[s]); player_.worn[s] = false; player_.updateStats(); armorS_.play();
    LOGI("equipo: quitado %s (defensa %d)", itemName(inv_.back()).c_str(), player_.defense);
}

// Pergaminos (Item::ItemType 34–41). Efectos provisionales: los tres que no tienen sobre qué actuar todavía (recargar,
// quitar maldición, identificar: no hay cargas, maldiciones ni objetos sin identificar) solo se gastan.
void Game::readScroll(int i) {
    int k = inv_[i].kind;
    learn(k, "al leerlo");   // leerlo lo da a conocer
    std::string name = itemName(inv_[i]);
    inv_.erase(inv_.begin() + i);
    scrollsRead++;
    if (k == ItemScrollChaos) {   // caos: uno de los otros al azar
        static const int kAny[] = {ItemScrollReveal, ItemScrollEnchant, ItemScrollTeleport, ItemScrollJump};
        k = kAny[rnd(lootRng_) % 4];
    }
    std::string what;
    switch (k) {
    case ItemScrollReveal: revealed_ = true; what = "el piso se revela en el minimapa"; break;
    case ItemScrollEnchant: {
        // encantar: +1 al arma en la mano; sin arma, a una pieza de equipo puesta
        if (player_.weapon && player_.weapon->name != "unarmed") { player_.weaponPlus++; what = "arma +" + std::to_string(player_.weaponPlus); }
        else {
            for (int s = 0; s < NumSlots && what.empty(); s++)
                if (player_.worn[s]) { player_.equip[s].plus++; what = itemName(player_.equip[s]); }
            if (what.empty()) what = "nada que encantar";
        }
        player_.updateStats();
        break;
    }
    case ItemScrollTeleport: {   // a un suelo al azar del piso
        std::vector<sf::Vector2i> cells = level_.floorCells();
        if (!cells.empty()) {
            sf::Vector2i c = cells[rnd(lootRng_) % cells.size()];
            player_.b.pos = sf::Vector2f(c.x * TILE + TILE / 2.f, (c.y + 1) * TILE - 0.01f);
            player_.b.vel = sf::Vector2f(0, 0); player_.climbing = false;
            bot.plan(level_, player_.b.pos, level_.exit());
        }
        what = "teletransporte"; break;
    }
    case ItemScrollJump: player_.b.vel.y = -7.f; player_.b.onGround = false; what = "un salto enorme"; break;
    case ItemScrollIdentify: {   // identificar (provisional): todo lo de la mochila y lo puesto
        unsigned n = 0;
        auto id = [&](Item& it) {
            if (isPotion(it.kind) || isScroll(it.kind)) { if (!g_known[it.kind]) { learn(it.kind, "con identificar"); n++; } }
            else if (isEquip(it.kind) && !it.identified) { it.identified = true; itemsIdentified++; n++; }
        };
        for (auto& it : inv_) id(it);
        for (int s = 0; s < NumSlots; s++) if (player_.worn[s]) id(player_.equip[s]);
        what = std::to_string(n) + " objetos identificados";
        break;
    }
    case ItemScrollUncurse: {   // quitar maldición: lo puesto y la mochila; lo que restaba deja de restar (provisional)
        unsigned n = 0;
        auto un = [&](Item& it) {
            if (!it.cursed) return;
            it.cursed = false; it.identified = true; n++; uncursed++;
            if (it.attrVal < 0) { it.attrVal = 0; it.attr = 0; }
        };
        for (auto& it : inv_) un(it);
        for (int s = 0; s < NumSlots; s++) if (player_.worn[s]) un(player_.equip[s]);
        player_.updateStats();
        what = n ? std::to_string(n) + " maldiciones quitadas" : "nada maldito";
        break;
    }
    case ItemScrollRecharge:   // recargar: +4 cargas a la varita en la mano (provisional)
        if (player_.charges >= 0 && player_.weapon && player_.weapon->name != "wand-broken") {
            player_.charges += 4; what = "varita con " + std::to_string(player_.charges) + " cargas";
        } else what = "no hay varita que recargar";
        break;
    default: what = "no pasa nada"; break;
    }
    drinkS_.play();
    LOGI("pergamino: %s -> %s (x %.0f y %.0f)", name.c_str(), what.c_str(), player_.b.pos.x, player_.b.pos.y);
    say(name + ": " + what);
}

void Game::dropSlot(int i) {
    if (i < 0 || i >= (int)inv_.size()) return;
    dropItem(inv_[i], player_.b.pos - sf::Vector2f(0, 4), player_.facingLeft ? -0.8f : 0.8f);
    inv_.erase(inv_.begin() + i); itemsDropped++;
}

// Objetos en el suelo, cofres y tienda. Recoger y abrir: tocar y pulsar abajo (provisional); el oro, solo tocarlo.
// autoPick (piloto): lo recoge, lo abre y lo compra solo con tocarlo.
void Game::stepItems(float f, const Pad& pad, bool autoPick) {
    bool downEdge = pad.down && !prevDown_;
    prevDown_ = pad.down;
    msgT_ -= f / 60.f;
    if (stealT_ > 0) stealT_ -= f / 60.f;
    for (auto& it : items_) {
        if (it.gone) continue;
        it.t += f;
        if (it.price == 0) {
            it.b.vel.y = std::min(it.b.vel.y + 0.2f * f, 4.f);
            it.b.move(level_, f);
            if (it.b.onGround) it.b.vel.x *= 0.8f;
        }
        if (!touching(it.b, player_.b) || it.t < (it.kind == ItemGold ? 10 : 20)) continue;
        if (it.kind == ItemGold) { give(it); it.gone = true; continue; }
        if (!(downEdge || autoPick)) continue;
        if (it.price > 0) {
            if (gold < it.price) {
                // sin oro: la primera vez avisa; abajo otra vez antes de 3 s, se lo lleva y el tendero se enfada
                if (downEdge && stealT_ > 0) {
                    if (give(it)) {
                        it.gone = true; downEdge = false; itemsStolen++; stealT_ = -1;
                        LOGI("tienda: robado %s (valía %d de oro)", itemName(it).c_str(), it.price);
                        angerKeeper("robo");
                    }
                } else if (downEdge) { say("No tienes oro suficiente (abajo otra vez: robar)"); buyNoGold++; stealT_ = 3; }
                continue;
            }
            if ((int)inv_.size() >= InvSlots) { say("Mochila llena"); continue; }
            gold -= it.price; itemsBought++; keeperS_.play();
            LOGI("tienda: comprado %s por %d de oro (quedan %d)", itemName(it).c_str(), it.price, gold);
            say(std::string("Comprado: ") + itemName(it));
        }
        if (give(it)) { it.gone = true; downEdge = false; }
    }
    items_.erase(std::remove_if(items_.begin(), items_.end(), [](const Item& i) { return i.gone; }), items_.end());
    for (auto& c : chests_) {
        c.t += f;
        if (c.open) continue;
        Body cb; cb.pos = c.pos; cb.hw = 7; cb.hh = 12;
        if (touching(cb, player_.b) && (downEdge || autoPick)) { openChest(c); downEdge = false; }
    }
    // piloto: se pone el equipo que le quepa en una ranura libre
    if (autoPick && !invOpen_)
        for (int i = 0; i < (int)inv_.size(); i++)
            if (isEquip(inv_[i].kind)) {
                int sl = equipSlotOf(inv_[i].kind);
                if (inv_[i].identified && inv_[i].cursed) continue;   // lo maldito que ya conoce, no
                if (!player_.worn[sl] || (sl == SlotRing1 && !player_.worn[SlotRing2])) { wear(i); break; }
            }
    // piloto: bebe una poción de curar con poca vida
    if (autoPick && player_.hp > 0 && player_.hp < player_.maxHp * 35 / 100) {
        int pick = -1;
        for (int i = 0; i < (int)inv_.size() && pick < 0; i++) if (inv_[i].kind == ItemPotionHeal && g_known[ItemPotionHeal]) pick = i;
        for (int i = 0; i < (int)inv_.size() && pick < 0; i++) if (isPotion(inv_[i].kind) && !g_known[inv_[i].kind]) pick = i;
        if (pick >= 0) useSlot(pick);
    }
}

// Mochila: triángulo abre y cierra. Con ella abierta, la cruceta elige (arriba la fila del equipo puesto, debajo las 8
// casillas), X usa (bebe, lee, equipa; sobre el equipo puesto, lo quita) y círculo tira al suelo.
// invSel_: 0–6 ranuras de equipo, 7–14 casillas de la mochila.
bool Game::stepInventory() {
    bool tri = sf::Joystick::isButtonPressed(0, 3), cross = sf::Joystick::isButtonPressed(0, 0), circle = sf::Joystick::isButtonPressed(0, 1);
    float px = sf::Joystick::getAxisPosition(0, sf::Joystick::PovX), py = sf::Joystick::getAxisPosition(0, sf::Joystick::PovY);
    bool l = px < 0, r = px > 0, u = py > 0, d = py < 0;   // PovY: +100 arriba
    if (tri && !prevTri_) { invOpen_ = !invOpen_; confirm_.play(); if (invOpen_) LOGI("mochila: abierta (%u objetos)", (unsigned)inv_.size()); }
    if (invOpen_) {
        const int cols = InvSlots / 2;
        int row = invSel_ < NumSlots ? 0 : 1 + (invSel_ - NumSlots) / cols;
        int col = row == 0 ? invSel_ : (invSel_ - NumSlots) % cols, n = row == 0 ? NumSlots : cols;
        if (l && !prevInvL_) col = (col + n - 1) % n;
        if (r && !prevInvR_) col = (col + 1) % n;
        if ((u || d) && !prevInvUD_) {
            int nr = (row + (d ? 1 : 2)) % 3;
            if (row == 0) col = col * cols / NumSlots; else if (nr == 0) col = col * NumSlots / cols;
            row = nr;
        }
        invSel_ = row == 0 ? col : NumSlots + (row - 1) * cols + col;
        if (cross && !prevInvX_) { if (invSel_ < NumSlots) takeOff(invSel_); else useSlot(invSel_ - NumSlots); }
        if (circle && !prevCircle_ && invSel_ >= NumSlots) dropSlot(invSel_ - NumSlots);
        prevInvUD_ = u || d;
    }
    prevTri_ = tri; prevInvX_ = cross; prevCircle_ = circle; prevInvL_ = l; prevInvR_ = r;
    return invOpen_;
}

void Game::drawItemIcon(const Item& it, sf::Vector2f c, bool big) {
    Assets& a = assets();
    if (isEquip(it.kind)) {
        // items-armor.png: celdas de 20 px, grande y pequeña juntas, 8 por fila; dos filas por tipo:
        // cascos 0, amuletos 2, anillos 4, armaduras 6, botas 8, guantes 10
        static const int kRow[] = {0, 2, 6, 10, 4, 4, 8};   // por ranura (EquipSlot)
        int s = equipSlotOf(it.kind);
        static const int kBase[] = {ItemHelmet, ItemAmulet, ItemShirt, ItemGloves, ItemRing, ItemRing, ItemBoots};
        int n = it.kind - kBase[s];
        int row = kRow[s] + n / 8, col = (n % 8) * 2 + (big ? 0 : 1);
        drawSub(window, a.get("gfx/items/items-armor.png"), sf::IntRect(col * 20, row * 20, 20, 20), c);
        return;
    }
    if (isScroll(it.kind)) {   // scrolls.png: 12 colores (3 por fila, grande y pequeño); el de esta partida
        int k = g_look[it.kind] % 12;
        drawSub(window, a.get("gfx/items/scrolls.png"), sf::IntRect(((k % 3) * 2 + (big ? 0 : 1)) * 20, (k / 3) * 20, 20, 20), c);
        return;
    }
    switch (it.kind) {
    case ItemGold: drawSub(window, a.get("gfx/gui/gold_coin.png"), sf::IntRect(0, 0, 16, 16), c, big ? 1.f : 0.5f); break;
    case ItemWeapon:
        if (const game::WeaponDef* w = it.weapon) {
            int cols = std::max(1, (int)a.weapons.getSize().x / std::max(1, w->w));
            drawSub(window, a.weapons, sf::IntRect((w->frame % cols) * w->w, (w->frame / cols) * w->h, w->w, w->h), c);
        }
        break;
    default:
        if (isPotion(it.kind)) {   // potions.png: el aspecto de esta partida (filas 0–1 y 6–7, 4 por fila)
            int l = g_look[it.kind] % 16, row = l < 8 ? l / 4 : 6 + (l - 8) / 4;
            drawSub(window, a.get("gfx/items/potions.png"), sf::IntRect(((l % 4) * 2 + (big ? 0 : 1)) * 20, row * 20, 20, 20), c);
        }
    }
}

void Game::drawItems() {
    Assets& a = assets();
    const sf::Texture& chest = a.get("gfx/chest.png");
    for (auto& c : chests_)   // chest.png: celdas de 16 px, columna 0 cerrado y 1 abierto, fila = tipo
        drawSub(window, chest, sf::IntRect(c.open ? 16 : 0, (c.type % 3) * 16, 16, 16), c.pos - sf::Vector2f(0, 7));
    if (shopOn_ && !keeperAngry_) {
        const sf::Texture& keeper = a.get("gfx/monster/shopkeeper/idle.png");
        bool faceLeft = player_.b.pos.x < keeper_.x;
        drawSub(window, keeper, sf::IntRect(((int)(floorT_ * 6) % 4) * 16, 0, 16, 16), keeper_ - sf::Vector2f(0, 7), 1, faceLeft);
        drawSub(window, a.get("gfx/doodads/shop_sign.png"), sf::IntRect(0, 0, 32, 32), keeper_ - sf::Vector2f(0, 34));
    }
    const sf::Texture& ped = a.get("gfx/doodads/shop_pedestals.png");
    for (auto& p : pedestals_) drawSub(window, ped, sf::IntRect(16, 16, 16, 16), p - sf::Vector2f(0, 7));
    for (auto& it : items_) {
        sf::Vector2f c = it.b.pos - sf::Vector2f(0, it.kind == ItemWeapon ? 9 : 7);
        if (it.price > 0) {
            c.y -= it.kind == ItemWeapon ? 4 : 9;
            char p[16]; snprintf(p, sizeof p, "%d", it.price);
            text_.setString(p); text_.setFillColor(gold >= it.price ? sf::Color(250, 220, 90) : sf::Color(200, 90, 80));
            sf::FloatRect tb = text_.getLocalBounds();
            text_.setOrigin(roundf(tb.left + tb.width / 2), 0); text_.setPosition(roundf(c.x), roundf(it.b.pos.y - 36));
            window.draw(text_);
        } else if (it.kind != ItemGold) c.y += sinf(it.t * 0.08f) * 1.f;
        drawItemIcon(it, c, false);
    }
    text_.setOrigin(0, 0);
}

void Game::drawInventory() {
    Assets& a = assets();
    // oro: moneda y cifra bajo la clase
    drawSub(window, a.get("gfx/gui/gold_coin.png"), sf::IntRect(0, 0, 16, 16), sf::Vector2f(12, 34), 0.75f);
    char buf[96]; snprintf(buf, sizeof buf, "%d", gold);
    text_.setString(buf); text_.setFillColor(sf::Color(250, 220, 90)); text_.setOrigin(0, 0); text_.setPosition(21, 28);
    window.draw(text_);
    if (msgT_ > 0) {
        text_.setString(msg_); text_.setFillColor(sf::Color(230, 210, 160, (uint8_t)std::min(255.f, msgT_ * 255)));
        sf::FloatRect tb = text_.getLocalBounds();
        text_.setOrigin(roundf(tb.left + tb.width / 2), 0); text_.setPosition(240, 232); window.draw(text_);
        text_.setOrigin(0, 0);
    }
    if (!invOpen_) return;
    const sf::Texture& panel = a.get("gfx/gui/menu_inventory.png");
    drawSub(window, panel, sf::IntRect(0, 0, 142, 96), sf::Vector2f(240, 130), 1.5f);
    text_.setFillColor(sf::Color(230, 210, 160));
    snprintf(buf, sizeof buf, "Mochila   Defensa %d   Vida %d/%d", player_.defense, std::max(0, player_.hp), player_.maxHp);
    text_.setString(buf); text_.setPosition(140, 63); window.draw(text_);
    snprintf(buf, sizeof buf, "FUE %d  DES %d  VIT %d  INT %d  SUE %d", player_.stat(AttrStr), player_.stat(AttrStr + 1),
             player_.stat(AttrStr + 2), player_.stat(AttrStr + 5), player_.stat(AttrStr + 6));
    text_.setString(buf); text_.setPosition(140, 74); window.draw(text_);
    auto box = [&](sf::Vector2f p, bool sel) {
        sf::RectangleShape s(sf::Vector2f(23, 23)); s.setOrigin(11.5f, 11.5f); s.setPosition(p);
        s.setFillColor(sf::Color(20, 18, 24, 200));
        s.setOutlineColor(sel ? sf::Color(250, 220, 90) : sf::Color(90, 80, 60)); s.setOutlineThickness(1);
        window.draw(s);
    };
    static const char* const kSlotTag[] = {"Ca", "Am", "Ar", "Gu", "An", "An", "Bo"};
    for (int s = 0; s < NumSlots; s++) {   // equipo puesto
        sf::Vector2f p(240 - 3 * 27 + s * 27, 100);
        box(p, invSel_ == s);
        if (player_.worn[s]) drawItemIcon(player_.equip[s], p, true);
        else {
            text_.setString(kSlotTag[s]); text_.setFillColor(sf::Color(90, 80, 60));
            sf::FloatRect tb = text_.getLocalBounds(); text_.setOrigin(roundf(tb.left + tb.width / 2), roundf(tb.top + tb.height / 2));
            text_.setPosition(p); window.draw(text_); text_.setOrigin(0, 0); text_.setFillColor(sf::Color(230, 210, 160));
        }
    }
    const int cols = InvSlots / 2;
    for (int i = 0; i < InvSlots; i++) {   // mochila
        sf::Vector2f p(240 - cols * 14 + (i % cols) * 28 + 14, 129 + (i / cols) * 26);
        box(p, invSel_ == NumSlots + i);
        if (i < (int)inv_.size()) drawItemIcon(inv_[i], p, true);
    }
    std::string what;
    if (invSel_ < NumSlots) what = player_.worn[invSel_] ? itemName(player_.equip[invSel_]) + " (puesto)" : "(ranura vacia)";
    else what = invSel_ - NumSlots < (int)inv_.size() ? itemName(inv_[invSel_ - NumSlots]) : "(vacio)";
    text_.setString(what); sf::FloatRect tb = text_.getLocalBounds();
    text_.setOrigin(roundf(tb.left + tb.width / 2), 0); text_.setPosition(240, 168); window.draw(text_);
    text_.setString(invSel_ < NumSlots ? "X quitar   /\\ cerrar" : "X usar   O tirar   /\\ cerrar"); tb = text_.getLocalBounds();
    text_.setOrigin(roundf(tb.left + tb.width / 2), 0); text_.setPosition(240, 182); window.draw(text_);
    text_.setOrigin(0, 0);
}

}  // namespace proto
