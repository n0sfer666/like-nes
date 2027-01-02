#pragma once
#include <cstdint>

#include "recipe_book.hpp"
#include "ribbon_list.hpp"
#include "ribbon_read.hpp"

namespace framework::graphics {

bool push_ribbon(render::RibbonList& list, render::DrawList& draws, int16_t layer, const RibbonView& ribbon,
                 const render::ShapePlace& place, const RibbonLook& look);

} // namespace framework::graphics
