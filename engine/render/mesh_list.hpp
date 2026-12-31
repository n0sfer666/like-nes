#pragma once
#include <cstdint>
#include <span>

#include "draw_list.hpp"
#include "mesh_types.hpp"
#include "shape_material.hpp"

namespace render {

class MeshList {
public:
    explicit MeshList(std::span<MeshInstance> instances, std::span<QuadParams> params = {})
        : instances_(instances), params_(params) {}

    void clear() { count_ = rejected_ = dropped_ = 0; }
    bool push(DrawList& draws, int16_t layer, uint32_t mesh, const ShapePlace& place, const ShapePaint& fill,
              bool soft = true, const ShapeMaterial& material = {});

    std::span<const MeshInstance> instances() const { return instances_.first(count_); }
    std::span<const QuadParams> params() const { return params_; }
    uint32_t rejected() const { return rejected_; }
    uint32_t dropped() const { return dropped_; }

private:
    std::span<MeshInstance> instances_;
    std::span<QuadParams> params_;
    uint32_t count_ = 0;
    uint32_t rejected_ = 0;
    uint32_t dropped_ = 0;
};

} // namespace render
