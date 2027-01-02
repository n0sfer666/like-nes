#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "outline.hpp"
#include "recipe_bake.hpp"

namespace framework::graphics {

struct Drawn {
    outline::Outline outline;
    std::string recipe;
    std::string stroke;
    uint32_t stroke_line = 0;
    bool ribbon = false;
};

struct ShapeText {
    outline::Scale scale;
    std::vector<Drawn> drawn;
    std::vector<RecipeSrc> recipes;
};

bool read_shape_text(const std::string& file, std::string_view text, ShapeText& out, std::string& error);

} // namespace framework::graphics
