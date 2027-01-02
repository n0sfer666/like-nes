#pragma once
#include <cstdint>
#include <vector>

#include "draw_list.hpp"
#include "field_batch.hpp"
#include "field_list.hpp"
#include "gpu.hpp"
#include "mesh_batch.hpp"
#include "mesh_list.hpp"
#include "quad_batch.hpp"
#include "ribbon_batch.hpp"
#include "ribbon_list.hpp"
#include "shape_material.hpp"

namespace renderload {

enum class Dressing { Plain, Half, Effect };

struct ShapeCounts {
    uint32_t ribbons = 0, fields = 0, meshes = 0;
    uint32_t total() const { return ribbons + fields + meshes; }
};

struct FrameView {
    uint32_t w = 0, h = 0, tick = 0;
};

inline constexpr ShapeCounts SCENE_SHAPES{300, 300, 500};
inline constexpr uint32_t RIBBON_POINTS = 32;
inline constexpr uint32_t MESH_BORDER = 24;
inline constexpr uint32_t MESH_VERTICES = 2 * MESH_BORDER + 1;

class Shapes {
public:
    explicit Shapes(const ShapeCounts& room);

    bool init(const GpuContext& gpu, render::QuadRenderer& quads, WGPUTextureFormat format);
    bool upload(const render::QuadRenderer& quads, const ShapeCounts& counts, Dressing dressing,
                const FrameView& frame);
    bool draw(WGPURenderPassEncoder pass, const render::QuadRenderer& quads) const;
    uint32_t draws() const { return built_; }

private:
    bool load_mesh();
    bool push_ribbon(uint32_t index, const FrameView& frame, const render::ShapeMaterial& material);
    bool push_field(uint32_t index, const FrameView& frame, const render::ShapeMaterial& material);
    bool push_mesh(uint32_t index, const FrameView& frame, const render::ShapeMaterial& material);

    ShapeCounts room_;
    std::vector<render::DrawItem> items_;
    std::vector<uint64_t> keys_;
    std::vector<render::DrawRun> runs_;
    std::vector<render::RibbonPoint> points_;
    std::vector<render::RibbonShape> ribbon_room_;
    std::vector<render::FieldCell> cells_;
    std::vector<render::ShapeInstance> field_room_;
    std::vector<render::MeshInstance> mesh_room_;
    std::vector<render::QuadParams> field_params_, mesh_params_;
    render::DrawList draws_;
    render::RibbonList ribbon_list_;
    render::FieldList field_list_;
    render::MeshList mesh_list_;
    render::RibbonRenderer ribbons_;
    render::FieldRenderer fields_;
    render::MeshRenderer meshes_;
    render::ShapeMaterial effect_;
    uint32_t built_ = 0;
};

} // namespace renderload
