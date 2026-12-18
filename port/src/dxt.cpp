#include "dxt.h"
#include <cstring>

namespace dxt {
namespace {
inline uint16_t to565(const uint8_t* c) { return (uint16_t)(((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3)); }
inline void from565(uint16_t v, int* c) {
    int r = (v >> 11) & 31, g = (v >> 5) & 63, b = v & 31;
    c[0] = (r << 3) | (r >> 2); c[1] = (g << 2) | (g >> 4); c[2] = (b << 3) | (b >> 2);
}
inline int dist2(const int* a, const uint8_t* b) {
    int dr = a[0] - b[0], dg = a[1] - b[1], db = a[2] - b[2];
    return dr * dr * 3 + dg * dg * 4 + db * db * 2;   // pesos aproximados de luminancia
}

void alphaBlock(const uint8_t px[16][4], uint8_t* o) {
    int amin = 255, amax = 0;
    for (int i = 0; i < 16; i++) { int a = px[i][3]; if (a < amin) amin = a; if (a > amax) amax = a; }
    o[0] = (uint8_t)amax; o[1] = (uint8_t)amin;
    uint64_t bits = 0;
    if (amax != amin) {
        int lv[8]; lv[0] = amax; lv[1] = amin;
        for (int k = 2; k < 8; k++) lv[k] = ((8 - k) * amax + (k - 1) * amin + 3) / 7;
        for (int i = 0; i < 16; i++) {
            int best = 0, bd = 1 << 30;
            for (int k = 0; k < 8; k++) { int d = px[i][3] - lv[k]; d *= d; if (d < bd) { bd = d; best = k; } }
            bits |= (uint64_t)best << (3 * i);
        }
    }
    for (int i = 0; i < 6; i++) o[2 + i] = (uint8_t)(bits >> (8 * i));
}

void colorBlock(const uint8_t px[16][4], uint8_t* o) {
    // extremos: el par de colores (de píxeles visibles) más alejados entre sí
    int n = 0; const uint8_t* vis[16];
    for (int i = 0; i < 16; i++) if (px[i][3] >= 8) vis[n++] = px[i];
    if (!n) for (int i = 0; i < 16; i++) vis[n++] = px[i];
    const uint8_t *e0 = vis[0], *e1 = vis[0];
    int bd = -1;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++) {
            int dr = vis[i][0] - vis[j][0], dg = vis[i][1] - vis[j][1], db = vis[i][2] - vis[j][2];
            int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
            if (d > bd) { bd = d; e0 = vis[i]; e1 = vis[j]; }
        }
    uint16_t c0 = to565(e0), c1 = to565(e1);
    if (c0 < c1) { uint16_t t = c0; c0 = c1; c1 = t; }   // c0 > c1: modo de 4 colores
    uint32_t idx = 0;
    if (c0 != c1) {
        int pal[4][3]; from565(c0, pal[0]); from565(c1, pal[1]);
        for (int k = 0; k < 3; k++) { pal[2][k] = (2 * pal[0][k] + pal[1][k] + 1) / 3; pal[3][k] = (pal[0][k] + 2 * pal[1][k] + 1) / 3; }
        for (int i = 0; i < 16; i++) {
            int best = 0, b = 1 << 30;
            for (int k = 0; k < 4; k++) { int d = dist2(pal[k], px[i]); if (d < b) { b = d; best = k; } }
            idx |= (uint32_t)best << (2 * i);
        }
    }
    o[0] = (uint8_t)c0; o[1] = (uint8_t)(c0 >> 8); o[2] = (uint8_t)c1; o[3] = (uint8_t)(c1 >> 8);
    memcpy(o + 4, &idx, 4);
}
}  // namespace

void compressDxt5(const uint8_t* rgba, int w, int h, std::vector<uint8_t>& out) {
    out.resize((size_t)w * h);
    uint8_t* o = out.data();
    uint8_t px[16][4];
    for (int by = 0; by < h; by += 4)
        for (int bx = 0; bx < w; bx += 4) {
            for (int y = 0; y < 4; y++) memcpy(px[y * 4], rgba + ((size_t)(by + y) * w + bx) * 4, 16);
            alphaBlock(px, o); colorBlock(px, o + 8);
            o += 16;
        }
}
}  // namespace dxt
