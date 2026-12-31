#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <vector>

#include "pass_format.hpp"
#include "ribbon_list.hpp"
#include "shape_frame.hpp"

namespace render {

class QuadRenderer;

class RibbonRenderer {
public:
    RibbonRenderer() = default;
    RibbonRenderer(const RibbonRenderer&) = delete;
    RibbonRenderer& operator=(const RibbonRenderer&) = delete;
    ~RibbonRenderer();

    bool init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, uint32_t ribbon_capacity,
              uint32_t point_capacity);
    bool upload(const RibbonList& ribbons, const DrawList& draws, const QuadRenderer& textures, uint32_t screen_w,
                uint32_t screen_h);
    uint32_t draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const;
    uint32_t uploaded() const { return uploaded_; }
    uint32_t pipelines_created() const { return pipelines_; }
    uint32_t untextured() const { return untextured_; }
    void shutdown();

private:
    bool order_points(const RibbonList& ribbons, uint32_t taken, uint32_t& placed);

    WGPUQueue queue_ = nullptr;
    ShapeFrame frame_;
    WGPUBindGroupLayout layout_ = nullptr;
    WGPUBindGroup group_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBuffer points_ = nullptr;
    WGPUBuffer shapes_ = nullptr;
    std::vector<RibbonShape> ordered_;
    std::vector<RibbonPoint> path_;
    uint32_t uploaded_ = 0;
    uint32_t untextured_ = 0;
    uint32_t pipelines_ = 0;
};

} // namespace render
