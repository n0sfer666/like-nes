#pragma once
#include <cstdint>

namespace render {
// Геометрия в экранных пикселях, источник в текселях; общий CPU-контракт с QuadRenderer.
struct Quad {
    float x = 0, y = 0, w = 0, h = 0;
    float tx = 0, ty = 0, tw = 0, th = 0;
    uint32_t rgba = 0xffffffffu;
    uint16_t flip = 0;
    uint16_t trim = 0;
    float dx = 1, dy = 0;
};
static_assert(sizeof(Quad) == 48);
inline constexpr uint32_t NO_MATERIAL = 0;
inline constexpr uint16_t NO_TRIM = 0;
inline constexpr uint32_t NO_TEXTURE = UINT32_MAX;
inline constexpr uint32_t QUAD_TRIM_POINTS = 16;
struct QuadTrim {
    float cell[4] = {};
    uint32_t texture[4] = {NO_TEXTURE, 0, 0, 0};
    float points[QUAD_TRIM_POINTS][2] = {};
};
static_assert(sizeof(QuadTrim) == 160);
struct QuadParams {
    float value[8] = {};
};
static_assert(sizeof(QuadParams) == 32);
struct QuadRun {
    uint32_t first = 0, count = 0, texture = 0;
    uint32_t material = NO_MATERIAL, params = 0;
};
}
