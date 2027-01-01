#include "ribbon_batch.hpp"

#include <span>

#include "quad_batch.hpp"
#include "ribbon_bounds.hpp"
#include "ribbon_pipeline.hpp"
#include "shape_gpu.hpp"
#include "wgpu_error.hpp"

namespace render {
namespace {

WGPUBindGroupLayout accepted_layout(WGPUDevice device, RibbonBuild build) {
    mat::detail::error_scope_begin(device);
    WGPUBindGroupLayout layout = make_ribbon_layout(device, build);
    if (mat::detail::error_scope_end(device).empty()) return layout;
    if (layout) wgpuBindGroupLayoutRelease(layout);
    return nullptr;
}

} // namespace

RibbonRenderer::~RibbonRenderer() { shutdown(); }

bool RibbonRenderer::init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, uint32_t ribbon_capacity,
                          uint32_t point_capacity, RibbonBuild build) {
    shutdown();
    if (device == nullptr || queue == nullptr || ribbon_capacity == 0 || point_capacity == 0) return false;
    if (!make_group_layout(device, build)) return false;
    const bool cpu = built_on_cpu();
    const uint64_t point_bytes = uint64_t{point_capacity} * (cpu ? sizeof(RibbonSegment) : sizeof(RibbonPoint));
    const uint64_t shape_bytes = uint64_t{ribbon_capacity} * sizeof(RibbonShape);
    const bool points_fit = cpu ? vertices_fit(device, point_bytes) : storage_fits(device, point_bytes);
    if (!points_fit || !storage_fits(device, shape_bytes)) return false;
    queue_ = queue;
    ordered_.resize(ribbon_capacity);
    starts_.resize(std::size_t{ribbon_capacity} + 1);
    path_.resize(point_capacity);
    arms_.resize(cpu ? point_capacity : 0);
    segments_.resize(cpu ? point_capacity : 0);
    points_ = make_buffer(device, cpu ? WGPUBufferUsage_Vertex : WGPUBufferUsage_Storage, point_bytes);
    shapes_ = make_buffer(device, WGPUBufferUsage_Storage, shape_bytes);
    if (!frame_.init(device, queue) || !points_ || !shapes_) return false;
    const WGPUBindGroupEntry own[] = {buffer_entry(0, frame_.screen(), SCREEN_BYTES),
                                      buffer_entry(2, shapes_, shape_bytes), buffer_entry(1, points_, point_bytes)};
    group_ = make_group(device, layout_, std::span(own).first(cpu ? 2 : 3));
    pipeline_ = make_plain_ribbon_pipeline(device, target, build_, frame_.texture_layout(), layout_);
    ++pipelines_;
    return group_ && pipeline_;
}

bool RibbonRenderer::make_group_layout(WGPUDevice device, RibbonBuild build) {
    build_ = build;
    layout_ = accepted_layout(device, build_);
    if (layout_ || build_ == RibbonBuild::Cpu) return layout_ != nullptr;
    build_ = RibbonBuild::Cpu;
    layout_ = accepted_layout(device, build_);
    return layout_ != nullptr;
}

void RibbonRenderer::build_segments() {
    for (uint32_t i = 0; i < uploaded_; ++i) {
        const RibbonShape& r = ordered_[i];
        build_ribbon_segments(r, i, std::span(path_).subspan(r.first, r.count), std::span(arms_).first(r.count),
                              std::span(segments_).subspan(r.first, r.count));
    }
}

bool RibbonRenderer::keep_visible(const RibbonList& ribbons, uint32_t taken, float screen_w, float screen_h) {
    const std::span<const RibbonPoint> from = ribbons.points();
    uint32_t asked = 0, placed = 0, kept = 0;
    for (uint32_t i = 0; i < taken; ++i) {
        RibbonShape r = ordered_[i];
        if (r.first > from.size() || r.count > from.size() - r.first || r.count > path_.size() - asked) return false;
        asked += r.count;
        starts_[i] = placed;
        const std::span<const RibbonPoint> path = from.subspan(r.first, r.count);
        if (ribbon_off_screen(r, path, screen_w, screen_h)) continue;
        for (uint32_t k = 0; k < r.count; ++k) {
            path_[placed + k] = path[k];
            path_[placed + k].ribbon = kept;
        }
        r.first = placed;
        placed += r.count;
        ordered_[kept++] = r;
    }
    starts_[taken] = placed;
    slots_ = taken;
    uploaded_ = kept;
    culled_ = taken - kept;
    return true;
}

bool RibbonRenderer::upload(const RibbonList& ribbons, const DrawList& draws, const QuadRenderer& textures,
                            uint32_t screen_w, uint32_t screen_h) {
    slots_ = uploaded_ = culled_ = untextured_ = 0;
    if (pipeline_ == nullptr || !draws.built() || screen_w == 0 || screen_h == 0) return false;
    uint32_t taken = 0;
    if (!in_draw_order(draws, DrawKind::Ribbons, ribbons.shapes(), std::span(ordered_), taken)) return false;
    if (!keep_visible(ribbons, taken, static_cast<float>(screen_w), static_cast<float>(screen_h))) return false;
    untextured_ = frame_.untextured(draws, DrawKind::Ribbons, textures);
    if (uploaded_ == 0) return true;
    const std::size_t placed = starts_[slots_];
    frame_.resize(screen_w, screen_h);
    if (built_on_cpu()) {
        build_segments();
        wgpuQueueWriteBuffer(queue_, points_, 0, segments_.data(), placed * sizeof(RibbonSegment));
    } else {
        wgpuQueueWriteBuffer(queue_, points_, 0, path_.data(), placed * sizeof(RibbonPoint));
    }
    wgpuQueueWriteBuffer(queue_, shapes_, 0, ordered_.data(), std::size_t{uploaded_} * sizeof(RibbonShape));
    return true;
}

uint32_t RibbonRenderer::draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const {
    if (run.count == 0 || run.first > slots_ || run.count > slots_ - run.first) return 0;
    if (run.material != NO_MATERIAL) return 0;
    const uint32_t first = starts_[run.first], count = starts_[run.first + run.count] - first;
    if (count == 0) return 0;
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, frame_.texture_group(textures, run.texture), 0, nullptr);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, group_, 0, nullptr);
    if (built_on_cpu()) wgpuRenderPassEncoderSetVertexBuffer(pass, 0, points_, 0, WGPU_WHOLE_SIZE);
    wgpuRenderPassEncoderDraw(pass, 6, count, 0, first);
    return 1;
}

void RibbonRenderer::shutdown() {
    if (group_) wgpuBindGroupRelease(group_);
    for (WGPUBuffer buffer : {points_, shapes_})
        if (buffer) wgpuBufferRelease(buffer);
    if (pipeline_) wgpuRenderPipelineRelease(pipeline_);
    if (layout_) wgpuBindGroupLayoutRelease(layout_);
    frame_.shutdown();
    group_ = nullptr;
    points_ = shapes_ = nullptr;
    pipeline_ = nullptr;
    layout_ = nullptr;
    queue_ = nullptr;
    ordered_.clear();
    starts_.clear();
    path_.clear();
    arms_.clear();
    segments_.clear();
    build_ = RibbonBuild::Auto;
    slots_ = uploaded_ = culled_ = untextured_ = pipelines_ = 0;
}

} // namespace render
