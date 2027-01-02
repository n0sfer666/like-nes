#include "shape_import.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "outline.hpp"
#include "shape_text.hpp"

namespace framework::graphics {
namespace {

using outline::Fault;
using outline::Outline;

std::string decimal(int64_t raw) {
    const int64_t milli = outline::divide(raw * 1000, 65536);
    char text[32];
    std::snprintf(text, sizeof(text), "%s%d.%03d", milli < 0 ? "-" : "", static_cast<int>(std::abs(milli) / 1000),
                  static_cast<int>(std::abs(milli) % 1000));
    return text;
}

std::string described(const std::string& file, const Outline& drawn, const Fault& fault) {
    std::string text = file + ":" + std::to_string(fault.line != 0 ? fault.line : drawn.line) + ": " + drawn.noun + " '" +
                       drawn.name + "': " + fault.message;
    if (fault.placed) text += " at (" + decimal(fault.at.x) + ", " + decimal(fault.at.y) + ")";
    return text;
}

RibbonSrc line_of(const Drawn& drawn, const outline::Scale& scale) {
    RibbonSrc out;
    out.name = drawn.outline.name;
    out.stroke = !drawn.ribbon;
    out.recipe = out.stroke ? drawn.stroke : drawn.recipe;
    out.line = out.stroke ? drawn.stroke_line : drawn.outline.line;
    out.min_scale = static_cast<float>(std::ldexp(static_cast<double>(scale.smallest), -16));
    out.max_scale = static_cast<float>(std::ldexp(static_cast<double>(scale.largest), -16));
    return out;
}

} // namespace

bool import_shapes(const std::string& file, std::string_view text, std::vector<ShapeSrc>& shapes,
                   std::vector<RecipeSrc>& recipes, std::vector<RibbonSrc>& ribbons, std::string& error) {
    ShapeText read;
    if (!read_shape_text(file, text, read, error)) return false;
    for (const Drawn& drawn : read.drawn) {
        const bool stroked = !drawn.stroke.empty();
        RibbonSrc line = line_of(drawn, read.scale);
        ShapeSrc baked;
        Fault fault;
        const bool ok = drawn.ribbon
                            ? outline::bake_line(drawn.outline, read.scale, line, fault)
                            : outline::bake_outline(drawn.outline, read.scale, baked, fault, stroked ? &line : nullptr);
        if (!ok) {
            error = described(file, drawn.outline, fault);
            return false;
        }
        if (drawn.ribbon || stroked) ribbons.push_back(std::move(line));
        if (drawn.ribbon) continue;
        baked.recipe = drawn.recipe;
        baked.recipe_line = drawn.outline.line;
        shapes.push_back(std::move(baked));
    }
    recipes.insert(recipes.end(), read.recipes.begin(), read.recipes.end());
    return true;
}

} // namespace framework::graphics
