#include "shape_pipeline.hpp"

#include "effect_wgsl.hpp"
#include "gpu_util.hpp"
#include "quad_gpu.hpp"
#include "quad_wgsl.hpp"
#include "shape_wgsl.hpp"

namespace render {

std::string shape_source(WGPUTextureFormat target) {
    return std::string(QUAD_PLACE_WGSL) + QUAD_SOURCE_WGSL +
           (srgb_format(target) ? mat::detail::EFFECT_SRGB_WGSL : mat::detail::EFFECT_UNORM_WGSL) +
           mat::detail::EFFECT_RESULT_WGSL + SHAPE_SCREEN_WGSL + SHAPE_PAINT_WGSL + SHAPE_GRAIN_WGSL;
}

WGPURenderPipeline make_shape_pipeline(WGPUDevice device, WGPUTextureFormat target, const ShapeProgram& program) {
    WGPUPipelineLayoutDescriptor pld = {};
    pld.bindGroupLayoutCount = program.groups.size();
    pld.bindGroupLayouts = program.groups.data();
    WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &pld);
    WGPUShaderModule module = make_shader(device, program.source.c_str());

    const WGPUBlendComponent over = {WGPUBlendOperation_Add, WGPUBlendFactor_One,
                                     WGPUBlendFactor_OneMinusSrcAlpha};
    const WGPUBlendState blend = {over, over};
    WGPUColorTargetState color = {};
    color.format = target;
    color.blend = &blend;
    color.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fragment = {};
    fragment.module = module;
    fragment.entryPoint = program.fragment;
    fragment.targetCount = 1;
    fragment.targets = &color;

    WGPURenderPipelineDescriptor rp = {};
    rp.layout = layout;
    rp.vertex.module = module;
    rp.vertex.entryPoint = program.vertex;
    rp.vertex.bufferCount = program.buffers.size();
    rp.vertex.buffers = program.buffers.data();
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
