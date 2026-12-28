#include "field_pipeline.hpp"

#include <array>
#include <cstddef>
#include <string>

#include "effect_wgsl.hpp"
#include "field_types.hpp"
#include "field_wgsl.hpp"
#include "gpu_util.hpp"
#include "quad_gpu.hpp"
#include "quad_wgsl.hpp"

namespace render {
namespace {

std::array<WGPUVertexAttribute, 7> shape_attributes() {
    return {{{WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, place), 0},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, bounds), 1},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, scale), 2},
             {WGPUVertexFormat_Uint32x4, offsetof(ShapeInstance, first), 3},
             {WGPUVertexFormat_Uint32x2, offsetof(ShapeInstance, rgba), 4},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, axis), 5},
             {WGPUVertexFormat_Float32x4, offsetof(ShapeInstance, texels), 6}}};
}

std::string field_source(bool srgb) {
    return std::string(QUAD_PLACE_WGSL) + QUAD_SOURCE_WGSL +
           (srgb ? mat::detail::EFFECT_SRGB_WGSL : mat::detail::EFFECT_UNORM_WGSL) +
           mat::detail::EFFECT_RESULT_WGSL + FIELD_DISTANCE_WGSL + FIELD_GRAIN_WGSL + FIELD_SHAPE_WGSL;
}

} // namespace

WGPUBindGroupLayout make_field_layout(WGPUDevice device) {
    WGPUBindGroupLayoutEntry e[2] = {};
    e[0].binding = 0;
    e[0].visibility = WGPUShaderStage_Vertex;
    e[0].buffer.type = WGPUBufferBindingType_Uniform;
    e[0].buffer.minBindingSize = 16;
    e[1].binding = 1;
    e[1].visibility = WGPUShaderStage_Fragment;
    e[1].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    e[1].buffer.minBindingSize = sizeof(FieldCell);
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = 2;
    d.entries = e;
    return wgpuDeviceCreateBindGroupLayout(device, &d);
}

WGPURenderPipeline make_field_pipeline(WGPUDevice device, WGPUTextureFormat target,
                                       WGPUBindGroupLayout texture, WGPUBindGroupLayout field) {
    const WGPUBindGroupLayout groups[2] = {texture, field};
    WGPUPipelineLayoutDescriptor pld = {};
    pld.bindGroupLayoutCount = 2;
    pld.bindGroupLayouts = groups;
    WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &pld);
    WGPUShaderModule module = make_shader(device, field_source(srgb_format(target)).c_str());

    const std::array<WGPUVertexAttribute, 7> attributes = shape_attributes();
    WGPUVertexBufferLayout shapes = {};
    shapes.arrayStride = sizeof(ShapeInstance);
    shapes.stepMode = WGPUVertexStepMode_Instance;
    shapes.attributeCount = attributes.size();
    shapes.attributes = attributes.data();

    const WGPUBlendComponent over = {WGPUBlendOperation_Add, WGPUBlendFactor_One,
                                     WGPUBlendFactor_OneMinusSrcAlpha};
    const WGPUBlendState blend = {over, over};
    WGPUColorTargetState color = {};
    color.format = target;
    color.blend = &blend;
    color.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fragment = {};
    fragment.module = module;
    fragment.entryPoint = "shape_fragment";
    fragment.targetCount = 1;
    fragment.targets = &color;

    WGPURenderPipelineDescriptor rp = {};
    rp.layout = layout;
    rp.vertex.module = module;
    rp.vertex.entryPoint = "shape_vertex";
    rp.vertex.bufferCount = 1;
    rp.vertex.buffers = &shapes;
    rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    rp.primitive.cullMode = WGPUCullMode_None;
    rp.multisample.count = 1;
    rp.multisample.mask = 0xFFFFFFFF;
    rp.fragment = &fragment;
    WGPURenderPipeline pipeline = wgpuDeviceCreateRenderPipeline(device, &rp);

    wgpuShaderModuleRelease(module);
    wgpuPipelineLayoutRelease(layout);
    return pipeline;
}

} // namespace render
