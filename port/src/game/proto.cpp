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
                       {&a.mimicActive, "gfx/monster/mimic/mimic_active.png"}, {&a.mimicHurt, "gfx/monster/mimic/mimic_hurt.png"}});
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
struct RoomVariant { std::vector<Tile> t; };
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
    auto variants = [&](int r) -> const std::vector<RoomVariant>* {
        auto it = table.find(keyOf(r));
        if (it == table.end() || it->second.empty()) it = table.find(mask[r]);
        if (it == table.end() || it->second.empty()) it = table.find(0);
        return it == table.end() ? nullptr : &it->second;
    };
    auto stamp = [&](int r) {
        const auto* vs = variants(r);
        Tile* dst = &t_[(r / gw) * ROOM_H * w_ + (r % gw) * ROOM_W];
        if (!vs) { for (int y = 0; y < ROOM_H; y++) for (int x = 0; x < ROOM_W; x++) { dst[y * w_ + x] = Tile(); dst[y * w_ + x].type = Solid; } return; }
        const RoomVariant& v = (*vs)[pick[r] % vs->size()];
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
        if (prev[gc.y * w_ + gc.x] != -2) return true;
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
static const float GRAV = 0.16f, JUMP = 3.5f, MAXFALL = 4.0f, MAXRUN = 1.5f, LADDER = 0.8f;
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
    // Golpe: guion "player-swing" con la espada, de attacks.json (motor propio, hito 3). attackT = frames desde el inicio.
    if (pad.attack && !attackHeld && attackT < 0) {
        const game::AttackScript* swingScript = game::gameData().attack("player-swing");
        const game::WeaponDef* sword = game::gameData().weapon("sword");
        if (swingScript) { atk.start(swingScript, sword, facingLeft); attackT = 0; attackId++; justSwung = true; }
    }
    attackHeld = pad.attack;
    if (atk.running()) { atk.step(f); attackT = atk.running() ? atk.time() : -1; }
    // Escaleras (tesela 3): arriba/abajo para agarrarse; sin gravedad mientras se sube; salto para soltarse.
    int lx = (int)floorf(b.pos.x / TILE), lyFeet = (int)floorf((b.pos.y - 1) / TILE), lyBelow = (int)floorf((b.pos.y + 1) / TILE);
    bool onLadder = lv.ladder(lx, lyFeet) || lv.ladder(lx, (int)floorf((b.pos.y - 8) / TILE));
    bool ladderBelow = lv.ladder(lx, lyBelow);
    if (!climbing && ((pad.up && onLadder) || (pad.down && ladderBelow && b.onGround)) && attackT < 0) {
        climbing = true; b.pos.x = lx * TILE + TILE / 2.f; if (pad.down) b.pos.y += 2;
    }
    if (climbing) {
        b.vel.x = 0;
        b.vel.y = pad.up ? -LADDER : pad.down ? LADDER : 0.f;
        bool still = lv.ladder(lx, (int)floorf((b.pos.y - 1) / TILE)) || lv.ladder(lx, (int)floorf((b.pos.y - 8) / TILE));
        if (justJumped || !still) { climbing = false; if (!still && pad.up) b.vel.y = -1.5f; }
    } else b.vel.y = std::min(MAXFALL, b.vel.y + GRAV * f);
    bool was = b.onGround;
    b.move(lv, f, drop || (climbing && pad.down));
    if (climbing && b.onGround && pad.down) climbing = false;
    if (b.onGround && !was) justLanded = true;
    animT += f * (fabsf(b.vel.x) > 0.05f ? fabsf(b.vel.x) : 0.f);
    idleT += f;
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
    if (atk.running()) {
        // quien ataca: fotograma del guion; el arma: su sprite de la hoja, girado en la empuñadura
        const game::AttackScript* sc = atk.script();
        drawFrame(rt, a.swing, sc->wielderW, sc->wielderH, atk.wielderFrame(), b.pos, facingLeft);
        if (const game::WeaponDef* w = atk.weapon()) {
            sf::Vector2f grip; float deg; bool flip;
            atk.weaponPose(b.pos, grip, deg, flip);
            int cols = std::max(1, (int)a.weapons.getSize().x / w->w);
            sf::Sprite ws(a.weapons, sf::IntRect((w->frame % cols) * w->w, (w->frame / cols) * w->h, w->w, w->h));
            ws.setOrigin(w->anchorX * w->w, w->anchorY * w->h);
            ws.setPosition(grip.x, grip.y + 1);
            float d0 = flip ? 180.f - deg : deg;   // giro sin reflejar
            ws.setRotation(flip ? -d0 : d0);
            if (flip) ws.setScale(-1, 1);
            rt.draw(ws);
        }
        return;
    }
    const sf::Texture* tex;
    int frame;
    if (climbing) { tex = &a.climb; frame = (int)(b.pos.y / 4); }
    else if (!b.onGround) { tex = b.vel.y < 0 ? &a.jump : &a.fall; frame = (int)(idleT / 6); }
    else if (fabsf(b.vel.x) > 0.05f) { tex = &a.walk; frame = (int)(animT / 5); }
    else { tex = &a.idle; frame = (int)(idleT / 8); }
    drawFrame(rt, *tex, 24, 24, frame, b.pos, facingLeft);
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
    {"murciélago", 5, 4.5f, 10, 1, 6, 0.8f, nullptr, false, "bat", 4},
    {"goblin", 10, 5, 13, 0, 0, 0.9f, "goblin-stab", true, "goblin", 4},  // solo daña con su ataque
    {"acechador", 6, 6, 6, 3, 6, 0, nullptr, true, "lurker", 2},          // escondido en el suelo; muerde hacia arriba
    {"bombardero", 3, 5, 8, 4, 8, 0, nullptr, true, "divebomber", 2},     // cuelga del techo, cae y explota
    {"mimo", 20, 7, 12, 4, 8, 1.4f, nullptr, true, nullptr, 1},           // cofre que despierta y salta
};
static const char* const kFolder[NumKinds] = {"gfx/monster/rat/", "gfx/monster/slime/", "gfx/monster/bat/",
    "gfx/monster/goblin/", "gfx/monster/lurker/", "gfx/monster/divebomber/", "gfx/monster/mimic/"};

// Píxeles de todas las variantes de los monstruos de la tabla, preparados en el núcleo 1 (hilo de carga): al empezar un
// piso solo queda subirlos a la GPU. Clave: nombre del archivo + variante.
struct VariantPixels { int w = 0, h = 0; std::vector<uint8_t> rgba; };
static std::map<std::pair<std::string, int>, VariantPixels> g_variantPx;
static void prebuildVariants() {
    uint64_t t0 = logNowUs();
    unsigned n = 0;
    for (int k = 0; k < NumKinds; k++) {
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
        Enemy e;
        int totalW = 0;
        for (auto& m : kMonsters) totalW += m.weight;
        int w = (int)(rnd(seed) % (unsigned)totalW), k = 0;
        while (w >= kMonsters[k].weight) w -= kMonsters[k++].weight;
        e.kind = (EnemyKind)k;
        const MonsterDef& md = monsterDef(e.kind);
        e.b.pos = p;
        e.dir = rnd(seed) & 1 ? 1 : -1;
        e.hp = md.hp; e.b.hw = md.hw; e.b.hh = md.hh; e.minDmg = md.minDmg; e.maxDmg = md.maxDmg;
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
    player_.atk.hitPolys(player_.b.pos, hitPolys_, hitShapes_);
    for (auto& e : enemies_) {
        if (fabsf(e.b.pos.x - player_.b.pos.x) > 400 || fabsf(e.b.pos.y - player_.b.pos.y) > 260) continue;  // fuera de la zona activa
        if (e.hurtT > 0) e.hurtT -= f;
        e.anim += f;
        if (e.deadT >= 0) { e.deadT += f; if (e.kind != Bat || e.b.onGround) e.b.vel.x *= 0.8f; e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f); e.b.move(level_, f); continue; }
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
            // provisional (propio): ve al jugador si está cerca y a su altura; lo persigue y le pincha al tenerlo delante
            const MonsterDef& md = monsterDef(e.kind);
            bool sees = fabsf(d.x) < 150 && fabsf(d.y) < 28;
            if (sees && !e.awake) e.awake = true;
            if (e.atkCool > 0) e.atkCool -= f;
            if (e.atk.running()) {
                e.atk.step(f);
                e.b.vel.x *= 0.6f;
            } else if (e.hurtT <= 0) {
                if (e.awake && sees) {
                    e.dir = d.x < 0 ? -1 : 1;
                    if (fabsf(d.x) < 22 && e.atkCool <= 0 && e.b.onGround) {
                        const game::AttackScript* sc = game::gameData().attack(md.attack);
                        if (sc) { e.atk.start(sc, nullptr, e.dir < 0); e.atkDone = false; e.atkCool = showHitboxes ? 0 : 50; monsterSwings++; }
                        e.b.vel.x = 0;
                    } else e.b.vel.x = fabsf(d.x) < 14 ? 0 : md.speed * e.dir;
                } else {
                    e.b.vel.x = 0.5f * md.speed * e.dir;   // patrulla
                    int ahead = (int)floorf((e.b.pos.x + e.dir * (e.b.hw + 1)) / TILE), ty = (int)floorf((e.b.pos.y + 1) / TILE);
                    if (e.b.onGround && !level_.solid(ahead, ty) && !level_.platform(ahead, ty)) e.dir = -e.dir;
                }
                if (e.b.hitWall && e.b.onGround) {
                    if (e.awake && sees) e.b.vel.y = -3.2f; else e.dir = -e.dir;   // salta el escalón o se da la vuelta
                }
            }
            e.b.vel.y = std::min(MAXFALL, e.b.vel.y + GRAV * f);
            e.b.move(level_, f);
            // su ataque contra el jugador: mismas formas de golpe (attacks.json) y misma prueba que el del jugador
            if (e.atk.hitting() && !e.atkDone) {
                e.atk.hitPolys(e.b.pos, mPolys_, mShapes_);
                for (size_t k = 0; k < mPolys_.size(); k++)
                    if (game::polyHitsBox(mPolys_[k], pb)) {
                        const game::HitShape* h = mShapes_[k];
                        // provisional: el guion da 0–1; falta saber cómo se combina con minDamage/maxDamage del goblin
                        int dmg = 1 + h->dmgMin + (int)(rnd(dmgRng_) % (unsigned)(h->dmgMax - h->dmgMin + 1));
                        e.atkDone = true;
                        if (player_.hurtT <= 0) {
                            monsterHits++; monsterDmgMin = std::min(monsterDmgMin, (unsigned)dmg); monsterDmgMax = std::max(monsterDmgMax, (unsigned)dmg);
                        }
                        hurtPlayer(dmg, e.b.pos.x);
                        break;
                    }
            }
            break;
        }
        case Lurker: case DiveBomber: case Mimic: stepSpecial(e, d, pb, f); if (e.deadT >= 0) continue; break;
        default: break;
        }
        // golpe del jugador
        const game::HitShape* hit = nullptr;
        bool hittable = !(e.kind == Lurker && (e.state == 0 || e.state == 4));   // escondido en el suelo
        if (hittable && player_.attacking() && e.lastHit != player_.attackId)
            for (size_t k = 0; k < hitPolys_.size() && !hit; k++)
                if (game::polyHitsBox(hitPolys_[k], e.b.box())) hit = hitShapes_[k];
        if (hit) {
            // daño de la forma que toca (attacks.json); provisional: falta sumar el daño cuerpo a cuerpo del jugador
            int dmg = hit->dmgMin + (int)(rnd(dmgRng_) % (unsigned)(hit->dmgMax - hit->dmgMin + 1));
            e.lastHit = player_.attackId; e.hp -= dmg; e.hurtT = 18; hitE_.play(); lastHitDamage = dmg;
            hitsDealt++; damageDealt += dmg; dmgMinSeen = std::min(dmgMinSeen, (unsigned)dmg); dmgMaxSeen = std::max(dmgMaxSeen, (unsigned)dmg);
            float kb = 2.2f * std::max(0.5f, hit->knockback);   // escala del empuje: provisional
            e.b.vel = sf::Vector2f(player_.facingLeft ? -kb : kb, e.kind == Bat ? -0.5f : -1.6f);
            if (e.kind == Lurker || (e.kind == DiveBomber && e.state == 0)) e.b.vel = {0, 0};   // no se mueven al golpearlos
            if (e.kind == Goblin) gobHurt_.play();
            e.atk.stop(); e.awake = true;   // el golpe interrumpe su ataque
            if (e.hp <= 0) {
                e.deadT = 0; kills++;
                if (e.kind == Slime) die_.play(); else if (e.kind == Bat) batHurt_.play();
            }
        }
        // contacto con el jugador
        bool contact = e.kind != Lurker && e.kind != DiveBomber && !(e.kind == Mimic && e.state < 2);
        if (contact && e.deadT < 0 && e.hurtT <= 0 && e.maxDmg > 0 && pb.intersects(e.b.box()))
            hurtPlayer(e.minDmg + (int)(rnd(dmgRng_) % (unsigned)(e.maxDmg - e.minDmg + 1)), e.b.pos.x);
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
        sf::Color c = e.hurtT > 0 && ((int)e.hurtT / 2) % 2 ? sf::Color(255, 120, 120) : sf::Color::White;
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
        default: break;
        }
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
                                        "sfx/enemy/misc/mimic_awaken1.wav", "sfx/enemy/act1/goblin_hurt.wav"});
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
        {&Game::sGobHurt_, &Game::gobHurt_, "sfx/enemy/act1/goblin_hurt.wav"}};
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
            Enemy e; e.kind = k; e.b.pos = p; e.dir = dx < 0 ? 1 : -1; e.hp = md.hp; e.b.hw = md.hw; e.b.hh = md.hh;
            e.minDmg = md.minDmg; e.maxDmg = md.maxDmg; e.awake = true;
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
    prepareVariants();
    floorT_ = 0;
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
        if (((x && !prevX_) || (autoplay && titleT_ > 2.f)) && roomsReady() && resReady_) { confirm_.play(); state_ = Playing; newFloor(); }
    } else if (state_ == Dead) {
        deadT_ += dt;
        if (deadT_ > 2.5f && ((x && !prevX_) || autoplay)) { state_ = Playing; floor_ = 0; seed_ = fixedSeed ? fixedSeed : restartSeed_; newFloor(); }
    } else {
        floorT_ += dt;
        Pad pad;
        float ax = sf::Joystick::getAxisPosition(0, sf::Joystick::X), ay = sf::Joystick::getAxisPosition(0, sf::Joystick::Y);
        float px = sf::Joystick::getAxisPosition(0, sf::Joystick::PovX), py = sf::Joystick::getAxisPosition(0, sf::Joystick::PovY);
        pad.left = ax < -40 || px < 0; pad.right = ax > 40 || px > 0;
        pad.up = ay < -40 || py < 0; pad.down = ay > 40 || py > 0;
        pad.jump = x; pad.attack = sf::Joystick::isButtonPressed(0, attackButton);   // config.ini [mando] atacar
        bool manual = pad.left || pad.right || pad.jump || pad.attack || pad.down;
        if (autoplay && !manual) pad = bot.drive(level_, player_, enemies_, f);
        if (autoplay && !manual && showHitboxes) pad.attack = !prevAttackTest_;   // cajas: golpe continuo, para verlo
        if (autoplay && !manual && showHitboxes && floorT_ < 30) pad = Pad();       // cajas: quieto 30 s junto a los goblins
        prevAttackTest_ = pad.attack;
        player_.step(level_, pad, f);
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
        }
        sf::Vector2f d = player_.b.pos - level_.exit();
        if (fabsf(d.x) < 10 && fabsf(d.y) < 16) {
            floorsCleared++;
            LOGI("partida: piso %u superado en %.1f s, vida %d/%d, bajas %u, golpes %u", floor_, floorT_, player_.hp,
                 player_.maxHp, kills, hitsTaken);
            int hp = player_.hp;
            newFloor();
            player_.hp = hp;
        }
        if (start && !prevStart_) newFloor();
        if (autoplay && bot.stuckFloor >= 6) {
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
    } else {
        float lw = level_.w() * TILE, lh = level_.h() * TILE;
        float cx = std::max(240.f, std::min(lw - 240.f, player_.b.pos.x));
        float cy = std::max(136.f, std::min(lh - 136.f, player_.b.pos.y - 16));
        view_ = sf::View(sf::Vector2f(roundf(cx), roundf(cy)), sf::Vector2f(480, 272));
        window.setView(view_);
        sf::FloatRect vr(cx - 240, cy - 136, 480, 272);
        level_.drawLayers(window, vr, 0, 3);
        level_.drawSpikes(window, vr);
        drawFrame(window, assets().exitDoor, 16, 16, (int)(floorT_ * 8) % 2, level_.exit(), false);
        drawEnemies();
        player_.draw(window);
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
        }
        // minimapa (RenderTexture): esquina superior derecha, con el jugador y la salida encima
        if (showMinimap && minimapOk_) {
            float mx = 480 - level_.w() - 4, my = 4;
            sf::Sprite m(minimap_.getTexture()); m.setPosition(mx, my); window.draw(m);
            sf::RectangleShape dot(sf::Vector2f(2, 2));
            dot.setFillColor(sf::Color(90, 220, 255));
            dot.setPosition(mx + floorf(level_.exit().x / TILE) - 0.5f, my + floorf((level_.exit().y - 1) / TILE) - 0.5f); window.draw(dot);
            if (((int)(floorT_ * 4)) % 2 == 0) {
                dot.setFillColor(sf::Color(255, 255, 120));
                dot.setPosition(mx + floorf(player_.b.pos.x / TILE) - 0.5f, my + floorf((player_.b.pos.y - 1) / TILE) - 0.5f); window.draw(dot);
            }
        }
        char buf[128];
        snprintf(buf, sizeof buf, "%d/%d   Piso %u   Bajas %u   Enemigos %u%s", std::max(0, player_.hp), player_.maxHp, floor_, kills, enemiesAlive(), autoplay ? "   [piloto]" : "");
        text_.setString(buf); text_.setFillColor(sf::Color(230, 210, 160)); text_.setOrigin(0, 0); text_.setPosition(66, 4);
        window.draw(text_);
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
