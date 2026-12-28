#include "field_golden_frame.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "field_golden.hpp"
#include "field_golden_stage.hpp"
#include "field_make.hpp"
#include "golden_target.hpp"

namespace field_golden {
namespace {

constexpr uint32_t GRAIN_W = 512, GRAIN_H = 16, BLOCK = 8;
constexpr uint32_t DARK = 0x404040ff, LIGHT = 0x484848ff;
constexpr uint32_t ORDER = 64;

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("field-golden: FAIL: %s\n", what);
    return ok;
}

double gradient_at(uint32_t x) {
    const double from = decoded((DARK >> 24) / 255.0), to = decoded((LIGHT >> 24) / 255.0);
    return encoded(from + (to - from) * (x + 0.5) / GRAIN_W) * 255;
}

struct Drift {
    double drawn = 0;
    double rounded = 0;
};

Drift block_drift(const std::vector<uint8_t>& px) {
    Drift worst;
    for (uint32_t left = 0; left < GRAIN_W; left += BLOCK) {
        double exact = 0, drawn = 0, rounded = 0;
        for (uint32_t x = left; x < left + BLOCK; ++x) {
            exact += gradient_at(x) / BLOCK;
            rounded += std::round(gradient_at(x)) / BLOCK;
            for (uint32_t y = 0; y < BLOCK; ++y)
                drawn += px[(std::size_t{y} * GRAIN_W + x) * 4] / double{BLOCK * BLOCK};
        }
        worst.drawn = std::max(worst.drawn, std::abs(drawn - exact));
        worst.rounded = std::max(worst.rounded, std::abs(rounded - exact));
    }
    return worst;
}

bool is(const std::vector<uint8_t>& px, uint32_t x, uint32_t y, uint32_t rgba) {
    const uint8_t* p = &px[(std::size_t{y} * ORDER + x) * 4];
    return (uint32_t{p[0]} << 24 | uint32_t{p[1]} << 16 | uint32_t{p[2]} << 8 | uint32_t{p[3]}) == rgba;
}

} // namespace

int check_grain(GpuContext& gpu) {
    Stage s(1);
    const float half_w = GRAIN_W / 2.0f, half_h = GRAIN_H / 2.0f;
    const render::ShapeStyle style{.fill = render::paint_gradient({-half_w, 0}, DARK, {half_w, 0}, LIGHT)};
    if (!expect(s.init(gpu) &&
                    s.fields.push(s.draws, 0, render::field_rect({}, half_w, half_h), {{half_w, half_h}}, style) &&
                    s.close(GRAIN_W, GRAIN_H),
                "gradient strip is ready"))
        return 1;
    const std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { s.draw(pass); }, GRAIN_W, GRAIN_H, CLEAR);
    const Drift d = block_drift(px);
    std::printf("field-golden: grain: block mean off by %.3f LSB, control without grain %.3f\n", d.drawn, d.rounded);
    const bool ok = expect(d.drawn < 0.1, "a slow gradient keeps its mean");
    return expect(d.rounded > 0.3, "the check sees banding without the grain") && ok ? 0 : 1;
}

int check_order(GpuContext& gpu) {
    constexpr uint32_t RED = 0xff0000ff, GREEN = 0x00ff00ff, BLUE = 0x0000ffff, YELLOW = 0xffff00ff;
    Stage s(8);
    if (!expect(s.init(gpu), "order stage")) return 1;
    const auto box = [&](int16_t layer, float x, uint32_t rgba) {
        return s.fields.push(s.draws, layer, render::field_rect({}, 8, 24), {{x, 32}},
                             {.fill = render::paint_solid(rgba)});
    };
    const render::Quad green{.x = 16, .y = 16, .w = 16, .h = 32, .tw = 1, .th = 1, .rgba = GREEN};
    bool taken = box(2, 36, BLUE) && box(0, 18, RED);
    taken = s.draws.push(render::DrawKind::Quads, 1, {0, 1, 0}) && taken;
    taken = box(1, 30, YELLOW) && taken;
    bool ok = expect(taken && s.quads.upload({&green, 1}, ORDER, ORDER) && s.close(ORDER, ORDER),
                     "order scene is ready");
    uint32_t drawn = 0;
    const std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { drawn = s.draw(pass); }, ORDER, ORDER, CLEAR);
    ok = expect(drawn == 3 && s.draws.breaks(render::DrawBreak::Kind) == 2, "two breaks, both by kind") && ok;
    ok = expect(is(px, 12, 32, RED), "the lowest layer shows where nothing covers it") && ok;
    ok = expect(is(px, 18, 32, GREEN), "a sprite covers the lower layer") && ok;
    ok = expect(is(px, 25, 32, YELLOW), "a later shape of the same layer covers the sprite") && ok;
    ok = expect(is(px, 32, 32, BLUE), "the top layer wins over a later submission") && ok;
    return ok ? 0 : 1;
}

int check_missing(GpuContext& gpu) {
    constexpr uint32_t RED = 0xff0000ff, GREEN = 0x00ff00ff, LINE = 0xffffffff;
    constexpr uint32_t BACK = uint32_t{CLEAR[0]} << 24 | uint32_t{CLEAR[1]} << 16 | uint32_t{CLEAR[2]} << 8 | 255u;
    Stage s(4);
    if (!expect(s.init(gpu), "missing texture stage")) return 1;
    const auto box = [&](float x, const render::ShapePaint& fill) {
        return s.fields.push(s.draws, 0, render::field_rect({}, 8, 24), {{x, 32}},
                             {.fill = fill, .stroke = 2, .stroke_rgba = LINE});
    };
    const bool taken = box(12, render::paint_solid(RED)) &&
                       box(32, render::paint_texture(7, -8, -24, 16, 48, 0, 0, 1, 1)) &&
                       box(52, render::paint_solid(GREEN));
    bool ok = expect(taken && s.close(ORDER, ORDER) && s.built == 1, "missing texture scene is one run");
    ok = expect(s.renderer.untextured() == 1, "a shape without its texture is counted") && ok;
    const std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { s.draw(pass); }, ORDER, ORDER, CLEAR);
    ok = expect(is(px, 12, 32, RED) && is(px, 52, 32, GREEN), "its neighbours of the run are drawn") && ok;
    ok = expect(is(px, 32, 32, BACK) && is(px, 25, 32, LINE), "and it keeps only the outline") && ok;
    return ok ? 0 : 1;
}

} // namespace field_golden
