#pragma once
#include <set>
#include <string>
#include <vector>

#include "recipe_bake.hpp"

namespace framework::graphics {

bool read_recipe(const std::vector<std::string>& fields, RecipeSrc& out, std::string& why);
bool read_recipe_option(const std::vector<std::string>& fields, RecipeSrc& recipe, std::set<std::string>& taken,
                        std::string& why);

} // namespace framework::graphics
