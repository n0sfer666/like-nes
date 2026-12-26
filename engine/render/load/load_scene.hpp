#pragma once
#include <array>
#include <vector>

#include "light_pass.hpp"
#include "load_blur.hpp"
#include "load_quads.hpp"

namespace renderload {

class Scene {
public:
    static constexpr std::array<const char*, 8> PASSES = {
        "far layers", "far blur x", "far blur y", "near layers, sprites",
        "light",      "glow blur x", "glow blur y", "composite"};

    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    ~Scene() { light_.shutdown(); }

    bool init(const GpuContext& gpu, uint32_t w, uint32_t h);
    bool draw(WGPUCommandEncoder enc, PassTimer& timer, uint32_t tick);
    const Target& output() const { return output_; }
    uint32_t lights() const { return light_.lights(); }

private:
    bool init_light(const GpuContext& gpu);

    uint32_t w_ = 0, h_ = 0;
    render::QuadRenderer quads_;
    lightgfx::Pass light_;
    Target far_, near_, lit_, output_;
    Blur far_blur_, glow_blur_;
    Fullscreen copy_, composite_;
    Group far_group_, composite_group_;
};

} // namespace renderload
