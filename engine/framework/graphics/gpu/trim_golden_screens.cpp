#include <cstdio>

#include "golden_target.hpp"
#include "trim_golden.hpp"

namespace trim_golden {

using render::Quad;
using render::QuadRun;

bool stretched(GpuContext& gpu, const Assets& assets, Stage& whole, Stage& cut, WGPUTextureFormat format) {
    const auto shown = [&](Stage& stage, std::vector<Quad> q, uint32_t times) {
        const float by = 2.0f / static_cast<float>(times);
        for (Quad& h : q) h.x *= by, h.y *= by, h.w *= by, h.h *= by;
        const render::QuadParams none[1];
        const QuadRun sheet{0, static_cast<uint32_t>(q.size()), 0};
        if (!stage.quads.upload(q, W * 2 / times, H * 2 / times, none)) return std::vector<uint8_t>{};
        return golden_target::render(gpu, stage.quads, {&sheet, 1}, W, H, CLEAR, format);
    };
    const std::vector<Quad> tripled = quads(assets, TRIPLED);
    bool ok = expect(apart(shown(whole, tripled, 2), shown(whole, tripled, 4)) == 0,
                     "a screen of half the size stretches to the target");
    uint32_t bad = 0;
    for (const Pose& pose : UPRIGHT)
        for (const uint32_t times : {1u, 4u, 8u}) {
            const std::vector<Quad> q = quads(assets, pose);
            bad += apart(shown(whole, q, times), shown(cut, q, times));
        }
    std::printf("trim-golden: a stretched screen: %u mismatched\n", bad);
    return expect(bad == 0, "a trimmed picture equals the whole one on a stretched screen") && ok;
}

bool even_ties(GpuContext& gpu, const Assets& assets, Stage& whole, WGPUTextureFormat format) {
    bool ok = true;
    for (const Pose& pose : TIES) {
        std::vector<Quad> q = quads(assets, pose);
        const QuadRun sheet{0, static_cast<uint32_t>(q.size()), 0};
        const std::vector<uint8_t> want = shoot(gpu, whole, q, {&sheet, 1}, format);
        for (Quad& moved : q) moved.x -= 1.0f / 128, moved.y -= 1.0f / 128;
        ok = expect(apart(want, shoot(gpu, whole, q, {&sheet, 1}, format)) == 0,
                    "a pixel between two texels always takes the same side") && ok;
    }
    return ok;
}

} // namespace trim_golden
