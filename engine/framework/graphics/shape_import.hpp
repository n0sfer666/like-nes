#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "shape_bake.hpp"

namespace framework::graphics {

bool import_shapes(const std::string& file, std::string_view text, std::vector<ShapeSrc>& out, std::string& error);

} // namespace framework::graphics
