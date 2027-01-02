#include <cstdio>

#include "field_make.hpp"
#include "framework_alloc_probe.hpp"
#include "framework_alloc_probe_control.hpp"
#include "golden_target.hpp"
#include "material_cache.hpp"
#include "ribbon_effect_golden.hpp"

namespace ribbon_effect_golden {
namespace {

constexpr uint32_t COUNT = 5000, COLUMNS = 100, STEP = 5, LOST = 7, FRAMES = 4, PIPELINES = 25;
constexpr Size FRAME{COLUMNS * STEP, COUNT / COLUMNS * STEP};
constexpr render::Point PATH[] = {{-2, -1}, {0, 0}, {2, 1}};

bool lost(uint32_t i) { return i % LOST == 0; }

bool fill(Stage& s, const render::ShapeMaterial& a, const render::ShapeMaterial& b, uint32_t frame) {
    s.clear();
    for (uint32_t i = 0; i < COUNT; ++i) {
        const float x = lost(i) ? -900.0f : static_cast<float>(i % COLUMNS * STEP) + 2.5f;
        const float y = static_cast<float>(i / COLUMNS * STEP) + 2.5f;
        const auto layer = static_cast<int16_t>((i / 3 + frame) % 2);
        const render::RibbonStyle style{.fill = render::paint_solid(0xffffffff), .width = 3};
        if (!s.list.push(s.draws, layer, PATH, {{x, y}}, style, layer == 0 ? a : b)) return false;
    }
    return true;
}

bool counter_works() {
    framework::probe::in_hot = true;
    framework::probe::allocs = 0;
    const bool made = framework::probe::control::plain_allocation();
    framework::probe::in_hot = false;
    return made && framework::probe::allocs > 0;
}

uint32_t misplaced(const std::vector<uint8_t>& px, uint32_t frame) {
    uint32_t wrong = 0;
    for (uint32_t i = 0; i < COUNT; ++i) {
        const std::size_t at = (std::size_t{i / COLUMNS * STEP + 2} * FRAME.w + i % COLUMNS * STEP + 2) * 4;
        if (at + 2 >= px.size()) return COUNT;
        const uint8_t* want = field_golden::CLEAR;
        constexpr uint8_t WHITE[] = {255, 255, 255}, RED[] = {255, 0, 0};
        if (!lost(i)) want = (i / 3 + frame) % 2 == 0 ? WHITE : RED;
        wrong += px[at] == want[0] && px[at + 1] == want[1] && px[at + 2] == want[2] ? 0u : 1u;
    }
    return wrong;
}

} // namespace

int check_load(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(COUNT, COUNT * 3);
    if (!expect(s.init(gpu, build), "the stage of the load is ready")) return 1;
    const render::ShapeMaterial keep = s.use("keep"), dye = s.use("dye");
    bool ok = expect(fill(s, keep, dye, 0) && s.close(FRAME), "five thousand ribbons with effects are taken");
    ok = expect(counter_works(), "the allocation counter sees an allocation") && ok;
    const mat::Cache* cache = s.quads.material_cache(keep.material);
    if (!expect(cache != nullptr, "the effects have a cache")) return 1;
    const uint32_t pipelines = cache->pipelines_created();
    framework::probe::allocs = 0;
    uint32_t drawn = 0, wrong = 0;
    for (uint32_t frame = 1; frame <= FRAMES; ++frame) {
        framework::probe::in_hot = true;
        const bool filled = fill(s, keep, dye, frame);
        s.built = s.draws.build(s.runs);
        framework::probe::in_hot = false;
        ok = expect(filled && s.renderer.upload(s.list, s.draws, s.quads, FRAME.w, FRAME.h), "a warm frame is uploaded") && ok;
        wrong += misplaced(golden_target::render(
                               gpu,
                               [&](WGPURenderPassEncoder pass) {
                                   framework::probe::in_hot = true;
                                   drawn += s.draw(pass);
                                   framework::probe::in_hot = false;
                               },
                               FRAME.w, FRAME.h, field_golden::CLEAR),
                           frame);
    }
    const long allocs = framework::probe::allocs;
    std::printf("ribbon-effect-golden: load%s: %u ribbons, %u culled, %u draws in %u frames, %ld allocations, %u misplaced\n",
                name_of(build), COUNT, s.renderer.culled(), drawn, FRAMES, allocs, wrong);
    ok = expect(s.renderer.culled() == (COUNT + LOST - 1) / LOST, "ribbons with effects are culled as the others") && ok;
    ok = expect(drawn == FRAMES * 2, "ribbons of one layer and one material are one draw") && ok;
    ok = expect(allocs == 0, "feeding, sorting and recording a warm frame allocate nothing") && ok;
    ok = expect(pipelines == PIPELINES && cache->pipelines_created() == pipelines,
                "loading builds one ribbon pipeline per effect and a frame builds none") && ok;
    return expect(wrong == 0, "the parameters stay with their ribbons through the sort and the culling") && ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
