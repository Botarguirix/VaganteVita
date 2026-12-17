#include "log.h"
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>

// El registro ya no escribe en la tarjeta desde el hilo que llama: cada sceIoWrite costaba un frame entero de
// vez en cuando ([bandwidth-bound] escritura síncrona a ux0 en el hilo principal → frames de 30–43 ms).
// Las líneas van a un búfer y un hilo de prioridad baja en el núcleo 1 lo vuelca cada 250 ms.
static SceUID g_fd = -1, g_mtx = -1, g_thread = -1;
static char g_buf[64 * 1024];
static int g_len = 0;
static volatile bool g_run = false;
static bool g_async = false;

uint64_t logNowUs() { return sceKernelGetProcessTimeWide(); }

static void flushLocked() {
    if (g_len > 0 && g_fd >= 0) sceIoWrite(g_fd, g_buf, g_len);
    g_len = 0;
}

static int writer(SceSize, void*) {
    static char local[sizeof g_buf];
    while (g_run) {
        sceKernelDelayThread(250 * 1000);
        sceKernelLockMutex(g_mtx, 1, nullptr);
        int n = g_len;
        memcpy(local, g_buf, n);
        g_len = 0;
        sceKernelUnlockMutex(g_mtx, 1);
        if (n > 0 && g_fd >= 0) sceIoWrite(g_fd, local, n);
    }
    return sceKernelExitDeleteThread(0);
}

void logOpen(const char* path) {
    g_fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    g_mtx = sceKernelCreateMutex("vg_log", 0, 0, nullptr);
    g_run = true;
    g_thread = sceKernelCreateThread("vg_log", writer, 160 /* prioridad baja (64 alta … 191 baja) */, 16 * 1024, 0,
                                     0x20000 /* núcleo 1 */, nullptr);
    g_async = g_mtx >= 0 && g_thread >= 0 && sceKernelStartThread(g_thread, 0, nullptr) >= 0;
    if (!g_async) g_run = false;
    logLine("I", "registro: %s (hilo 0x%08X, mutex 0x%08X)", g_async ? "asíncrono en el núcleo 1" : "síncrono (falló el hilo)",
            (unsigned)g_thread, (unsigned)g_mtx);
}

void logClose() {
    if (g_async) {
        g_run = false;
        sceKernelWaitThreadEnd(g_thread, nullptr, nullptr);
        sceKernelLockMutex(g_mtx, 1, nullptr);
        flushLocked();
        sceKernelUnlockMutex(g_mtx, 1);
    }
    if (g_fd >= 0) sceIoClose(g_fd);
    g_fd = -1;
}

void logLine(const char* lvl, const char* fmt, ...) {
    if (g_fd < 0) return;
    char buf[512];
    int n = snprintf(buf, sizeof buf, "%8.3f %s ", logNowUs() / 1e6, lvl);
    va_list ap; va_start(ap, fmt);
    n += vsnprintf(buf + n, sizeof buf - n - 1, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\n';
    if (!g_async) { sceIoWrite(g_fd, buf, n); return; }
    sceKernelLockMutex(g_mtx, 1, nullptr);
    if (g_len + n > (int)sizeof g_buf) flushLocked();   // búfer lleno: escribir aquí (raro)
    memcpy(g_buf + g_len, buf, n);
    g_len += n;
    sceKernelUnlockMutex(g_mtx, 1);
}
