#include "recipe_bake.hpp"

#include <algorithm>
#include <iterator>
#include <set>

#include "recipe_read.hpp"
#include "section_bake.hpp"
#include "text_fields.hpp"

namespace framework::graphics {
namespace {

RecipeRow row_of(const RecipeSrc& s) {
    RecipeRow r{};
    r.paint = static_cast<uint32_t>(s.paint);
    r.soft = s.soft ? 1u : 0u;
    r.rgba = s.rgba;
    r.rgba_end = s.rgba_end;
    std::ranges::copy(s.axis, r.axis);
    std::ranges::copy(s.texels, r.texels);
    r.ribbon = s.ribbon;
    return r;
}

std::string refusal(const RecipeSrc& s, const RecipeRow& row) {
    for (const std::string* name : {&s.name, &s.texture, &s.material}) {
        const bool optional = name != &s.name;
        if (!core::ascii_identifier(*name) && !(optional && name->empty()))
            return "name '" + *name + "' must be letters, digits, '_', '-' or '.'";
    }
    if (s.texture.empty() == (s.paint == RecipePaint::Texture) || !recipe_paint_ok(row))
        return "recipe '" + s.name + "' has a paint the reader would refuse";
    if (!recipe_ribbon_ok(row.ribbon)) return "recipe '" + s.name + "' has a line the reader would refuse";
    return {};
}

} // namespace

uint32_t recipe_index(std::span<const RecipeSrc> recipes, const std::string& name) {
    const auto at = std::ranges::find(recipes, name, &RecipeSrc::name);
    return at == recipes.end() ? NO_RECIPE : static_cast<uint32_t>(std::distance(recipes.begin(), at));
}

std::string recipe_misfit(std::span<const RecipeSrc> recipes, const std::string& name, RecipeUse use) {
    const uint32_t at = recipe_index(recipes, name);
    const std::string head = "names recipe '" + name + "', which ";
    if (at == NO_RECIPE) return head + "no .shape file declares";
    const bool drawn = recipes[at].ribbon.width > 0;
    if (drawn && use == RecipeUse::Fill) return head + "has a width and draws only ribbons and strokes";
    if (!drawn && use == RecipeUse::Ribbon) return head + "has no width and fills only shapes";
    return {};
}

bool bake_recipes(std::span<const RecipeSrc> recipes, std::vector<uint8_t>& out, std::string& error) {
    out.clear();
    error = recipes.empty() ? "there are no recipes to bake" : "";
    std::set<std::string> names;
    std::vector<RecipeRow> rows;
    core::SectionBuilder b(recipes.size() * sizeof(RecipeRow));
    for (const RecipeSrc& s : recipes) {
        RecipeRow row = row_of(s);
        error = refusal(s, row);
        if (error.empty() && !names.insert(s.name).second) error = "recipe '" + s.name + "' is declared twice";
        if (!error.empty()) return false;
        row.name_offset = b.text(s.name);
        row.texture_offset = b.text(s.texture);
        row.material_offset = b.text(s.material);
        rows.push_back(row);
    }
    if (!error.empty()) return false;
    return b.finish(RECIPE_MAGIC, RECIPE_VERSION, static_cast<uint32_t>(rows.size()), rows.data(), out, error);
}

} // namespace framework::graphics
