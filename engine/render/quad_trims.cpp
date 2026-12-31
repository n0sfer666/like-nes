#include "quad_trims.hpp"

#include "quad_pipeline.hpp"

namespace render {

QuadTrims::~QuadTrims() {
    if (group_) wgpuBindGroupRelease(group_);
    if (trims_) wgpuBufferRelease(trims_);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    if (layout_) wgpuBindGroupLayoutRelease(layout_);
}

bool QuadTrims::init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, WGPUBindGroupLayout texture,
                     uint32_t capacity, std::span<const QuadTrim> trims) {
    ahead_.assign(std::size_t{capacity} + 1, {});
    textures_.reserve(trims.size());
    for (const QuadTrim& t : trims) textures_.push_back(t.texture[0]);
    WGPUBindGroupLayoutEntry e = {};
    e.binding = 0;
    e.visibility = WGPUShaderStage_Vertex;
    e.buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    e.buffer.minBindingSize = sizeof(QuadTrim);
    WGPUBindGroupLayoutDescriptor ld = {};
    ld.entryCount = 1;
    ld.entries = &e;
    layout_ = wgpuDeviceCreateBindGroupLayout(device, &ld);
    WGPUBufferDescriptor bd = {};
    bd.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst;
    bd.size = trims.size_bytes();
    trims_ = wgpuDeviceCreateBuffer(device, &bd);
    if (!layout_ || !trims_) return false;
    wgpuQueueWriteBuffer(queue, trims_, 0, trims.data(), trims.size_bytes());
    WGPUBindGroupEntry b = {};
    b.binding = 0;
    b.buffer = trims_;
    b.size = trims.size_bytes();
    WGPUBindGroupDescriptor gd = {};
    gd.layout = layout_;
    gd.entryCount = 1;
    gd.entries = &b;
    group_ = wgpuDeviceCreateBindGroup(device, &gd);
    pipeline_ = make_quad_pipeline(device, target, texture, layout_);
    return group_ && pipeline_;
}

void QuadTrims::upload(std::span<const Quad> quads) {
    const auto count = static_cast<uint32_t>(quads.size());
    ahead_[count] = {count, count, NO_TEXTURE};
    for (uint32_t i = count; i-- > 0;) {
        const Ahead& after = ahead_[i + 1];
        const uint16_t trim = quads[i].trim;
        if (trim == NO_TRIM || trim > textures_.size()) {
            ahead_[i] = after;
            continue;
        }
        const uint32_t texture = textures_[trim - 1];
        ahead_[i] = {i, after.texture == texture ? after.foreign : after.next, texture};
    }
}

bool QuadTrims::covers(const QuadRun& run) const {
    const Ahead& a = ahead_[run.first];
    const uint32_t end = run.first + run.count;
    return a.next < end && a.foreign >= end && a.texture == run.texture;
}

void QuadTrims::bind(WGPURenderPassEncoder pass) const {
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, group_, 0, nullptr);
}

} // namespace render
