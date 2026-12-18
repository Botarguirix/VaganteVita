// Variantes de color de los monstruos (motor propio, hito 3): lee palettes.json del data.vra del usuario. Cada grupo
// tiene una paleta «default» con los colores tal como están en los sprites y otras paletas con los mismos índices; una
// variante cambia cada color de la primera por el del mismo índice en la otra.
#pragma once
#include "../sf/Graphics.hpp"
#include <string>
#include <vector>

class Vra;

namespace game {

struct PaletteGroup {
    std::string name;
    std::vector<std::string> textures;                 // sin «gfx/», como en el archivo
    std::vector<std::string> names;                    // «default», «red», «champion»…
    std::vector<std::vector<uint32_t>> colors;         // RGBA empaquetado (R en el byte bajo)
    int find(const char* variant) const;               // índice de la paleta, o -1
};

class Palettes {
public:
    bool load(Vra& vra);                               // hilo de carga del núcleo 1
    const PaletteGroup* group(const std::string& name) const;
    size_t count() const { return groups_.size(); }
    // Lee la imagen de data.vra y la sube a la GPU con la variante v aplicada. Se compara solo el color (RGB): hay
    // sprites semitransparentes (el limo); la transparencia de cada píxel se conserva.
    static bool recolor(const std::string& vraName, const PaletteGroup& g, int v, sf::Texture& out, unsigned* changed = nullptr);
    // Lo mismo sin subirla (se puede llamar desde el hilo de carga): deja los píxeles RGBA en rgba.
    static bool recolorPixels(const std::string& vraName, const PaletteGroup& g, int v, int& w, int& h,
                              std::vector<uint8_t>& rgba, unsigned* changed = nullptr);
private:
    std::vector<PaletteGroup> groups_;
};
Palettes& palettes();

}  // namespace game
