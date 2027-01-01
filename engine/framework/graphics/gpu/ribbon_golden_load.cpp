#include <cstdio>
#include <span>
#include <vector>

#include "draw_runs.hpp"
#include "field_make.hpp"
#include "framework_alloc_probe.hpp"
#include "framework_alloc_probe_control.hpp"
#include "golden_target.hpp"
#include "ribbon_golden.hpp"
#include "ribbon_segments.hpp"

namespace ribbon_golden {
namespace {

constexpr uint32_t COUNT = 10000, LINE = 100, STEP = 5, SIDE = LINE * STEP, POINTS = 4;
constexpr uint32_t LAYERS = 3, FRAMES = LAYERS;
constexpr render::Point BEND[POINTS] = {{-2, -1}, {-0.5f, 0}, {0.5f, 0}, {2, 1}};

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("ribbon-golden: FAIL: %s\n", what);
    return ok;
}

struct Crowd {
    std::vector<render::DrawItem> items = std::vector<render::DrawItem>(COUNT);
    std::vector<uint64_t> keys = std::vector<uint64_t>(COUNT);
    std::vector<render::RibbonPoint> points = std::vector<render::RibbonPoint>(std::size_t{COUNT} * POINTS);
    std::vector<render::RibbonShape> shapes = std::vector<render::RibbonShape>(COUNT);
    std::vector<render::RibbonArm> arms = std::vector<render::RibbonArm>(POINTS);
    std::vector<render::RibbonSegment> segments = std::vector<render::RibbonSegment>(POINTS);
    render::DrawList draws{items, keys};
    render::RibbonList list{points, shapes};
    render::DrawRun runs[4] = {};
    uint32_t built = 0;

    bool fill(uint32_t frame) {
        draws.clear();
        list.clear();
        for (uint32_t i = 0; i < COUNT; ++i) {
            const float x = static_cast<float>(i % LINE * STEP) + 2.5f;
            const float y = static_cast<float>(i / LINE * STEP) + 2.5f;
            render::RibbonStyle style;
            style.fill = i % 2 == 0 ? render::paint_solid(0xffffffff)
                                    : render::paint_gradient({-2, 0}, 0xffffffff, {2, 0}, 0xffff80ff);
            style.width = 3;
            style.join = static_cast<render::RibbonJoin>(i % 3);
            style.cap = static_cast<render::RibbonCap>(i / 3 % 3);
            if (!list.push(draws, static_cast<int16_t>((i + frame) % LAYERS), BEND, {{x, y}}, style)) return false;
        }
        built = draws.build(runs);
        return built == 1;
    }

    bool build_segments() {
        bool shown = true;
        for (uint32_t i = 0; i < COUNT; ++i) {
            const std::span path = std::span(points).subspan(std::size_t{i} * POINTS, POINTS);
            render::build_ribbon_segments(shapes[i], i, path, arms, segments);
            shown = shown && segments[0].own.shown > 0;
        }
        return shown;
    }
};

bool counter_works() {
    framework::probe::in_hot = true;
    framework::probe::allocs = 0;
    const bool made = framework::probe::control::plain_allocation();
    framework::probe::in_hot = false;
    return made && framework::probe::allocs > 0;
}

uint32_t visible(const std::vector<uint8_t>& px) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < COUNT; ++i) {
        const std::size_t at = (std::size_t{i / LINE * STEP + 2} * SIDE + i % LINE * STEP + 2) * 4;
        seen += px[at] > 200 ? 1u : 0u;
    }
    return seen;
}

} // namespace

void watch_allocations() {
    framework::probe::allocs = 0;
    framework::probe::in_hot = true;
}

long watched_allocations() {
    framework::probe::in_hot = false;
    return framework::probe::allocs;
}

int check_load(GpuContext& gpu, render::RibbonBuild build) {
    const char* name = build == render::RibbonBuild::Cpu ? "load on cpu" : "load";
    Crowd crowd;
    render::QuadRenderer quads;
    render::RibbonRenderer renderer;
    const render::FieldRenderer fields;
    const render::MeshRenderer meshes;
    const WGPUTextureFormat format = WGPUTextureFormat_RGBA8Unorm;
    const uint8_t white[4] = {255, 255, 255, 255};
    const bool ready = quads.init(gpu.device, gpu.queue, format, 1) && quads.add_texture(white, 1, 1) &&
                       renderer.init(gpu.device, gpu.queue, format, COUNT, COUNT * POINTS, build);
    if (!expect(ready && crowd.fill(0) && renderer.upload(crowd.list, crowd.draws, quads, SIDE, SIDE),
                "ten thousand ribbons are taken"))
        return 1;
    bool ok = expect(counter_works(), "the allocation counter sees an allocation");
    const uint32_t pipelines = renderer.pipelines_created();
    framework::probe::allocs = 0;
    uint32_t drawn = 0;
    std::vector<uint8_t> px;
    for (uint32_t frame = 1; frame <= FRAMES; ++frame) {
        framework::probe::in_hot = true;
        const bool filled = crowd.fill(frame) && (build == render::RibbonBuild::Auto || crowd.build_segments());
        framework::probe::in_hot = false;
        const bool taken = filled && renderer.upload(crowd.list, crowd.draws, quads, SIDE, SIDE);
        const render::FrameDraws all{quads, fields, meshes, std::span(crowd.runs).first(crowd.built), &renderer};
        px = golden_target::render(
            gpu,
            [&](WGPURenderPassEncoder pass) {
                framework::probe::in_hot = true;
                drawn += render::draw_runs(pass, all);
                framework::probe::in_hot = false;
            },
            SIDE, SIDE, field_golden::CLEAR);
        ok = expect(taken, "a warm frame is filled and uploaded") && ok;
    }
    const long allocs = framework::probe::allocs;
    const uint32_t seen = visible(px);
    std::printf("ribbon-golden: %s: %u ribbons, %u draws in %u frames, %ld allocations, %u visible\n", name, COUNT,
                drawn, FRAMES, allocs, seen);
    ok = expect(drawn == FRAMES, "ten thousand ribbons are one draw call") && ok;
    ok = expect(allocs == 0, "feeding, building and recording a warm frame allocate nothing") && ok;
    ok = expect(renderer.pipelines_created() == pipelines && pipelines == 1, "a warm frame creates no pipeline") && ok;
    ok = expect(seen == COUNT, "every ribbon reaches the picture") && ok;
    return ok ? 0 : 1;
}

} // namespace ribbon_golden
