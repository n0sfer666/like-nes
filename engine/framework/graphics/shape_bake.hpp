#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "recipe_bake.hpp"
#include "shape_format.hpp"

namespace framework::graphics {

struct ShapeSrc {
    std::string name;
    float min_x = 0, min_y = 0, max_x = 0, max_y = 0;
    float min_scale = 1, max_scale = 1;
    std::vector<ShapeVertex> vertices;
    std::vector<uint16_t> indices;
    uint32_t rim_index_count = 0;
    uint32_t points_drawn = 0;
    uint32_t points_kept = 0;
    std::string recipe;
    uint32_t recipe_line = 0;
};

bool bake_shapes(std::span<const ShapeSrc> shapes, std::vector<uint8_t>& out, std::string& error,
                 std::span<const RecipeSrc> recipes = {});

} // namespace framework::graphics
