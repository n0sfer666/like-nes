#include "quad_batch.hpp"
#include "ribbon_batch.hpp"

namespace render {
namespace {

constexpr uint32_t CORNERS = 6, MIDDLE = CORNERS, EDGE = 2 * CORNERS, MARKS = 255;

} // namespace

uint32_t RibbonRenderer::draw_over(WGPURenderPassEncoder pass, const Slots& slots) const {
    const uint32_t first = starts_[slots.from];
    wgpuRenderPassEncoderDraw(pass, CORNERS, starts_[slots.to] - first, 0, first);
    return 1;
}

uint32_t RibbonRenderer::draw_once(WGPURenderPassEncoder pass, const Slots& slots) const {
    uint32_t mark = 0;
    for (uint32_t slot = slots.from; slot < slots.to; ++slot) {
        if (empty(slot)) continue;
        const uint32_t first = starts_[slot], count = starts_[slot + 1] - first;
        wgpuRenderPassEncoderSetStencilReference(pass, ++mark);
        wgpuRenderPassEncoderDraw(pass, CORNERS, count, MIDDLE, first);
        wgpuRenderPassEncoderDraw(pass, CORNERS, count, EDGE, first);
    }
    wgpuRenderPassEncoderSetPipeline(pass, erase_);
    wgpuRenderPassEncoderSetStencilReference(pass, 0);
    return mark * 2 + draw_over(pass, slots);
}

uint32_t RibbonRenderer::draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const {
    if (run.count == 0 || run.first > slots_ || run.count > slots_ - run.first) return 0;
    const uint32_t end = run.first + run.count;
    if (starts_[run.first] == starts_[end]) return 0;
    if (run.material != NO_MATERIAL && !textures.draws_shapes(DrawKind::Ribbons, run.material, {build_})) return 0;
    wgpuRenderPassEncoderSetBindGroup(pass, 0, frame_.texture_group(textures, run.texture), 0, nullptr);
    wgpuRenderPassEncoderSetBindGroup(pass, 1, group_, 0, nullptr);
    if (built_on_cpu()) wgpuRenderPassEncoderSetVertexBuffer(pass, 0, points_, 0, WGPU_WHOLE_SIZE);
    uint32_t calls = 0;
    for (uint32_t from = run.first; from < end;) {
        if (empty(from)) {
            ++from;
            continue;
        }
        const bool alone = once(from);
        uint32_t to = from + 1;
        while (to < end && (empty(to) || once(to) == alone) && !(alone && to - from == MARKS)) ++to;
        if (run.material == NO_MATERIAL)
            wgpuRenderPassEncoderSetPipeline(pass, alone ? once_ : pipeline_);
        else if (!textures.bind_shapes(pass, DrawKind::Ribbons, run.material, {build_, alone}))
            return calls;
        calls += alone ? draw_once(pass, {from, to}) : draw_over(pass, {from, to});
        from = to;
    }
    return calls;
}

} // namespace render
