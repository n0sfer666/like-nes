#pragma once
#include "ribbon_types.hpp"

namespace render {

bool dash_valid(const RibbonDash& dash);
bool dash_invisible(const RibbonStyle& style);
void fill_ribbon_dash(RibbonShape& shape, const RibbonStyle& style, double start);

} // namespace render
