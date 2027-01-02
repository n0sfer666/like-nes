#pragma once
#include <array>
#include <memory>
#include <vector>

#include "light_pass.hpp"
#include "load_blur.hpp"
#include "load_quads.hpp"
#include "load_shapes.hpp"

namespace renderload {

inline constexpr uint32_t SCENE_LIGHTS = 5;

enum class SceneContent { Base, WithShapes };

class Scene {
public:
    static constexpr std::array<const char*, 8> PASSES = {
        "far layers", "far blur x", "far blur y", "near layers, sprites",
        "light",      "glow blur x", "glow blur y", "composite"};

    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    ~Scene() { light_.shutdown(); }

    bool init(const GpuContext& gpu, uint32_t w, uint32_t h, SceneContent content);
    bool draw(WGPUCommandEncoder enc, PassTimer& timer, uint32_t tick);
    const Target& output() const { return output_; }
    uint32_t lights() const { return light_.lights(); }
    uint32_t shape_draws() const { return shapes_ ? shapes_->draws() : 0; }

private:
    bool init_light(const GpuContext& gpu);

    uint32_t w_ = 0, h_ = 0;
    render::QuadRenderer quads_;
    std::unique_ptr<Shapes> shapes_;
    lightgfx::Pass light_;
    Target far_, near_, lit_, output_;
    Blur far_blur_, glow_blur_;
    Fullscreen copy_, composite_;
    Group far_group_, composite_group_;
};

} // namespace renderload
