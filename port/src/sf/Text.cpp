#include "Text.hpp"
#include "../log.h"
#include "../vra.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../../third_party/stb_truetype.h"
#include <unordered_map>

extern Vra* g_vra;

namespace sf {

// ---------- String ----------
void String::fromUtf8(const std::string& s) {
    s_.clear();
    for (size_t i = 0; i < s.size();) {
        unsigned char c = s[i];
        char32_t cp; int n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; n = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0F; n = 3; }
        else if ((c >> 3) == 30) { cp = c & 0x07; n = 4; }
        else { s_.push_back(c); i++; continue; }  // byte suelto (Latin-1): se toma tal cual
        if (i + n > s.size()) break;
        for (int k = 1; k < n; k++) cp = (cp << 6) | (s[i + k] & 0x3F);
        s_.push_back(cp); i += n;
    }
}
std::string String::toAnsiString() const {
    std::string o;
    for (char32_t c : s_) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | (c >> 6)); o += (char)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { o += (char)(0xE0 | (c >> 12)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
        else { o += (char)(0xF0 | (c >> 18)); o += (char)(0x80 | ((c >> 12) & 0x3F)); o += (char)(0x80 | ((c >> 6) & 0x3F)); o += (char)(0x80 | (c & 0x3F)); }
    }
    return o;
}

// ---------- Font ----------
struct Font::Impl { stbtt_fontinfo info; bool ok = false; bool pixel = false; };

struct Font::Page {
    Texture tex;
    std::vector<uint8_t> rgba;        // copia en RAM para subir solo lo nuevo
    int shelfX = 1, shelfY = 1, shelfH = 0;
    float scale = 1;
    std::unordered_map<uint64_t, Glyph> glyphs;
    static const int SIZE = 1024;
};

Font::Font() : impl_(new Impl) {}
Font::~Font() = default;

bool Font::loadFromMemory(const void* data, size_t size) {
    data_.assign((const uint8_t*)data, (const uint8_t*)data + size);
    int off = stbtt_GetFontOffsetForIndex(data_.data(), 0);
    impl_->ok = off >= 0 && stbtt_InitFont(&impl_->info, data_.data(), off);
    pages_.clear();
    if (!impl_->ok) LOGE("[I/O] fuente no válida (%u bytes)", (unsigned)size);
    return impl_->ok;
}
bool Font::loadFromFile(const std::string& name) {
    std::vector<uint8_t> b;
    std::string n = name; if (n.compare(0, 2, "./") == 0) n = n.substr(2);
    if (!g_vra || !g_vra->read(n, b)) { LOGE("[I/O] fuente no está en data.vra: %s", name.c_str()); return false; }
    // Las fuentes de píxeles (04b) se rasterizan sin suavizado para que queden nítidas.
    impl_->pixel = n.find("04b") != std::string::npos || n.find("Tiny") != std::string::npos;
    info_.family = n;
    return loadFromMemory(b.data(), b.size());
}
bool Font::hasGlyph(uint32_t cp) const { return impl_->ok && stbtt_FindGlyphIndex(&impl_->info, cp) != 0; }

Font::Page& Font::page(unsigned size) const {
    auto& p = pages_[size];
    if (!p) {
        p.reset(new Page);
        p->rgba.assign(Page::SIZE * Page::SIZE * 4, 0);
        for (size_t i = 0; i < p->rgba.size(); i += 4) p->rgba[i] = p->rgba[i + 1] = p->rgba[i + 2] = 255;
        p->tex.create(Page::SIZE, Page::SIZE);
        p->tex.update(p->rgba.data());
        p->scale = impl_->ok ? stbtt_ScaleForMappingEmToPixels(&impl_->info, (float)size) : 1;
    }
    return *p;
}
const Texture& Font::getTexture(unsigned size) const { return page(size).tex; }

const Glyph& Font::getGlyph(uint32_t cp, unsigned size, bool bold, float outline) const {
    Page& p = page(size);
    uint64_t key = ((uint64_t)cp << 8) | (bold ? 1 : 0) | ((uint64_t)(outline * 4) << 1 & 0xFE);
    auto it = p.glyphs.find(key);
    if (it != p.glyphs.end()) return it->second;
    Glyph& g = p.glyphs[key];
    if (!impl_->ok) return g;
    int gi = stbtt_FindGlyphIndex(&impl_->info, cp);
    int adv, lsb; stbtt_GetGlyphHMetrics(&impl_->info, gi, &adv, &lsb);
    g.advance = roundf(adv * p.scale) + (bold ? 1 : 0);
    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBox(&impl_->info, gi, p.scale, p.scale, &x0, &y0, &x1, &y1);
    int pad = (int)ceilf(outline) + (bold ? 1 : 0);
    int w = x1 - x0 + pad * 2, h = y1 - y0 + pad * 2;
    if (w <= 0 || h <= 0 || cp == ' ') return g;
    if (p.shelfX + w + 1 > Page::SIZE) { p.shelfX = 1; p.shelfY += p.shelfH + 1; p.shelfH = 0; }
    if (p.shelfY + h + 1 > Page::SIZE) { LOGE("[VMEM-bound] atlas de fuente lleno (tamaño %u)", size); return g; }
    std::vector<uint8_t> cov((x1 - x0) * (y1 - y0));
    stbtt_MakeGlyphBitmap(&impl_->info, cov.data(), x1 - x0, y1 - y0, x1 - x0, p.scale, p.scale, gi);
    std::vector<uint8_t> a(w * h, 0);
    for (int y = 0; y < y1 - y0; y++)
        for (int x = 0; x < x1 - x0; x++) {
            uint8_t c = cov[y * (x1 - x0) + x];
            if (impl_->pixel) c = c > 100 ? 255 : 0;
            a[(y + pad) * w + x + pad] = c;
        }
    if (bold) for (int y = 0; y < h; y++) for (int x = w - 1; x > 0; x--) a[y * w + x] = std::max(a[y * w + x], a[y * w + x - 1]);
    if (outline > 0) {  // dilatación simple: el contorno es la silueta engordada
        std::vector<uint8_t> b = a; int r = (int)ceilf(outline);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            uint8_t m = 0;
            for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
                int xx = x + dx, yy = y + dy;
                if (xx >= 0 && yy >= 0 && xx < w && yy < h) m = std::max(m, a[yy * w + xx]);
            }
            b[y * w + x] = m;
        }
        a.swap(b);
    }
    std::vector<uint8_t> px(w * h * 4);
    for (int i = 0; i < w * h; i++) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 255; px[i * 4 + 3] = a[i]; }
    p.tex.update(px.data(), w, h, p.shelfX, p.shelfY);
    g.textureRect = IntRect(p.shelfX, p.shelfY, w, h);
    g.bounds = FloatRect((float)(x0 - pad), (float)(y0 - pad), (float)w, (float)h);
    p.shelfX += w + 1; p.shelfH = std::max(p.shelfH, h);
    return g;
}
float Font::getKerning(uint32_t a, uint32_t b, unsigned size) const {
    if (!impl_->ok || !a || !b) return 0;
    return stbtt_GetCodepointKernAdvance(&impl_->info, a, b) * page(size).scale;
}
float Font::getLineSpacing(unsigned size) const {
    if (!impl_->ok) return (float)size;
    int asc, desc, gap; stbtt_GetFontVMetrics(&impl_->info, &asc, &desc, &gap);
    return roundf((asc - desc + gap) * page(size).scale);
}

// ---------- Text ----------
void Text::build() const {
    if (!dirty_) return;
    dirty_ = false;
    v_.clear(); vo_.clear(); bounds_ = FloatRect();
    if (!font_ || str_.isEmpty()) return;
    bool bold = style_ & Bold;
    float italic = (style_ & Italic) ? 0.209f : 0;
    float ws = font_->getGlyph(' ', size_, bold).advance;
    float ls = (ws / 3) * (letterSpacing_ - 1);
    ws += ls;
    float lsp = font_->getLineSpacing(size_) * lineSpacing_;
    float x = 0, y = (float)size_;
    float minX = (float)size_, minY = (float)size_, maxX = 0, maxY = 0;
    uint32_t prev = 0;
    auto quad = [&](std::vector<Vertex>& out, const Glyph& g, const Color& c) {
        float l = g.bounds.left, t = g.bounds.top, r = l + g.bounds.width, b = t + g.bounds.height;
        float u1 = g.textureRect.left, v1 = g.textureRect.top;
        float u2 = u1 + g.textureRect.width, v2 = v1 + g.textureRect.height;
        out.emplace_back(Vector2f(x + l - italic * t, y + t), c, Vector2f(u1, v1));
        out.emplace_back(Vector2f(x + r - italic * t, y + t), c, Vector2f(u2, v1));
        out.emplace_back(Vector2f(x + r - italic * b, y + b), c, Vector2f(u2, v2));
        out.emplace_back(Vector2f(x + l - italic * b, y + b), c, Vector2f(u1, v2));
    };
    for (char32_t cp : str_.data()) {
        if (cp == '\r') continue;
        x += font_->getKerning(prev, cp, size_);
        prev = cp;
        if (cp == ' ' || cp == '\n' || cp == '\t') {
            minX = std::min(minX, x); minY = std::min(minY, y);
            if (cp == ' ') x += ws;
            else if (cp == '\t') x += ws * 4;
            else { y += lsp; x = 0; }
            maxX = std::max(maxX, x); maxY = std::max(maxY, y);
            continue;
        }
        if (thick_ > 0) quad(vo_, font_->getGlyph(cp, size_, bold, thick_), outline_);
        const Glyph& g = font_->getGlyph(cp, size_, bold);
        quad(v_, g, fill_);
        minX = std::min(minX, x + g.bounds.left - italic * (g.bounds.top + g.bounds.height));
        maxX = std::max(maxX, x + g.bounds.left + g.bounds.width - italic * g.bounds.top);
        minY = std::min(minY, y + g.bounds.top);
        maxY = std::max(maxY, y + g.bounds.top + g.bounds.height);
        x += g.advance + ls;
    }
    bounds_ = FloatRect(minX, minY, maxX - minX, maxY - minY);
}

Vector2f Text::findCharacterPos(size_t i) const {
    if (!font_) return Vector2f();
    if (i > str_.getSize()) i = str_.getSize();
    bool bold = style_ & Bold;
    float ws = font_->getGlyph(' ', size_, bold).advance, lsp = font_->getLineSpacing(size_) * lineSpacing_;
    Vector2f p; uint32_t prev = 0;
    for (size_t k = 0; k < i; k++) {
        char32_t cp = str_[k];
        p.x += font_->getKerning(prev, cp, size_); prev = cp;
        if (cp == ' ') p.x += ws; else if (cp == '\t') p.x += ws * 4;
        else if (cp == '\n') { p.y += lsp; p.x = 0; }
        else p.x += font_->getGlyph(cp, size_, bold).advance;
    }
    return getTransform().transformPoint(p);
}

void Text::draw(RenderTarget& target, RenderStates s) const {
    if (!font_) return;
    build();
    s.transform *= getTransform();
    s.texture = &font_->getTexture(size_);
    if (!vo_.empty()) target.draw(vo_.data(), vo_.size(), Quads, s);
    if (!v_.empty()) target.draw(v_.data(), v_.size(), Quads, s);
}

}  // namespace sf
