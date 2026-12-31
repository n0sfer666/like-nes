#pragma once
#include <cstdint>

#include "field_types.hpp"

namespace render {

inline constexpr uint32_t NO_MESH = 0xffffffffu;
inline constexpr int16_t MESH_OUT_ONE = 4096;

struct MeshVertex {
    float x = 0, y = 0;
    float depth = 0, thick = 0;
    int16_t out_x = 0, out_y = 0;
};
static_assert(sizeof(MeshVertex) == 20);

struct MeshPart {
    uint32_t first_vertex = 0, vertex_count = 0;
    uint32_t first_index = 0, index_count = 0;
    uint32_t rim_index_count = 0;
};

struct MeshInstance {
    float place[4] = {};
    float axis[4] = {};
    float texels[4] = {};
    uint32_t rgba = 0, rgba_end = 0;
    float scale = 1;
    uint32_t flags = 0;
    uint32_t mesh = NO_MESH;
    float z = 0;
};
static_assert(sizeof(MeshInstance) == 72);

} // namespace render
