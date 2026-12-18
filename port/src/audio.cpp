#include "audio.h"
#include "log.h"
#include <psp2/audioout.h>
#include <psp2/audiodec.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <malloc.h>
#include <psp2/kernel/threadmgr.h>
#include <arm_neon.h>
#include <atomic>
#include <cstring>
#include <cmath>

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_HEADER_ONLY
#include "../third_party/stb_vorbis.c"

static const int RATE = 48000, GRAIN = 512, VOICES = 32;

bool SoundBuffer::loadWav(const uint8_t* d, size_t n) {
    if (n < 44 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) return false;
    size_t p = 12; int bits = 16; const uint8_t* data = nullptr; uint32_t dlen = 0;
    while (p + 8 <= n) {
        uint32_t len; memcpy(&len, d + p + 4, 4);
        if (!memcmp(d + p, "fmt ", 4)) {
            uint16_t ch, b; uint32_t r;
            memcpy(&ch, d + p + 10, 2); memcpy(&r, d + p + 12, 4); memcpy(&b, d + p + 22, 2);
            channels = ch; rate = r; bits = b;
        } else if (!memcmp(d + p, "data", 4)) {
            data = d + p + 8; dlen = len; if (p + 8 + dlen > n) dlen = n - p - 8;
            break;
        }
        p += 8 + len + (len & 1);
    }
    if (!data || (bits != 16 && bits != 24) || channels < 1 || channels > 2) return false;
    size_t frames = dlen / (bits / 8);
    pcm.resize(frames);
    if (bits == 16) memcpy(pcm.data(), data, frames * 2);
    else for (size_t i = 0; i < frames; i++) pcm[i] = (int16_t)(data[i * 3 + 1] | (data[i * 3 + 2] << 8));
    return true;
}

namespace {
struct Voice {
    std::atomic<const SoundBuffer*> sb{nullptr};
    uint32_t pos16 = 0;      // posición en fijo 16.16 (frames)
    uint32_t step16 = 65536;
    int16_t vl = 0, vr = 0;  // volumen Q12
};
Voice g_v[VOICES];
std::atomic<bool> g_run{false};
SceUID g_thread = -1;
int g_port = -1, g_core = -1;
std::atomic<uint32_t> g_cost{0};

// Música
struct Music {
    std::vector<uint8_t> ogg;
    stb_vorbis* vf = nullptr;
    bool loop = false;
    int ch = 2, rate = 44100;
    int16_t buf[4096 * 2]; int have = 0, at = 0;
    uint32_t frac = 0;
    std::atomic<int> vol{4096};
    // AAC por hardware (sceAudiodec): archivo ADTS entero en RAM, una trama de 1024 muestras por llamada.
    std::vector<uint8_t> aac;
    size_t aacPos = 0;
    bool aacOn = false;
    SceAudiodecCtrl ctrl;
    SceAudiodecInfo info;
    uint8_t* es = nullptr;    // alineado a 0x100
    int16_t* pcm = nullptr;   // alineado a 0x100
    uint64_t hwUs = 0; unsigned hwFrames = 0;
    static const unsigned RINGF = 16384;          // frames estéreo (~370 ms)
    int16_t ring[RINGF * 2];
    std::atomic<uint32_t> wr{0}, rd{0};           // contadores de frames, crecen sin parar
    std::atomic<bool> ended{false};
} g_m;
SceUID g_decThread = -1;
std::atomic<bool> g_decRun{false};
std::atomic<uint32_t> g_underruns{0};
std::atomic<uint32_t> g_sfxPlayed{0}, g_sfxDone{0};   // efectos lanzados / mezclados hasta el final
bool g_decLib = false;

// Decodifica la siguiente trama ADTS en g_m.buf. Devuelve frames estéreo o 0 al final.
int aacNext() {
    for (int tries = 0; tries < 2; tries++) {
        if (g_m.aacPos + 7 > g_m.aac.size()) {
            if (!g_m.loop) return 0;
            g_m.aacPos = 0;
            continue;
        }
        const uint8_t* h = &g_m.aac[g_m.aacPos];
        if (h[0] != 0xFF || (h[1] & 0xF0) != 0xF0) { g_m.aacPos = g_m.aac.size(); continue; }
        unsigned len = ((h[3] & 3) << 11) | (h[4] << 3) | (h[5] >> 5);
        if (len < 7 || len > SCE_AUDIODEC_AAC_MAX_ES_SIZE || g_m.aacPos + len > g_m.aac.size()) { g_m.aacPos = g_m.aac.size(); continue; }
        memcpy(g_m.es, h, len);
        g_m.ctrl.pEs = g_m.es;
        uint64_t t0 = logNowUs();
        int r = sceAudiodecDecode(&g_m.ctrl);
        g_m.hwUs += logNowUs() - t0; g_m.hwFrames++;
        g_m.aacPos += len;
        if (r < 0) { LOGE("[audio] sceAudiodecDecode 0x%08X", r); return 0; }
        return g_m.ctrl.outputPcmSize / 4;   // PCM en g_m.pcm
    }
    return 0;
}
SceUID g_mlock;

// Una trama AAC al anillo (con g_mlock tomado). Devuelve frames; 0 = fin.
int decodeOne() {
    int frames = aacNext();
    if (!frames) g_m.ended = true;
    uint32_t w = g_m.wr;
    for (int i = 0; i < frames; i++) {
        uint32_t k = (w + i) % Music::RINGF;
        g_m.ring[k * 2] = g_m.pcm[i * 2]; g_m.ring[k * 2 + 1] = g_m.pcm[i * 2 + 1];
    }
    g_m.wr = w + frames;
    return frames;
}

// Hilo decodificador: pide tramas al chip de audio mientras haya hueco; la espera al chip no frena el mezclador.
int decThread(SceSize, void*) {
    while (g_decRun) {
        sceKernelLockMutex(g_mlock, 1, nullptr);
        bool work = g_m.aacOn && !g_m.ended && (g_m.wr - g_m.rd) <= Music::RINGF - SCE_AUDIODEC_AAC_MAX_SAMPLES;
        int frames = 0;
        if (work) frames = decodeOne();
        sceKernelUnlockMutex(g_mlock, 1);
        if (!work) sceKernelDelayThread(5000);
    }
    return 0;
}

inline int16_t sat(int32_t x) { return x > 32767 ? 32767 : x < -32768 ? -32768 : x; }

void mixMusic(int32_t* acc) {
    if (g_m.aacOn) {   // sin bloqueo: solo lee del anillo
        uint32_t step = ((uint64_t)g_m.rate << 16) / RATE;
        int vol = g_m.vol;
        uint32_t rd = g_m.rd, wr = g_m.wr;
        for (int i = 0; i < GRAIN; i++) {
            if (rd >= wr) { if (!g_m.ended) g_underruns++; break; }
            uint32_t k = rd % Music::RINGF;
            acc[i * 2] += (g_m.ring[k * 2] * vol) >> 12;
            acc[i * 2 + 1] += (g_m.ring[k * 2 + 1] * vol) >> 12;
            g_m.frac += step;
            rd += g_m.frac >> 16; g_m.frac &= 0xFFFF;
        }
        g_m.rd = rd > wr ? wr : rd;
        return;
    }
    if (!g_m.vf) return;   // sin música: no esperar al cerrojo (playMusicAac lo tiene mientras ceba el anillo)
    sceKernelLockMutex(g_mlock, 1, nullptr);
    if (g_m.vf) {
        uint32_t step = ((uint64_t)g_m.rate << 16) / RATE;
        int vol = g_m.vol;
        for (int i = 0; i < GRAIN; i++) {
            while (g_m.at >= g_m.have) {
                g_m.have = stb_vorbis_get_samples_short_interleaved(g_m.vf, 2, g_m.buf, 4096 * 2);
                g_m.at = 0;
                if (g_m.have == 0) {
                    if (g_m.loop) { stb_vorbis_seek_start(g_m.vf); continue; }
                    stb_vorbis_close(g_m.vf); g_m.vf = nullptr; break;
                }
            }
            if (!g_m.vf) break;
            acc[i * 2] += (g_m.buf[g_m.at * 2] * vol) >> 12;
            acc[i * 2 + 1] += (g_m.buf[g_m.at * 2 + 1] * vol) >> 12;
            g_m.frac += step;
            g_m.at += g_m.frac >> 16; g_m.frac &= 0xFFFF;
        }
    }
    sceKernelUnlockMutex(g_mlock, 1);
}

int mixThread(SceSize, void*) {
    static int32_t acc[GRAIN * 2];
    static int16_t out[2][GRAIN * 2];
    int b = 0;
    uint64_t sum = 0; unsigned blocks = 0;
    while (g_run) {
        uint64_t t0 = logNowUs();
        memset(acc, 0, sizeof acc);
        for (auto& v : g_v) {
            const SoundBuffer* sb = v.sb.load();
            if (!sb) continue;
            size_t frames = sb->pcm.size() / sb->channels;
            const int16_t* s = sb->pcm.data();
            for (int i = 0; i < GRAIN; i++) {
                uint32_t f = v.pos16 >> 16;
                if (f >= frames) { v.sb = nullptr; g_sfxDone++; break; }
                int32_t l, r;
                if (sb->channels == 1) l = r = s[f]; else { l = s[f * 2]; r = s[f * 2 + 1]; }
                acc[i * 2] += (l * v.vl) >> 12;
                acc[i * 2 + 1] += (r * v.vr) >> 12;
                v.pos16 += v.step16;
            }
        }
        mixMusic(acc);
        // Saturar a s16 con NEON (8 muestras por vuelta).
        int16_t* o = out[b];
        for (int i = 0; i < GRAIN * 2; i += 8) {
            int32x4_t a0 = vld1q_s32(acc + i), a1 = vld1q_s32(acc + i + 4);
            vst1q_s16(o + i, vcombine_s16(vqmovn_s32(a0), vqmovn_s32(a1)));
        }
        uint64_t dt = logNowUs() - t0;
        sum += dt; if (++blocks == 64) { g_cost = sum / blocks; sum = 0; blocks = 0; }
        sceAudioOutOutput(g_port, o);  // bloquea hasta que quepa: marca el ritmo
        b ^= 1;
    }
    return 0;
}
}  // namespace

namespace audio {
bool init() {
    g_port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, GRAIN, RATE, SCE_AUDIO_OUT_MODE_STEREO);
    if (g_port < 0) { LOGE("[audio] sceAudioOutOpenPort 0x%08X", g_port); return false; }
    int vol[2] = {SCE_AUDIO_VOLUME_0DB, SCE_AUDIO_VOLUME_0DB};
    sceAudioOutSetVolume(g_port, (SceAudioOutChannelFlag)(SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH), vol);
    g_mlock = sceKernelCreateMutex("vg_music", 0, 0, nullptr);
    g_run = true;
    // Núcleo 3 (0x80000) solo existe con CapUnlocker; si falla, núcleo 2.
    g_thread = sceKernelCreateThread("vg_mix", mixThread, 0x40, 0x10000, 0, 0x80000, nullptr);
    g_core = 3;
    if (g_thread < 0) { g_thread = sceKernelCreateThread("vg_mix", mixThread, 0x40, 0x10000, 0, 0x40000, nullptr); g_core = 2; }
    if (g_thread < 0) { LOGE("[audio] hilo 0x%08X", g_thread); return false; }
    sceKernelStartThread(g_thread, 0, nullptr);
    g_decRun = true;
    // Decodificador en el núcleo 2 con prioridad más baja que el mezclador: casi todo su tiempo es espera al chip.
    g_decThread = sceKernelCreateThread("vg_aacdec", decThread, 0x50, 0x8000, 0, 0x40000, nullptr);
    if (g_decThread >= 0) sceKernelStartThread(g_decThread, 0, nullptr);
    LOGI("audio: 48 kHz estéreo, bloque %d, %d voces, hilo en núcleo %d", GRAIN, VOICES, g_core);
    return true;
}
void shutdown() {
    g_decRun = false;
    if (g_decThread >= 0) { sceKernelWaitThreadEnd(g_decThread, nullptr, nullptr); sceKernelDeleteThread(g_decThread); }
    g_run = false;
    if (g_thread >= 0) { sceKernelWaitThreadEnd(g_thread, nullptr, nullptr); sceKernelDeleteThread(g_thread); }
    if (g_port >= 0) sceAudioOutReleasePort(g_port);
    stopMusic();
}
int play(const SoundBuffer* sb, float vol, float pan, float pitch) {
    if (!sb || sb->pcm.empty()) return -1;
    for (int i = 0; i < VOICES; i++) {
        Voice& v = g_v[i];
        if (v.sb.load()) continue;
        v.pos16 = 0;
        v.step16 = (uint32_t)((double)sb->rate * pitch / RATE * 65536.0);
        v.vl = (int16_t)(vol * (pan > 0 ? 1 - pan : 1) * 4096);
        v.vr = (int16_t)(vol * (pan < 0 ? 1 + pan : 1) * 4096);
        v.sb = sb;
        g_sfxPlayed++;
        return i;
    }
    return -1;
}
void stopBuffer(const SoundBuffer* sb) {
    for (auto& v : g_v) { const SoundBuffer* cur = sb; v.sb.compare_exchange_strong(cur, nullptr); }
}
void stop(int voice) { if (voice >= 0 && voice < VOICES) g_v[voice].sb = nullptr; }
bool playMusic(const std::vector<uint8_t>& ogg, bool loop, float vol) {
    sceKernelLockMutex(g_mlock, 1, nullptr);
    if (g_m.vf) stb_vorbis_close(g_m.vf);
    g_m.ogg = ogg;
    int err = 0;
    g_m.vf = stb_vorbis_open_memory(g_m.ogg.data(), g_m.ogg.size(), &err, nullptr);
    if (g_m.vf) {
        stb_vorbis_info in = stb_vorbis_get_info(g_m.vf);
        g_m.ch = in.channels; g_m.rate = in.sample_rate;
    }
    g_m.loop = loop; g_m.have = g_m.at = 0; g_m.frac = 0; g_m.vol = (int)(vol * 4096);
    sceKernelUnlockMutex(g_mlock, 1);
    if (!g_m.vf) LOGE("[audio] OGG no válido (%d)", err);
    return g_m.vf != nullptr;
}
bool playMusicAac(const char* path, bool loop, float vol) {
    SceIoStat st;
    if (sceIoGetstat(path, &st) < 0) return false;
    std::vector<uint8_t> data(st.st_size);
    SceUID f = sceIoOpen(path, SCE_O_RDONLY, 0);
    if (f < 0) return false;
    bool ok = sceIoRead(f, data.data(), data.size()) == (int)data.size();
    sceIoClose(f);
    if (!ok) return false;
    if (!g_decLib) {
        SceAudiodecInitParam ip; memset(&ip, 0, sizeof ip);
        ip.size = sizeof ip.aac; ip.aac.totalStreams = 1;
        int r = sceAudiodecInitLibrary(SCE_AUDIODEC_TYPE_AAC, &ip);
        if (r < 0) { LOGE("[audio] sceAudiodecInitLibrary 0x%08X", r); return false; }
        g_decLib = true;
    }
    stopMusic();
    sceKernelLockMutex(g_mlock, 1, nullptr);
    g_m.aac.swap(data); g_m.aacPos = 0;
    if (!g_m.es) {
        g_m.es = (uint8_t*)memalign(SCE_AUDIODEC_ALIGNMENT_SIZE, SCE_AUDIODEC_ROUND_UP(SCE_AUDIODEC_AAC_MAX_ES_SIZE));
        g_m.pcm = (int16_t*)memalign(SCE_AUDIODEC_ALIGNMENT_SIZE, SCE_AUDIODEC_ROUND_UP(SCE_AUDIODEC_AAC_MAX_SAMPLES * 2 * 2));
        memset(&g_m.ctrl, 0, sizeof g_m.ctrl); memset(&g_m.info, 0, sizeof g_m.info);
        g_m.info.aac.size = sizeof g_m.info.aac;
        g_m.info.aac.isAdts = 1; g_m.info.aac.ch = 2; g_m.info.aac.samplingRate = 44100; g_m.info.aac.isSbr = 0;
        g_m.ctrl.size = sizeof g_m.ctrl;
        g_m.ctrl.wordLength = SCE_AUDIODEC_WORD_LENGTH_16BITS;
        g_m.ctrl.pInfo = &g_m.info;
        g_m.ctrl.pEs = g_m.es; g_m.ctrl.maxEsSize = SCE_AUDIODEC_AAC_MAX_ES_SIZE;
        g_m.ctrl.pPcm = g_m.pcm; g_m.ctrl.maxPcmSize = SCE_AUDIODEC_ROUND_UP(SCE_AUDIODEC_AAC_MAX_SAMPLES * 2 * 2);
        int r = sceAudiodecCreateDecoder(&g_m.ctrl, SCE_AUDIODEC_TYPE_AAC);
        if (r < 0) { LOGE("[audio] sceAudiodecCreateDecoder 0x%08X", r); sceKernelUnlockMutex(g_mlock, 1); return false; }
    } else {
        sceAudiodecClearContext(&g_m.ctrl);
    }
    g_m.rate = 44100; g_m.ch = 2;
    g_m.loop = loop; g_m.have = g_m.at = 0; g_m.frac = 0; g_m.vol = (int)(vol * 4096);
    g_m.wr = 0; g_m.rd = 0; g_m.ended = false;
    // Anillo cebado antes de activar la música: si no, el mezclador encontraba el anillo vacío en su primer bloque y lo
    // contaba como corte (1 corte al arrancar en 17 partidas, 018–072). 4 tramas = ~93 ms de margen.
    uint64_t tp = logNowUs();
    for (int i = 0; i < 4 && !g_m.ended; i++) decodeOne();
    LOGP("[audio] música cebada: %u frames en %.1f ms", (unsigned)g_m.wr.load(), (logNowUs() - tp) / 1e3);
    g_m.aacOn = true;
    sceKernelUnlockMutex(g_mlock, 1);
    LOGI("música AAC por hardware: %s (%u KB)", path, (unsigned)(g_m.aac.size() / 1024));
    return true;
}
unsigned underruns() { return g_underruns; }
unsigned sfxPlayed() { return g_sfxPlayed; }
unsigned sfxDone() { return g_sfxDone; }
float hwDecodeUsPerFrame() { return g_m.hwFrames ? (float)g_m.hwUs / g_m.hwFrames : 0.f; }

void stopMusic() {
    sceKernelLockMutex(g_mlock, 1, nullptr);
    g_m.aacOn = false;
    if (g_m.vf) stb_vorbis_close(g_m.vf);
    g_m.vf = nullptr;
    sceKernelUnlockMutex(g_mlock, 1);
}
void setMusicVolume(float v) { g_m.vol = (int)(v * 4096); }
float mixCostUs() { return g_cost.load(); }
int mixCore() { return g_core; }
}  // namespace audio
