#include "shape_effects.hpp"

#include <algorithm>
#include <iterator>

#include "quad_batch.hpp"
#include "shape_gpu.hpp"

namespace render {

bool ShapeEffects::init(WGPUDevice device, WGPUQueue queue, uint32_t capacity) {
    shutdown();
    queue_ = queue;
    ordered_.resize(capacity);
    buffer_ = make_buffer(device, WGPUBufferUsage_Vertex, uint64_t{capacity} * sizeof(ShapeEffect));
    return buffer_ != nullptr;
}

bool ShapeEffects::collect(const DrawList& draws, DrawKind kind, std::span<const QuadParams> params,
                           const QuadRenderer& materials) {
    clear();
    uint32_t placed = 0;
    for (uint32_t i = 0; i < draws.count(); ++i) {
        const DrawItem& item = draws.drawn(i);
        if (item.kind != kind) continue;
        const QuadRun& r = item.range;
        const uint32_t to = placed;
        placed += r.count;
        if (r.material == NO_MATERIAL) continue;
        if (placed > ordered_.size() || r.params > params.size() || r.count > params.size() - r.params) return false;
        for (uint32_t k = 0; k < r.count; ++k)
            std::copy(std::begin(params[r.params + k].value), std::end(params[r.params + k].value),
                      ordered_[to + k].params);
        if (!materials.draws_shapes(kind, r.material)) unshaded_ += r.count;
        taken_ = placed;
    }
    return true;
}

void ShapeEffects::upload() {
    if (taken_ != 0) wgpuQueueWriteBuffer(queue_, buffer_, 0, ordered_.data(), std::size_t{taken_} * sizeof(ShapeEffect));
    uploaded_ = taken_;
}

bool ShapeEffects::bind(WGPURenderPassEncoder pass, DrawKind kind, uint32_t slot, const QuadRenderer& materials,
                        const QuadRun& run) const {
    if (run.first > uploaded_ || run.count > uploaded_ - run.first) return false;
    if (!materials.bind_shapes(pass, kind, run.material)) return false;
    wgpuRenderPassEncoderSetVertexBuffer(pass, slot, buffer_, 0, uint64_t{uploaded_} * sizeof(ShapeEffect));
    return true;
}

void ShapeEffects::shutdown() {
    if (buffer_) wgpuBufferRelease(buffer_);
    buffer_ = nullptr;
    queue_ = nullptr;
    ordered_.clear();
    clear();
}

} // namespace render
