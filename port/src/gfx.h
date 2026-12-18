// Dibujo por lotes sobre vitaGL (código propio). vitaGL traduce a sceGxm; SFML era OpenGL, así que es la ruta directa.
// Vértice: posición en píxeles del destino (la CPU ya aplicó transformación y vista), UV normalizada, color RGBA8.
// Todo lo que comparte textura y mezcla sale en una sola llamada glDrawArrays.
#pragma once
#include <vector>
#include <cstdint>
#include <cstddef>

struct GfxVertex { float x, y, u, v; uint32_t rgba; };  // 20 bytes; rgba en memoria = R,G,B,A

struct GfxTexture {
    unsigned id = 0;
    int w = 0, h = 0;
    bool smooth = false;
    bool dxt = false;
};

enum class Blend { Alpha, Add, Multiply, None };

namespace gfx {
bool init(int ramMiB = 64);  // MiB del pool RAM de vitaGL
void beginFrame();                 // limpia la pantalla
void endFrame();                   // vacía el lote y presenta (espera 1 vblank)
GfxTexture* createTexture(int w, int h, const void* rgba);
// Bloques DXT5 ya comprimidos (w*h bytes, orden estándar; vitaGL los reordena). w y h múltiplos de 4.
GfxTexture* createTextureDxt5(int w, int h, const void* blocks);
GfxTexture* loadPng(const uint8_t* data, size_t size);
// Solo descodifica (sin GL: se puede llamar desde otro hilo). Devuelve false si no es un PNG válido.
bool decodePng(const uint8_t* data, size_t size, int& w, int& h, std::vector<uint8_t>& rgba);
void updateTexture(GfxTexture* t, int x, int y, int w, int h, const void* rgba);
void destroyTexture(GfxTexture* t);
// Reserva n vértices del lote (tex nullptr = sin textura). quads: cada 4 vértices un quad; si no, triángulos.
GfxVertex* reserve(const GfxTexture* tex, Blend b, unsigned n, bool quads);
void flush();
void setClearColor(float r, float g, float b);
// Destino de dibujo: nullptr = pantalla 960x544
struct Target;
Target* createTarget(int w, int h);
GfxTexture* targetTexture(Target* t);
void bindTarget(Target* t);
unsigned drawCalls();
unsigned vertices();
size_t textureBytes();
unsigned texturesCreated();
// Memoria de los pools de vitaGL (vglMemTotal/vglMemFree), en bytes: VRAM (CDRAM), RAM de usuario, PHYCONT y CDLG.
struct Pools { size_t vramTotal, vramFree, ramTotal, ramFree, phyTotal, phyFree, cdlgTotal, cdlgFree; };
Pools pools();
void logPools(const char* when);
// Compresión DXT5 al subir texturas (la hace vitaGL en la consola, VRAM ÷4). Por defecto apagada: arte pixelado.
void setDxt(bool on);
bool dxt();
size_t textureBytesStored();   // lo que ocupan de verdad en VRAM (DXT5 = 1 byte por píxel)   // texturas creadas desde el arranque (para cazar subidas a mitad de partida)
}
