#include <cstdio>

#include "field_make.hpp"
#include "golden_target.hpp"
#include "pass_golden.hpp"

namespace pass_golden {
namespace {

constexpr render::Point PATH[] = {{20, 20}, {200, 200}};

void mark_stencil(WGPUCommandEncoder encoder, const render::FrameTarget& target) {
    WGPURenderPassDepthStencilAttachment depth = {};
    depth.view = target.depth;
    depth.depthLoadOp = WGPULoadOp_Clear;
    depth.depthStoreOp = WGPUStoreOp_Store;
    depth.stencilLoadOp = WGPULoadOp_Clear;
    depth.stencilStoreOp = WGPUStoreOp_Store;
    depth.stencilClearValue = 1;
    WGPURenderPassDescriptor desc = {};
    desc.depthStencilAttachment = &depth;
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &desc);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
}

} // namespace

int check_stencil(GpuContext& gpu) {
    const render::PassFormat format(WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth24PlusStencil8);
    render::QuadRenderer quads;
    render::RibbonRenderer ribbons;
    if (!expect(quads.init(gpu.device, gpu.queue, format, 1) && ribbons.init(gpu.device, gpu.queue, format, 1, 2),
                "the renderers start"))
        return 1;
    const Canvas canvas(gpu, format);
    render::FrameCopy copy;
    copy.init(gpu.device);
    const auto shoot_line = [&](bool once, bool marked) {
        render::DrawItem items[1];
        uint64_t keys[1];
        render::DrawRun runs[1];
        render::RibbonPoint points[2];
        render::RibbonShape shapes[1];
        render::DrawList draws(items, keys);
        render::RibbonList list(points, shapes);
        const render::RibbonStyle style = {.fill = render::paint_solid(0xffffff80), .width = 9, .once = once};
        bool ok = list.push(draws, 0, PATH, {}, style) && draws.build(runs) == 1;
        ok = ribbons.upload(list, draws, quads, SIDE, SIDE) && ok;
        const render::FieldRenderer fields;
        const render::MeshRenderer meshes;
        canvas.submit([&](WGPUCommandEncoder encoder) {
            if (marked) mark_stencil(encoder, canvas.target());
            render::draw_frame(encoder, canvas.target(), {quads, fields, meshes, runs, &ribbons}, {}, copy);
        });
        return ok ? canvas.read() : Frame{};
    };
    const Frame want = shoot_line(false, false);
    const uint32_t lost = golden_target::mismatched(shoot_line(true, true), want);
    std::printf("pass-golden: a used stencil: %u mismatched\n", lost);
    return expect(!want.empty() && lost == 0, "a frame clears the stencil that a game has used") ? 0 : 1;
}

} // namespace pass_golden
