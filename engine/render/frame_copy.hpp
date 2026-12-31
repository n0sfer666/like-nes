#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>

namespace render {

class FrameCopy {
public:
    FrameCopy() = default;
    FrameCopy(const FrameCopy&) = delete;
    FrameCopy& operator=(const FrameCopy&) = delete;
    ~FrameCopy() { shutdown(); }

    void init(WGPUDevice device);
    void shutdown();
    WGPUTextureView take(WGPUCommandEncoder encoder, WGPUTexture frame);

private:
    bool fits(WGPUTexture frame) const;
    void drop();

    WGPUDevice device_ = nullptr;
    WGPUTexture texture_ = nullptr;
    WGPUTextureView view_ = nullptr;
};

} // namespace render
