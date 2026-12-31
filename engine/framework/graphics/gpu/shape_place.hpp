#pragma once
#include "field_types.hpp"
#include "viewport.hpp"

namespace framework::graphics {

render::ShapePlace place_shape(Vec2 at, Vec2 dir, fix32 scale, const Viewport& view, Vec2 center);

} // namespace framework::graphics
