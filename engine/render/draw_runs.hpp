#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>

#include "draw_area.hpp"
#include "draw_list.hpp"
#include "field_batch.hpp"
#include "mesh_batch.hpp"
#include "quad_batch.hpp"
#include "ribbon_batch.hpp"

namespace render {

struct FrameDraws {
    const QuadRenderer& quads;
    const FieldRenderer& fields;
    const MeshRenderer& meshes;
    std::span<const DrawRun> runs;
    const RibbonRenderer* ribbons = nullptr;
};

struct RunsSkipped {
    uint32_t passes = 0;
    uint32_t ribbons = 0;
};

uint32_t draw_runs(WGPURenderPassEncoder pass, const FrameDraws& draws, const DrawArea& area = {},
                   RunsSkipped* skipped = nullptr);
uint32_t draw_runs(WGPURenderPassEncoder pass, const QuadRenderer& quads, const FieldRenderer& fields,
                   const MeshRenderer& meshes, std::span<const DrawRun> runs, const DrawArea& area = {},
                   uint32_t* skipped_passes = nullptr);

} // namespace render
