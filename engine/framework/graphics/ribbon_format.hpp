#pragma once
#include <cstddef>
#include <cstdint>

namespace framework::graphics {

inline constexpr uint8_t RIBBON_MAGIC[4] = {'L', 'N', 'R', 'B'};
inline constexpr uint32_t RIBBON_VERSION = 1;
inline constexpr uint32_t MAX_RIBBON_POINTS = 65536;

struct RibbonDot {
    float x;
    float y;
};
static_assert(sizeof(RibbonDot) == 8, "RibbonDot layout pinned (zero-parse ABI)");

struct RibbonLine {
    uint32_t point_count;
    uint32_t closed;
};
static_assert(sizeof(RibbonLine) == 8, "RibbonLine layout pinned (zero-parse ABI)");

struct RibbonRow {
    uint32_t name_offset;
    uint32_t line_offset;
    uint32_t line_count;
    uint32_t point_offset;
    uint32_t point_count;
    uint32_t recipe;
    float min_x;
    float min_y;
    float max_x;
    float max_y;
    float min_scale;
    float max_scale;
};
static_assert(sizeof(RibbonRow) == 48 && offsetof(RibbonRow, min_x) == 24,
              "RibbonRow layout pinned (zero-parse ABI)");

} // namespace framework::graphics
