#pragma once
#include <span>

#include "field_types.hpp"

namespace render {

bool field_valid(const Field& field);
FieldCell field_cell(const Field& field, float pixel);

struct FieldBounds {
    float min_x = 0, min_y = 0, max_x = 0, max_y = 0;
};

FieldBounds cells_bounds(std::span<const FieldCell> cells, float merge);
FieldBounds field_bounds(std::span<const Field> fields, float merge = 0);

} // namespace render
