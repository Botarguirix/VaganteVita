#include "proto.h"
#include "palette.h"
#include "json.h"
#include "../log.h"
#include "../vra.h"
#include "../gfx.h"
#include "../resources.h"
#include <vitaGL.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <psp2/kernel/threadmgr.h>

extern Vra* g_vra;

namespace proto {

// ---------------- datos ----------------
static const char* kTileFiles[5] = {"gfx/tiles-background.png", "gfx/tiles-farground.png", "gfx/tiles-midground.png",
                                    "gfx/tiles-foreground.png", "gfx/tiles-closeground.png"};
Assets& assets() { static Assets a; return a; }
const sf::Texture& Assets::get(const std::string& n) { return named[n]; }
// Las texturas del prototipo, por nombre en data.vra. Se cargan en el núcleo 2 (ResourceManager) mientras se ve el
// título y se enlazan sin copiarlas cuando están todas.
static std::vector<std::pair<sf::Texture*, const char*>> assetList() {
    Assets& a = assets();
    std::vector<std::pair<sf::Texture*, const char*>> v;
    for (int i = 0; i < 5; i++) v.push_back({&a.tiles[i], kTileFiles[i]});
    v.insert(v.end(), {{&a.walk, "gfx/classes/knight/1/walk.png"}, {&a.jump, "gfx/classes/knight/1/jump.png"},
                       {&a.fall, "gfx/classes/knight/1/fall.png"}, {&a.idle, "gfx/classes/knight/1/stand.png"},
                       {&a.exitDoor, "gfx/doodads/exit.png"}, {&a.climb, "gfx/classes/knight/1/climb.png"},
                       {&a.swing, "gfx/classes/knight/1/swing.png"}, {&a.slash, "gfx/fx/slash.png"},
                       {&a.spikes, "gfx/traps/spikes.png"}, {&a.ratRun, "gfx/monster/rat/run.png"},
                       {&a.ratDead, "gfx/monster/rat/dead.png"}, {&a.slimeStand, "gfx/monster/slime/stand.png"},
                       {&a.slimeJump, "gfx/monster/slime/jump.png"}, {&a.bat, "gfx/monster/bat/bat.png"},
                       {&a.weapons, "gfx/items/items-weapons.png"},
                       {&a.gobStand, "gfx/monster/goblin/goblin_stand.png"}, {&a.gobWalk, "gfx/monster/goblin/goblin_walk.png"},
                       {&a.gobJump, "gfx/monster/goblin/goblin_jump.png"}, {&a.gobAttack, "gfx/monster/goblin/goblin_attack.png"},
                       {&a.gobHurt, "gfx/monster/goblin/goblin_hurt.png"}, {&a.gobDead, "gfx/monster/goblin/goblin_dead.png"},
                       {&a.lurkAttack, "gfx/monster/lurker/lurker_attack.png"}, {&a.lurkRetract, "gfx/monster/lurker/lurker_retract.png"},
                       {&a.lurkDead, "gfx/monster/lurker/lurker_dead.png"}, {&a.bombHang, "gfx/monster/divebomber/spiderBomber_hang.png"},
                       {&a.bombFall, "gfx/monster/divebomber/spiderBomber_fall.png"},
                       {&a.bombExplode, "gfx/monster/divebomber/spiderBomber_explode.png"}, {&a.mimic, "gfx/monster/mimic/mimic.png"},
                       {&a.mimicTransform, "gfx/monster/mimic/mimic_transform.png"},
                       {&a.mimicActive, "gfx/monster/mimic/mimic_active.png"}, {&a.mimicHurt, "gfx/monster/mimic/mimic_hurt.png"},
                       {&a.kStand, "gfx/monster/goblin_king/stand.png"}, {&a.kWalk, "gfx/monster/goblin_king/walk.png"},
                       {&a.kPrepHop, "gfx/monster/goblin_king/prep_hop.png"}, {&a.kJump, "gfx/monster/goblin_king/jump.png"},
                       {&a.kChargeAtk, "gfx/monster/goblin_king/charge_attack.png"}, {&a.kRoar, "gfx/monster/goblin_king/roar.png"},
                       {&a.kHurt, "gfx/monster/goblin_king/hurt.png"}, {&a.kDead, "gfx/monster/goblin_king/dead.png"},
                       {&a.dFly, "gfx/monster/baby_dragon/baby_dragon_flying.png"},
                       {&a.dSpit, "gfx/monster/baby_dragon/launching_fireballs.png"}, {&a.dDive, "gfx/monster/baby_dragon/dive.png"},
                       {&a.dFall, "gfx/monster/baby_dragon/fall.png"}, {&a.dLaunch, "gfx/monster/baby_dragon/launch.png"},
                       {&a.dHurt, "gfx/monster/baby_dragon/hurt.png"}, {&a.dDead, "gfx/monster/baby_dragon/dead.png"},
                       {&a.dSleep, "gfx/monster/baby_dragon/unconscious.png"}, {&a.fireball, "gfx/projectiles/fireball_small.png"},
                       {&a.wHead, "gfx/monster/worm/head.png"}, {&a.wBody, "gfx/monster/worm/body.png"},
                       {&a.wSpit, "gfx/monster/worm/spitball.png"}});
    // sprites de las clases (variante 1) y de los proyectiles del jugador, por nombre
    static const char* const kClassSprites[] = {"stand", "walk", "jump", "fall", "climb", "swing", "stab",
        "swing_two_handed_base", "swing_two_handed_arms", "aim", "aim_arm", "casting", "cast_released"};
    static std::vector<std::string> names;
    if (names.empty()) {
        for (int c = 0; c < NumClasses; c++)
            for (auto sp : kClassSprites) names.push_back(std::string("gfx/classes/") + classDef(c).folder + "/1/" + sp + ".png");
        for (auto n : {"gfx/projectiles/dart.png", "gfx/projectiles/magic-missile.png", "gfx/projectiles/fireball.png",
                       "gfx/projectiles/ice-bolt.png", "gfx/projectiles/magic-rod.png", "gfx/items/unarmed.png",
                       // objetos, cofres, mochila y tienda (items.cpp)
                       "gfx/items/potions.png", "gfx/gui/gold_coin.png", "gfx/chest.png", "gfx/monster/shopkeeper/idle.png",
                       "gfx/monster/shopkeeper/walk.png", "gfx/monster/shopkeeper/jump.png", "gfx/monster/shopkeeper/hurt.png",
                       "gfx/monster/shopkeeper/dead.png", "gfx/monster/shopkeeper/casting.png", "gfx/fx/lightning-ball.png",
                       "gfx/projectiles/poison_spore.png", "gfx/projectiles/spacer-rod.png", "gfx/projectiles/wave-rod.png",
                       "gfx/fx/healball.png",
                       "gfx/doodads/shop_pedestals.png", "gfx/doodads/shop_sign.png", "gfx/gui/menu_inventory.png",
                       "gfx/items/items-armor.png", "gfx/items/scrolls.png"})
            names.push_back(n);
    }
    for (auto& n : names) v.push_back({&a.named[n], n.c_str()});
    return v;
}
void Assets::request() {
    std::vector<std::string> names;
    for (auto& e : assetList()) names.push_back(e.second);
    res::requestFiles("proto/texturas", names);
}
bool Assets::bind(bool loadMissing) {
    bool all = true;
    for (auto& e : assetList()) {
        if (e.first->native()) continue;
        if (e.first->fromResource(e.second)) continue;
        if (loadMissing && e.first->loadFromFile(e.second)) { LOGE("[recursos] %s cargada en el hilo principal", e.second); continue; }
        all = false;
    }
    return all;
}

// Tabla de salas de un acto: clave de salidas (1 izq, 2 arriba, 4 der, 8 abajo) → variantes de 10x8 teselas × 6 valores.
struct RoomVariant { std::vector<Tile> t; std::vector<Level::Spot> chests; };   // cofres en píxeles de la sala
static std::map<int, std::vector<RoomVariant>> g_rooms[12];
static bool g_roomsLoaded = false;
static int g_actW[12], g_actH[12];   // salas por acto (act_specifications)

static bool loadRooms() {
    if (g_roomsLoaded) return true;
    // rooms.json está en las tablas del final de data.vra (u32 lnombre, nombre, u32 tamaño, datos).
    std::vector<uint8_t> raw;
    if (!g_vra || !g_vra->readTail("rooms.json", raw)) { LOGE("[I/O] rooms.json no está en data.vra"); return false; }
    uint64_t t0 = logNowUs();
    JVal root;
    JParser jp((const char*)raw.data(), (const char*)raw.data() + raw.size());
    if (!jp.parse(root)) { LOGE("[CPU-bound] rooms.json no se pudo leer"); return false; }
    const JVal* specs = root.get("act_specifications");
    for (size_t a = 0; specs && a < specs->a.size() && a < 12; a++) {
        const JVal *w = specs->a[a].get("width"), *h = specs->a[a].get("height");
        g_actW[a] = w ? w->i() : 4; g_actH[a] = h ? h->i() : 3;
    }
    const JVal* acts = root.get("acts");
    unsigned n = 0;
    for (size_t a = 0; acts && a < acts->a.size() && a < 12; a++) {
        const JVal* rooms = acts->a[a].get("rooms");
        if (!rooms) continue;
        for (auto& kv : rooms->o) {
            int key = atoi(kv.first.c_str());
            for (auto& var : kv.second.a) {
                const JVal* tiles = var.get("tiles");
                if (!tiles || tiles->a.size() != ROOM_H) continue;
                RoomVariant rv; rv.t.resize(ROOM_W * ROOM_H);
                for (int y = 0; y < ROOM_H; y++) {
                    const auto& row = tiles->a[y].a;
                    for (int x = 0; x < ROOM_W && x * 6 + 5 < (int)row.size(); x++) {
                        Tile& t = rv.t[y * ROOM_W + x];
                        t.type = (int8_t)row[x * 6].i();
                        for (int l = 0; l < 5; l++) t.layer[l] = (int16_t)row[x * 6 + 1 + l].i();
                    }
                }
                if (const JVal* ents = var.get("entities"))
                    for (auto& e : ents->a) {
                        const JVal *ty = e.get("type"), *ex = e.get("x"), *ey = e.get("y"), *ct = e.get("chestType");
                        if (ty && ty->s == "Chest" && ex && ey) rv.chests.push_back({sf::Vector2f((float)ex->n, (float)ey->n), ct ? ct->i() : 0});
                    }
                g_rooms[a][key].push_back(std::move(rv)); n++;
            }
        }
    }
    LOGP("rooms.json: %u salas en %.0f ms [CPU-bound: análisis JSON, solo al arrancar]", n, (logNowUs() - t0) / 1e3);
    g_roomsLoaded = n > 0;
    return g_roomsLoaded;
}

static volatile int g_roomsState = 0;   // 0 sin empezar, 1 cargando, 2 listo
static void prebuildVariants();   // más abajo, junto a la tabla de monstruos
// rooms.json, attacks.json y palettes.json, en el núcleo 1 mientras se ve el título
static int roomsThread(SceSize, void*) {
    loadRooms();
    if (g_vra) { game::gameData().load(*g_vra); game::palettes().load(*g_vra); prebuildVariants(); }
    g_roomsState = 2;
    return sceKernelExitDeleteThread(0);
}
void startRoomsLoad() {
    if (g_roomsState) return;
    g_roomsState = 1;
    SceUID th = sceKernelCreateThread("vg_rooms", roomsThread, 0x10000100, 256 * 1024, 0, 0x20000 /* núcleo 1 */, nullptr);
    if (th < 0 || sceKernelStartThread(th, 0, nullptr) < 0) { loadRooms(); if (g_vra) { game::gameData().load(*g_vra); game::palettes().load(*g_vra); prebuildVariants(); } g_roomsState = 2; }
}
bool roomsReady() { return g_roomsState == 2; }

static sf::Vector2i cellOf(sf::Vector2f p) { return sf::Vector2i((int)floorf(p.x / TILE), (int)floorf((p.y - 1) / TILE)); }
static uint32_t rnd(uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static float frand(uint32_t& s) { return (rnd(s) & 0xffff) / 65535.f; }

// ---------------- nivel ----------------
// Generador propio (no es el del juego original): árbol de salas aleatorio sobre la rejilla del acto, con la sala
// de entrada arriba y la de salida abajo como hojas con una sola salida lateral (claves 256|lado y 512|lado de
// rooms.json). Después comprueba con el alcance del jugador que se llega a la salida y, si no, cambia la variante
// de las salas en la frontera de lo alcanzable (reparación local) antes de rendirse.
bool Level::build(int act, int gw, int gh, uint32_t seed) {
    while (g_roomsState == 1) sceKernelDelayThread(1000);
    if (!g_roomsLoaded) return false;
    auto& table = g_rooms[act];
    gw_ = gw; gh_ = gh;
    w_ = gw * ROOM_W; h_ = gh * ROOM_H;
    const int N = gw * gh;
    std::vector<int> mask(N, 0);
    auto link = [&](int a, int b) {
        int ax = a % gw, ay = a / gw, bx = b % gw, by = b / gw;
        if (bx < ax) { mask[a] |= 1; mask[b] |= 4; } else if (bx > ax) { mask[a] |= 4; mask[b] |= 1; }
        else if (by < ay) { mask[a] |= 2; mask[b] |= 8; } else { mask[a] |= 8; mask[b] |= 2; }
    };
    int sx = rnd(seed) % gw, s = sx;
    int sN = sx == 0 ? 1 : sx == gw - 1 ? sx - 1 : sx + (rnd(seed) & 1 ? 1 : -1);
    int gx, g, gN;
    do {
        gx = rnd(seed) % gw; g = (gh - 1) * gw + gx;
        gN = gx == 0 ? g + 1 : gx == gw - 1 ? g - 1 : g + (rnd(seed) & 1 ? 1 : -1);
    } while (gh == 1 && (g == s || g == sN || gN == s));
    // árbol por DFS aleatorio sobre todas las salas menos entrada y salida
    std::vector<char> seen(N, 0);
    seen[s] = seen[g] = 1;
    std::vector<int> st{sN}; seen[sN] = 1;
    while (!st.empty()) {
        int c = st.back(), cx = c % gw, cy = c / gw;
        int nb[4], k = 0;
        if (cx > 0 && !seen[c - 1]) nb[k++] = c - 1;
        if (cx < gw - 1 && !seen[c + 1]) nb[k++] = c + 1;
        if (cy > 0 && !seen[c - gw]) nb[k++] = c - gw;
        if (cy < gh - 1 && !seen[c + gw]) nb[k++] = c + gw;
        if (!k) { st.pop_back(); continue; }
        int n = nb[rnd(seed) % k];
        seen[n] = 1; link(c, n); st.push_back(n);
    }
    // algunos atajos para que no sea un laberinto puro
    for (int i = 0; i < N / 6; i++) {
        int c = rnd(seed) % N, cx = c % gw;
        if (c == s || c == g) continue;
        int n = (rnd(seed) & 1) && cx < gw - 1 ? c + 1 : c + gw;
        if (n >= N || n == s || n == g) continue;
        link(c, n);
    }
    link(s, sN); link(g, gN);
    auto keyOf = [&](int r) { return r == s ? 256 | mask[r] : r == g ? 512 | mask[r] : mask[r]; };
    std::vector<int> pick(N, 0);
    std::vector<const RoomVariant*> chosen(N, nullptr);
    auto variants = [&](int r) -> const std::vector<RoomVariant>* {
        auto it = table.find(keyOf(r));
        if (it == table.end() || it->second.empty()) it = table.find(mask[r]);
        if (it == table.end() || it->second.empty()) it = table.find(0);
        return it == table.end() ? nullptr : &it->second;
    };
    auto stamp = [&](int r) {
        const auto* vs = variants(r);
        Tile* dst = &t_[(r / gw) * ROOM_H * w_ + (r % gw) * ROOM_W];
        chosen[r] = nullptr;
        if (!vs) { for (int y = 0; y < ROOM_H; y++) for (int x = 0; x < ROOM_W; x++) { dst[y * w_ + x] = Tile(); dst[y * w_ + x].type = Solid; } return; }
        const RoomVariant& v = (*vs)[pick[r] % vs->size()];
        chosen[r] = &v;
        for (int y = 0; y < ROOM_H; y++)
            for (int x = 0; x < ROOM_W; x++) dst[y * w_ + x] = v.t[y * ROOM_W + x];
    };
    t_.assign(w_ * h_, Tile());
    rooms_ = N;
    for (int r = 0; r < N; r++) { pick[r] = rnd(seed); stamp(r); }
    auto findFloor = [&](int r, bool last) {
        int rx = r % gw, ry = r / gw;
        sf::Vector2f best(rx * ROOM_W * TILE + 80.f, ry * ROOM_H * TILE + 40.f);
        for (int y = ry * ROOM_H + 1; y < (ry + 1) * ROOM_H; y++)
            for (int x = rx * ROOM_W + 1; x < (rx + 1) * ROOM_W - 1; x++)
                if (standable(x, y)) {
                    best = sf::Vector2f(x * TILE + TILE / 2.f, (y + 1) * TILE - 0.01f);
                    if (!last) return best;
                }
        return best;
    };
    // comprobar y reparar
    static std::vector<int> prev;
    repairs = 0;
    for (int pass = 0; pass < 60; pass++) {
        spawn_ = findFloor(s, false);
        exit_ = findFloor(g, true);
        sf::Vector2i sc = cellOf(spawn_), gc = cellOf(exit_);
        reach(sc, prev, nullptr, gc.y * w_ + gc.x);
        if (prev[gc.y * w_ + gc.x] != -2) {
            chests_.clear(); shops_.clear();
            for (int r = 0; r < N; r++)
                if (chosen[r] && r != s && r != g)   // provisional: sin cofres en la entrada ni en la salida
                    for (auto& c : chosen[r]->chests)
                        chests_.push_back({c.pos + sf::Vector2f((r % gw) * ROOM_W * TILE, (r / gw) * ROOM_H * TILE), c.type});
            for (int y = 1; y < h_; y++)
                for (int x = 0; x < w_; x++)
                    if (t_[y * w_ + x].type == Shop && standable(x, y)) shops_.push_back(sf::Vector2f(x * TILE + TILE / 2.f, (y + 1) * TILE - 0.01f));
            return true;
        }
        // salas alcanzadas en parte y vecinas no alcanzadas por una conexión del árbol: cambiar ambas
        std::vector<char> got(N, 0);
        for (int c = 0; c < w_ * h_; c++) if (prev[c] != -2) got[(c / w_ / ROOM_H) * gw + (c % w_) / ROOM_W] = 1;
        int changed = 0;
        for (int r = 0; r < N; r++) {
            if (!got[r]) continue;
            int cx = r % gw, cy = r / gw;
            int nb[4] = {cx > 0 && (mask[r] & 1) ? r - 1 : -1, cx < gw - 1 && (mask[r] & 4) ? r + 1 : -1,
                         cy > 0 && (mask[r] & 2) ? r - gw : -1, cy < gh - 1 && (mask[r] & 8) ? r + gw : -1};
            for (int n : nb)
                if (n >= 0 && !got[n]) {
                    if (r != s || pass > 20) { pick[r] = rnd(seed); stamp(r); }
                    pick[n] = rnd(seed); stamp(n); changed++;
                }
        }
        repairs++;
        if (!changed) { pick[g] = rnd(seed); stamp(g); }
    }
    return false;
}

bool Level::dig(int x, int y) {
    if (x <= 0 || y <= 0 || x >= w_ - 1 || y >= h_ - 1) return false;
    Tile& t = t_[y * w_ + x];
    if (t.type != Solid) return false;
    t.type = Empty;
    for (int l = 1; l < 5; l++) t.layer[l] = -1;   // provisional: queda el fondo (capa 0)
    return true;
}

bool Level::solid(int x, int y) const {
    if (x < 0 || x >= w_ || y >= h_) return true;
    if (y < 0) return false;
    return t_[y * w_ + x].type == Solid;
}
bool Level::platform(int x, int y) const {
    return x >= 0 && x < w_ && y >= 0 && y < h_ && t_[y * w_ + x].type == Platform;
}
bool Level::spikes(int x, int y) const {
    return x >= 0 && x < w_ && y >= 0 && y < h_ && t_[y * w_ + x].type == Spikes;
}
bool Level::ladder(int x, int y) const {
    return x >= 0 && x < w_ && y >= 0 && y < h_ && t_[y * w_ + x].type == Ladder;
}
bool Level::standable(int x, int y) const {
    if (x < 0 || x >= w_ || y < 1 || y >= h_ - 1) return false;
    if (solid(x, y) || spikes(x, y)) return false;
    return solid(x, y + 1) || platform(x, y + 1) || (ladder(x, y + 1) && !ladder(x, y));
}
std::vector<sf::Vector2i> Level::floorCells() const {
    std::vector<sf::Vector2i> v;
    for (int y = 1; y < h_ - 1; y++)
        for (int x = 0; x < w_; x++) if (standable(x, y)) v.push_back({x, y});
    return v;
}

void Level::drawLayers(sf::RenderTarget& rt, const sf::FloatRect& view, int from, int to) const {
    int x0 = std::max(0, (int)(view.left / TILE) - 1), x1 = std::min(w_, (int)((view.left + view.width) / TILE) + 2);
    int y0 = std::max(0, (int)(view.top / TILE) - 1), y1 = std::min(h_, (int)((view.top + view.height) / TILE) + 2);
    static sf::VertexArray va(sf::Quads);
    for (int l = from; l <= to; l++) {
        const sf::Texture& tex = assets().tiles[l];
        int cols = std::max(1u, tex.getSize().x / TILE), rows = std::max(1u, tex.getSize().y / TILE);
        va.clear();
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                int idx = t_[y * w_ + x].layer[l];
                if (idx < 0 || idx >= cols * rows) continue;
                // 160 "W" y 161 "S" de la capa media son marcas del editor (agua y tienda), no arte: el original
                // genera el agua (Level::generateWater) y crea un Shop en las teselas de tipo 8 (addTileEntities).
                if (l == 2 && idx >= 160 && idx <= 163) continue;
                float u = (idx % cols) * TILE, v = (idx / cols) * TILE, px = x * TILE, py = y * TILE;
                va.append(sf::Vertex({px, py}, {u, v}));
                va.append(sf::Vertex({px + TILE, py}, {u + TILE, v}));
                va.append(sf::Vertex({px + TILE, py + TILE}, {u + TILE, v + TILE}));
                va.append(sf::Vertex({px, py + TILE}, {u, v + TILE}));
            }
        rt.draw(va, sf::RenderStates(&tex));
    }
}
// Agua provisional (propia): relleno azul translúcido sobre las teselas de tipo 9, con la superficie más clara.
// El original simula masas de agua (generateWater/updateWater/drawWater); aquí aún es solo dibujo, se cruza como aire.
void Level::drawWater(sf::RenderTarget& rt, const sf::FloatRect& view, float time) const {
    int x0 = std::max(0, (int)(view.left / TILE) - 1), x1 = std::min(w_, (int)((view.left + view.width) / TILE) + 2);
    int y0 = std::max(0, (int)(view.top / TILE) - 1), y1 = std::min(h_, (int)((view.top + view.height) / TILE) + 2);
    static sf::VertexArray va(sf::Quads);
    va.clear();
    const sf::Color body(40, 90, 170, 120), top(120, 180, 230, 170);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            if (t_[y * w_ + x].type != Water) continue;
            float px = x * TILE, py = y * TILE;
            bool surface = y == 0 || t_[(y - 1) * w_ + x].type != Water;
            float wave = surface ? 1.5f * sinf(time * 3.f + x * 0.9f) : 0.f, sy = py + 3 + wave;
            if (surface) {
                va.append(sf::Vertex({px, sy - 1}, top)); va.append(sf::Vertex({px + TILE, sy - 1}, top));
                va.append(sf::Vertex({px + TILE, sy + 1}, top)); va.append(sf::Vertex({px, sy + 1}, top));
            }
            float ty = surface ? sy + 1 : py;
            va.append(sf::Vertex({px, ty}, body)); va.append(sf::Vertex({px + TILE, ty}, body));
            va.append(sf::Vertex({px + TILE, py + TILE}, body)); va.append(sf::Vertex({px, py + TILE}, body));
        }
    if (va.getVertexCount()) rt.draw(va);
}
void Level::drawSpikes(sf::RenderTarget& rt, const sf::FloatRect& view) const {
    static sf::VertexArray va(sf::Quads);
    va.clear();
    int x0 = std::max(0, (int)(view.left / TILE) - 1), x1 = std::min(w_, (int)((view.left + view.width) / TILE) + 2);
    int y0 = std::max(0, (int)(view.top / TILE) - 1), y1 = std::min(h_, (int)((view.top + view.height) / TILE) + 2);
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            if (t_[y * w_ + x].type == Spikes) {
                float px = x * TILE, py = y * TILE;
                va.append(sf::Vertex({px, py}, {0, 0}));
                va.append(sf::Vertex({px + 16, py}, {16, 0}));
                va.append(sf::Vertex({px + 16, py + 16}, {16, 16}));
                va.append(sf::Vertex({px, py + 16}, {0, 16}));
            }
    rt.draw(va, sf::RenderStates(&assets().spikes));
}

// ---------------- cuerpo ----------------
void Body::move(const Level& lv, float f, bool drop) {
    hitWall = false;
    pos.x += vel.x * f;
    int ty0 = (int)floorf((pos.y - hh + 0.5f) / TILE), ty1 = (int)floorf((pos.y - 0.5f) / TILE);
    if (vel.x > 0) {
        int tx = (int)floorf((pos.x + hw) / TILE);
        for (int ty = ty0; ty <= ty1; ty++) if (lv.solid(tx, ty)) { pos.x = tx * TILE - hw - 0.01f; vel.x = 0; hitWall = true; break; }
    } else if (vel.x < 0) {
        int tx = (int)floorf((pos.x - hw) / TILE);
        for (int ty = ty0; ty <= ty1; ty++) if (lv.solid(tx, ty)) { pos.x = (tx + 1) * TILE + hw + 0.01f; vel.x = 0; hitWall = true; break; }
    }
    float oldY = pos.y;
    pos.y += vel.y * f;
    int tx0 = (int)floorf((pos.x - hw + 0.5f) / TILE), tx1 = (int)floorf((pos.x + hw - 0.5f) / TILE);
    onGround = false;
    if (vel.y >= 0) {
        int ty = (int)floorf(pos.y / TILE);
        for (int tx = tx0; tx <= tx1; tx++) {
            bool plat = !drop && (lv.platform(tx, ty) || (lv.ladder(tx, ty) && !lv.ladder(tx, ty - 1))) && oldY <= ty * TILE + 0.01f;
            if (lv.solid(tx, ty) || plat) { pos.y = ty * TILE - 0.01f; vel.y = 0; onGround = true; break; }
        }
    } else {
        int ty = (int)floorf((pos.y - hh) / TILE);
        for (int tx = tx0; tx <= tx1; tx++) if (lv.solid(tx, ty)) { pos.y = (ty + 1) * TILE + hh + 0.01f; vel.y = 0; break; }
    }
}

// ---------------- jugador ----------------
// Del original: gravedad 0,16 (Level::gravity), salto 3,5 (Player::jumpSpeed), velocidad máxima 1,5 (caballero: SPD 1 →
// moveSpeed = 1·0,1 + 1,4, Player::updateStats). Player::moveHorizontal acelera 0,6 en el suelo, 0,2 al girar en el suelo y
// 0,25 en el aire; Player::step frena cada frame ×0,8 en el suelo y ×0,9 en el aire. Escaleras a 0,8 (moveUp/moveDown).
// Caída máxima: provisional.
// MEDIDO en el original (hito 4, vídeo del PC, 18-12-2026; provisional, ±20 %): el salto largo dura ~28 frames y sube ~34 px,
// el corto ~18 frames y ~24 px (impulso ≈ 5, gravedad ≈ 0,36), y la carrera da ≥ 1,8 px/frame. Con 0,16 y 3,5 la subida
// salía igual pero tardaba 44 frames. Esos tres valores valen solo para el jugador; los monstruos siguen con GRAV/MAXFALL.
static const float GRAV = 0.16f, MAXFALL = 4.0f, LADDER = 0.8f;
static const float PGRAV = 0.36f, JUMP = 5.0f, PMAXFALL = 6.0f, MAXRUN = 1.8f;
static const float ACCEL_GROUND = 0.6f, ACCEL_TURN = 0.2f, ACCEL_AIR = 0.25f, DRAG_GROUND = 0.8f, DRAG_AIR = 0.9f;

void Player::reset(sf::Vector2f p) {
    climbing = false;
    b = Body(); b.pos = p; b.hw = 4; b.hh = 14;
    attackT = -1; hurtT = 0; hp = maxHp;
}

void Player::step(const Level& lv, const Pad& pad, float f) {
    justJumped = justLanded = justSwung = false;
    bool busy = attackT >= 0;
    b.vel.x *= powf(b.onGround ? DRAG_GROUND : DRAG_AIR, f);
    int dir = pad.left && !pad.right ? -1 : pad.right && !pad.left ? 1 : 0;
    if (dir) {
        bool turning = (dir < 0) != facingLeft;
        float acc = !b.onGround ? ACCEL_AIR : turning ? ACCEL_TURN : ACCEL_GROUND;
        b.vel.x += dir * acc * f;
        if (!busy) facingLeft = dir < 0;
    }
    if (fabsf(b.vel.x) < 0.01f) b.vel.x = 0;
    float maxRun = busy && b.onGround ? MAXRUN * 0.5f : MAXRUN;
    b.vel.x = std::max(-maxRun, std::min(maxRun, b.vel.x));
    if (hurtT > 0) hurtT -= f;
    if (pad.jump && !jumpHeld && (b.onGround || climbing) && !pad.down) { b.vel.y = -JUMP; b.onGround = false; justJumped = true; }
    if (!pad.jump && b.vel.y < -1.f) b.vel.y = -1.f;   // salto variable: diseño propio (soltar = subida máx. 1 px/frame)
    if (pad.down && pad.jump && b.onGround) dropT = 14;  // abajo + salto: bajar de una plataforma
    if (dropT > 0) dropT -= f;
    bool drop = dropT > 0;
    jumpHeld = pad.jump;
    // Ataque con el arma equipada (attacks.json): guion según el tipo de arma (GameData::scriptFor). attackT = frames
    // desde el inicio. Arco y ballesta se tensan mientras se mantiene el botón y disparan al soltarlo; varitas y varas
    // lanzan un hechizo (provisional: tiempos, velocidad y daño propios).
    if (!weapon) weapon = game::gameData().weapon("sword");
    if (pad.attack && !attackHeld && attackT < 0 && castT < 0 && weapon) {
        if (caster()) {
            bool rod = weapon->type & game::W_ROD;
            const float kRodCost = 5;   // provisional
            if (!rod && charges <= 0) fizzle = true;
            else if (rod && mp < kRodCost) noMana = true;
            else { if (rod) mp -= kRodCost; else charges--; castT = 0; justSwung = true; casts++; }
        }
        else if (const game::AttackScript* sc = game::gameData().scriptFor(*weapon)) {
            atk.start(sc, weapon, facingLeft); atk.setHold(sc->manualStop); released = false; attackT = 0; justSwung = !sc->manualStop;
            if (sc->manualStop) draws++;
        }
    }
    if (atk.running() && atk.script()->manualStop && !released && !pad.attack) {
        released = true; atk.setHold(false);
        float ch = atk.charge();
        if (ch >= 0.25f) {   // provisional: menos tensado, no sale la flecha
            const game::KeyFrame* k = atk.keyFrame();
            float dir = facingLeft ? -1.f : 1.f;
            shot.want = true; shot.kind = ShotArrow;
            shot.pos = b.pos + sf::Vector2f(dir * (k->ox + k->projX * 0.5f), k->oy + k->projY);
            shot.vel = sf::Vector2f(dir * (2.f + 4.f * ch), 0);
            shot.minD = weapon->projMin + weaponPlus; shot.maxD = weapon->projMax + weaponPlus; shot.kb = weapon->projKnock;
            justSwung = true;
        } else { atk.stop(); cancels++; }
    }
    if (castT >= 0) {
        float before = castT;
        castT += f;
        if (before < 18 && castT >= 18) castNow = true;   // suelta el hechizo: el efecto lo pone Game::castSpell

        if (castT >= 32) castT = -1;
    }
    attackHeld = pad.attack;
    if (maxMp > 0) mp = std::min((float)maxMp, mp + f / 30.f);   // maná: 2 por segundo (provisional)
    if (atk.running()) { atk.step(f); attackT = atk.running() ? atk.time() : -1; }
    // Escaleras (tesela 3): arriba/abajo para agarrarse; sin gravedad mientras se sube; salto para soltarse.
    int lx = (int)floorf(b.pos.x / TILE), lyFeet = (int)floorf((b.pos.y - 1) / TILE), lyBelow = (int)floorf((b.pos.y + 1) / TILE);
    bool onLadder = lv.ladder(lx, lyFeet) || lv.ladder(lx, (int)floorf((b.pos.y - 8) / TILE));
    bool ladderBelow = lv.ladder(lx, lyBelow);
    if (!climbing && ((pad.up && onLadder) || (pad.down && ladderBelow && b.onGround)) && attackT < 0 && castT < 0) {
        climbing = true; b.pos.x = lx * TILE + TILE / 2.f; if (pad.down) b.pos.y += 2;
    }
    if (climbing) {
        b.vel.x = 0;
        b.vel.y = pad.up ? -LADDER : pad.down ? LADDER : 0.f;
        bool still = lv.ladder(lx, (int)floorf((b.pos.y - 1) / TILE)) || lv.ladder(lx, (int)floorf((b.pos.y - 8) / TILE));
        if (justJumped || !still) { climbing = false; if (!still && pad.up) b.vel.y = -1.5f; }
    } else b.vel.y = std::min(PMAXFALL, b.vel.y + PGRAV * f);
    bool was = b.onGround;
    b.move(lv, f, drop || (climbing && pad.down));
    if (climbing && b.onGround && pad.down) climbing = false;
    if (b.onGround && !was) justLanded = true;
    animT += f * (fabsf(b.vel.x) > 0.05f ? fabsf(b.vel.x) : 0.f);
    idleT += f;
}


static const ClassDef kClasses[NumClasses] = {
    // nombre, carpeta, STR DEX VIT SPD STA INT LUK, arma inicial (provisional)
    {"Caballero", "knight", 3, 2, 5, 1, 0, 3, 0, "sword"},
    {"Picaro", "rogue", 1, 4, 3, 1, 0, 3, 1, "dagger"},
    {"Mago", "mage", 0, 2, 1, 1, 0, 10, 0, "rod-magic"},   // provisional: la vara gasta maná (la varita se agotaba)
    {"Desposeido", "deprived", 3, 4, 5, 1, 3, 4, 1, "unarmed"},
    {"Maestro de bestias", "ranger", 3, 2, 2, 1, 1, 1, 1, "bow"},
};
const ClassDef& classDef(int c) { return kClasses[(c % NumClasses + NumClasses) % NumClasses]; }

void Player::setClass(int c) {
    cls = (c % NumClasses + NumClasses) % NumClasses;
    const ClassDef& d = kClasses[cls];
    str = d.str; dex = d.dex; vit = d.vit; spd = d.spd; sta = d.sta; intel = d.intel; luk = d.luk;
    for (bool& w : worn) w = false;
    weaponPlus = 0;
    updateStats(); hp = maxHp; mp = (float)maxMp;
    setWeapon(game::gameData().weapon(d.weapon));
}
int Player::stat(int a) const {
    int base[7] = {str, dex, vit, spd, sta, intel, luk};
    return a >= AttrStr && a <= AttrLuk ? base[a - AttrStr] + bonus[a - AttrStr] : 0;
}
void Player::updateStats() {
    for (int& b : bonus) b = 0;
    defense = 0;
    for (int s = 0; s < NumSlots; s++) {
        if (!worn[s]) continue;
        defense += equip[s].def + equip[s].plus;
        if (equip[s].attr >= AttrStr && equip[s].attr <= AttrLuk) bonus[equip[s].attr - AttrStr] += equip[s].attrVal;
    }
    maxHp = stat(AttrStr + 2) * 10 + 50;                                        // Player::updateStats (VIT)
    meleeDamage = (int)(stat(AttrStr) * 0.5f + stat(AttrStr + 1) * 0.25f + 1);  // se suma al golpe de cuerpo a cuerpo (al golpear)
    atkBonus = weaponPlus;                                                      // encantamiento: + daño de cada forma
    maxMp = 10 + 5 * stat(AttrStr + 5);                                         // maná por INT (provisional)
    hp = std::min(hp, maxHp); mp = std::min(mp, (float)maxMp);
}
void Player::setWeapon(const game::WeaponDef* w) {
    weapon = w; atk.stop(); attackT = -1; castT = -1;
    // varitas: 4 cargas al cogerla de cero (provisional; la rota, ninguna); el resto no tiene cargas
    charges = w && (w->type & game::W_WAND) && !(w->type & game::W_ROD) ? (w->name == "wand-broken" ? 0 : 4) : -1;
}

// Sprite de la clase: "classes/knight/1/swing.png" de un guion → la carpeta de la clase del jugador.
static const sf::Texture& classTex(int cls, const std::string& scriptSprite) {
    std::string n = scriptSprite;
    size_t a = n.find("classes/");
    if (a != std::string::npos) {
        size_t b = n.find('/', a + 8);
        if (b != std::string::npos) n = n.substr(0, a + 8) + classDef(cls).folder + n.substr(b);
    }
    return assets().get("gfx/" + n);
}
static const sf::Texture& classTex(int cls, const char* sprite) {
    return assets().get(std::string("gfx/classes/") + classDef(cls).folder + "/1/" + sprite + ".png");
}

static void drawFrame(sf::RenderTarget& rt, const sf::Texture& tex, int fw, int fh, int frame, sf::Vector2f at, bool flip,
                      sf::Color c = sf::Color::White, float ox = -1, float oy = -1) {
    int cols = std::max(1u, tex.getSize().x / fw), total = std::max(1u, cols * (tex.getSize().y / fh));
    frame %= total;
    sf::Sprite s(tex, sf::IntRect((frame % cols) * fw, (frame / cols) * fh, fw, fh));
    s.setOrigin(ox < 0 ? fw / 2.f : ox, oy < 0 ? (float)fh : oy);
    s.setPosition(roundf(at.x), roundf(at.y) + 1);
    if (flip) s.setScale(-1, 1);
    s.setColor(c);
    rt.draw(s);
}

void Player::draw(sf::RenderTarget& rt) const {
    Assets& a = assets();
    if (hurtT > 0 && ((int)hurtT / 3) % 2) return;   // parpadeo de invulnerabilidad
    auto drawWeapon = [&](const game::WeaponDef* w, sf::Vector2f grip, float deg, bool flip) {
        if (!w) return;
        const sf::Texture& sheet = w->sheet == "items/items-weapons.png" ? a.weapons : a.get("gfx/" + w->sheet);
        int cols = std::max(1, (int)sheet.getSize().x / std::max(1, w->w));
        sf::Sprite ws(sheet, sf::IntRect((w->frame % cols) * w->w, (w->frame / cols) * w->h, w->w, w->h));
        ws.setOrigin(w->anchorX * w->w, w->anchorY * w->h);
        ws.setPosition(grip.x, grip.y + 1);
        float d0 = flip ? 180.f - deg : deg;   // giro sin reflejar
        ws.setRotation(flip ? -d0 : d0);
        if (flip) ws.setScale(-1, 1);
        rt.draw(ws);
    };
    if (atk.running()) {
        // quien ataca: el sprite del guion en la carpeta de la clase; el arma: su sprite de la hoja, girado en la empuñadura
        const game::AttackScript* sc = atk.script();
        drawFrame(rt, classTex(cls, sc->wielderSprite), sc->wielderW, sc->wielderH, atk.wielderFrame(), b.pos, facingLeft);
        sf::Vector2f grip; float deg; bool flip;
        atk.weaponPose(b.pos, grip, deg, flip);
        drawWeapon(atk.weapon(), grip, deg, flip);
        if (!sc->overlay.empty())   // brazos por encima del arma (golpe pesado)
            drawFrame(rt, classTex(cls, sc->overlay), sc->wielderW, sc->wielderH, atk.wielderFrame(), b.pos, facingLeft);
        if (!sc->aimArm.empty()) {  // brazo que sujeta el arco, en el hombro ("aim-origin"), girado como el arma
            const game::KeyFrame* k = atk.keyFrame();
            const sf::Texture& t = classTex(cls, sc->aimArm);
            sf::Sprite arm(t, sf::IntRect(0, 0, sc->aimArmW, sc->aimArmH));
            arm.setOrigin(sc->aimArmAX * sc->aimArmW, sc->aimArmAY * sc->aimArmH);
            arm.setPosition(roundf(b.pos.x + (facingLeft ? -k->aimX : k->aimX)), roundf(b.pos.y + k->aimY) + 1);
            if (facingLeft) arm.setScale(-1, 1);
            rt.draw(arm);
        }
        return;
    }
    if (castT >= 0) {
        // hechizo: «casting» (3 fotogramas) y al soltarlo «cast_released»; la varita en la mano (provisional)
        if (castT < 18) drawFrame(rt, classTex(cls, "casting"), 24, 24, (int)(castT / 6), b.pos, facingLeft);
        else drawFrame(rt, classTex(cls, "cast_released"), 24, 24, std::min(3, (int)((castT - 18) / 4)), b.pos, facingLeft);
        float dir = facingLeft ? -1.f : 1.f;
        drawWeapon(weapon, b.pos + sf::Vector2f(dir * 6, -9), castT < 18 ? -60.f : 0.f, facingLeft);
        return;
    }
    const char* sp;
    int frame;
    if (climbing) { sp = "climb"; frame = (int)(b.pos.y / 4); }
    else if (!b.onGround) { sp = b.vel.y < 0 ? "jump" : "fall"; frame = (int)(idleT / 6); }
    else if (fabsf(b.vel.x) > 0.05f) { sp = "walk"; frame = (int)(animT / 5); }
    else { sp = "stand"; frame = (int)(idleT / 8); }
    drawFrame(rt, classTex(cls, sp), 24, 24, frame, b.pos, facingLeft);
}

// ---------------- piloto automático ----------------
// Nodos = casillas donde se puede estar de pie. Aristas: andar ±1, caer desde el borde, saltar hasta 3 arriba y
// 3 de lado (con hueco libre encima). BFS en la rejilla del piso (40×24 = 960 casillas, < 1 ms).
// Alcance por casillas donde se puede estar (andar, caer, saltar, escaleras, plataformas). Lo usan el piloto y la
// comprobación del generador. prev[c] = casilla anterior (-1 origen, -2 sin alcanzar).
void Level::reach(sf::Vector2i s, std::vector<int>& prev, const std::vector<std::pair<int, int>>* banned, int stopAt) const {
    int W = w_, H = h_;
    prev.assign(W * H, -2);
    std::vector<int> q; q.reserve(W * H);   // local: lo llaman a la vez el hilo principal (piloto) y el del generador
    auto push = [&](int x, int y, int from_) {
        if (x < 0 || y < 0 || x >= W || y >= H || prev[y * W + x] != -2 || !node(x, y)) return;
        if (from_ >= 0 && banned && !banned->empty())
            for (auto& e : *banned) if (e.first == from_ && e.second == y * W + x) return;
        prev[y * W + x] = from_; q.push_back(y * W + x);
    };
    for (int k = 0; k < 8 && !node(s.x, s.y); k++) s.y++;
    push(s.x, s.y, -1);
    for (size_t qi = 0; qi < q.size(); qi++) {
        int c = q[qi], x = c % W, y = c / W;
        if (c == stopAt) return;
        if (ladder(x, y) || ladder(x, y + 1)) { if (ladder(x, y) || ladder(x, y - 1)) push(x, y - 1, c); if (ladder(x, y + 1)) push(x, y + 1, c); }
        if (platform(x, y + 1))
            for (int fy = y + 2; fy < H; fy++) {
                if (solid(x, fy) || spikes(x, fy)) break;
                if (node(x, fy)) { push(x, fy, c); break; }
            }
        if (ladder(x, y) && !standable(x, y)) continue;
        for (int dx = -1; dx <= 1; dx += 2) {
            push(x + dx, y, c);
            if (!solid(x + dx, y) && !standable(x + dx, y))
                for (int fy = y + 1; fy < H; fy++) {
                    if (solid(x + dx, fy) || spikes(x + dx, fy)) break;
                    if (node(x + dx, fy)) { push(x + dx, fy, c); break; }
                }
        }
        // salto: hasta 2 teselas arriba (3,5²/(2·0,16) ≈ 38 px) y 3 de lado; saltito bajo por pasillos de 1 tesela
        for (int up = 0; up <= 2; up++) {
            if (up > 0 && solid(x, y - up)) break;
            for (int dx = -3; dx <= 3; dx++) {
                if (dx == 0 && up == 0) continue;
                int nx = x + dx, ny = y - up;
                bool clear = true;
                for (int sx = std::min(x, nx); sx <= std::max(x, nx) && clear; sx++)
                    if (solid(sx, ny) || (up > 0 && solid(sx, ny - 1))) clear = false;
                if (clear) push(nx, ny, c);
            }
        }
    }
}


bool Autopilot::plan(const Level& lv, sf::Vector2f from, sf::Vector2f to) {
    replans++;
    path_.clear(); next_ = 0; goal_ = to;
    int W = lv.w();
    sf::Vector2i g = cellOf(to);
    static std::vector<int> prev;
    lv.reach(cellOf(from), prev, &banned_, g.y * W + g.x);
    if (prev[g.y * W + g.x] == -2) { noPath++; return false; }
    for (int c = g.y * W + g.x; c >= 0; c = prev[c]) path_.push_back({c % W, c / W});
    std::reverse(path_.begin(), path_.end());
    next_ = path_.size() > 1 ? 1 : 0;
    return true;
}

Pad Autopilot::drive(const Level& lv, const Player& p, const std::vector<Enemy>& en, float f) {
    Pad pad;
    if (jumpCool > 0) jumpCool -= f;
    if (swingCool > 0) swingCool -= f;
    // atasco: sin avanzar 2 s → replanificar (se mide siempre, también mientras ataca)
    sf::Vector2f mv = p.b.pos - lastPos_;
    if (fabsf(mv.x) + fabsf(mv.y) < 0.2f * f) stuckT += f; else stuckT = 0;
    lastPos_ = p.b.pos;
    // sin acercarse a la meta 4 s (aunque se mueva, p. ej. subiendo y bajando una escalera) = atasco. Se mide con lo
    // que queda de camino y no con next_, porque cada replan por desvío reinicia next_ (build 031: 4 min yendo y
    // viniendo entre dos casillas con 100 desvíos y un solo atasco).
    if (!path_.empty()) {
        size_t left = path_.size() - std::min(next_, path_.size());
        if (left < bestLeft_) { bestLeft_ = left; progressT = 0; } else progressT += f;
    }
    if (progressT > 240) { progressT = 0; stuckT = 1000; }
    if (stuckT > 120) {
        bool noProgress = stuckT >= 1000;
        stuck++; stuckFloor++; stuckT = 0; ignoreT = 90;
        sf::Vector2i c((int)floorf(p.b.pos.x / TILE), (int)floorf((p.b.pos.y - 1) / TILE));
        if (next_ < path_.size()) {
            sf::Vector2i n = path_[next_], from = next_ > 0 ? path_[next_ - 1] : c;
            LOGI("[piloto] %s en (%d,%d) hacia (%d,%d): tesela debajo %d, destino %d, escalera %d/%d, en suelo %d, trepando %d",
                 noProgress ? "sin progreso" : "atasco", c.x, c.y, n.x, n.y, (int)lv.solid(c.x, c.y + 1) + 2 * lv.platform(c.x, c.y + 1), (int)lv.solid(n.x, n.y + 1),
                 (int)lv.ladder(c.x, c.y), (int)lv.ladder(n.x, n.y), (int)p.b.onGround, (int)p.climbing);
            banned_.push_back({from.y * lv.w() + from.x, n.y * lv.w() + n.x});
            if (from != c) banned_.push_back({c.y * lv.w() + c.x, n.y * lv.w() + n.x});
        }
        plan(lv, p.b.pos, goal_);
        bestLeft_ = (size_t)-1;   // el desvío puede ser más largo: contar el progreso desde aquí
    }
    if (ignoreT > 0) ignoreT -= f;
    // atacar a un enemigo al alcance del tajo (misma altura), mirando hacia él
    for (auto& e : en) {
        if (e.deadT >= 0 || ignoreT > 0) continue;
        sf::Vector2f d = e.b.pos - p.b.pos;
        if (fabsf(d.x) < 24 && fabsf(d.y) < 12) {
            bool left = d.x < 0;
            if (left != p.facingLeft && p.attackT < 0) { pad.left = left; pad.right = !left; return pad; }
            if (swingCool <= 0 && p.attackT < 0) { pad.attack = true; swingCool = 22; }
            return pad;
        }
    }
    if (path_.empty() || next_ >= path_.size()) { plan(lv, p.b.pos, goal_); if (path_.empty()) return pad; }
    sf::Vector2i cur((int)floorf(p.b.pos.x / TILE), (int)floorf((p.b.pos.y - 1) / TILE));
    // avanzar por el camino cuando ya estamos en el nodo
    while (next_ < path_.size() && cur == path_[next_] && (p.b.onGround || p.climbing)) next_++;
    // Desviado del camino (un golpe lo empujó o cayó): si está de pie lejos del nodo siguiente, recalcular.
    if ((p.b.onGround || p.climbing) && next_ < path_.size()) {
        sf::Vector2i n0 = path_[next_];
        sf::Vector2i pr = next_ > 0 ? path_[next_ - 1] : n0;
        int dn = abs(n0.x - cur.x) + abs(n0.y - cur.y), dp = abs(pr.x - cur.x) + abs(pr.y - cur.y);
        if (dn > 4 && dp > 1) { offPath++; plan(lv, p.b.pos, goal_); return pad; }
    }
    if (next_ >= path_.size()) return pad;
    sf::Vector2i n = path_[next_];
    float tx = n.x * TILE + TILE / 2.f, dx = tx - p.b.pos.x;
    bool vertical = n.x == cur.x && (lv.ladder(n.x, n.y) || lv.ladder(cur.x, cur.y) || lv.ladder(n.x, n.y + 1));
    bool dropPlat = n.x == cur.x && n.y > cur.y && lv.platform(cur.x, cur.y + 1);
    if (dropPlat && !vertical) {
        if (fabsf(dx) > 3.f) { pad.left = dx < 0; pad.right = dx > 0; }
        else { pad.down = true; pad.jump = p.b.onGround && jumpCool <= 0; if (pad.jump) jumpCool = 20; }
        goto stuckCheck;
    }
    if (vertical || p.climbing) {
        if (fabsf(dx) > 2.f && !p.climbing) { pad.left = dx < 0; pad.right = dx > 0; return pad; }
        if (n.y < cur.y) {
            pad.up = true;
            // escalera que empieza por encima del alcance (builds 039–040: "escalera 0/1, en suelo 1"): saltar y agarrarse
            bool reach = lv.ladder(cur.x, cur.y) || lv.ladder(cur.x, (int)floorf((p.b.pos.y - 8) / TILE));
            if (!p.climbing && !reach) {
                if (p.b.onGround && jumpCool <= 0) { pad.jump = true; jumpCool = 20; }
                else if (!p.b.onGround && p.b.vel.y < 0) pad.jump = true;   // mantener: salto completo
            }
        } else if (n.y > cur.y) pad.down = true;
        else if (p.climbing) { pad.left = dx < 0; pad.right = dx > 0; pad.jump = jumpCool <= 0; if (pad.jump) jumpCool = 10; }
        goto stuckCheck;
    }
    if (fabsf(dx) > 2.5f) { pad.left = dx < 0; pad.right = dx > 0; }
    {
    bool needUp = n.y < cur.y, gap = abs(n.x - cur.x) > 1 && n.y <= cur.y;
    if (p.b.onGround && (needUp || gap || p.b.hitWall) && jumpCool <= 0) { pad.jump = true; jumpCool = 10; }
    if (!p.b.onGround && p.b.vel.y < 0 && needUp) pad.jump = true;
    if (!p.b.onGround && p.b.vel.y < 0 && gap && !lv.solid(cur.x, cur.y - 1)) pad.jump = true;   // mantener para el salto alto
    }
stuckCheck:
    return pad;
}

// ---------------- piso siguiente por adelantado ----------------
// Generar en el hilo principal costaba un tirón de 60–85 ms al cambiar de piso [CPU-bound]. Un hilo en el núcleo 1
// prepara el piso siguiente mientras se juega el actual; al llegar a la salida solo se intercambian los vectores.
// Mismas semillas que antes (seed + piso·7919 + intento·31337): los pisos no cambian por hacerlo en otro hilo.
// Protocolo: el hilo principal pide (request) y recoge (take); el hilo solo toca lv_ con state_ == 1.
static int buildFloor(Level& lv, uint32_t seed, unsigned floor) {
    // El tamaño del acto sale de rooms.json: esperar a que esté leído (build 031: el piso 1 se pidió durante el
    // título, antes de terminar la lectura, y salió de 4×3 salas en vez de 10×8).
    while (g_roomsState == 1) sceKernelDelayThread(1000);
    int tries = 0;
    for (; tries < 12; tries++)
        if (lv.build(0, g_actW[0] ? g_actW[0] : 4, g_actH[0] ? g_actH[0] : 3, seed + floor * 7919 + tries * 31337)) break;
    return tries;
}

class FloorMaker {
public:
    void start() {
        self_ = this;
        sema_ = sceKernelCreateSema("vg_floor", 0, 0, 1, nullptr);
        th_ = sema_ < 0 ? -1 : sceKernelCreateThread("vg_floor", thread, 150, 256 * 1024, 0, 0x20000 /* núcleo 1 */, nullptr);
        if (th_ >= 0 && sceKernelStartThread(th_, 0, nullptr) < 0) th_ = -1;
        LOGI("generador de pisos: %s", th_ >= 0 ? "hilo en el núcleo 1" : "síncrono (falló el hilo)");
    }
    void request(uint32_t seed, unsigned floor) {
        if (th_ < 0 || (seed == wantSeed_ && floor == wantFloor_)) return;
        wantSeed_ = seed; wantFloor_ = floor; pending_ = 1;
        __sync_synchronize();
        sceKernelSignalSema(sema_, 1);
    }
    // Deja en out el piso (seed, floor). Si el hilo ya lo tiene, solo intercambia; si lo está haciendo, espera; si no
    // se pidió (o falló el hilo), lo genera aquí. Devuelve los intentos descartados; waitedMs = tiempo bloqueado.
    int take(uint32_t seed, unsigned floor, Level& out, float& waitedMs, bool& ahead) {
        uint64_t t0 = logNowUs();
        while (th_ >= 0) {
            __sync_synchronize();
            if (state_ == 2 && builtSeed_ == seed && builtFloor_ == floor) {
                std::swap(out, lv_);
                int tries = tries_;
                state_ = 0; wantFloor_ = 0;
                __sync_synchronize();
                waitedMs = (logNowUs() - t0) / 1e3f; ahead = true;
                return tries;
            }
            if (state_ != 1 && !pending_) break;   // nadie lo está haciendo
            sceKernelDelayThread(500);
        }
        int tries = buildFloor(out, seed, floor);
        waitedMs = (logNowUs() - t0) / 1e3f; ahead = false;
        return tries;
    }
private:
    static FloorMaker* self_;
    static int thread(SceSize, void*) {
        FloorMaker& m = *self_;
        while (sceKernelWaitSema(m.sema_, 1, nullptr) >= 0) {
            m.state_ = 1;
            __sync_synchronize();
            m.pending_ = 0;
            uint32_t seed = m.wantSeed_; unsigned floor = m.wantFloor_;
            uint64_t t0 = logNowUs();
            m.tries_ = buildFloor(m.lv_, seed, floor);
            m.builtSeed_ = seed; m.builtFloor_ = floor;
            __sync_synchronize();
            m.state_ = 2;
            LOGP("piso %u preparado de antemano en el núcleo 1: %.1f ms, %u reparaciones, %d descartados", floor,
                 (logNowUs() - t0) / 1e3, m.lv_.repairs, m.tries_);
        }
        return sceKernelExitDeleteThread(0);
    }
    SceUID sema_ = -1, th_ = -1;
    volatile int state_ = 0, pending_ = 0;   // state_: 0 libre, 1 generando, 2 listo
    volatile uint32_t wantSeed_ = 0, builtSeed_ = 0;
    volatile unsigned wantFloor_ = 0, builtFloor_ = 0;
    int tries_ = 0;
    Level lv_;
};
FloorMaker* FloorMaker::self_ = nullptr;
static FloorMaker g_floorMaker;

// ---------------- enemigos ----------------
// Comportamientos propios y sencillos (provisional): la rata corre y se da la vuelta en paredes y bordes, el limo
// salta hacia el jugador, el murciélago duerme colgado y vuela hacia el jugador al acercarse, el goblin patrulla,
// persigue al jugador si lo ve a su altura y lo pincha con «goblin-stab» de attacks.json.
// Rata, limo y murciélago: vida, caja y daño del original (docs/VALORES_ORIGINALES.md). Goblin: provisional, sin medir.
// Acechador, bombardero y mimo: todo provisional (vida, daño, tiempos y comportamiento propios).
static const MonsterDef kMonsters[NumKinds] = {
    {"rata", 5, 5, 5, 0, 0, 1.1f, nullptr, false, nullptr, 6},          // fauna: no hace daño
    {"limo", 9, 5, 7, 3, 5, 1.2f, nullptr, false, "slime", 6},
    {"murciélago", 5, 4.5f, 10, 4, 9, 0.8f, nullptr, false, "bat", 4},   // daño MEDIDO 4–7 (5 golpes, 19-12-2026); el 1–6 + 3
    {"goblin", 10, 5, 13, 0, 0, 0.9f, "goblin-stab", true, "goblin", 4},  // solo daña con su ataque
    {"acechador", 6, 6, 6, 3, 6, 0, nullptr, true, "lurker", 2},          // escondido en el suelo; muerde hacia arriba
    {"bombardero", 3, 5, 8, 4, 8, 0, nullptr, true, "divebomber", 2},     // cuelga del techo, cae y explota
    {"mimo", 20, 7, 12, 4, 8, 1.4f, nullptr, true, nullptr, 1},           // cofre que despierta y salta
    {"tendero", 60, 5, 14, 3, 6, 1.6f, nullptr, true, nullptr, 0},        // solo enfadado (robo o golpe): persigue y dispara
    // Jefes del acto 1 (peso 0: no salen al repartir). Todo provisional: vida, daño y comportamiento propios, sin medir.
    {"rey goblin", 80, 6, 15, 3, 5, 1.0f, nullptr, true, "goblin_king", 0},   // salta y pisa, carga con el hacha, llama goblins
    {"dragón", 90, 10, 22, 3, 5, 1.4f, nullptr, true, "dragon", 0},           // duerme; vuela, escupe fuego y se lanza en picado
    {"gusano", 110, 9, 18, 6, 10, 1.7f, nullptr, true, "worm", 0},            // atraviesa la roca, escupe ácido y embiste
};
static const char* const kFolder[NumKinds] = {"gfx/monster/rat/", "gfx/monster/slime/", "gfx/monster/bat/",
    "gfx/monster/goblin/", "gfx/monster/lurker/", "gfx/monster/divebomber/", "gfx/monster/mimic/",
    "gfx/monster/shopkeeper/", "gfx/monster/goblin_king/", "gfx/monster/baby_dragon/", "gfx/monster/worm/"};

// Píxeles de todas las variantes de los monstruos de la tabla, preparados en el núcleo 1 (hilo de carga): al empezar un
// piso solo queda subirlos a la GPU. Clave: nombre del archivo + variante.
struct VariantPixels { int w = 0, h = 0; std::vector<uint8_t> rgba; };
static std::map<std::pair<std::string, int>, VariantPixels> g_variantPx;
static void prebuildVariants() {
    uint64_t t0 = logNowUs();
    unsigned n = 0;
    for (int k = 0; k < FirstBoss; k++) {   // los jefes salen con sus colores normales (por ahora)
        const game::PaletteGroup* g = kMonsters[k].palGroup ? game::palettes().group(kMonsters[k].palGroup) : nullptr;
        if (!g) continue;
        for (auto& t : assetList()) {
            if (strncmp(t.second, kFolder[k], strlen(kFolder[k])) != 0) continue;
            for (int v = 1; v < (int)g->colors.size(); v++) {
                VariantPixels vp;
                if (game::Palettes::recolorPixels(t.second, *g, v, vp.w, vp.h, vp.rgba)) { g_variantPx[{t.second, v}] = std::move(vp); n++; }
            }
        }
    }
    LOGP("variantes de color preparadas en el núcleo 1: %u texturas en %.0f ms", n, (logNowUs() - t0) / 1e3);
}

// Variante de color al azar (provisional: el reparto del original no está medido): campeón 5 %, otra variante 25 %.
static int pickVariant(const game::PaletteGroup* g, uint32_t& seed) {
    if (!g || g->names.size() < 2) return 0;
    int champ = g->find("champion");
    unsigned r = rnd(seed) % 100;
    if (r < 5) return champ > 0 ? champ : 0;
    std::vector<int> other;
    for (int i = 1; i < (int)g->names.size(); i++) if (i != champ) other.push_back(i);
    if (r < 30 && !other.empty()) return other[rnd(seed) % other.size()];
    return 0;
}
const MonsterDef& monsterDef(EnemyKind k) { return kMonsters[k]; }

// Un monstruo con la ficha de su tipo; los pies en p.
static Enemy makeEnemy(EnemyKind k, sf::Vector2f p) {
    const MonsterDef& md = kMonsters[k];
    Enemy e; e.kind = k; e.b.pos = p;
    e.hp = e.maxHp = md.hp; e.b.hw = md.hw; e.b.hh = md.hh; e.minDmg = md.minDmg; e.maxDmg = md.maxDmg;
    // Goblin del piso 1, MEDIDO en el original (hito 4, 19-12-2026): 7 golpes al Caballero sin armadura hicieron 5–9
    // (5, 6, 6, 7, 8, 9, 5). Con el guion (0–1) queda 5 + 0..1 + 0..3 = 5–9. Antes 1–2.
    e.atkBonus = k == Goblin ? 5 : 0; e.atkRand = k == Goblin ? 3 : 0;
    return e;
}

void Game::spawnEnemies(uint32_t seed) {
    enemies_.clear();
    for (auto& n : spawned) n = 0;
    auto cells = level_.floorCells();
    int n = std::min<int>(48, cells.size() / 30);
    for (int i = 0; i < n * 4 && (int)enemies_.size() < n; i++) {
        sf::Vector2i c = cells[rnd(seed) % cells.size()];
        sf::Vector2f p(c.x * TILE + 8.f, (c.y + 1) * TILE - 0.01f);
        sf::Vector2f d = p - level_.spawn();
        if (d.x * d.x + d.y * d.y < 160 * 160) continue;
        int totalW = 0;
        for (auto& m : kMonsters) totalW += m.weight;
        int w = (int)(rnd(seed) % (unsigned)totalW), k = 0;
        while (w >= kMonsters[k].weight) w -= kMonsters[k++].weight;
        Enemy e = makeEnemy((EnemyKind)k, p);
        const MonsterDef& md = monsterDef(e.kind);
        e.dir = rnd(seed) & 1 ? 1 : -1;
        if (e.kind == Slime) e.t = frand(seed) * 60;
        if (e.kind == Bat || e.kind == DiveBomber) {
            // colgar del techo más cercano encima
            int y = c.y;
            while (y > 0 && !level_.solid(c.x, y - 1)) y--;
            e.b.pos.y = y * TILE + (e.kind == Bat ? 9.f : 15.f);
        }
        if (md.palGroup) e.pal = pickVariant(game::palettes().group(md.palGroup), seed);
        spawned[e.kind]++;
        enemies_.push_back(e);
    }
}

// Copias recoloreadas de las texturas de los monstruos que salen con variante (palettes.json), una vez por
// (textura, variante); se guardan para los pisos siguientes.
void Game::prepareVariants() {
    uint64_t t0 = logNowUs();
    variants = 0;
    unsigned made = 0;
    auto list = assetList();
    for (auto& e : enemies_) {
        if (!e.pal) continue;
        variants++;
        const game::PaletteGroup* g = game::palettes().group(monsterDef(e.kind).palGroup);
        if (!g) { e.pal = 0; continue; }
        for (auto& t : list) {
            if (strncmp(t.second, kFolder[e.kind], strlen(kFolder[e.kind])) != 0) continue;
            auto key = std::make_pair((const sf::Texture*)t.first, e.pal);
            if (recolor_.count(key)) continue;
            std::unique_ptr<sf::Texture> nt(new sf::Texture());
            auto px = g_variantPx.find({t.second, e.pal});
            bool ok;
            if (px != g_variantPx.end()) {   // ya preparada en el núcleo 1: solo subirla
                ok = nt->create(px->second.w, px->second.h);
                if (ok) nt->update(px->second.rgba.data());
            } else ok = game::Palettes::recolor(t.second, *g, e.pal, *nt);
            if (ok) { recolor_[key] = std::move(nt); made++; } else recolor_[key] = nullptr;
        }
    }
    recolored += made;
    if (made) { recolorMs += (logNowUs() - t0) / 1e3f; LOGI("variantes de color: %u texturas recoloreadas en %.1f ms", made, (logNowUs() - t0) / 1e3); }
}

const sf::Texture& Game::tex(const sf::Texture& base, int pal) const {
    if (!pal) return base;
    auto it = recolor_.find(std::make_pair(&base, pal));
    return it != recolor_.end() && it->second ? *it->second : base;
}

// Acechador, bombardero y mimo: comportamientos propios (provisional), por fases (state).
void Game::stepSpecial(Enemy& e, sf::Vector2f d, const sf::FloatRect& pb, float f) {
    const MonsterDef& md = monsterDef(e.kind);
    auto dmg = [&]() { return md.minDmg + (int)(rnd(dmgRng_) % (unsigned)(md.maxDmg - md.minDmg + 1)); };
    auto hit = [&]() { if (player_.hurtT <= 0) specialHits++; hurtPlayer(dmg(), e.b.pos.x); };
    e.stateT += f;
    switch (e.kind) {
    case Lurker: {   // 0 escondido, 1 aviso, 2 muerde, 3 se retrae, 4 espera
        e.b.vel = {0, 0};
        if (e.state == 0 || e.state == 4) {
            if (e.state == 4 && e.stateT >= 60) { e.state = 0; e.stateT = 0; }
            if (e.state == 0 && fabsf(d.x) < 12 && d.y <= 2 && d.y > -24) { e.state = 1; e.stateT = 0; }
        } else if (e.state == 1 && e.stateT >= 10) {
            e.state = 2; e.stateT = 0; e.atkDone = false; lurk_.play(); lurkerBites++;
        } else if (e.state == 2) {
            if (!e.atkDone && pb.intersects(sf::FloatRect(e.b.pos.x - 8, e.b.pos.y - 18, 16, 18))) { e.atkDone = true; hit(); }
            if (e.stateT >= 24) { e.state = 3; e.stateT = 0; }
        } else if (e.state == 3 && e.stateT >= 28) { e.state = 4; e.stateT = 0; }
        break;
    }
    case DiveBomber: {   // 0 colgado, 1 cae, 2 explota
        if (e.state == 0) {
            e.b.vel = {0, 0};
            if (fabsf(d.x) < 14 && d.y > 0 && d.y < 140) { e.state = 1; e.stateT = 0; }
        } else if (e.state == 1) {
            e.b.vel.x = 0; e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
            e.b.move(level_, f);
            if (e.b.onGround || pb.intersects(e.b.box())) { e.state = 2; e.stateT = 0; e.atkDone = false; boom_.play(); bomberBlasts++; }
        } else {
            e.b.vel = {0, 0};
            sf::Vector2f c = e.b.pos - sf::Vector2f(0, 6), pc = player_.b.pos - sf::Vector2f(0, 6);
            if (!e.atkDone && e.stateT >= 12) {
                e.atkDone = true;
                float dx = pc.x - c.x, dy = pc.y - c.y;
                if (dx * dx + dy * dy < 26 * 26) hit();
            }
            if (e.stateT >= 28) e.deadT = 1000;   // se acabó la explosión: no queda cuerpo
        }
        break;
    }
    case Mimic: {   // 0 cofre, 1 se transforma, 2 activo
        if (e.state == 0) {
            e.b.vel.x = 0;
            if (d.x * d.x + d.y * d.y < 30 * 30 || e.hurtT > 0) { e.state = 1; e.stateT = 0; mimicS_.play(); mimicWakes++; }
        } else if (e.state == 1) {
            e.b.vel.x = 0;
            if (e.stateT >= 35) { e.state = 2; e.stateT = 0; e.t = 30; }
        } else if (e.b.onGround) {
            e.b.vel.x *= 0.7f; e.t += f;
            if (e.t > 45 && e.hurtT <= 0) { e.t = 0; e.dir = d.x < 0 ? -1 : 1; e.b.vel = sf::Vector2f(md.speed * e.dir, -2.8f); }
        }
        e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
        e.b.move(level_, f);
        break;
    }
    default: break;
    }
}

unsigned Game::enemiesAlive() const {
    unsigned n = 0;
    for (auto& e : enemies_) n += e.deadT < 0;
    return n;
}

void Game::hurtPlayer(int dmg, float fromX) {
    if (player_.hurtT > 0 || state_ != Playing) return;
    // defensa del equipo (provisional): daño × 10 / (10 + defensa), al menos 1
    dmgRaw += dmg;
    if (player_.defense > 0) dmg = std::max(1, (dmg * 10 + 5) / (10 + player_.defense));
    dmgTaken += dmg;
    player_.hp -= dmg; player_.hurtT = 60; hitsTaken++;
    player_.b.vel = sf::Vector2f(player_.b.pos.x < fromX ? -2.f : 2.f, -2.f);
    hurt_.play();
    if (player_.hp <= 0) {
        deaths++; state_ = Dead; deadT_ = 0;
        uint32_t s = seed_; restartSeed_ = fixedSeed ? fixedSeed : rnd(s) | 1;
        g_floorMaker.request(restartSeed_, 1);   // el piso 1 de la nueva partida, durante la pantalla de muerte
        LOGI("partida: muerte en el piso %u (golpes %u, bajas %u)", floor_, hitsTaken, kills);
    }
}

void Game::stepEnemies(float f) {
    const sf::FloatRect pb = player_.b.box();
    for (auto& e : enemies_) {
        bool boss = e.kind >= FirstBoss && e.awake;   // un jefe despierto sigue activo aunque se aleje
        if (!boss && (fabsf(e.b.pos.x - player_.b.pos.x) > 400 || fabsf(e.b.pos.y - player_.b.pos.y) > 260)) continue;  // fuera de la zona activa
        if (e.hurtT > 0) e.hurtT -= f;
        e.anim += f;
        if (e.deadT >= 0) {
            e.deadT += f;
            if (e.kind == Worm) continue;   // el gusano se queda donde muere
            if (e.kind != Bat || e.b.onGround) e.b.vel.x *= 0.8f;
            e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f); e.b.move(level_, f);
            continue;
        }
        if (stepStatus(e, f)) continue;   // congelado: no actúa ni hace daño
        if (e.deadT >= 0) continue;       // lo ha matado el fuego o el veneno
        sf::Vector2f d = player_.b.pos - e.b.pos;
        float dist2 = d.x * d.x + d.y * d.y;
        switch (e.kind) {
        case Rat: {
            if (e.hurtT <= 0) {
                e.b.vel.x = 1.1f * e.dir;   // Rat moveSpeed 1,1
                int ahead = (int)floorf((e.b.pos.x + e.dir * (e.b.hw + 1)) / TILE), ty = (int)floorf((e.b.pos.y + 1) / TILE);
                if (e.b.hitWall || (e.b.onGround && !level_.solid(ahead, ty) && !level_.platform(ahead, ty))) e.dir = -e.dir;
            }
            e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
            e.b.move(level_, f);
            if (e.b.hitWall) e.dir = -e.dir;
            break;
        }
        case Slime: {
            e.t += f;
            if (e.b.onGround) {
                e.b.vel.x *= 0.7f;
                if (e.t > 70 && dist2 < 160 * 160 && e.hurtT <= 0) {
                    e.t = 0; e.dir = d.x < 0 ? -1 : 1;
                    e.b.vel = sf::Vector2f(1.2f * e.dir, -2.6f);
                }
            }
            e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
            e.b.move(level_, f);
            break;
        }
        case Bat: {
            if (!e.awake && dist2 < 90 * 90) { e.awake = true; batHurt_.play(); }
            if (e.awake && e.hurtT <= 0) {
                float l = sqrtf(dist2) + 0.001f;
                e.b.vel += sf::Vector2f(d.x / l, (d.y - 8) / l) * (0.06f * f);
                float sp = sqrtf(e.b.vel.x * e.b.vel.x + e.b.vel.y * e.b.vel.y);
                if (sp > 0.8f) e.b.vel *= 0.8f / sp;   // Bat moveSpeed 0,4–0,8
                e.dir = d.x < 0 ? -1 : 1;
            } else if (!e.awake) e.b.vel = {0, 0};
            e.b.move(level_, f);
            break;
        }
        case Goblin: {
            // provisional (propio): ve al jugador si está cerca y a su altura; lo persigue y le pincha al tenerlo delante.
            // El golpe se comprueba en resolveStrikes, como el del jugador.
            const MonsterDef& md = monsterDef(e.kind);
            bool sees = fabsf(d.x) < 150 && fabsf(d.y) < 28;
            if (sees && !e.awake) e.awake = true;
            if (e.atkCool > 0) e.atkCool -= f;
            if (e.atk.running()) {
                e.atk.step(f);
                e.b.vel.x *= 0.6f;
            } else if (e.hurtT <= 0) {
                if (e.awake && (sees || e.summoned)) {
                    e.dir = d.x < 0 ? -1 : 1;
                    if (fabsf(d.x) < 22 && fabsf(d.y) < 28 && e.atkCool <= 0 && e.b.onGround) {
                        const game::AttackScript* sc = game::gameData().attack(md.attack);
                        if (sc) { e.atk.start(sc, nullptr, e.dir < 0); e.atkCool = showHitboxes ? 0 : 50; monsterSwings++; }
                        e.b.vel.x = 0;
                    } else e.b.vel.x = fabsf(d.x) < 14 ? 0 : md.speed * e.dir;
                } else {
                    e.b.vel.x = 0.5f * md.speed * e.dir;   // patrulla
                    int ahead = (int)floorf((e.b.pos.x + e.dir * (e.b.hw + 1)) / TILE), ty = (int)floorf((e.b.pos.y + 1) / TILE);
                    if (e.b.onGround && !level_.solid(ahead, ty) && !level_.platform(ahead, ty)) e.dir = -e.dir;
                }
                if (e.b.hitWall && e.b.onGround) {
                    if (e.awake && (sees || e.summoned)) e.b.vel.y = -3.2f; else e.dir = -e.dir;   // salta el escalón o se da la vuelta
                }
            }
            e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
            e.b.move(level_, f);
            break;
        }
        case Lurker: case DiveBomber: case Mimic: stepSpecial(e, d, pb, f); if (e.deadT >= 0) continue; break;
        case ShopKeeper: stepKeeper(e, d, f); break;
        case GoblinKing: case Dragon: case Worm: stepBoss(e, d, pb, f); break;
        default: break;
        }
        // contacto con el jugador (también un golpe entre bandos, sin forma: la caja del cuerpo)
        bool contact = e.kind != Lurker && e.kind != DiveBomber && !(e.kind == Mimic && e.state < 2)
                    && !(e.kind == GoblinKing && e.state == 5) && !(e.kind == Dragon && (e.state == 0 || e.state == 3))
                    && !(e.kind == Worm && (e.state == 0 || e.state == 4));
        if (contact && e.deadT < 0 && e.hurtT <= 0 && e.maxDmg > 0 && pb.intersects(e.b.box()))
            strike(e, player_, e.minDmg + (int)(rnd(dmgRng_) % (unsigned)(e.maxDmg - e.minDmg + 1)), 0);
    }
    // invocados por el rey goblin: se añaden al final del frame (no mover el vector mientras se recorre)
    for (auto& g : pendingSpawn_) { enemies_.push_back(g); spawned[g.kind]++; }
    pendingSpawn_.clear();
    stepShots(f);
    resolveStrikes();
    for (auto& e : enemies_)
        if (e.kind >= FirstBoss && e.awake && e.deadT < 0) { bossHpLeft = e.hp; bossFightS += f / 60.f; }
}

// La lista de entidades: jugador, monstruos y proyectiles. Cada golpe activo (attacks.json) se prueba contra todos los
// del otro bando, polígono contra caja; cada golpe toca una sola vez a cada objetivo.
void Game::resolveStrikes() {
    actors_.clear();
    actors_.push_back(&player_);
    for (auto& e : enemies_) actors_.push_back(&e);
    for (auto& s : shots_) actors_.push_back(&s);
    actorsMax = std::max(actorsMax, (unsigned)actors_.size());
    for (Actor* a : actors_) {
        if (!a->atk.hitting()) continue;
        if (a->what == 1 && ((Enemy*)a)->deadT >= 0) continue;
        if (a->struckSerial != a->atk.serial()) { a->struck.clear(); a->struckSerial = a->atk.serial(); }
        a->atk.hitPolys(a->b.pos, mPolys_, mShapes_);
        if (a->what == 0 && shopOn_ && !keeperAngry_) {
            sf::FloatRect kb(keeper_.x - 5, keeper_.y - 14, 10, 14);
            for (auto& poly : mPolys_) if (game::polyHitsBox(poly, kb)) { angerKeeper("golpe"); break; }
        }
        for (Actor* t : actors_) {
            if (t == a || t->team == a->team || !hittable(*t)) continue;
            if (std::find(a->struck.begin(), a->struck.end(), t) != a->struck.end()) continue;
            for (size_t k = 0; k < mPolys_.size(); k++) {
                if (!game::polyHitsBox(mPolys_[k], t->b.box())) continue;
                const game::HitShape* h = mShapes_[k];
                int dmg = a->atkBonus + h->dmgMin + (int)(rnd(dmgRng_) % (unsigned)(h->dmgMax - h->dmgMin + 1));
                if (a->atkRand > 0) dmg += (int)(rnd(dmgRng_) % (unsigned)(a->atkRand + 1));
                // Daño cuerpo a cuerpo propio del jugador (STR·0,5 + DEX·0,25 + 1; Caballero 3) sumado al del arma: MEDIDO en
                // el original (19-12-2026), la espada de cobre (2–5) dio golpes de 5 y 7 → 5–8. Solo armas de cuerpo a cuerpo.
                if (a->what == 0 && player_.weapon &&
                    !(player_.weapon->type & (game::W_BOW | game::W_XBOW | game::W_WAND | game::W_ROD))) dmg += player_.meleeDamage;
                a->struck.push_back(t);
                if (a->team == TeamMonster && t->what == 0 && player_.hurtT <= 0) {
                    monsterHits++; monsterDmgMin = std::min(monsterDmgMin, (unsigned)dmg); monsterDmgMax = std::max(monsterDmgMax, (unsigned)dmg);
                }
                strike(*a, *t, dmg, h->knockback);
                break;
            }
        }
    }
}

bool Game::hittable(const Actor& t) const {
    if (t.what == 0) return state_ == Playing && player_.hp > 0;
    if (t.what != 1) return false;   // los proyectiles no se golpean (por ahora)
    const Enemy& e = (const Enemy&)t;
    if (e.deadT >= 0) return false;
    if (e.kind == Lurker && (e.state == 0 || e.state == 4)) return false;   // escondido en el suelo
    if (e.kind == Worm && e.state == 0) return false;                       // bajo tierra
    return true;
}

// Un golpe de un bando a otro, venga de un guion de ataque, de un cuerpo o de un proyectil.
void Game::strike(Actor& from, Actor& to, int dmg, float knockback) {
    if (to.what == 0 && player_.hurtT > 0) return;   // invulnerable tras un golpe: no cuenta
    if (from.team == TeamPlayer) strikesByPlayer++; else strikesByMonsters++;
    if (to.what == 0) {
        if (player_.hurtT <= 0 && from.what == 1 && ((Enemy&)from).kind >= FirstBoss) bossHits++;
        if (player_.hurtT <= 0 && from.what == 2) shotHits++;
        hurtPlayer(dmg, from.b.pos.x);
    } else if (to.what == 1) hurtEnemy((Enemy&)to, dmg, to.b.pos.x < from.b.pos.x ? -1.f : 1.f, knockback, from.team == TeamPlayer);
}

void Game::hurtEnemy(Enemy& e, int dmg, float kbDir, float knockback, bool byPlayer) {
    e.hp -= dmg; e.hurtT = 18; hitE_.play();
    if (byPlayer) {
        lastHitDamage = dmg;
        hitsDealt++; damageDealt += dmg; dmgMinSeen = std::min(dmgMinSeen, (unsigned)dmg); dmgMaxSeen = std::max(dmgMaxSeen, (unsigned)dmg);
    }
    float kb = 2.2f * std::max(0.5f, knockback);   // escala del empuje: provisional
    sf::Vector2f oldVel = e.b.vel;
    e.b.vel = sf::Vector2f(kbDir * kb, e.kind == Bat ? -0.5f : -1.6f);
    if (e.kind == Lurker || (e.kind == DiveBomber && e.state == 0)) e.b.vel = {0, 0};   // no se mueven al golpearlos
    if (e.kind >= FirstBoss) {
        // los jefes apenas se mueven al golpearlos y no se les interrumpe (provisional)
        e.b.vel = e.kind == GoblinKing ? sf::Vector2f(oldVel.x + kbDir * 0.6f, oldVel.y) : oldVel;
    } else e.atk.stop();   // el golpe interrumpe su ataque
    if (e.kind == Goblin) gobHurt_.play();
    e.awake = true;
    if (e.hp <= 0) {
        e.deadT = 0; kills++;
        // botín (provisional): la mitad de los monstruos sueltan 1–4 de oro; el mimo, además, un objeto; los jefes,
        // 30 de oro y un arma
        if (e.kind >= FirstBoss) {
            dropGold(e.b.pos, 30);
            Item it; randomItem(it, 1); dropItem(it, e.b.pos - sf::Vector2f(0, 8), 0.6f);
        } else if (e.kind == ShopKeeper) {
            dropGold(e.b.pos, 50); keeperKilled++;   // provisional (ShopKeeper::goldDropMin/Max sin medir)
            LOGI("tendero: muerto en el piso %u", floor_);
        } else if (!e.summoned && rnd(lootRng_) % 2) dropGold(e.b.pos, 1 + rnd(lootRng_) % 4);
        if (e.kind == Mimic) { Item it; randomItem(it, 0); dropItem(it, e.b.pos - sf::Vector2f(0, 8), -0.6f); }
        if (e.kind == Slime) die_.play(); else if (e.kind == Bat) batHurt_.play();
        if (e.kind >= FirstBoss) {
            bossesKilled++; bossHpLeft = 0;
            if (e.kind == Worm) wDeath_.play(); else if (e.kind == GoblinKing) kRoar_.play();
            LOGI("jefe: %s derrotado en el piso %u tras %.0f s de combate", monsterDef(e.kind).name, floor_, bossFightS);
        }
    }
}

// L/R: recorre las armas de attacks.json que puede llevar el jugador (sin las de lanzar ni las de monstruos).
void Game::cycleWeapon(int dir) {
    const auto& ws = game::gameData().weapons();
    if (ws.empty()) return;
    int n = (int)ws.size(), i = 0;
    for (int k = 0; k < n; k++) if (&ws[k] == player_.weapon) i = k;
    for (int step = 0; step < n; step++) {
        i = (i + dir + n) % n;
        const std::string& nm = ws[i].name;
        if (nm.compare(0, 11, "projectile-") == 0 || nm == "bow-shadow-knight" || nm == "bone-melee") continue;
        if (!(ws[i].type & (game::W_WAND | game::W_ROD)) && !game::gameData().scriptFor(ws[i])) continue;
        player_.setWeapon(&ws[i]); weaponSwaps++;
        LOGI("arma: %s (tipo %d%s)", nm.c_str(), ws[i].type, ws[i].heavy ? ", pesada" : "");
        return;
    }
}

bool Game::bossAlive() const {
    for (auto& e : enemies_) if (e.kind >= FirstBoss && e.deadT < 0) return true;
    return false;
}

// Proyectiles: vuelan en línea recta (el ácido cae un poco), se deshacen contra la roca y golpean al jugador al tocarlo.
void Game::fire(int kind, sf::Vector2f from, sf::Vector2f vel, int minDmg, int maxDmg, Team team, float kb) {
    Shot s; s.kind = kind; s.b.pos = from; s.b.vel = vel; s.b.hw = kind == ShotDragonFire ? 3.f : 4.f; s.b.hh = kind == ShotDragonFire ? 6.f : 8.f;
    if (kind == ShotArrow) { s.b.hw = 4; s.b.hh = 4; }
    s.minDmg = minDmg; s.maxDmg = std::max(minDmg, maxDmg); s.team = team; s.kb = kb;
    shots_.push_back(s);
    if (team == TeamPlayer) playerShots++; else shotsFired++;
}

void Game::stepShots(float f) {
    const sf::FloatRect pb = player_.b.box();
    for (auto& s : shots_) {
        s.life += f; s.anim += f;
        if (s.kind == ShotAcid) s.b.vel.y = std::min(MAXFALL, s.b.vel.y + 0.04f * f);   // el ácido cae (provisional)
        if (s.kind == ShotArrow) s.b.vel.y = std::min(MAXFALL, s.b.vel.y + 0.03f * f);  // la flecha también, menos
        s.b.pos += s.b.vel * f;
        int tx = (int)floorf(s.b.pos.x / TILE), ty = (int)floorf((s.b.pos.y - s.b.hh / 2) / TILE);
        if (s.kind == ShotDig && level_.solid(tx, ty) && s.left > 0 && level_.dig(tx, ty)) {   // cava y sigue
            tilesDug++; if (--s.left == 0) s.gone = true;
            continue;
        }
        if (level_.solid(tx, ty) || s.life > 300) { s.gone = true; if (s.kind == ShotAcid) wAcid_.play(); continue; }
        int dmg = s.minDmg + (int)(rnd(dmgRng_) % (unsigned)(s.maxDmg - s.minDmg + 1));
        if (s.team == TeamMonster) {
            if (pb.intersects(s.b.box())) {
                strike(s, player_, dmg, 0);
                s.gone = true;
                if (s.kind == ShotAcid) wAcid_.play();
            }
        } else {
            if (shopOn_ && !keeperAngry_ && sf::FloatRect(keeper_.x - 5, keeper_.y - 14, 10, 14).intersects(s.b.box())) {
                angerKeeper("disparo"); s.gone = true; continue;
            }
            // del jugador: contra los monstruos que se pueden golpear
            for (auto& e : enemies_) {
                if (!hittable(e) || !e.b.box().intersects(s.b.box())) continue;
                strike(s, e, dmg, s.kb); playerShotHits++;
                shotEffect(s, e, dmg);
                s.gone = true;
                break;
            }
        }
    }
    shots_.erase(std::remove_if(shots_.begin(), shots_.end(), [](const Shot& s) { return s.gone; }), shots_.end());
}

// Un jefe del acto 1 en un suelo libre cerca de `near` (con sitio para su cuerpo). Lejos del jugador salvo en jefe-*.cfg.
void Game::spawnBoss(EnemyKind k, sf::Vector2f near) {
    const MonsterDef& md = monsterDef(k);
    int needUp = (int)ceilf(md.hh * 2 / TILE) + 1;   // teselas libres encima (el dragón y el gusano, de sobra)
    float best = 1e9f; sf::Vector2f at = near;
    for (auto c : level_.floorCells()) {
        bool room = true;
        for (int y = 0; y < needUp && room; y++)
            for (int x = -1; x <= 1 && room; x++) room = !level_.solid(c.x + x, c.y - y);
        if (!room) continue;
        sf::Vector2f p(c.x * TILE + 8.f, (c.y + 1) * TILE - 0.01f);
        sf::Vector2f ds = p - level_.spawn();
        if (!testBoss && ds.x * ds.x + ds.y * ds.y < 160 * 160) continue;
        sf::Vector2f dn = p - near;
        float dd = dn.x * dn.x + dn.y * dn.y;
        if (dd < best) { best = dd; at = p; }
    }
    Enemy e = makeEnemy(k, at);
    e.dir = at.x < level_.spawn().x ? 1 : -1;
    enemies_.push_back(e); spawned[k]++;
    LOGI("jefe: %s en x %.0f y %.0f (piso %u, vida %d) [provisional: dónde sale y su comportamiento son propios]",
         md.name, at.x, at.y, floor_, md.hp);
}

// Jefes del acto 1: comportamientos propios por fases (state), provisional. Los nombres de las acciones vienen del PDB
// (BossGoblinKing::GoblinKingActionType, BossDragon::DragonActionType, BossWorm::Behavior); los tiempos, las
// velocidades y el daño son míos, a comparar con el original en el PC.
void Game::stepBoss(Enemy& e, sf::Vector2f d, const sf::FloatRect& pb, float f) {
    auto dmgR = [&](int a, int b) { return a + (int)(rnd(dmgRng_) % (unsigned)(b - a + 1)); };
    auto go = [&](int st) { e.state = st; e.stateT = 0; e.atkDone = false; bossActions++; };
    float dist2 = d.x * d.x + d.y * d.y;
    e.stateT += f;
    auto wake = [&]() { if (!e.awake || e.state == 0) { e.awake = true; bossesMet++; bossFightS = 0; LOGI("jefe: %s despierta", monsterDef(e.kind).name); } };
    switch (e.kind) {
    case GoblinKing: {
        // 0 espera, 10 ruge, 1 anda hacia el jugador, 2 se prepara para saltar, 3 salta y pisa, 4 levanta el hacha,
        // 5 carga, 6 llama goblins, 7 aturdido contra la pared
        const float SPEED = monsterDef(e.kind).speed;
        switch (e.state) {
        case 0:
            e.b.vel.x = 0;
            if ((dist2 < 130 * 130 && fabsf(d.y) < 60) || e.hurtT > 0) { wake(); go(10); kRoar_.play(); }
            break;
        case 10: e.b.vel.x = 0; if (e.stateT >= 50) go(1); break;
        case 1: {
            e.dir = d.x < 0 ? -1 : 1;
            e.b.vel.x = fabsf(d.x) < 10 ? 0 : SPEED * e.dir;
            if (e.b.hitWall && e.b.onGround) e.b.vel.y = -3.4f;
            if (e.stateT >= 50 + (e.anim - floorf(e.anim / 40) * 40) && e.b.onGround) {
                unsigned r = rnd(dmgRng_) % 100;
                unsigned minions = 0;
                for (auto& o : enemies_) minions += o.summoned && o.deadT < 0;
                bool nearP = fabsf(d.x) < 64;
                if (r < 20 && minions < 3) go(6);
                else if (nearP ? r < 65 : r < 50) { go(2); }
                else { go(4); kAxe_.play(); }
            }
            break;
        }
        case 2: e.b.vel.x = 0; e.dir = d.x < 0 ? -1 : 1; if (e.stateT >= 18) { go(3); e.b.vel = sf::Vector2f(e.dir * 1.8f, -3.9f); e.b.onGround = false; kLeap_.play(); } break;
        case 3:
            if (e.b.onGround && e.stateT > 5) {
                kStomp_.play();
                // pisotón: daña al jugador si está en el suelo cerca
                if (player_.b.onGround && fabsf(d.x) < 44 && fabsf(d.y) < 20) strike(e, player_, dmgR(6, 10), 0);
                go(1);
            }
            break;
        case 4: e.b.vel.x = 0; e.dir = d.x < 0 ? -1 : 1; if (e.stateT >= 30) { go(5); kDash_.play(); } break;
        case 5: {
            e.b.vel.x = 3.0f * e.dir;
            sf::FloatRect hb = e.b.box(); hb.left -= 4; hb.width += 8;
            if (!e.atkDone && pb.intersects(hb)) { e.atkDone = true; strike(e, player_, dmgR(8, 12), 0); }
            if (e.b.hitWall) { go(7); e.b.vel.x = -e.dir * 1.2f; kStomp_.play(); }
            else if (e.stateT >= 55) go(1);
            break;
        }
        case 6:
            e.b.vel.x = 0;
            if (e.stateT >= 20 && !e.atkDone) {
                e.atkDone = true; kRoar_.play();
                for (int side = -1; side <= 1; side += 2) {
                    sf::Vector2f p = e.b.pos + sf::Vector2f(side * 20.f, 0);
                    if (level_.solid((int)floorf(p.x / TILE), (int)floorf((p.y - 8) / TILE))) continue;
                    Enemy g = makeEnemy(Goblin, p); g.awake = true; g.summoned = true; g.dir = side;
                    g.b.vel = sf::Vector2f(side * 1.0f, -2.0f);
                    pendingSpawn_.push_back(g); summons++;
                }
            }
            if (e.stateT >= 50) go(1);
            break;
        case 7: e.b.vel.x *= 0.85f; if (e.stateT >= 40) go(1); break;
        }
        e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
        e.b.move(level_, f);
        break;
    }
    case Dragon: {
        // 0 duerme, 10 despierta y alza el vuelo, 1 vuela junto al jugador, 2 escupe fuego, 3 se lanza en picado,
        // 4 aturdido en el suelo
        auto toward = [&](sf::Vector2f target, float maxSp, float acc) {
            sf::Vector2f t = target - e.b.pos;
            float l = sqrtf(t.x * t.x + t.y * t.y) + 0.001f;
            e.b.vel += t / l * (acc * f);
            float sp = sqrtf(e.b.vel.x * e.b.vel.x + e.b.vel.y * e.b.vel.y);
            if (sp > maxSp) e.b.vel *= maxSp / sp;
        };
        switch (e.state) {
        case 0:
            e.b.vel.x = 0; e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
            e.t += f; if (e.t > 110) { e.t = 0; if (dist2 < 300 * 300) dSnore_.play(); }
            if (dist2 < 80 * 80 || e.hurtT > 0) { wake(); go(10); dFlap_.play(); }
            break;
        case 10: e.b.vel = sf::Vector2f(0, -1.0f); if (e.stateT >= 30) go(1); break;
        case 1: {
            e.dir = d.x < 0 ? -1 : 1;
            float side = e.b.pos.x < player_.b.pos.x ? -1.f : 1.f;
            toward(player_.b.pos + sf::Vector2f(side * 60, -56 + sinf(e.anim * 0.05f) * 8), 1.4f, 0.06f);
            e.t += f; if (e.t > 40) { e.t = 0; if (dist2 < 300 * 300) dFlap_.play(); }
            if (e.stateT >= 110) {
                bool below = d.y > 20 && d.y < 150 && fabsf(d.x) < 120;
                if (below && rnd(dmgRng_) % 100 < 45) { go(3); e.aim = player_.b.pos; dDive_.play(); }
                else go(2);
            }
            break;
        }
        case 2: {
            e.dir = d.x < 0 ? -1 : 1;
            e.b.vel *= powf(0.9f, f);
            int shotsDue = (e.stateT >= 20) + (e.stateT >= 35) + (e.stateT >= 50);
            if (shotsDue > (int)e.t2) {
                e.t2 = (float)shotsDue;
                sf::Vector2f mouth = e.b.pos + sf::Vector2f(e.dir * 12.f, -14.f);
                sf::Vector2f to = player_.b.pos - sf::Vector2f(0, 7) - mouth;
                float l = sqrtf(to.x * to.x + to.y * to.y) + 0.001f;
                fire(0, mouth, to / l * 2.2f, 5, 8); dFire_.play();
            }
            if (e.stateT >= 70) { e.t2 = 0; go(1); }
            break;
        }
        case 3: {
            if (e.stateT < 12) e.b.vel = sf::Vector2f(0, -0.6f);   // toma impulso
            else {
                sf::Vector2f t = e.aim - e.b.pos;
                float l = sqrtf(t.x * t.x + t.y * t.y) + 0.001f;
                e.b.vel = t / l * 3.4f;
                if (l < 4) e.b.vel.y = 3.4f;
            }
            e.dir = e.b.vel.x < 0 ? -1 : 1;
            if (!e.atkDone && pb.intersects(e.b.box())) { e.atkDone = true; strike(e, player_, dmgR(6, 10), 0); }
            if (e.stateT > 12 && (e.b.onGround || e.b.hitWall || e.stateT > 80)) { go(4); dDiveEnd_.play(); }
            break;
        }
        case 4:
            e.b.vel.x *= 0.85f; e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
            if (e.stateT >= 60) { go(1); e.b.vel.y = -2.0f; dFlap_.play(); }
            break;
        }
        e.b.move(level_, f);
        break;
    }
    case Worm: {
        // 0 bajo tierra, 1 ronda junto al jugador (atraviesa la roca), 2 escupe ácido, 3 se prepara, 4 embiste
        auto steer = [&](sf::Vector2f target, float sp, float turn) {
            sf::Vector2f t = target - e.b.pos;
            float l = sqrtf(t.x * t.x + t.y * t.y) + 0.001f;
            sf::Vector2f want = t / l * sp;
            e.b.vel += (want - e.b.vel) * std::min(1.f, turn * f);
        };
        switch (e.state) {
        case 0:
            e.b.vel = {0, 0};
            if (dist2 < 140 * 140 || e.hurtT > 0) { wake(); go(1); wScream_.play(); e.b.vel = sf::Vector2f(0, -1.5f); }
            break;
        case 1:
            steer(player_.b.pos + sf::Vector2f(cosf(e.anim * 0.02f) * 70, -30 + sinf(e.anim * 0.027f) * 34), 1.7f, 0.05f);
            if (e.stateT >= 150) go(2);
            break;
        case 2: {
            steer(player_.b.pos + sf::Vector2f(e.b.pos.x < player_.b.pos.x ? -70.f : 70.f, -50), 0.5f, 0.05f);
            int due = (e.stateT >= 20) + (e.stateT >= 40) + (e.stateT >= 60);
            if (due > (int)e.t2) {
                e.t2 = (float)due;
                sf::Vector2f mouth = e.b.pos - sf::Vector2f(0, 9);
                sf::Vector2f to = player_.b.pos - sf::Vector2f(0, 7) - mouth;
                float l = sqrtf(to.x * to.x + to.y * to.y) + 0.001f;
                fire(1, mouth, to / l * 2.0f, 4, 7); wSpit_.play();
            }
            if (e.stateT >= 80) { e.t2 = 0; go(3); }
            break;
        }
        case 3: e.b.vel *= powf(0.85f, f); e.aim = player_.b.pos - sf::Vector2f(0, 4); if (e.stateT >= 20) { go(4); wScream_.play(); } break;
        case 4: {
            sf::Vector2f t = e.aim - e.b.pos;
            float l = sqrtf(t.x * t.x + t.y * t.y) + 0.001f;
            if (e.stateT < 2 || l > 6) e.b.vel = t / l * 3.4f;
            if (!e.atkDone && pb.intersects(e.b.box())) { e.atkDone = true; strike(e, player_, dmgR(8, 12), 0); }
            if (e.stateT >= 45) go(1);
            break;
        }
        }
        e.dir = e.b.vel.x < 0 ? -1 : 1;
        e.b.pos += e.b.vel * f;   // atraviesa la roca: sin colisiones
        e.b.pos.x = std::max(16.f, std::min(level_.w() * TILE - 16.f, e.b.pos.x));
        e.b.pos.y = std::max(40.f, std::min(level_.h() * TILE - 8.f, e.b.pos.y));
        if (e.state != 0) {
            // cuerpo: la cabeza deja un rastro cada 2 px; los segmentos van sobre él
            if (e.trail.empty()) e.trail.push_back(e.b.pos);
            sf::Vector2f dl = e.b.pos - e.trail.front();
            if (dl.x * dl.x + dl.y * dl.y >= 4) { e.trail.insert(e.trail.begin(), e.b.pos); if (e.trail.size() > 80) e.trail.pop_back(); }
            for (size_t i = 6; i < e.trail.size(); i += 6) {   // los segmentos también hacen daño al tocarlos
                sf::FloatRect sb(e.trail[i].x - 6, e.trail[i].y - 15, 12, 12);
                if (e.hurtT <= 0 && pb.intersects(sb)) { strike(e, player_, dmgR(3, 5), 0); break; }
            }
        }
        break;
    }
    default: break;
    }
}

// Depuración (cajas-*.cfg): formas de golpe del arma en rojo, cajas de los cuerpos en verde.
void Game::drawHitboxes() {
    std::vector<std::vector<sf::Vector2f>> polys; std::vector<const game::HitShape*> sh;
    player_.atk.hitPolys(player_.b.pos, polys, sh, true);
    sf::Color pc = player_.atk.hitting() ? sf::Color(255, 40, 40) : sf::Color(255, 230, 40);   // rojo = golpea
    std::vector<sf::Vertex> va;
    auto line = [&](sf::Vector2f a, sf::Vector2f b, sf::Color c) { va.push_back(sf::Vertex(a, c)); va.push_back(sf::Vertex(b, c)); };
    for (auto& p : polys)
        for (size_t i = 0; i < p.size(); i++) line(p[i], p[(i + 1) % p.size()], pc);
    auto box = [&](sf::FloatRect r, sf::Color c) {
        sf::Vector2f a(r.left, r.top), b(r.left + r.width, r.top), d(r.left + r.width, r.top + r.height), e(r.left, r.top + r.height);
        line(a, b, c); line(b, d, c); line(d, e, c); line(e, a, c);
    };
    box(player_.b.box(), sf::Color(60, 255, 60));
    for (auto& e : enemies_) {
        if (e.deadT >= 0) continue;
        box(e.b.box(), sf::Color(60, 255, 60));
        if (!e.atk.running()) continue;
        e.atk.hitPolys(e.b.pos, polys, sh, true);
        sf::Color mc = e.atk.hitting() ? sf::Color(255, 40, 255) : sf::Color(80, 200, 255);   // magenta = golpea
        for (auto& p : polys)
            for (size_t i = 0; i < p.size(); i++) line(p[i], p[(i + 1) % p.size()], mc);
    }
    if (!va.empty()) window.draw(va.data(), va.size(), sf::Lines);
}

void Game::drawEnemies() {
    Assets& a = assets();
    for (auto& e : enemies_) {
        if (e.deadT > 90) continue;
        sf::Color c = e.hurtT > 0 && ((int)e.hurtT / 2) % 2 ? sf::Color(255, 120, 120)
                    : e.frozenT > 0 ? sf::Color(140, 200, 255) : e.burnT > 0 ? sf::Color(255, 170, 90)
                    : e.poisonT > 0 ? sf::Color(150, 255, 130) : sf::Color::White;
        if (e.deadT >= 0) c.a = (uint8_t)std::max(0.f, 255 - e.deadT * 2.8f);
        bool flip = e.dir < 0;
        switch (e.kind) {
        case Rat:
            if (e.deadT >= 0) drawFrame(window, a.ratDead, 24, 24, 0, e.b.pos, flip, c);
            else drawFrame(window, a.ratRun, 24, 24, (int)(e.anim / 5) % 3, e.b.pos, flip, c);
            break;
        case Slime:
            if (!e.b.onGround) drawFrame(window, tex(a.slimeJump, e.pal), 16, 16, e.b.vel.y < 0 ? 0 : 1, e.b.pos, flip, c);
            else drawFrame(window, tex(a.slimeStand, e.pal), 16, 16, (int)(e.anim / 10) % 4, e.b.pos, flip, c);
            break;
        case Bat:
            drawFrame(window, tex(a.bat, e.pal), 16, 16, e.awake ? (int)(e.anim / 4) % 4 : 0, e.b.pos + sf::Vector2f(0, 4), !flip, c);
            break;
        case Lurker:
            if (e.deadT >= 0) drawFrame(window, tex(a.lurkDead, e.pal), 16, 16, 0, e.b.pos, false, c);
            else if (e.state == 2) drawFrame(window, tex(a.lurkAttack, e.pal), 16, 16, 1, e.b.pos, false, c);
            else if (e.state == 3) drawFrame(window, tex(a.lurkRetract, e.pal), 16, 16, std::min(6, (int)(e.stateT / 4)), e.b.pos, false, c);
            else drawFrame(window, tex(a.lurkAttack, e.pal), 16, 16, 0, e.b.pos + sf::Vector2f(e.state == 1 ? ((int)e.stateT % 2 ? 1.f : -1.f) : 0.f, 0), false, c);
            break;
        case DiveBomber:
            if (e.state == 2) drawFrame(window, tex(a.bombExplode, e.pal), 16, 16, std::min(6, (int)(e.stateT / 4)), e.b.pos, false, c);
            else if (e.state == 1 || e.deadT >= 0) drawFrame(window, tex(a.bombFall, e.pal), 16, 16, (int)(e.anim / 4) % 4, e.b.pos, false, c);
            else drawFrame(window, tex(a.bombHang, e.pal), 16, 16, (int)(e.anim / 6) % 6, e.b.pos, false, c);
            break;
        case Mimic:
            if (e.deadT >= 0 || (e.state == 2 && e.hurtT > 0)) drawFrame(window, a.mimicHurt, 32, 32, 0, e.b.pos, flip, c);
            else if (e.state == 0) drawFrame(window, a.mimic, 32, 32, 0, e.b.pos, flip, c);
            else if (e.state == 1) drawFrame(window, a.mimicTransform, 32, 32, std::min(6, (int)(e.stateT / 5)), e.b.pos, flip, c);
            else drawFrame(window, a.mimicActive, 32, 32, e.b.onGround ? 0 : (e.b.vel.y < 0 ? 1 : 2), e.b.pos, flip, c);
            break;
        case Goblin:
            if (e.deadT >= 0) drawFrame(window, tex(a.gobDead, e.pal), 16, 17, 0, e.b.pos, flip, c);
            else if (e.atk.running()) {
                const game::AttackScript* sc = e.atk.script();   // el sprite del atacante sale del guion
                drawFrame(window, tex(a.gobAttack, e.pal), sc->wielderW, sc->wielderH, e.atk.wielderFrame(), e.b.pos, flip, c);
            } else if (e.hurtT > 0) drawFrame(window, tex(a.gobHurt, e.pal), 16, 17, 0, e.b.pos, flip, c);
            else if (!e.b.onGround) drawFrame(window, tex(a.gobJump, e.pal), 16, 17, e.b.vel.y < 0 ? 1 : 2, e.b.pos, flip, c);
            else if (fabsf(e.b.vel.x) > 0.05f) drawFrame(window, tex(a.gobWalk, e.pal), 16, 17, (int)(e.anim / 5) % 8, e.b.pos, flip, c);
            else drawFrame(window, tex(a.gobStand, e.pal), 16, 17, 0, e.b.pos, flip, c);
            break;
        case GoblinKing: case Dragon: case Worm: drawBoss(e, c); break;
        case ShopKeeper: {
            const char* f = e.deadT >= 0 ? "dead" : e.state == 1 ? "casting" : e.hurtT > 0 ? "hurt" : !e.b.onGround ? "jump"
                          : fabsf(e.b.vel.x) > 0.05f ? "walk" : "idle";
            std::string n = std::string("gfx/monster/shopkeeper/") + f + ".png";
            drawFrame(window, a.get(n.c_str()), 16, 16, (int)(e.anim / 6), e.b.pos, flip, c);
            break;
        }
        default: break;
        }
    }
    // proyectiles: bola de fuego pequeña (8×8, 4 fotogramas) y ácido del gusano (16×16, 4)
    for (auto& s : shots_) {
        float deg = atan2f(s.b.vel.y, s.b.vel.x) * 57.29578f;
        static const char* const kShotTex[] = {nullptr, nullptr, "gfx/projectiles/dart.png", "gfx/projectiles/magic-missile.png",
            "gfx/projectiles/fireball.png", "gfx/projectiles/ice-bolt.png", "gfx/projectiles/magic-rod.png",
            "gfx/fx/lightning-ball.png", "gfx/projectiles/poison_spore.png", "gfx/projectiles/magic-missile.png",
            "gfx/projectiles/spacer-rod.png", "gfx/projectiles/wave-rod.png", "gfx/projectiles/dart.png"};
        const sf::Texture& t = s.kind == ShotDragonFire ? a.fireball : s.kind == ShotAcid ? a.wSpit : a.get(kShotTex[s.kind]);
        int fw = s.kind == ShotDragonFire || s.kind == ShotRod ? 8 : 16;
        int cols = std::max(1u, t.getSize().x / fw);
        sf::Sprite sp(t, sf::IntRect(((int)(s.anim / 4) % cols) * fw, 0, fw, fw));
        sp.setOrigin(fw / 2.f, fw / 2.f); sp.setPosition(roundf(s.b.pos.x), roundf(s.b.pos.y - s.b.hh / 2)); sp.setRotation(deg);
        window.draw(sp);
    }
}

// Jefes. Rey goblin: hojas de 32×16 (el cuerpo a la izquierda, el hacha a la derecha: origen en x 12, provisional).
// Dragón: 48×48, pies en y 45 (dormido y muerto, 39). Gusano: cabeza y cuerpo son hojas de 16×16 fotogramas de 32×32;
// falta saber cómo se ordenan, así que por ahora se usa el primero y se gira (provisional).
void Game::drawBoss(const Enemy& e, sf::Color c) {
    Assets& a = assets();
    bool flip = e.dir < 0;
    switch (e.kind) {
    case GoblinKing: {
        auto k = [&](const sf::Texture& t, int fr) { drawFrame(window, tex(t, e.pal), 32, 16, fr, e.b.pos, flip, c, 12, 16); };
        if (e.deadT >= 0) k(a.kDead, 0);
        else if (e.state == 7 || (e.hurtT > 0 && e.state != 5 && e.state != 3)) drawFrame(window, tex(a.kHurt, e.pal), 28, 19, 0, e.b.pos, flip, c, 12, 19);
        else if (e.state == 10 || e.state == 6) k(a.kRoar, (int)(e.stateT / 8) % 2);
        else if (e.state == 2) k(a.kPrepHop, 0);
        else if (e.state == 3) k(a.kJump, e.b.vel.y < 0 ? 0 : 1);
        else if (e.state == 4) k(a.kChargeAtk, 0);
        else if (e.state == 5) k(a.kChargeAtk, 1 + (int)(e.anim / 4) % 3);
        else if (e.state == 1 && fabsf(e.b.vel.x) > 0.05f) k(a.kWalk, (int)(e.anim / 6) % 4);
        else k(a.kStand, 0);
        break;
    }
    case Dragon: {
        auto dr = [&](const sf::Texture& t, int fr, float oy) { drawFrame(window, tex(t, e.pal), 48, 48, fr, e.b.pos, flip, c, 24, oy); };
        if (e.deadT >= 0) dr(a.dDead, 0, 39);
        else if (e.state == 0) dr(a.dSleep, 0, 39);
        else if (e.hurtT > 0 && e.state == 1) dr(a.dHurt, 0, 45);
        else if (e.state == 10) dr(a.dLaunch, std::min(3, (int)(e.stateT / 8)), 45);
        else if (e.state == 2) dr(a.dSpit, std::min(4, (int)(e.stateT / 14)), 45);
        else if (e.state == 3) dr(a.dDive, (int)(e.anim / 4) % 4, 45);
        else if (e.state == 4) dr(a.dFall, std::min(3, (int)(e.stateT / 6)), 45);
        else dr(a.dFly, (int)(e.anim / 6) % 4, 45);
        break;
    }
    case Worm: {
        if (e.state == 0 && e.deadT < 0) break;   // bajo tierra: no se ve
        auto part = [&](const sf::Texture& t, sf::Vector2f at, float deg) {
            sf::Sprite sp(tex(t, e.pal), sf::IntRect(0, 0, 32, 32));
            sp.setOrigin(16, 16); sp.setPosition(roundf(at.x), roundf(at.y - 9)); sp.setRotation(deg); sp.setColor(c);
            window.draw(sp);
        };
        for (size_t i = (e.trail.size() - 1) / 6 * 6; i >= 6 && i < e.trail.size(); i -= 6) {
            sf::Vector2f dv = e.trail[i - 6] - e.trail[i];
            part(a.wBody, e.trail[i], atan2f(dv.y, dv.x) * 57.29578f);
        }
        part(a.wHead, e.b.pos, atan2f(e.b.vel.y, e.b.vel.x) * 57.29578f);
        break;
    }
    default: break;
    }
}

// ---------------- juego ----------------
bool Game::init(bool ap) {
    autoplay = ap;
    // El título se pide primero y se espera (una imagen); el resto se carga en el núcleo 2 mientras se ve el título.
    resT0_ = logNowUs();
    res::requestFiles("proto/titulo", {"gfx/gui/title.png"});
    font_.loadFromFile("gfx/font/Tiny_04b.ttf");
    text_.setFont(font_); text_.setCharacterSize(8); text_.setOutlineThickness(1);
    // Precargar el atlas: cada carácter nuevo a mitad de partida (p. ej. el primer "7" en las bajas) se subía con
    // tex.update y vitaGL esperaba a la GPU → frames de ~84 ms [GPU-bound: espera al modificar una textura en uso].
    {
        uint64_t tg = logNowUs();
        static const char32_t extra[] = U"áéíóúüñÁÉÍÓÚÜÑ¿¡";
        for (int pass = 0; pass < 2; pass++) {
            for (uint32_t cp = 32; cp < 127; cp++) font_.getGlyph(cp, 8, false, pass ? 1.f : 0.f);
            for (const char32_t* c = extra; *c; c++) font_.getGlyph(*c, 8, false, pass ? 1.f : 0.f);
        }
        LOGP("atlas de la fuente precargado: %.1f ms", (logNowUs() - tg) / 1e3);
    }
    {
        uint64_t tt = logNowUs();
        bool ok = res::waitFor("gfx/gui/title.png", 3000) && title_.fromResource("gfx/gui/title.png");
        if (!ok) { LOGE("[recursos] el título no llegó a tiempo: se carga en el hilo principal"); title_.loadFromFile("gfx/gui/title.png"); }
        LOGP("título desde el ResourceManager: %.1f ms", (logNowUs() - tt) / 1e3);
    }
    music_.setLoop(true); music_.setVolume(70);
    // Mundo: como el original (GameEngine::levelSeed, que siembra el generador antes de cada generateFloor), todo el
    // piso sale de una semilla. Con semilla-*.cfg el mundo es siempre el mismo; si no, cambia en cada arranque.
    seed_ = fixedSeed ? fixedSeed : (uint32_t)logNowUs() | 1;
    LOGI("mundo: semilla %u (%s)", seed_, fixedSeed ? "fija" : "aleatoria");
    // Calentamiento: el primer dibujo de cada combinación hace que vitaGL prepare sus shaders (858 ms solo el primer
    // sprite con textura; 1,85 s el primer frame del título en la 035). Se dibuja aquí un frame oculto con lo mismo
    // que el título (sprite, texto con contorno, rectángulo) y no se muestra, mientras rooms.json se lee en el núcleo 1.
    {
        uint64_t tw = logNowUs(), ts = tw;
        // por pasos, para saber qué cuesta: dibujo sin textura, primer sprite con textura, texto, resto
        auto step = [&](const char* what) { gfx::flush(); glFinish(); uint64_t n = logNowUs();
                                            LOGP("calentamiento: %s %.0f ms", what, (n - ts) / 1e3); ts = n; };
        window.clear(sf::Color::Black);
        sf::RectangleShape r(sf::Vector2f(8, 8)); r.setOutlineThickness(1); window.draw(r);
        step("rectángulo sin textura");
        sf::Sprite s(title_); window.draw(s);
        step("primer sprite con textura (título)");
        text_.setString("Calentando"); window.draw(text_);
        step("texto");
        LOGP("calentamiento de shaders: %.0f ms (frame oculto)", (logNowUs() - tw) / 1e3);
    }
    // rooms.json y el primer piso, en el núcleo 1, DESPUÉS del calentamiento: lanzados antes, el primer dibujo de vitaGL
    // esperaba justo hasta que terminaban (1,85–1,89 s en 049–053, también con el hilo principal fijo en el núcleo 0).
    // La música, también antes: con el núcleo 1 reservando memoria sin parar (análisis JSON), el hilo principal no
    // conseguía el cerrojo de malloc y abrirla esperaba hasta el final del primer piso (build 054: 2,07 s).
    { uint64_t tm = logNowUs();
      if (music_.openFromFile("sfx/title_theme.ogg")) music_.play();
      LOGP("música del título en marcha en %.1f ms", (logNowUs() - tm) / 1e3); }
    // Texturas y sonidos del prototipo: al ResourceManager, después del calentamiento y la música (mismo motivo).
    assets().request();
    res::requestFiles("proto/sonidos", {"sfx/menu/confirm1.wav", "sfx/player/jump1.wav", "sfx/player/land1.wav",
                                        "sfx/player/swing_weapon1.wav", "sfx/player/blade_hit1.wav", "sfx/player/hurt1.wav",
                                        "sfx/enemy/act1/slime_death.wav", "sfx/enemy/act1/bat_hurt.wav",
                                        "sfx/enemy/act1/lurker_chomp1.wav", "sfx/enemy/act1/ceiling_bomber_explode1.wav",
                                        "sfx/enemy/misc/mimic_awaken1.wav", "sfx/enemy/act1/goblin_hurt.wav",
                                        "sfx/enemy/act1/goblin_king_roar1.wav", "sfx/enemy/act1/goblin_king_stomp1.wav",
                                        "sfx/enemy/act1/goblin_king_dash1.wav", "sfx/enemy/act1/goblin_king_leap1.wav",
                                        "sfx/enemy/act1/goblin_king_raise_axe.wav", "sfx/enemy/act1/dragon_fireball1.wav",
                                        "sfx/enemy/act1/dragon_dive_start.wav", "sfx/enemy/act1/dragon_dive_end.wav",
                                        "sfx/enemy/act1/dragon_wing_flap.wav", "sfx/enemy/act1/dragon_snore_inhale.wav",
                                        "sfx/enemy/act1/worm_scream.wav", "sfx/enemy/act1/worm_acid_spit.wav",
                                        "sfx/enemy/act1/worm_acid_hit.wav", "sfx/enemy/act1/worm_death.wav",
                                        "sfx/player/gold_get1.wav", "sfx/player/open_chest1.wav", "sfx/player/drink_potion1.wav",
                                        "sfx/menu/equip_weapon1.wav", "sfx/enemy/misc/shopkeeper_alert.wav",
                                        "sfx/menu/equip_armor1.wav", "sfx/menu/equip_jewelry1.wav",
                                        "sfx/player/not_enough_mana.wav"});
    startRoomsLoad();
    g_floorMaker.start();
    g_floorMaker.request(seed_, 1);   // el primer piso se hace mientras se ve el título
    return title_.native() != nullptr;
}

// Enlaza texturas y sonidos cuando el ResourceManager los tiene todos. Si ya no queda nada pendiente y aun así falta
// algo, lo carga a la antigua para no quedarse en el título.
bool Game::bindResources() {
    if (resReady_) return true;
    static const struct { sf::SoundBuffer Game::*b; sf::Sound Game::*s; const char* f; } kSnd[] = {
        {&Game::sConfirm_, &Game::confirm_, "sfx/menu/confirm1.wav"}, {&Game::sJump_, &Game::jump_, "sfx/player/jump1.wav"},
        {&Game::sLand_, &Game::land_, "sfx/player/land1.wav"}, {&Game::sSwing_, &Game::swing_, "sfx/player/swing_weapon1.wav"},
        {&Game::sHitE_, &Game::hitE_, "sfx/player/blade_hit1.wav"}, {&Game::sHurt_, &Game::hurt_, "sfx/player/hurt1.wav"},
        {&Game::sSlimeDie_, &Game::die_, "sfx/enemy/act1/slime_death.wav"},
        {&Game::sBatHurt_, &Game::batHurt_, "sfx/enemy/act1/bat_hurt.wav"},
        {&Game::sLurk_, &Game::lurk_, "sfx/enemy/act1/lurker_chomp1.wav"},
        {&Game::sBoom_, &Game::boom_, "sfx/enemy/act1/ceiling_bomber_explode1.wav"},
        {&Game::sMimic_, &Game::mimicS_, "sfx/enemy/misc/mimic_awaken1.wav"},
        {&Game::sGobHurt_, &Game::gobHurt_, "sfx/enemy/act1/goblin_hurt.wav"},
        {&Game::sKRoar_, &Game::kRoar_, "sfx/enemy/act1/goblin_king_roar1.wav"},
        {&Game::sKStomp_, &Game::kStomp_, "sfx/enemy/act1/goblin_king_stomp1.wav"},
        {&Game::sKDash_, &Game::kDash_, "sfx/enemy/act1/goblin_king_dash1.wav"},
        {&Game::sKLeap_, &Game::kLeap_, "sfx/enemy/act1/goblin_king_leap1.wav"},
        {&Game::sKAxe_, &Game::kAxe_, "sfx/enemy/act1/goblin_king_raise_axe.wav"},
        {&Game::sDFire_, &Game::dFire_, "sfx/enemy/act1/dragon_fireball1.wav"},
        {&Game::sDDive_, &Game::dDive_, "sfx/enemy/act1/dragon_dive_start.wav"},
        {&Game::sDDiveEnd_, &Game::dDiveEnd_, "sfx/enemy/act1/dragon_dive_end.wav"},
        {&Game::sDFlap_, &Game::dFlap_, "sfx/enemy/act1/dragon_wing_flap.wav"},
        {&Game::sDSnore_, &Game::dSnore_, "sfx/enemy/act1/dragon_snore_inhale.wav"},
        {&Game::sWScream_, &Game::wScream_, "sfx/enemy/act1/worm_scream.wav"},
        {&Game::sWSpit_, &Game::wSpit_, "sfx/enemy/act1/worm_acid_spit.wav"},
        {&Game::sWAcid_, &Game::wAcid_, "sfx/enemy/act1/worm_acid_hit.wav"},
        {&Game::sWDeath_, &Game::wDeath_, "sfx/enemy/act1/worm_death.wav"},
        {&Game::sGold_, &Game::goldS_, "sfx/player/gold_get1.wav"}, {&Game::sChest_, &Game::chestS_, "sfx/player/open_chest1.wav"},
        {&Game::sDrink_, &Game::drinkS_, "sfx/player/drink_potion1.wav"}, {&Game::sEquip_, &Game::equipS_, "sfx/menu/equip_weapon1.wav"},
        {&Game::sKeeper_, &Game::keeperS_, "sfx/enemy/misc/shopkeeper_alert.wav"},
        {&Game::sArmor_, &Game::armorS_, "sfx/menu/equip_armor1.wav"}, {&Game::sJewel_, &Game::jewelS_, "sfx/menu/equip_jewelry1.wav"},
        {&Game::sNoMana_, &Game::noManaS_, "sfx/player/not_enough_mana.wav"}};
    bool late = res::idle();
    bool all = assets().bind(late);
    for (auto& k : kSnd) {
        sf::SoundBuffer& b = this->*k.b;
        if (b.native().pcm.empty()) {
            if (!b.fromResource(k.f) && !(late && b.loadFromFile(k.f))) { all = false; continue; }
            (this->*k.s).setBuffer(b);
        }
    }
    if (!all) return false;
    resReady_ = true;
    const res::Stats& st = res::stats();
    LOGP("recursos del prototipo listos en %.0f ms desde el arranque del juego (%u imágenes, %u en DXT5, %u sonidos, "
         "%u fallos, caché %u leídas / %u escritas)", (logNowUs() - resT0_) / 1e3, st.uploaded, st.dxtImages, st.sounds,
         st.failed, st.cacheHits, st.cacheWrites);
    return true;
}

void Game::newFloor() {
    uint64_t t0 = logNowUs();
    floor_++;
    // El piso ya suele estar hecho en el núcleo 1 (ver FloorMaker); si no, se genera aquí.
    float waited = 0; bool ahead = false;
    int tries = g_floorMaker.take(seed_, floor_, level_, waited, ahead);
    g_floorMaker.request(seed_, floor_ + 1);
    if (tries) { floorsRejected += tries; LOGI("piso %u: %d pisos descartados por no tener camino", floor_, tries); }
    bot.newFloor();
    player_.reset(level_.spawn());
    spawnEnemies(seed_ ^ (floor_ * 104729));
    if (showHitboxes) {
        // cajas: junto al jugador, un goblin (+36), un mimo (+72), un limo (-30), un acechador debajo y un bombardero en el techo
        auto put = [&](EnemyKind k, float dx) {
            sf::Vector2f p = level_.spawn() + sf::Vector2f(dx, -0.01f);
            if (level_.solid((int)floorf(p.x / TILE), (int)floorf((p.y - 8) / TILE))) return;
            const MonsterDef& md = monsterDef(k);
            Enemy e = makeEnemy(k, p); e.dir = dx < 0 ? 1 : -1; e.awake = true;
            if (k == DiveBomber) {
                int cx = (int)floorf(p.x / TILE), y = (int)floorf((p.y - 1) / TILE);
                while (y > 0 && !level_.solid(cx, y - 1)) y--;
                e.b.pos.y = y * TILE + 15.f;
            }
            const game::PaletteGroup* pg = md.palGroup ? game::palettes().group(md.palGroup) : nullptr;
            if (pg && pg->colors.size() > 1) e.pal = 1;   // cajas: primera variante, para verla (limo rojo, goblin negro…)
            enemies_.push_back(e); spawned[k]++;
        };
        put(Goblin, 36); put(Mimic, 72); put(Slime, -30); put(Lurker, 0); put(DiveBomber, 0);
    }
    // Jefe del acto 1 (provisional: el piso y el sitio son míos): cada tercer piso, junto a la salida, que queda cerrada
    // hasta derrotarlo; se turnan rey goblin, dragón y gusano. jefe-*.cfg: el elegido, en el piso 1 junto al jugador.
    shots_.clear(); pendingSpawn_.clear();
    if (testBoss && floor_ == 1) spawnBoss((EnemyKind)(FirstBoss + testBoss - 1), level_.spawn() + sf::Vector2f(90, 0));
    else if (floor_ % 3 == 0) spawnBoss((EnemyKind)(FirstBoss + (floor_ / 3 - 1) % 3), level_.exit());
    if (floor_ == 1) newRunLooks(seed_ ^ 0x51ED270B);   // partida nueva: colores de pociones y pergaminos barajados
    spawnLoot();
    prepareVariants();
    floorT_ = 0; lootT_ = 0; shopTestT_ = 0; revealed_ = false; shopStage_ = 0; invOpen_ = false;
    uint64_t t1 = logNowUs();
    bot.plan(level_, level_.spawn(), level_.exit());
    if (showMinimap) buildMinimap();
    LOGP("piso %u: %s (espera %.1f ms), %u reparaciones, %dx%d teselas, %u enemigos, cambio de piso %.1f ms en el hilo principal, camino del piloto %u casillas en %.2f ms",
         floor_, ahead ? "preparado de antemano" : "generado en el hilo principal [CPU-bound]", waited, level_.repairs,
         level_.w(), level_.h(), (unsigned)enemies_.size(), (logNowUs() - t0) / 1e3, (unsigned)bot.pathLen(), (logNowUs() - t1) / 1e3);
}

// Minimapa: el piso entero (100×64 teselas) en un RenderTexture, un píxel por tesela. Se pinta una sola vez por piso
// (en el original, el minimapa también se dibuja a un destino aparte); cada frame solo se dibuja como un sprite.
void Game::buildMinimap() {
    uint64_t t0 = logNowUs();
    if (!minimapOk_ || minimap_.getSize().x != (unsigned)level_.w() || minimap_.getSize().y != (unsigned)level_.h()) {
        minimapOk_ = minimap_.create(level_.w(), level_.h());
        LOGI("minimapa: RenderTexture %dx%d %s", level_.w(), level_.h(), minimapOk_ ? "creado" : "NO se pudo crear");
        if (!minimapOk_) return;
    }
    // Build 044: 6400 quads por el lote costaban 13–16 ms en el cambio de piso (frames de 26 ms). Ahora el piso se
    // convierte en una imagen de 100×64 píxeles (25 KB, la textura no la usa la GPU desde el piso anterior) y al
    // RenderTexture va un solo sprite.
    std::vector<uint8_t> px((size_t)level_.w() * level_.h() * 4);
    for (int y = 0; y < level_.h(); y++)
        for (int x = 0; x < level_.w(); x++) {
            sf::Color c = level_.solid(x, y) ? sf::Color(120, 105, 90, 230) : level_.ladder(x, y) ? sf::Color(200, 150, 70, 230)
                        : level_.platform(x, y) ? sf::Color(170, 130, 80, 230) : level_.spikes(x, y) ? sf::Color(200, 60, 60, 230)
                        : sf::Color(20, 18, 24, 170);
            uint8_t* p = &px[((size_t)y * level_.w() + x) * 4];
            p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = c.a;
        }
    if (minimapTiles_.getSize().x != (unsigned)level_.w() || minimapTiles_.getSize().y != (unsigned)level_.h())
        minimapTiles_.create(level_.w(), level_.h());
    minimapTiles_.update(px.data());
    minimap_.clear(sf::Color(0, 0, 0, 0));
    sf::Sprite sp(minimapTiles_);
    minimap_.draw(sp);
    minimap_.display();
    LOGP("minimapa del piso %u pintado en %.2f ms (imagen de %dx%d al RenderTexture)", floor_, (logNowUs() - t0) / 1e3,
         level_.w(), level_.h());
}

void Game::frame(float dt) {
    uint64_t t0 = logNowUs();
    float f = std::min(dt * 60.f, 3.f);
    bool x = sf::Joystick::isButtonPressed(0, jumpButton), start = sf::Joystick::isButtonPressed(0, 7);
    bool select = sf::Joystick::isButtonPressed(0, 6);
    if (state_ == Title) {
        titleT_ += dt;
        bindResources();
        bool left = sf::Joystick::getAxisPosition(0, sf::Joystick::PovX) < 0, right = sf::Joystick::getAxisPosition(0, sf::Joystick::PovX) > 0;
        if (left && !prevLeft_) playerClass = (playerClass + NumClasses - 1) % NumClasses;   // título: elegir la clase
        if (right && !prevRight_) playerClass = (playerClass + 1) % NumClasses;
        prevLeft_ = left; prevRight_ = right;
        if (((x && !prevX_) || (autoplay && titleT_ > 2.f)) && roomsReady() && resReady_) {
            confirm_.play(); state_ = Playing;
            player_.setClass(playerClass);
            if (!startWeapon.empty() && game::gameData().weapon(startWeapon)) player_.setWeapon(game::gameData().weapon(startWeapon));
            LOGI("clase: %s, vida %d, arma %s", classDef(playerClass).name, player_.maxHp, player_.weapon ? player_.weapon->name.c_str() : "-");
            newFloor();
        }
    } else if (state_ == Dead) {
        deadT_ += dt;
        if (deadT_ > 2.5f && ((x && !prevX_) || autoplay)) {
            state_ = Playing; floor_ = 0; seed_ = fixedSeed ? fixedSeed : restartSeed_;
            const game::WeaponDef* keep = player_.weapon;   // la nueva partida, con la misma clase y el arma que llevaba
            player_.setClass(playerClass); player_.setWeapon(keep);
            gold = 0; inv_.clear();
            newFloor();
        }
    } else {
        floorT_ += dt;
        Pad pad;
        float ax = sf::Joystick::getAxisPosition(0, sf::Joystick::X), ay = sf::Joystick::getAxisPosition(0, sf::Joystick::Y);
        float px = sf::Joystick::getAxisPosition(0, sf::Joystick::PovX), py = sf::Joystick::getAxisPosition(0, sf::Joystick::PovY);
        pad.left = ax < -40 || px < 0; pad.right = ax > 40 || px > 0;
        // cruceta: PovY +100 arriba y -100 abajo (como XInput en SFML, Window.cpp); la palanca, Y positiva abajo
        pad.up = ay < -40 || py > 0; pad.down = ay > 40 || py < 0;
        pad.jump = x; pad.attack = sf::Joystick::isButtonPressed(0, attackButton);   // config.ini [mando] atacar
        bool manual = pad.left || pad.right || pad.jump || pad.attack || pad.down;
        if (autoplay && !manual) pad = bot.drive(level_, player_, enemies_, f);
        if (autoplay && !manual && testBoss) {
            // jefe-*.cfg: el piloto va a por el jefe despierto y le golpea (para verlo pelear)
            for (auto& e : enemies_) {
                if (e.kind < FirstBoss || e.deadT >= 0 || !e.awake || e.state == 0) continue;
                float dx = e.b.pos.x - player_.b.pos.x, dy = e.b.pos.y - player_.b.pos.y;
                pad = Pad();
                if (fabsf(dx) > 18) { pad.left = dx < 0; pad.right = dx > 0; }
                else if ((dx < 0) != player_.facingLeft) { pad.left = dx < 0; pad.right = dx > 0; }
                pad.jump = player_.b.onGround && (player_.b.hitWall || dy < -24) && !prevAttackTest_;
                if (fabsf(dx) < 28 && fabsf(dy) < 40) pad.attack = !prevAttackTest_;
                break;
            }
        }
        if (autoplay && !manual && showHitboxes) {   // cajas: golpe continuo, para verlo (arco: tensa 62 frames y suelta)
            if (player_.ranged()) { botBowT_ += f; pad.attack = botBowT_ < 62; if (botBowT_ >= 75) botBowT_ = 0; }
            else pad.attack = !prevAttackTest_;
        }
        if (autoplay && !manual && showHitboxes && floorT_ < 30) { bool at = pad.attack; pad = Pad(); pad.attack = at; }   // cajas: quieto 30 s junto a los goblins, atacando
        // piloto con arco, ballesta o varita: dispara a lo que tenga delante a su altura (tensa ~1 s el arco)
        if (autoplay && !manual && !showHitboxes && (player_.ranged() || (player_.caster() && player_.charges != 0))) {
            const Enemy* tgt = nullptr;
            for (auto& e : enemies_) {
                if (e.deadT >= 0 || !hittable(e)) continue;
                float dx = e.b.pos.x - player_.b.pos.x, dy = e.b.pos.y - player_.b.pos.y;
                if (!(fabsf(dx) < 150 && fabsf(dy) < 14 && fabsf(dx) > 6)) continue;
                // a la vista: sin roca entre los dos a la altura del pecho
                bool clear = true;
                int ty = (int)floorf((player_.b.pos.y - 8) / TILE), x0 = (int)floorf(player_.b.pos.x / TILE), x1 = (int)floorf(e.b.pos.x / TILE);
                for (int tx = std::min(x0, x1); tx <= std::max(x0, x1) && clear; tx++) clear = !level_.solid(tx, ty);
                if (clear) { tgt = &e; break; }
            }
            if (!player_.b.onGround && botBowT_ <= 0) tgt = nullptr;   // solo de pie
            if (tgt || botBowT_ > 0) {
                if (tgt) { bool l = tgt->b.pos.x < player_.b.pos.x; if (l != player_.facingLeft && botBowT_ <= 0) { pad = Pad(); pad.left = l; pad.right = !l; } }
                if (player_.ranged()) {
                    if (botBowT_ <= 0 && tgt && player_.attackT < 0 && (tgt->b.pos.x < player_.b.pos.x) == player_.facingLeft) botBowT_ = 1;
                    if (botBowT_ > 0) { pad.left = pad.right = false; pad.attack = (botBowT_ += f) < 62; if (botBowT_ >= 70) botBowT_ = 0; }
                } else if (tgt && (tgt->b.pos.x < player_.b.pos.x) == player_.facingLeft) pad.attack = !prevAttackTest_;
            }
        }
        // piloto: se desvía a por el oro, los objetos y los cofres cerrados que tenga cerca y a su altura (hasta 3 s)
        if (autoplay && !manual && !testBoss && !showHitboxes && player_.b.onGround && lootT_ < 3) {
            const sf::Vector2f* best = nullptr; float bd = 80;
            for (auto& it : items_)
                if (it.price == 0 && it.b.onGround && fabsf(it.b.pos.y - player_.b.pos.y) < 4 && fabsf(it.b.pos.x - player_.b.pos.x) < bd) { bd = fabsf(it.b.pos.x - player_.b.pos.x); best = &it.b.pos; }
            for (auto& c : chests_)
                if (!c.open && fabsf(c.pos.y - player_.b.pos.y) < 4 && fabsf(c.pos.x - player_.b.pos.x) < bd) { bd = fabsf(c.pos.x - player_.b.pos.x); best = &c.pos; }
            if (best && bd > 3) {
                bool l = best->x < player_.b.pos.x;
                pad.left = l; pad.right = !l; pad.jump = player_.b.hitWall; lootT_ += dt;
            } else if (!best) lootT_ = 0;
        }
        // arma-*.cfg con «ciclo»: el arma siguiente cada 4 s (prueba de todas las armas sin mando)
        if (startWeapon == "ciclo") { static float cycT = 0; cycT += dt; if (cycT >= 4) { cycT = 0; cycleWeapon(1); } }
        // L y R: arma anterior y siguiente (prueba de todas las armas de attacks.json)
        bool lb = sf::Joystick::isButtonPressed(0, 4), rb = sf::Joystick::isButtonPressed(0, 5);
        if (lb && !prevL_) cycleWeapon(-1);
        if (rb && !prevR_) cycleWeapon(1);
        prevL_ = lb; prevR_ = rb;
        // tienda-*.cfg con el piloto: abre el cofre de prueba, compra lo de los tres pedestales, abre la mochila y
        // equipa el arma comprada (para verlo y medirlo sin mando)
        // robo-*.cfg con el piloto: sin oro, va al primer pedestal, pulsa abajo dos veces (aviso y robo) y sigue jugando
        // con el tendero enfadado detrás
        if (testSteal && autoplay && !manual && floor_ == 1 && shopStage_ < 8) {
            shopTestT_ += dt; pad = Pad(); bot.stuckFloor = 0;
            if (shopStage_ == 0 && shopTestT_ >= 2) {
                for (auto& it : items_) if (it.price > 0) { player_.b.pos = it.b.pos; player_.b.vel = sf::Vector2f(0, 0); break; }
                LOGI("[robo] prueba: al pedestal, oro %d", gold); shopStage_ = 1;
            } else if ((shopStage_ == 1 && shopTestT_ >= 3) || (shopStage_ == 2 && shopTestT_ >= 4)) { pad.down = true; shopStage_++; }
            else if (shopStage_ == 3 && shopTestT_ >= 12) {   // quieto 8 s: el tendero llega y dispara
                shopStage_ = 8; bot.plan(level_, player_.b.pos, level_.exit());
                LOGI("[robo] prueba: hecha, tendero enfadado %d, mochila %u", (int)keeperAngry_, (unsigned)inv_.size());
            }
        }
        // magia-*.cfg con el piloto: tres ratas al lado y cada varita y vara por turno (y sin cargas, recargar, sin maná)
        if (testMagic && autoplay && !manual && floor_ == 1 && magicStage_ < 100) {
            magicT_ += dt; pad = Pad(); bot.stuckFloor = 0;
            static const char* const kSeq[] = {"wand-fire", "wand-ice", "wand-lightning", "wand-poison", "wand-heal", "wand-dig",
                "wand-blink", "wand-chaos", "wand-broken", "rod-magic", "rod-spacer", "rod-wave", "*vacia", "*recargar", "*mana"};
            const int kN = 15;
            int ty = (int)floorf((player_.b.pos.y - 1) / TILE), px = (int)floorf(player_.b.pos.x / TILE);
            int side = level_.standable(px + 3, ty) ? 1 : -1;
            if (magicStage_ == 0 && magicT_ >= 1.5f) {
                for (int k = 0; k < 3; k++) {
                    int tx = px + side * (3 + 2 * k);
                    if (!level_.standable(tx, ty)) continue;
                    Enemy e = makeEnemy(Rat, sf::Vector2f(tx * TILE + 8.f, (ty + 1) * TILE - 0.01f)); e.dir = -side;
                    enemies_.push_back(e); spawned[Rat]++;
                }
                magicStage_ = 1;
                LOGI("[magia] prueba: ratas a la %s, INT %d, maná %d", side > 0 ? "derecha" : "izquierda", player_.stat(AttrStr + 5), player_.maxMp);
            } else if (magicStage_ >= 1 && magicStage_ <= kN && magicT_ >= 1.5f + 2.f * magicStage_) {
                std::string n = kSeq[magicStage_ - 1];
                int face = side; float best = 1e9f;   // hacia el monstruo vivo más cercano a su altura
                for (auto& e : enemies_)
                    if (e.deadT < 0 && fabsf(e.b.pos.y - player_.b.pos.y) < 12 && fabsf(e.b.pos.x - player_.b.pos.x) < best) {
                        best = fabsf(e.b.pos.x - player_.b.pos.x); face = e.b.pos.x < player_.b.pos.x ? -1 : 1;
                    }
                if (n == "wand-dig") {   // hacia la pared más cercana a la altura del pecho
                    int cy = (int)floorf((player_.b.pos.y - 10) / TILE);
                    for (int d = 1; d < 14; d++) {
                        if (px + d < level_.w() - 1 && level_.solid(px + d, cy)) { face = 1; LOGI("[magia] pared a %d teselas a la derecha", d); break; }
                        if (px - d > 0 && level_.solid(px - d, cy)) { face = -1; LOGI("[magia] pared a %d teselas a la izquierda", d); break; }
                    }
                }
                if (n == "*vacia") { player_.setWeapon(game::gameData().weapon("wand-fire")); player_.charges = 0; }
                else if (n == "*recargar") { Item it; it.kind = ItemScrollRecharge; give(it); useSlot((int)inv_.size() - 1); }
                else if (n == "*mana") { player_.setWeapon(game::gameData().weapon("rod-magic")); player_.mp = 0; }
                else if (const game::WeaponDef* w = game::gameData().weapon(n.c_str())) {
                    player_.setWeapon(w);
                    if (n == "wand-heal") player_.hp = std::max(1, player_.hp - 30);
                } else LOGI("[magia] prueba: no hay %s en attacks.json", n.c_str());
                player_.facingLeft = face < 0;
                pad.attack = true;   // un frame: empieza el hechizo
                LOGI("[magia] prueba %d: %s", magicStage_, n.c_str());
                if (++magicStage_ > kN) { magicStage_ = 100; bot.plan(level_, player_.b.pos, level_.exit()); }
            }
        }
        // identificar-*.cfg con el piloto: pociones, pergaminos y equipo sin identificar (un anillo maldito) en la mochila
        // abierta; bebe, lee identificar, se pone el anillo, no se lo puede quitar, lee quitar maldición y se lo quita
        if (testIdent && autoplay && !manual && floor_ == 1 && identStage_ < 20) {
            identT_ += dt; pad = Pad(); bot.stuckFloor = 0;
            auto find = [&](auto pred) { for (int i = 0; i < (int)inv_.size(); i++) if (pred(inv_[i])) return i; return -1; };
            if (identStage_ == 0 && identT_ >= 2) {
                for (int k : {ItemPotionHeal, ItemPotionPoison, ItemScrollIdentify, ItemScrollUncurse}) { Item it; it.kind = k; give(it); }
                Item h; h.kind = ItemHelmet + 2; h.def = 2; h.identified = false; give(h);
                Item r; r.kind = ItemRing + 5; r.attr = AttrStr + 1; r.attrVal = -2; r.cursed = true; r.identified = false; give(r);
                invOpen_ = true; invSel_ = NumSlots + 1; identStage_ = 1;
                std::string names;
                for (auto& it : inv_) names += " [" + itemName(it) + "]";
                LOGI("[identificar] prueba: mochila%s", names.c_str());
            } else if (identStage_ >= 1 && identStage_ <= 6 && identT_ >= 2 + 1.5f * identStage_) {
                int i = -1;
                switch (identStage_) {
                case 1: i = find([](const Item& it) { return it.kind == ItemPotionPoison; }); if (i >= 0) useSlot(i); break;
                case 2: i = find([](const Item& it) { return it.kind == ItemScrollIdentify; }); if (i >= 0) useSlot(i); break;
                case 3: i = find([](const Item& it) { return it.cursed; }); if (i >= 0) { invSel_ = NumSlots + i; useSlot(i); } break;
                case 4: invSel_ = SlotRing1; takeOff(SlotRing1); break;
                case 5: i = find([](const Item& it) { return it.kind == ItemScrollUncurse; }); if (i >= 0) useSlot(i); break;
                case 6: invSel_ = SlotRing1; takeOff(SlotRing1); break;
                }
                std::string names;
                for (auto& it : inv_) names += " [" + itemName(it) + "]";
                LOGI("[identificar] prueba %d: mochila%s | anillo puesto %d", identStage_, names.c_str(), (int)player_.worn[SlotRing1]);
                identStage_++;
            } else if (identStage_ == 7 && identT_ >= 14) {
                invOpen_ = false; identStage_ = 20; bot.plan(level_, player_.b.pos, level_.exit());
            }
        }
        if (testShop && !testSteal && autoplay && !manual && floor_ == 1 && shopStage_ < 8) {
            shopTestT_ += dt;
            pad = Pad(); bot.stuckFloor = 0;   // quieto a propósito: no cuenta como atasco
            std::vector<sf::Vector2f> at;
            if (testChest_ >= 0) at.push_back(chests_[testChest_].pos);
            for (auto& it : items_) if (it.price > 0) { at.push_back(it.b.pos); break; }   // el primer pedestal que queda
            if (shopStage_ < 4 && shopTestT_ >= 2.f + 2.f * shopStage_) {
                size_t k = shopStage_ == 0 ? 0 : at.size() - 1;
                if (k < at.size()) { player_.b.pos = at[k]; player_.b.vel = sf::Vector2f(0, 0); }
                std::string near;
                for (auto& it : items_) { char b[64]; snprintf(b, sizeof b, " %s(%.0f,%.0f)", itemName(it).c_str(), it.b.pos.x, it.b.pos.y); near += b; }
                LOGI("[tienda] prueba %d: al %s, jugador x %.0f y %.0f, oro %d | objetos:%s", shopStage_, shopStage_ == 0 ? "cofre" : "pedestal",
                     player_.b.pos.x, player_.b.pos.y, gold, near.c_str());
                shopStage_++;
            } else if (shopStage_ == 4 && shopTestT_ >= 11) { invOpen_ = true; shopStage_++; LOGI("[tienda] prueba: mochila abierta, %u objetos", (unsigned)inv_.size()); }
            else if (shopStage_ == 5 && shopTestT_ >= 13) {
                for (int i = 0; i < (int)inv_.size(); i++) if (inv_[i].kind == ItemWeapon) { invSel_ = NumSlots + i; useSlot(i); break; }
                shopStage_++;
            } else if (shopStage_ == 6 && shopTestT_ >= 15) {
                for (int i = 0; i < (int)inv_.size(); i++) if (inv_[i].kind == ItemPotionVitUp || inv_[i].kind == ItemPotionStrUp) { invSel_ = NumSlots + i; useSlot(i); break; }
                shopStage_++;
            } else if (shopStage_ == 7 && shopTestT_ >= 17) {
                invOpen_ = false; shopStage_++;
                bot.plan(level_, player_.b.pos, level_.exit());
                // y una moneda a 40 px en el mismo suelo, para ver al piloto desviarse a por ella
                for (float dx : {40.f, -40.f}) {
                    int tx = (int)floorf((player_.b.pos.x + dx) / TILE), ty = (int)floorf((player_.b.pos.y - 1) / TILE);
                    if (level_.standable(tx, ty)) { dropGold(sf::Vector2f(player_.b.pos.x + dx, player_.b.pos.y), 7); break; }
                }
            }
        }
        // equipo-*.cfg con el piloto: una pieza de cada ranura y pergaminos a la mochila; se los pone uno a uno con la
        // mochila abierta, lee los pergaminos y sigue jugando (para verlo y medir la defensa)
        if (testEquip && autoplay && !manual && floor_ == 1 && shopStage_ < 20) {
            shopTestT_ += dt; pad = Pad(); bot.stuckFloor = 0;
            static const int kSeq[] = {ItemHelmet + 3, ItemShirt + 5, ItemGloves + 2, ItemBoots + 6, ItemRing + 1, ItemRing + 9,
                                       ItemAmulet + 4, ItemScrollEnchant};
            if (shopStage_ == 0 && shopTestT_ >= 2) {
                for (int k : kSeq) {
                    Item it; it.kind = k;
                    if (isEquip(k)) {
                        int s = equipSlotOf(k);
                        it.def = s == SlotChest ? 3 : (s == SlotNeck || s == SlotRing1) ? 0 : 1;
                        if (!it.def) { it.attr = k == ItemRing + 1 ? AttrStr : k == ItemRing + 9 ? AttrStr + 5 : AttrStr + 2; it.attrVal = 1; }
                    }
                    give(it);
                }
                invOpen_ = true; invSel_ = NumSlots; shopStage_ = 1;
                LOGI("[equipo] prueba: %u objetos en la mochila, defensa %d, vida %d/%d", (unsigned)inv_.size(), player_.defense, player_.hp, player_.maxHp);
            } else if (shopStage_ >= 1 && shopStage_ <= 8 && shopTestT_ >= 2 + 1.2f * shopStage_) {
                invSel_ = NumSlots; useSlot(0); shopStage_++;   // ponerse la primera (y al final leer el de encantar)
            } else if (shopStage_ == 9 && shopTestT_ >= 14) {
                invOpen_ = false;
                for (int k : {ItemScrollReveal, ItemScrollJump, ItemScrollChaos, ItemScrollTeleport}) { Item it; it.kind = k; give(it); }
                shopStage_ = 10;
            } else if (shopStage_ >= 10 && shopStage_ <= 13 && shopTestT_ >= 15 + 2.f * (shopStage_ - 10)) {
                useSlot(0); shopStage_++;
                if (shopStage_ == 14) { shopStage_ = 20; LOGI("[equipo] prueba: hecha, defensa %d", player_.defense); }
            }
        }
        if (stepInventory()) pad = Pad();   // mochila abierta: el jugador se queda quieto
        prevAttackTest_ = pad.attack;
        player_.step(level_, pad, f);
        stepItems(f, pad, autoplay && !manual);
        if (player_.castNow) { player_.castNow = false; castSpell(); }
        if (healFxT_ > 0) healFxT_ -= f;
        if (player_.fizzle) { player_.fizzle = false; noCharges++; noManaS_.play(); say("La varita no tiene cargas"); }
        if (player_.noMana) { player_.noMana = false; noManaTries++; noManaS_.play(); say("No tienes mana suficiente"); }
        if (player_.shot.want) {
            player_.shot.want = false;
            fire(player_.shot.kind, player_.shot.pos, player_.shot.vel, player_.shot.minD, player_.shot.maxD, TeamPlayer, player_.shot.kb);
        }
        if (player_.justJumped) jump_.play();
        if (player_.justLanded) land_.play();
        if (player_.justSwung) swing_.play();
        stepEnemies(f);
        // pinchos: al pisarlos cayendo
        int stx = (int)floorf(player_.b.pos.x / TILE), sty = (int)floorf((player_.b.pos.y - 2) / TILE);
        if (level_.spikes(stx, sty) && player_.b.vel.y >= 0) hurtPlayer(20, player_.b.pos.x - (player_.facingLeft ? -1 : 1));   // provisional
        // Teletransporte a la salida o a la entrada, esté donde esté el jugador (como el recorrido de Valdis). La
        // entrada y la salida son las del original: un suelo dentro de la sala marcada como entrada (clave 256|lados)
        // y otro en la marcada como salida (512|lados), igual que LevelGenerator::addStartAndGoal. Al llegar a la
        // salida se pasa al piso siguiente por el camino normal, y el jugador aparece en su entrada.
        bool tourDue = tourSecs > 0 && floorT_ >= tourSecs;
        if ((select && !prevSelect_) || tourDue) {
            bool back = select && pad.down;
            LOGI("[recorrido] piso %u: a la %s tras %.1f s (desde x %.0f y %.0f), vida %d/%d, bajas %u", floor_,
                 back ? "entrada" : "salida", floorT_, player_.b.pos.x, player_.b.pos.y, player_.hp, player_.maxHp, kills);
            player_.b.pos = back ? level_.spawn() : level_.exit();
            player_.b.vel = sf::Vector2f(0, 0); player_.climbing = false;
            if (back) bot.plan(level_, player_.b.pos, level_.exit());
            if (tourDue && bossAlive()) floorT_ = 0;   // salida cerrada por el jefe: volver a probar al cabo de tourSecs
        }
        sf::Vector2f d = player_.b.pos - level_.exit();
        if (fabsf(d.x) < 10 && fabsf(d.y) < 16 && !bossAlive()) {   // con el jefe vivo, la salida está cerrada
            floorsCleared++;
            LOGI("partida: piso %u superado en %.1f s, vida %d/%d, bajas %u, golpes %u", floor_, floorT_, player_.hp,
                 player_.maxHp, kills, hitsTaken);
            int hp = player_.hp;
            newFloor();
            player_.hp = hp;
        }
        if (start && !prevStart_) newFloor();
        if (autoplay && bot.stuckFloor >= 6 && !(testBoss && bossAlive())) {   // jefe-*.cfg: no abandonar al jefe
            LOGI("[piloto] piso %u abandonado tras %u atascos (fallo del piloto o del generador provisional)", floor_, bot.stuckFloor);
            int hp = player_.hp; newFloor(); player_.hp = hp;
        }
        if (player_.b.pos.y > level_.h() * TILE + 64) player_.reset(level_.spawn());
    }
    prevX_ = x; prevStart_ = start; prevSelect_ = select;
    logicMs = (logNowUs() - t0) / 1e3f;

    uint64_t t1 = logNowUs();
    window.clear(sf::Color(12, 10, 18));
    sf::View ui(sf::FloatRect(0, 0, 480, 272));
    auto centered = [&](const char* s, float y, sf::Color c) {
        text_.setString(s); text_.setFillColor(c);
        sf::FloatRect b = text_.getLocalBounds();
        text_.setOrigin(roundf(b.left + b.width / 2), 0); text_.setPosition(240, y);
        window.draw(text_);
    };
    if (state_ == Title) {
        window.setView(ui);
        sf::Sprite s(title_);
        s.setOrigin(title_.getSize().x / 2.f, title_.getSize().y / 2.f);
        s.setPosition(240, 110);
        window.draw(s);
        centered(roomsReady() ? (autoplay ? "Piloto automatico: empieza solo" : "Pulsa X para jugar (prototipo)") : "Cargando salas...",
                 200, sf::Color(230, 210, 160, (uint8_t)(160 + 95 * sinf(titleT_ * 4))));
        char cl[64]; snprintf(cl, sizeof cl, "<  %s  >", classDef(playerClass).name);
        centered(cl, 216, sf::Color(230, 210, 160));
    } else {
        float lw = level_.w() * TILE, lh = level_.h() * TILE;
        float cx = std::max(240.f, std::min(lw - 240.f, player_.b.pos.x));
        float cy = std::max(136.f, std::min(lh - 136.f, player_.b.pos.y - 16));
        view_ = sf::View(sf::Vector2f(roundf(cx), roundf(cy)), sf::Vector2f(480, 272));
        window.setView(view_);
        sf::FloatRect vr(cx - 240, cy - 136, 480, 272);
        level_.drawLayers(window, vr, 0, 3);
        level_.drawSpikes(window, vr);
        drawFrame(window, assets().exitDoor, 16, 16, (int)(floorT_ * 8) % 2, level_.exit(), false,
                  bossAlive() ? sf::Color(255, 90, 90) : sf::Color::White);   // roja: cerrada hasta derrotar al jefe
        drawItems();
        drawEnemies();
        player_.draw(window);
        if (healFxT_ > 0)   // varita de curar: la bola de luz sobre el jugador (fx/healball.png, 4 de 16 px)
            drawFrame(window, assets().get("gfx/fx/healball.png"), 16, 16, (int)((40 - healFxT_) / 5), player_.b.pos - sf::Vector2f(0, 4), false);
        if (showHitboxes) drawHitboxes();
        level_.drawWater(window, vr, floorT_);
        level_.drawLayers(window, vr, 4, 4);
        window.setView(ui);
        // vida: barra (100 puntos del caballero) con la cifra en el texto
        {
            sf::RectangleShape back(sf::Vector2f(54, 7)); back.setPosition(6, 6);
            back.setFillColor(sf::Color(60, 30, 35)); back.setOutlineColor(sf::Color(20, 10, 10)); back.setOutlineThickness(1);
            window.draw(back);
            float frac = std::max(0, player_.hp) / (float)player_.maxHp;
            sf::RectangleShape bar(sf::Vector2f(54 * frac, 7)); bar.setPosition(6, 6); bar.setFillColor(sf::Color(220, 40, 50));
            window.draw(bar);
            if (player_.maxMp > 0) {   // maná: barra azul debajo
                sf::RectangleShape mb(sf::Vector2f(54 * player_.mp / player_.maxMp, 2)); mb.setPosition(6, 14);
                mb.setFillColor(sf::Color(70, 120, 235)); window.draw(mb);
            }
        }
        // vida del jefe: barra abajo, con su nombre
        for (auto& e : enemies_) {
            if (e.kind < FirstBoss || e.deadT >= 0 || !e.awake || e.state == 0) continue;
            sf::RectangleShape back(sf::Vector2f(200, 5)); back.setPosition(140, 258);
            back.setFillColor(sf::Color(40, 20, 25)); back.setOutlineColor(sf::Color(10, 5, 5)); back.setOutlineThickness(1);
            window.draw(back);
            sf::RectangleShape bar(sf::Vector2f(200 * std::max(0, e.hp) / (float)e.maxHp, 5)); bar.setPosition(140, 258);
            bar.setFillColor(sf::Color(200, 60, 40)); window.draw(bar);
            // la fuente (Tiny_04b) no tiene letras con tilde: el nombre, sin ellas
            std::string nm;
            for (const char* c = monsterDef(e.kind).name; *c; c++) {
                if ((uint8_t)c[0] == 0xC3 && c[1]) { c++; uint8_t u = (uint8_t)*c; nm += u == 0xA1 ? 'a' : u == 0xA9 ? 'e' : u == 0xAD ? 'i' : u == 0xB3 ? 'o' : u == 0xBA ? 'u' : u == 0xB1 ? 'n' : '?'; }
                else nm += *c;
            }
            text_.setString(nm); text_.setFillColor(sf::Color(230, 210, 160));
            sf::FloatRect tb = text_.getLocalBounds(); text_.setOrigin(roundf(tb.left + tb.width / 2), 0); text_.setPosition(240, 247);
            window.draw(text_);
            break;
        }
        // minimapa (RenderTexture): esquina superior derecha, con el jugador y la salida encima
        if (showMinimap && minimapOk_) {
            float mx = 480 - level_.w() - 4, my = 4;
            sf::Sprite m(minimap_.getTexture()); m.setPosition(mx, my); window.draw(m);
            sf::RectangleShape dot(sf::Vector2f(2, 2));
            dot.setFillColor(sf::Color(90, 220, 255));
            dot.setPosition(mx + floorf(level_.exit().x / TILE) - 0.5f, my + floorf((level_.exit().y - 1) / TILE) - 0.5f); window.draw(dot);
            if (revealed_) {   // pergamino de revelar: cofres cerrados (oro), objetos (blanco) y tienda (verde)
                auto mark = [&](sf::Vector2f p, sf::Color c) {
                    dot.setFillColor(c); dot.setPosition(mx + floorf(p.x / TILE) - 0.5f, my + floorf((p.y - 1) / TILE) - 0.5f); window.draw(dot);
                };
                for (auto& c : chests_) if (!c.open) mark(c.pos, sf::Color(250, 200, 60));
                for (auto& it : items_) if (it.price == 0) mark(it.b.pos, sf::Color(240, 240, 240));
                if (shopOn_) mark(keeper_, sf::Color(90, 230, 90));
            }
            if (((int)(floorT_ * 4)) % 2 == 0) {
                dot.setFillColor(sf::Color(255, 255, 120));
                dot.setPosition(mx + floorf(player_.b.pos.x / TILE) - 0.5f, my + floorf((player_.b.pos.y - 1) / TILE) - 0.5f); window.draw(dot);
            }
        }
        char buf[128];
        snprintf(buf, sizeof buf, "%d/%d   Piso %u   Bajas %u   Enemigos %u%s", std::max(0, player_.hp), player_.maxHp, floor_, kills, enemiesAlive(), autoplay ? "   [piloto]" : "");
        text_.setString(buf); text_.setFillColor(sf::Color(230, 210, 160)); text_.setOrigin(0, 0); text_.setPosition(66, 4);
        window.draw(text_);
        snprintf(buf, sizeof buf, "%s - %s%s%s   Def %d   Mana %d/%d", classDef(player_.cls).name, player_.weapon ? player_.weapon->name.c_str() : "-",
                 player_.weaponPlus ? (" +" + std::to_string(player_.weaponPlus)).c_str() : "",
                 player_.charges >= 0 ? (" (" + std::to_string(player_.charges) + ")").c_str() : "", player_.defense,
                 (int)player_.mp, player_.maxMp);
        text_.setString(buf); text_.setPosition(6, 16); window.draw(text_);
        drawInventory();
        if (state_ == Dead) {
            sf::RectangleShape veil(sf::Vector2f(480, 272)); veil.setFillColor(sf::Color(0, 0, 0, 150)); window.draw(veil);
            centered("HAS MUERTO", 120, sf::Color(220, 60, 60));
            if (deadT_ > 2.5f) centered("X: empezar de nuevo", 140, sf::Color(230, 210, 160));
        }
    }
    if (debugOverlay) debugOverlay();   // pruebas (p. ej. imágenes del ResourceManager)
    drawMs = (logNowUs() - t1) / 1e3f;
    uint64_t t2 = logNowUs();
    window.display();
    swapMs = (logNowUs() - t2) / 1e3f;
}

}  // namespace proto
