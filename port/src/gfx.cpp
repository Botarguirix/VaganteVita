#include "gfx.h"
#include "log.h"
#include <vitaGL.h>
#include <png.h>
#include <psp2/display.h>
#include <cstring>
#include <vector>

namespace gfx {
struct Target { GLuint fbo; GfxTexture tex; };
}

namespace {
const unsigned MAXV = 196608;  // 3,75 MiB de vértices por frame
std::vector<GfxVertex> g_buf;
const GfxTexture* g_tex = nullptr;
Blend g_blend = Blend::Alpha;
bool g_quads = true;
unsigned g_start = 0, g_count = 0;
unsigned g_calls = 0, g_verts = 0, g_lastCalls = 0, g_lastVerts = 0;
size_t g_texBytes = 0;
int g_tw = 960, g_th = 544;
float g_clear[3] = {0, 0, 0};

void applyBlend(Blend b) {
    switch (b) {
    case Blend::Alpha:    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); break;
    case Blend::Add:      glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); break;
    case Blend::Multiply: glEnable(GL_BLEND); glBlendFunc(GL_DST_COLOR, GL_ZERO); break;
    case Blend::None:     glDisable(GL_BLEND); break;
    }
}

void drawPending() {
    if (!g_count) return;
    const GfxVertex* v = g_buf.data() + g_start;
    if (g_tex) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g_tex->id); glEnableClientState(GL_TEXTURE_COORD_ARRAY); }
    else       { glDisable(GL_TEXTURE_2D); glDisableClientState(GL_TEXTURE_COORD_ARRAY); }
    applyBlend(g_blend);
    glVertexPointer(2, GL_FLOAT, sizeof(GfxVertex), &v->x);
    if (g_tex) glTexCoordPointer(2, GL_FLOAT, sizeof(GfxVertex), &v->u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(GfxVertex), &v->rgba);
    uint64_t td = logNowUs();
    glDrawArrays(g_quads ? GL_QUADS : GL_TRIANGLES, 0, g_count);
    td = logNowUs() - td;
    if (td > 20000)   // primera combinación de estado → vitaGL compila (o lee de la caché) el shader de función fija
        LOGP("[CPU-bound] glDrawArrays lento: %.1f ms (textura %s, mezcla %d, %u vértices)", td / 1e3, g_tex ? "sí" : "no",
             (int)g_blend, g_count);
    g_calls++; g_verts += g_count;
}

void setProjection(int w, int h, bool flipY) {
    g_tw = w; g_th = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    if (flipY) glOrtho(0, w, 0, h, -1, 1); else glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}
}  // namespace

static unsigned g_texCreated = 0;
static bool g_dxt = false;
static size_t g_texStored = 0;
namespace gfx {
unsigned texturesCreated() { return g_texCreated; }
bool init() {
    // 16 MiB para los búferes internos de vitaGL; las texturas van a VRAM aparte.
    uint64_t t0 = logNowUs();
    vglInitExtended(0, 960, 544, 16 * 1024 * 1024, SCE_GXM_MULTISAMPLE_NONE);
    LOGP("gfx: vglInitExtended %.0f ms (incluye arrancar el compilador de shaders libshacccg)", (logNowUs() - t0) / 1e3);
    vglWaitVblankStart(GL_TRUE);   // vitaGL espera la sincronía en el swap; main ya no espera otra vez
    g_buf.resize(MAXV);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    setProjection(960, 544, false);
    LOGI("gfx: vitaGL, lote de %u vértices por frame", MAXV);
    return true;
}

void setClearColor(float r, float g, float b) { g_clear[0] = r; g_clear[1] = g; g_clear[2] = b; }

void beginFrame() {
    g_lastCalls = g_calls; g_lastVerts = g_verts; g_calls = g_verts = 0;
    g_start = g_count = 0; g_tex = nullptr;
    glClearColor(g_clear[0], g_clear[1], g_clear[2], 1);
    glClear(GL_COLOR_BUFFER_BIT);
}

void flush() { drawPending(); g_start += g_count; g_count = 0; }

void endFrame() {
    flush();
    vglSwapBuffers(GL_FALSE);
}

GfxVertex* reserve(const GfxTexture* tex, Blend b, unsigned n, bool quads) {
    if (g_start + g_count + n > MAXV) { flush(); LOGE("[CPU-bound] lote lleno: %u vértices en un frame", MAXV); return nullptr; }
    if (tex != g_tex || b != g_blend || quads != g_quads) { flush(); g_tex = tex; g_blend = b; g_quads = quads; }
    GfxVertex* v = g_buf.data() + g_start + g_count;
    g_count += n;
    return v;
}

GfxTexture* createTexture(int w, int h, const void* rgba) {
    GfxTexture* t = new GfxTexture;
    t->w = w; t->h = h;
    glGenTextures(1, &t->id);
    glBindTexture(GL_TEXTURE_2D, t->id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // DXT5: vitaGL comprime al vuelo si el formato interno es S3TC (lección de CarrionVita). Solo con datos, w y h
    // múltiplos de 4 (los destinos de dibujo y las texturas que se rellenan por partes van siempre en RGBA).
    bool dx = g_dxt && rgba && !(w & 3) && !(h & 3);
    glTexImage2D(GL_TEXTURE_2D, 0, dx ? GL_COMPRESSED_RGBA_S3TC_DXT5_EXT : GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    t->dxt = dx;
    g_texBytes += (size_t)w * h * 4;
    g_texStored += (size_t)w * h * (dx ? 1 : 4);
    g_texCreated++;
    g_tex = nullptr;  // el lote debe volver a enlazar
    return t;
}

GfxTexture* loadPng(const uint8_t* data, size_t size) {
    png_image img; memset(&img, 0, sizeof img); img.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&img, data, size)) return nullptr;
    img.format = PNG_FORMAT_RGBA;
    std::vector<uint8_t> px(PNG_IMAGE_SIZE(img));
    if (!png_image_finish_read(&img, nullptr, px.data(), 0, nullptr)) { png_image_free(&img); return nullptr; }
    return createTexture(img.width, img.height, px.data());
}

void updateTexture(GfxTexture* t, int x, int y, int w, int h, const void* rgba) {
    flush();
    glBindTexture(GL_TEXTURE_2D, t->id);
    glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    g_tex = nullptr;
}

void destroyTexture(GfxTexture* t) {
    if (!t) return;
    flush();
    glDeleteTextures(1, &t->id);
    g_texBytes -= (size_t)t->w * t->h * 4;
    g_texStored -= (size_t)t->w * t->h * (t->dxt ? 1 : 4);
    delete t;
}

Target* createTarget(int w, int h) {
    Target* t = new Target;
    GfxTexture* tx = createTexture(w, h, nullptr);
    t->tex = *tx; delete tx;
    glGenFramebuffers(1, &t->fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, t->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t->tex.id, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return t;
}
GfxTexture* targetTexture(Target* t) { return &t->tex; }
void bindTarget(Target* t) {
    static Target* current = nullptr;
    static bool first = true;
    if (!first && t == current) return;   // mismo destino: no vaciar el lote
    first = false; current = t;
    flush();
    glBindFramebuffer(GL_FRAMEBUFFER, t ? t->fbo : 0);
    // En OpenGL la textura de un FBO queda con Y hacia arriba; SFML lo compensa al dibujarla. Aquí igual.
    if (t) setProjection(t->tex.w, t->tex.h, true); else setProjection(960, 544, false);
}

unsigned drawCalls() { return g_lastCalls; }
unsigned vertices() { return g_lastVerts; }
size_t textureBytes() { return g_texBytes; }
size_t textureBytesStored() { return g_texStored; }
void setDxt(bool on) { g_dxt = on; }
bool dxt() { return g_dxt; }
Pools pools() {
    Pools p;
    p.vramTotal = vglMemTotal(VGL_MEM_VRAM); p.vramFree = vglMemFree(VGL_MEM_VRAM);
    p.ramTotal = vglMemTotal(VGL_MEM_RAM); p.ramFree = vglMemFree(VGL_MEM_RAM);
    p.phyTotal = vglMemTotal(VGL_MEM_PHYCONT); p.phyFree = vglMemFree(VGL_MEM_PHYCONT);
    p.cdlgTotal = vglMemTotal(VGL_MEM_BUDGET); p.cdlgFree = vglMemFree(VGL_MEM_BUDGET);
    return p;
}
void logPools(const char* when) {
    Pools p = pools();
    const double M = 1048576.0;
    LOGP("pools de vitaGL %s: VRAM %.1f/%.1f MiB libres | RAM %.1f/%.1f | PHYCONT %.1f/%.1f | CDLG %.1f/%.1f | texturas %.1f MiB (%.1f en memoria%s)",
         when, p.vramFree / M, p.vramTotal / M, p.ramFree / M, p.ramTotal / M, p.phyFree / M, p.phyTotal / M, p.cdlgFree / M,
         p.cdlgTotal / M, g_texBytes / M, g_texStored / M, g_dxt ? ", DXT5" : "");
}
}  // namespace gfx
