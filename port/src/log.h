// Registro a ux0:data/vagante/port.log. Cada línea de rendimiento o error dice qué limita: [CPU-bound], [GPU-bound]...
#pragma once
#include <cstdint>
void logOpen(const char* path);
void logClose();
void logLine(const char* lvl, const char* fmt, ...);
uint64_t logNowUs();
#define LOGI(...) logLine("I", __VA_ARGS__)
#define LOGE(...) logLine("E", __VA_ARGS__)
#define LOGP(...) logLine("P", __VA_ARGS__)
