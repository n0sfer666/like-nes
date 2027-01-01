#include "field_batch.hpp"

#include <span>

#include "field_pipeline.hpp"
#include "shape_gpu.hpp"

namespace render {

FieldRenderer::~FieldRenderer() { shutdown(); }

bool FieldRenderer::init(WGPUDevice device, WGPUQueue queue, const PassFormat& target,
                         uint32_t shape_capacity, uint32_t field_capacity) {
    shutdown();
    if (device == nullptr || queue == nullptr || shape_capacity == 0 || field_capacity == 0) return false;
    const uint64_t cell_bytes = uint64_t{field_capacity} * sizeof(FieldCell);
    const uint64_t shape_bytes = uint64_t{shape_capacity} * sizeof(ShapeInstance);
    if (!storage_fits(device, cell_bytes) || !vertices_fit(device, shape_bytes)) return false;
    queue_ = queue;
    field_capacity_ = field_capacity;
    ordered_.resize(shape_capacity);
    field_layout_ = make_field_layout(device);
    cells_ = make_buffer(device, WGPUBufferUsage_Storage, cell_bytes);
    shapes_ = make_buffer(device, WGPUBufferUsage_Vertex, shape_bytes);
    if (!frame_.init(device, queue) || !effects_.init(device, queue, shape_capacity) ||
        !field_layout_ || !cells_ || !shapes_) return false;
    const WGPUBindGroupEntry own[2] = {buffer_entry(0, frame_.screen(), SCREEN_BYTES),
                                       buffer_entry(1, cells_, cell_bytes)};
    group_ = make_group(device, field_layout_, own);
    pipeline_ = make_plain_field_pipeline(device, target, frame_.texture_layout(), field_layout_);
    ++pipelines_;
    return group_ && pipeline_;
}

bool FieldRenderer::upload(const FieldList& fields, const DrawList& draws, const QuadRenderer& textures,
                           uint32_t screen_w, uint32_t screen_h) {
    uploaded_ = untextured_ = 0;
    effects_.clear();
    const std::span<const ShapeInstance> shapes = fields.shapes();
    const std::span<const FieldCell> cells = fields.cells();
    if (pipeline_ == nullptr || !draws.built() || screen_w == 0 || screen_h == 0) return false;
    if (cells.size() > field_capacity_) return false;
    uint32_t taken = 0;
    if (!in_draw_order(draws, DrawKind::Fields, shapes, std::span(ordered_), taken)) return false;
    if (!effects_.collect(draws, DrawKind::Fields, fields.params(), textures)) return false;
    untextured_ = frame_.untextured(draws, DrawKind::Fields, textures);
    if (taken == 0) return true;
    frame_.resize(screen_w, screen_h);
    wgpuQueueWriteBuffer(queue_, cells_, 0, cells.data(), cells.size_bytes());
    wgpuQueueWriteBuffer(queue_, shapes_, 0, ordered_.data(), std::size_t{taken} * sizeof(ShapeInstance));
    const std::span<ShapeEffect> effects = effects_.collected();
    for (uint32_t i = 0; i < effects.size(); ++i) {
        const float pixel = 1 / ordered_[i].scale;
        const float* b = ordered_[i].bounds;
        const float box[4] = {b[0] + pixel, b[1] + pixel, b[2] - b[0] - 2 * pixel, b[3] - b[1] - 2 * pixel};
        std::ranges::copy(box, effects[i].box);
    }
    effects_.upload();
    uploaded_ = taken;
    return true;
}

uint32_t FieldRenderer::draw(WGPURenderPassEncoder pass, const QuadRenderer& textures,
                             const QuadRun& run) const {
    if (run.count == 0 || run.first > uploaded_ || run.count > uploaded_ - run.first) return 0;
    if (run.material == NO_MATERIAL) wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    else if (!effects_.bind(pass, DrawKind::Fields, 1, textures, run)) return 0;
    wgpuRenderPassEncoderSetVertexBuffer(pass, 0, shapes_, 0, uint64_t{uploaded_} * sizeof(ShapeInstance));
    wgpuRenderPassEncoderSetBindGroup(pass, 0, frame_.texture_group(textures, run.texture), 0, nullptr);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, group_, 0, nullptr);
    wgpuRenderPassEncoderDraw(pass, 6, run.count, 0, run.first);
    return 1;
}

void FieldRenderer::shutdown() {
    if (group_) wgpuBindGroupRelease(group_);
    for (WGPUBuffer buffer : {cells_, shapes_})
        if (buffer) wgpuBufferRelease(buffer);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    if (field_layout_) wgpuBindGroupLayoutRelease(field_layout_);
    effects_.shutdown();
    frame_.shutdown();
    group_ = nullptr;
    cells_ = shapes_ = nullptr;
    pipeline_ = nullptr;
    field_layout_ = nullptr;
    queue_ = nullptr;
    ordered_.clear();
    field_capacity_ = uploaded_ = untextured_ = pipelines_ = 0;
}

} // namespace render
