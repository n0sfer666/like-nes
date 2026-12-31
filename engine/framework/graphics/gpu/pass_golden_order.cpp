#include <array>
#include <cstdio>

#include "golden_target.hpp"
#include "pass_golden.hpp"

namespace pass_golden {
namespace {

constexpr float HALF = SIDE / 2.0f;
constexpr uint32_t RED = 0xff0000ffu, GREEN = 0x00ff00ffu, BLUE = 0x0000ffffu;
using Color = std::array<uint8_t, 4>;
constexpr Color IS_RED = {255, 0, 0, 255}, IS_GREEN = {0, 255, 0, 255}, IS_CYAN = {0, 255, 255, 255},
                IS_YELLOW = {255, 255, 0, 255};

bool holds(const Frame& px, uint32_t x0, uint32_t x1, const Color& color) {
    if (px.size() != std::size_t{SIDE} * SIDE * 4) return false;
    uint32_t wrong = 0;
    for (uint32_t y = 0; y < SIDE; ++y)
        for (uint32_t x = x0; x < x1; ++x)
            for (uint32_t c = 0; c < 4; ++c) wrong += px[(std::size_t{y} * SIDE + x) * 4 + c] != color[c] ? 1u : 0u;
    if (wrong != 0) std::printf("pass-golden: %u wrong channel(s) in columns %u-%u\n", wrong, x0, x1);
    return wrong == 0;
}

} // namespace

int check_layers(GpuContext& gpu, const mesh_golden::Baked& baked) {
    const render::PassFormat format;
    const std::unique_ptr<Scene> scene = middle_golden::open(gpu, baked, format);
    if (!expect(scene != nullptr, "the stage is ready")) return 1;
    const Canvas canvas(gpu, format);
    const Invert invert(gpu, format.color);
    render::FrameCopy copy;
    copy.init(gpu.device);
    std::vector<uint32_t> called;
    const auto inverts = [&](uint32_t id) {
        return render::GamePass{"invert", true, true, [&, id](const render::PassContext& context) {
                                    called.push_back(id);
                                    invert.draw(context);
                                }};
    };
    const std::vector<render::GamePass> passes = {inverts(0), inverts(1), inverts(2)};
    render::DrawList& draws = scene->stage.draws;

    bool ok = expect(box(*scene, 4, HALF / 2, HALF, HALF / 2, HALF, GREEN), "the green box is pushed");
    ok = expect(render::push_pass(draws, 2, 0), "the pass is pushed") && ok;
    ok = expect(box(*scene, 0, HALF, HALF, HALF, HALF, RED) && scene->stage.close(SIDE, SIDE), "the red box") && ok;
    const Shot one = shoot(canvas, *scene, passes, copy);
    ok = expect(holds(one.pixels, 0, SIDE / 2, IS_GREEN), "a layer above the pass is not inverted") && ok;
    ok = expect(holds(one.pixels, SIDE / 2, SIDE, IS_CYAN), "a layer under the pass is inverted") && ok;

    scene->stage.clear();
    called.clear();
    ok = expect(box(*scene, 0, HALF, HALF, HALF, HALF, RED), "the red box again") && ok;
    for (const uint32_t pass : {1u, 2u, 0u}) ok = expect(render::push_pass(draws, 0, pass), "three passes") && ok;
    ok = expect(box(*scene, 0, HALF / 2, HALF, HALF / 2, HALF, BLUE), "the blue box") && ok;
    ok = expect(render::push_pass(draws, 0, 1) && scene->stage.close(SIDE, SIDE), "a pass after the box") && ok;
    const Shot many = shoot(canvas, *scene, passes, copy);
    ok = expect(called == std::vector<uint32_t>{1, 2, 0, 1}, "passes of a layer keep the order of pushing") && ok;
    ok = expect(holds(many.pixels, 0, SIDE / 2, IS_YELLOW), "a box between passes is inverted once") && ok;
    ok = expect(holds(many.pixels, SIDE / 2, SIDE, IS_RED), "every pass reads what the previous one drew") && ok;
    std::printf("pass-golden: order: %u pass(es) called\n", one.count.passes + many.count.passes);
    return ok ? 0 : 1;
}

} // namespace pass_golden
