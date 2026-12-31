#include <cstdio>
#include <vector>

#include "field_make.hpp"
#include "framework_alloc_probe.hpp"
#include "framework_alloc_probe_control.hpp"
#include "golden_target.hpp"
#include "mesh_golden.hpp"
#include "mesh_golden_stage.hpp"

namespace mesh_golden {
namespace {

constexpr uint32_t COUNT = 10000, COLUMNS = 100, STEP = 6, SIDE = COLUMNS * STEP;
constexpr uint32_t FRAMES = 30;
constexpr float SMALL = 0.125f;

bool fill(Stage& s, uint32_t mesh, uint32_t other, uint32_t frame) {
    s.clear();
    for (uint32_t i = 0; i < COUNT; ++i) {
        const render::ShapePlace place{{static_cast<float>(i % COLUMNS * STEP) + 2.5f,
                                        static_cast<float>(i / COLUMNS * STEP) + 2.5f},
                                       {0, 1},
                                       SMALL};
        const render::ShapePaint paint = i % 2 == 0
                                             ? render::paint_solid(0xffffffff)
                                             : render::paint_gradient({-16, 0}, 0xffffffff, {16, 0}, 0xffff80ff);
        if (!s.meshes.push(s.draws, static_cast<int16_t>((i + frame) % 3), i % 2 == 0 ? mesh : other, place, paint))
            return false;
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

uint32_t visible(const std::vector<uint8_t>& px) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < COUNT; ++i) {
        const std::size_t at = (std::size_t{i / COLUMNS * STEP + 2} * SIDE + i % COLUMNS * STEP + 2) * 4;
        count += at < px.size() && px[at] > 200 ? 1u : 0u;
    }
    return count;
}

} // namespace

int check_load(GpuContext& gpu, const Baked& baked) {
    const uint32_t box = baked.table.index_of("box"), star = baked.table.index_of("star");
    Stage s(COUNT);
    bool ok = expect(s.init(gpu, baked) && fill(s, box, box, 0) && s.upload(SIDE, SIDE), "ten thousand copies are taken");
    if (!ok) return 1;
    ok = expect(counter_works(), "the allocation counter sees an allocation");
    const uint32_t pipelines = s.renderer.pipelines_created();
    framework::probe::allocs = 0;
    uint32_t drawn = 0;
    std::vector<uint8_t> px;
    for (uint32_t frame = 1; frame <= FRAMES; ++frame) {
        framework::probe::in_hot = true;
        const bool filled = fill(s, box, box, frame);
        framework::probe::in_hot = false;
        const bool uploaded = s.upload(SIDE, SIDE);
        px = golden_target::render(
            gpu,
            [&](WGPURenderPassEncoder pass) {
                framework::probe::in_hot = true;
                drawn += s.draw(pass);
                framework::probe::in_hot = false;
            },
            SIDE, SIDE, field_golden::CLEAR);
        ok = expect(filled && uploaded, "a warm frame is filled and uploaded") && ok;
    }
    const long allocs = framework::probe::allocs;
    const uint32_t seen = visible(px);
    std::printf("mesh-golden: load: %u copies, %u draws in %u frames, %ld allocations, %u visible\n", COUNT, drawn,
                FRAMES, allocs, seen);
    ok = expect(drawn == FRAMES, "ten thousand copies are one draw call") && ok;
    ok = expect(allocs == 0, "feeding, sorting and recording a warm frame allocate nothing") && ok;
    ok = expect(s.renderer.pipelines_created() == pipelines && pipelines == 1, "a warm frame creates no pipeline") &&
         ok;
    ok = expect(seen == COUNT, "every copy reaches the picture") && ok;
    ok = expect(fill(s, box, star, 0) && s.built == 1, "alternating meshes stay one run") && ok;
    return ok ? 0 : 1;
}

} // namespace mesh_golden
