#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "pass_golden.hpp"

namespace pass_golden {

bool started(render::PassTimer& timer, const GpuContext& gpu, uint32_t room);
std::string names(const render::PassTimer& timer);

struct Film {
    Film(const GpuContext& gpu, const mesh_golden::Baked& baked);

    void record(WGPUCommandEncoder encoder, render::PassTimer* timer);
    void record_by_hand(WGPUCommandEncoder encoder);
    void shoot(render::PassTimer* timer);

    render::PassFormat format;
    std::unique_ptr<Scene> scene;
    Canvas canvas;
    Invert invert;
    render::FrameCopy copy;
    std::vector<render::GamePass> passes;
    bool ready = false;

private:
    bool fill();
    void draw_part(WGPUCommandEncoder encoder, WGPULoadOp load, uint32_t run) const;
};

} // namespace pass_golden
