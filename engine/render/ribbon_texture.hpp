#pragma once
#include "ribbon_types.hpp"

namespace render {

bool ribbon_texture_valid(const RibbonStyle& style);
void fill_ribbon_texture(RibbonShape& shape, const RibbonStyle& style, double start);

} // namespace render
