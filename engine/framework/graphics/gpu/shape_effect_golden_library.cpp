#include <array>
#include <cstdio>

#include "hash.hpp"
#include "material_bake.hpp"
#include "material_source.hpp"
#include "shape_effect_golden.hpp"

namespace shape_effect_golden {

const char* const EFFECTS = R"(
fn fs_keep(s: Sprite) -> vec4f { return sprite_color(s); }
fn fs_dye(s: Sprite) -> vec4f {
    let a = sprite_color(s).a;
    return vec4f(to_linear(s.p0.rgb) * a, a);
}
fn fs_slide(s: Sprite) -> vec4f { return sprite_at(s, s.p0.xy); }
fn fs_flat(s: Sprite) -> vec4f { return sprite_color(s); }
fn fs_aux(s: Sprite) -> vec4f { return aux_at(s); }
fn fs_loud(s: Sprite) -> vec4f { return vec4f(4.0, -1.0, 0.25, 3.0); }
fn fs_meek(s: Sprite) -> vec4f { return vec4f(1.0, 0.0, 0.25, 1.0); }
fn fs_box(s: Sprite) -> vec4f { return vec4f((s.texel - s.cell.xy) / s.cell.zw, 0.0, 1.0); }
)";

bool bake_text(const char* text, Library& out) {
    mat::BakeError error;
    if (!mat::bake_materials(text, out.bytes, error)) {
        std::printf("shape-effect-golden: line %d: %s\n", error.line, error.message.c_str());
        return false;
    }
    return out.table.load(out.bytes.data(), out.bytes.size()) == mat::LoadResult::Ok;
}

bool bake_library(Library& out) {
    const char* const text = "material | keep | fs_keep | alpha | shapes\n\n"
                             "material | dye | fs_dye | alpha | shapes\nparam | tint | color | raw | 1, 1, 1, 1\n\n"
                             "instance | dye_red | dye\nset | tint | 1, 0, 0, 1\n\n"
                             "material | slide | fs_slide | alpha | shapes\nparam | dx | scalar | pixels | 0\n"
                             "param | dy | scalar | pixels | 0\n\n"
                             "material | box | fs_box | alpha | shapes\n\n"
                             "material | gone | fs_gone | alpha | shapes\n\n"
                             "material | flat | fs_flat | alpha\n\n"
                             "material | glow | fs_dye | additive | shapes\nparam | tint | color | raw | 0, 0, 0, 1\n\n"
                             "material | loud | fs_loud | alpha | shapes\n\n"
                             "material | meek | fs_meek | alpha | shapes\n\n"
                             "material | tiled | fs_aux | alpha | shapes\ntex | tile | tile | 1 | data\n\n"
                             "material | seam | fs_aux | alpha | shapes\ntex | seam | seam | 1 | data\n";
    return bake_text(text, out);
}

bool open(mesh_golden::Stage& stage, const GpuContext& gpu, const mesh_golden::Baked& baked, render::MaterialSet& set,
          const render::PassFormat& format, float least_middle) {
    Library library;
    std::array<uint8_t, SEAM_W * 4> seam;
    seam.fill(255);
    for (std::size_t i = 4; i < seam.size(); i += 4) seam[i] = seam[i + 2] = 0;
    const render::MaterialTexture textures[] = {{asset::fnv1a("tile", 4), TILE, TILE_W, TILE_H, true},
                                                {asset::fnv1a("seam", 4), seam.data(), SEAM_W, 1, true}};
    return bake_library(library) && stage.init(gpu, baked, format, least_middle) &&
           stage.quads.add_materials({&library.table, EFFECTS, textures}, set);
}

render::ShapeMaterial use(const render::MaterialSet& set, const char* name) {
    const uint32_t found = set.find(name).value_or(render::NO_MATERIAL);
    return {found, set.defaults(found)};
}

} // namespace shape_effect_golden
