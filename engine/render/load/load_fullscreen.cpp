#include "load_fullscreen.hpp"

#include <vector>

#include "gpu_util.hpp"
#include "quad_batch.hpp"
#include "renderer_internal.hpp"

namespace renderload {

bool Fullscreen::init(const GpuContext& gpu, const char* fragment_wgsl, uint32_t textures,
                      size_t uniform_bytes, WGPUTextureFormat target) {
    device_ = gpu.device;
    uniform_bytes_ = uniform_bytes;
    WGPUSamplerDescriptor sd = {};
    sd.addressModeU = sd.addressModeV = sd.addressModeW = WGPUAddressMode_ClampToEdge;
    sd.magFilter = sd.minFilter = WGPUFilterMode_Linear;
    sd.maxAnisotropy = 1;
    sampler_.reset(wgpuDeviceCreateSampler(device_, &sd));

    std::vector<WGPUBindGroupLayoutEntry> entries;
    const auto add = [&entries]() -> WGPUBindGroupLayoutEntry& {
        WGPUBindGroupLayoutEntry e = {};
        e.binding = static_cast<uint32_t>(entries.size());
        e.visibility = WGPUShaderStage_Fragment;
        return entries.emplace_back(e);
    };
    add().sampler.type = WGPUSamplerBindingType_Filtering;
    for (uint32_t i = 0; i < textures; ++i) {
        WGPUBindGroupLayoutEntry& e = add();
        e.texture.sampleType = WGPUTextureSampleType_Float;
        e.texture.viewDimension = WGPUTextureViewDimension_2D;
    }
    if (uniform_bytes != 0) {
        WGPUBindGroupLayoutEntry& e = add();
        e.buffer.type = WGPUBufferBindingType_Uniform;
        e.buffer.minBindingSize = uniform_bytes;
    }
    WGPUBindGroupLayoutDescriptor ld = {};
    ld.entryCount = entries.size();
    ld.entries = entries.data();
    layout_.reset(wgpuDeviceCreateBindGroupLayout(device_, &ld));

    const Own<WGPUShaderModuleImpl> shader(make_shader(device_, fragment_wgsl));
    if (!sampler_ || !layout_ || !shader) return false;
    pipeline_.reset(make_fullscreen_pipe(device_, layout_.get(), shader.get(), target));
    return pipeline_ != nullptr;
}

Group Fullscreen::bind(std::span<const WGPUTextureView> textures, WGPUBuffer uniform) const {
    std::vector<WGPUBindGroupEntry> entries(1);
    entries[0].sampler = sampler_.get();
    for (WGPUTextureView view : textures) entries.emplace_back().textureView = view;
    if (uniform) {
        WGPUBindGroupEntry& e = entries.emplace_back();
        e.buffer = uniform;
        e.size = uniform_bytes_;
    }
    for (size_t i = 0; i < entries.size(); ++i) entries[i].binding = static_cast<uint32_t>(i);
    WGPUBindGroupDescriptor gd = {};
    gd.layout = layout_.get();
    gd.entryCount = entries.size();
    gd.entries = entries.data();
    return Group(wgpuDeviceCreateBindGroup(device_, &gd));
}

void Fullscreen::draw(WGPURenderPassEncoder pass, WGPUBindGroup group) const {
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_.get());
    wgpuRenderPassEncoderSetBindGroup(pass, 0, group, 0, nullptr);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
}

const char* copy_fs_wgsl() {
    return R"WGSL(
@group(0) @binding(0) var samp: sampler;
@group(0) @binding(1) var srcTex: texture_2d<f32>;

@fragment
fn fs(@location(0) uv: vec2f) -> @location(0) vec4f {
    return vec4f(textureSample(srcTex, samp, uv).rgb, 1.0);
}
)WGSL";
}

const char* present_fs_wgsl(WGPUTextureFormat surface) {
    if (!render::quad_target_srgb(surface)) return copy_fs_wgsl();
    return R"WGSL(
@group(0) @binding(0) var samp: sampler;
@group(0) @binding(1) var srcTex: texture_2d<f32>;

@fragment
fn fs(@location(0) uv: vec2f) -> @location(0) vec4f {
    let c = textureSample(srcTex, samp, uv).rgb;
    let linear = select(pow((c + 0.055) / 1.055, vec3f(2.4)), c / 12.92, c <= vec3f(0.04045));
    return vec4f(linear, 1.0);
}
)WGSL";
}

} // namespace renderload
