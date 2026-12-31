#pragma once
#include <webgpu/webgpu.h>

namespace render {

struct PassFormat {
    WGPUTextureFormat color = WGPUTextureFormat_RGBA8Unorm;
    WGPUTextureFormat depth = WGPUTextureFormat_Undefined;

    PassFormat() = default;
    PassFormat(WGPUTextureFormat c, WGPUTextureFormat d = WGPUTextureFormat_Undefined) : color(c), depth(d) {}

    bool deep() const { return depth != WGPUTextureFormat_Undefined; }
};

enum class DepthUse { Test, Write };

inline WGPUDepthStencilState depth_state(const PassFormat& target, DepthUse use) {
    WGPUDepthStencilState s = {};
    s.format = target.depth;
    s.depthWriteEnabled = use == DepthUse::Write;
    s.depthCompare = WGPUCompareFunction_Less;
    s.stencilFront.compare = s.stencilBack.compare = WGPUCompareFunction_Always;
    return s;
}

} // namespace render
