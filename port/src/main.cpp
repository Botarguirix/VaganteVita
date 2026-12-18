// VaganteVita 0.9: prototipo jugable. Lee data.vra del usuario (ux0:data/vagante/data.vra) y la música AAC
// convertida en su PC (ux0:data/vagante/music/). Nada del juego va dentro del VPK.
#include "audio.h"
#include "gfx.h"
#include "log.h"
#include "vra.h"
#include "game/proto.h"
#include <vitaGL.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/power.h>
#include <malloc.h>
#include <cstring>
#include <cstdlib>

#define DATA_DIR "ux0:data/vagante"
Vra* g_vra = nullptr;

int _newlib_heap_size_user = 160 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 2 * 1024 * 1024;

static void logMemory(const char* when) {
    SceKernelFreeMemorySizeInfo fm = {}; fm.size = sizeof fm;
    sceKernelGetFreeMemorySize(&fm);
    struct mallinfo mi = mallinfo();
    LOGP("memoria %s: heap usado %.1f MiB de 160 | texturas %.1f MiB | libre fuera de vitaGL: USER_RW %.1f MiB, CDRAM %.1f MiB",
         when, mi.uordblks / 1048576.0, gfx::textureBytes() / 1048576.0, fm.size_user / 1048576.0, fm.size_cdram / 1048576.0);
}

int main() {
    sceIoMkdir(DATA_DIR, 0777);
    logOpen(DATA_DIR "/port.log");
    LOGI("VaganteVita 0.9 prototipo | CPU %d MHz, GPU %d MHz, bus %d MHz", scePowerGetArmClockFrequency(),
         scePowerGetGpuClockFrequency(), scePowerGetBusClockFrequency());
    gfx::init();
    static Vra vra;
    g_vra = &vra;
    if (!vra.open(DATA_DIR "/data.vra", DATA_DIR "/cache")) {
        LOGE("[I/O] falta " DATA_DIR "/data.vra (copiar desde la carpeta del juego en Steam)");
    }
    audio::init();
    static proto::Game game;
    // Piloto automático si hay algún ux0:data/vagante/piloto-*.cfg (el agente sube uno nuevo en cada partida y
    // al terminar lo renombra: no se puede sobrescribir ni reutilizar un nombre enviado a la papelera).
    bool autoplay = false;
    SceUID dd = sceIoDopen(DATA_DIR);
    if (dd >= 0) {
        SceIoDirent de;
        while (sceIoDread(dd, &de) > 0)
            if (!strncmp(de.d_name, "piloto-", 7)) { autoplay = true; LOGI("piloto activado por %s", de.d_name); }
            else if (!strncmp(de.d_name, "semilla-", 8)) {
                // mundo fijo: el archivo trae la semilla (número); vacío = 12345
                char path[256], buf[16] = {0};
                snprintf(path, sizeof path, DATA_DIR "/%s", de.d_name);
                SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
                if (fd >= 0) { sceIoRead(fd, buf, sizeof buf - 1); sceIoClose(fd); }
                game.fixedSeed = strtoul(buf, nullptr, 10) ? (uint32_t)strtoul(buf, nullptr, 10) : 12345u;
                LOGI("mundo fijo por %s: semilla %u", de.d_name, game.fixedSeed);
            }
            else if (!strncmp(de.d_name, "recorrido-", 10)) {
                // recorrido: el archivo dice cuántos segundos quedarse en cada piso (20 si está vacío)
                char path[256], buf[16] = {0};
                snprintf(path, sizeof path, DATA_DIR "/%s", de.d_name);
                SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
                if (fd >= 0) { sceIoRead(fd, buf, sizeof buf - 1); sceIoClose(fd); }
                game.tourSecs = atoi(buf) > 0 ? (float)atoi(buf) : 20.f;
                LOGI("recorrido activado por %s: %.0f s por piso", de.d_name, game.tourSecs);
            }
        sceIoDclose(dd);
    }
    LOGI("modo: %s", autoplay ? "piloto automático" : "manual");
    game.init(autoplay);
    logMemory("tras cargar el prototipo");

    uint64_t last = logNowUs(), acc = 0, worst = 0;
    double sumLogic = 0, sumDraw = 0, maxLogic = 0;
    unsigned frames = 0, texSeen = 0;
    float pollMs = 0;
    for (;;) {
        uint64_t now = logNowUs();
        uint64_t dtUs = now - last; last = now;
        acc += dtUs; frames++; if (dtUs > worst) worst = dtUs;
        // Frame lento (> 40 ms): desglose del frame que acaba de terminar, para cazar los tirones de ~84 ms
        if (dtUs > 40000)
            LOGP("[frame lento] %.1f ms: entrada %.2f, lógica %.2f, lote %.2f, swap %.2f, resto %.2f | texturas nuevas %u | piso %u",
                 dtUs / 1e3, pollMs, game.logicMs, game.drawMs, game.swapMs,
                 dtUs / 1e3 - pollMs - game.logicMs - game.drawMs - game.swapMs, gfx::texturesCreated() - texSeen, game.floorNum());
        texSeen = gfx::texturesCreated();
        uint64_t tp = logNowUs();
        sf::vitainput::poll();
        pollMs = (logNowUs() - tp) / 1e3f;
        if (sf::Joystick::isButtonPressed(0, 6) && sf::Joystick::isButtonPressed(0, 7)) break;  // SELECT+START sale
        game.frame(dtUs / 1e6f);
        sumLogic += game.logicMs; sumDraw += game.drawMs; if (game.logicMs > maxLogic) maxLogic = game.logicMs;
        if (acc >= 5000000) {
            float fps = frames / (acc / 1e6);
            float lg = sumLogic / frames, dr = sumDraw / frames, mix = audio::mixCostUs() * 16.7f / 10.7f / 1000.f;
            const char* bound = fps >= 59.f ? "dentro de 16,7 ms"
                              : (lg + dr > 14.f ? "CPU-bound: hilo principal (lógica+lote)" : "GPU-bound: relleno o envío");
            LOGP("fps %.1f, frame máx %.1f ms | lógica %.2f ms (máx %.2f), lote %.2f ms, %u llamadas, %u vértices | "
                 "audio %.2f ms núcleo %d, cortes %u [%s]", fps, worst / 1e3, lg, maxLogic, dr, gfx::drawCalls(),
                 gfx::vertices(), mix, audio::mixCore(), audio::underruns(), bound);
            LOGI("jugador: piso %u, x %.0f y %.0f, %s, vida %d | superados %u, bajas %u, muertes %u, golpes %u, enemigos vivos %u | piloto: camino %u, replanes %u, atascos %u, sin camino %u, desvíos %u", game.floorNum(), game.playerPos().x, game.playerPos().y, game.playerOnGround() ? "suelo" : "aire", game.playerHp(), game.floorsCleared, game.kills, game.deaths, game.hitsTaken, game.enemiesAlive(), (unsigned)game.bot.pathLen(), game.bot.replans, game.bot.stuck, game.bot.noPath, game.bot.offPath);
            acc = worst = 0; frames = 0; sumLogic = sumDraw = maxLogic = 0;
        }
        // la espera de sincronía la hace vglSwapBuffers (antes se esperaba dos veces → frames de 33 ms)
    }
    logMemory("al salir");
    audio::shutdown();
    logClose();
    sceKernelExitProcess(0);
    return 0;
}
