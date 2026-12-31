#pragma once
#include <cstddef>
#include <cstdint>

namespace framework::graphics {

inline constexpr uint8_t SHAPE_MAGIC[4] = {'L', 'N', 'S', 'H'};
inline constexpr uint32_t SHAPE_VERSION = 2;
inline constexpr uint32_t MAX_SHAPE_VERTICES = 65535;
inline constexpr uint32_t MAX_SHAPE_INDICES = 1u << 20;
inline constexpr int16_t SHAPE_OUT_ONE = 4096;

struct ShapeVertex {
    float x;
    float y;
    float depth;
    float thick;
    int16_t out_x;
    int16_t out_y;
};
static_assert(sizeof(ShapeVertex) == 20 && offsetof(ShapeVertex, out_x) == 16,
              "ShapeVertex layout pinned (zero-parse ABI)");

struct ShapeRow {
    uint32_t name_offset;
    uint32_t vertex_offset;
    uint32_t vertex_count;
    uint32_t index_offset;
    uint32_t index_count;
    uint32_t rim_index_count;
    float min_x;
    float min_y;
    float max_x;
    float max_y;
    float min_scale;
    float max_scale;
    uint32_t recipe;
};
static_assert(sizeof(ShapeRow) == 52 && offsetof(ShapeRow, recipe) == 48,
              "ShapeRow layout pinned (zero-parse ABI)");

} // namespace framework::graphics
