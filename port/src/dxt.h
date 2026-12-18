// Compresor DXT5 (BC3) propio, pensado para pixel art: por bloque de 4×4 elige como extremos de color el par de colores
// del bloque más alejados entre sí (no la caja envolvente), así un bloque de dos colores sale exacto.
// Sin GL: se usa desde el hilo de carga. Salida en el orden estándar de bloques (vitaGL los reordena para la GPU).
#pragma once
#include <cstdint>
#include <vector>

namespace dxt {
// w y h múltiplos de 4. out recibe w*h bytes (16 bytes por bloque de 4×4).
void compressDxt5(const uint8_t* rgba, int w, int h, std::vector<uint8_t>& out);
}
