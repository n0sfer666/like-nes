#pragma once
#include <span>

#include "load_gpu.hpp"

namespace renderload {

class Fullscreen {
public:
    bool init(const GpuContext& gpu, const char* fragment_wgsl, uint32_t textures,
              size_t uniform_bytes, WGPUTextureFormat target);
    Group bind(std::span<const WGPUTextureView> textures, WGPUBuffer uniform) const;
    void draw(WGPURenderPassEncoder pass, WGPUBindGroup group) const;

private:
    WGPUDevice device_ = nullptr;
    size_t uniform_bytes_ = 0;
    Sampler sampler_;
    Layout layout_;
    Pipeline pipeline_;
};

const char* copy_fs_wgsl();
const char* present_fs_wgsl(WGPUTextureFormat surface);

} // namespace renderload
