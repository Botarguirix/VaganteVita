#include "ini.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <vector>

std::string Ini::lower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

static std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

bool Ini::loadFromMemory(const char* text, size_t len) {
    std::string sec;
    size_t i = 0;
    if (len >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) i = 3;  // BOM
    while (i < len) {
        size_t e = i;
        while (e < len && text[e] != '\n') e++;
        std::string line = trim(std::string(text + i, e - i));
        i = e + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            size_t c = line.find(']');
            sec = lower(trim(line.substr(1, c == std::string::npos ? std::string::npos : c - 1)));
            continue;
        }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string v = trim(line.substr(eq + 1));
        if (v.size() >= 2 && v.front() == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
        data_[sec][lower(trim(line.substr(0, eq)))] = v;
    }
    return true;
}

bool Ini::load(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    std::vector<char> buf;
    char tmp[4096];
    size_t n;
    while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) buf.insert(buf.end(), tmp, tmp + n);
    fclose(f);
    return loadFromMemory(buf.data(), buf.size());
}

bool Ini::save(const char* path) const {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    for (auto& s : data_) {
        if (!s.first.empty()) fprintf(f, "[%s]\n", s.first.c_str());
        for (auto& kv : s.second) fprintf(f, "%s = %s\n", kv.first.c_str(), kv.second.c_str());
        fprintf(f, "\n");
    }
    fclose(f);
    return true;
}

bool Ini::has(const std::string& sec, const std::string& key) const {
    auto s = data_.find(lower(sec));
    return s != data_.end() && s->second.count(lower(key));
}

std::string Ini::get(const std::string& sec, const std::string& key, const std::string& def) const {
    auto s = data_.find(lower(sec));
    if (s == data_.end()) return def;
    auto k = s->second.find(lower(key));
    return k == s->second.end() ? def : k->second;
}

int Ini::getInt(const std::string& sec, const std::string& key, int def) const {
    std::string v = get(sec, key);
    if (v.empty()) return def;
    char* end; long r = strtol(v.c_str(), &end, 10);
    return end == v.c_str() ? def : (int)r;
}

float Ini::getFloat(const std::string& sec, const std::string& key, float def) const {
    std::string v = get(sec, key);
    if (v.empty()) return def;
    for (auto& c : v) if (c == ',') c = '.';   // admite coma decimal
    char* end; float r = strtof(v.c_str(), &end);
    return end == v.c_str() ? def : r;
}

bool Ini::getBool(const std::string& sec, const std::string& key, bool def) const {
    std::string v = lower(get(sec, key));
    if (v == "1" || v == "si" || v == "sí" || v == "true" || v == "on" || v == "yes") return true;
    if (v == "0" || v == "no" || v == "false" || v == "off") return false;
    return def;
}

void Ini::set(const std::string& sec, const std::string& key, const std::string& value) { data_[lower(sec)][lower(key)] = value; }

size_t Ini::size() const {
    size_t n = 0;
    for (auto& s : data_) n += s.second.size();
    return n;
}
