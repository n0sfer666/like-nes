#pragma once
#include <webgpu/webgpu.h>

#include <span>
#include <string>

namespace render {

struct ShapeProgram {
    std::string source;
    const char* vertex = "";
    const char* fragment = "";
    std::span<const WGPUBindGroupLayout> groups;
    std::span<const WGPUVertexBufferLayout> buffers;
};

std::string shape_source(WGPUTextureFormat target);
WGPURenderPipeline make_shape_pipeline(WGPUDevice device, WGPUTextureFormat target, const ShapeProgram& program);

} // namespace render
