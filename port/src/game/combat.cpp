#include "combat.h"
#include "json.h"
#include "../log.h"
#include "../vra.h"
#include <algorithm>
#include <cmath>

namespace game {

GameData& gameData() { static GameData d; return d; }

static float num(const JVal& o, const char* k, float def = 0) { const JVal* v = o.get(k); return v && v->t == JVal::Num ? (float)v->n : def; }
static int inum(const JVal& o, const char* k, int def = 0) { const JVal* v = o.get(k); return v && v->t == JVal::Num ? v->i() : def; }
static bool flag(const JVal& o, const char* k) { const JVal* v = o.get(k); return v && v->t == JVal::Bool && v->b; }
static std::string str(const JVal& o, const char* k) { const JVal* v = o.get(k); return v && v->t == JVal::Str ? v->s : std::string(); }

static void readShapes(const JVal& o, std::vector<HitShape>& out) {
    const JVal* a = o.get("shapes");
    if (!a || a->t != JVal::Arr) return;
    for (auto& s : a->a) {
        if (!flag(s, "enabled")) continue;
        HitShape h;
        h.dmgMin = inum(s, "damage-min"); h.dmgMax = std::max(h.dmgMin, inum(s, "damage-max"));
        h.knockback = num(s, "knockback"); h.stun = num(s, "stun-duration"); h.hitSound = inum(s, "default-hit-sound");
        if (const JVal* vs = s.get("vertices"))
            for (auto& v : vs->a) h.verts.push_back({num(v, "x"), num(v, "y")});
        if (h.verts.size() >= 3) out.push_back(std::move(h));
    }
}

bool GameData::load(Vra& vra) {
    uint64_t t0 = logNowUs();
    std::vector<uint8_t> raw;
    if (!vra.readTail("attacks.json", raw)) { LOGE("[I/O] attacks.json no está en data.vra"); return false; }
    JVal root;
    JParser p((const char*)raw.data(), (const char*)raw.data() + raw.size());
    if (!p.parse(root)) { LOGE("[datos] attacks.json no se pudo leer"); return false; }
    if (const JVal* as = root.get("attack-scripts"))
        for (auto& o : as->a) {
            AttackScript s;
            s.name = str(o, "name"); s.wielderSprite = str(o, "weilder-sprite-name");
            s.wielderW = inum(o, "weilder-sprite-width"); s.wielderH = inum(o, "weilder-sprite-height");
            s.anchorX = num(o, "weilder-anchor-x", 0.5f); s.anchorY = num(o, "weilder-anchor-y", 1);
            s.overhead = flag(o, "is-overhead-swing");
            s.bowDraw = inum(o, "bow-draw-frames"); s.manualStop = flag(o, "manual-attack-stop");
            s.overlay = str(o, "weilder-overlay-sprite-name");
            s.aimArm = str(o, "aim-arm-sprite-name"); s.aimArmW = inum(o, "aim-arm-sprite-width"); s.aimArmH = inum(o, "aim-arm-sprite-height");
            s.aimArmAX = num(o, "aim-arm-anchor-x", 0.5f); s.aimArmAY = num(o, "aim-arm-anchor-y", 0.5f);
            if (const JVal* ks = o.get("keyframes"))
                for (auto& k : ks->a) {
                    KeyFrame f;
                    f.hits = flag(k, "enabled"); f.charge = flag(k, "isChargeFrame");
                    f.frames = std::max(1, inum(k, "frames", 1)); f.wielderFrame = inum(k, "weilder-sprite-frame");
                    f.ox = num(k, "origin-x"); f.oy = num(k, "origin-y"); f.deg = num(k, "origin-degrees");
                    f.durFactor = num(k, "weapon-duration-factor", 1);
                    f.scaleX = num(k, "weapon-gfx-scale-x", 1); f.scaleY = num(k, "weapon-gfx-scale-y", 1);
                    f.projX = num(k, "projectile-mid-x"); f.projY = num(k, "projectile-mid-y");
                    f.aimX = num(k, "aim-origin-x"); f.aimY = num(k, "aim-origin-y");
                    readShapes(k, f.shapes);
                    s.keys.push_back(std::move(f));
                }
            if (!s.keys.empty()) attacks_.push_back(std::move(s));
        }
    if (const JVal* ws = root.get("weapon-properties"))
        for (auto& o : ws->a) {
            WeaponDef w;
            w.name = str(o, "name"); w.sheet = str(o, "sprite-sheet-name");
            w.frame = inum(o, "sprite-frame"); w.w = inum(o, "sprite-width"); w.h = inum(o, "sprite-height");
            w.anchorX = num(o, "sprite-anchor-x"); w.anchorY = num(o, "sprite-anchor-y");
            w.perFrame = std::max(1, inum(o, "per-frame-duration", 1)); w.heavy = flag(o, "heavy");
            w.type = inum(o, "type-flags"); w.wandFlags = inum(o, "wand-type-flags"); w.rodFlags = inum(o, "rod-type-flags");
            w.projMin = inum(o, "projectile-damage-min"); w.projMax = std::max(w.projMin, inum(o, "projectile-damage-max"));
            w.projKnock = num(o, "projectile-knockback");
            readShapes(o, w.shapes);
            weapons_.push_back(std::move(w));
        }
    LOGP("attacks.json: %u guiones de ataque, %u armas en %.0f ms", (unsigned)attacks_.size(), (unsigned)weapons_.size(),
         (logNowUs() - t0) / 1e3);
    return !attacks_.empty();
}

const AttackScript* GameData::attack(const std::string& n) const {
    for (auto& a : attacks_) if (a.name == n) return &a;
    return nullptr;
}
const WeaponDef* GameData::weapon(const std::string& n) const {
    for (auto& w : weapons_) if (w.name == n) return &w;
    return nullptr;
}

const AttackScript* GameData::scriptFor(const WeaponDef& w) const {
    if (w.type & (W_WAND | W_ROD)) return nullptr;
    if (w.type & W_BOW) return attack("player-draw-bow");
    if (w.type & W_XBOW) return attack("player-draw-xbow");
    if (w.type & W_CQC) return attack("player-cqc-up");
    if ((w.type & W_DAGGER) || w.name.compare(0, 5, "spear") == 0) return attack("player-stab");
    if (w.heavy) return attack("player-heavy-swing");
    return attack("player-swing");
}

bool polyHitsBox(const std::vector<sf::Vector2f>& poly, const sf::FloatRect& box) {
    if (poly.size() < 3) return false;
    float x0 = box.left, y0 = box.top, x1 = box.left + box.width, y1 = box.top + box.height;
    // ejes de la caja
    float minX = poly[0].x, maxX = poly[0].x, minY = poly[0].y, maxY = poly[0].y;
    for (auto& v : poly) { minX = std::min(minX, v.x); maxX = std::max(maxX, v.x); minY = std::min(minY, v.y); maxY = std::max(maxY, v.y); }
    if (maxX < x0 || minX > x1 || maxY < y0 || minY > y1) return false;
    // ejes del polígono (normales de sus lados)
    const sf::Vector2f corners[4] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    for (size_t i = 0; i < poly.size(); i++) {
        sf::Vector2f a = poly[i], b = poly[(i + 1) % poly.size()];
        sf::Vector2f n(b.y - a.y, a.x - b.x);
        float pmin = 1e9f, pmax = -1e9f, bmin = 1e9f, bmax = -1e9f;
        for (auto& v : poly) { float d = v.x * n.x + v.y * n.y; pmin = std::min(pmin, d); pmax = std::max(pmax, d); }
        for (auto& c : corners) { float d = c.x * n.x + c.y * n.y; bmin = std::min(bmin, d); bmax = std::max(bmax, d); }
        if (pmax < bmin || bmax < pmin) return false;
    }
    return true;
}

// ---------------- Attack ----------------
void Attack::start(const AttackScript* s, const WeaponDef* w, bool left) {
    s_ = s; w_ = w; left_ = left; key_ = 0; t_ = 0; inKey_ = 0; serial_++;
}

int Attack::duration(int k) const {
    const KeyFrame& f = s_->keys[k];
    if (!w_) return f.frames;
    return std::max(1, (int)lroundf(w_->perFrame * f.durFactor));
}

float Attack::total() const {
    if (!s_) return 0;
    float t = 0;
    for (size_t k = 0; k < s_->keys.size(); k++) t += duration((int)k);
    return t;
}

bool Attack::drawn() const { return s_ && s_->manualStop && hold_ && s_->bowDraw > 0 && key_ >= s_->bowDraw - 1; }
float Attack::charge() const {
    if (!s_ || s_->bowDraw <= 0) return 1;
    float need = 0;
    for (int k = 0; k < s_->bowDraw && k < (int)s_->keys.size(); k++) need += duration(k);
    return std::min(1.f, t_ / std::max(1.f, need));
}

void Attack::step(float f) {
    if (!s_) return;
    if (drawn()) { inKey_ = 0; return; }   // tenso: esperar a soltar
    t_ += f; inKey_ += f;
    while (s_ && inKey_ >= duration(key_)) {
        inKey_ -= duration(key_);
        if (++key_ >= (int)s_->keys.size()) s_ = nullptr;
    }
}

bool Attack::hitting() const { return s_ && s_->keys[key_].hits; }
int Attack::wielderFrame() const { return s_ ? s_->keys[key_].wielderFrame : 0; }

void Attack::weaponPose(sf::Vector2f feet, sf::Vector2f& grip, float& deg, bool& flip) const {
    flip = left_;
    if (!s_) { grip = feet; deg = 0; return; }
    // interpolación lineal hacia el fotograma clave siguiente (provisional)
    const KeyFrame& a = s_->keys[key_];
    const KeyFrame& b = s_->keys[std::min(key_ + 1, (int)s_->keys.size() - 1)];
    float u = std::min(1.f, inKey_ / duration(key_));
    float ox = a.ox + (b.ox - a.ox) * u, oy = a.oy + (b.oy - a.oy) * u;
    float dd = fmodf(b.deg - a.deg + 540.f, 360.f) - 180.f;   // giro por el lado corto
    float d = a.deg + dd * u;
    grip = sf::Vector2f(feet.x + (left_ ? -ox : ox), feet.y + oy);
    deg = left_ ? 180.f - d : d;   // reflejo en x: el ángulo se refleja
}

void Attack::hitPolys(sf::Vector2f feet, std::vector<std::vector<sf::Vector2f>>& polys, std::vector<const HitShape*>& shapes,
                      bool always) const {
    polys.clear(); shapes.clear();
    if (!s_ || (!always && !hitting())) return;
    sf::Vector2f grip; float deg; bool flip;
    weaponPose(feet, grip, deg, flip);
    // el ángulo ya va reflejado; las formas se giran sin reflejar y luego se reflejan en y si miran a la izquierda,
    // para que un arma asimétrica no quede al revés
    float r = (flip ? 180.f - deg : deg) * 3.14159265f / 180.f, c = cosf(r), s = sinf(r);
    auto put = [&](const HitShape& h) {
        std::vector<sf::Vector2f> p;
        for (auto& v : h.verts) {
            float x = v.x * c - v.y * s, y = v.x * s + v.y * c;
            p.push_back(sf::Vector2f(grip.x + (flip ? -x : x), grip.y + y));
        }
        polys.push_back(std::move(p)); shapes.push_back(&h);
    };
    if (w_) for (auto& h : w_->shapes) put(h);
    for (auto& h : s_->keys[key_].shapes) put(h);
}

}  // namespace game
