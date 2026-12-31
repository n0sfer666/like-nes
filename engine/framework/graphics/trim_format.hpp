#pragma once
#include <cstdint>

namespace framework::graphics {

constexpr uint8_t TRIM_MAGIC[4] = {'L', 'N', 'T', 'R'};
constexpr uint32_t TRIM_VERSION = 1;
constexpr uint32_t TRIM_LEVELS = 8;
constexpr uint32_t TRIM_POINTS = TRIM_LEVELS * 2;
constexpr uint32_t TRIM_TEXEL = 4;
constexpr uint32_t MAX_TRIM_SIDE = 65535 / TRIM_TEXEL;
constexpr uint32_t MAX_TRIMS = 65535;
constexpr uint16_t NO_TRIM = 0;

struct TrimPoint {
    uint16_t x;
    uint16_t y;
};
static_assert(sizeof(TrimPoint) == 4, "TrimPoint layout pinned (zero-parse ABI)");

struct TrimRow {
    uint64_t texture_guid;
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
    TrimPoint points[TRIM_POINTS];
};
static_assert(sizeof(TrimRow) == 80, "TrimRow layout pinned (zero-parse ABI)");

} // namespace framework::graphics
