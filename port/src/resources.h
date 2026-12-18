// ResourceManager (código propio): carga en segundo plano las imágenes de data.vra del usuario.
// - Un hilo en el núcleo 2 (prioridad baja, por debajo del descodificador AAC) lee y descodifica los PNG a RGBA.
// - El hilo principal sube a la GPU lo ya descodificado con un presupuesto de tiempo por frame (pump), para no
//   pasar de 16,7 ms mientras se carga.
// - Los grupos se piden por prefijo de ruta (p. ej. "gfx/enemy/act1/") y se pueden liberar enteros.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct GfxTexture;
class Vra;

namespace res {

struct Stats {
    unsigned queued = 0, decoded = 0, uploaded = 0, failed = 0;
    double requestMs = 0, readMs = 0, decodeMs = 0, uploadMs = 0, maxUploadFrameMs = 0;
    size_t bytesRgba = 0;
};

bool init(Vra* vra);
void shutdown();
// Encola todas las imágenes .png cuyo nombre empieza por prefix. Devuelve cuántas se encolaron.
unsigned request(const std::string& prefix);
// Sube a la GPU lo descodificado, como mucho budgetMs (siempre al menos una). Llamar una vez por frame.
void pump(double budgetMs);
// true si no queda nada pendiente (ni en cola ni por subir)
bool idle();
GfxTexture* get(const std::string& name);   // nullptr si aún no está
unsigned release(const std::string& prefix); // borra de la GPU las del prefijo; devuelve cuántas
const Stats& stats();
void resetStats();
size_t loadedCount();

}  // namespace res
