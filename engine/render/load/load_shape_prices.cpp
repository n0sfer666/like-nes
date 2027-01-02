#include "load_shape_prices.hpp"

#include <array>

#include "load_quads.hpp"
#include "load_shapes.hpp"

namespace renderload {
namespace {

struct ShapePrice {
    const char* label;
    ShapeCounts one;
    Dressing dressing;
};

constexpr std::array<ShapePrice, 6> SHAPE_PRICES = {{
    {"1000 ribbons, 32 points each", {1, 0, 0}, Dressing::Plain},
    {"1000 ribbons with an effect", {1, 0, 0}, Dressing::Effect},
    {"1000 fields", {0, 1, 0}, Dressing::Plain},
    {"1000 fields with an effect", {0, 1, 0}, Dressing::Effect},
    {"1000 meshes, 49 vertices each", {0, 0, 1}, Dressing::Plain},
    {"1000 meshes with an effect", {0, 0, 1}, Dressing::Effect},
}};
static_assert(RIBBON_POINTS == 32 && MESH_VERTICES == 49);

} // namespace

bool price_shapes(const GpuContext& gpu, const PriceRequest& r, std::vector<Price>& out) {
    constexpr WGPUTextureFormat FORMAT = WGPUTextureFormat_RGBA8Unorm;
    constexpr Counts COUNTS = {300, 800, 1500};
    render::QuadRenderer quads;
    Shapes shapes({COUNTS.back(), COUNTS.back(), COUNTS.back()});
    const Target target = make_target(gpu.device, r.width, r.height, FORMAT);
    if (!target || !quads.init(gpu.device, gpu.queue, FORMAT, 1) || !add_layer_texture(quads, 0) ||
        !shapes.init(gpu, quads, FORMAT))
        return false;
    bool complete = true;
    for (const ShapePrice& p : SHAPE_PRICES) {
        const Workload work{p.label, COUNTS, 1e-3, [&](WGPUCommandEncoder enc, PassTimer& t, uint32_t count) {
            const ShapeCounts counts{p.one.ribbons * count, p.one.fields * count, p.one.meshes * count};
            complete &= shapes.upload(quads, counts, p.dressing, {r.width, r.height, 0});
            render_pass(enc, target.view.get(), t.stamp(),
                        [&](WGPURenderPassEncoder pass) { complete &= shapes.draw(pass, quads); });
        }};
        if (!price(gpu, r, work, out) || !complete) return false;
    }
    return true;
}

} // namespace renderload
