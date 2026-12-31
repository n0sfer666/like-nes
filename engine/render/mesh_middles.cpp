#include "mesh_middles.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

#include "mesh_pipeline.hpp"
#include "shape_gpu.hpp"

namespace render {
namespace {

constexpr float OPAQUE_REACH = 0.5f + 1.0f / 256;
constexpr uint32_t UNITS_PER_LEVEL = 4;

uint32_t depth_units(WGPUTextureFormat format) {
    switch (format) {
        case WGPUTextureFormat_Depth16Unorm: return 0xffffu;
        case WGPUTextureFormat_Depth24Plus:
        case WGPUTextureFormat_Depth24PlusStencil8:
        case WGPUTextureFormat_Depth32Float:
        case WGPUTextureFormat_Depth32FloatStencil8: return 1u << 23;
        default: return 0;
    }
}

uint64_t level_count(uint32_t capacity) { return uint64_t{capacity} * 2 + 2; }

bool opaque(const MeshInstance& m) {
    const auto kind = static_cast<PaintKind>(m.flags & 3u);
    const uint32_t alpha = m.rgba & 0xffu, alpha_end = m.rgba_end & 0xffu;
    return alpha == 0xffu && (kind == PaintKind::Solid || (kind == PaintKind::Gradient && alpha_end == 0xffu));
}

} // namespace

bool MeshMiddles::fits(const PassFormat& target, uint32_t capacity, float least) {
    if (!target.deep()) return least == 0;
    return least >= 0 && std::isfinite(least) &&
           level_count(capacity) * UNITS_PER_LEVEL <= depth_units(target.depth);
}

bool MeshMiddles::init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, WGPUBindGroupLayout texture,
                       WGPUBindGroupLayout own, uint32_t capacity, float least) {
    shutdown();
    if (!target.deep()) return true;
    queue_ = queue;
    least_ = least;
    step_ = 1 / static_cast<float>(level_count(capacity));
    split_.reserve(capacity);
    order_.reserve(capacity);
    ordered_.reserve(capacity);
    copies_ = make_buffer(device, WGPUBufferUsage_Vertex, uint64_t{capacity} * sizeof(MeshInstance));
    pipeline_ = make_middle_pipeline(device, target, texture, own);
    return copies_ && pipeline_;
}

MeshMiddles::Body MeshMiddles::body_of(const MeshPart& part, std::span<const MeshVertex> vertices,
                                       std::span<const uint16_t> indices) {
    const std::span<const MeshVertex> corners = vertices.subspan(part.first_vertex, part.vertex_count);
    const std::span<const uint16_t> fill =
        indices.subspan(part.first_index, part.index_count).subspan(part.rim_index_count);
    if (fill.empty()) return {};
    constexpr float FAR = std::numeric_limits<float>::max();
    Body body{0, FAR, FAR};
    for (std::size_t i = 0; i < fill.size(); i += 3) {
        const MeshVertex &a = corners[fill[i]], &b = corners[fill[i + 1]], &c = corners[fill[i + 2]];
        body.area += std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)) / 2;
        for (const MeshVertex* v : {&a, &b, &c}) {
            const bool outer = v->out_x != 0 || v->out_y != 0;
            body.depth = std::min(body.depth, outer ? 0.0f : v->depth);
            body.thick = std::min(body.thick, v->thick);
        }
    }
    return body;
}

void MeshMiddles::load(std::span<const MeshVertex> vertices, std::span<const uint16_t> indices,
                       std::span<const MeshPart> parts) {
    clear();
    bodies_.clear();
    if (pipeline_ == nullptr) return;
    for (const MeshPart& p : parts) bodies_.push_back(body_of(p, vertices, indices));
}

void MeshMiddles::clear() {
    split_.clear();
    order_.clear();
    ordered_.clear();
}

bool MeshMiddles::solid(const MeshInstance& m) const {
    if (m.mesh >= bodies_.size() || !opaque(m)) return false;
    const Body& b = bodies_[m.mesh];
    return b.depth * m.scale >= OPAQUE_REACH && b.thick * m.scale >= OPAQUE_REACH &&
           b.area * m.scale * m.scale >= least_;
}

void MeshMiddles::collect(std::span<MeshInstance> ordered, const DrawList& draws) {
    clear();
    if (pipeline_ == nullptr) return;
    for (uint32_t i = 0; i < draws.count(); ++i) {
        const DrawItem& item = draws.drawn(i);
        if (item.kind != DrawKind::Meshes) continue;
        for (uint32_t taken = 0; taken < item.range.count; ++taken) {
            const auto at = static_cast<uint32_t>(split_.size());
            ordered[at].z = z(at * 2);
            split_.push_back(item.range.material == NO_MATERIAL && solid(ordered[at]) ? 1 : 0);
        }
    }
    for (auto i = static_cast<uint32_t>(ordered.size()); i-- > 0;) {
        if (split_[i] == 0) continue;
        order_.push_back(i);
        ordered_.push_back(ordered[i]);
        ordered_.back().z = z(i * 2 + 1);
    }
    if (!ordered_.empty())
        wgpuQueueWriteBuffer(queue_, copies_, 0, ordered_.data(), ordered_.size() * sizeof(MeshInstance));
}

uint32_t MeshMiddles::draw(WGPURenderPassEncoder pass, std::span<const MeshPart> parts, uint32_t first,
                           uint32_t end) const {
    const auto from = std::ranges::lower_bound(order_, end, std::ranges::greater_equal{});
    const auto to = std::ranges::lower_bound(order_, first, std::ranges::greater_equal{});
    if (from >= to) return 0;
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetVertexBuffer(pass, 1, copies_, 0, ordered_.size() * sizeof(MeshInstance));
    uint32_t draws = 0;
    const auto last = static_cast<uint32_t>(to - order_.begin());
    for (auto at = static_cast<uint32_t>(from - order_.begin()); at < last; ++draws) {
        const uint32_t start = at, mesh = ordered_[at].mesh;
        while (at < last && ordered_[at].mesh == mesh) ++at;
        const MeshPart& p = parts[mesh];
        wgpuRenderPassEncoderDrawIndexed(pass, p.index_count - p.rim_index_count, at - start,
                                         p.first_index + p.rim_index_count, static_cast<int32_t>(p.first_vertex),
                                         start);
    }
    return draws;
}

void MeshMiddles::shutdown() {
    clear();
    bodies_.clear();
    if (copies_) wgpuBufferRelease(copies_);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    copies_ = nullptr;
    pipeline_ = nullptr;
    queue_ = nullptr;
    least_ = step_ = 0;
}

} // namespace render
