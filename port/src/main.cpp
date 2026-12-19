// VaganteVita 0.9: prototipo jugable. Lee data.vra del usuario (ux0:data/vagante/data.vra) y la música AAC
// convertida en su PC (ux0:data/vagante/music/). Nada del juego va dentro del VPK.
#include "audio.h"
#include "gfx.h"
#include "log.h"
#include "vra.h"
#include "ini.h"
#include "resources.h"
#include "game/proto.h"
#include <vitaGL.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/power.h>
#include <malloc.h>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>

#define DATA_DIR "ux0:data/vagante"
#define CONFIG_INI DATA_DIR "/config/config.ini"

// Configuración por defecto: se escribe la primera vez y el usuario la edita (los -*.cfg de prueba la sobrescriben).
static const char kDefaultConfig[] =
    "; VaganteVita: configuracion del port. Se lee al arrancar.\n"
    "[juego]\n"
    "; 1 = el piloto automatico juega solo\n"
    "piloto = 0\n"
    "; mundo fijo: numero de semilla (0 = aleatorio en cada arranque)\n"
    "semilla = 0\n"
    "; recorrido: segundos por piso antes de saltar a la salida (0 = apagado). Select lo hace a mano.\n"
    "recorrido = 0\n"
    "\n"
    "[video]\n"
    "minimapa = 1\n"
    "; comprimir texturas a DXT5 al cargarlas (VRAM /4; puede ensuciar el pixel art)\n"
    "dxt = 0\n"
    "; MiB de RAM para vitaGL (reservarlos cuesta ~17 ms por MiB al arrancar)\n"
    "ram_vitagl = 64\n"
    "\n"
    "[mando]\n"
    "; cruz, circulo, cuadrado, triangulo, l, r\n"
    "saltar = cruz\n"
    "atacar = cuadrado\n";

static int buttonIndex(const std::string& n, int def) {
    static const char* names[] = {"cruz", "circulo", "cuadrado", "triangulo", "l", "r"};
    for (int i = 0; i < 6; i++) if (n == names[i]) return i;
    return def;
}

// Prueba de texturas (prueba-texturas-*.cfg): sube TODAS las imagenes de data.vra, primero en RGBA y despues en DXT5,
// y mide tiempo, memoria y VRAM libre. Es la medida para decidir la estrategia de texturas de la fase 2.
static void textureTest(Vra& vra) {
    std::vector<std::string> pngs = vra.names(".png");
    bool prevDxt = gfx::dxt();
    gfx::logPools("antes de la prueba de texturas");
    for (int pass = 0; pass < 2; pass++) {
        gfx::setDxt(pass == 1);
        std::vector<GfxTexture*> keep;
        std::vector<uint8_t> raw;
        uint64_t t0 = logNowUs(), readUs = 0;
        size_t minVram = (size_t)-1, rawBytes = 0;
        unsigned fails = 0, stopped = 0;
        for (auto& n : pngs) {
            uint64_t r0 = logNowUs();
            if (!vra.read(n, raw)) { fails++; continue; }
            readUs += logNowUs() - r0; rawBytes += raw.size();
            GfxTexture* t = gfx::loadPng(raw.data(), raw.size());
            if (!t) { fails++; continue; }
            keep.push_back(t);
            size_t v = gfx::pools().vramFree;
            if (v < minVram) minVram = v;
            if (v < 4u * 1048576u) { stopped = (unsigned)keep.size(); break; }   // no agotar la VRAM: parar y anotarlo
        }
        glFinish();
        float ms = (logNowUs() - t0) / 1e3f;
        LOGP("[texturas] %s: %u de %u imágenes en %.0f ms (lectura %.0f ms, %.1f MiB PNG) | %.1f MiB en RGBA, %.1f MiB en memoria | "
             "VRAM libre mínima %.1f MiB%s | fallos %u", pass ? "DXT5" : "RGBA", (unsigned)keep.size(), (unsigned)pngs.size(), ms,
             readUs / 1e3, rawBytes / 1048576.0, gfx::textureBytes() / 1048576.0, gfx::textureBytesStored() / 1048576.0,
             minVram / 1048576.0, stopped ? " (PARADA: VRAM casi agotada)" : "", fails);
        gfx::logPools(pass ? "con todas las texturas en DXT5" : "con todas las texturas en RGBA");
        for (auto* t : keep) gfx::destroyTexture(t);
        // vitaGL libera la VRAM unos frames después de borrar (build 044: la pasada DXT5 no tuvo sitio): presentar
        // frames vacíos hasta que vuelva la VRAM, como mucho 3 s
        size_t want = gfx::pools().vramTotal - 24u * 1048576u;
        uint64_t g0 = logNowUs();
        while (gfx::pools().vramFree < want && logNowUs() - g0 < 3000000) { gfx::beginFrame(); gfx::endFrame(); }
        LOGP("[texturas] VRAM devuelta en %.0f ms (%.1f MiB libres)", (logNowUs() - g0) / 1e3, gfx::pools().vramFree / 1048576.0);
    }
    gfx::setDxt(prevDxt);
    gfx::logPools("tras liberar la prueba de texturas");
}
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

// Relleno: vita-elf-create (Windows) se cae con 0xC0000374 según la disposición del ejecutable (ver _VitaComun);
// cambiar su tamaño mueve lo demás. Se usa en el registro para que --gc-sections no lo quite.
#ifndef VG_RELLENO
#define VG_RELLENO 8192
#endif
static const char kRelleno[VG_RELLENO] = {1};

int main() {
    sceIoMkdir(DATA_DIR, 0777);
    logOpen(DATA_DIR "/port.log");
    // Relojes al máximo mientras se completa el juego (decisión del 18-12-2026); se bajarán poco a poco al final.
    // Por defecto la Vita da 333 / 111 / 222 MHz (CPU / GPU / bus): todas las medidas hasta la build 085 son con esos.
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    LOGI("VaganteVita 0.9 prototipo | CPU %d MHz, GPU %d MHz, bus %d MHz, xbar %d MHz", scePowerGetArmClockFrequency(),
         scePowerGetGpuClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuXbarClockFrequency());
    // El hilo principal sin núcleo fijo podía caer en el núcleo 1, detrás de vg_rooms/vg_floor (prioridad 150): el
    // primer dibujo esperaba ~1,9 s a que terminara el primer piso (builds 049–052).
    sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), 0x10000 /* núcleo 0 */);
    // config.ini (lector propio de .ini): se crea con los valores por defecto si no existe
    sceIoMkdir(DATA_DIR "/config", 0777);
    static Ini cfg;
    if (!cfg.load(CONFIG_INI)) {
        FILE* f = fopen(CONFIG_INI, "wb");
        if (f) { fwrite(kDefaultConfig, 1, sizeof kDefaultConfig - 1, f); fclose(f); }
        cfg.loadFromMemory(kDefaultConfig, sizeof kDefaultConfig - 1);
        LOGI("config: creado " CONFIG_INI " con los valores por defecto");
    }
    gfx::init(cfg.getInt("video", "ram_vitagl", 64));
    static Vra vra;
    g_vra = &vra;
    if (!vra.open(DATA_DIR "/data.vra", DATA_DIR "/cache")) {
        LOGE("[I/O] falta " DATA_DIR "/data.vra (copiar desde la carpeta del juego en Steam)");
    }
    audio::init();
    static proto::Game game;
    game.fixedSeed = (uint32_t)cfg.getInt("juego", "semilla", 0);
    game.tourSecs = cfg.getFloat("juego", "recorrido", 0);
    game.showMinimap = cfg.getBool("video", "minimapa", true);
    game.jumpButton = buttonIndex(cfg.get("mando", "saltar", "cruz"), 0);
    game.attackButton = buttonIndex(cfg.get("mando", "atacar", "cuadrado"), 2);
    gfx::setDxt(cfg.getBool("video", "dxt", false));
    LOGI("config: %u valores leídos (piloto %d, semilla %u, recorrido %.0f s, minimapa %d, dxt %d, saltar %d, atacar %d)",
         (unsigned)cfg.size(), (int)cfg.getBool("juego", "piloto", false), game.fixedSeed, game.tourSecs, (int)game.showMinimap,
         (int)gfx::dxt(), game.jumpButton, game.attackButton);
    bool texTest = false, resTest = false, actTest = false;
    // Presupuesto de subida a la GPU por frame: 3 ms (085: acto entero en 3,2 s en vez de 5,3, mismo frame máx.). subida-*.cfg lo cambia.
    double pumpMs = 3.0;
    // Piloto automático si hay algún ux0:data/vagante/piloto-*.cfg (el agente sube uno nuevo en cada partida y
    // al terminar lo renombra: no se puede sobrescribir ni reutilizar un nombre enviado a la papelera).
    bool autoplay = cfg.getBool("juego", "piloto", false);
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
            else if (!strncmp(de.d_name, "dxt-", 4)) { gfx::setDxt(true); LOGI("texturas en DXT5 por %s", de.d_name); }
            else if (!strncmp(de.d_name, "subida-", 7)) {
                char path[256], buf[16] = {0};
                snprintf(path, sizeof path, DATA_DIR "/%s", de.d_name);
                SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
                if (fd >= 0) { sceIoRead(fd, buf, sizeof buf - 1); sceIoClose(fd); }
                if (atof(buf) > 0) pumpMs = atof(buf);
                LOGI("subida a la GPU: %.1f ms por frame por %s", pumpMs, de.d_name);
            }
            else if (!strncmp(de.d_name, "clase-", 6) || !strncmp(de.d_name, "arma-", 5)) {
                // clase-*.cfg: número de clase (0 caballero … 4 maestro de bestias); arma-*.cfg: nombre del arma
                char path[256], buf[48] = {0};
                snprintf(path, sizeof path, DATA_DIR "/%s", de.d_name);
                SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
                if (fd >= 0) { sceIoRead(fd, buf, sizeof buf - 1); sceIoClose(fd); }
                for (char* c = buf; *c; c++) if (*c == '\n' || *c == '\r' || *c == ' ') *c = 0;
                if (de.d_name[0] == 'c') game.playerClass = atoi(buf); else game.startWeapon = buf;
                LOGI("%s por %s: %s", de.d_name[0] == 'c' ? "clase" : "arma", de.d_name, buf);
            }
            else if (!strncmp(de.d_name, "jefe-", 5)) {
                // jefe de prueba en el piso 1: 1 rey goblin, 2 dragón, 3 gusano
                char path[256], buf[16] = {0};
                snprintf(path, sizeof path, DATA_DIR "/%s", de.d_name);
                SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
                if (fd >= 0) { sceIoRead(fd, buf, sizeof buf - 1); sceIoClose(fd); }
                game.testBoss = atoi(buf) >= 1 && atoi(buf) <= 3 ? atoi(buf) : 1;
                LOGI("jefe de prueba %d en el piso 1 por %s", game.testBoss, de.d_name);
            }
            else if (!strncmp(de.d_name, "identificar-", 12)) { game.testIdent = 1; LOGI("identificar de prueba en el piso 1 por %s", de.d_name); }
            else if (!strncmp(de.d_name, "magia-", 6)) { game.testMagic = 1; LOGI("varitas de prueba en el piso 1 por %s", de.d_name); }
            else if (!strncmp(de.d_name, "robo-", 5)) { game.testSteal = 1; game.testShop = 1; LOGI("robo de prueba en el piso 1 por %s", de.d_name); }
            else if (!strncmp(de.d_name, "equipo-", 7)) { game.testEquip = 1; LOGI("equipo de prueba en el piso 1 por %s", de.d_name); }
            else if (!strncmp(de.d_name, "tienda-", 7)) { game.testShop = 1; LOGI("tienda de prueba en el piso 1 por %s", de.d_name); }
            else if (!strncmp(de.d_name, "cajas-", 6)) { game.showHitboxes = true; LOGI("formas de golpe visibles por %s", de.d_name); }
            else if (!strncmp(de.d_name, "acto-", 5)) { resTest = actTest = true; LOGI("prueba de acto completo activada por %s", de.d_name); }
            else if (!strncmp(de.d_name, "recursos-", 9)) { resTest = true; LOGI("prueba de ResourceManager activada por %s", de.d_name); }
            else if (!strncmp(de.d_name, "prueba-texturas-", 16)) { texTest = true; LOGI("prueba de texturas activada por %s", de.d_name); }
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
    LOGI("modo: %s (relleno %d)", autoplay ? "piloto automático" : "manual", (int)sizeof kRelleno + ((const volatile char*)kRelleno)[sizeof kRelleno - 1]);
    res::init(&vra);
    res::setDxt(gfx::dxt());   // [video] dxt = 1 → caché DXT5 por grupo en ux0
    game.init(autoplay);   // el prototipo pide sus texturas y sonidos al ResourceManager
    logMemory("tras cargar el prototipo");
    gfx::logPools("tras cargar el prototipo");
    if (texTest) textureTest(vra);
    // Prueba de ResourceManager (recursos-*.cfg): a los 5 s de partida pide lo que usaría el juego al entrar en un acto
    // (clase, interfaz, objetos, efectos, decorados) y lo carga mientras se juega; registra tiempos, frames y VRAM.
    static const char* kResGroups[] = {"gfx/classes/knight/", "gfx/gui/", "gfx/items/", "gfx/fx/", "gfx/doodads/",
                                       "sfx/player/", "sfx/menu/", "sfx/enemy/act1/"};
    // Prueba de acto completo (acto-*.cfg): lo que pediría el acto 1 (cuevas), estimado por los nombres de data.vra:
    // las 6 clases (peor caso, 4 jugadores), interfaz, objetos, efectos, decorados, trampas, proyectiles, santuarios,
    // los monstruos de cuevas y sus jefes, y los sonidos del jugador, menú, varios y del acto 1. Más las imágenes y
    // sonidos sueltos de la raíz de gfx/ y sfx/ (pedidos como lista).
    static const char* kActGroups[] = {
        "gfx/classes/", "gfx/gui/", "gfx/items/", "gfx/fx/", "gfx/doodads/", "gfx/traps/", "gfx/projectiles/", "gfx/shrines/",
        "gfx/affinities/", "gfx/familiar/", "gfx/chicken/", "gfx/damsel/", "gfx/throwables/",
        "gfx/monster/rat/", "gfx/monster/slime/", "gfx/monster/bat/", "gfx/monster/goblin/", "gfx/monster/goblin_king/",
        "gfx/monster/lurker/", "gfx/monster/worm/", "gfx/monster/baby_dragon/", "gfx/monster/divebomber/",
        "gfx/monster/mimic/", "gfx/monster/shopkeeper/",
        "sfx/player/", "sfx/menu/", "sfx/misc/", "sfx/enemy/act1/", "sfx/enemy/misc/", "sfx/npc/"};
    const char* const* groups = actTest ? kActGroups : kResGroups;
    const int nGroups = actTest ? (int)(sizeof kActGroups / sizeof *kActGroups) : (int)(sizeof kResGroups / sizeof *kResGroups);
    std::vector<std::string> rootFiles;
    if (actTest)
        vra.forEach([&](const std::string& n) {
            bool img = n.size() > 8 && !n.compare(0, 4, "gfx/") && n.find('/', 4) == std::string::npos && !n.compare(n.size() - 4, 4, ".png");
            bool wav = n.size() > 8 && !n.compare(0, 4, "sfx/") && n.find('/', 4) == std::string::npos && !n.compare(n.size() - 4, 4, ".wav");
            if (img || wav) rootFiles.push_back(n);
        });
    int resPhase = 0;
    bool resPools = false;
    uint64_t resShowUntil = 0;               // 0 esperando, 1 cargando, 2 hecho
    uint64_t resT0 = 0, resStart = logNowUs() + 5000000, resWorstUs = 0;

    uint64_t last = logNowUs(), acc = 0, worst = 0;
    double sumLogic = 0, sumDraw = 0, maxLogic = 0;
    unsigned frames = 0, texSeen = 0;
    float pollMs = 0;
    for (;;) {
        uint64_t now = logNowUs();
        uint64_t dtUs = now - last; last = now;
        acc += dtUs; frames++; if (dtUs > worst) worst = dtUs;
        // Frame lento (> 40 ms): desglose del frame que acaba de terminar, para cazar los tirones de ~84 ms
        if (dtUs > (resPhase == 1 || resPhase == 4 ? 20000u : 40000u))
            LOGP("[frame lento] %.1f ms: entrada %.2f, lógica %.2f, lote %.2f, swap %.2f, resto %.2f | texturas nuevas %u | piso %u",
                 dtUs / 1e3, pollMs, game.logicMs, game.drawMs, game.swapMs,
                 dtUs / 1e3 - pollMs - game.logicMs - game.drawMs - game.swapMs, gfx::texturesCreated() - texSeen, game.floorNum());
        texSeen = gfx::texturesCreated();
        uint64_t tp = logNowUs();
        sf::vitainput::poll();
        pollMs = (logNowUs() - tp) / 1e3f;
        if (sf::Joystick::isButtonPressed(0, 6) && sf::Joystick::isButtonPressed(0, 7)) break;  // SELECT+START sale
        game.frame(dtUs / 1e6f);
        res::pump(pumpMs);   // sube a la GPU lo ya descodificado (3 ms por frame; ver pumpMs)
        if (resTest) {
            if (resPhase == 1 && dtUs > resWorstUs) resWorstUs = dtUs;   // (fase 4 lo mide abajo)
            if (resPhase == 0 && logNowUs() + 1000000 >= resStart && !resPools) { gfx::logPools("antes de ResourceManager"); resPools = true; }
            if (resPhase == 0 && logNowUs() >= resStart) {
                res::resetStats();   // sin lo que ya cargó el prototipo
                logMemory("antes de la prueba de recursos");
                for (int g = 0; g < nGroups; g++) res::request(groups[g]);
                if (!rootFiles.empty()) res::requestFiles("acto/raiz", rootFiles);
                LOGP("[recursos] %s: pedidos %d grupos%s (el hilo de carga recorre el índice)", actTest ? "acto 1 completo" : "prueba",
                     nGroups, rootFiles.empty() ? "" : " + raíz de gfx/ y sfx/");
                resT0 = logNowUs(); resPhase = 1;
            } else if (resPhase == 1 && res::idle()) {
                const res::Stats& st = res::stats();
                LOGP("[recursos] %u en cola (índice %.1f ms en el núcleo 2), %u subidas, %u fallos en %.0f ms | núcleo 2: leer %.0f ms, descodificar %.0f ms | GPU (hilo "
                     "principal): %.0f ms, máx %.2f ms por frame | %.1f MiB RGBA | frame máx durante la carga %.1f ms",
                     st.queued, st.requestMs, st.uploaded, st.failed, (logNowUs() - resT0) / 1e3, st.readMs, st.decodeMs, st.uploadMs,
                     st.maxUploadFrameMs, st.bytesRgba / 1048576.0, resWorstUs / 1e3);
                LOGP("[recursos] modo %s | DXT5 %u imágenes, comprimir %.0f ms | caché: %u leídas (%.1f MiB en %.0f ms), %u "
                     "escritas (%.0f ms) | sonidos %u, %.1f MiB PCM en %.0f ms", res::dxtMode() ? "DXT5" : "RGBA", st.dxtImages,
                     st.compressMs, st.cacheHits, st.cacheBytes / 1048576.0, st.cacheMs, st.cacheWrites, st.cacheWriteMs,
                     st.sounds, st.soundBytes / 1048576.0, st.soundMs);
                LOGP("[recursos] caché de sonidos: %u leídas (%.1f MiB en %.0f ms, de ellos leer %.0f ms) | %u escritas (comprimir "
                     "%.0f ms, escribir %.0f ms) | sonidos desde data.vra %.0f ms", st.sndCacheHits, st.sndCacheBytes / 1048576.0,
                     st.sndCacheMs, st.sndCacheReadMs, st.sndCacheWrites, st.sndPackMs, st.sndCacheWriteMs, st.soundMs);
                gfx::logPools("con los recursos cargados");
                if (actTest) {
                    uint64_t tv = logNowUs(); unsigned checked = 0;
                    unsigned bad = res::verifySounds(checked);
                    LOGP("[recursos] comprobación de sonidos (bloquea; solo en la prueba): %u comparados con el .wav, %u distintos, %.0f ms",
                         checked, bad, (logNowUs() - tv) / 1e3);
                }
                logMemory("con los recursos cargados");
                // se ve en pantalla un rato, para comparar RGBA y DXT5 a ojo; luego se libera
                game.debugOverlay = [] {
                    static const char* show[] = {"gfx/gui/title.png", "gfx/classes/knight/", "gfx/items/", "gfx/doodads/"};
                    float x = 8, y = 330;
                    for (auto* nm : show) {
                        GfxTexture* t = res::get(nm);
                        if (!t) t = res::firstWithPrefix(nm);
                        if (!t) continue;
                        float w = t->w, h = t->h, sc = h > 200 ? 200.f / h : 2.f;
                        if (w * sc > 400) sc = 400.f / w;
                        if (GfxVertex* v = gfx::reserve(t, Blend::Alpha, 4, true)) {
                            float X[4] = {x, x + w * sc, x + w * sc, x}, Y[4] = {y, y, y + h * sc, y + h * sc};
                            float U[4] = {0, 1, 1, 0}, V[4] = {0, 0, 1, 1};
                            for (int k = 0; k < 4; k++) v[k] = {X[k], Y[k], U[k], V[k], 0xFFFFFFFFu};
                        }
                        x += w * sc + 8;
                    }
                    static int logged = 0;
                    if (!logged++) LOGI("[recursos] franja de prueba: %.0f px de ancho (título %s)", x - 8, res::get("gfx/gui/title.png") ? "sí" : "no");
                };
                resShowUntil = logNowUs() + 25000000;   // 25 s: la hora de las capturas varía
                resPhase = 3;
            } else if (resPhase == 3 && logNowUs() >= resShowUntil) {
                game.debugOverlay = nullptr;
                uint64_t tr = logNowUs();
                unsigned freed = 0;
                for (int g = 0; g < nGroups; g++) freed += res::release(groups[g]);
                (void)freed;
                LOGP("[recursos] liberación pedida en %.2f ms (%d grupos; se quitan y destruyen por partes en pump)",
                     (logNowUs() - tr) / 1e3, nGroups);
                resT0 = logNowUs(); resWorstUs = 0; resPhase = 4;
            } else if (resPhase == 4) {
                if (dtUs > resWorstUs) resWorstUs = dtUs;
                if (!res::pendingFree()) {
                    LOGP("[recursos] liberación por partes terminada: %u quitadas, %u destruidas en %.0f ms, frame máx %.1f ms",
                         res::stats().released, res::stats().freed, (logNowUs() - resT0) / 1e3, resWorstUs / 1e3);
                    gfx::logPools("tras liberar");
                    resPhase = 2;
                }
            }
        }
        sumLogic += game.logicMs; sumDraw += game.drawMs; if (game.logicMs > maxLogic) maxLogic = game.logicMs;
        if (acc >= 5000000) {
            float fps = frames / (acc / 1e6);
            float lg = sumLogic / frames, dr = sumDraw / frames, mix = audio::mixCostUs() * 16.7f / 10.7f / 1000.f;
            const char* bound = fps >= 59.f ? "dentro de 16,7 ms"
                              : (lg + dr > 14.f ? "CPU-bound: hilo principal (lógica+lote)" : "GPU-bound: relleno o envío");
            LOGP("fps %.1f, frame máx %.1f ms | lógica %.2f ms (máx %.2f), lote %.2f ms, %u llamadas, %u vértices | "
                 "audio %.2f ms núcleo %d, cortes %u, efectos %u/%u sonados [%s]", fps, worst / 1e3, lg, maxLogic, dr, gfx::drawCalls(),
                 gfx::vertices(), mix, audio::mixCore(), audio::underruns(), audio::sfxDone(), audio::sfxPlayed(), bound);
            LOGI("jugador: piso %u, x %.0f y %.0f, %s, vida %d | superados %u, bajas %u, muertes %u, golpes %u, enemigos vivos %u | piloto: camino %u, replanes %u, atascos %u, sin camino %u, desvíos %u", game.floorNum(), game.playerPos().x, game.playerPos().y, game.playerOnGround() ? "suelo" : "aire", game.playerHp(), game.floorsCleared, game.kills, game.deaths, game.hitsTaken, game.enemiesAlive(), (unsigned)game.bot.pathLen(), game.bot.replans, game.bot.stuck, game.bot.noPath, game.bot.offPath);
            if (game.hitsDealt)
                LOGI("golpes del jugador (attacks.json): %u, daño %u–%u, medio %.1f", game.hitsDealt, game.dmgMinSeen,
                     game.dmgMaxSeen, (float)game.damageDealt / game.hitsDealt);
            LOGI("monstruos del piso: rata %u, limo %u, murciélago %u, goblin %u, acechador %u, bombardero %u, mimo %u | ataques de goblin (goblin-stab): %u, aciertos %u, daño %u–%u",
                 game.spawned[proto::Rat], game.spawned[proto::Slime], game.spawned[proto::Bat], game.spawned[proto::Goblin],
                 game.spawned[proto::Lurker], game.spawned[proto::DiveBomber], game.spawned[proto::Mimic],
                 game.monsterSwings, game.monsterHits, game.monsterHits ? game.monsterDmgMin : 0, game.monsterDmgMax);
            LOGI("variantes de color: %u monstruos del piso, %u texturas recoloreadas (%.1f ms) | acechador mordiscos %u, bombardero explosiones %u, mimos despiertos %u, aciertos %u",
                 game.variants, game.recolored, game.recolorMs, game.lurkerBites, game.bomberBlasts, game.mimicWakes, game.specialHits);
            LOGI("lista de entidades: hasta %u a la vez | golpes resueltos en el bucle común: del jugador %u, de monstruos %u",
                 game.actorsMax, game.strikesByPlayer, game.strikesByMonsters);
            LOGI("armas: %s, %s | tensados %u, sin fuerza %u, hechizos %u | proyectiles del jugador %u, aciertos %u, cambios de arma %u",
                 proto::classDef(game.playerClass).name, game.playerWeapon(), game.playerDraws(), game.playerCancels(), game.playerCasts(),
                 game.playerShots, game.playerShotHits, game.weaponSwaps);
            LOGI("objetos: oro %d (soltado %u, recogido %u), a la mochila %u (lleva %u), cofres abiertos %u de %u, pociones %u, compras %u (sin oro %u), equipadas %u, tiradas %u, tiendas %u",
                 game.gold, game.goldDropped, game.goldPicked, game.itemsPicked, game.invCount(), game.chestsOpened, game.chestsPlaced,
                 game.potionsDrunk, game.itemsBought, game.buyNoGold, game.itemsEquipped, game.itemsDropped, game.shopsPlaced);
            LOGI("equipo: defensa %d | daño recibido %u (sin defensa %u), pergaminos leídos %u",
                 game.playerDefense(), game.dmgTaken, game.dmgRaw, game.scrollsRead);
            {
                std::string sp;
                for (int k = 0; k < 12; k++) if (game.spellUses[k]) { sp += " "; sp += proto::Game::spellName(k); sp += " " + std::to_string(game.spellUses[k]); }
                LOGI("magia: hechizos%s | sin cargas %u, sin maná %u, teselas cavadas %u, estados puestos %u (daño por estado %u), cadenas %u",
                     sp.empty() ? " ninguno" : sp.c_str(), game.noCharges, game.noManaTries, game.tilesDug, game.statusHits, game.statusTicks, game.chains);
                LOGI("identificar: pociones conocidas %u de 10 (aprendidas %u), pergaminos %u de 8 (aprendidos %u), equipo identificado %u | "
                     "malditos puestos %u, no se los quita %u, maldiciones quitadas %u", game.knownPotions(), game.potionsLearned,
                     game.knownScrolls(), game.scrollsLearned, game.itemsIdentified, game.cursedWorn, game.curseBlocked, game.uncursed);
                LOGI("tendero: enfadado %u, muerto %u, robos %u, disparos %u", game.keeperAngered, game.keeperKilled, game.itemsStolen, game.keeperShots);
            }
            if (game.bossesMet)
                LOGI("jefes: vistos %u, muertos %u, vida del actual %d, acciones %u, aciertos al jugador %u, proyectiles %u (aciertos %u), invocados %u, combate %.0f s",
                     game.bossesMet, game.bossesKilled, game.bossHpLeft, game.bossActions, game.bossHits, game.shotsFired,
                     game.shotHits, game.summons, game.bossFightS);
            acc = worst = 0; frames = 0; sumLogic = sumDraw = maxLogic = 0;
            static unsigned windows = 0;
            if (++windows % 12 == 0) gfx::logPools("en juego");   // cada minuto
        }
        // la espera de sincronía la hace vglSwapBuffers (antes se esperaba dos veces → frames de 33 ms)
    }
    res::shutdown();
    logMemory("al salir");
    gfx::logPools("al salir");
    audio::shutdown();
    logClose();
    sceKernelExitProcess(0);
    return 0;
}
