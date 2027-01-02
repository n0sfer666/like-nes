#pragma once
#include <webgpu/webgpu.h>

#include <span>
#include <string>

#include "pass_format.hpp"

namespace render {

enum class ShapeLayer { Blended, Middle, Once, Erase };

struct ShapeStages {
    WGPUShaderModule module = nullptr;
    const char* vertex = "";
    const char* fragment = "";
    WGPUBlendState blend = {};
    WGPUBindGroupLayout aux = nullptr;
    ShapeLayer layer = ShapeLayer::Blended;
};

struct ShapeProgram {
    ShapeStages stages;
    WGPUBindGroupLayout texture = nullptr;
    WGPUBindGroupLayout own = nullptr;
    std::span<const WGPUVertexBufferLayout> buffers;
    bool effect_buffer = true;
};

std::string shape_source(WGPUTextureFormat target);
WGPUBlendState blend_over();
WGPURenderPipeline make_shape_pipeline(WGPUDevice device, const PassFormat& target, const ShapeProgram& program);

struct PlainShapes {
    std::string source;
    const char* vertex = "";
    const char* fragment = "";
    WGPUBindGroupLayout texture = nullptr;
    WGPUBindGroupLayout own = nullptr;
    WGPURenderPipeline (*make)(WGPUDevice, const PassFormat&, const ShapeStages&, WGPUBindGroupLayout,
                               WGPUBindGroupLayout) = nullptr;
    ShapeLayer layer = ShapeLayer::Blended;
};

WGPURenderPipeline make_plain_shapes(WGPUDevice device, const PassFormat& target, const PlainShapes& plain);

} // namespace render
