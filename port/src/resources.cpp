#include "resources.h"
#include "audio.h"
#include "dxt.h"
#include "gfx.h"
#include "log.h"
#include "vra.h"
#include <unordered_set>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <cstring>
#include <deque>

// Cada grupo (prefijo) lo resuelve entero el hilo de carga (núcleo 2):
// - imágenes .png → RGBA, o DXT5 si el modo DXT está activo (w y h múltiplos de 4; las demás siguen en RGBA);
// - sonidos .wav → PCM s16 (::SoundBuffer), listos para audio::play;
// - en modo DXT, el grupo entero se guarda una vez en ux0:data/vagante/cache/dxt/<grupo>.vdx y las siguientes veces se lee
//   de ahí de una sola vez (ni PNG ni compresión). Se rehace si cambia algún archivo de data.vra (tamaño o nombre).
// El hilo principal solo sube a la GPU (pump) con un presupuesto por frame.

namespace res {
namespace {
enum Kind : uint8_t { K_RGBA = 0, K_DXT5 = 1, K_WAV = 2 };
struct Decoded {
    std::string name;
    Kind kind = K_RGBA;
    int w = 0, h = 0;
    std::vector<uint8_t> data;   // RGBA o bloques DXT5
    ::SoundBuffer* snd = nullptr;
};

const char* kCacheDir = "ux0:data/vagante/cache/dxt";
Vra* g_vra = nullptr;
SceUID g_mtx = -1, g_sema = -1, g_thread = -1;
volatile bool g_run = false;
bool g_dxtMode = false;
struct Job { std::string key; std::vector<std::string> files; };   // files vacío → todo lo que empieza por key
std::deque<Job> g_prefixes;              // grupos pedidos (hilo de carga)
std::deque<Decoded*> g_ready;            // listos para subir (hilo principal)
std::unordered_map<std::string, GfxTexture*> g_tex;
std::unordered_map<std::string, ::SoundBuffer*> g_snd;
std::unordered_set<std::string> g_pinned;   // de requestFiles: release() por prefijo no las toca
// Liberación por partes: release() saca los nombres al momento y pump() destruye poco a poco (2092 de golpe = 45 ms).
std::deque<std::string> g_releaseQ;   // prefijos liberados que aún están en las tablas
std::deque<GfxTexture*> g_freeTex;
struct DeadSound { ::SoundBuffer* sb; uint64_t at; };   // se borra 100 ms después de callarlo (el mezclador lo suelta)
std::deque<DeadSound> g_freeSnd;
Stats g_st;
volatile int g_busy = 0;
bool g_pendingPart = false;

struct Lock { Lock() { sceKernelLockMutex(g_mtx, 1, nullptr); } ~Lock() { sceKernelUnlockMutex(g_mtx, 1); } };

void push(Decoded* d) { Lock l; g_ready.push_back(d); g_st.decoded++; }

std::string cachePath(const std::string& prefix) {
    std::string f = prefix;
    for (char& c : f) if (c == '/' || c == '\\' || c == ':') c = '_';
    return std::string(kCacheDir) + "/" + f + ".vdx";
}

// archivo de caché: "VDX1", u32 n, n × { u16 lnombre, nombre, u32 tamaño en data.vra, u8 tipo, u16 w, u16 h, u32 len, datos }
template <class T> void put(std::vector<uint8_t>& b, T v) { size_t p = b.size(); b.resize(p + sizeof v); memcpy(&b[p], &v, sizeof v); }

bool readCache(const std::string& prefix, const std::vector<std::string>& names) {
    std::string path = cachePath(prefix);
    SceIoStat st;
    if (sceIoGetstat(path.c_str(), &st) < 0 || st.st_size < 8) return false;
    uint64_t t0 = logNowUs();
    std::vector<uint8_t> b((size_t)st.st_size);
    SceUID fd = sceIoOpen(path.c_str(), SCE_O_RDONLY, 0);
    if (fd < 0) return false;
    bool okRead = sceIoRead(fd, b.data(), b.size()) == (int)b.size();
    sceIoClose(fd);
    if (!okRead || memcmp(b.data(), "VDX1", 4)) return false;
    uint32_t n; memcpy(&n, &b[4], 4);
    if (n != names.size()) return false;
    std::vector<Decoded*> out;   // se valida todo antes de entregar nada
    size_t p = 8;
    bool ok = true;
    for (uint32_t i = 0; i < n && ok; i++) {
        uint16_t ln, w, h; uint32_t src, len; uint8_t kind;
        if (p + 2 > b.size()) { ok = false; break; }
        memcpy(&ln, &b[p], 2); p += 2;
        if (p + ln + 15 > b.size()) { ok = false; break; }
        std::string name((const char*)&b[p], ln); p += ln;
        memcpy(&src, &b[p], 4); p += 4; kind = b[p++]; memcpy(&w, &b[p], 2); p += 2; memcpy(&h, &b[p], 2); p += 2;
        memcpy(&len, &b[p], 4); p += 4;
        const VraEntry* e = g_vra->find(name);
        if (!e || e->size != src || p + len > b.size()) { ok = false; break; }
        Decoded* d = new Decoded; d->name = name; d->kind = (Kind)kind; d->w = w; d->h = h;
        d->data.assign(b.begin() + p, b.begin() + p + len); p += len;
        out.push_back(d);
    }
    if (!ok) { for (auto* d : out) delete d; LOGI("[recursos] caché %s no vale: se rehace", path.c_str()); return false; }
    { Lock l; g_st.cacheHits++; g_st.cacheMs += (logNowUs() - t0) / 1e3; g_st.cacheBytes += b.size(); }
    for (auto* d : out) push(d);
    return true;
}

void loadGroup(const Job& job) {
    const std::string& prefix = job.key;
    uint64_t t0 = logNowUs();
    std::vector<std::string> png, wav;
    auto add = [&](const std::string& s) {
        size_t L = s.size();
        if (L < 5) return;
        if (!s.compare(L - 4, 4, ".png")) png.push_back(s);
        else if (!s.compare(L - 4, 4, ".wav")) wav.push_back(s);
    };
    if (job.files.empty()) {
        g_vra->forEach([&](const std::string& s) { if (!s.compare(0, prefix.size(), prefix)) add(s); });
    } else {
        for (auto& f : job.files) {
            if (g_vra->find(f)) add(f);
            else { Lock l; g_st.failed++; LOGE("[recursos] no está en data.vra: %s", f.c_str()); }
        }
    }
    { Lock l; g_st.queued += png.size() + wav.size(); g_st.requestMs += (logNowUs() - t0) / 1e3; }

    std::vector<uint8_t> file;
    for (auto& name : wav) {
        uint64_t a = logNowUs();
        ::SoundBuffer* sb = new ::SoundBuffer;
        bool ok = g_vra->read(name, file) && sb->loadWav(file.data(), file.size());
        { Lock l; g_st.soundMs += (logNowUs() - a) / 1e3; if (ok) g_st.soundBytes += sb->pcm.size() * 2; }
        if (!ok) { delete sb; Lock l; g_st.failed++; LOGE("[recursos] no se pudo cargar %s", name.c_str()); continue; }
        Decoded* d = new Decoded; d->name = name; d->kind = K_WAV; d->snd = sb;
        push(d);
    }

    if (png.empty()) return;
    if (g_dxtMode && readCache(prefix, png)) return;

    std::vector<uint8_t> pack;
    if (g_dxtMode) { pack.insert(pack.end(), {'V', 'D', 'X', '1'}); put<uint32_t>(pack, (uint32_t)png.size()); }
    bool packOk = true;
    for (auto& name : png) {
        uint64_t a = logNowUs();
        bool ok = g_vra->read(name, file);
        uint64_t b = logNowUs();
        Decoded* d = new Decoded; d->name = name;
        ok = ok && gfx::decodePng(file.data(), file.size(), d->w, d->h, d->data);
        uint64_t c = logNowUs();
        if (ok && g_dxtMode && !(d->w & 3) && !(d->h & 3)) {
            std::vector<uint8_t> blocks;
            dxt::compressDxt5(d->data.data(), d->w, d->h, blocks);
            d->data.swap(blocks); d->kind = K_DXT5;
        }
        uint64_t e = logNowUs();
        { Lock l; g_st.readMs += (b - a) / 1e3; g_st.decodeMs += (c - b) / 1e3; g_st.compressMs += (e - c) / 1e3; }
        if (!ok) { delete d; packOk = false; Lock l; g_st.failed++; LOGE("[recursos] no se pudo cargar %s", name.c_str()); continue; }
        if (g_dxtMode) {
            put<uint16_t>(pack, (uint16_t)name.size()); pack.insert(pack.end(), name.begin(), name.end());
            put<uint32_t>(pack, g_vra->find(name)->size); pack.push_back((uint8_t)d->kind);
            put<uint16_t>(pack, (uint16_t)d->w); put<uint16_t>(pack, (uint16_t)d->h);
            put<uint32_t>(pack, (uint32_t)d->data.size()); pack.insert(pack.end(), d->data.begin(), d->data.end());
        }
        push(d);
    }
    if (g_dxtMode && packOk) {
        uint64_t a = logNowUs();
        std::string path = cachePath(prefix), tmp = path + ".tmp";
        SceUID fd = sceIoOpen(tmp.c_str(), SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
        bool ok = fd >= 0 && sceIoWrite(fd, pack.data(), pack.size()) == (int)pack.size();
        if (fd >= 0) sceIoClose(fd);
        if (ok) { sceIoRemove(path.c_str()); ok = sceIoRename(tmp.c_str(), path.c_str()) >= 0; }
        Lock l; g_st.cacheWrites++; g_st.cacheWriteMs += (logNowUs() - a) / 1e3;
        if (!ok) LOGE("[recursos] no se pudo guardar la caché %s", path.c_str());
    }
}

int loader(SceSize, void*) {
    while (g_run) {
        sceKernelWaitSema(g_sema, 1, nullptr);
        if (!g_run) break;
        Job job;
        { Lock l; if (g_prefixes.empty()) continue; job = std::move(g_prefixes.front()); g_prefixes.pop_front(); g_busy = 1; }
        loadGroup(job);
        Lock l; g_busy = 0;
    }
    return sceKernelExitDeleteThread(0);
}
}  // namespace

static bool releasable(const std::string& name, const std::string& prefix);
static bool drainRelease(uint64_t t0, double budgetMs);

bool init(Vra* vra) {
    g_vra = vra;
    sceIoMkdir("ux0:data/vagante/cache", 0777);
    sceIoMkdir(kCacheDir, 0777);
    g_mtx = sceKernelCreateMutex("vg_res", 0, 0, nullptr);
    g_sema = sceKernelCreateSema("vg_res", 0, 0, 1 << 20, nullptr);
    // núcleo 2, prioridad 180: por debajo del descodificador AAC (0x50) y del hilo principal
    g_thread = sceKernelCreateThread("vg_res", loader, 180, 64 * 1024, 0, 0x40000 /* núcleo 2 */, nullptr);
    g_run = g_mtx >= 0 && g_sema >= 0 && g_thread >= 0 && sceKernelStartThread(g_thread, 0, nullptr) >= 0;
    LOGI("recursos: hilo de carga %s", g_run ? "en el núcleo 2" : "NO arrancó (se cargará en el hilo principal)");
    return g_run;
}

void setDxt(bool on) { g_dxtMode = on; }
bool dxtMode() { return g_dxtMode; }

void shutdown() {
    if (g_run) { g_run = false; sceKernelSignalSema(g_sema, 1); sceKernelWaitThreadEnd(g_thread, nullptr, nullptr); }
    for (auto* t : g_freeTex) gfx::destroyTexture(t);
    g_freeTex.clear();
    for (auto& d : g_freeSnd) delete d.sb;
    g_freeSnd.clear();
    for (auto& kv : g_tex) gfx::destroyTexture(kv.second);
    g_tex.clear();
    for (auto& kv : g_snd) delete kv.second;
    g_snd.clear();
    for (auto* d : g_ready) { delete d->snd; delete d; }
    g_ready.clear();
}

static void enqueue(Job job) {
    if (!g_run) { loadGroup(job); return; }
    { Lock l; g_prefixes.push_back(std::move(job)); g_busy = 1; }
    sceKernelSignalSema(g_sema, 1);
}

unsigned request(const std::string& prefix) {
    enqueue(Job{prefix, {}});
    return 0;   // se cuentan en stats().queued cuando el hilo de carga los encuentra
}

void requestFiles(const std::string& key, const std::vector<std::string>& files) {
    if (files.empty()) return;
    for (auto& f : files) g_pinned.insert(f);
    enqueue(Job{key, files});
}

bool waitFor(const std::string& name, double timeoutMs) {
    uint64_t t0 = logNowUs();
    while (!g_tex.count(name) && !g_snd.count(name)) {
        if ((logNowUs() - t0) / 1e3 > timeoutMs) return false;
        pump(50.0);
        if (!g_tex.count(name) && !g_snd.count(name)) sceKernelDelayThread(500);
    }
    return true;
}

void pump(double budgetMs) {
    // Las imágenes RGBA grandes se suben por franjas de ~32 KiB repartidas entre frames (una de 1 MiB costaba 8,5 ms de
    // golpe y daba frames de 20–25 ms, build 057). No se entregan con get() hasta estar completas.
    static Decoded* part = nullptr;
    static GfxTexture* partTex = nullptr;
    static int partRow = 0;
    const size_t kStrip = 32 * 1024;
    uint64_t t0 = logNowUs();
    // primero lo que hay que liberar (también con el presupuesto del frame)
    drainRelease(t0, budgetMs);
    while (!g_freeTex.empty() && (logNowUs() - t0) / 1e3 < budgetMs) {
        gfx::destroyTexture(g_freeTex.front()); g_freeTex.pop_front(); g_st.freed++;
    }
    while (!g_freeSnd.empty() && logNowUs() - g_freeSnd.front().at > 100000 && (logNowUs() - t0) / 1e3 < budgetMs) {
        delete g_freeSnd.front().sb; g_freeSnd.pop_front(); g_st.freed++;
    }
    while ((logNowUs() - t0) / 1e3 < budgetMs) {
        if (part) {
            int rows = (int)(kStrip / ((size_t)part->w * 4)); if (rows < 1) rows = 1;
            if (partRow + rows > part->h) rows = part->h - partRow;
            gfx::updateTexture(partTex, 0, partRow, part->w, rows, part->data.data() + (size_t)partRow * part->w * 4);
            partRow += rows;
            if (partRow >= part->h) {
                GfxTexture*& slot = g_tex[part->name];
                if (slot) gfx::destroyTexture(partTex);   // ya estaba: se queda la de antes (alguien puede tenerla)
                else slot = partTex;
                g_st.uploaded++; g_st.bytesRgba += (size_t)part->w * part->h * 4;
                delete part; part = nullptr; partTex = nullptr;
            }
            continue;
        }
        Decoded* d;
        { Lock l; if (g_ready.empty()) break; d = g_ready.front(); g_ready.pop_front(); }
        if (d->kind == K_WAV) {
            ::SoundBuffer*& slot = g_snd[d->name];
            if (slot) delete d->snd;   // ya estaba: se queda el de antes (puede estar sonando)
            else slot = d->snd;
            g_st.sounds++;
            delete d;
            continue;
        }
        if (d->kind == K_RGBA && d->data.size() > kStrip) {
            part = d; partRow = 0; partTex = gfx::createTexture(d->w, d->h, nullptr); continue;
        }
        GfxTexture*& slot = g_tex[d->name];
        if (slot) { delete d; continue; }   // ya estaba: se queda la de antes
        slot = d->kind == K_DXT5 ? gfx::createTextureDxt5(d->w, d->h, d->data.data()) : gfx::createTexture(d->w, d->h, d->data.data());
        g_st.uploaded++; g_st.bytesRgba += (size_t)d->w * d->h * 4;
        if (d->kind == K_DXT5) g_st.dxtImages++;
        delete d;
    }
    g_pendingPart = part != nullptr;
    double ms = (logNowUs() - t0) / 1e3;
    g_st.uploadMs += ms;
    if (ms > g_st.maxUploadFrameMs) g_st.maxUploadFrameMs = ms;
}

bool idle() { Lock l; return g_prefixes.empty() && g_ready.empty() && !g_busy && !g_pendingPart; }
size_t pendingFree() { return g_releaseQ.size() + g_freeTex.size() + g_freeSnd.size(); }

static bool releasableAny(const std::string& name);
static bool beingReleased(const std::string& name) { return releasableAny(name); }
GfxTexture* get(const std::string& name) {
    auto it = g_tex.find(name);
    return it == g_tex.end() || beingReleased(name) ? nullptr : it->second;
}
GfxTexture* firstWithPrefix(const std::string& prefix) {
    GfxTexture* best = nullptr; size_t area = 0;   // la más grande del grupo, para que se vea algo
    for (auto& kv : g_tex)
        if (!kv.first.compare(0, prefix.size(), prefix) && (size_t)kv.second->w * kv.second->h > area) {
            best = kv.second; area = (size_t)kv.second->w * kv.second->h;
        }
    return best;
}
const ::SoundBuffer* sound(const std::string& name) {
    auto it = g_snd.find(name);
    return it == g_snd.end() || beingReleased(name) ? nullptr : it->second;
}

static bool releasable(const std::string& name, const std::string& prefix) {
    return !name.compare(0, prefix.size(), prefix) && !g_pinned.count(name);
}

unsigned release(const std::string& prefix) {
    // Solo se anota el prefijo: quitarlas de las tablas (11 ms con 2092, build 073) y destruirlas (45 ms, 070) se
    // hace en pump() con el presupuesto del frame. Desde ya, get()/sound() no las dan.
    // Ni siquiera se cuentan: recorrer las tablas una vez por grupo costaba 19,7 ms con 30 grupos (build 076).
    g_releaseQ.push_back(prefix);
    return 0;
}

static bool releasableAny(const std::string& name) {
    for (auto& p : g_releaseQ) if (releasable(name, p)) return true;
    return false;
}

// Saca de las tablas lo de los prefijos liberados, hasta agotar el presupuesto; sigue en el frame siguiente desde el
// mismo punto (cursor = clave por la que iba). Una pasada atiende a todos los prefijos a la vez. Si entre frames se
// suben texturas y la tabla se reordena, alguna puede quedar atrás: se repiten pasadas hasta que una no quite nada.
static bool drainRelease(uint64_t t0, double budgetMs) {
    static int table = 0;            // 0 texturas, 1 sonidos
    static std::string cursor;       // vacío: desde el principio
    static unsigned removedPass = 0;
    if (g_releaseQ.empty()) return true;
    unsigned k = 0;
    auto out = [&]() { return (++k & 15) == 0 && (logNowUs() - t0) / 1e3 >= budgetMs; };
    if (table == 0) {
        auto it = cursor.empty() ? g_tex.begin() : g_tex.find(cursor);
        if (it == g_tex.end() && !cursor.empty()) it = g_tex.begin();
        for (; it != g_tex.end();) {
            if (out()) { cursor = it->first; return false; }
            if (releasableAny(it->first)) { g_freeTex.push_back(it->second); it = g_tex.erase(it); g_st.released++; removedPass++; }
            else ++it;
        }
        table = 1; cursor.clear();
    }
    auto it = cursor.empty() ? g_snd.begin() : g_snd.find(cursor);
    if (it == g_snd.end() && !cursor.empty()) it = g_snd.begin();
    for (; it != g_snd.end();) {
        if (out()) { cursor = it->first; return false; }
        if (releasableAny(it->first)) {
            audio::stopBuffer(it->second); g_freeSnd.push_back({it->second, logNowUs()}); it = g_snd.erase(it);
            g_st.released++; removedPass++;
        } else ++it;
    }
    table = 0; cursor.clear();
    if (!removedPass) g_releaseQ.clear();   // una pasada completa sin quitar nada: terminado
    removedPass = 0;
    return g_releaseQ.empty();
}

const Stats& stats() { return g_st; }
void resetStats() { Lock l; g_st = Stats(); }
size_t loadedCount() { return g_tex.size() + g_snd.size(); }

}  // namespace res
