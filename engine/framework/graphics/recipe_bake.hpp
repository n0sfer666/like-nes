#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "recipe_format.hpp"

namespace framework::graphics {

struct RecipeSrc {
    std::string name;
    std::string texture;
    std::string material;
    RecipePaint paint = RecipePaint::Solid;
    bool soft = true;
    uint32_t rgba = 0xffffffffu;
    uint32_t rgba_end = 0xffffffffu;
    float axis[4] = {};
    float texels[4] = {};
    uint32_t line = 0;
};

uint32_t recipe_index(std::span<const RecipeSrc> recipes, const std::string& name);
bool bake_recipes(std::span<const RecipeSrc> recipes, std::vector<uint8_t>& out, std::string& error);

} // namespace framework::graphics
