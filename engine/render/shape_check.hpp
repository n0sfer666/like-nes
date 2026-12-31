#pragma once
#include <span>

#include "field_types.hpp"
#include "shape_material.hpp"

namespace render {

bool all_finite(std::span<const float> values);
bool unit_dir(Point dir);
bool place_valid(const ShapePlace& place);
bool paint_valid(const ShapePaint& paint);
bool material_valid(const ShapeMaterial& material);
bool material_fits(const ShapeMaterial& material, uint32_t at, std::span<const QuadParams> params);

} // namespace render
