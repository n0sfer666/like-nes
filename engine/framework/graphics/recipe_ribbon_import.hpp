#pragma once
#include <string>
#include <vector>

#include "recipe_format.hpp"

namespace framework::graphics {

bool ribbon_option(const std::string& record);
bool read_ribbon_option(const std::vector<std::string>& fields, RecipeRibbon& out, std::string& why);
bool dots_seen(const RecipeRibbon& ribbon);

} // namespace framework::graphics
