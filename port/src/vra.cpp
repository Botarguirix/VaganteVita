#include "vra.h"
#include "log.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <zlib.h>
#include <cstring>

static bool fileSize(const std::string& p, SceOff& sz) {
    SceIoStat st;
    if (sceIoGetstat(p.c_str(), &st) < 0) return false;
    sz = st.st_size;
    return true;
}

bool Vra::unpack(const char* vraPath, const std::string& raw) {
    SceUID in = sceIoOpen(vraPath, SCE_O_RDONLY, 0);
    if (in < 0) { LOGE("[I/O] no se abre %s (0x%08X)", vraPath, in); return false; }
    std::string tmp = raw + ".part";
    SceUID out = sceIoOpen(tmp.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    if (out < 0) { sceIoClose(in); LOGE("[I/O] no se crea %s", tmp.c_str()); return false; }
    const int CH = 1 << 20;
    std::vector<uint8_t> ib(CH), ob(CH);
    z_stream z; memset(&z, 0, sizeof z);
    inflateInit(&z);
    int r = Z_OK; uint64_t total = 0; uint64_t t0 = logNowUs();
    while (r != Z_STREAM_END) {
        int n = sceIoRead(in, ib.data(), CH);
        if (n <= 0) break;
        z.next_in = ib.data(); z.avail_in = n;
        while (z.avail_in && r != Z_STREAM_END) {
            z.next_out = ob.data(); z.avail_out = CH;
            r = inflate(&z, Z_NO_FLUSH);
            if (r != Z_OK && r != Z_STREAM_END) break;
            int w = CH - z.avail_out; total += w;
            sceIoWrite(out, ob.data(), w);
        }
        if (r != Z_OK && r != Z_STREAM_END) break;
    }
    inflateEnd(&z); sceIoClose(in); sceIoClose(out);
    if (r != Z_STREAM_END) { LOGE("[I/O] zlib error %d", r); return false; }
    sceIoRename(tmp.c_str(), raw.c_str());
    LOGI("data.vra descomprimido: %llu bytes en %.1f s [I/O-bound: carga única]", total, (logNowUs() - t0) / 1e6);
    return true;
}

bool Vra::buildIndex(const std::string& raw) {
    // Lee el raw por bloques grandes (fread de newlib va a ~3 MB/s; sceIoRead con 1 MiB es mucho más rápido).
    uint8_t hdr[8];
    if (sceIoLseek(fd_, 0, SCE_SEEK_SET) < 0 || sceIoRead(fd_, hdr, 6) != 6) return false;
    uint16_t n; memcpy(&n, hdr + 4, 2);
    uint32_t p = 6;
    std::vector<char> name;
    for (unsigned i = 0; i < n; i++) {
        uint32_t ln, sz;
        sceIoLseek(fd_, p, SCE_SEEK_SET);
        if (sceIoRead(fd_, &ln, 4) != 4 || ln > 1024) return false;
        name.resize(ln);
        sceIoRead(fd_, name.data(), ln);
        sceIoRead(fd_, &sz, 4);
        p += 8 + ln;
        index_[std::string(name.data(), ln)] = {p, sz};
        p += sz;
    }
    tail_ = p;
    return true;
}

bool Vra::open(const char* vraPath, const char* cacheDir) {
    sceIoMkdir(cacheDir, 0777);
    std::string raw = std::string(cacheDir) + "/data.raw";
    SceOff sz;
    if (!fileSize(raw, sz) && !unpack(vraPath, raw)) return false;
    fd_ = sceIoOpen(raw.c_str(), SCE_O_RDONLY, 0);
    if (fd_ < 0) return false;
    uint64_t t0 = logNowUs();
    // Índice guardado: u32 n, u32 tail, n × { u32 off, u32 size, u16 lnombre, nombre }. Se lee de una vez.
    std::string idx = std::string(cacheDir) + "/index.bin";
    bool ok = false;
    SceOff isz;
    if (fileSize(idx, isz) && isz > 8) {
        std::vector<uint8_t> b(isz);
        SceUID f = sceIoOpen(idx.c_str(), SCE_O_RDONLY, 0);
        if (f >= 0 && sceIoRead(f, b.data(), isz) == (int)isz) {
            uint32_t n; memcpy(&n, &b[0], 4); memcpy(&tail_, &b[4], 4);
            size_t p = 8;
            index_.reserve(n);
            for (uint32_t i = 0; i < n && p + 10 <= b.size(); i++) {
                VraEntry e; uint16_t ln;
                memcpy(&e.off, &b[p], 4); memcpy(&e.size, &b[p + 4], 4); memcpy(&ln, &b[p + 8], 2); p += 10;
                index_.emplace(std::string((const char*)&b[p], ln), e); p += ln;
            }
            ok = index_.size() == n;
        }
        if (f >= 0) sceIoClose(f);
    }
    if (!ok) {
        index_.clear();
        ok = buildIndex(raw);
        if (ok) {
            std::vector<uint8_t> b(8);
            uint32_t n = index_.size(); memcpy(&b[0], &n, 4); memcpy(&b[4], &tail_, 4);
            for (auto& kv : index_) {
                size_t p = b.size(); uint16_t ln = kv.first.size();
                b.resize(p + 10 + ln);
                memcpy(&b[p], &kv.second.off, 4); memcpy(&b[p + 4], &kv.second.size, 4); memcpy(&b[p + 8], &ln, 2);
                memcpy(&b[p + 10], kv.first.data(), ln);
            }
            SceUID f = sceIoOpen(idx.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
            if (f >= 0) { sceIoWrite(f, b.data(), b.size()); sceIoClose(f); }
        }
    }
    LOGI("índice vra: %u entradas, tablas en %u, %.1f ms", (unsigned)index_.size(), tail_, (logNowUs() - t0) / 1e3);
    return ok;
}

const VraEntry* Vra::find(const std::string& name) const {
    auto it = index_.find(name);
    return it == index_.end() ? nullptr : &it->second;
}

bool Vra::read(const std::string& name, std::vector<uint8_t>& out) const {
    const VraEntry* e = find(name);
    if (!e) return false;
    out.resize(e->size);
    // pread: sin mover el puntero del archivo, así lo pueden usar a la vez el hilo principal y el de ResourceManager
    return sceIoPread(fd_, out.data(), e->size, e->off) == (int)e->size;
}

bool Vra::readTail(const std::string& name, std::vector<uint8_t>& out) const {
    uint32_t p = tail_;
    for (int i = 0; i < 16; i++) {
        uint32_t ln, sz;
        if (sceIoLseek(fd_, p, SCE_SEEK_SET) < 0 || sceIoRead(fd_, &ln, 4) != 4 || ln == 0 || ln > 256) return false;
        std::string n(ln, '\0');
        if (sceIoRead(fd_, &n[0], ln) != (int)ln || sceIoRead(fd_, &sz, 4) != 4) return false;
        if (n == name) {
            out.resize(sz);
            return sceIoRead(fd_, out.data(), sz) == (int)sz;
        }
        p += 8 + ln + sz;
    }
    return false;
}
