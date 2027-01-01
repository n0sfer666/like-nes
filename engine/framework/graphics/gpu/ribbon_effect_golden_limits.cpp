#include <cstdio>

#include "gpu_wait.hpp"
#include "golden_device.hpp"
#include "material_cache.hpp"
#include "ribbon_effect_golden.hpp"

namespace ribbon_effect_golden {
namespace {

bool try_effects(GpuContext& small) {
    Stage s(4, 16);
    if (!expect(s.init(small, render::RibbonBuild::Auto), "the effects are ready without storage for points")) return false;
    bool ok = expect(s.renderer.built_on_cpu(), "the ribbons move to the cpu by themselves");
    const Ribbon r{"a line", {{-20, 0}, {20, 0}}, {{24, 12}}, {.fill = {render::PaintKind::Solid, 0xffffffff}, .width = 10}, {}};
    ok = expect(s.push(r, 0, s.use("dye")) && s.close({48, 24}) && s.renderer.unshaded() == 0,
                "an effect has a pipeline for them") && ok;
    const mat::Cache* cache = s.quads.material_cache(s.use("dye").material);
    ok = expect(cache != nullptr && cache->fallbacks() == 4, "only the missing effect falls back") && ok;
    const std::vector<uint8_t> px = picture(small, s, {48, 24});
    const std::size_t at = (std::size_t{12} * 48 + 24) * 4;
    return expect(px.size() > at + 2 && px[at] == 255 && px[at + 1] == 0 && px[at + 2] == 0, "and the effect is drawn") && ok;
}

} // namespace

int check_limits(GpuContext& gpu) {
    int uncaptured = 0;
    GpuContext small;
    small.device = golden_device::limited(gpu.adapter, 1, uncaptured);
    if (!expect(small.device != nullptr, "a device with one storage buffer is made")) return 1;
    small.queue = wgpuDeviceGetQueue(small.device);
    bool ok = try_effects(small);
    wgpuQueueSubmit(small.queue, 0, nullptr);
    ok = expect(render::wait_idle(small.device), "the device goes idle") && ok;
    wgpuQueueRelease(small.queue);
    wgpuDeviceRelease(small.device);
    std::printf("ribbon-effect-golden: one storage buffer: %d uncaptured errors\n", uncaptured);
    return expect(uncaptured == 0, "a refused layout is not an error of the game") && ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
