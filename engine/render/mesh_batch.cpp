#include "mesh_batch.hpp"

#include <algorithm>
#include <cstddef>

#include "mesh_pipeline.hpp"
#include "shape_gpu.hpp"

namespace render {
namespace {

bool part_valid(const MeshPart& p, std::span<const MeshVertex> vertices, std::span<const uint16_t> indices) {
    if (p.index_count == 0 || p.index_count % 3 != 0) return false;
    if (p.rim_index_count > p.index_count || p.rim_index_count % 3 != 0) return false;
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

bool MeshRenderer::init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, uint32_t capacity,
                        float least_middle) {
    shutdown();
    if (device == nullptr || queue == nullptr || capacity == 0) return false;
    if (!MeshMiddles::fits(target, capacity, least_middle)) return false;
    device_ = device;
    queue_ = queue;
    ordered_.resize(capacity);
    layout_ = make_mesh_layout(device);
    instances_ = make_buffer(device, WGPUBufferUsage_Vertex, uint64_t{capacity} * sizeof(MeshInstance));
    if (!frame_.init(device, queue) || !effects_.init(device, queue, capacity) || !layout_ || !instances_) return false;
    const WGPUBindGroupEntry own = buffer_entry(0, frame_.screen(), SCREEN_BYTES);
    group_ = make_group(device, layout_, {&own, 1});
    pipeline_ = make_plain_mesh_pipeline(device, target, frame_.texture_layout(), layout_);
    ++pipelines_;
    if (!middles_.init(device, queue, target, frame_.texture_layout(), layout_, capacity, least_middle)) return false;
    if (target.deep()) ++pipelines_;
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
    for (const MeshPart& p : parts) boxes_.push_back(box_of(vertices.subspan(p.first_vertex, p.vertex_count)));
    middles_.load(vertices, indices, parts);
    return true;
}

bool MeshRenderer::upload(const MeshList& meshes, const DrawList& draws, const QuadRenderer& textures,
                          uint32_t screen_w, uint32_t screen_h) {
    uploaded_ = untextured_ = missing_ = 0;
    effects_.clear();
    middles_.clear();
    if (pipeline_ == nullptr || !draws.built() || screen_w == 0 || screen_h == 0) return false;
    uint32_t taken = 0;
    if (!in_draw_order(draws, DrawKind::Meshes, meshes.instances(), std::span(ordered_), taken)) return false;
    if (!effects_.collect(draws, DrawKind::Meshes, meshes.params(), textures)) return false;
    untextured_ = frame_.untextured(draws, DrawKind::Meshes, textures);
    if (taken == 0) return true;
    missing_ = static_cast<uint32_t>(std::count_if(ordered_.begin(), ordered_.begin() + taken,
                                                   [&](const MeshInstance& m) { return m.mesh >= parts_.size(); }));
    frame_.resize(screen_w, screen_h);
    width_ = static_cast<float>(screen_w);
    height_ = static_cast<float>(screen_h);
    middles_.collect(std::span(ordered_).first(taken), draws);
    wgpuQueueWriteBuffer(queue_, instances_, 0, ordered_.data(), std::size_t{taken} * sizeof(MeshInstance));
    const std::span<ShapeEffect> effects = effects_.collected();
    for (uint32_t i = 0; i < effects.size(); ++i)
        if (ordered_[i].mesh < boxes_.size()) std::ranges::copy(boxes_[ordered_[i].mesh].at, effects[i].box);
    effects_.upload();
    uploaded_ = taken;
    return true;
}

void MeshRenderer::bind(WGPURenderPassEncoder pass, WGPUBindGroup texture) const {
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, vertices_, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetIndexBuffer(pass, indices_, WGPUIndexFormat_Uint16, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, texture, 0, nullptr);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, group_, 0, nullptr);
}

uint32_t MeshRenderer::draw_middles(WGPURenderPassEncoder pass, uint32_t first, uint32_t end) const {
    if (middles_.count() == 0 || first >= end) return 0;
    bind(pass, frame_.blank());
    return middles_.draw(pass, parts_, first, end);
}

uint32_t MeshRenderer::draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const {
    if (parts_.empty() || run.count == 0 || run.first > uploaded_ || run.count > uploaded_ - run.first) return 0;
    if (run.material == NO_MATERIAL) wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    else if (!effects_.bind(pass, DrawKind::Meshes, 2, textures, run)) return 0;
    bind(pass, frame_.texture_group(textures, run.texture));
    wgpuRenderPassEncoderSetVertexBuffer(pass, 1, instances_, 0, uint64_t{uploaded_} * sizeof(MeshInstance));
    uint32_t draws = 0;
    const uint32_t end = run.first + run.count;
    for (uint32_t at = run.first; at < end;) {
        const uint32_t first = at, mesh = ordered_[at].mesh;
        const bool split = middles_.split(first);
        while (at < end && ordered_[at].mesh == mesh && middles_.split(at) == split) ++at;
        if (mesh >= parts_.size()) continue;
        const MeshPart& p = parts_[mesh];
        const uint32_t corners = split ? p.rim_index_count : p.index_count;
        if (corners == 0) continue;
        wgpuRenderPassEncoderDrawIndexed(pass, corners, at - first, p.first_index,
                                         static_cast<int32_t>(p.first_vertex), first);
        ++draws;
    }
    return draws;
}

MeshRenderer::MeshBox MeshRenderer::box_of(std::span<const MeshVertex> corners) {
    if (corners.empty()) return {};
    const auto [left, right] = std::ranges::minmax(corners, {}, &MeshVertex::x);
    const auto [top, bottom] = std::ranges::minmax(corners, {}, &MeshVertex::y);
    return {{left.x, top.y, right.x - left.x, bottom.y - top.y}};
}

void MeshRenderer::unload() {
    for (WGPUBuffer buffer : {vertices_, indices_})
        if (buffer) wgpuBufferRelease(buffer);
    vertices_ = indices_ = nullptr;
    parts_.clear();
    boxes_.clear();
    uploaded_ = 0;
}

void MeshRenderer::shutdown() {
    unload();
    if (group_) wgpuBindGroupRelease(group_);
    if (instances_) wgpuBufferRelease(instances_);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    if (layout_) wgpuBindGroupLayoutRelease(layout_);
    effects_.shutdown();
    middles_.shutdown();
    frame_.shutdown();
    group_ = nullptr;
    instances_ = nullptr;
    pipeline_ = nullptr;
    layout_ = nullptr;
    device_ = nullptr;
    queue_ = nullptr;
    ordered_.clear();
    width_ = height_ = 0;
    untextured_ = missing_ = pipelines_ = 0;
}

} // namespace render
