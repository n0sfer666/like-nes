#pragma once
#include "load_fullscreen.hpp"
#include "pass_timer.hpp"

namespace renderload {

using render::PassTimer;

class Blur {
public:
    static constexpr uint32_t PASSES = 2;

    bool init(const GpuContext& gpu, WGPUTextureView source, uint32_t w, uint32_t h);
    void draw(WGPUCommandEncoder enc, PassTimer& timer) const;
    WGPUTextureView output() const { return vertical_.view.get(); }

private:
    Fullscreen pass_;
    Target horizontal_, vertical_;
    Buffer step_x_, step_y_;
    Group from_source_, from_horizontal_;
};

} // namespace renderload
