#pragma once

#include <cstdint>
#include <vector>

#include <webgpu/webgpu.h>

#include "pilot_session.hpp"
#include "gpu.hpp"
#include "quad_batch.hpp"
#include "surface_frame.hpp"

struct GLFWwindow;

namespace pilot {

class DesktopRenderer {
public:
    bool init(WGPUSurface surface, GpuContext& gpu, uint32_t width, uint32_t height);
    bool draw(GLFWwindow* window, GpuContext& gpu, Session& game, bool boxes);
    void shutdown();

private:
    bool draw_current(GpuContext& gpu, Session& game, bool boxes);

    render::QuadRenderer renderer_;
    SurfaceSpec surface_{};
    std::vector<DrawRect> rects_;
    std::vector<render::Quad> quads_;
    bool warned_ = false;
};

} // namespace pilot
