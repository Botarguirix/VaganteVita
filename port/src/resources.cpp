#include "resources.h"
#include "gfx.h"
#include "log.h"
#include "vra.h"
#include <psp2/kernel/threadmgr.h>
#include <deque>

namespace res {
namespace {
struct Decoded { std::string name; int w = 0, h = 0; std::vector<uint8_t> rgba; };

Vra* g_vra = nullptr;
SceUID g_mtx = -1, g_sema = -1, g_thread = -1;
volatile bool g_run = false;
std::deque<std::string> g_todo;          // por leer y descodificar (hilo de carga)
std::deque<Decoded*> g_ready;
std::deque<std::string> g_prefixes;    // grupos pedidos, por expandir (hilo de carga)            // descodificadas, por subir (hilo principal)
std::unordered_map<std::string, GfxTexture*> g_tex;
Stats g_st;
volatile int g_busy = 0;
bool pendingPart = false;              // una imagen grande a medio subir                 // 1 mientras el hilo de carga tiene una imagen entre manos

struct Lock { Lock() { sceKernelLockMutex(g_mtx, 1, nullptr); } ~Lock() { sceKernelUnlockMutex(g_mtx, 1); } };

}  // namespace
static unsigned expand(const std::string& prefix);
namespace {
int loader(SceSize, void*) {
    std::vector<uint8_t> file;
    while (g_run) {
        sceKernelWaitSema(g_sema, 1, nullptr);
        if (!g_run) break;
        std::string pre;
        { Lock l; if (!g_prefixes.empty()) { pre = g_prefixes.front(); g_prefixes.pop_front(); } }
        if (!pre.empty()) {
            unsigned n = expand(pre);
            sceKernelSignalSema(g_sema, (int)n);
            Lock l; if (g_prefixes.empty() && g_todo.empty()) g_busy = 0;
            continue;
        }
        std::string name;
        { Lock l; if (g_todo.empty()) continue; name = g_todo.front(); g_todo.pop_front(); g_busy = 1; }
        uint64_t t0 = logNowUs();
        bool ok = g_vra->read(name, file);
        uint64_t t1 = logNowUs();
        Decoded* d = new Decoded;
        d->name = name;
        ok = ok && gfx::decodePng(file.data(), file.size(), d->w, d->h, d->rgba);
        uint64_t t2 = logNowUs();
        Lock l;
        g_st.readMs += (t1 - t0) / 1e3; g_st.decodeMs += (t2 - t1) / 1e3;
        if (ok) { g_ready.push_back(d); g_st.decoded++; }
        else { delete d; g_st.failed++; LOGE("[recursos] no se pudo cargar %s", name.c_str()); }
        g_busy = 0;
    }
    return sceKernelExitDeleteThread(0);
}
}  // namespace

bool init(Vra* vra) {
    g_vra = vra;
    g_mtx = sceKernelCreateMutex("vg_res", 0, 0, nullptr);
    g_sema = sceKernelCreateSema("vg_res", 0, 0, 1 << 20, nullptr);
    // núcleo 2, prioridad 180: por debajo del descodificador AAC (0x50) y del hilo principal
    g_thread = sceKernelCreateThread("vg_res", loader, 180, 64 * 1024, 0, 0x40000 /* núcleo 2 */, nullptr);
    g_run = g_mtx >= 0 && g_sema >= 0 && g_thread >= 0 && sceKernelStartThread(g_thread, 0, nullptr) >= 0;
    LOGI("recursos: hilo de carga %s", g_run ? "en el núcleo 2" : "NO arrancó (se cargará en el hilo principal)");
    return g_run;
}

void shutdown() {
    if (g_run) { g_run = false; sceKernelSignalSema(g_sema, 1); sceKernelWaitThreadEnd(g_thread, nullptr, nullptr); }
    for (auto& kv : g_tex) gfx::destroyTexture(kv.second);
    g_tex.clear();
    for (auto* d : g_ready) delete d;
    g_ready.clear();
}

// Recorre el índice de data.vra (2395 entradas, ~7 ms) y encola lo que empieza por prefix. Lo hace el hilo de carga.
static unsigned expand(const std::string& prefix) {
    uint64_t t0 = logNowUs();
    std::vector<std::string> found;
    g_vra->forEach([&](const std::string& s) {
        size_t L = s.size();
        if (L > 4 && !s.compare(L - 4, 4, ".png") && !s.compare(0, prefix.size(), prefix)) found.push_back(s);
    });
    Lock l;
    unsigned n = 0;
    for (auto& s : found) if (!g_tex.count(s)) { g_todo.push_back(s); n++; }
    g_st.queued += n;
    g_st.requestMs += (logNowUs() - t0) / 1e3;
    return n;
}

unsigned request(const std::string& prefix) {
    if (!g_run) return expand(prefix);
    { Lock l; g_prefixes.push_back(prefix); g_busy = 1; }
    sceKernelSignalSema(g_sema, 1);
    return 0;   // se cuentan en stats().queued cuando el hilo de carga las encuentra
}

void pump(double budgetMs) {
    if (!g_run) {   // sin hilo: cargar aquí, una por frame
        std::string name;
        { Lock l; if (g_todo.empty()) return; name = g_todo.front(); g_todo.pop_front(); }
        std::vector<uint8_t> f; Decoded d;
        if (g_vra->read(name, f) && gfx::decodePng(f.data(), f.size(), d.w, d.h, d.rgba)) {
            g_tex[name] = gfx::createTexture(d.w, d.h, d.rgba.data()); g_st.uploaded++; g_st.bytesRgba += d.rgba.size();
        }
        return;
    }
    // Las imágenes grandes se suben por franjas de ~32 KiB repartidas entre frames (una de 1 MiB costaba 8,5 ms de golpe
    // y daba frames de 20–25 ms, build 057). No se entregan con get() hasta estar completas.
    static Decoded* part = nullptr;
    static GfxTexture* partTex = nullptr;
    static int partRow = 0;
    const size_t kStrip = 32 * 1024;
    uint64_t t0 = logNowUs();
    while ((logNowUs() - t0) / 1e3 < budgetMs) {
        if (part) {
            int rows = (int)(kStrip / ((size_t)part->w * 4)); if (rows < 1) rows = 1;
            if (partRow + rows > part->h) rows = part->h - partRow;
            gfx::updateTexture(partTex, 0, partRow, part->w, rows, part->rgba.data() + (size_t)partRow * part->w * 4);
            partRow += rows;
            if (partRow >= part->h) {
                GfxTexture*& slot = g_tex[part->name];
                if (slot) gfx::destroyTexture(slot);
                slot = partTex;
                g_st.uploaded++; g_st.bytesRgba += part->rgba.size();
                delete part; part = nullptr; partTex = nullptr;
            }
            continue;
        }
        Decoded* d;
        { Lock l; if (g_ready.empty()) break; d = g_ready.front(); g_ready.pop_front(); }
        if (d->rgba.size() > kStrip) { part = d; partRow = 0; partTex = gfx::createTexture(d->w, d->h, nullptr); continue; }
        GfxTexture*& slot = g_tex[d->name];
        if (slot) gfx::destroyTexture(slot);
        slot = gfx::createTexture(d->w, d->h, d->rgba.data());
        g_st.uploaded++; g_st.bytesRgba += d->rgba.size();
        delete d;
    }
    pendingPart = part != nullptr;
    double ms = (logNowUs() - t0) / 1e3;
    g_st.uploadMs += ms;
    if (ms > g_st.maxUploadFrameMs) g_st.maxUploadFrameMs = ms;
}

bool idle() { Lock l; return g_prefixes.empty() && g_todo.empty() && g_ready.empty() && !g_busy && !pendingPart; }

GfxTexture* get(const std::string& name) { auto it = g_tex.find(name); return it == g_tex.end() ? nullptr : it->second; }

unsigned release(const std::string& prefix) {
    unsigned n = 0;
    for (auto it = g_tex.begin(); it != g_tex.end();) {
        if (it->first.compare(0, prefix.size(), prefix) == 0) { gfx::destroyTexture(it->second); it = g_tex.erase(it); n++; }
        else ++it;
    }
    return n;
}

const Stats& stats() { return g_st; }
void resetStats() { Lock l; g_st = Stats(); }
size_t loadedCount() { return g_tex.size(); }

}  // namespace res
