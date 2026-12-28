#include <cstdlib>
#include <vector>

#include "load_checks.hpp"
#include "load_fullscreen.hpp"
#include "render_capture.hpp"

namespace renderload::checks {

void surface_keeps_the_colors(const GpuContext& gpu) {
    constexpr uint32_t SHADES = 256;
    constexpr const char* RAMP = R"WGSL(
@fragment
fn fs(@location(0) uv: vec2f) -> @location(0) vec4f {
    return vec4f(vec3f(floor(uv.x * 256.0) / 255.0), 1.0);
}
)WGSL";
    const auto run = [&](const char* wgsl, WGPUTextureView source, WGPUTextureFormat format) {
        Target target = make_target(gpu.device, SHADES, 1, format);
        Fullscreen pass;
        const uint32_t textures = source ? 1 : 0;
        if (!target || !pass.init(gpu, wgsl, textures, 0, format)) return Target{};
        const Group group = pass.bind({&source, textures}, nullptr);
        submit(gpu, [&](WGPUCommandEncoder enc) {
            render_pass(enc, target.view.get(), nullptr,
                        [&](WGPURenderPassEncoder p) { pass.draw(p, group.get()); });
        });
        return target;
    };
    const Target ramp = run(RAMP, nullptr, WGPUTextureFormat_RGBA8Unorm);
    for (const WGPUTextureFormat format :
         {WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_RGBA8UnormSrgb}) {
        const Target shown = run(present_fs_wgsl(format), ramp.view.get(), format);
        check(ramp && shown, "the scene reaches the window");
        if (!ramp || !shown) return;
        const std::vector<uint8_t> px =
            capture::readback_rgba(gpu.device, gpu.queue, shown.texture.get(), SHADES, 1);
        bool same = px.size() == size_t{4} * SHADES;
        for (uint32_t i = 0; same && i < SHADES; ++i)
            same = std::abs(static_cast<int>(px[size_t{4} * i]) - static_cast<int>(i)) <= 1;
        check(same, "the window shows the bytes of the scene");
    }
}

} // namespace renderload::checks
