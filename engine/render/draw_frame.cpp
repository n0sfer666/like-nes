#include "draw_frame.hpp"

#include <algorithm>

namespace render {
namespace {

bool of_game(const DrawRun& run) { return run.kind == DrawKind::Passes; }

void draw_part(WGPUCommandEncoder encoder, const FrameTarget& target, WGPULoadOp load, const FrameDraws& draws,
               std::span<const DrawRun> part, PassTimer* timer, FrameCount& count) {
    WGPURenderPassColorAttachment color = {};
    color.view = target.color;
    color.loadOp = load;
    color.storeOp = WGPUStoreOp_Store;
    color.clearValue = target.clear;
    WGPURenderPassDepthStencilAttachment depth = {};
    depth.view = target.depth;
    depth.depthLoadOp = WGPULoadOp_Clear;
    depth.depthStoreOp = WGPUStoreOp_Discard;
    depth.depthClearValue = 1;
    depth.stencilLoadOp = WGPULoadOp_Clear;
    depth.stencilStoreOp = WGPUStoreOp_Discard;
    WGPURenderPassDescriptor desc = {};
    desc.colorAttachmentCount = 1;
    desc.colorAttachments = &color;
    desc.depthStencilAttachment = target.depth ? &depth : nullptr;
    WGPURenderPassEncoder pass = begin_timed_pass(encoder, desc, timer, DRAW_PASS);
    if (!part.empty()) {
        RunsSkipped skipped;
        count.draws += draw_runs(pass, {draws.quads, draws.fields, draws.meshes, part, draws.ribbons}, target.area,
                                 &skipped);
        count.ribbons_skipped += skipped.ribbons;
    }
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
}

bool call(WGPUCommandEncoder encoder, const FrameTarget& target, const GamePass& pass, FrameCopy& copy,
          PassTimer* timer) {
    if (!pass.draw || !target.texture) return false;
    PassContext context;
    if (pass.reads_frame) {
        context.frame = copy.take(encoder, target.texture);
        if (!context.frame) return false;
    }
    context.encoder = encoder;
    context.target = pass.writes_frame ? target.color : nullptr;
    context.format = wgpuTextureGetFormat(target.texture);
    context.width = wgpuTextureGetWidth(target.texture);
    context.height = wgpuTextureGetHeight(target.texture);
    context.area = target.area;
    context.name = pass.name;
    context.timer = timer;
    pass.draw(context);
    return true;
}

} // namespace

FrameCount draw_frame(WGPUCommandEncoder encoder, const FrameTarget& target, const FrameDraws& draws,
                      std::span<const GamePass> passes, FrameCopy& copy, PassTimer* timer) {
    FrameCount count;
    WGPULoadOp load = target.load;
    std::span<const DrawRun> rest = draws.runs;
    while (!rest.empty() || load == WGPULoadOp_Clear) {
        const auto stop = std::ranges::find_if(rest, of_game);
        const auto part = rest.first(static_cast<std::size_t>(stop - rest.begin()));
        if (!part.empty() || load == WGPULoadOp_Clear)
            draw_part(encoder, target, load, draws, part, timer, count);
        load = WGPULoadOp_Load;
        rest = rest.subspan(part.size());
        if (rest.empty()) break;
        const QuadRun& called = rest.front().range;
        for (uint32_t i = 0; i < called.count; ++i) {
            const std::size_t at = std::size_t{called.first} + i;
            if (at < passes.size() && call(encoder, target, passes[at], copy, timer)) ++count.passes;
            else ++count.skipped;
        }
        rest = rest.subspan(1);
    }
    return count;
}

} // namespace render
