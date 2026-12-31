#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>

#include "draw_area.hpp"
#include "draw_runs.hpp"
#include "frame_copy.hpp"
#include "game_pass.hpp"
#include "pass_timer.hpp"

namespace render {

inline constexpr const char* DRAW_PASS = "draw";

struct FrameTarget {
    WGPUTexture texture = nullptr;
    WGPUTextureView color = nullptr;
    WGPUTextureView depth = nullptr;
    WGPULoadOp load = WGPULoadOp_Clear;
    WGPUColor clear{0, 0, 0, 1};
    DrawArea area{};
};

struct FrameDraws {
    const QuadRenderer& quads;
    const FieldRenderer& fields;
    const MeshRenderer& meshes;
    std::span<const DrawRun> runs;
};

struct FrameCount {
    uint32_t draws = 0;
    uint32_t passes = 0;
    uint32_t skipped = 0;
};

FrameCount draw_frame(WGPUCommandEncoder encoder, const FrameTarget& target, const FrameDraws& draws,
                      std::span<const GamePass> passes, FrameCopy& copy, PassTimer* timer = nullptr);

} // namespace render
