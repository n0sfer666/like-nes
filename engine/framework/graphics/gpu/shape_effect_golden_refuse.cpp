#include <cstdio>
#include <cstdlib>
#include <string>

#include "field_make.hpp"
#include "material_cache.hpp"
#include "shape_effect_golden.hpp"

namespace shape_effect_golden {
namespace {

using mesh_golden::Stage;

constexpr uint32_t SIDE = 96;

bool push(Stage& s, uint32_t mesh, const render::ShapeMaterial& m) {
    s.clear();
    return s.meshes.push(s.draws, 0, mesh, {{24, 24}}, render::paint_solid(0xffffffff), true, m) &&
           s.fields.push(s.draws, 0, render::field_rect({}, 16, 10), {{72, 24}}, {.fill = render::paint_solid(0xffffffff)},
                         m) &&
           s.close(SIDE, SIDE);
}

bool is(const std::vector<uint8_t>& px, uint32_t x, uint32_t rgb) {
    const std::size_t at = (std::size_t{24} * SIDE + x) * 4;
    if (px.size() < at + 4) return false;
    for (std::size_t c = 0; c < 3; ++c)
        if (std::abs(int{px[at + c]} - static_cast<int>(rgb >> (16 - c * 8) & 0xffu)) > 1) return false;
    return true;
}

bool both(const std::vector<uint8_t>& px, uint32_t rgb) { return is(px, 24, rgb) && is(px, 72, rgb); }

constexpr uint32_t CLEAR = 0x283c5a;

} // namespace

int check_unmarked(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Stage s(8);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of refusals is ready")) return 1;
    const render::ShapeMaterial flat = use(set, "flat");
    bool ok = expect(flat.material != render::NO_MATERIAL && !set.shapes(flat.material) &&
                         set.shapes(use(set, "dye_red").material),
                     "the mark is read from the table and an instance inherits it");
    ok = expect(push(s, baked.table.index_of("box"), flat), "an unmarked material is taken") && ok;
    ok = expect(s.renderer.unshaded() == 1 && s.field_renderer.unshaded() == 1, "and counted as having no pipeline") && ok;
    ok = expect(both(picture(gpu, s, SIDE, SIDE), CLEAR), "and it draws nothing") && ok;
    ok = expect(push(s, baked.table.index_of("box"), use(set, "dye_red")) && s.renderer.unshaded() == 0 &&
                    both(picture(gpu, s, SIDE, SIDE), 0xff0000),
                "an instance draws with its own parameters") && ok;
    std::vector<render::DrawItem> items(4);
    std::vector<uint64_t> keys(4);
    std::vector<render::MeshInstance> instances(4);
    render::DrawList draws(items, keys);
    render::MeshList bare(instances);
    ok = expect(!bare.push(draws, 0, 0, {{24, 24}}, render::paint_solid(0xffffffff), true, flat) && bare.dropped() == 1,
                "a list with no room for parameters refuses a material") && ok;
    ok = expect(!s.fields.push(s.draws, 0, render::field_circle({}, 4), {{24, 24}},
                               {.fill = render::paint_none(), .stroke = 1}, flat) && s.fields.rejected() == 1,
                "a field with nothing to fill refuses a material") && ok;
    return ok ? 0 : 1;
}

int check_fallback(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Stage s(8);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of the fallback is ready")) return 1;
    const render::ShapeMaterial gone = use(set, "gone");
    const mat::Cache* cache = s.quads.material_cache(gone.material);
    bool ok = expect(cache != nullptr && cache->fallbacks() == 4,
                     "a missing effect falls back for quads, meshes, fields and ribbons");
    ok = expect(push(s, baked.table.index_of("box"), gone) && both(picture(gpu, s, SIDE, SIDE), 0xff00ff),
                "and is seen on shapes") && ok;
    ok = expect(push(s, baked.table.index_of("box"), use(set, "keep")) && both(picture(gpu, s, SIDE, SIDE), 0xffffff),
                "the neighbours of a missing effect still work") && ok;
    return ok ? 0 : 1;
}

int check_reload(GpuContext& gpu, const mesh_golden::Baked& baked) {
    Stage s(8);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of the reload is ready")) return 1;
    const render::ShapeMaterial keep = use(set, "keep");
    mat::Cache* cache = s.quads.material_cache(keep.material);
    if (!expect(cache != nullptr && push(s, baked.table.index_of("box"), keep), "a cache to reload")) return 1;
    std::string changed = std::string(EFFECTS) + "fn fs_gone(s: Sprite) -> vec4f { return vec4f(0.0); }\n";
    const std::string from = "{ return sprite_color(s); }";
    changed.replace(changed.find(from), from.size(), "{ return vec4f(0.0, 0.0, sprite_color(s).a, sprite_color(s).a); }");
    mat::ShaderDiag diag;
    const bool taken = cache->reload((changed + "fn mesh_place() {}\n").c_str(), "game.wgsl", diag);
    bool ok = expect(!taken && diag.message.find("mesh_place") != std::string::npos,
                     "a library that breaks shapes alone is refused and the culprit is named");
    ok = expect(both(picture(gpu, s, SIDE, SIDE), 0xffffff), "and the shapes keep the former effect") && ok;
    ok = expect(cache->reload(changed.c_str(), "game.wgsl", diag), "a sound library is taken") && ok;
    ok = expect(both(picture(gpu, s, SIDE, SIDE), 0x0000ff), "and the shapes draw with it") && ok;
    return ok ? 0 : 1;
}

} // namespace shape_effect_golden
