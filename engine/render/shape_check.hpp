#pragma once
#include <span>

#include "field_types.hpp"

namespace render {

bool all_finite(std::span<const float> values);
bool unit_dir(Point dir);
bool place_valid(const ShapePlace& place);
bool paint_valid(const ShapePaint& paint);

} // namespace render
