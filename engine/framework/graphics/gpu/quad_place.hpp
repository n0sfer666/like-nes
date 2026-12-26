#pragma once
#include "fixmath.hpp"
#include "quad_types.hpp"

namespace framework::graphics {

bool place_quad(Vec2 center, Vec2 half, Vec2 dir, render::Quad& out);

} // namespace framework::graphics
