#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "ribbon_bake.hpp"
#include "shape_bake.hpp"

namespace framework::graphics {

bool import_shapes(const std::string& file, std::string_view text, std::vector<ShapeSrc>& shapes,
                   std::vector<RecipeSrc>& recipes, std::vector<RibbonSrc>& ribbons, std::string& error);

} // namespace framework::graphics
