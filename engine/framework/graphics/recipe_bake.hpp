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
    RecipeRibbon ribbon{};
    uint32_t line = 0;
};

enum class RecipeUse : uint32_t { Fill, Ribbon };

uint32_t recipe_index(std::span<const RecipeSrc> recipes, const std::string& name);
std::string recipe_misfit(std::span<const RecipeSrc> recipes, const std::string& name, RecipeUse use);
bool bake_recipes(std::span<const RecipeSrc> recipes, std::vector<uint8_t>& out, std::string& error);

} // namespace framework::graphics
