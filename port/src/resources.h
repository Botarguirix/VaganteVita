// ResourceManager (código propio): carga en segundo plano las imágenes de data.vra del usuario.
// - Un hilo en el núcleo 2 (prioridad baja, por debajo del descodificador AAC) lee y descodifica los PNG a RGBA.
// - El hilo principal sube a la GPU lo ya descodificado con un presupuesto de tiempo por frame (pump), para no
//   pasar de 16,7 ms mientras se carga.
// - Los grupos se piden por prefijo de ruta (p. ej. "gfx/enemy/act1/") y se pueden liberar enteros. Imágenes .png y
//   sonidos .wav; con el modo DXT5, caché comprimida por grupo en ux0. Los sonidos tienen siempre su caché (PCM
//   comprimido sin pérdida, cache/snd).
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct GfxTexture;
struct SoundBuffer;
class Vra;

namespace res {

struct Stats {
    unsigned queued = 0, decoded = 0, uploaded = 0, failed = 0, released = 0, freed = 0;
    unsigned sounds = 0, dxtImages = 0, cacheHits = 0, cacheWrites = 0;
    double requestMs = 0, readMs = 0, decodeMs = 0, compressMs = 0, uploadMs = 0, maxUploadFrameMs = 0;
    double soundMs = 0, cacheMs = 0, cacheWriteMs = 0;
    unsigned sndCacheHits = 0, sndCacheWrites = 0;
    double sndCacheMs = 0, sndCacheReadMs = 0, sndPackMs = 0, sndCacheWriteMs = 0;
    size_t sndCacheBytes = 0;
    size_t bytesRgba = 0, soundBytes = 0, cacheBytes = 0;
};

bool init(Vra* vra);
void shutdown();
// Encola todas las imágenes .png cuyo nombre empieza por prefix. Devuelve cuántas se encolaron.
unsigned request(const std::string& prefix);
// Encola una lista fija de archivos (.png/.wav) como un grupo con nombre key (nombre de su caché DXT5). Quedan fijos:
// release() por prefijo no los borra, porque el juego guarda sus punteros.
void requestFiles(const std::string& key, const std::vector<std::string>& files);
// Bloquea (subiendo sin límite) hasta que name esté listo o pase timeoutMs. Solo para el arranque.
bool waitFor(const std::string& name, double timeoutMs);
// Sube a la GPU lo descodificado, como mucho budgetMs (siempre al menos una). Llamar una vez por frame.
void pump(double budgetMs);
// true si no queda nada pendiente (ni en cola ni por subir)
bool idle();
GfxTexture* get(const std::string& name);   // nullptr si aún no está
GfxTexture* firstWithPrefix(const std::string& prefix);   // para pruebas
const ::SoundBuffer* sound(const std::string& name);   // .wav ya en PCM, para audio::play
// Modo DXT5: las imágenes de cada grupo se comprimen una vez (núcleo 2) y se guardan en ux0:data/vagante/cache/dxt/
void setDxt(bool on);
bool dxtMode();
// Libera las del prefijo: get()/sound() dejan de darlas al momento; pump() las quita y destruye poco a poco.
// Devuelve 0 (no las cuenta, para no recorrer las tablas aquí; ver stats().released / freed).
unsigned release(const std::string& prefix);
size_t pendingFree();
unsigned verifySounds(unsigned& checked);   // pruebas: sonidos distintos del .wav original (bloquea)   // cuántas faltan por destruir
const Stats& stats();
void resetStats();
size_t loadedCount();

}  // namespace res
