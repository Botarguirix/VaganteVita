// Varitas, varas, maná y el tendero enfadado (código propio). Del original salen los nombres y tipos de attacks.json
// (wand-fire, wand-ice, wand-lightning, wand-poison, wand-heal, wand-dig, wand-blink, wand-chaos, wand-broken; rod-magic,
// rod-spacer, rod-wave), que las varitas tienen cargas (Weapon::wandCharges), el maná del jugador, que el tendero se
// enfada (ShopKeeper::angry, wasJustHurtAngry) y suelta oro (goldDropMin/Max), y los sprites y sonidos de data.vra.
// Todo lo demás es provisional, sin medir: daños, duración de los estados, cargas, coste y recuperación del maná, y
// cómo se comporta el tendero.
#include "proto.h"
#include "../log.h"
#include <algorithm>
#include <cmath>

namespace proto {
namespace {
uint32_t rnd(uint32_t& s) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
const float kGrav = 0.16f, kMaxFall = 4.0f;   // los mismos que el jugador (proto.cpp)
enum Fx { FxRod, FxFire, FxIce, FxElec, FxPoison, FxHeal, FxDig, FxBlink, FxChaos, FxMagic, FxBroken };
}

const char* Game::spellName(int fx) {
    static const char* const k[] = {"vara", "fuego", "hielo", "rayo", "veneno", "curar", "cavar", "salto", "caos", "magia", "rota"};
    return fx >= 0 && fx <= FxBroken ? k[fx] : "?";
}

// Al soltar el hechizo (Player::step pone castNow): el efecto según el nombre del arma en la mano.
void Game::castSpell() {
    const game::WeaponDef* w = player_.weapon;
    if (!w) return;
    const std::string& n = w->name;
    int fx = n.compare(0, 3, "rod") == 0 ? FxRod : n == "wand-fire" ? FxFire : n == "wand-ice" ? FxIce
           : n == "wand-lightning" ? FxElec : n == "wand-poison" ? FxPoison : n == "wand-heal" ? FxHeal
           : n == "wand-dig" ? FxDig : n == "wand-blink" ? FxBlink : n == "wand-chaos" ? FxChaos
           : n == "wand-broken" ? FxBroken : FxMagic;
    if (fx == FxChaos) {   // caos: otra varita al azar
        spellUses[FxChaos]++;
        static const int kAny[] = {FxFire, FxIce, FxElec, FxPoison, FxHeal, FxDig, FxBlink};
        fx = kAny[rnd(dmgRng_) % 7];
    }
    float dir = player_.facingLeft ? -1.f : 1.f;
    // caja del hechizo de 24 px de alto, de los pies a la cabeza: también da a las ratas (provisional)
    sf::Vector2f at = player_.b.pos + sf::Vector2f(dir * 10, -1);
    size_t before = shots_.size();
    int in = player_.stat(AttrStr + 5) / 3, p = player_.weaponPlus;   // daño: base + INT/3 + encantamiento
    std::string what;
    switch (fx) {
    case FxRod:
        fire(n == "rod-spacer" ? ShotSpacer : n == "rod-wave" ? ShotWave : ShotRod, at, sf::Vector2f(dir * 3.f, 0), 2 + in + p, 4 + in + p, TeamPlayer, 0.5f);
        break;
    case FxFire: fire(ShotFire, at, sf::Vector2f(dir * 3.f, 0), 3 + in + p, 5 + in + p, TeamPlayer, 0.5f); break;
    case FxIce: fire(ShotIce, at, sf::Vector2f(dir * 3.5f, 0), 2 + in + p, 3 + in + p, TeamPlayer, 0.2f); break;
    case FxElec: fire(ShotElec, at, sf::Vector2f(dir * 6.f, 0), 3 + in + p, 6 + in + p, TeamPlayer, 0.3f); break;
    case FxPoison: fire(ShotPoison, at, sf::Vector2f(dir * 2.5f, 0), 1 + p, 2 + p, TeamPlayer, 0.1f); break;
    case FxHeal: {
        int h = 10 + 2 * player_.stat(AttrStr + 5), before = player_.hp;
        player_.hp = std::min(player_.maxHp, player_.hp + h);
        healFxT_ = 40; drinkS_.play();
        what = " +" + std::to_string(player_.hp - before) + " de vida";
        break;
    }
    case FxDig:
        fire(ShotDig, at, sf::Vector2f(dir * 4.f, 0), 1 + p, 2 + p, TeamPlayer, 0.3f);
        shots_.back().left = 6;   // rompe hasta 6 teselas (provisional)
        break;
    case FxBlink: blink(dir); break;
    case FxBroken: what = " (no pasa nada)"; break;
    default: fire(ShotMagic, at, sf::Vector2f(dir * 3.f, 0), 2 + in + p, 4 + in + p, TeamPlayer, 0.5f); break;
    }
    if (shots_.size() > before) shots_.back().b.hh = 12;
    spellUses[fx]++;
    LOGI("hechizo: %s -> %s%s (cargas %d, maná %.0f/%d, x %.0f y %.0f)", n.c_str(), spellName(fx), what.c_str(),
         player_.charges, player_.mp, player_.maxMp, player_.b.pos.x, player_.b.pos.y);
}

// Varita de salto: hasta 6 teselas hacia delante, al sitio libre más lejano (atraviesa paredes).
void Game::blink(float dir) {
    Body& b = player_.b;
    for (float d = 96; d >= 16; d -= 4) {
        sf::Vector2f p(b.pos.x + dir * d, b.pos.y);
        int x0 = (int)floorf((p.x - b.hw) / TILE), x1 = (int)floorf((p.x + b.hw) / TILE);
        int y0 = (int)floorf((p.y - b.hh) / TILE), y1 = (int)floorf((p.y - 0.5f) / TILE);
        bool free = true;
        for (int y = y0; y <= y1 && free; y++)
            for (int x = x0; x <= x1 && free; x++) free = !level_.solid(x, y);
        if (!free) continue;
        LOGI("hechizo: salto de %.0f px (x %.0f -> %.0f)", d, b.pos.x, p.x);
        b.pos = p; b.vel = sf::Vector2f(0, 0); player_.climbing = false;
        bot.plan(level_, b.pos, level_.exit());
        return;
    }
    LOGI("hechizo: salto sin sitio libre delante");
}

// Al tocar un disparo del jugador: fuego quema, hielo congela, veneno envenena, rayo salta a otro monstruo cercano.
void Game::shotEffect(Shot& s, Enemy& e, int dmg) {
    bool boss = e.kind >= FirstBoss;
    switch (s.kind) {
    case ShotFire: e.burnT = 180; statusHits++; break;
    case ShotIce: e.frozenT = boss ? 40.f : 120.f; statusHits++; break;
    case ShotPoison: e.poisonT = 300; statusHits++; break;
    case ShotElec: {
        Enemy* best = nullptr; float bd = 80 * 80;
        for (auto& o : enemies_) {
            if (&o == &e || !hittable(o)) continue;
            sf::Vector2f d = o.b.pos - e.b.pos;
            float d2 = d.x * d.x + d.y * d.y;
            if (d2 < bd) { bd = d2; best = &o; }
        }
        if (best) { strike(s, *best, dmg, 0.2f); chains++; }
        break;
    }
    default: break;
    }
}

// Estados de las varitas. Quemado: 1 de daño cada medio segundo; envenenado: cada 0,75 s; congelado: quieto.
bool Game::stepStatus(Enemy& e, float f) {
    if (e.burnT > 0 || e.poisonT > 0) {
        e.dotT += f;
        if (e.dotT >= (e.burnT > 0 ? 30.f : 45.f)) {
            e.dotT = 0; statusTicks++;
            e.hp -= 1; damageDealt++; e.hurtT = std::max(e.hurtT, 6.f);
            if (e.hp <= 0) hurtEnemy(e, 0, 0, 0, true);   // muere por el camino normal (botín, registro)
        }
        e.burnT = std::max(0.f, e.burnT - f); e.poisonT = std::max(0.f, e.poisonT - f);
        if (e.deadT >= 0) return false;
    }
    if (e.frozenT <= 0) return false;
    e.frozenT -= f;
    e.b.vel.x = 0;
    bool floats = e.kind == Bat || e.kind == Dragon || e.kind == Worm || e.kind == Lurker || (e.kind == DiveBomber && e.state == 0);
    e.b.vel.y = floats ? 0 : std::min(kMaxFall, e.b.vel.y + kGrav * f);
    e.b.move(level_, f);
    return true;
}

// El tendero enfadado: persigue al jugador, salta escalones y dispara tres perdigones cuando lo tiene a tiro.
void Game::stepKeeper(Enemy& e, sf::Vector2f d, float f) {
    const MonsterDef& md = monsterDef(ShopKeeper);
    if (e.atkCool > 0) e.atkCool -= f;
    if (e.state == 1) {   // apunta
        e.stateT += f; e.b.vel.x *= 0.7f;
        if (e.stateT >= 24) {
            sf::Vector2f from = e.b.pos + sf::Vector2f(e.dir * 8.f, -9.f);
            for (int k = -1; k <= 1; k++) fire(ShotPellet, from, sf::Vector2f(e.dir * 4.f, k * 0.5f), 3, 6, TeamMonster, 0);
            keeperShots += 3; e.state = 0; e.atkCool = 90; swing_.play();
        }
    } else if (e.hurtT <= 0) {
        e.dir = d.x < 0 ? -1 : 1;
        if (fabsf(d.y) < 24 && fabsf(d.x) < 150 && fabsf(d.x) > 30 && e.atkCool <= 0 && e.b.onGround) { e.state = 1; e.stateT = 0; }
        else e.b.vel.x = fabsf(d.x) < 10 ? 0 : md.speed * e.dir;
        if (e.b.onGround && (e.b.hitWall || (d.y < -40 && fabsf(d.x) < 48))) e.b.vel.y = -3.6f;
    }
    e.b.vel.y = std::min(kMaxFall, e.b.vel.y + kGrav * f);
    e.b.move(level_, f);
}

// Robo o golpe: el tendero de la tienda pasa a ser un monstruo, y lo que queda en los pedestales ya no tiene precio.
void Game::angerKeeper(const char* why) {
    if (!shopOn_ || keeperAngry_) return;
    keeperAngry_ = true; keeperAngered++; keeperS_.play();
    const MonsterDef& md = monsterDef(ShopKeeper);
    Enemy e; e.kind = ShopKeeper; e.b.pos = keeper_;
    e.hp = e.maxHp = md.hp; e.b.hw = md.hw; e.b.hh = md.hh; e.minDmg = md.minDmg; e.maxDmg = md.maxDmg;
    e.awake = true; e.atkCool = 40; e.dir = player_.b.pos.x < keeper_.x ? -1 : 1;
    pendingSpawn_.push_back(e);   // entra al terminar el frame (puede llegar aquí recorriendo la lista)
    for (auto& it : items_) it.price = 0;
    say("El tendero se enfada!");
    LOGI("tendero: se enfada (%s) en el piso %u, x %.0f y %.0f", why, floor_, keeper_.x, keeper_.y);
}

}  // namespace proto
