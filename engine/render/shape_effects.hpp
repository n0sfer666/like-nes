#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>
#include <vector>

#include "draw_list.hpp"
#include "shape_effect_types.hpp"

namespace render {

class QuadRenderer;

class ShapeEffects {
public:
    ShapeEffects() = default;
    ShapeEffects(const ShapeEffects&) = delete;
    ShapeEffects& operator=(const ShapeEffects&) = delete;
    ~ShapeEffects() { shutdown(); }

    bool init(WGPUDevice device, WGPUQueue queue, uint32_t capacity);
    void clear() { taken_ = uploaded_ = unshaded_ = 0; }
    bool collect(const DrawList& draws, DrawKind kind, std::span<const QuadParams> params,
                 const QuadRenderer& materials);
    std::span<ShapeEffect> collected() { return std::span(ordered_).first(taken_); }
    void upload();
    bool bind(WGPURenderPassEncoder pass, DrawKind kind, uint32_t slot, const QuadRenderer& materials,
              const QuadRun& run) const;
    uint32_t unshaded() const { return unshaded_; }
    void shutdown();

private:
    WGPUQueue queue_ = nullptr;
    WGPUBuffer buffer_ = nullptr;
    std::vector<ShapeEffect> ordered_;
    uint32_t taken_ = 0;
    uint32_t uploaded_ = 0;
    uint32_t unshaded_ = 0;
};

} // namespace render
