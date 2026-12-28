#include "field_batch.hpp"

#include <algorithm>
#include <span>

#include "field_pipeline.hpp"
#include "quad_batch.hpp"
#include "quad_gpu.hpp"

namespace render {
namespace {

WGPUBuffer make_buffer(WGPUDevice device, WGPUBufferUsageFlags usage, uint64_t size) {
    WGPUBufferDescriptor d = {};
    d.usage = usage | WGPUBufferUsage_CopyDst;
    d.size = size;
    return wgpuDeviceCreateBuffer(device, &d);
}

WGPUBindGroup make_group(WGPUDevice device, WGPUBindGroupLayout layout,
                         std::span<const WGPUBindGroupEntry> entries) {
    WGPUBindGroupDescriptor d = {};
    d.layout = layout;
    d.entryCount = entries.size();
    d.entries = entries.data();
    return wgpuDeviceCreateBindGroup(device, &d);
}

WGPUBindGroupEntry buffer_entry(uint32_t binding, WGPUBuffer buffer, uint64_t size) {
    WGPUBindGroupEntry e = {};
    e.binding = binding;
    e.buffer = buffer;
    e.size = size;
    return e;
}

} // namespace

FieldRenderer::~FieldRenderer() { shutdown(); }

bool FieldRenderer::init(WGPUDevice device, WGPUQueue queue, WGPUTextureFormat target,
                         uint32_t shape_capacity, uint32_t field_capacity) {
    shutdown();
    if (device == nullptr || queue == nullptr || shape_capacity == 0 || field_capacity == 0) return false;
    queue_ = queue;
    field_capacity_ = field_capacity;
    ordered_.resize(shape_capacity);
    texture_layout_ = make_quad_layout(device);
    field_layout_ = make_field_layout(device);
    const uint64_t cell_bytes = uint64_t{field_capacity} * sizeof(FieldCell);
    screen_ = make_buffer(device, WGPUBufferUsage_Uniform, 16);
    cells_ = make_buffer(device, WGPUBufferUsage_Storage, cell_bytes);
    shapes_ = make_buffer(device, WGPUBufferUsage_Vertex, uint64_t{shape_capacity} * sizeof(ShapeInstance));
    const uint8_t clear[4] = {};
    blank_ = make_rgba8_texture(device, queue, WGPUTextureFormat_RGBA8Unorm, clear, 1, 1);
    if (!texture_layout_ || !field_layout_ || !screen_ || !cells_ || !shapes_ || !blank_) return false;
    blank_view_ = wgpuTextureCreateView(blank_, nullptr);
    WGPUBindGroupEntry blank[2] = {buffer_entry(0, screen_, 16), {}};
    blank[1].binding = 1;
    blank[1].textureView = blank_view_;
    blank_group_ = make_group(device, texture_layout_, blank);
    const WGPUBindGroupEntry own[2] = {buffer_entry(0, screen_, 16), buffer_entry(1, cells_, cell_bytes)};
    group_ = make_group(device, field_layout_, own);
    pipeline_ = make_field_pipeline(device, target, texture_layout_, field_layout_);
    ++pipelines_;
    return blank_group_ && group_ && pipeline_;
}

bool FieldRenderer::upload(const FieldList& fields, const DrawList& draws, const QuadRenderer& textures,
                           uint32_t screen_w, uint32_t screen_h) {
    uploaded_ = untextured_ = 0;
    const std::span<const ShapeInstance> shapes = fields.shapes();
    const std::span<const FieldCell> cells = fields.cells();
    if (pipeline_ == nullptr || !draws.built() || screen_w == 0 || screen_h == 0) return false;
    if (cells.size() > field_capacity_) return false;
    std::size_t taken = 0;
    for (uint32_t i = 0; i < draws.count(); ++i) {
        const DrawItem& item = draws.drawn(i);
        if (item.kind != DrawKind::Fields) continue;
        const QuadRun& r = item.range;
        if (r.first > shapes.size() || r.count > shapes.size() - r.first) return false;
        if (r.count > ordered_.size() - taken) return false;
        std::copy_n(shapes.data() + r.first, r.count, ordered_.data() + taken);
        taken += r.count;
        if (r.texture != ANY_TEXTURE && textures.texture_group(r.texture) == nullptr) untextured_ += r.count;
    }
    if (taken == 0) return true;
    const float screen[4] = {static_cast<float>(screen_w), static_cast<float>(screen_h), 0, 0};
    wgpuQueueWriteBuffer(queue_, screen_, 0, screen, sizeof(screen));
    wgpuQueueWriteBuffer(queue_, cells_, 0, cells.data(), cells.size_bytes());
    wgpuQueueWriteBuffer(queue_, shapes_, 0, ordered_.data(), taken * sizeof(ShapeInstance));
    uploaded_ = static_cast<uint32_t>(taken);
    return true;
}

uint32_t FieldRenderer::draw(WGPURenderPassEncoder pass, const QuadRenderer& textures,
                             const QuadRun& run) const {
    if (run.count == 0 || run.first > uploaded_ || run.count > uploaded_ - run.first) return 0;
    WGPUBindGroup texture = textures.texture_group(run.texture);
    if (texture == nullptr) texture = blank_group_;
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, shapes_, 0, uint64_t{uploaded_} * sizeof(ShapeInstance));
    wgpuRenderPassEncoderSetBindGroup(pass, 0, texture, 0, nullptr);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, group_, 0, nullptr);
    wgpuRenderPassEncoderDraw(pass, 6, run.count, 0, run.first);
    return 1;
}

void FieldRenderer::shutdown() {
    if (group_) wgpuBindGroupRelease(group_);
    if (blank_group_) wgpuBindGroupRelease(blank_group_);
    if (blank_view_) wgpuTextureViewRelease(blank_view_);
    if (blank_) wgpuTextureRelease(blank_);
    for (WGPUBuffer buffer : {screen_, cells_, shapes_})
        if (buffer) wgpuBufferRelease(buffer);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    if (texture_layout_) wgpuBindGroupLayoutRelease(texture_layout_);
    if (field_layout_) wgpuBindGroupLayoutRelease(field_layout_);
    group_ = blank_group_ = nullptr;
    blank_view_ = nullptr;
    blank_ = nullptr;
    screen_ = cells_ = shapes_ = nullptr;
    pipeline_ = nullptr;
    texture_layout_ = field_layout_ = nullptr;
    queue_ = nullptr;
    ordered_.clear();
    field_capacity_ = uploaded_ = untextured_ = pipelines_ = 0;
}

} // namespace render
