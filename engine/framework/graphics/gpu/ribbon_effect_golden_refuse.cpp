#include <cstdlib>
#include <limits>
#include <string>

#include "field_make.hpp"
#include "material_cache.hpp"
#include "ribbon_effect_golden.hpp"

namespace ribbon_effect_golden {
namespace {

constexpr Size FRAME{48, 24};
constexpr uint32_t CLEAR = 0x283c5a, WHITE = 0xffffff;

bool line(Stage& s, const render::ShapeMaterial& material, uint32_t rgba = 0xffffffff) {
    s.clear();
    const Ribbon r{"a line", {{-20, 0}, {20, 0}}, {{24, 12}}, {.fill = render::paint_solid(rgba), .width = 10}, {}};
    return s.push(r, 0, material) && s.close(FRAME);
}

bool is(const std::vector<uint8_t>& px, uint32_t rgb) {
    const std::size_t at = (std::size_t{12} * FRAME.w + 24) * 4;
    if (px.size() < at + 4) return false;
    for (std::size_t c = 0; c < 3; ++c)
        if (std::abs(int{px[at + c]} - static_cast<int>(rgb >> (16 - c * 8) & 0xffu)) > 1) return false;
    return true;
}

} // namespace

int check_refusals(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(2, 8);
    if (!expect(s.init(gpu, build), "the stage of refusals is ready")) return 1;
    bool ok = expect(line(s, s.use("plain")) && s.renderer.unshaded() == 1, "an unmarked material is taken and counted");
    ok = expect(is(picture(gpu, s, FRAME), CLEAR), "and it draws nothing") && ok;
    ok = expect(line(s, {}) && s.renderer.unshaded() == 0 && is(picture(gpu, s, FRAME), WHITE),
                "the next frame counts anew") && ok;
    render::ShapeMaterial broken = s.use("dye");
    broken.params.value[1] = std::numeric_limits<float>::quiet_NaN();
    const uint32_t before = s.list.rejected();
    ok = expect(!line(s, broken) && s.list.rejected() == before + 1 && s.list.shapes().empty(),
                "a parameter that is not a number is refused") && ok;
    ok = expect(line(s, s.use("dye")) && is(picture(gpu, s, FRAME), 0xff0000), "an effect blends over the picture") && ok;
    ok = expect(line(s, s.use("glow")) && is(picture(gpu, s, FRAME), 0xff3c5a), "an additive effect adds to it") && ok;
    ok = expect(line(s, s.use("gone")) && s.renderer.unshaded() == 0 && is(picture(gpu, s, FRAME), 0xff00ff),
                "a missing effect is seen on a ribbon") && ok;
    return ok ? 0 : 1;
}

int check_untold(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(2, 8);
    const auto other = build == render::RibbonBuild::Cpu ? render::RibbonBuild::Auto : render::RibbonBuild::Cpu;
    if (!expect(s.init(gpu, build) && s.renderer.init(gpu.device, gpu.queue, WGPUTextureFormat_RGBA8Unorm, 2, 8, other),
                "the ribbons are built another way than the effects"))
        return 1;
    bool ok = expect(line(s, s.use("dye")) && s.renderer.unshaded() == 1, "an effect built for the other way is counted");
    ok = expect(is(picture(gpu, s, FRAME), CLEAR), "and draws nothing") && ok;
    return expect(line(s, {}) && is(picture(gpu, s, FRAME), WHITE), "a ribbon without an effect is drawn") && ok ? 0 : 1;
}

int check_reload(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(2, 8);
    if (!expect(s.init(gpu, build), "the stage of the reload is ready")) return 1;
    const render::ShapeMaterial keep = s.use("keep");
    mat::Cache* cache = s.quads.material_cache(keep.material);
    if (!expect(cache != nullptr && line(s, keep), "a cache to reload")) return 1;
    std::string changed = std::string(EFFECTS) + "fn fs_gone(s: Sprite) -> vec4f { return vec4f(0.0); }\n";
    const std::string from = "{ return sprite_color(s); }";
    changed.replace(changed.find(from), from.size(), "{ return vec4f(0.0, 0.0, 1.0, 1.0); }");
    mat::ShaderDiag diag;
    bool ok = expect(!cache->reload((changed + "fn ribbon_way() {}\n").c_str(), "game.wgsl", diag) &&
                         diag.message.find("ribbon_way") != std::string::npos,
                     "a library that breaks ribbons alone is refused and the culprit is named");
    ok = expect(is(picture(gpu, s, FRAME), WHITE), "and the ribbon keeps the former effect") && ok;
    ok = expect(cache->reload(changed.c_str(), "game.wgsl", diag), "a sound library is taken") && ok;
    return expect(is(picture(gpu, s, FRAME), 0x0000ff), "and the ribbon draws with it") && ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
