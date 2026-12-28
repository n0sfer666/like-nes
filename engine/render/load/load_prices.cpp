#include "load_prices.hpp"

#include <algorithm>
#include <array>
#include <functional>

#include "load_blur.hpp"
#include "load_measure.hpp"
#include "load_mesh.hpp"
#include "load_quads.hpp"

namespace renderload {
namespace {

constexpr uint32_t BLURS_MAX = 12;
constexpr uint32_t INSTANCES_MAX = 80000;
using Counts = std::array<uint32_t, 3>;
using DrawCount = std::function<void(WGPUCommandEncoder, PassTimer&, uint32_t)>;

struct Workload {
    const char* label;
    Counts counts;
    double units_per_count;
    DrawCount draw;
};

bool price(const GpuContext& gpu, const PriceRequest& request, const Workload& work,
           std::vector<Price>& out) {
    PassTimer timer;
    if (!timer.init(gpu.device, gpu.queue, BLURS_MAX * Blur::PASSES)) return false;
    std::array<DrawFrame, 3> draws;
    for (size_t i = 0; i < draws.size(); ++i)
        draws[i] = [&gpu, &work, count = work.counts[i]](PassTimer& t) {
            submit(gpu, [&](WGPUCommandEncoder enc) { work.draw(enc, t, count); });
        };
    std::vector<Measured> measured;
    if (!measure_in_turn(timer, draws, request.ns_per_tick, request.frames, measured)) return false;
    std::array<LoadPoint, 3> points;
    for (size_t i = 0; i < points.size(); ++i)
        points[i] = LoadPoint{work.counts[i] * work.units_per_count, measured[i].frame.percentile(50)};
    add_round(out, work.label, points);
    return true;
}

bool price_layers(const GpuContext& gpu, const PriceRequest& r, WGPUTextureFormat format,
                  const char* label, std::vector<Price>& out) {
    constexpr Counts COUNTS = {8, 20, 32};
    render::QuadRenderer quads;
    const Target target = make_target(gpu.device, r.width, r.height, format);
    if (!target || !quads.init(gpu.device, gpu.queue, format, COUNTS.back()) ||
        !add_layer_texture(quads, 0))
        return false;
    std::vector<render::Quad> layers;
    for (uint32_t i = 0; i < COUNTS.back(); ++i) layers.push_back(layer_quad(r.width, r.height, i));
    if (!quads.upload(layers, r.width, r.height)) return false;
    const double megapixels = static_cast<double>(r.width) * r.height / 1e6;
    return price(gpu, r, Workload{label, COUNTS, megapixels,
                 [&](WGPUCommandEncoder enc, PassTimer& t, uint32_t count) {
                     render_pass(enc, target.view.get(), t.stamp(), [&](WGPURenderPassEncoder pass) {
                         const render::QuadRun run{0, count, 0};
                         quads.draw(pass, {&run, 1});
                     });
                 }}, out);
}

bool price_instances(const GpuContext& gpu, const PriceRequest& r, std::vector<Price>& out) {
    constexpr WGPUTextureFormat FORMAT = WGPUTextureFormat_RGBA8Unorm;
    render::QuadRenderer quads;
    const Target target = make_target(gpu.device, r.width, r.height, FORMAT);
    if (!target || !quads.init(gpu.device, gpu.queue, FORMAT, INSTANCES_MAX) ||
        !add_layer_texture(quads, 0))
        return false;
    std::vector<render::Quad> dots(INSTANCES_MAX);
    for (uint32_t i = 0; i < INSTANCES_MAX; ++i) {
        dots[i].x = static_cast<float>(i * 3 % r.width);
        dots[i].y = static_cast<float>(i * 3 / r.width * 3 % r.height);
        dots[i].w = dots[i].h = dots[i].tw = dots[i].th = 2;
        dots[i].rgba = 0xffffff80u;
    }
    if (!quads.upload(dots, r.width, r.height)) return false;
    return price(gpu, r, Workload{"1000 instances, 2x2 px each", {20000, 50000, INSTANCES_MAX}, 1e-3,
                 [&](WGPUCommandEncoder enc, PassTimer& t, uint32_t count) {
                     render_pass(enc, target.view.get(), t.stamp(), [&](WGPURenderPassEncoder pass) {
                         const render::QuadRun run{0, count, 0};
                         quads.draw(pass, {&run, 1});
                     });
                 }}, out);
}

bool price_vertices(const GpuContext& gpu, const PriceRequest& r, std::vector<Price>& out) {
    constexpr WGPUTextureFormat FORMAT = WGPUTextureFormat_RGBA8Unorm;
    Mesh mesh;
    const Target target = make_target(gpu.device, r.width, r.height, FORMAT);
    if (!target || !mesh.init(gpu, FORMAT)) return false;
    return price(gpu, r, Workload{"100000 vertices, tiny triangles", {4, 10, 16},
                 Mesh::VERTICES / 1e5, [&](WGPUCommandEncoder enc, PassTimer& t, uint32_t count) {
                     render_pass(enc, target.view.get(), t.stamp(),
                                 [&](WGPURenderPassEncoder pass) { mesh.draw(pass, count); });
                 }}, out);
}

bool price_blur(const GpuContext& gpu, const PriceRequest& r, std::vector<Price>& out) {
    const uint32_t w = r.width / 2, h = r.height / 2;
    const Target source = make_target(gpu.device, r.width, r.height, WGPUTextureFormat_RGBA8Unorm);
    Blur blur;
    render::QuadRenderer quads;
    const render::Quad picture = layer_quad(r.width, r.height, 0);
    if (!source || !quads.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 1) ||
        !add_layer_texture(quads, 0) || !quads.upload({&picture, 1}, r.width, r.height))
        return false;
    submit(gpu, [&](WGPUCommandEncoder enc) {
        render_pass(enc, source.view.get(), nullptr, [&](WGPURenderPassEncoder pass) {
            const render::QuadRun run{0, 1, 0};
            quads.draw(pass, {&run, 1});
        });
    });
    if (!blur.init(gpu, source.view.get(), w, h)) return false;
    return price(gpu, r, Workload{"1 megapixel of a blur, both passes", {4, 8, BLURS_MAX},
                 static_cast<double>(w) * h / 1e6,
                 [&](WGPUCommandEncoder enc, PassTimer& t, uint32_t count) {
                     for (uint32_t i = 0; i < count; ++i) blur.draw(enc, t);
                 }}, out);
}

bool price_round(const GpuContext& gpu, const PriceRequest& request, std::vector<Price>& out) {
    return price_layers(gpu, request, WGPUTextureFormat_RGBA8Unorm,
                        "1 megapixel of a layer, rgba8", out) &&
           price_layers(gpu, request, WGPUTextureFormat_RGBA16Float,
                        "1 megapixel of a layer, rgba16f", out) &&
           price_instances(gpu, request, out) && price_vertices(gpu, request, out) &&
           price_blur(gpu, request, out);
}

} // namespace

void add_round(std::vector<Price>& prices, const std::string& label,
               const std::array<LoadPoint, 3>& points) {
    auto it = std::find_if(prices.begin(), prices.end(),
                           [&label](const Price& p) { return p.label == label; });
    if (it == prices.end()) it = prices.insert(it, Price{label, {}, 0, 0});
    const auto ms = price_per_unit(points[0], points[2]);
    if (ms) it->rounds.add(*ms);
    else ++it->flat_rounds;
    it->fit_error = std::max(it->fit_error, fit_error(points));
}

bool measure_prices(const GpuContext& gpu, const PriceRequest& request, std::vector<Price>& out) {
    bool ok = true;
    for (uint32_t i = 0; ok && i < request.rounds; ++i) ok = price_round(gpu, request, out);
    return ok && request.rounds > 0;
}

} // namespace renderload
