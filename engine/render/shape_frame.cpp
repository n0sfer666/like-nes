#include "shape_frame.hpp"

#include "quad_batch.hpp"
#include "quad_gpu.hpp"
#include "shape_gpu.hpp"

namespace render {

ShapeFrame::~ShapeFrame() { shutdown(); }

bool ShapeFrame::init(WGPUDevice device, WGPUQueue queue) {
    shutdown();
    queue_ = queue;
    layout_ = make_quad_layout(device);
    screen_ = make_buffer(device, WGPUBufferUsage_Uniform, SCREEN_BYTES);
    const uint8_t clear[4] = {};
    blank_ = make_rgba8_texture(device, queue, WGPUTextureFormat_RGBA8Unorm, clear, 1, 1);
    if (!layout_ || !screen_ || !blank_) return false;
    blank_view_ = wgpuTextureCreateView(blank_, nullptr);
    WGPUBindGroupEntry entries[2] = {buffer_entry(0, screen_, SCREEN_BYTES), {}};
    entries[1].binding = 1;
    entries[1].textureView = blank_view_;
    blank_group_ = make_group(device, layout_, entries);
    return blank_group_ != nullptr;
}

void ShapeFrame::resize(uint32_t screen_w, uint32_t screen_h) {
    const float screen[4] = {static_cast<float>(screen_w), static_cast<float>(screen_h), 0, 0};
    static_assert(sizeof(screen) == SCREEN_BYTES);
    wgpuQueueWriteBuffer(queue_, screen_, 0, screen, sizeof(screen));
}

WGPUBindGroup ShapeFrame::texture_group(const QuadRenderer& textures, uint32_t texture) const {
    WGPUBindGroup group = textures.texture_group(texture);
    return group != nullptr ? group : blank_group_;
}

uint32_t ShapeFrame::untextured(const DrawList& draws, DrawKind kind, const QuadRenderer& textures) const {
    uint32_t count = 0;
    for (uint32_t i = 0; i < draws.count(); ++i) {
        const DrawItem& item = draws.drawn(i);
        if (item.kind != kind || item.range.texture == ANY_TEXTURE) continue;
        if (textures.texture_group(item.range.texture) == nullptr) count += item.range.count;
    }
    return count;
}

uint32_t ShapeFrame::unshaded(const DrawList& draws, DrawKind kind, const QuadRenderer& materials,
                              RibbonBuild build) const {
    uint32_t count = 0;
    for (uint32_t i = 0; i < draws.count(); ++i) {
        const DrawItem& item = draws.drawn(i);
        if (item.kind != kind || item.range.material == NO_MATERIAL) continue;
        if (!materials.draws_shapes(kind, item.range.material, {build})) count += item.range.count;
    }
    return count;
}

void ShapeFrame::shutdown() {
    if (blank_group_) wgpuBindGroupRelease(blank_group_);
    if (blank_view_) wgpuTextureViewRelease(blank_view_);
    if (blank_) wgpuTextureRelease(blank_);
    if (screen_) wgpuBufferRelease(screen_);
    if (layout_) wgpuBindGroupLayoutRelease(layout_);
    blank_group_ = nullptr;
    blank_view_ = nullptr;
    blank_ = nullptr;
    screen_ = nullptr;
    layout_ = nullptr;
    queue_ = nullptr;
}

} // namespace render
