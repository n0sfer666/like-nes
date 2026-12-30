#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "draw_runs.hpp"
#include "field_golden.hpp"
#include "field_golden_frame.hpp"
#include "golden_target.hpp"
#include "gpu.hpp"
#include "platform_args.hpp"

namespace {

using namespace field_golden;

constexpr int TOLERANCE = 2;

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("field-golden: FAIL: %s\n", what);
    ++fails;
}

struct Difference {
    uint32_t pixels = 0;
    int worst = 0;
    uint32_t worst_at = 0;
};

Difference compare(const std::vector<uint8_t>& px, const Reference& ref, const std::vector<uint8_t>& certain) {
    Difference out;
    if (px.size() != ref.px.size()) return {W * H, 255, 0};
    for (std::size_t i = 0; i < certain.size(); ++i) {
        if (certain[i] == 0) continue;
        int worst = 0;
        for (std::size_t c = i * 4; c < i * 4 + 4; ++c) worst = std::max(worst, std::abs(int{px[c]} - int{ref.px[c]}));
        if (worst > TOLERANCE) ++out.pixels;
        if (worst > out.worst) out = {out.pixels, worst, static_cast<uint32_t>(i)};
    }
    return out;
}

std::vector<uint8_t> frame(GpuContext& gpu, const std::vector<Shape>& shapes, WGPUTextureFormat format) {
    render::QuadRenderer quads;
    render::FieldRenderer renderer;
    const std::vector<uint8_t> image = texels();
    if (!quads.init(gpu.device, gpu.queue, format, 1) || !quads.add_texture(image.data(), TEX, TEX) ||
        !renderer.init(gpu.device, gpu.queue, format, 64, 128))
        return {};
    std::vector<render::DrawItem> items(64);
    std::vector<uint64_t> keys(64);
    std::vector<render::FieldCell> cells(128);
    std::vector<render::ShapeInstance> instances(64);
    render::DrawList draws(items, keys);
    render::FieldList list(cells, instances);
    for (const Shape& s : shapes) {
        std::vector<render::Field> fields;
        for (const Part& p : s.parts) fields.push_back(p.field);
        check(list.push(draws, 0, fields, s.place, s.style), "every shape of the sheet is taken");
    }
    render::DrawRun runs[4];
    const uint32_t count = draws.build(runs);
    check(count == 1 && draws.dropped() == 0, "one texture and solid paints share one run");
    check(renderer.upload(list, draws, quads, W, H), "shapes uploaded");
    uint32_t drawn = 0;
    const std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { drawn = render::draw_runs(pass, quads, renderer, render::MeshRenderer{}, {runs, count}); },
        W, H, CLEAR, format);
    check(drawn == 1, "the sheet is one draw call");
    return px;
}

void target(GpuContext& gpu, const std::vector<Shape>& shapes, const std::vector<Distances>& distances,
            const std::vector<Distances>& mirrored, bool srgb) {
    const char* name = srgb ? "srgb" : "unorm";
    const std::vector<uint8_t> px =
        frame(gpu, shapes, srgb ? WGPUTextureFormat_RGBA8UnormSrgb : WGPUTextureFormat_RGBA8Unorm);
    const Reference right = reference(shapes, distances, Rule::Right, srgb);
    const Difference d = compare(px, right, right.certain);
    const auto unsure = static_cast<uint32_t>(std::count(right.certain.begin(), right.certain.end(), uint8_t{0}));
    std::printf("field-golden: %s: %u mismatched, worst %d at %u,%u (shape %u), %u left out\n", name, d.pixels,
                d.worst, d.worst_at % W, d.worst_at / W, d.worst_at / W / CELL * 6 + d.worst_at % W / CELL, unsure);
    check(d.pixels == 0, "GPU frame equals the CPU reference");
    check(unsure < 40, "the reference decides nearly every pixel");
    const struct {
        Rule rule;
        const char* name;
    } broken[] = {{Rule::CenteredStroke, "centered stroke"}, {Rule::NoMerge, "no merge"},
                  {Rule::EncodedGradient, "gradient in sRGB"}, {Rule::NoThinFade, "thin shape keeps opacity"},
                  {Rule::HardEdge, "hard edge"}, {Rule::NoStrokeFade, "thin stroke keeps opacity"},
                  {Rule::MirroredTurn, "opposite turn"}, {Rule::LayeredUnion, "union drawn field by field"},
                  {Rule::UnscaledStroke, "stroke ignores scale"}};
    for (const auto& b : broken) {
        const Reference wrong =
            reference(shapes, b.rule == Rule::MirroredTurn ? mirrored : distances, b.rule, srgb);
        const uint32_t n = compare(px, wrong, right.certain).pixels;
        std::printf("field-golden: %s: control: %s %u\n", name, b.name, n);
        check(n > 30, "a broken reference diverges");
    }
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    GpuContext gpu;
    if (!gpu.init(nullptr)) {
        std::printf("field-golden: FAIL: no GPU adapter\n");
        return 1;
    }
    const std::vector<Shape> shapes = scene();
    check(shapes.size() == 30, "the sheet is full");
    const std::vector<Distances> distances = measure(shapes);
    const std::vector<Distances> mirrored = measure(shapes, true);
    target(gpu, shapes, distances, mirrored, false);
    target(gpu, shapes, distances, mirrored, true);
    fails += check_grain(gpu) + check_order(gpu) + check_missing(gpu) + check_long(gpu) + check_load(gpu);
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("field-golden: PASS\n");
    return 0;
}
