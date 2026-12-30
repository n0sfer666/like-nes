#include "mesh_batch.hpp"

#include <algorithm>
#include <cstddef>

#include "mesh_pipeline.hpp"
#include "shape_gpu.hpp"

namespace render {
namespace {

bool part_valid(const MeshPart& p, std::span<const MeshVertex> vertices, std::span<const uint16_t> indices) {
    if (p.index_count == 0 || p.index_count % 3 != 0) return false;
    if (p.first_vertex > vertices.size() || p.vertex_count > vertices.size() - p.first_vertex) return false;
    if (p.first_index > indices.size() || p.index_count > indices.size() - p.first_index) return false;
    return std::ranges::all_of(indices.subspan(p.first_index, p.index_count),
                               [&](uint16_t i) { return i < p.vertex_count; });
}

bool fits(WGPUDevice device, uint64_t bytes) {
    WGPUSupportedLimits limits = {};
    return wgpuDeviceGetLimits(device, &limits) && bytes <= limits.limits.maxBufferSize;
}

} // namespace

MeshRenderer::~MeshRenderer() { shutdown(); }

bool MeshRenderer::init(WGPUDevice device, WGPUQueue queue, WGPUTextureFormat target, uint32_t capacity) {
    shutdown();
    if (device == nullptr || queue == nullptr || capacity == 0) return false;
    device_ = device;
    queue_ = queue;
    ordered_.resize(capacity);
    layout_ = make_mesh_layout(device);
    instances_ = make_buffer(device, WGPUBufferUsage_Vertex, uint64_t{capacity} * sizeof(MeshInstance));
    if (!frame_.init(device, queue) || !layout_ || !instances_) return false;
    const WGPUBindGroupEntry own = buffer_entry(0, frame_.screen(), SCREEN_BYTES);
    group_ = make_group(device, layout_, {&own, 1});
    pipeline_ = make_mesh_pipeline(device, target, frame_.texture_layout(), layout_);
    ++pipelines_;
    return group_ && pipeline_;
}

bool MeshRenderer::load(std::span<const MeshVertex> vertices, std::span<const uint16_t> indices,
                        std::span<const MeshPart> parts) {
    if (pipeline_ == nullptr || parts.empty()) return false;
    if (!std::ranges::all_of(parts, [&](const MeshPart& p) { return part_valid(p, vertices, indices); }))
        return false;
    std::vector<uint16_t> even(indices.begin(), indices.end());
    even.resize(indices.size() + indices.size() % 2);
    const uint64_t vertex_bytes = vertices.size_bytes(), index_bytes = even.size() * sizeof(uint16_t);
    if (!fits(device_, std::max(vertex_bytes, index_bytes))) return false;
    WGPUBuffer corners = make_buffer(device_, WGPUBufferUsage_Vertex, vertex_bytes);
    WGPUBuffer order = make_buffer(device_, WGPUBufferUsage_Index, index_bytes);
    if (!corners || !order) {
        if (corners) wgpuBufferRelease(corners);
        if (order) wgpuBufferRelease(order);
        return false;
    }
    wgpuQueueWriteBuffer(queue_, corners, 0, vertices.data(), vertex_bytes);
    wgpuQueueWriteBuffer(queue_, order, 0, even.data(), index_bytes);
    unload();
    vertices_ = corners;
    indices_ = order;
    parts_.assign(parts.begin(), parts.end());
    return true;
}

bool MeshRenderer::upload(const MeshList& meshes, const DrawList& draws, const QuadRenderer& textures,
                          uint32_t screen_w, uint32_t screen_h) {
    uploaded_ = untextured_ = missing_ = 0;
    if (pipeline_ == nullptr || !draws.built() || screen_w == 0 || screen_h == 0) return false;
    uint32_t taken = 0;
    if (!in_draw_order(draws, DrawKind::Meshes, meshes.instances(), std::span(ordered_), taken)) return false;
    untextured_ = frame_.untextured(draws, DrawKind::Meshes, textures);
    if (taken == 0) return true;
    missing_ = static_cast<uint32_t>(std::count_if(ordered_.begin(), ordered_.begin() + taken,
                                                   [&](const MeshInstance& m) { return m.mesh >= parts_.size(); }));
    frame_.resize(screen_w, screen_h);
    wgpuQueueWriteBuffer(queue_, instances_, 0, ordered_.data(), std::size_t{taken} * sizeof(MeshInstance));
    uploaded_ = taken;
    return true;
}

uint32_t MeshRenderer::draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const {
    if (parts_.empty() || run.count == 0 || run.first > uploaded_ || run.count > uploaded_ - run.first) return 0;
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, vertices_, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 1, instances_, 0, uint64_t{uploaded_} * sizeof(MeshInstance));
    wgpuRenderPassEncoderSetIndexBuffer(pass, indices_, WGPUIndexFormat_Uint16, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, frame_.texture_group(textures, run.texture), 0, nullptr);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, group_, 0, nullptr);
    uint32_t draws = 0;
    const uint32_t end = run.first + run.count;
    for (uint32_t at = run.first; at < end;) {
        const uint32_t first = at, mesh = ordered_[at].mesh;
        while (at < end && ordered_[at].mesh == mesh) ++at;
        if (mesh >= parts_.size()) continue;
        const MeshPart& p = parts_[mesh];
        wgpuRenderPassEncoderDrawIndexed(pass, p.index_count, at - first, p.first_index,
                                         static_cast<int32_t>(p.first_vertex), first);
        ++draws;
    }
    return draws;
}

void MeshRenderer::unload() {
    for (WGPUBuffer buffer : {vertices_, indices_})
        if (buffer) wgpuBufferRelease(buffer);
    vertices_ = indices_ = nullptr;
    parts_.clear();
    uploaded_ = 0;
}

void MeshRenderer::shutdown() {
    unload();
    if (group_) wgpuBindGroupRelease(group_);
    if (instances_) wgpuBufferRelease(instances_);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    if (layout_) wgpuBindGroupLayoutRelease(layout_);
    frame_.shutdown();
    group_ = nullptr;
    instances_ = nullptr;
    pipeline_ = nullptr;
    layout_ = nullptr;
    device_ = nullptr;
    queue_ = nullptr;
    ordered_.clear();
    untextured_ = missing_ = pipelines_ = 0;
}

} // namespace render
