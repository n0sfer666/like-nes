#pragma once
#include <webgpu/webgpu.h>

namespace render {

struct PassFormat {
    WGPUTextureFormat color = WGPUTextureFormat_RGBA8Unorm;
    WGPUTextureFormat depth = WGPUTextureFormat_Undefined;

    PassFormat() = default;
    PassFormat(WGPUTextureFormat c, WGPUTextureFormat d = WGPUTextureFormat_Undefined) : color(c), depth(d) {}

    bool deep() const { return depth != WGPUTextureFormat_Undefined; }
    bool stencilled() const {
        return depth == WGPUTextureFormat_Depth24PlusStencil8 || depth == WGPUTextureFormat_Depth32FloatStencil8;
    }
};

enum class DepthUse { Test, Write };
enum class StencilUse { Leave, Once, Erase };

inline WGPUStencilFaceState stencil_face(StencilUse use) {
    WGPUStencilFaceState s = {};
    s.compare = use == StencilUse::Once ? WGPUCompareFunction_NotEqual : WGPUCompareFunction_Always;
    if (use == StencilUse::Once) s.passOp = WGPUStencilOperation_Replace;
    if (use == StencilUse::Erase) s.passOp = WGPUStencilOperation_Zero;
    return s;
}

inline WGPUDepthStencilState depth_state(const PassFormat& target, DepthUse use,
                                         StencilUse stencil = StencilUse::Leave) {
    WGPUDepthStencilState s = {};
    s.format = target.depth;
    s.depthWriteEnabled = use == DepthUse::Write;
    s.depthCompare = WGPUCompareFunction_Less;
    s.stencilFront = s.stencilBack = stencil_face(stencil);
    s.stencilReadMask = s.stencilWriteMask = stencil == StencilUse::Leave ? 0u : 0xffu;
    return s;
}

} // namespace render
