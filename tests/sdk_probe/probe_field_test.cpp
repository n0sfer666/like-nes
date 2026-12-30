#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "gpu.hpp"
#include "render_capture.hpp"
#include "shape_place.hpp"

namespace {

constexpr uint32_t SIDE = 64;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("probe-field: FAIL: %s\n", what);
    ++fails;
}

template <typename Draw>
std::vector<uint8_t> offscreen(const GpuContext& gpu, Draw&& draw) {
    WGPUTextureDescriptor desc = {};
    desc.dimension = WGPUTextureDimension_2D;
    desc.size = WGPUExtent3D{SIDE, SIDE, 1};
    desc.format = WGPUTextureFormat_RGBA8Unorm;
    desc.mipLevelCount = 1;
    desc.sampleCount = 1;
    desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    WGPUTexture texture = wgpuDeviceCreateTexture(gpu.device, &desc);
    WGPUTextureView view = wgpuTextureCreateView(texture, nullptr);
    WGPURenderPassColorAttachment color = {};
    color.view = view;
    color.loadOp = WGPULoadOp_Clear;
    color.storeOp = WGPUStoreOp_Store;
    color.clearValue = {0, 0, 0, 1};
    WGPURenderPassDescriptor pass_desc = {};
    pass_desc.colorAttachmentCount = 1;
    pass_desc.colorAttachments = &color;
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(gpu.device, nullptr);
    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(encoder, &pass_desc);
    draw(pass);
    wgpuRenderPassEncoderEnd(pass);
    WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
    wgpuQueueSubmit(gpu.queue, 1, &commands);
    wgpuCommandBufferRelease(commands);
    wgpuRenderPassEncoderRelease(pass);
    wgpuCommandEncoderRelease(encoder);
    std::vector<uint8_t> px = capture::readback_rgba(gpu.device, gpu.queue, texture, SIDE, SIDE);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(texture);
    return px;
}

bool is(const std::vector<uint8_t>& px, uint32_t x, uint32_t y, int r, int g, int b) {
    const std::size_t at = (std::size_t{y} * SIDE + x) * 4;
    if (px.size() < at + 4) return false;
    return std::abs(px[at] - r) <= 2 && std::abs(px[at + 1] - g) <= 2 && std::abs(px[at + 2] - b) <= 2;
}

void draw_field(const GpuContext& gpu) {
    render::DrawItem items[2];
    uint64_t keys[2];
    render::DrawRun runs[2];
    render::FieldCell cells[4];
    render::ShapeInstance shapes[2];
    render::DrawList draws(items, keys);
    render::FieldList fields(cells, shapes);
    render::QuadRenderer quads;
    render::FieldRenderer renderer;
    render::MeshRenderer meshes;
    if (!quads.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 1) ||
        !renderer.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 2, 4)) {
        check(false, "the renderers start");
        return;
    }
    const framework::graphics::Viewport view{{fix32::from_int(32), fix32::from_int(32)}, fix32::from_int(2), 1};
    const framework::Vec2 east{fix32::from_int(1), fix32{}};
    const render::ShapePlace place =
        framework::graphics::place_shape({fix32::from_int(4), fix32{}}, east, fix32::from_int(1), view, {});
    const render::Field pair[] = {render::field_rect({-4, 0}, 8, 8), render::field_circle({6, 0}, 4)};
    check(fields.push(draws, 0, pair, place,
                      {.fill = render::paint_solid(0x20c060ff), .stroke = 1, .stroke_rgba = 0xffffffff}),
          "two fields are one shape");
    const uint32_t count = draws.build(runs);
    check(count == 1 && renderer.upload(fields, draws, quads, SIDE, SIDE), "one run is uploaded");
    uint32_t drawn = 0;
    const std::vector<uint8_t> px = offscreen(gpu, [&](WGPURenderPassEncoder pass) {
        drawn = render::draw_runs(pass, quads, renderer, meshes, std::span(runs).first(count));
    });
    check(drawn == 1, "one draw call");
    check(is(px, 32, 32, 0x20, 0xc0, 0x60), "the box is painted");
    check(is(px, 56, 32, 0x20, 0xc0, 0x60), "the disc is painted");
    check(is(px, 32, 16, 255, 255, 255) && is(px, 58, 32, 255, 255, 255), "the outline runs around both");
    check(is(px, 48, 32, 0x20, 0xc0, 0x60), "and not between them");
    check(is(px, 32, 14, 0, 0, 0) && is(px, 62, 32, 0, 0, 0), "nothing outside");
    renderer.shutdown();
    quads.shutdown();
}

} // namespace

int main() {
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("probe-field: FAIL: no GPU adapter\n");
        return 1;
    }
    draw_field(gpu);
    gpu.shutdown();
    std::printf("probe-field: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
