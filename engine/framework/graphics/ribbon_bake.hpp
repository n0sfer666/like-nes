#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "recipe_bake.hpp"
#include "ribbon_format.hpp"

namespace framework::graphics {

struct RibbonSrc {
    std::string name;
    std::string recipe;
    bool stroke = false;
    uint32_t line = 0;
    float min_scale = 1, max_scale = 1;
    std::vector<RibbonLine> lines;
    std::vector<RibbonDot> points;
    uint32_t points_drawn = 0;
};

std::string ribbon_title(const RibbonSrc& ribbon);
std::string ribbon_refusal(const RibbonSrc& ribbon, std::span<const RecipeSrc> recipes);
bool bake_ribbons(std::span<const RibbonSrc> ribbons, std::vector<uint8_t>& out, std::string& error,
                  std::span<const RecipeSrc> recipes);

} // namespace framework::graphics
