#include "pipeline.hpp"

#include <array>

#include "material_table.hpp"
#include "quad_gpu.hpp"
#include "quad_types.hpp"

namespace mat::detail {

WGPUBlendState blend_state(uint8_t blend) {
    WGPUBlendState out = {};
    out.color.operation = WGPUBlendOperation_Add;
    out.alpha.operation = WGPUBlendOperation_Add;
    out.alpha.srcFactor = WGPUBlendFactor_One;
    out.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
    switch (static_cast<Blend>(blend)) {
        case Blend::Alpha:
            out.color.srcFactor = WGPUBlendFactor_One;
            out.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
            break;
        case Blend::Additive:
            out.color.srcFactor = WGPUBlendFactor_One;
            out.color.dstFactor = WGPUBlendFactor_One;
            out.alpha.dstFactor = WGPUBlendFactor_One;
            break;
        case Blend::Opaque:
        default:
            out.color.srcFactor = WGPUBlendFactor_One;
            out.color.dstFactor = WGPUBlendFactor_Zero;
            out.alpha.dstFactor = WGPUBlendFactor_Zero;
            break;
    }
    return out;
}

WGPUBindGroupLayout make_aux_layout(WGPUDevice device) {
    WGPUBindGroupLayoutEntry e = {};
    e.binding = 0;
    e.visibility = WGPUShaderStage_Fragment;
    e.texture.sampleType = WGPUTextureSampleType_Float;
    e.texture.viewDimension = WGPUTextureViewDimension_2D;
    WGPUBindGroupLayoutDescriptor d = {};
    d.entryCount = 1;
    d.entries = &e;
    return wgpuDeviceCreateBindGroupLayout(device, &d);
}

WGPUPipelineLayout make_effect_layout(WGPUDevice device, WGPUBindGroupLayout aux) {
    const WGPUBindGroupLayout quad = render::make_quad_layout(device);
    const WGPUBindGroupLayout groups[2] = {quad, aux};
    WGPUPipelineLayoutDescriptor d = {};
    d.bindGroupLayoutCount = 2;
    d.bindGroupLayouts = groups;
    const WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &d);
    wgpuBindGroupLayoutRelease(quad);
    return layout;
}

WGPUShaderModule make_module(WGPUDevice device, const char* wgsl) {
    WGPUShaderModuleWGSLDescriptor desc = {};
    desc.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
    desc.code = wgsl;
    WGPUShaderModuleDescriptor sd = {};
    sd.nextInChain = &desc.chain;
    return wgpuDeviceCreateShaderModule(device, &sd);
}

WGPURenderPipeline make_pipeline(WGPUDevice device, WGPUPipelineLayout layout,
                                 WGPUShaderModule module, const char* entry, uint8_t blend,
                                 const render::PassFormat& target) {
    const std::array<WGPUVertexAttribute, 5> quad = render::quad_attributes();
    WGPUVertexAttribute params[2] = {};
    params[0].format = WGPUVertexFormat_Float32x4; params[0].offset = 0;  params[0].shaderLocation = 5;
    params[1].format = WGPUVertexFormat_Float32x4; params[1].offset = 16; params[1].shaderLocation = 6;
    static_assert(sizeof(render::QuadParams) == PARAM_BLOCK_FLOATS * sizeof(float));

    WGPUVertexBufferLayout vbl[2] = {};
    vbl[0].arrayStride = sizeof(render::Quad); vbl[0].stepMode = WGPUVertexStepMode_Instance;
    vbl[0].attributeCount = quad.size(); vbl[0].attributes = quad.data();
    vbl[1].arrayStride = sizeof(render::QuadParams); vbl[1].stepMode = WGPUVertexStepMode_Instance;
    vbl[1].attributeCount = 2; vbl[1].attributes = params;

    const WGPUBlendState bs = blend_state(blend);
    WGPUColorTargetState ct = {};
    ct.format = target.color; ct.blend = &bs; ct.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fs = {};
    fs.module = module; fs.entryPoint = entry; fs.targetCount = 1; fs.targets = &ct;

    const WGPUDepthStencilState depth = render::depth_state(target, render::DepthUse::Test);
    WGPURenderPipelineDescriptor rp = {};
    rp.layout = layout;
    rp.vertex.module = module; rp.vertex.entryPoint = "quad_vertex";
    rp.vertex.bufferCount = 2; rp.vertex.buffers = vbl;
    rp.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    rp.primitive.cullMode = WGPUCullMode_None;
    rp.multisample.count = 1; rp.multisample.mask = 0xFFFFFFFF;
    rp.fragment = &fs;
    rp.depthStencil = target.deep() ? &depth : nullptr;
    return wgpuDeviceCreateRenderPipeline(device, &rp);
}

const char* fallback_wgsl() {
    return R"(
fn fs_fallback(s: Sprite) -> vec4<f32> {
    let uv = (s.texel - s.cell.xy) / s.cell.zw;
    let checker = (floor(uv.x * 8.0) + floor(uv.y * 8.0)) % 2.0;
    return vec4<f32>(1.0, checker * 0.4, 1.0, 1.0);
}
)";
}

} // namespace mat::detail
