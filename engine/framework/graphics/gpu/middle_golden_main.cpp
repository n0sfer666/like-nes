#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <span>

#include "golden_target.hpp"
#include "middle_golden.hpp"
#include "platform_args.hpp"

namespace middle_golden {
namespace {

constexpr uint32_t STRAYS = 2;

} // namespace

bool expect(bool ok, const char* what) {
    if (!ok) std::printf("middle-golden: FAIL: %s\n", what);
    return ok;
}

uint32_t strays(const Frame& a, const Frame& b, int levels) {
    if (a.size() != b.size()) return static_cast<uint32_t>(std::max(a.size(), b.size()) / 4 + 1);
    uint32_t n = 0;
    for (std::size_t at = 0; at < a.size(); at += 4) {
        int most = 0;
        for (std::size_t c = at; c < at + 4; ++c) most = std::max(most, std::abs(a[c] - b[c]));
        n += most > levels ? 1u : 0u;
    }
    return n;
}

bool alike(const Frame& flat, const Frame& deep) {
    const uint32_t any = strays(flat, deep, 0), far = strays(flat, deep, 1);
    if (!flat.empty() && any <= flat.size() / 4 / 1000 && far <= STRAYS) return true;
    std::printf("middle-golden: %u pixel(s) differ, %u by more than a level\n", any, far);
    return false;
}

Frame shoot(GpuContext& gpu, const Scene& s, const render::PassFormat& target) {
    return golden_target::render(gpu, [&](WGPURenderPassEncoder pass) { s.stage.draw(pass); }, SIDE, SIDE,
                                 field_golden::CLEAR, target);
}

namespace {

constexpr uint32_t SEEDS = 12;
constexpr float LARGE = 400;

Frame shoot_some(GpuContext& gpu, const Scene& s, const render::PassFormat& target) {
    const mesh_golden::Stage& t = s.stage;
    std::vector<render::DrawRun> some;
    for (uint32_t at = 0; at < t.built; ++at)
        if (at % 5 != 0) some.push_back(t.runs[at]);
    return golden_target::render(gpu, [&](WGPURenderPassEncoder pass) {
        render::draw_runs(pass, t.quads, t.field_renderer, t.renderer, some);
    }, SIDE, SIDE, field_golden::CLEAR, target);
}

Frame shoot_parts(GpuContext& gpu, const Scene& s, const render::PassFormat& target, uint32_t step) {
    const mesh_golden::Stage& t = s.stage;
    return golden_target::render(gpu, [&](WGPURenderPassEncoder pass) {
        for (uint32_t at = 0; at < t.built; at += step)
            render::draw_runs(pass, t.quads, t.field_renderer, t.renderer,
                              std::span(t.runs).subspan(at, std::min(step, t.built - at)));
    }, SIDE, SIDE, field_golden::CLEAR, target);
}

constexpr uint32_t LEFT = 32, TOP = 16, WIDE = SIDE + 64;

Frame cut_corner(const Frame& moved) {
    if (moved.size() != std::size_t{WIDE} * WIDE * 4) return {};
    Frame part;
    for (std::size_t y = TOP; y < TOP + SIDE; ++y) {
        const auto row = moved.begin() + static_cast<std::ptrdiff_t>((y * WIDE + LEFT) * 4);
        part.insert(part.end(), row, row + SIDE * 4);
    }
    return part;
}

bool same_moved(const Frame& whole, const Frame& moved) {
    const uint32_t far = strays(whole, cut_corner(moved), 2);
    if (!whole.empty() && far <= STRAYS) return true;
    std::printf("middle-golden: %u moved pixel(s) differ by more than two levels\n", far);
    return false;
}

Frame shoot_corner(GpuContext& gpu, const Scene& s, const render::PassFormat& target) {
    const mesh_golden::Stage& t = s.stage;
    return golden_target::render(gpu, [&](WGPURenderPassEncoder pass) {
        render::draw_runs(pass, t.quads, t.field_renderer, t.renderer, std::span(t.runs).first(t.built),
                          {LEFT, TOP, SIDE, SIDE});
    }, WIDE, WIDE, field_golden::CLEAR, target);
}

Frame shoot_rims(GpuContext& gpu, const Scene& s, const render::PassFormat& target) {
    const mesh_golden::Stage& t = s.stage;
    return golden_target::render(gpu, [&](WGPURenderPassEncoder pass) {
        for (const render::DrawRun& run : std::span(t.runs).first(t.built))
            if (run.kind == render::DrawKind::Meshes) t.renderer.draw(pass, t.quads, run.range);
    }, SIDE, SIDE, field_golden::CLEAR, target);
}

Frame shoot_after(GpuContext& gpu, const Scene& s, const render::PassFormat& target, bool reset) {
    const mesh_golden::Stage& t = s.stage;
    const std::span<const render::DrawRun> runs = std::span(t.runs).first(t.built);
    std::size_t taken = runs.size() / 2;
    while (taken < runs.size() && runs[taken - 1].kind == render::DrawKind::Meshes) ++taken;
    return golden_target::render(gpu, [&](WGPURenderPassEncoder pass) {
        render::draw_runs(pass, t.quads, t.field_renderer, t.renderer, runs.first(taken));
        if (reset) wgpuRenderPassEncoderSetViewport(pass, 0, 0, SIDE, SIDE, 0, 1);
        t.renderer.draw_middles(pass, 0, t.renderer.uploaded());
        for (const render::DrawRun& run : runs)
            if (run.kind == render::DrawKind::Meshes) t.renderer.draw(pass, t.quads, run.range);
    }, SIDE, SIDE, field_golden::CLEAR, target);
}

int check_target(GpuContext& gpu, const mesh_golden::Baked& baked, WGPUTextureFormat color, const char* name) {
    const render::PassFormat deep(color, WGPUTextureFormat_Depth24Plus), coarse(color, WGPUTextureFormat_Depth16Unorm),
        exact(color, WGPUTextureFormat_Depth32Float);
    const std::unique_ptr<Scene> plain = open(gpu, baked, color), all = open(gpu, baked, deep),
                                 large = open(gpu, baked, deep, LARGE),
                                 none = open(gpu, baked, deep, ENDLESS), low = open(gpu, baked, coarse),
                                 high = open(gpu, baked, exact);
    if (!expect(plain && all && large && none && low && high, "the stages are ready")) return 1;
    uint32_t bad = 0, parts = 0, corner = 0, after = 0, some = 0, rounded = 0, middles = 0, few = 0, holes = 0;
    bool ok = true;
    for (uint32_t seed = 1; seed <= SEEDS; ++seed) {
        for (Scene* s : {plain.get(), all.get(), large.get(), none.get(), low.get(), high.get()})
            ok = expect(fill(*s, baked, seed), "a scene is uploaded") && ok;
        const Frame flat = shoot(gpu, *plain, color), want = shoot(gpu, *none, deep);
        ok = expect(plain->stage.renderer.middles() == 0, "a flat pass has no middles") && ok;
        ok = expect(alike(flat, want), "a pass with a depth is alike the flat one") && ok;
        rounded += golden_target::mismatched(flat, want);
        bad += golden_target::mismatched(want, shoot(gpu, *all, deep));
        bad += golden_target::mismatched(want, shoot(gpu, *large, deep));
        bad += golden_target::mismatched(want, shoot(gpu, *low, coarse));
        bad += golden_target::mismatched(want, shoot(gpu, *high, exact));
        for (const uint32_t step : {1u, 7u})
            parts += golden_target::mismatched(want, shoot_parts(gpu, *all, deep, step));
        const Frame moved = shoot_corner(gpu, *none, deep);
        corner += golden_target::mismatched(moved, shoot_corner(gpu, *all, deep));
        ok = expect(same_moved(want, moved) && same_moved(flat, shoot_corner(gpu, *plain, color)),
                    "a corner of a larger target holds the same picture") && ok;
        ok = expect(none->stage.renderer.middles() == 0, "an endless area leaves no middles") && ok;
        some += golden_target::mismatched(shoot_some(gpu, *none, deep), shoot_some(gpu, *all, deep));
        after += golden_target::mismatched(shoot_after(gpu, *all, deep, true), shoot_after(gpu, *all, deep, false));
        middles += all->stage.renderer.middles();
        few += large->stage.renderer.middles();
        holes += golden_target::mismatched(shoot_rims(gpu, *plain, color), shoot_rims(gpu, *all, deep));
    }
    std::printf("middle-golden: %s: %u mismatched; by parts: %u, in a corner: %u; middles: %u, large ones: %u\n", name,
                bad, parts, corner, middles, few);
    std::printf("middle-golden: %s: a depth alone rounds %u pixel(s) of %u apart\n", name, rounded, SEEDS * SIDE * SIDE);
    std::printf("middle-golden: %s: control: without the middles %u pixel(s) differ\n", name, holes);
    ok = expect(bad == 0, "a pass with the middles equals the one without them") && ok;
    ok = expect(parts == 0, "runs drawn by parts equal the whole list") && ok;
    ok = expect(corner == 0, "a part of the target is drawn the same") && ok;
    ok = expect(some == 0, "a run left out leaves no middle behind") && ok;
    ok = expect(after == 0, "the viewport is whole after the runs") && ok;
    ok = expect(few > 0 && middles > few + few / 4, "a small mesh keeps its middle in the blended pass") && ok;
    ok = expect(holes > 10000, "the middles are not drawn twice") && ok;
    return ok ? 0 : 1;
}

} // namespace
} // namespace middle_golden

int main(int argc, char** argv) {
    using namespace middle_golden;
    platform::Args utf8_argv(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    mesh_golden::Baked baked;
    if (!expect(mesh_golden::bake(mesh_golden::sheet().book, baked), "the sheet bakes")) return 1;
    GpuContext gpu;
    if (!expect(gpu.init(nullptr), "no GPU adapter")) return 1;
    int fails = check_target(gpu, baked, WGPUTextureFormat_RGBA8Unorm, "unorm");
    fails += check_target(gpu, baked, WGPUTextureFormat_RGBA8UnormSrgb, "srgb");
    fails += check_refusals(gpu, baked) + check_bodies(gpu, baked) + check_reload(gpu, baked) + check_pile(gpu, baked);
    gpu.shutdown();
    if (fails != 0) return 1;
    std::printf("middle-golden: PASS\n");
    return 0;
}
