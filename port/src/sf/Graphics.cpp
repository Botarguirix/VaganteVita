#include "Graphics.hpp"
#include "../log.h"
#include "../vra.h"
#include "../resources.h"
#include <algorithm>

extern Vra* g_vra;  // data.vra del usuario, abierto en main

namespace sf {
const Color Color::Black(0, 0, 0), Color::White(255, 255, 255), Color::Red(255, 0, 0), Color::Green(0, 255, 0),
    Color::Blue(0, 0, 255), Color::Yellow(255, 255, 0), Color::Magenta(255, 0, 255), Color::Cyan(0, 255, 255),
    Color::Transparent(0, 0, 0, 0);
const Transform Transform::Identity;
const BlendMode BlendAlpha(Blend::Alpha), BlendAdd(Blend::Add), BlendMultiply(Blend::Multiply), BlendNone(Blend::None);
const RenderStates RenderStates::Default;

// ---------- Transform / Transformable ----------
FloatRect Transform::transformRect(const FloatRect& r) const {
    Vector2f p[4] = {transformPoint(r.left, r.top), transformPoint(r.left, r.top + r.height),
                     transformPoint(r.left + r.width, r.top), transformPoint(r.left + r.width, r.top + r.height)};
    float l = p[0].x, t = p[0].y, rr = p[0].x, b = p[0].y;
    for (int i = 1; i < 4; i++) { l = std::min(l, p[i].x); rr = std::max(rr, p[i].x); t = std::min(t, p[i].y); b = std::max(b, p[i].y); }
    return FloatRect(l, t, rr - l, b - t);
}
Transform Transform::getInverse() const {
    float det = m[0] * m[4] - m[1] * m[3];
    if (det == 0) return Identity;
    float i = 1 / det;
    return Transform(m[4] * i, -m[1] * i, (m[1] * m[5] - m[2] * m[4]) * i,
                     -m[3] * i, m[0] * i, (m[2] * m[3] - m[0] * m[5]) * i);
}
const Transform& Transformable::getTransform() const {
    if (dirty_) {
        float a = -rot_ * 3.14159265f / 180.f, c = cosf(a), s = sinf(a);
        float sxc = scale_.x * c, syc = scale_.y * c, sxs = scale_.x * s, sys = scale_.y * s;
        float tx = -origin_.x * sxc - origin_.y * sys + pos_.x;
        float ty = origin_.x * sxs - origin_.y * syc + pos_.y;
        t_ = Transform(sxc, sys, tx, -sxs, syc, ty);
        dirty_ = false;
    }
    return t_;
}

// ---------- View ----------
Transform View::toPixels(float w, float h) const {
    // Igual que SFML: el viewport elige la zona del destino; la vista se escala para llenarla.
    float vx = viewport_.left * w, vy = viewport_.top * h, vw = viewport_.width * w, vh = viewport_.height * h;
    Transform t;
    t.translate(vx + vw / 2, vy + vh / 2).scale(vw / size_.x, vh / size_.y).rotate(-rot_).translate(-center_.x, -center_.y);
    return t;
}

// ---------- Texture ----------
Texture::~Texture() { if (owned_ && tex_) gfx::destroyTexture(tex_); }
bool Texture::create(unsigned w, unsigned h) {
    if (owned_ && tex_) gfx::destroyTexture(tex_);
    tex_ = gfx::createTexture(w, h, nullptr); owned_ = true; size_ = {w, h};
    return tex_ != nullptr;
}
bool Texture::loadFromMemory(const void* data, size_t size, const IntRect&) {
    if (owned_ && tex_) gfx::destroyTexture(tex_);
    tex_ = gfx::loadPng((const uint8_t*)data, size); owned_ = true;
    if (!tex_) { LOGE("[I/O] PNG no válido (%u bytes)", (unsigned)size); return false; }
    size_ = {(unsigned)tex_->w, (unsigned)tex_->h};
    return true;
}
bool Texture::loadFromFile(const std::string& name, const IntRect& area) {
    std::vector<uint8_t> b;
    std::string n = name;
    if (n.compare(0, 2, "./") == 0) n = n.substr(2);
    if (!g_vra || !g_vra->read(n, b)) { LOGE("[I/O] no está en data.vra: %s", name.c_str()); return false; }
    return loadFromMemory(b.data(), b.size(), area);
}
bool Texture::fromResource(const std::string& name) {
    GfxTexture* t = res::get(name);
    if (!t) return false;
    if (owned_ && tex_ && tex_ != t) gfx::destroyTexture(tex_);
    adopt(t, false);
    return true;
}
void Texture::update(const uint8_t* rgba, unsigned w, unsigned h, unsigned x, unsigned y) {
    if (tex_) gfx::updateTexture(tex_, x, y, w, h, rgba);
}

// ---------- envío al lote ----------
namespace {
// Mundo → píxeles del destino, combinado una vez por llamada; luego cada vértice cuesta 4 mul + 4 add.
inline void emit(GfxVertex* o, const Vertex* in, size_t n, const Transform& t, float iu, float iv, bool flip, float th) {
    const float* m = t.m;
    for (size_t i = 0; i < n; i++) {
        const Vertex& v = in[i];
        o[i].x = m[0] * v.position.x + m[1] * v.position.y + m[2];
        o[i].y = m[3] * v.position.x + m[4] * v.position.y + m[5];
        o[i].u = v.texCoords.x * iu;
        o[i].v = flip ? (th - v.texCoords.y) * iv : v.texCoords.y * iv;
        o[i].rgba = v.color.packed();
    }
}
}  // namespace

void RenderTarget::clear(const Color& c) {
    activate();
    gfx::setClearColor(c.r / 255.f, c.g / 255.f, c.b / 255.f);
    gfx::beginFrame();
}

void RenderTarget::draw(const Vertex* v, size_t n, PrimitiveType type, const RenderStates& s) {
    if (!n) return;
    activate();
    Vector2u sz = getSize();
    Transform t = view_.toPixels((float)sz.x, (float)sz.y) * s.transform;
    const GfxTexture* tex = s.texture ? s.texture->native() : nullptr;
    float iu = tex ? 1.f / tex->w : 0, iv = tex ? 1.f / tex->h : 0, th = tex ? (float)tex->h : 0;
    bool flip = s.texture && s.texture->flippedY;
    Blend b = s.blendMode.mode;
    switch (type) {
    case Quads: {
        size_t q = n / 4 * 4;
        if (GfxVertex* o = gfx::reserve(tex, b, q, true)) emit(o, v, q, t, iu, iv, flip, th);
        break;
    }
    case Triangles: {
        size_t q = n / 3 * 3;
        if (GfxVertex* o = gfx::reserve(tex, b, q, false)) emit(o, v, q, t, iu, iv, flip, th);
        break;
    }
    case TriangleStrip: case TriangleFan: {
        // Se convierte a lista de triángulos para poder juntarlo en el mismo lote.
        if (n < 3) break;
        GfxVertex* o = gfx::reserve(tex, b, (n - 2) * 3, false);
        if (!o) break;
        for (size_t i = 2; i < n; i++) {
            const Vertex* a = type == TriangleFan ? &v[0] : &v[i - 2];
            emit(o++, a, 1, t, iu, iv, flip, th);
            emit(o++, &v[i - 1], 1, t, iu, iv, flip, th);
            emit(o++, &v[i], 1, t, iu, iv, flip, th);
        }
        break;
    }
    case Lines: case LineStrip: case Points: {
        // Líneas de 1 píxel como quads finos (el juego las usa en depuración y algún efecto).
        size_t step = type == LineStrip ? 1 : 2;
        for (size_t i = 0; i + 1 < n; i += step) {
            Vector2f p0 = t.transformPoint(v[i].position), p1 = t.transformPoint(v[i + 1].position);
            Vector2f d = p1 - p0; float len = sqrtf(d.x * d.x + d.y * d.y); if (len == 0) continue;
            Vector2f nrm(-d.y / len * 0.5f, d.x / len * 0.5f);
            GfxVertex* o = gfx::reserve(nullptr, b, 4, true); if (!o) break;
            uint32_t c0 = v[i].color.packed(), c1 = v[i + 1].color.packed();
            o[0] = {p0.x + nrm.x, p0.y + nrm.y, 0, 0, c0}; o[1] = {p1.x + nrm.x, p1.y + nrm.y, 0, 0, c1};
            o[2] = {p1.x - nrm.x, p1.y - nrm.y, 0, 0, c1}; o[3] = {p0.x - nrm.x, p0.y - nrm.y, 0, 0, c0};
        }
        break;
    }
    }
}

Vector2f RenderTarget::mapPixelToCoords(const Vector2i& p, const View& v) const {
    Vector2u sz = getSize();
    return v.toPixels((float)sz.x, (float)sz.y).getInverse().transformPoint((float)p.x, (float)p.y);
}
Vector2i RenderTarget::mapCoordsToPixel(const Vector2f& p, const View& v) const {
    Vector2u sz = getSize();
    Vector2f q = v.toPixels((float)sz.x, (float)sz.y).transformPoint(p);
    return {(int)(q.x + 0.5f), (int)(q.y + 0.5f)};
}

// ---------- Drawables ----------
FloatRect VertexArray::getBounds() const {
    if (v_.empty()) return FloatRect();
    float l = v_[0].position.x, t = v_[0].position.y, r = l, b = t;
    for (auto& v : v_) { l = std::min(l, v.position.x); r = std::max(r, v.position.x); t = std::min(t, v.position.y); b = std::max(b, v.position.y); }
    return FloatRect(l, t, r - l, b - t);
}
void VertexArray::draw(RenderTarget& target, RenderStates s) const {
    target.draw(v_.data(), v_.size(), type_, s);
}

void Sprite::draw(RenderTarget& target, RenderStates s) const {
    if (!tex_) return;
    s.transform *= getTransform();
    s.texture = tex_;
    float w = fabsf((float)rect_.width), h = fabsf((float)rect_.height);
    float l = rect_.left, r = l + rect_.width, t = rect_.top, b = t + rect_.height;
    Vertex q[4] = {Vertex({0, 0}, color_, {l, t}), Vertex({w, 0}, color_, {r, t}),
                   Vertex({w, h}, color_, {r, b}), Vertex({0, h}, color_, {l, b})};
    target.draw(q, 4, Quads, s);
}

FloatRect Shape::getLocalBounds() const {
    size_t n = getPointCount();
    if (!n) return FloatRect();
    Vector2f p = getPoint(0); float l = p.x, t = p.y, r = l, b = t;
    for (size_t i = 1; i < n; i++) { p = getPoint(i); l = std::min(l, p.x); r = std::max(r, p.x); t = std::min(t, p.y); b = std::max(b, p.y); }
    return FloatRect(l, t, r - l, b - t);
}
void Shape::draw(RenderTarget& target, RenderStates s) const {
    size_t n = getPointCount();
    if (n < 3) return;
    s.transform *= getTransform();
    FloatRect bb = getLocalBounds();
    std::vector<Vertex> fan(n);
    for (size_t i = 0; i < n; i++) {
        Vector2f p = getPoint(i);
        Vector2f tc;
        if (tex_ && bb.width > 0 && bb.height > 0)
            tc = {texRect_.left + (p.x - bb.left) / bb.width * texRect_.width, texRect_.top + (p.y - bb.top) / bb.height * texRect_.height};
        fan[i] = Vertex(p, fill_, tc);
    }
    if (fill_.a) { RenderStates fs = s; fs.texture = tex_; target.draw(fan.data(), n, TriangleFan, fs); }
    if (thick_ != 0 && outline_.a) {
        // Contorno: un quad por lado, hacia fuera si el grosor es positivo (como SFML).
        std::vector<Vertex> o; o.reserve(n * 4);
        float cx = bb.left + bb.width / 2, cy = bb.top + bb.height / 2;
        for (size_t i = 0; i < n; i++) {
            Vector2f a = getPoint(i), c = getPoint((i + 1) % n);
            Vector2f d = c - a; float len = sqrtf(d.x * d.x + d.y * d.y); if (len == 0) continue;
            Vector2f nr(d.y / len, -d.x / len);
            Vector2f mid((a.x + c.x) / 2 - cx, (a.y + c.y) / 2 - cy);
            if (nr.x * mid.x + nr.y * mid.y < 0) nr = -nr;
            Vector2f off = nr * thick_;
            o.emplace_back(a, outline_); o.emplace_back(c, outline_);
            o.emplace_back(c + off, outline_); o.emplace_back(a + off, outline_);
        }
        RenderStates os = s; os.texture = nullptr;
        target.draw(o.data(), o.size(), Quads, os);
    }
}

// ---------- destinos ----------
void RenderWindow::activate() { gfx::bindTarget(nullptr); }
void RenderWindow::display() { gfx::endFrame(); }

RenderTexture::~RenderTexture() {}
bool RenderTexture::create(unsigned w, unsigned h, bool) {
    t_ = gfx::createTarget(w, h);
    tex_.adopt(gfx::targetTexture(t_), false);
    tex_.flippedY = true;
    initViews(w, h);
    return t_ != nullptr;
}
void RenderTexture::activate() { gfx::bindTarget(t_); }
void RenderTexture::display() { gfx::flush(); }

}  // namespace sf
