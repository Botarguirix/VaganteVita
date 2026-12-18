// Audio propio: mezclador en un hilo (núcleo 3 con CapUnlocker; si no, núcleo 2), salida 48 kHz estéreo.
// Efectos: WAV 16/24 bits mono/estéreo 44,1/48 kHz convertidos a s16 al cargar. Música: OGG en streaming (stb_vorbis).
#pragma once
#include <cstdint>
#include <vector>

struct SoundBuffer {
    std::vector<int16_t> pcm;  // intercalado
    int channels = 1;
    int rate = 48000;
    bool loadWav(const uint8_t* d, size_t n);
};

namespace audio {
bool init();
void shutdown();
// Devuelve la voz o -1. vol 0..1, pan -1..1.
int play(const SoundBuffer* sb, float vol = 1.f, float pan = 0.f, float pitch = 1.f);
void stop(int voice);
// La música se queda con los datos OGG (copia) y los decodifica por bloques.
bool playMusic(const std::vector<uint8_t>& ogg, bool loop, float vol = 1.f);
// Música AAC (ADTS) decodificada por hardware con sceAudiodec; es la ruta principal.
bool playMusicAac(const char* path, bool loop, float vol = 1.f);
float hwDecodeUsPerFrame();
void stopBuffer(const SoundBuffer* sb);   // calla las voces que lo usan (antes de borrarlo)
unsigned sfxPlayed();           // efectos lanzados (play) desde el arranque
unsigned sfxDone();             // efectos que el mezclador ha sonado hasta el final
unsigned underruns();          // bloques en los que la música llegó tarde  // µs de espera de CPU por trama AAC (1024 muestras)
void stopMusic();
void setMusicVolume(float v);
// Coste medio del mezclador en µs por bloque de 512 muestras (10,7 ms) y núcleo usado.
float mixCostUs();
int mixCore();
}
