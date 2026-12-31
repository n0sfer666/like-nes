#include "recipe_book.hpp"

#include <algorithm>
#include <cstring>
#include <optional>
#include <utility>

namespace framework::graphics {
namespace {

static_assert(static_cast<uint32_t>(RecipePaint::Solid) == static_cast<uint32_t>(render::PaintKind::Solid));
static_assert(static_cast<uint32_t>(RecipePaint::Gradient) == static_cast<uint32_t>(render::PaintKind::Gradient));
static_assert(static_cast<uint32_t>(RecipePaint::Texture) == static_cast<uint32_t>(render::PaintKind::Texture));

std::optional<uint32_t> texture_of(const char* name, std::span<const NamedTexture> textures) {
    for (const NamedTexture& t : textures)
        if (t.name != nullptr && std::strcmp(t.name, name) == 0) return t.texture;
    return std::nullopt;
}

bool material_of(const char* name, std::span<const render::MaterialSet* const> sets, render::ShapeMaterial& out,
                 std::string& why) {
    why = "is in none of the loaded sets";
    for (const render::MaterialSet* set : sets) {
        const std::optional<uint32_t> found = set == nullptr ? std::nullopt : set->find(name);
        if (!found) continue;
        why = "is not marked shapes in its .mat";
        if (!set->shapes(*found)) continue;
        out = {*found, set->defaults(*found)};
        return true;
    }
    return false;
}

} // namespace

render::FieldBounds shape_box(const ShapeRow& row) { return {row.min_x, row.min_y, row.max_x, row.max_y}; }

bool RecipeBook::load(const RecipeTable& table, const RecipeSources& sources, std::string& error) {
    looks_.clear();
    std::vector<Look> looks;
    for (uint32_t i = 0; i < table.count(); ++i) {
        const RecipeRow& row = *table.row(i);
        const std::string recipe = std::string("recipe '") + table.name(i) + "': ";
        Look next;
        next.fill.kind = static_cast<render::PaintKind>(row.paint);
        next.fill.rgba = row.rgba;
        next.fill.rgba_end = row.rgba_end;
        std::ranges::copy(row.axis, next.fill.axis);
        std::ranges::copy(row.texels, next.fill.texels);
        next.soft = row.soft != 0;
        if (next.fill.kind == render::PaintKind::Texture) {
            const std::optional<uint32_t> texture = texture_of(table.texture(i), sources.textures);
            if (!texture) {
                error = recipe + "texture '" + table.texture(i) + "' is not among the given ones";
                return false;
            }
            next.fill.texture = *texture;
        }
        std::string why;
        const char* material = table.material(i);
        if (*material != '\0' && !material_of(material, sources.materials, next.material, why)) {
            error = recipe + "material '" + material + "' " + why;
            return false;
        }
        looks.push_back(next);
    }
    for (uint32_t i = 0; sources.shapes != nullptr && i < sources.shapes->count(); ++i) {
        const uint32_t recipe = sources.shapes->shape(i).row->recipe;
        if (recipe == NO_RECIPE || recipe < looks.size()) continue;
        error = std::string("shape '") + sources.shapes->name(i) + "' names recipe " + std::to_string(recipe) +
                " of " + std::to_string(looks.size());
        return false;
    }
    looks_ = std::move(looks);
    return true;
}

Look RecipeBook::look(uint32_t recipe, const render::FieldBounds& box) const {
    if (recipe >= looks_.size()) return {};
    Look out = looks_[recipe];
    const float w = box.max_x - box.min_x, h = box.max_y - box.min_y;
    float (&axis)[4] = out.fill.axis;
    if (out.fill.kind == render::PaintKind::Solid) return out;
    const bool gradient = out.fill.kind == render::PaintKind::Gradient;
    axis[0] = box.min_x + axis[0] * w;
    axis[1] = box.min_y + axis[1] * h;
    axis[2] = gradient ? box.min_x + axis[2] * w : axis[2] * w;
    axis[3] = gradient ? box.min_y + axis[3] * h : axis[3] * h;
    return out;
}

} // namespace framework::graphics
