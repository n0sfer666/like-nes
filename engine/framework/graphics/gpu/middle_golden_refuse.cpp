#include <cmath>
#include <limits>
#include <string>

#include "field_make.hpp"
#include "golden_target.hpp"
#include "material_cache.hpp"
#include "middle_golden.hpp"
#include "shape_effect_golden.hpp"

namespace middle_golden {

int check_refusals(GpuContext& gpu, const mesh_golden::Baked& baked) {
    constexpr WGPUTextureFormat COLOR = WGPUTextureFormat_RGBA8Unorm;
    constexpr float NAN_AREA = std::numeric_limits<float>::quiet_NaN(), INFINITE_AREA = std::numeric_limits<float>::infinity();
    const render::PassFormat deep(COLOR, WGPUTextureFormat_Depth24Plus), coarse(COLOR, WGPUTextureFormat_Depth16Unorm);
    render::MeshRenderer m;
    const auto starts = [&](const render::PassFormat& target, uint32_t room, float least) {
        return m.init(gpu.device, gpu.queue, target, room, least);
    };
    bool ok = expect(!starts(COLOR, 8, 1), "an area without a depth format is refused");
    ok = expect(!starts(deep, 8, -1) && !starts(deep, 8, NAN_AREA) && !starts(deep, 8, INFINITE_AREA),
                "a wrong area is refused") && ok;
    ok = expect(!starts({COLOR, WGPUTextureFormat_Stencil8}, 8, 0), "a format without depth is refused") && ok;
    ok = expect(!starts(coarse, 9000, 0) && starts(coarse, 8000, 0) && starts(deep, 9000, 0),
                "more meshes than the depth can tell apart are refused") && ok;
    ok = expect(starts(COLOR, 9000, 0) && m.pipelines_created() == 1, "without a depth there is no second pipeline") &&
         ok;
    const std::unique_ptr<Scene> scene = open(gpu, baked, deep);
    if (!expect(scene && fill(*scene, baked, 1) && scene->stage.renderer.middles() > 0, "middles are found"))
        return 1;
    ok = expect(framework::graphics::load_shapes(scene->stage.renderer, baked.table) &&
                    scene->stage.renderer.middles() == 0,
                "new meshes drop the middles of the old frame") && ok;
    scene->stage.renderer.shutdown();
    ok = expect(scene->stage.renderer.middles() == 0, "a stopped renderer has no middles") && ok;
    return ok ? 0 : 1;
}

int check_reload(GpuContext& gpu, const mesh_golden::Baked& baked) {
    constexpr WGPUTextureFormat COLOR = WGPUTextureFormat_RGBA8Unorm;
    const render::PassFormat deep(COLOR, WGPUTextureFormat_Depth24Plus);
    const std::unique_ptr<Scene> plain = open(gpu, baked, COLOR), all = open(gpu, baked, deep),
                                 none = open(gpu, baked, deep, ENDLESS);
    if (!expect(plain && all && none && fill(*plain, baked, 1) && fill(*all, baked, 1) && fill(*none, baked, 1),
                "the stages of the reload are ready"))
        return 1;
    const Frame before = shoot(gpu, *all, deep);
    std::string changed = std::string(shape_effect_golden::EFFECTS) +
                          "fn fs_gone(s: Sprite) -> vec4f { return vec4f(0.0); }\n";
    for (std::size_t at = 0; (at = changed.find("{ return sprite_color(s); }", at)) != std::string::npos; ++at)
        changed.replace(at, 27, "{ return vec4f(0.0, 0.0, sprite_color(s).a, sprite_color(s).a); }");
    bool ok = true;
    for (Scene* s : {plain.get(), all.get(), none.get()}) {
        mat::Cache* cache = s->stage.quads.material_cache(shape_effect_golden::use(s->set, "keep").material);
        mat::ShaderDiag diag;
        ok = expect(cache != nullptr && cache->reload(changed.c_str(), "game.wgsl", diag),
                    "a changed library is taken") && ok;
    }
    const Frame after = shoot(gpu, *all, deep);
    ok = expect(golden_target::mismatched(before, after) > 100, "the changed effects are seen") && ok;
    ok = expect(alike(shoot(gpu, *plain, COLOR), after), "effects reloaded with a depth are alike the flat ones") && ok;
    return expect(golden_target::mismatched(shoot(gpu, *none, deep), after) == 0,
                  "effects reloaded with the middles equal those without them") && ok ? 0 : 1;
}

int check_bodies(GpuContext& gpu, const mesh_golden::Baked& baked) {
    const render::PassFormat deep(WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth24Plus);
    constexpr uint32_t PARTS = 3, CORNERS = 4, ORDER = 6;
    constexpr float SIDE_LENGTH = 10, AREA = SIDE_LENGTH * SIDE_LENGTH;
    enum : uint32_t { WHOLE, THIN, OUTER };
    std::vector<render::MeshVertex> corners;
    std::vector<uint16_t> order;
    std::vector<render::MeshPart> parts;
    for (uint32_t part = 0; part < PARTS; ++part) {
        parts.push_back({.first_vertex = part * CORNERS, .vertex_count = CORNERS, .first_index = part * ORDER,
                         .index_count = ORDER, .rim_index_count = 0});
        for (uint32_t i = 0; i < CORNERS; ++i) {
            render::MeshVertex v{};
            v.x = i % 2 == 0 ? 0 : SIDE_LENGTH;
            v.y = i < 2 ? 0 : SIDE_LENGTH;
            v.depth = 4;
            v.thick = part == THIN ? 0.25f : 4.0f;
            if (part == OUTER && i == 0) v.out_x = 1;
            corners.push_back(v);
        }
        for (const uint16_t i : {uint16_t{0}, uint16_t{1}, uint16_t{2}, uint16_t{2}, uint16_t{1}, uint16_t{3}})
            order.push_back(i);
    }
    mesh_golden::Stage s(8);
    if (!expect(s.init(gpu, baked, deep, AREA) && s.renderer.load(corners, order, parts), "drawn meshes load")) return 1;
    const auto middles = [&](uint32_t mesh, float scale) {
        s.clear();
        const bool taken = s.meshes.push(s.draws, 0, mesh, {{8, 8}, {1, 0}, scale}, render::paint_solid(0xff0000ffu));
        return taken && s.close(SIDE, SIDE) ? s.renderer.middles() : PARTS;
    };
    bool ok = expect(middles(WHOLE, 1) == 1, "a deep mesh has a middle");
    ok = expect(middles(WHOLE, 0.9f) == 0 && middles(WHOLE, 2) == 1, "the area is measured on the screen") && ok;
    ok = expect(middles(THIN, 1) == 0, "a thin mesh has no middle") && ok;
    ok = expect(middles(OUTER, 1) == 0, "a mesh blended up to its edge has no middle") && ok;
    for (const uint32_t rim : {ORDER + 3, 4u}) {
        parts[WHOLE].rim_index_count = rim;
        ok = expect(!s.renderer.load(corners, order, parts), "a wrong rim is refused") && ok;
    }
    return ok ? 0 : 1;
}

int check_pile(GpuContext& gpu, const mesh_golden::Baked& baked) {
    const render::PassFormat deep(WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth16Unorm);
    constexpr uint32_t ROOM = 8000, SMALL = 64;
    mesh_golden::Stage s(ROOM);
    if (!expect(s.init(gpu, baked, deep), "the deepest stage starts")) return 1;
    const uint32_t box = baked.table.index_of("box");
    const render::ShapePlace middle{{SMALL / 2, SMALL / 2}};
    bool taken = true;
    for (uint32_t i = 0; i < ROOM; ++i)
        taken = s.meshes.push(s.draws, 0, box, middle,
                              render::paint_solid(i + 1 == ROOM ? 0x00ff00ffu : 0xff0000ffu)) && taken;
    bool ok = expect(taken && s.close(SMALL, SMALL) && s.renderer.middles() == ROOM, "every mesh of a pile has a middle");
    const std::vector<uint8_t> px = golden_target::render(
        gpu, [&](WGPURenderPassEncoder pass) { s.draw(pass); }, SMALL, SMALL, field_golden::CLEAR, deep);
    const std::size_t at = (std::size_t{SMALL / 2} * SMALL + SMALL / 2) * 4;
    return expect(px.size() > at + 1 && px[at] == 0 && px[at + 1] == 255, "the last mesh of the pile is on top") && ok ? 0 : 1;
}

} // namespace middle_golden
