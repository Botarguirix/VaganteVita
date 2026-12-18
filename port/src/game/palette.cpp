#include "palette.h"
#include "json.h"
#include "../gfx.h"
#include "../log.h"
#include "../vra.h"
#include <unordered_map>

extern Vra* g_vra;

namespace game {

Palettes& palettes() { static Palettes p; return p; }

int PaletteGroup::find(const char* v) const {
    for (size_t i = 0; i < names.size(); i++) if (names[i] == v) return (int)i;
    return -1;
}

bool Palettes::load(Vra& vra) {
    uint64_t t0 = logNowUs();
    std::vector<uint8_t> raw;
    if (!vra.readTail("palettes.json", raw)) { LOGE("[I/O] palettes.json no está en data.vra"); return false; }
    JVal root;
    JParser p((const char*)raw.data(), (const char*)raw.data() + raw.size());
    if (!p.parse(root)) { LOGE("[datos] palettes.json no se pudo leer"); return false; }
    unsigned nPal = 0;
    if (const JVal* gs = root.get("palette-groups"))
        for (auto& o : gs->a) {
            PaletteGroup g;
            if (const JVal* n = o.get("name")) g.name = n->s;
            if (const JVal* ts = o.get("texture-names")) for (auto& t : ts->a) g.textures.push_back(t.s);
            if (const JVal* ps = o.get("palettes"))
                for (auto& pl : ps->a) {
                    std::vector<uint32_t> cs;
                    if (const JVal* c = pl.get("colors"))
                        for (auto& rgba : c->a) {
                            uint32_t v = 0;
                            for (size_t k = 0; k < 4 && k < rgba.a.size(); k++) v |= (uint32_t)(rgba.a[k].i() & 255) << (8 * k);
                            cs.push_back(v);
                        }
                    const JVal* n = pl.get("name");
                    g.names.push_back(n ? n->s : std::string());
                    g.colors.push_back(std::move(cs)); nPal++;
                }
            if (!g.colors.empty()) groups_.push_back(std::move(g));
        }
    LOGP("palettes.json: %u grupos, %u paletas en %.0f ms", (unsigned)groups_.size(), nPal, (logNowUs() - t0) / 1e3);
    return !groups_.empty();
}

const PaletteGroup* Palettes::group(const std::string& n) const {
    for (auto& g : groups_) if (g.name == n) return &g;
    return nullptr;
}

bool Palettes::recolor(const std::string& name, const PaletteGroup& g, int v, sf::Texture& out, unsigned* changed) {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    if (!recolorPixels(name, g, v, w, h, rgba, changed)) return false;
    if (!out.create(w, h)) return false;
    out.update(rgba.data());
    return true;
}

bool Palettes::recolorPixels(const std::string& name, const PaletteGroup& g, int v, int& w, int& h, std::vector<uint8_t>& rgba,
                             unsigned* changed) {
    if (v <= 0 || v >= (int)g.colors.size() || !g_vra) return false;
    std::vector<uint8_t> file;
    if (!g_vra->read(name, file) || !gfx::decodePng(file.data(), file.size(), w, h, rgba)) return false;
    std::unordered_map<uint32_t, uint32_t> map;   // RGB de «default» → RGBA de la variante
    const auto& from = g.colors[0];
    const auto& to = g.colors[v];
    for (size_t i = 0; i < from.size() && i < to.size(); i++) map.emplace(from[i] & 0xFFFFFF, to[i]);
    unsigned n = 0;
    for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
        if (!rgba[i + 3]) continue;
        uint32_t c = rgba[i] | rgba[i + 1] << 8 | rgba[i + 2] << 16;
        auto it = map.find(c);
        if (it == map.end()) continue;
        uint32_t t = it->second;
        rgba[i] = t & 255; rgba[i + 1] = t >> 8 & 255; rgba[i + 2] = t >> 16 & 255;
        rgba[i + 3] = (uint8_t)(rgba[i + 3] * (t >> 24) / 255);
        n++;
    }
    if (changed) *changed = n;
    return true;
}

}  // namespace game
