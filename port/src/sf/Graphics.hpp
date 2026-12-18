// Fachada propia con la interfaz de SFML 2.5 que usa Vagante, sobre gfx (vitaGL) y audio (código propio).
// Solo lo que aparece en el pseudocódigo: transformaciones, colores, VertexArray, sprites, figuras, vistas, destinos.
#pragma once
#include "../gfx.h"
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace sf {

template <typename T> struct Vector2 {
    T x{}, y{};
    Vector2() = default;
    Vector2(T X, T Y) : x(X), y(Y) {}
    template <typename U> explicit Vector2(const Vector2<U>& o) : x((T)o.x), y((T)o.y) {}
    Vector2 operator+(const Vector2& o) const { return {x + o.x, y + o.y}; }
    Vector2 operator-(const Vector2& o) const { return {x - o.x, y - o.y}; }
    Vector2 operator-() const { return {-x, -y}; }
    Vector2 operator*(T s) const { return {x * s, y * s}; }
    Vector2 operator/(T s) const { return {x / s, y / s}; }
    Vector2& operator+=(const Vector2& o) { x += o.x; y += o.y; return *this; }
    Vector2& operator-=(const Vector2& o) { x -= o.x; y -= o.y; return *this; }
    Vector2& operator*=(T s) { x *= s; y *= s; return *this; }
    bool operator==(const Vector2& o) const { return x == o.x && y == o.y; }
    bool operator!=(const Vector2& o) const { return !(*this == o); }
};
typedef Vector2<float> Vector2f;
typedef Vector2<int> Vector2i;
typedef Vector2<unsigned> Vector2u;

template <typename T> struct Rect {
    T left{}, top{}, width{}, height{};
    Rect() = default;
    Rect(T l, T t, T w, T h) : left(l), top(t), width(w), height(h) {}
    Rect(const Vector2<T>& p, const Vector2<T>& s) : left(p.x), top(p.y), width(s.x), height(s.y) {}
    template <typename U> explicit Rect(const Rect<U>& r) : left((T)r.left), top((T)r.top), width((T)r.width), height((T)r.height) {}
    bool operator==(const Rect& o) const { return left == o.left && top == o.top && width == o.width && height == o.height; }
    bool operator!=(const Rect& o) const { return !(*this == o); }
    bool contains(T x, T y) const {
        T minX = std::min(left, (T)(left + width)), maxX = std::max(left, (T)(left + width));
        T minY = std::min(top, (T)(top + height)), maxY = std::max(top, (T)(top + height));
        return x >= minX && x < maxX && y >= minY && y < maxY;
    }
    bool contains(const Vector2<T>& p) const { return contains(p.x, p.y); }
    bool intersects(const Rect& r) const { Rect o; return intersects(r, o); }
    bool intersects(const Rect& r, Rect& out) const {
        T l = std::max(std::min(left, (T)(left + width)), std::min(r.left, (T)(r.left + r.width)));
        T t = std::max(std::min(top, (T)(top + height)), std::min(r.top, (T)(r.top + r.height)));
        T rr = std::min(std::max(left, (T)(left + width)), std::max(r.left, (T)(r.left + r.width)));
        T b = std::min(std::max(top, (T)(top + height)), std::max(r.top, (T)(r.top + r.height)));
        if (l < rr && t < b) { out = Rect(l, t, rr - l, b - t); return true; }
        out = Rect(); return false;
    }
};
typedef Rect<float> FloatRect;
typedef Rect<int> IntRect;

struct Color {
    uint8_t r = 0, g = 0, b = 0, a = 255;
    Color() = default;
    Color(uint8_t R, uint8_t G, uint8_t B, uint8_t A = 255) : r(R), g(G), b(B), a(A) {}
    explicit Color(uint32_t rgba) : r(rgba >> 24), g(rgba >> 16), b(rgba >> 8), a(rgba) {}
    uint32_t packed() const { return r | (g << 8) | (b << 16) | ((uint32_t)a << 24); }  // orden en memoria R,G,B,A
    bool operator==(const Color& o) const { return packed() == o.packed(); }
    bool operator!=(const Color& o) const { return !(*this == o); }
    Color operator*(const Color& o) const { return Color(r * o.r / 255, g * o.g / 255, b * o.b / 255, a * o.a / 255); }
    static const Color Black, White, Red, Green, Blue, Yellow, Magenta, Cyan, Transparent;
};

class Transform {
public:
    Transform() : m{1, 0, 0, 0, 1, 0} {}
    Transform(float a00, float a01, float a02, float a10, float a11, float a12) : m{a00, a01, a02, a10, a11, a12} {}
    Vector2f transformPoint(float x, float y) const { return {m[0] * x + m[1] * y + m[2], m[3] * x + m[4] * y + m[5]}; }
    Vector2f transformPoint(const Vector2f& p) const { return transformPoint(p.x, p.y); }
    FloatRect transformRect(const FloatRect& r) const;
    Transform getInverse() const;
    Transform& combine(const Transform& o) {
        float a[6] = {m[0] * o.m[0] + m[1] * o.m[3], m[0] * o.m[1] + m[1] * o.m[4], m[0] * o.m[2] + m[1] * o.m[5] + m[2],
                      m[3] * o.m[0] + m[4] * o.m[3], m[3] * o.m[1] + m[4] * o.m[4], m[3] * o.m[2] + m[4] * o.m[5] + m[5]};
        for (int i = 0; i < 6; i++) m[i] = a[i];
        return *this;
    }
    Transform& translate(float x, float y) { return combine(Transform(1, 0, x, 0, 1, y)); }
    Transform& translate(const Vector2f& v) { return translate(v.x, v.y); }
    Transform& rotate(float deg) { float r = deg * 3.14159265f / 180, c = cosf(r), s = sinf(r); return combine(Transform(c, -s, 0, s, c, 0)); }
    Transform& rotate(float deg, float cx, float cy) { return translate(cx, cy).rotate(deg).translate(-cx, -cy); }
    Transform& scale(float x, float y) { return combine(Transform(x, 0, 0, 0, y, 0)); }
    Transform& scale(float x, float y, float cx, float cy) { return translate(cx, cy).scale(x, y).translate(-cx, -cy); }
    Transform& scale(const Vector2f& v) { return scale(v.x, v.y); }
    Transform operator*(const Transform& o) const { Transform t = *this; return t.combine(o); }
    Transform& operator*=(const Transform& o) { return combine(o); }
    Vector2f operator*(const Vector2f& p) const { return transformPoint(p); }
    float m[6];  // fila 0: m0 m1 m2; fila 1: m3 m4 m5
    static const Transform Identity;
};

class Transformable {
public:
    virtual ~Transformable() = default;
    void setPosition(float x, float y) { pos_ = {x, y}; dirty_ = true; }
    void setPosition(const Vector2f& p) { setPosition(p.x, p.y); }
    void setRotation(float a) { rot_ = fmodf(a, 360.f); if (rot_ < 0) rot_ += 360.f; dirty_ = true; }
    void setScale(float x, float y) { scale_ = {x, y}; dirty_ = true; }
    void setScale(const Vector2f& s) { setScale(s.x, s.y); }
    void setOrigin(float x, float y) { origin_ = {x, y}; dirty_ = true; }
    void setOrigin(const Vector2f& o) { setOrigin(o.x, o.y); }
    const Vector2f& getPosition() const { return pos_; }
    float getRotation() const { return rot_; }
    const Vector2f& getScale() const { return scale_; }
    const Vector2f& getOrigin() const { return origin_; }
    void move(float x, float y) { setPosition(pos_.x + x, pos_.y + y); }
    void move(const Vector2f& o) { move(o.x, o.y); }
    void rotate(float a) { setRotation(rot_ + a); }
    void scale(float x, float y) { setScale(scale_.x * x, scale_.y * y); }
    void scale(const Vector2f& f) { scale(f.x, f.y); }
    const Transform& getTransform() const;
    Transform getInverseTransform() const { return getTransform().getInverse(); }
private:
    Vector2f pos_, origin_, scale_{1, 1};
    float rot_ = 0;
    mutable Transform t_;
    mutable bool dirty_ = true;
};

class Texture {
public:
    Texture() = default;
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    bool create(unsigned w, unsigned h);
    bool loadFromMemory(const void* data, size_t size, const IntRect& area = IntRect());
    bool loadFromFile(const std::string& vraName, const IntRect& area = IntRect());  // nombre dentro de data.vra
    bool fromResource(const std::string& vraName);   // la del ResourceManager, sin copiarla (no es suya); false si aún no está
    void update(const uint8_t* rgba, unsigned w, unsigned h, unsigned x, unsigned y);
    void update(const uint8_t* rgba) { update(rgba, size_.x, size_.y, 0, 0); }
    Vector2u getSize() const { return size_; }
    void setSmooth(bool) {}
    bool isSmooth() const { return false; }
    void setRepeated(bool r) { repeated_ = r; }
    bool isRepeated() const { return repeated_; }
    const GfxTexture* native() const { return tex_; }
    void adopt(GfxTexture* t, bool owned) { tex_ = t; owned_ = owned; size_ = {(unsigned)t->w, (unsigned)t->h}; }
    bool flippedY = false;  // texturas de RenderTexture
private:
    GfxTexture* tex_ = nullptr;
    bool owned_ = true, repeated_ = false;
    Vector2u size_;
};

enum PrimitiveType { Points, Lines, LineStrip, Triangles, TriangleStrip, TriangleFan, Quads };

struct BlendMode {
    Blend mode = Blend::Alpha;
    BlendMode() = default;
    BlendMode(Blend b) : mode(b) {}
    bool operator==(const BlendMode& o) const { return mode == o.mode; }
};
extern const BlendMode BlendAlpha, BlendAdd, BlendMultiply, BlendNone;

class Shader;
struct RenderStates {
    BlendMode blendMode;
    Transform transform;
    const Texture* texture = nullptr;
    const Shader* shader = nullptr;
    RenderStates() = default;
    RenderStates(const Transform& t) : transform(t) {}
    RenderStates(const Texture* tx) : texture(tx) {}
    RenderStates(const BlendMode& b) : blendMode(b) {}
    RenderStates(const Shader* s) : shader(s) {}
    static const RenderStates Default;
};

struct Vertex {
    Vector2f position;
    Color color = Color::White;
    Vector2f texCoords;
    Vertex() = default;
    Vertex(const Vector2f& p) : position(p) {}
    Vertex(const Vector2f& p, const Color& c) : position(p), color(c) {}
    Vertex(const Vector2f& p, const Vector2f& t) : position(p), texCoords(t) {}
    Vertex(const Vector2f& p, const Color& c, const Vector2f& t) : position(p), color(c), texCoords(t) {}
};

class RenderTarget;
class Drawable {
public:
    virtual ~Drawable() = default;
    virtual void draw(RenderTarget& target, RenderStates states) const = 0;
};

class VertexArray : public Drawable {
public:
    VertexArray() = default;
    explicit VertexArray(PrimitiveType t, size_t n = 0) : type_(t), v_(n) {}
    size_t getVertexCount() const { return v_.size(); }
    Vertex& operator[](size_t i) { return v_[i]; }
    const Vertex& operator[](size_t i) const { return v_[i]; }
    void clear() { v_.clear(); }
    void resize(size_t n) { v_.resize(n); }
    void append(const Vertex& v) { v_.push_back(v); }
    void setPrimitiveType(PrimitiveType t) { type_ = t; }
    PrimitiveType getPrimitiveType() const { return type_; }
    FloatRect getBounds() const;
    void draw(RenderTarget& target, RenderStates states) const override;
private:
    PrimitiveType type_ = Points;
    std::vector<Vertex> v_;
};

class Sprite : public Drawable, public Transformable {
public:
    Sprite() = default;
    explicit Sprite(const Texture& t) { setTexture(t, true); }
    Sprite(const Texture& t, const IntRect& r) { setTexture(t); setTextureRect(r); }
    void setTexture(const Texture& t, bool resetRect = false) {
        if (resetRect || (!tex_ && rect_ == IntRect())) rect_ = IntRect(0, 0, t.getSize().x, t.getSize().y);
        tex_ = &t;
    }
    void setTextureRect(const IntRect& r) { rect_ = r; }
    void setColor(const Color& c) { color_ = c; }
    const Texture* getTexture() const { return tex_; }
    const IntRect& getTextureRect() const { return rect_; }
    const Color& getColor() const { return color_; }
    FloatRect getLocalBounds() const { return FloatRect(0, 0, fabsf((float)rect_.width), fabsf((float)rect_.height)); }
    FloatRect getGlobalBounds() const { return getTransform().transformRect(getLocalBounds()); }
    void draw(RenderTarget& target, RenderStates states) const override;
private:
    const Texture* tex_ = nullptr;
    IntRect rect_;
    Color color_ = Color::White;
};

class Shape : public Drawable, public Transformable {
public:
    void setFillColor(const Color& c) { fill_ = c; }
    void setOutlineColor(const Color& c) { outline_ = c; }
    void setOutlineThickness(float t) { thick_ = t; }
    void setTexture(const Texture* t, bool resetRect = false) { tex_ = t; if (t && resetRect) texRect_ = IntRect(0, 0, t->getSize().x, t->getSize().y); }
    void setTextureRect(const IntRect& r) { texRect_ = r; }
    const Color& getFillColor() const { return fill_; }
    const Color& getOutlineColor() const { return outline_; }
    float getOutlineThickness() const { return thick_; }
    virtual size_t getPointCount() const = 0;
    virtual Vector2f getPoint(size_t i) const = 0;
    FloatRect getLocalBounds() const;
    FloatRect getGlobalBounds() const { return getTransform().transformRect(getLocalBounds()); }
    void draw(RenderTarget& target, RenderStates states) const override;
protected:
    Color fill_ = Color::White, outline_ = Color::White;
    float thick_ = 0;
    const Texture* tex_ = nullptr;
    IntRect texRect_;
};

class RectangleShape : public Shape {
public:
    explicit RectangleShape(const Vector2f& s = Vector2f(0, 0)) : size_(s) {}
    void setSize(const Vector2f& s) { size_ = s; }
    const Vector2f& getSize() const { return size_; }
    size_t getPointCount() const override { return 4; }
    Vector2f getPoint(size_t i) const override {
        switch (i) { default: case 0: return {0, 0}; case 1: return {size_.x, 0}; case 2: return {size_.x, size_.y}; case 3: return {0, size_.y}; }
    }
private:
    Vector2f size_;
};

class CircleShape : public Shape {
public:
    explicit CircleShape(float r = 0, size_t n = 30) : r_(r), n_(n) {}
    void setRadius(float r) { r_ = r; }
    float getRadius() const { return r_; }
    void setPointCount(size_t n) { n_ = n; }
    size_t getPointCount() const override { return n_; }
    Vector2f getPoint(size_t i) const override {
        float a = i * 2 * 3.14159265f / n_ - 3.14159265f / 2;
        return {r_ + cosf(a) * r_, r_ + sinf(a) * r_};
    }
private:
    float r_; size_t n_;
};

class ConvexShape : public Shape {
public:
    explicit ConvexShape(size_t n = 0) : p_(n) {}
    void setPointCount(size_t n) { p_.resize(n); }
    void setPoint(size_t i, const Vector2f& p) { p_[i] = p; }
    size_t getPointCount() const override { return p_.size(); }
    Vector2f getPoint(size_t i) const override { return p_[i]; }
private:
    std::vector<Vector2f> p_;
};

class View {
public:
    View() : center_(480, 272), size_(960, 544) {}
    View(const FloatRect& r) { reset(r); }
    View(const Vector2f& c, const Vector2f& s) : center_(c), size_(s) {}
    void setCenter(float x, float y) { center_ = {x, y}; }
    void setCenter(const Vector2f& c) { center_ = c; }
    void setSize(float w, float h) { size_ = {w, h}; }
    void setSize(const Vector2f& s) { size_ = s; }
    void setRotation(float a) { rot_ = a; }
    void setViewport(const FloatRect& v) { viewport_ = v; }
    void reset(const FloatRect& r) { center_ = {r.left + r.width / 2, r.top + r.height / 2}; size_ = {r.width, r.height}; rot_ = 0; }
    void move(float x, float y) { center_.x += x; center_.y += y; }
    void move(const Vector2f& o) { move(o.x, o.y); }
    void zoom(float f) { size_ *= f; }
    void rotate(float a) { rot_ += a; }
    const Vector2f& getCenter() const { return center_; }
    const Vector2f& getSize() const { return size_; }
    float getRotation() const { return rot_; }
    const FloatRect& getViewport() const { return viewport_; }
    // Mundo → píxeles del destino (w x h): la CPU aplica esto a cada vértice.
    Transform toPixels(float w, float h) const;
private:
    Vector2f center_, size_;
    float rot_ = 0;
    FloatRect viewport_{0, 0, 1, 1};
};

class RenderTarget {
public:
    virtual ~RenderTarget() = default;
    void clear(const Color& c = Color::Black);
    void setView(const View& v) { view_ = v; }
    const View& getView() const { return view_; }
    const View& getDefaultView() const { return default_; }
    Vector2f mapPixelToCoords(const Vector2i& p) const { return mapPixelToCoords(p, view_); }
    Vector2f mapPixelToCoords(const Vector2i& p, const View& v) const;
    Vector2i mapCoordsToPixel(const Vector2f& p) const { return mapCoordsToPixel(p, view_); }
    Vector2i mapCoordsToPixel(const Vector2f& p, const View& v) const;
    void draw(const Drawable& d, const RenderStates& s = RenderStates::Default) { d.draw(*this, s); }
    void draw(const Vertex* v, size_t n, PrimitiveType type, const RenderStates& s = RenderStates::Default);
    virtual Vector2u getSize() const = 0;
    void resetGLStates() {}
    void pushGLStates() {}
    void popGLStates() {}
protected:
    void initViews(unsigned w, unsigned h) {
        default_.reset(FloatRect(0, 0, (float)w, (float)h)); view_ = default_;
    }
    virtual void activate() = 0;
    View view_, default_;
};

class RenderTexture : public RenderTarget {
public:
    ~RenderTexture() override;
    bool create(unsigned w, unsigned h, bool depth = false);
    void setSmooth(bool) {}
    void display();
    const Texture& getTexture() const { return tex_; }
    Vector2u getSize() const override { return tex_.getSize(); }
protected:
    void activate() override;
private:
    gfx::Target* t_ = nullptr;
    Texture tex_;
};

class RenderWindow : public RenderTarget {
public:
    RenderWindow() { initViews(960, 544); }
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    void display();
    void setFramerateLimit(unsigned) {}
    void setVerticalSyncEnabled(bool) {}
    void setKeyRepeatEnabled(bool) {}
    void setMouseCursorVisible(bool) {}
    Vector2u getSize() const override { return {960, 544}; }
protected:
    void activate() override;
private:
    bool open_ = true;
};

}  // namespace sf
