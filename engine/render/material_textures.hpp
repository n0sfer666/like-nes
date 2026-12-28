#pragma once

#include <webgpu/webgpu.h>

#include <cstdint>
#include <vector>

// Картинки сцены гейтов считаются в коде, а не читаются с диска: движковому гейту нужен кадр,
// воспроизводимый на любой машине, а файл привязал бы его к бандлу игры-образца.
namespace matgold {

inline constexpr uint32_t TEXTURE_SIDE = 32;
inline constexpr float SPRITE_R2 = 0.155f;

// Спрайт: круг в квадрате 32×32 с мягким краем, за кругом альфа 0. Байты те же, что у запечённого
// спрайта: sRGB, цвет умножен на альфу в линейном свете. Обводке и растворению нужна кромка,
// а смешиванию — полупрозрачные тексели: сплошной квад не даёт ни того, ни другого.
std::vector<uint8_t> sprite_pixels();

// Шум для растворения. Детерминированный: тот же байт на любой машине, иначе кадр гейта расходится
// не из-за бэкенда, а из-за генератора.
std::vector<uint8_t> noise_pixels();

WGPUTexture upload_texture(WGPUDevice device, WGPUQueue queue, const std::vector<uint8_t>& px);

} // namespace matgold
