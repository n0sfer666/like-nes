#pragma once
#include <cstdint>
#include <span>

#include "draw_list.hpp"
#include "mesh_types.hpp"

namespace render {

class MeshList {
public:
    explicit MeshList(std::span<MeshInstance> instances) : instances_(instances) {}

    void clear() { count_ = rejected_ = dropped_ = 0; }
    bool push(DrawList& draws, int16_t layer, uint32_t mesh, const ShapePlace& place, const ShapePaint& fill,
              bool soft = true);

    std::span<const MeshInstance> instances() const { return instances_.first(count_); }
    uint32_t rejected() const { return rejected_; }
    uint32_t dropped() const { return dropped_; }

private:
    std::span<MeshInstance> instances_;
    uint32_t count_ = 0;
    uint32_t rejected_ = 0;
    uint32_t dropped_ = 0;
};

} // namespace render
