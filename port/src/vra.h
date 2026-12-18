// Lector de data.vra en la Vita (código propio).
// Formato: zlib( u32 versión, u16 n, n × { u32 lnombre, nombre, u32 tamaño, datos }, tablas finales ).
// La primera vez se descomprime a ux0:data/vagante/cache/data.raw y se guarda el índice; después se lee con sceIo.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

struct VraEntry { uint32_t off, size; };

class Vra {
public:
    bool open(const char* vraPath, const char* cacheDir);
    bool read(const std::string& name, std::vector<uint8_t>& out) const;
    const VraEntry* find(const std::string& name) const;
    // Tablas del final del archivo (rooms.json, palettes.json, attacks.json): mismo formato de entrada.
    bool readTail(const std::string& name, std::vector<uint8_t>& out) const;
    size_t count() const { return index_.size(); }
    std::vector<std::string> names(const char* suffix) const {   // entradas que acaban en suffix (p. ej. ".png")
        std::vector<std::string> r; size_t n = strlen(suffix);
        for (auto& kv : index_) if (kv.first.size() >= n && !kv.first.compare(kv.first.size() - n, n, suffix)) r.push_back(kv.first);
        return r;
    }
    template <class F> void forEach(F f) const { for (auto& kv : index_) f(kv.first); }   // sin copiar nombres
    uint32_t tailOffset() const { return tail_; }
private:
    bool unpack(const char* vraPath, const std::string& raw);
    bool buildIndex(const std::string& raw);
    int fd_ = -1;
    uint32_t tail_ = 0;
    std::unordered_map<std::string, VraEntry> index_;
};
