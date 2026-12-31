#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>

#include "draw_list.hpp"
#include "field_batch.hpp"
#include "mesh_batch.hpp"
#include "quad_batch.hpp"

namespace render {

struct DrawArea {
    float x = 0, y = 0;
    float width = 0, height = 0;
};

uint32_t draw_runs(WGPURenderPassEncoder pass, const QuadRenderer& quads, const FieldRenderer& fields,
                   const MeshRenderer& meshes, std::span<const DrawRun> runs, const DrawArea& area = {});

} // namespace render
