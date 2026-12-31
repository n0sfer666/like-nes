#include "wave.hpp"

#include "scene.hpp"

namespace {

constexpr const char* WAVE_WGSL = R"(
@group(0) @binding(0) var frame: texture_2d<f32>;

@vertex fn vs(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
    let corner = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
    return vec4f(corner * 2.0 - 1.0, 0.0, 1.0);
}

@fragment fn fs(@builtin(position) at: vec4f) -> @location(0) vec4f {
    let shift = i32(round(8.0 * sin(at.y * 6.2831853 / 64.0)));
    let last = vec2i(textureDimensions(frame)) - 1;
    return textureLoad(frame, clamp(vec2i(at.xy) + vec2i(shift, 0), vec2i(0), last), 0);
}
)";

WGPUShaderModule compile(WGPUDevice device, const char* code) {
    WGPUShaderModuleWGSLDescriptor source = {};
    source.chain.sType = WGPUSType_ShaderModuleWGSLDescriptor;
    source.code = code;
    WGPUShaderModuleDescriptor desc = {};
    desc.nextInChain = &source.chain;
    return wgpuDeviceCreateShaderModule(device, &desc);
}

} // namespace

Wave::Wave(const GpuContext& gpu, WGPUTextureFormat format) : device_(gpu.device) {
    WGPUShaderModule shader = compile(device_, WAVE_WGSL);
    WGPUColorTargetState color = {};
    color.format = format;
    color.writeMask = WGPUColorWriteMask_All;
    WGPUFragmentState fragment = {};
    fragment.module = shader;
    fragment.entryPoint = "fs";
    fragment.targetCount = 1;
    fragment.targets = &color;
    WGPURenderPipelineDescriptor desc = {};
    desc.vertex.module = shader;
    desc.vertex.entryPoint = "vs";
    desc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    desc.multisample.count = 1;
    desc.multisample.mask = 0xffffffffu;
    desc.fragment = &fragment;
    pipeline_ = wgpuDeviceCreateRenderPipeline(device_, &desc);
    layout_ = wgpuRenderPipelineGetBindGroupLayout(pipeline_, 0);
    wgpuShaderModuleRelease(shader);
}

Wave::~Wave() {
    wgpuBindGroupLayoutRelease(layout_);
    wgpuRenderPipelineRelease(pipeline_);
}

// docs:begin(wave)
void Wave::draw(const render::PassContext& context) const {
    WGPUBindGroupEntry frame = {};
    frame.textureView = context.frame;
    WGPUBindGroupDescriptor desc = {};
    desc.layout = layout_;
    desc.entryCount = 1;
    desc.entries = &frame;
    WGPUBindGroup group = wgpuDeviceCreateBindGroup(device_, &desc);

    WGPURenderPassEncoder pass = context.begin();
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, group, 0, nullptr);
    wgpuRenderPassEncoderSetScissorRect(pass, CELL * 3, 0, CELL, CELL);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
    wgpuBindGroupRelease(group);
}
// docs:end(wave)
