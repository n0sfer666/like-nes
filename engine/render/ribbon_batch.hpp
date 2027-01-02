#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <vector>

#include "pass_format.hpp"
#include "ribbon_list.hpp"
#include "ribbon_segments.hpp"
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
              uint32_t point_capacity, RibbonBuild build = RibbonBuild::Auto);
    bool upload(const RibbonList& ribbons, const DrawList& draws, const QuadRenderer& textures, uint32_t screen_w,
                uint32_t screen_h);
    uint32_t draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const;
    bool built_on_cpu() const { return build_ == RibbonBuild::Cpu; }
    uint32_t uploaded() const { return uploaded_; }
    uint32_t culled() const { return culled_; }
    uint32_t pipelines_created() const { return pipelines_; }
    uint32_t untextured() const { return untextured_; }
    uint32_t unshaded() const { return unshaded_; }
    uint32_t unstenciled() const { return unstenciled_; }
    void shutdown();

private:
    struct Slots {
        uint32_t from = 0, to = 0;
    };

    bool make_group_layout(WGPUDevice device, RibbonBuild build);
    void build_segments();
    bool keep_visible(const RibbonList& ribbons, uint32_t taken, float screen_w, float screen_h);
    bool empty(uint32_t slot) const { return starts_[slot] == starts_[slot + 1]; }
    bool once(uint32_t slot) const { return (ordered_[path_[starts_[slot]].ribbon].flags & RIBBON_ONCE) != 0; }
    uint32_t draw_over(WGPURenderPassEncoder pass, const Slots& slots) const;
    uint32_t draw_once(WGPURenderPassEncoder pass, const Slots& slots) const;

    WGPUQueue queue_ = nullptr;
    ShapeFrame frame_;
    WGPUBindGroupLayout layout_ = nullptr;
    WGPUBindGroup group_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPURenderPipeline once_ = nullptr;
    WGPURenderPipeline erase_ = nullptr;
    WGPUBuffer points_ = nullptr;
    WGPUBuffer shapes_ = nullptr;
    std::vector<RibbonShape> ordered_;
    std::vector<uint32_t> starts_;
    std::vector<RibbonPoint> path_;
    std::vector<RibbonArm> arms_;
    std::vector<RibbonSegment> segments_;
    RibbonBuild build_ = RibbonBuild::Auto;
    uint32_t slots_ = 0;
    uint32_t uploaded_ = 0;
    uint32_t culled_ = 0;
    uint32_t untextured_ = 0;
    uint32_t unshaded_ = 0;
    uint32_t unstenciled_ = 0;
    uint32_t pipelines_ = 0;
};

} // namespace render
