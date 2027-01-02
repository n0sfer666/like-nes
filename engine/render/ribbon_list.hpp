#pragma once
#include <cstdint>
#include <span>

#include "draw_list.hpp"
#include "ribbon_path.hpp"
#include "ribbon_types.hpp"
#include "shape_material.hpp"

namespace render {

class RibbonList {
public:
    RibbonList(std::span<RibbonPoint> points, std::span<RibbonShape> shapes) : points_(points), shapes_(shapes) {}

    void clear() { count_ = placed_ = rejected_ = dropped_ = coincident_ = 0; }
    bool push(DrawList& draws, int16_t layer, const RibbonPath& path, const ShapePlace& place,
              const RibbonStyle& style, const ShapeMaterial& material = {});
    void refuse() { ++rejected_; }

    std::span<const RibbonShape> shapes() const { return shapes_.first(count_); }
    std::span<const RibbonPoint> points() const { return points_.first(placed_); }
    uint32_t rejected() const { return rejected_; }
    uint32_t dropped() const { return dropped_; }
    uint32_t coincident() const { return coincident_; }

private:
    std::span<RibbonPoint> points_;
    std::span<RibbonShape> shapes_;
    uint32_t count_ = 0;
    uint32_t placed_ = 0;
    uint32_t rejected_ = 0;
    uint32_t dropped_ = 0;
    uint32_t coincident_ = 0;
};

} // namespace render
