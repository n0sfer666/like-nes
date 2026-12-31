#pragma once
#include <webgpu/webgpu.h>

#include <span>
#include <string>

namespace render {

struct ShapeStages {
    WGPUShaderModule module = nullptr;
    const char* vertex = "";
    const char* fragment = "";
    WGPUBlendState blend = {};
    WGPUBindGroupLayout aux = nullptr;
};

struct ShapeProgram {
    ShapeStages stages;
    WGPUBindGroupLayout texture = nullptr;
    WGPUBindGroupLayout own = nullptr;
    std::span<const WGPUVertexBufferLayout> buffers;
};

std::string shape_source(WGPUTextureFormat target);
WGPUBlendState blend_over();
WGPURenderPipeline make_shape_pipeline(WGPUDevice device, WGPUTextureFormat target, const ShapeProgram& program);

struct PlainShapes {
    std::string source;
    const char* vertex = "";
    const char* fragment = "";
    WGPUBindGroupLayout texture = nullptr;
    WGPUBindGroupLayout own = nullptr;
    WGPURenderPipeline (*make)(WGPUDevice, WGPUTextureFormat, const ShapeStages&, WGPUBindGroupLayout,
                               WGPUBindGroupLayout) = nullptr;
};

WGPURenderPipeline make_plain_shapes(WGPUDevice device, WGPUTextureFormat target, const PlainShapes& plain);

} // namespace render
