// Combate dirigido por datos (motor propio, hito 3). Lee de attacks.json, en el data.vra del usuario, los guiones de
// ataque y las armas, y los reproduce. No es una traducción del original: lo marcado «provisional» es interpretación
// propia de los campos, pendiente de comparar con el juego en el PC (ver docs/MOTOR.md).
#pragma once
#include "../sf/Graphics.hpp"
#include <string>
#include <vector>

class Vra;

namespace game {

struct HitShape {
    int dmgMin = 0, dmgMax = 0, hitSound = 0;
    float knockback = 0, stun = 0;
    std::vector<sf::Vector2f> verts;
};

struct KeyFrame {
    bool hits = false, charge = false;   // "enabled": el arma golpea en este tramo; "isChargeFrame": se puede cargar
    int frames = 1, wielderFrame = 0;
    float ox = 0, oy = 0, deg = 0, durFactor = 1, scaleX = 1, scaleY = 1;
    std::vector<HitShape> shapes;        // formas propias del guion (p. ej. jefes), en el espacio del arma
    float projX = 0, projY = 0;          // "projectile-mid-x/y": de dónde sale el proyectil (espacio del arma)
    float aimX = 0, aimY = 0;            // "aim-origin-x/y": hombro del brazo que apunta (arco)
};

struct AttackScript {
    std::string name, wielderSprite;     // wielderSprite sin "gfx/" (como en el archivo)
    int wielderW = 0, wielderH = 0;
    float anchorX = 0.5f, anchorY = 1;
    bool overhead = false;
    int bowDraw = 0;                     // "bow-draw-frames": fotogramas clave de tensar (arco, ballesta, lanzar)
    bool manualStop = false;             // "manual-attack-stop": se queda tenso mientras se mantiene el botón
    std::string overlay;                 // "weilder-overlay-sprite-name": brazos encima (golpe pesado), o vacío
    std::string aimArm;                  // "aim-arm-sprite-name": brazo que apunta (arco), o vacío
    int aimArmW = 0, aimArmH = 0;
    float aimArmAX = 0.5f, aimArmAY = 0.5f;
    std::vector<KeyFrame> keys;
};

// AttackScriptDatabase::WeaponProperties::TypeFlags (PDB): tipo de arma en "type-flags"
enum WeaponType { W_SWORD = 1, W_DAGGER = 2, W_WAND = 4, W_BOW = 8, W_XBOW = 16, W_ROD = 32, W_CQC = 64, W_CLUB = 128, W_FLAIL = 256 };

struct WeaponDef {
    std::string name, sheet;             // hoja de sprites sin "gfx/"
    int type = 0, wandFlags = 0, rodFlags = 0;   // "type-flags", "wand-type-flags", "rod-type-flags"
    int projMin = 0, projMax = 0;        // "projectile-damage-min/max" (arco, ballesta)
    float projKnock = 0;
    int frame = 0, w = 0, h = 0, perFrame = 1;
    float anchorX = 0, anchorY = 0;
    bool heavy = false;
    std::vector<HitShape> shapes;        // en el espacio del arma: empuñadura en (0,0), hoja hacia +x
};

class GameData {
public:
    bool load(Vra& vra);                 // attacks.json (hilo de carga del núcleo 1)
    const AttackScript* attack(const std::string& name) const;
    const WeaponDef* weapon(const std::string& name) const;
    const std::vector<WeaponDef>& weapons() const { return weapons_; }
    // Guion con el que el jugador usa un arma. El archivo no lo dice: emparejamiento propio por tipo (provisional).
    // nullptr: varitas y varas, que lanzan un hechizo en vez de un guion.
    const AttackScript* scriptFor(const WeaponDef& w) const;
    size_t attackCount() const { return attacks_.size(); }
    size_t weaponCount() const { return weapons_.size(); }
private:
    std::vector<AttackScript> attacks_;
    std::vector<WeaponDef> weapons_;
};
GameData& gameData();

// Polígono convexo contra caja alineada a ejes (ejes separadores).
bool polyHitsBox(const std::vector<sf::Vector2f>& poly, const sf::FloatRect& box);

// Un ataque en curso: guion + arma. Tiempo en frames de 60 Hz.
class Attack {
public:
    void start(const AttackScript* s, const WeaponDef* w, bool facingLeft);
    void stop() { s_ = nullptr; hold_ = false; }
    // Arco y ballesta ("manual-attack-stop"): con hold, el guion se para al terminar de tensar (bow-draw-frames).
    void setHold(bool h) { hold_ = h; }
    bool drawn() const;                  // tenso del todo y esperando a soltar
    float charge() const;                // 0–1: cuánto se ha tensado
    const KeyFrame* keyFrame() const { return s_ ? &s_->keys[key_] : nullptr; }
    bool running() const { return s_ != nullptr; }
    void step(float frames);
    int key() const { return key_; }
    float time() const { return t_; }
    float total() const;
    bool hitting() const;                // el tramo actual golpea
    int wielderFrame() const;
    // Postura del arma en el mundo: empuñadura, giro (grados) y reflejo; feet = pies de quien ataca.
    void weaponPose(sf::Vector2f feet, sf::Vector2f& grip, float& deg, bool& flip) const;
    // Formas de golpe activas, ya en el mundo.
    // always: también fuera de los tramos que golpean (para dibujarlas)
    void hitPolys(sf::Vector2f feet, std::vector<std::vector<sf::Vector2f>>& polys, std::vector<const HitShape*>& shapes,
                  bool always = false) const;
    const AttackScript* script() const { return s_; }
    const WeaponDef* weapon() const { return w_; }
    unsigned serial() const { return serial_; }   // cambia en cada start(): un golpe nuevo
private:
    int duration(int k) const;           // provisional: per-frame-duration × weapon-duration-factor (mín. 1)
    const AttackScript* s_ = nullptr;
    const WeaponDef* w_ = nullptr;
    bool left_ = false;
    int key_ = 0;
    float t_ = 0, inKey_ = 0;
    unsigned serial_ = 0;
    bool hold_ = false;
};

}  // namespace game
