#include <cstdint>
#include <cstdio>
#include <vector>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "gpu.hpp"
#include "probe_offscreen.hpp"
#include "shape_place.hpp"

namespace {

using probe::is;
using probe::SIDE;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("probe-field: FAIL: %s\n", what);
    ++fails;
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
    const std::vector<uint8_t> px = probe::offscreen(gpu, [&](WGPURenderPassEncoder pass) {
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
