#include "ribbons.hpp"

#include "field_make.hpp"
#include "ribbon_curves.hpp"
#include "scene.hpp"

namespace {

bool add_trail(render::RibbonList& list, render::DrawList& draws) {
    // docs:begin(trail)
    const render::Point controls[] = {{-20, 20}, {-20, -28}, {20, -28}, {20, 20}};
    render::Point path[64];
    uint32_t count = 0;
    if (!render::ribbon_bezier(controls, 0.25f, path, count)) return false;

    const render::RibbonStop profile[] = {{.at = 0, .width = 0.25f}, {.at = 1, .width = 1}};
    const render::RibbonStyle style = {
        .fill = render::paint_solid(LEAF), .width = 8, .join = render::RibbonJoin::Round,
        .cap = render::RibbonCap::Round, .profile = profile};
    return list.push(draws, BACK, std::span(path).first(count), {.at = {288, 32}}, style);
    // docs:end(trail)
}

bool add_ring(render::RibbonList& list, render::DrawList& draws) {
    // docs:begin(ring)
    const render::Point through[] = {{0, -10}, {10, 0}, {0, 10}, {-10, 0}};
    render::Point path[64];
    uint32_t count = 0;
    if (!render::ribbon_catmull_rom(through, 0.25f, path, count, true)) return false;

    const render::RibbonStyle style = {.fill = render::paint_solid(GOLD), .width = 4, .closed = true};
    return list.push(draws, BACK, std::span(path).first(count), {.at = {288, 42}}, style);
    // docs:end(ring)
}

} // namespace

bool Ribbons::start(const GpuContext& gpu, const render::PassFormat& format) {
    // docs:begin(start)
    return renderer.init(gpu.device, gpu.queue, format, MAX_RIBBONS, MAX_RIBBON_POINTS);
    // docs:end(start)
}

bool Ribbons::fill(render::DrawList& draws) {
    list.clear();
    return add_trail(list, draws) && add_ring(list, draws);
}

bool Ribbons::upload(const render::DrawList& draws, const render::QuadRenderer& quads) {
    // docs:begin(upload)
    return renderer.upload(list, draws, quads, WIDTH, HEIGHT);
    // docs:end(upload)
}
