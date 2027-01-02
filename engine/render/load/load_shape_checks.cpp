#include <algorithm>
#include <cstdio>
#include <limits>
#include <vector>

#include "load_checks.hpp"
#include "load_effects.hpp"
#include "load_gpu.hpp"
#include "load_quads.hpp"
#include "load_scene.hpp"
#include "load_shapes.hpp"
#include "render_capture.hpp"

namespace renderload::checks {
namespace {

constexpr uint32_t W = 320, H = 180;
constexpr WGPUTextureFormat FORMAT = WGPUTextureFormat_RGBA8Unorm;
using Pixels = std::vector<uint8_t>;

uint32_t different(const Pixels& a, const Pixels& b) {
    if (a.size() != b.size() || a.size() != size_t{4} * W * H) return 0;
    uint32_t count = 0;
    for (size_t i = 0; i < a.size(); i += 4) count += std::equal(&a[i], &a[i] + 4, &b[i]) ? 0u : 1u;
    return count;
}

class Sheet {
public:
    bool init(const GpuContext& gpu) {
        target_ = make_target(gpu.device, W, H, FORMAT);
        return target_ && quads_.init(gpu.device, gpu.queue, FORMAT, 1) && add_layer_texture(quads_, 0) &&
               shapes_.init(gpu, quads_, FORMAT);
    }
    Pixels shoot(const GpuContext& gpu, const ShapeCounts& counts, Dressing dressing, uint32_t tick) {
        bool ok = false;
        submit(gpu, [&](WGPUCommandEncoder enc) {
            ok = shapes_.upload(quads_, counts, dressing, {W, H, tick});
            render_pass(enc, target_.view.get(), nullptr,
                        [&](WGPURenderPassEncoder pass) { ok = shapes_.draw(pass, quads_) && ok; });
        });
        check(ok, "every shape of the load is taken and drawn");
        return capture::readback_rgba(gpu.device, gpu.queue, target_.texture.get(), W, H);
    }
    uint32_t draws() const { return shapes_.draws(); }

private:
    Target target_;
    render::QuadRenderer quads_;
    Shapes shapes_{SCENE_SHAPES};
};

void kind_is_drawn(const GpuContext& gpu, Sheet& sheet, const ShapeCounts& counts, const char* name) {
    const Pixels empty = sheet.shoot(gpu, {}, Dressing::Plain, 0);
    const Pixels plain = sheet.shoot(gpu, counts, Dressing::Plain, 0);
    const Pixels dressed = sheet.shoot(gpu, counts, Dressing::Effect, 0);
    const Pixels half = sheet.shoot(gpu, counts, Dressing::Half, 0);
    const Pixels later = sheet.shoot(gpu, counts, Dressing::Plain, 30);
    std::printf("  %s: %u pixels drawn, %u changed by the effect, %u by half of it, %u by time\n", name,
                different(empty, plain), different(plain, dressed), different(plain, half),
                different(plain, later));
    check(different(empty, plain) > W * H / 50, "a kind of shapes is seen");
    check(different(plain, dressed) > W * H / 50, "the effect is seen on a kind of shapes");
    check(different(plain, half) > 0 && different(half, dressed) > 0, "half of the shapes wear the effect");
    check(different(plain, later) > W * H / 50, "the shapes move");
}

Pixels scene_picture(const GpuContext& gpu, SceneContent content) {
    Scene scene;
    PassTimer no_timer;
    bool ok = scene.init(gpu, W, H, content);
    if (ok) submit(gpu, [&](WGPUCommandEncoder enc) { ok = scene.draw(enc, no_timer, 0); });
    check(ok, "the scene is drawn");
    if (!ok) return {};
    return capture::readback_rgba(gpu.device, gpu.queue, scene.output().texture.get(), W, H);
}

} // namespace

void shapes_are_drawn(const GpuContext& gpu) {
    Sheet sheet;
    const bool ready = sheet.init(gpu);
    check(ready, "the shapes of the load start");
    if (!ready) return;
    kind_is_drawn(gpu, sheet, {20, 0, 0}, "ribbons");
    kind_is_drawn(gpu, sheet, {0, 20, 0}, "fields");
    kind_is_drawn(gpu, sheet, {0, 0, 20}, "meshes");
    sheet.shoot(gpu, SCENE_SHAPES, Dressing::Half, 0);
    check(sheet.draws() == 24, "a scene of shapes takes 24 draws");
    check(different(scene_picture(gpu, SceneContent::Base), scene_picture(gpu, SceneContent::WithShapes)) >
              W * H / 2,
          "the shapes reach the picture of the scene");
}

void effects_are_timed(const GpuContext& gpu) {
    check(time_first_effect(gpu).value_or(0) > 0, "the first effect of a run is timed");
    EffectTimes times;
    check(time_effects(gpu, 2, times) && times.sprites.size() == 2 && times.shapes.size() == 2 &&
              times.shapes_again.size() == 2 && times.next.size() == 2,
          "both kinds of effects are loaded and timed");
    check(times.sprites.percentile(0) > 0 && times.shapes.percentile(0) > 0, "loading an effect takes time");
    render::QuadRenderer quads;
    const EffectSet broken{EffectUse::SpritesAndShapes, std::numeric_limits<float>::quiet_NaN(), 1};
    check(quads.init(gpu.device, gpu.queue, FORMAT, 1) && !add_effects(quads, broken),
          "an effect the card did not accept is refused, not measured as the spare one");
    EffectTimes none;
    check(!time_effects(gpu, 0, none), "no rounds is not a measurement");
}

} // namespace renderload::checks
