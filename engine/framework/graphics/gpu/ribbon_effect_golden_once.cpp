#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "field_make.hpp"
#include "golden_target.hpp"
#include "material_cache.hpp"
#include "ribbon_effect_golden.hpp"

namespace ribbon_effect_golden {
namespace {

constexpr Size FRAME{128, 64};
constexpr uint32_t EACH = 2;
const render::PassFormat STENCIL{WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth24PlusStencil8};

Ribbon knot(uint32_t i, bool once) {
    Ribbon r;
    r.path = {{-22, -14}, {18, 12}, {20, -10}, {-20, 14}};
    r.place.at = {32.3f + 52 * static_cast<float>(i), 31.8f};
    r.style = {.fill = render::paint_solid(0xff000080), .width = 9, .join = render::RibbonJoin::Round, .once = once};
    if (i == 1) r.stops = {{0, 1, 0xffffff00}, {0.5f, 1, 0xffffff00}, {0.6f, 1, 0xffffffff}};
    return r;
}

uint32_t apart(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.empty() || a.size() != b.size()) return FRAME.w * FRAME.h;
    uint32_t n = 0;
    for (std::size_t at = 0; at < a.size(); at += 4) {
        int most = 0;
        for (std::size_t c = at; c < at + 4; ++c) most = std::max(most, std::abs(int{a[c]} - int{b[c]}));
        n += most > 1 ? 1u : 0u;
    }
    return n;
}

} // namespace

int check_once(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(EACH, 16), flat(EACH, 16);
    if (!expect(s.init(gpu, build, STENCIL) && flat.init(gpu, build), "the stages with a stencil and without are ready")) return 1;
    bool ok = true;
    uint32_t drawn = 0;
    const auto shoot = [&](const render::ShapeMaterial& material, bool once) {
        s.clear();
        for (uint32_t i = 0; i < EACH; ++i) ok = expect(s.push(knot(i, once), 0, material), "a knot is taken") && ok;
        ok = expect(s.close(FRAME) && s.renderer.unshaded() == 0 && s.renderer.unstenciled() == 0, "the knots are uploaded") && ok;
        return golden_target::render(
            gpu, [&](WGPURenderPassEncoder pass) { drawn = s.draw(pass); }, FRAME.w, FRAME.h, field_golden::CLEAR, STENCIL);
    };
    const std::vector<uint8_t> plain = shoot({}, true);
    const uint32_t kept = apart(shoot(s.use("keep"), true), plain), calls = drawn;
    const uint32_t dyed = apart(shoot(s.use("dye"), true), plain), layers = apart(shoot(s.use("keep"), false), plain);
    const mat::Cache *more = s.quads.material_cache(s.use("keep").material), *less = flat.quads.material_cache(flat.use("keep").material);
    const uint32_t added = more && less ? more->pipelines_created() - less->pipelines_created() : 0;
    std::printf("ribbon-effect-golden: once%s: %u mismatched, %u dyed, %u pipelines more; control: layers %u\n",
                name_of(build), kept, dyed, added, layers);
    ok = expect(kept == 0 && dyed == 0, "an effect covers a ribbon once, as the plain paint does") && ok;
    ok = expect(layers > 30 && layers < FRAME.w * FRAME.h / 8, "the knots cross themselves and leave the rest as it was") && ok;
    ok = expect(calls == EACH * 2 + 1, "a ribbon with an effect is two draws and a run is cleaned by one") && ok;
    return expect(added == 6, "a stencil adds one pipeline per effect") && ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
