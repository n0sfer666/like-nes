#pragma once
#include <cstdint>
#include <span>

#include "draw_list.hpp"
#include "field_types.hpp"
#include "shape_material.hpp"

namespace render {

class FieldList {
public:
    FieldList(std::span<FieldCell> cells, std::span<ShapeInstance> shapes, std::span<QuadParams> params = {});

    void clear();
    bool push(DrawList& draws, int16_t layer, std::span<const Field> fields, const ShapePlace& place,
              const ShapeStyle& style, const ShapeMaterial& material = {});
    bool push(DrawList& draws, int16_t layer, const Field& field, const ShapePlace& place,
              const ShapeStyle& style, const ShapeMaterial& material = {});

    std::span<const FieldCell> cells() const { return cells_.first(cell_count_); }
    std::span<const ShapeInstance> shapes() const { return shapes_.first(shape_count_); }
    std::span<const QuadParams> params() const { return params_; }
    uint32_t rejected() const { return rejected_; }
    uint32_t dropped() const { return dropped_; }

private:
    std::span<FieldCell> cells_;
    std::span<ShapeInstance> shapes_;
    std::span<QuadParams> params_;
    uint32_t cell_count_ = 0;
    uint32_t shape_count_ = 0;
    uint32_t rejected_ = 0;
    uint32_t dropped_ = 0;
};

} // namespace render
