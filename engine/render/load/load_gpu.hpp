#pragma once
#include <webgpu/webgpu.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

#include "gpu.hpp"

namespace renderload {

struct Release {
    void operator()(WGPUTextureImpl* p) const { wgpuTextureRelease(p); }
    void operator()(WGPUTextureViewImpl* p) const { wgpuTextureViewRelease(p); }
    void operator()(WGPUBufferImpl* p) const { wgpuBufferRelease(p); }
    void operator()(WGPUBindGroupImpl* p) const { wgpuBindGroupRelease(p); }
    void operator()(WGPUBindGroupLayoutImpl* p) const { wgpuBindGroupLayoutRelease(p); }
    void operator()(WGPUPipelineLayoutImpl* p) const { wgpuPipelineLayoutRelease(p); }
    void operator()(WGPURenderPipelineImpl* p) const { wgpuRenderPipelineRelease(p); }
    void operator()(WGPUShaderModuleImpl* p) const { wgpuShaderModuleRelease(p); }
    void operator()(WGPUSamplerImpl* p) const { wgpuSamplerRelease(p); }
};

template <class Impl>
using Own = std::unique_ptr<Impl, Release>;

using Texture = Own<WGPUTextureImpl>;
using View = Own<WGPUTextureViewImpl>;
using Buffer = Own<WGPUBufferImpl>;
using Group = Own<WGPUBindGroupImpl>;
using Layout = Own<WGPUBindGroupLayoutImpl>;
using Pipeline = Own<WGPURenderPipelineImpl>;
using Sampler = Own<WGPUSamplerImpl>;

struct Target {
    Texture texture;
    View view;
    explicit operator bool() const { return texture && view; }
};

Target make_target(WGPUDevice device, uint32_t w, uint32_t h, WGPUTextureFormat format);
Buffer make_filled_buffer(const GpuContext& gpu, WGPUBufferUsageFlags usage, const void* data,
                          size_t bytes);

using RecordPass = std::function<void(WGPURenderPassEncoder)>;
using RecordFrame = std::function<void(WGPUCommandEncoder)>;

void render_pass(WGPUCommandEncoder enc, WGPUTextureView target,
                 const WGPURenderPassTimestampWrites* stamp, const RecordPass& record);
void submit(const GpuContext& gpu, const RecordFrame& record);

} // namespace renderload
