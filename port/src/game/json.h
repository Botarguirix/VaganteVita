// JSON mínimo (código propio) para leer rooms.json/palettes.json/attacks.json de data.vra en la consola.
// Sin excepciones; números como double; objetos con claves en orden.
#pragma once
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

struct JVal {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    double n = 0; bool b = false;
    std::string s;
    std::vector<JVal> a;
    std::vector<std::pair<std::string, JVal>> o;
    const JVal* get(const char* k) const { for (auto& p : o) if (p.first == k) return &p.second; return nullptr; }
    int i() const { return (int)n; }
};

class JParser {
public:
    JParser(const char* p, const char* e) : p_(p), e_(e) {}
    bool parse(JVal& v) { ws(); return val(v); }
private:
    const char *p_, *e_;
    void ws() { while (p_ < e_ && (*p_ == ' ' || *p_ == '\n' || *p_ == '\r' || *p_ == '\t')) p_++; }
    bool str(std::string& s) {
        if (*p_ != '"') return false; p_++;
        while (p_ < e_ && *p_ != '"') {
            if (*p_ == '\\' && p_ + 1 < e_) { p_++; char c = *p_++; s += c == 'n' ? '\n' : c == 't' ? '\t' : c; if (c == 'u') p_ += 4; }
            else s += *p_++;
        }
        p_++; return true;
    }
    bool val(JVal& v) {
        if (p_ >= e_) return false;
        char c = *p_;
        if (c == '{') {
            v.t = JVal::Obj; p_++; ws();
            if (*p_ == '}') { p_++; return true; }
            for (;;) {
                ws(); std::string k; if (!str(k)) return false; ws(); if (*p_++ != ':') return false; ws();
                v.o.emplace_back(std::move(k), JVal()); if (!val(v.o.back().second)) return false; ws();
                if (*p_ == ',') { p_++; continue; } if (*p_ == '}') { p_++; return true; } return false;
            }
        }
        if (c == '[') {
            v.t = JVal::Arr; p_++; ws();
            if (*p_ == ']') { p_++; return true; }
            for (;;) {
                ws(); v.a.emplace_back(); if (!val(v.a.back())) return false; ws();
                if (*p_ == ',') { p_++; continue; } if (*p_ == ']') { p_++; return true; } return false;
            }
        }
        if (c == '"') { v.t = JVal::Str; return str(v.s); }
        if (c == 't') { v.t = JVal::Bool; v.b = true; p_ += 4; return true; }
        if (c == 'f') { v.t = JVal::Bool; v.b = false; p_ += 5; return true; }
        if (c == 'n') { v.t = JVal::Null; p_ += 4; return true; }
        char* end; v.t = JVal::Num; v.n = strtod(p_, &end); if (end == p_) return false; p_ = end; return true;
    }
};
