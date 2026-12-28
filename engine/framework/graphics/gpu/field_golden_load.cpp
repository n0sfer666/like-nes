#include <cstdio>
#include <vector>

#include "field_golden.hpp"
#include "field_golden_frame.hpp"
#include "field_golden_stage.hpp"
#include "field_make.hpp"
#include "framework_alloc_probe.hpp"
#include "framework_alloc_probe_control.hpp"
#include "golden_target.hpp"

namespace field_golden {
namespace {

constexpr uint32_t COUNT = 10000, COLUMNS = 100, STEP = 5, SIDE = COLUMNS * STEP;
constexpr uint32_t FRAMES = 30;

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("field-golden: FAIL: %s\n", what);
    return ok;
}

render::Field one(uint32_t i) {
    switch (i % 4) {
        case 0: return render::field_circle({}, 2);
        case 1: return render::field_rect({}, 2, 1.5f);
        case 2: return render::field_polygon({}, 2, 5);
        default: return render::field_capsule({-1, 0}, {1, 0}, 1);
    }
}

bool fill(Stage& s, uint32_t frame, bool alternate_textures) {
    s.clear();
    for (uint32_t i = 0; i < COUNT; ++i) {
        const float x = static_cast<float>(i % COLUMNS * STEP) + 2.5f;
        const float y = static_cast<float>(i / COLUMNS * STEP) + 2.5f;
        const render::ShapePaint paint =
            alternate_textures ? render::paint_texture(i % 2, -2, -2, 4, 4, 0, 0, 1, 1)
            : i % 2 == 0       ? render::paint_solid(0xffffffff)
                               : render::paint_gradient({-2, 0}, 0xffffffff, {2, 0}, 0xffff80ff);
        const auto layer = static_cast<int16_t>(alternate_textures ? 0 : (i + frame) % 3);
        if (!s.fields.push(s.draws, layer, one(i), {{x, y}}, {.fill = paint})) return false;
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

} // namespace

int check_load(GpuContext& gpu) {
    Stage s(COUNT);
    bool ok = expect(s.init(gpu) && fill(s, 0, false) && s.upload(SIDE, SIDE), "ten thousand shapes are taken");
    if (!ok) return 1;
    ok = expect(counter_works(), "the allocation counter sees an allocation");
    const uint32_t pipelines = s.renderer.pipelines_created();
    framework::probe::allocs = 0;
    uint32_t drawn = 0;
    std::vector<uint8_t> px;
    for (uint32_t frame = 1; frame <= FRAMES; ++frame) {
        framework::probe::in_hot = true;
        const bool filled = fill(s, frame, false);
        framework::probe::in_hot = false;
        const bool uploaded = s.upload(SIDE, SIDE);
        px = golden_target::render(
            gpu,
            [&](WGPURenderPassEncoder pass) {
                framework::probe::in_hot = true;
                drawn += s.draw(pass);
                framework::probe::in_hot = false;
            },
            SIDE, SIDE, CLEAR);
        ok = expect(filled && uploaded, "a warm frame is filled and uploaded") && ok;
    }
    const long allocs = framework::probe::allocs;
    uint32_t visible = 0;
    for (uint32_t i = 0; i < COUNT; ++i) {
        const std::size_t at = (std::size_t{i / COLUMNS * STEP + 2} * SIDE + i % COLUMNS * STEP + 2) * 4;
        visible += px[at] > 200 ? 1u : 0u;
    }
    std::printf("field-golden: load: %u shapes, %u draws in %u frames, %ld allocations, %u visible\n", COUNT, drawn,
                FRAMES, allocs, visible);
    ok = expect(drawn == FRAMES, "ten thousand shapes are one draw call") && ok;
    ok = expect(allocs == 0, "feeding, sorting and recording a warm frame allocate nothing") && ok;
    ok = expect(s.renderer.pipelines_created() == pipelines && pipelines == 1, "a warm frame creates no pipeline") &&
         ok;
    ok = expect(visible == COUNT, "every shape reaches the picture") && ok;
    ok = expect(fill(s, 0, true) && s.built == COUNT && s.draws.breaks(render::DrawBreak::Texture) == COUNT - 1,
                "alternating textures break every run by name") && ok;
    return ok ? 0 : 1;
}

} // namespace field_golden
