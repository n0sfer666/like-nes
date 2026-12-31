#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "draw_frame.hpp"
#include "gpu.hpp"

class Target {
public:
    Target(const GpuContext& gpu, const render::PassFormat& format, uint32_t width, uint32_t height);
    Target(const Target&) = delete;
    Target& operator=(const Target&) = delete;
    ~Target();

    render::FrameTarget frame() const;
    void submit(const std::function<void(WGPUCommandEncoder)>& record) const;
    std::vector<uint8_t> read() const;

private:
    const GpuContext& gpu_;
    uint32_t width_, height_;
    WGPUTexture color_ = nullptr, depth_ = nullptr;
    WGPUTextureView color_view_ = nullptr, depth_view_ = nullptr;
};
