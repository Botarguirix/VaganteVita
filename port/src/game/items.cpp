// Objetos, cofres, mochila y tienda (código propio). Los tipos salen del PDB (Item::ItemType,
// Inventory::EquipmentSlots); dónde hay cofres y tiendas, de rooms.json ("Chest" con "chestType", teselas de tipo 8);
// los sprites y sonidos, de data.vra. Lo demás es provisional, sin medir en el original: cuántos cofres salen, qué dan,
// cuánto oro sueltan los monstruos, los precios, el efecto de las pociones y el tamaño de la mochila.
#include "proto.h"
#include "../log.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace proto {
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

// Aspecto de cada poción en potions.png (celdas de 20 px: grande en la columna par, pequeña al lado). En el original el
// color de cada poción se baraja en cada partida; aquí es fijo (provisional).
int potionCol(int kind) { return kind == ItemPotionHeal ? 0 : kind == ItemPotionVitUp ? 2 : 4; }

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

const char* itemName(const Item& it) {
    switch (it.kind) {
    case ItemGold: return "oro";
    case ItemPotionHeal: return "pocion de curar";
    case ItemPotionStrUp: return "pocion de fuerza";
    case ItemPotionVitUp: return "pocion de vitalidad";
    case ItemWeapon: return it.weapon ? it.weapon->name.c_str() : "arma";
    }
    return "?";
}

// Objeto al azar (provisional): pociones el 60 %, armas el 40 %; tier > 0 (cofre grande, jefe): siempre un arma.
void Game::randomItem(Item& it, int tier) {
    const auto& ws = usableWeapons();
    if (tier > 0 || (between(lootRng_, 0, 99) < 40 && !ws.empty())) {
        it.kind = ItemWeapon; it.weapon = ws[rnd(lootRng_) % ws.size()];
    } else {
        int r = between(lootRng_, 0, 99);
        it.kind = r < 60 ? ItemPotionHeal : r < 80 ? ItemPotionVitUp : ItemPotionStrUp;
    }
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
        else if (i == 1) randomItem(it, 1);
        else it.kind = between(lootRng_, 0, 1) ? ItemPotionVitUp : ItemPotionStrUp;
        it.price = it.kind == ItemWeapon ? 40 + 5 * between(lootRng_, 0, 6) : kPrice[i == 0 ? 0 : 2];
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
    items_.clear(); chests_.clear(); pedestals_.clear(); shopOn_ = false; testChest_ = -1;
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
        gold = std::max(gold, 150);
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
    LOGI("objeto: %s a la mochila (%u/%d)", itemName(k), (unsigned)inv_.size(), InvSlots);
    return true;
}

void Game::useSlot(int i) {
    if (i < 0 || i >= (int)inv_.size()) return;
    Item& it = inv_[i];
    switch (it.kind) {
    case ItemPotionHeal:   // provisional: la mitad de la vida máxima
        player_.hp = std::min(player_.maxHp, player_.hp + player_.maxHp / 2); break;
    case ItemPotionVitUp: player_.vit++; player_.updateStats(); player_.hp = std::min(player_.maxHp, player_.hp + 10); break;
    case ItemPotionStrUp: player_.str++; player_.updateStats(); break;
    case ItemWeapon: {
        const game::WeaponDef* old = player_.weapon;
        player_.setWeapon(it.weapon); equipS_.play(); itemsEquipped++;
        LOGI("objeto: equipada %s (deja %s en la mochila)", it.weapon->name.c_str(), old ? old->name.c_str() : "-");
        say(std::string("Equipada: ") + it.weapon->name);
        if (old && old->name != "unarmed") it.weapon = old; else inv_.erase(inv_.begin() + i);
        return;
    }
    default: return;
    }
    drinkS_.play(); potionsDrunk++;
    LOGI("objeto: bebida %s, vida %d/%d, STR %d, VIT %d", itemName(it), player_.hp, player_.maxHp, player_.str, player_.vit);
    say(std::string("Bebes: ") + itemName(it));
    inv_.erase(inv_.begin() + i);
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
                if (downEdge) { say("No tienes oro suficiente"); buyNoGold++; }
                continue;
            }
            if ((int)inv_.size() >= InvSlots) { say("Mochila llena"); continue; }
            gold -= it.price; itemsBought++; keeperS_.play();
            LOGI("tienda: comprado %s por %d de oro (quedan %d)", itemName(it), it.price, gold);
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
    // piloto: bebe una poción de curar con poca vida
    if (autoPick && player_.hp > 0 && player_.hp < player_.maxHp * 35 / 100)
        for (int i = 0; i < (int)inv_.size(); i++) if (inv_[i].kind == ItemPotionHeal) { useSlot(i); break; }
}

// Mochila: triángulo abre y cierra; con ella abierta, la cruceta elige, X usa (bebe o equipa) y círculo tira al suelo.
bool Game::stepInventory() {
    bool tri = sf::Joystick::isButtonPressed(0, 3), cross = sf::Joystick::isButtonPressed(0, 0), circle = sf::Joystick::isButtonPressed(0, 1);
    float px = sf::Joystick::getAxisPosition(0, sf::Joystick::PovX), py = sf::Joystick::getAxisPosition(0, sf::Joystick::PovY);
    bool l = px < 0, r = px > 0, u = py > 0, d = py < 0;   // PovY: +100 arriba
    if (tri && !prevTri_) { invOpen_ = !invOpen_; confirm_.play(); if (invOpen_) LOGI("mochila: abierta (%u objetos)", (unsigned)inv_.size()); }
    if (invOpen_) {
        int cols = InvSlots / 2;
        if (l && !prevInvL_) invSel_ = (invSel_ + InvSlots - 1) % InvSlots;
        if (r && !prevInvR_) invSel_ = (invSel_ + 1) % InvSlots;
        if ((u || d) && !prevInvUD_) invSel_ = (invSel_ + cols) % InvSlots;
        if (cross && !prevInvX_) useSlot(invSel_);
        if (circle && !prevCircle_) dropSlot(invSel_);
        prevInvUD_ = u || d;
    }
    prevTri_ = tri; prevInvX_ = cross; prevCircle_ = circle; prevInvL_ = l; prevInvR_ = r;
    return invOpen_;
}

void Game::drawItemIcon(const Item& it, sf::Vector2f c, bool big) {
    Assets& a = assets();
    switch (it.kind) {
    case ItemGold: drawSub(window, a.get("gfx/gui/gold_coin.png"), sf::IntRect(0, 0, 16, 16), c, big ? 1.f : 0.5f); break;
    case ItemWeapon:
        if (const game::WeaponDef* w = it.weapon) {
            int cols = std::max(1, (int)a.weapons.getSize().x / std::max(1, w->w));
            drawSub(window, a.weapons, sf::IntRect((w->frame % cols) * w->w, (w->frame / cols) * w->h, w->w, w->h), c);
        }
        break;
    default:
        drawSub(window, a.get("gfx/items/potions.png"), sf::IntRect((potionCol(it.kind) + (big ? 0 : 1)) * 20, 0, 20, 20), c);
    }
}

void Game::drawItems() {
    Assets& a = assets();
    const sf::Texture& chest = a.get("gfx/chest.png");
    for (auto& c : chests_)   // chest.png: celdas de 16 px, columna 0 cerrado y 1 abierto, fila = tipo
        drawSub(window, chest, sf::IntRect(c.open ? 16 : 0, (c.type % 3) * 16, 16, 16), c.pos - sf::Vector2f(0, 7));
    if (shopOn_) {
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
    text_.setString("Mochila"); text_.setPosition(140, 66); window.draw(text_);
    snprintf(buf, sizeof buf, "Arma: %s", player_.weapon ? player_.weapon->name.c_str() : "-");
    text_.setString(buf); text_.setPosition(140, 78); window.draw(text_);
    int cols = InvSlots / 2;
    for (int i = 0; i < InvSlots; i++) {
        sf::Vector2f p(240 - cols * 14 + (i % cols) * 28 + 14, 112 + (i / cols) * 28);
        sf::RectangleShape s(sf::Vector2f(24, 24)); s.setOrigin(12, 12); s.setPosition(p);
        s.setFillColor(sf::Color(20, 18, 24, 200));
        s.setOutlineColor(i == invSel_ ? sf::Color(250, 220, 90) : sf::Color(90, 80, 60)); s.setOutlineThickness(1);
        window.draw(s);
        if (i < (int)inv_.size()) drawItemIcon(inv_[i], p, true);
    }
    const char* what = invSel_ < (int)inv_.size() ? itemName(inv_[invSel_]) : "(vacio)";
    snprintf(buf, sizeof buf, "%s", what);
    text_.setString(buf); sf::FloatRect tb = text_.getLocalBounds();
    text_.setOrigin(roundf(tb.left + tb.width / 2), 0); text_.setPosition(240, 162); window.draw(text_);
    text_.setString("X usar   O tirar   /\\ cerrar"); tb = text_.getLocalBounds();
    text_.setOrigin(roundf(tb.left + tb.width / 2), 0); text_.setPosition(240, 178); window.draw(text_);
    text_.setOrigin(0, 0);
}

}  // namespace proto
