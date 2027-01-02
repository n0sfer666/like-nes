#pragma once
#include <span>

#include "ribbon_types.hpp"

namespace render {

void fill_ribbon_box(RibbonShape& shape, std::span<const RibbonPoint> path);
float ribbon_margin(const RibbonShape& shape);
bool ribbon_off_screen(const RibbonShape& shape, std::span<const RibbonPoint> path, float screen_w, float screen_h);

} // namespace render
