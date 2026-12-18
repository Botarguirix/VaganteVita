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
};

struct AttackScript {
    std::string name, wielderSprite;     // wielderSprite sin "gfx/" (como en el archivo)
    int wielderW = 0, wielderH = 0;
    float anchorX = 0.5f, anchorY = 1;
    bool overhead = false;
    std::vector<KeyFrame> keys;
};

struct WeaponDef {
    std::string name, sheet;             // hoja de sprites sin "gfx/"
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
    void stop() { s_ = nullptr; }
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
};

}  // namespace game
