#include "shape_pipeline.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>

#include "effect_wgsl.hpp"
#include "gpu_util.hpp"
#include "quad_gpu.hpp"
#include "quad_wgsl.hpp"
#include "shape_effect_types.hpp"
#include "shape_wgsl.hpp"

namespace render {

std::string shape_source(WGPUTextureFormat target) {
    return std::string(QUAD_PLACE_WGSL) + QUAD_SOURCE_WGSL +
           (srgb_format(target) ? mat::detail::EFFECT_SRGB_WGSL : mat::detail::EFFECT_UNORM_WGSL) +
           mat::detail::EFFECT_RESULT_WGSL + SHAPE_SCREEN_WGSL + SHAPE_PAINT_WGSL + SHAPE_GRAIN_WGSL;
}

WGPUBlendState blend_over() {
    const WGPUBlendComponent over = {WGPUBlendOperation_Add, WGPUBlendFactor_One,
                                     WGPUBlendFactor_OneMinusSrcAlpha};
    return {over, over};
}

namespace {

StencilUse stencil_of(ShapeLayer layer) {
    switch (layer) {
        case ShapeLayer::Once: return StencilUse::Once;
        case ShapeLayer::Erase: return StencilUse::Erase;
        default: return StencilUse::Leave;
    }
}

} // namespace

WGPURenderPipeline make_shape_pipeline(WGPUDevice device, const PassFormat& target, const ShapeProgram& program) {
    const ShapeStages& stages = program.stages;
    const bool effect = stages.aux != nullptr, middle = stages.layer == ShapeLayer::Middle,
               erase = stages.layer == ShapeLayer::Erase;
    const WGPUBindGroupLayout groups[3] = {program.texture, program.own, stages.aux};
    WGPUPipelineLayoutDescriptor pld = {};
    pld.bindGroupLayoutCount = effect ? 3 : 2;
    pld.bindGroupLayouts = groups;
    WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &pld);

    WGPUColorTargetState color = {};
    color.format = target.color;
    color.blend = middle || erase ? nullptr : &stages.blend;
    color.writeMask = erase ? WGPUColorWriteMask_None : WGPUColorWriteMask_All;
    WGPUFragmentState fragment = {};
    fragment.module = stages.module;
    fragment.entryPoint = stages.fragment;
    fragment.targetCount = 1;
    fragment.targets = &color;

    const WGPUVertexAttribute extra[] = {{WGPUVertexFormat_Float32x4, offsetof(ShapeEffect, box), 9},
                                         {WGPUVertexFormat_Float32x4, offsetof(ShapeEffect, params), 10},
                                         {WGPUVertexFormat_Float32x4, offsetof(ShapeEffect, params) + 16, 11}};
    std::array<WGPUVertexBufferLayout, 3> buffers = {};
    std::copy(program.buffers.begin(), program.buffers.end(), buffers.begin());
    WGPUVertexBufferLayout& last = buffers[program.buffers.size()];
    last.arrayStride = sizeof(ShapeEffect);
    last.stepMode = WGPUVertexStepMode_Instance;
    last.attributeCount = std::size(extra);
    last.attributes = extra;

    const WGPUDepthStencilState depth =
        depth_state(target, middle ? DepthUse::Write : DepthUse::Test, stencil_of(stages.layer));
    WGPURenderPipelineDescriptor rp = {};
    rp.layout = layout;
    rp.vertex.module = stages.module;
    rp.vertex.entryPoint = stages.vertex;
    rp.vertex.bufferCount = program.buffers.size() + (effect && program.effect_buffer ? 1 : 0);
    rp.vertex.buffers = buffers.data();
    rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    rp.primitive.cullMode = WGPUCullMode_None;
    rp.multisample.count = 1;
    rp.multisample.mask = 0xFFFFFFFF;
    rp.fragment = &fragment;
    rp.depthStencil = target.deep() ? &depth : nullptr;
    WGPURenderPipeline pipeline = wgpuDeviceCreateRenderPipeline(device, &rp);
    wgpuPipelineLayoutRelease(layout);
    return pipeline;
}

WGPURenderPipeline make_plain_shapes(WGPUDevice device, const PassFormat& target, const PlainShapes& plain) {
    ShapeStages stages;
    stages.module = make_shader(device, (shape_source(target.color) + plain.source).c_str());
    stages.vertex = plain.vertex;
    stages.fragment = plain.fragment;
    stages.blend = blend_over();
    stages.layer = plain.layer;
    WGPURenderPipeline pipeline = plain.make(device, target, stages, plain.texture, plain.own);
    wgpuShaderModuleRelease(stages.module);
    return pipeline;
}

} // namespace render
