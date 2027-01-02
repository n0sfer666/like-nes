#include <array>
#include <cstdint>
#include <cstdio>
#include <span>
#include <vector>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "gpu.hpp"
#include "live_ribbon.hpp"
#include "probe_offscreen.hpp"
#include "ribbon_curves.hpp"
#include "shape_place.hpp"

namespace {

using probe::is;
using probe::SIDE;

constexpr int ZOOM = 2;
constexpr float TOLERANCE = 0.25f / ZOOM;
constexpr render::Point ARCH[] = {{-12, 8}, {-12, -8}, {12, -8}, {12, 8}};
constexpr render::Point RING[] = {{0, -4}, {4, 0}, {0, 4}, {-4, 0}};

constexpr uint32_t MAX_RIBBONS = 3, MAX_POINTS = 192;

int fails = 0;

bool check(bool ok, const char* what) {
    if (ok) return true;
    std::printf("probe-ribbon: FAIL: %s\n", what);
    ++fails;
    return false;
}

struct Curve {
    std::array<render::Point, 64> room{};
    uint32_t count = 0;

    std::span<const render::Point> path() const { return std::span(room).first(count); }
};

render::ShapePlace place(int x, int y) {
    const framework::graphics::Viewport view{{fix32::from_int(32), fix32::from_int(32)}, fix32::from_int(ZOOM), 1};
    const framework::Vec2 east{fix32::from_int(1), fix32{}};
    return framework::graphics::place_shape({fix32::from_int(x), fix32::from_int(y)}, east, fix32::from_int(1), view, {});
}

struct Renderers {
    render::QuadRenderer quads;
    render::FieldRenderer fields;
    render::MeshRenderer meshes;
    render::RibbonRenderer ribbons;

    bool init(const GpuContext& gpu) {
        const WGPUTextureFormat format = WGPUTextureFormat_RGBA8Unorm;
        return quads.init(gpu.device, gpu.queue, format, 1) && ribbons.init(gpu.device, gpu.queue, format, MAX_RIBBONS, MAX_POINTS);
    }
    ~Renderers() {
        ribbons.shutdown();
        quads.shutdown();
    }
};

void draw_ribbons(const GpuContext& gpu) {
    Curve arch, ring;
    if (!check(render::ribbon_bezier(ARCH, TOLERANCE, arch.room, arch.count), "the arch fits its buffer") ||
        !check(render::ribbon_catmull_rom(RING, TOLERANCE, ring.room, ring.count, true), "the ring fits its buffer"))
        return;
    Renderers r;
    if (!check(r.init(gpu), "the renderers start")) return;
    render::DrawItem items[MAX_RIBBONS];
    uint64_t keys[MAX_RIBBONS];
    render::DrawRun runs[MAX_RIBBONS];
    render::RibbonPoint points[MAX_POINTS];
    render::RibbonShape shapes[MAX_RIBBONS];
    render::DrawList draws(items, keys);
    render::RibbonList ribbons(points, shapes);
    const render::RibbonStyle wide{.fill = render::paint_solid(0x20c060ff), .width = 4, .cap = render::RibbonCap::Round};
    const render::RibbonStyle thin{.fill = render::paint_solid(0xff8020ff), .width = 1.5f, .closed = true};
    check(ribbons.push(draws, 0, arch.path(), place(0, 0), wide) &&
              ribbons.push(draws, 0, ring.path(), place(0, 6), thin) &&
              ribbons.push(draws, 0, arch.path(), place(100, 0), wide),
          "three ribbons are taken");
    const uint32_t count = draws.build(runs);
    check(count == 1 && r.ribbons.upload(ribbons, draws, r.quads, SIDE, SIDE), "one run is uploaded");
    check(r.ribbons.culled() == 1, "the ribbon off the screen is skipped");
    uint32_t drawn = 0;
    render::RunsSkipped skipped;
    const std::vector<uint8_t> px = probe::offscreen(gpu, [&](WGPURenderPassEncoder pass) {
        drawn = render::draw_runs(pass, {r.quads, r.fields, r.meshes, std::span(runs).first(count), &r.ribbons}, {},
                                  &skipped);
    });
    check(drawn == 1 && skipped.ribbons == 0, "one draw call");
    check(is(px, 32, 24, 0x20, 0xc0, 0x60), "the arch runs along the curve");
    check(is(px, 32, 17, 0, 0, 0) && is(px, 32, 31, 0, 0, 0), "and is as wide as asked");
    check(is(px, 8, 50, 0x20, 0xc0, 0x60) && is(px, 56, 50, 0x20, 0xc0, 0x60), "its ends are round");
    check(is(px, 8, 54, 0, 0, 0) && is(px, 56, 54, 0, 0, 0), "and stop there");
    check(is(px, 37, 38, 0xff, 0x80, 0x20) && is(px, 37, 49, 0xff, 0x80, 0x20) && is(px, 26, 49, 0xff, 0x80, 0x20),
          "the ring bends between its points");
    check(is(px, 26, 38, 0xff, 0x80, 0x20) && is(px, 30, 36, 0xff, 0x80, 0x20), "and is closed");
    check(is(px, 32, 44, 0, 0, 0), "nothing inside the ring");
}

void draw_trail(const GpuContext& gpu) {
    render::LiveRibbon live(3);
    for (int i = 0; i < 6; ++i) check(live.add_point({static_cast<float>(i * 5 - 12), 0}), "a live ribbon takes a point");
    check(live.points().size() == 3 && live.path().start() == 15, "the oldest points are dropped");
    Renderers r;
    if (!check(r.init(gpu), "the renderers start")) return;
    render::DrawItem items[1];
    uint64_t keys[1];
    render::DrawRun runs[1];
    render::RibbonPoint points[3];
    render::RibbonShape shapes[1];
    render::DrawList draws(items, keys);
    render::RibbonList ribbons(points, shapes);
    const render::RibbonStyle dashed{.fill = render::paint_solid(0x20c060ff), .width = 6, .dash = {4, 3}};
    check(ribbons.push(draws, 0, live.path(), place(0, 0), dashed), "a live ribbon is taken");
    const uint32_t count = draws.build(runs);
    check(count == 1 && r.ribbons.upload(ribbons, draws, r.quads, SIDE, SIDE), "its run is uploaded");
    const std::vector<uint8_t> px = probe::offscreen(gpu, [&](WGPURenderPassEncoder pass) {
        render::draw_runs(pass, {r.quads, r.fields, r.meshes, std::span(runs).first(count), &r.ribbons});
    });
    check(is(px, 40, 32, 0x20, 0xc0, 0x60) && is(px, 41, 32, 0x20, 0xc0, 0x60), "a dash goes on from the dropped points");
    check(is(px, 45, 32, 0, 0, 0) && is(px, 49, 32, 0, 0, 0), "and its gap stays in place");
    check(is(px, 52, 32, 0x20, 0xc0, 0x60) && is(px, 56, 32, 0x20, 0xc0, 0x60), "as does the next dash");
    check(is(px, 30, 32, 0, 0, 0), "nothing is left of the dropped part");
}

} // namespace

int main() {
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("probe-ribbon: FAIL: no GPU adapter\n");
        return 1;
    }
    draw_ribbons(gpu);
    draw_trail(gpu);
    gpu.shutdown();
    std::printf("probe-ribbon: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
