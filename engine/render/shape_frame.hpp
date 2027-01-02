#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>

#include "draw_list.hpp"
#include "ribbon_types.hpp"

namespace render {

class QuadRenderer;

class ShapeFrame {
public:
    ShapeFrame() = default;
    ShapeFrame(const ShapeFrame&) = delete;
    ShapeFrame& operator=(const ShapeFrame&) = delete;
    ~ShapeFrame();

    bool init(WGPUDevice device, WGPUQueue queue);
    void resize(uint32_t screen_w, uint32_t screen_h);
    WGPUBuffer screen() const { return screen_; }
    WGPUBindGroupLayout texture_layout() const { return layout_; }
    WGPUBindGroup blank() const { return blank_group_; }
    WGPUBindGroup texture_group(const QuadRenderer& textures, uint32_t texture) const;
    uint32_t untextured(const DrawList& draws, DrawKind kind, const QuadRenderer& textures) const;
    uint32_t unshaded(const DrawList& draws, DrawKind kind, const QuadRenderer& materials, RibbonBuild build) const;
    void shutdown();

private:
    WGPUQueue queue_ = nullptr;
    WGPUBindGroupLayout layout_ = nullptr;
    WGPUBuffer screen_ = nullptr;
    WGPUTexture blank_ = nullptr;
    WGPUTextureView blank_view_ = nullptr;
    WGPUBindGroup blank_group_ = nullptr;
};

} // namespace render
