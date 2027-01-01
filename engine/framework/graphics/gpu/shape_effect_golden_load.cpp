#include <algorithm>
#include <cstdio>

#include "field_make.hpp"
#include "framework_alloc_probe.hpp"
#include "framework_alloc_probe_control.hpp"
#include "golden_target.hpp"
#include "material_cache.hpp"
#include "shape_effect_golden.hpp"

namespace shape_effect_golden {
namespace {

constexpr uint32_t COUNT = 5000, COLUMNS = 100, STEP = 6, SIDE = COLUMNS * STEP, FRAMES = 20;

bool fill(mesh_golden::Stage& s, uint32_t mesh, const render::ShapeMaterial& a, const render::ShapeMaterial& b,
          uint32_t frame) {
    s.clear();
    for (uint32_t i = 0; i < COUNT * 2; ++i) {
        const render::ShapePlace place{{static_cast<float>(i % COLUMNS * STEP) + 2.5f,
                                        static_cast<float>(i / COLUMNS * STEP) + 2.5f},
                                       {0, 1},
                                       0.125f};
        const auto layer = static_cast<int16_t>((i + frame) % 2);
        const render::ShapeMaterial& m = layer == 0 ? a : b;
        const render::ShapePaint paint = render::paint_solid(0xffffffff);
        const bool taken = i < COUNT ? s.meshes.push(s.draws, layer, mesh, place, paint, true, m)
                                     : s.fields.push(s.draws, layer, render::field_rect({}, 16, 10), place, {.fill = paint}, m);
        if (!taken) return false;
    }
    s.build();
    return true;
}

bool counter_works() {
    framework::probe::in_hot = true;
    framework::probe::allocs = 0;
    const bool made = framework::probe::control::plain_allocation();
    framework::probe::in_hot = false;
    return made && framework::probe::allocs > 0;
}

uint32_t red(const std::vector<uint8_t>& px) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < COUNT * 2; ++i) {
        const std::size_t at = (std::size_t{i / COLUMNS * STEP + 2} * SIDE + i % COLUMNS * STEP + 2) * 4;
        count += at + 2 < px.size() && px[at] > 200 && px[at + 1] < 50 ? 1u : 0u;
    }
    return count;
}

} // namespace

int check_warm(GpuContext& gpu, const mesh_golden::Baked& baked) {
    mesh_golden::Stage s(COUNT * 2, COUNT);
    render::MaterialSet set;
    if (!expect(open(s, gpu, baked, set), "the stage of the load is ready")) return 1;
    const render::ShapeMaterial keep = use(set, "keep"), dye = use(set, "dye_red");
    const uint32_t box = baked.table.index_of("box");
    if (!expect(fill(s, box, keep, dye, 0) && s.upload(SIDE, SIDE), "ten thousand shapes with effects are taken")) return 1;
    bool ok = expect(counter_works(), "the allocation counter sees an allocation");
    const mat::Cache* cache = s.quads.material_cache(keep.material);
    const uint32_t pipelines = cache == nullptr ? 0 : cache->pipelines_created();
    framework::probe::allocs = 0;
    uint32_t drawn = 0;
    std::vector<uint8_t> px;
    for (uint32_t frame = 1; frame <= FRAMES; ++frame) {
        framework::probe::in_hot = true;
        const bool filled = fill(s, box, keep, dye, frame);
        framework::probe::in_hot = false;
        ok = expect(filled && s.upload(SIDE, SIDE), "a warm frame is filled and uploaded") && ok;
        px = golden_target::render(
            gpu,
            [&](WGPURenderPassEncoder pass) {
                framework::probe::in_hot = true;
                drawn += s.draw(pass);
                framework::probe::in_hot = false;
            },
            SIDE, SIDE, field_golden::CLEAR);
    }
    const long allocs = framework::probe::allocs;
    std::printf("shape-effect-golden: load: %u shapes, %u draws in %u frames, %ld allocations, %u pipelines, %u dyed\n",
                COUNT * 2, drawn, FRAMES, allocs, pipelines, red(px));
    ok = expect(drawn == FRAMES * 4, "a kind and a material of one layer are one draw") && ok;
    ok = expect(allocs == 0, "feeding, sorting and recording a warm frame allocate nothing") && ok;
    ok = expect(cache != nullptr && pipelines == 41 && cache->pipelines_created() == pipelines,
                "loading builds a quad, a mesh, a field and two ribbon pipelines per effect and a frame builds none") && ok;
    return expect(red(px) == COUNT, "the parameters stay with their shapes through the sort") && ok ? 0 : 1;
}

} // namespace shape_effect_golden
