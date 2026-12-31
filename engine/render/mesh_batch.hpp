#pragma once
#include <webgpu/webgpu.h>

#include <cstdint>
#include <span>
#include <vector>

#include "mesh_list.hpp"
#include "mesh_middles.hpp"
#include "pass_format.hpp"
#include "shape_effects.hpp"
#include "shape_frame.hpp"

namespace render {

class MeshRenderer {
public:
    MeshRenderer() = default;
    MeshRenderer(const MeshRenderer&) = delete;
    MeshRenderer& operator=(const MeshRenderer&) = delete;
    ~MeshRenderer();

    bool init(WGPUDevice device, WGPUQueue queue, const PassFormat& target, uint32_t capacity,
              float least_middle = 0);
    bool load(std::span<const MeshVertex> vertices, std::span<const uint16_t> indices,
              std::span<const MeshPart> parts);
    bool upload(const MeshList& meshes, const DrawList& draws, const QuadRenderer& textures, uint32_t screen_w,
                uint32_t screen_h);
    uint32_t draw(WGPURenderPassEncoder pass, const QuadRenderer& textures, const QuadRun& run) const;
    uint32_t draw_middles(WGPURenderPassEncoder pass, uint32_t first, uint32_t end) const;
    uint32_t uploaded() const { return uploaded_; }
    uint32_t middles() const { return middles_.count(); }
    float depth_at(uint32_t meshes_below) const { return middles_.z(meshes_below * 2); }
    float width() const { return width_; }
    float height() const { return height_; }
    uint32_t mesh_count() const { return static_cast<uint32_t>(parts_.size()); }
    uint32_t pipelines_created() const { return pipelines_; }
    uint32_t untextured() const { return untextured_; }
    uint32_t missing() const { return missing_; }
    uint32_t unshaded() const { return effects_.unshaded(); }
    void shutdown();

private:
    struct MeshBox {
        float at[4] = {};
    };

    static MeshBox box_of(std::span<const MeshVertex> corners);
    void unload();
    void bind(WGPURenderPassEncoder pass, WGPUBindGroup texture) const;

    WGPUDevice device_ = nullptr;
    WGPUQueue queue_ = nullptr;
    ShapeFrame frame_;
    ShapeEffects effects_;
    MeshMiddles middles_;
    WGPUBindGroupLayout layout_ = nullptr;
    WGPUBindGroup group_ = nullptr;
    WGPURenderPipeline pipeline_ = nullptr;
    WGPUBuffer vertices_ = nullptr;
    WGPUBuffer indices_ = nullptr;
    WGPUBuffer instances_ = nullptr;
    std::vector<MeshPart> parts_;
    std::vector<MeshBox> boxes_;
    std::vector<MeshInstance> ordered_;
    float width_ = 0;
    float height_ = 0;
    uint32_t uploaded_ = 0;
    uint32_t untextured_ = 0;
    uint32_t missing_ = 0;
    uint32_t pipelines_ = 0;
};

} // namespace render
