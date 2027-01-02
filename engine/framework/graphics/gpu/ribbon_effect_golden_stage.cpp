#include <cstdio>

#include "golden_target.hpp"
#include "material_source.hpp"
#include "ribbon_effect_golden.hpp"
#include "shape_effect_golden.hpp"

namespace ribbon_effect_golden {

const char* const EFFECTS = R"(
fn fs_keep(s: Sprite) -> vec4f { return sprite_color(s); }
fn fs_dye(s: Sprite) -> vec4f {
    let a = sprite_color(s).a;
    return vec4f(to_linear(s.p0.rgb) * a, a);
}
fn fs_plain(s: Sprite) -> vec4f { return sprite_color(s); }
fn fs_way(s: Sprite) -> vec4f { return vec4f(s.path.x / s.p0.x, 0.5 + s.path.y / s.p0.y, 0.0, 1.0); }
fn fs_box(s: Sprite) -> vec4f { return vec4f((s.texel - s.cell.xy) / s.cell.zw, 0.0, 1.0); }
fn fs_beside(s: Sprite) -> vec4f { return sprite_at(s, s.p0.xy); }
)";

bool Stage::init(const GpuContext& gpu, render::RibbonBuild build, const render::PassFormat& format) {
    const char* const text = "material | keep | fs_keep | alpha | shapes\n\n"
                             "material | dye | fs_dye | alpha | shapes\nparam | tint | color | raw | 1, 0, 0, 1\n\n"
                             "material | glow | fs_dye | additive | shapes\nparam | tint | color | raw | 1, 0, 0, 1\n\n"
                             "material | way | fs_way | alpha | shapes\nparam | length | scalar | pixels | 1\n"
                             "param | width | scalar | pixels | 1\n\n"
                             "material | box | fs_box | alpha | shapes\n\n"
                             "material | beside | fs_beside | alpha | shapes\nparam | along | scalar | pixels | 1\n"
                             "param | across | scalar | pixels | 1\n\n"
                             "material | gone | fs_gone | alpha | shapes\n\n"
                             "material | plain | fs_plain | alpha\n";
    shape_effect_golden::Library library;
    const std::vector<uint8_t> image = field_golden::texels();
    return shape_effect_golden::bake_text(text, library) && quads.init(gpu.device, gpu.queue, format, 1, build) &&
           quads.add_texture(image.data(), field_golden::TEX, field_golden::TEX) &&
           renderer.init(gpu.device, gpu.queue, format, static_cast<uint32_t>(shapes.size()),
                         static_cast<uint32_t>(points.size()), build) &&
           quads.add_materials({&library.table, EFFECTS, {}}, set);
}

render::ShapeMaterial Stage::use(const char* name) const {
    const uint32_t found = set.find(name).value_or(render::NO_MATERIAL);
    return {found, set.defaults(found)};
}

bool Stage::push(const Ribbon& ribbon, int16_t layer, const render::ShapeMaterial& material) {
    render::RibbonStyle style = ribbon.style;
    style.profile = ribbon.stops;
    return list.push(draws, layer, ribbon.path, ribbon.place, style, material);
}

void Stage::clear() {
    draws.clear();
    list.clear();
}

bool Stage::close(Size size) {
    built = draws.build(runs);
    return renderer.upload(list, draws, quads, size.w, size.h);
}

uint32_t Stage::draw(WGPURenderPassEncoder pass) const {
    return render::draw_runs(pass, {quads, fields, meshes, std::span(runs).first(built), &renderer});
}

std::vector<uint8_t> picture(GpuContext& gpu, const Stage& stage, Size size,
                             const render::PassFormat& format) {
    return golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { stage.draw(pass); }, size.w, size.h, field_golden::CLEAR, format);
}

const char* name_of(render::RibbonBuild build) { return build == render::RibbonBuild::Cpu ? " on cpu" : ""; }

} // namespace ribbon_effect_golden
