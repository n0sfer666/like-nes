#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <vector>

#include "field_list.hpp"

namespace render {

class QuadRenderer;

class FieldRenderer {
public:
    FieldRenderer() = default;
    FieldRenderer(const FieldRenderer&) = delete;
    FieldRenderer& operator=(const FieldRenderer&) = delete;
    ~FieldRenderer();

    bool init(WGPUDevice device, WGPUQueue queue, WGPUTextureFormat target, uint32_t shape_capacity,
              uint32_t field_capacity);
    bool upload(const FieldList& fields, const DrawList& draws, const QuadRenderer& textures,
                uint32_t screen_w, uint32_t screen_h);
    uint32_t draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const;
    uint32_t pipelines_created() const { return pipelines_; }
    uint32_t untextured() const { return untextured_; }
    void shutdown();

private:
    WGPUQueue queue_ = nullptr;
    WGPUBindGroupLayout texture_layout_ = nullptr;
    WGPUBindGroupLayout field_layout_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBuffer screen_ = nullptr;
    WGPUBuffer cells_ = nullptr;
    WGPUBuffer shapes_ = nullptr;
    WGPUBindGroup group_ = nullptr;
    WGPUTexture blank_ = nullptr;
    WGPUTextureView blank_view_ = nullptr;
    WGPUBindGroup blank_group_ = nullptr;
    std::vector<ShapeInstance> ordered_;
    uint32_t field_capacity_ = 0;
    uint32_t uploaded_ = 0;
    uint32_t untextured_ = 0;
    uint32_t pipelines_ = 0;
};

} // namespace render
