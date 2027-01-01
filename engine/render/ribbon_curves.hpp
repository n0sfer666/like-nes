#pragma once
#include <cstdint>
#include <span>

#include "field_types.hpp"

namespace render {

bool ribbon_bezier(std::span<const Point> controls, float tolerance, std::span<Point> to, uint32_t& count);
bool ribbon_catmull_rom(std::span<const Point> through, float tolerance, std::span<Point> to, uint32_t& count,
                        bool closed = false);

} // namespace render
