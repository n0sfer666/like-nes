#include <cstdio>
#include <cstring>

#include "golden_target.hpp"
#include "pass_golden.hpp"

namespace pass_golden {
namespace {

constexpr float HALF = SIDE / 2.0f;
constexpr uint32_t RED = 0xff0000ffu, GREEN = 0x00ff00ffu;

bool red_box(Scene& scene, std::initializer_list<uint32_t> passes) {
    scene.stage.clear();
    bool ok = box(scene, 0, HALF, HALF, HALF / 2, HALF / 2, RED);
    for (const uint32_t pass : passes) ok = render::push_pass(scene.stage.draws, 1, pass) && ok;
    ok = box(scene, 2, HALF, HALF, HALF / 4, HALF / 4, GREEN) && ok;
    return scene.stage.close(SIDE, SIDE) && ok;
}

bool empty_lists(const Canvas& canvas, const Scene& scene, render::FrameCopy& copy, const Frame& before) {
    render::FrameDraws none = draws_of(scene);
    none.runs = {};
    render::FrameTarget target = canvas.target();
    const auto run = [&](WGPULoadOp load) {
        target.load = load;
        canvas.submit([&](WGPUCommandEncoder encoder) { render::draw_frame(encoder, target, none, {}, copy); });
        return canvas.read();
    };
    bool ok = expect(run(WGPULoadOp_Load) == before, "an empty list keeps the loaded frame");
    const Frame cleared = run(WGPULoadOp_Clear);
    uint32_t lit = 0;
    for (std::size_t at = 0; at < cleared.size(); at += 4) lit += cleared[at] | cleared[at + 1] | cleared[at + 2];
    return expect(!cleared.empty() && lit == 0, "an empty list clears the frame") && ok;
}

bool lost_ribbons(const Canvas& canvas, const Scene& scene, render::FrameCopy& copy) {
    const render::DrawRun runs[] = {{{0, 3}, render::DrawKind::Ribbons},
                                    {{0, 1}, render::DrawKind::Passes},
                                    {{3, 2}, render::DrawKind::Ribbons}};
    const render::RibbonRenderer idle;
    render::FrameDraws draws = draws_of(scene);
    draws.runs = runs;
    const auto count = [&](const render::RibbonRenderer* ribbons) {
        draws.ribbons = ribbons;
        render::FrameCount out;
        canvas.submit([&](WGPUCommandEncoder encoder) {
            out = render::draw_frame(encoder, canvas.target(), draws, {}, copy);
        });
        return out;
    };
    const render::FrameCount none = count(nullptr), held = count(&idle);
    bool ok = expect(none.ribbons_skipped == 5 && none.draws == 0, "ribbons without a renderer are counted");
    ok = expect(none.skipped == 1, "apart from the passes") && ok;
    return expect(held.ribbons_skipped == 0, "a renderer at hand skips no ribbon") && ok;
}

} // namespace

int check_context(GpuContext& gpu, const mesh_golden::Baked& baked) {
    const render::PassFormat format(WGPUTextureFormat_RGBA8UnormSrgb);
    const std::unique_ptr<Scene> scene = middle_golden::open(gpu, baked, format);
    if (!expect(scene != nullptr, "the stage is ready")) return 1;
    const Canvas canvas(gpu, format);
    render::FrameCopy copy;
    copy.init(gpu.device);
    std::vector<render::PassContext> seen;
    bool closed = true;
    const auto look = [&](const render::PassContext& context) {
        seen.push_back(context);
        if (!context.target) closed = closed && context.begin() == nullptr;
    };
    const std::vector<render::GamePass> passes = {
        {"none", false, false, look}, {"reads", true, false, look}, {"writes", false, true, look}, {"both", true, true, look}};
    bool ok = expect(red_box(*scene, {0, 1, 2, 3}), "four passes are uploaded");
    render::FrameTarget target = canvas.target();
    target.area = {0, 0, SIDE, SIDE};
    canvas.submit([&](WGPUCommandEncoder encoder) {
        render::draw_frame(encoder, target, draws_of(*scene), passes, copy);
    });
    if (!expect(seen.size() == 4, "four passes are called")) return 1;
    for (uint32_t i = 0; i < 4; ++i) {
        const render::PassContext& c = seen[i];
        ok = expect((c.frame != nullptr) == passes[i].reads_frame, "the frame is given to a reader alone") && ok;
        ok = expect((c.target != nullptr) == passes[i].writes_frame, "the target is given to a writer alone") && ok;
        ok = expect(c.encoder && c.format == format.color && c.width == SIDE && c.height == SIDE, "the size") && ok;
        ok = expect(c.area.width == SIDE && std::strcmp(c.name, passes[i].name) == 0, "the area and the name") && ok;
    }
    ok = expect(closed, "a pass without a target opens nothing") && ok;
    ok = expect(seen[1].frame == seen[3].frame && seen[1].frame != target.color, "one copy serves the frame") && ok;
    ok = empty_lists(canvas, *scene, copy, canvas.read()) && ok;
    std::printf("pass-golden: context: %zu pass(es) looked at\n", seen.size());
    return ok ? 0 : 1;
}

int check_skips(GpuContext& gpu, const mesh_golden::Baked& baked) {
    const render::PassFormat format;
    const std::unique_ptr<Scene> scene = middle_golden::open(gpu, baked, format);
    if (!expect(scene != nullptr, "the stage is ready")) return 1;
    const Canvas canvas(gpu, format), closed(gpu, format, false);
    render::FrameCopy copy, cold;
    copy.init(gpu.device);
    uint32_t calls = 0;
    const std::vector<render::GamePass> passes = {{.name = "empty"},
                                                  {"reads", true, true, [&](const render::PassContext&) { ++calls; }}};
    bool ok = expect(red_box(*scene, {}), "a frame without passes");
    const Frame want = shoot(canvas, *scene, {}, copy).pixels;
    ok = expect(red_box(*scene, {0, 1, 2, 0xffffffffu}), "a frame with wrong passes") && ok;
    const Shot lost = shoot(canvas, *scene, passes, cold);
    ok = expect(lost.count.skipped == 4 && lost.count.passes == 0 && calls == 0, "wrong passes are counted") && ok;
    ok = expect(golden_target::mismatched(want, lost.pixels) == 0, "a skipped pass leaves the frame whole") && ok;
    const Shot warm = shoot(canvas, *scene, passes, copy);
    ok = expect(warm.count.skipped == 3 && warm.count.passes == 1 && calls == 1, "a ready copy serves the reader") && ok;
    render::FrameCount count;
    closed.submit([&](WGPUCommandEncoder encoder) {
        count = render::draw_frame(encoder, closed.target(), draws_of(*scene), passes, copy);
    });
    ok = expect(count.skipped == 4 && calls == 1, "a target that cannot be copied skips the reader") && ok;
    const std::vector<render::GamePass> blind = {{"blind", false, true, [&](const render::PassContext&) { ++calls; }}};
    ok = expect(red_box(*scene, {0}), "a frame with one pass") && ok;
    render::FrameCount refused;
    canvas.submit([&](WGPUCommandEncoder encoder) {
        render::FrameTarget bare = canvas.target();
        bare.texture = nullptr;
        refused = render::draw_frame(encoder, bare, draws_of(*scene), blind, copy);
    });
    ok = expect(refused.skipped == 1 && refused.passes == 0 && calls == 1, "a target without a texture skips the pass") && ok;
    ok = expect(red_box(*scene, {0, 1, 2, 0xffffffffu}), "the wrong passes again") && ok;
    uint32_t skipped = 0;
    const Frame flat = golden_target::render(gpu, [&](WGPURenderPassEncoder pass) {
        const render::FrameDraws d = draws_of(*scene);
        render::draw_runs(pass, d.quads, d.fields, d.meshes, d.runs, {}, &skipped);
    }, SIDE, SIDE, field_golden::CLEAR);
    ok = expect(skipped == 4 && !flat.empty(), "draw_runs counts the passes it cannot call") && ok;
    ok = lost_ribbons(canvas, *scene, copy) && ok;
    std::printf("pass-golden: skips: %u counted\n",
                lost.count.skipped + warm.count.skipped + count.skipped + refused.skipped + skipped);
    return ok ? 0 : 1;
}

} // namespace pass_golden
