// sf::String, sf::Font, sf::Text propios (interfaz de SFML 2.5) sobre stb_truetype.
// Las fuentes se leen de data.vra; cada tamaño tiene su atlas 1024x1024 que se rellena bajo demanda.
#pragma once
#include "Graphics.hpp"
#include <map>
#include <memory>
#include <string>

namespace sf {

class String {
public:
    String() = default;
    String(const char* s) { fromUtf8(s ? s : ""); }
    String(const std::string& s) { fromUtf8(s); }
    String(const std::u32string& s) : s_(s) {}
    String(const wchar_t* s) { while (s && *s) s_.push_back((char32_t)*s++); }
    String(const std::wstring& s) { for (wchar_t c : s) s_.push_back((char32_t)c); }
    String(char32_t c) : s_(1, c) {}
    static String fromUtf8(const char* b, const char* e) { String r; r.fromUtf8(std::string(b, e)); return r; }
    std::string toAnsiString() const;
    std::string toUtf8String() const { return toAnsiString(); }
    std::wstring toWideString() const { return std::wstring(s_.begin(), s_.end()); }
    operator std::string() const { return toAnsiString(); }
    size_t getSize() const { return s_.size(); }
    bool isEmpty() const { return s_.empty(); }
    void clear() { s_.clear(); }
    char32_t operator[](size_t i) const { return s_[i]; }
    String& operator+=(const String& o) { s_ += o.s_; return *this; }
    String operator+(const String& o) const { String r = *this; r += o; return r; }
    bool operator==(const String& o) const { return s_ == o.s_; }
    bool operator!=(const String& o) const { return s_ != o.s_; }
    const std::u32string& data() const { return s_; }
    static const size_t InvalidPos = (size_t)-1;
private:
    void fromUtf8(const std::string& s);
    std::u32string s_;
};

struct Glyph {
    float advance = 0;
    FloatRect bounds;     // relativo a la línea base
    IntRect textureRect;  // en el atlas del tamaño
};

class Font {
public:
    struct Info { std::string family; };
    Font();
    ~Font();
    bool loadFromFile(const std::string& vraName);
    bool loadFromMemory(const void* data, size_t size);
    const Glyph& getGlyph(uint32_t cp, unsigned size, bool bold, float outline = 0) const;
    float getKerning(uint32_t a, uint32_t b, unsigned size) const;
    float getLineSpacing(unsigned size) const;
    float getUnderlinePosition(unsigned size) const { return size * 0.1f; }
    float getUnderlineThickness(unsigned size) const { return size / 14.f; }
    const Texture& getTexture(unsigned size) const;
    const Info& getInfo() const { return info_; }
    bool hasGlyph(uint32_t cp) const;
private:
    struct Page;
    Page& page(unsigned size) const;
    std::vector<uint8_t> data_;
    struct Impl;
    std::unique_ptr<Impl> impl_;
    mutable std::map<unsigned, std::unique_ptr<Page>> pages_;
    Info info_;
};

class Text : public Drawable, public Transformable {
public:
    enum Style { Regular = 0, Bold = 1, Italic = 2, Underlined = 4, StrikeThrough = 8 };
    Text() = default;
    Text(const String& s, const Font& f, unsigned size = 30) : str_(s), font_(&f), size_(size) {}
    void setString(const String& s) { if (s != str_) { str_ = s; dirty_ = true; } }
    void setFont(const Font& f) { font_ = &f; dirty_ = true; }
    void setCharacterSize(unsigned s) { if (s != size_) { size_ = s; dirty_ = true; } }
    void setLineSpacing(float f) { lineSpacing_ = f; dirty_ = true; }
    void setLetterSpacing(float f) { letterSpacing_ = f; dirty_ = true; }
    void setStyle(uint32_t s) { style_ = s; dirty_ = true; }
    void setColor(const Color& c) { setFillColor(c); }
    void setFillColor(const Color& c) { fill_ = c; dirty_ = true; }
    void setOutlineColor(const Color& c) { outline_ = c; dirty_ = true; }
    void setOutlineThickness(float t) { thick_ = t; dirty_ = true; }
    const String& getString() const { return str_; }
    const Font* getFont() const { return font_; }
    unsigned getCharacterSize() const { return size_; }
    uint32_t getStyle() const { return style_; }
    const Color& getColor() const { return fill_; }
    const Color& getFillColor() const { return fill_; }
    const Color& getOutlineColor() const { return outline_; }
    float getOutlineThickness() const { return thick_; }
    Vector2f findCharacterPos(size_t i) const;
    FloatRect getLocalBounds() const { build(); return bounds_; }
    FloatRect getGlobalBounds() const { return getTransform().transformRect(getLocalBounds()); }
    void draw(RenderTarget& target, RenderStates states) const override;
private:
    void build() const;
    String str_;
    const Font* font_ = nullptr;
    unsigned size_ = 30;
    float lineSpacing_ = 1, letterSpacing_ = 1;
    uint32_t style_ = Regular;
    Color fill_ = Color::White, outline_ = Color::Black;
    float thick_ = 0;
    mutable bool dirty_ = true;
    mutable std::vector<Vertex> v_, vo_;  // relleno y contorno
    mutable FloatRect bounds_;
};

}  // namespace sf
