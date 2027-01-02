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

static_assert(static_cast<uint32_t>(RecipeJoin::Miter) == static_cast<uint32_t>(render::RibbonJoin::Miter));
static_assert(static_cast<uint32_t>(RecipeJoin::Bevel) == static_cast<uint32_t>(render::RibbonJoin::Bevel));
static_assert(static_cast<uint32_t>(RecipeJoin::Round) == static_cast<uint32_t>(render::RibbonJoin::Round));
static_assert(static_cast<uint32_t>(RecipeCap::Butt) == static_cast<uint32_t>(render::RibbonCap::Butt));
static_assert(static_cast<uint32_t>(RecipeCap::Square) == static_cast<uint32_t>(render::RibbonCap::Square));
static_assert(static_cast<uint32_t>(RecipeCap::Round) == static_cast<uint32_t>(render::RibbonCap::Round));
static_assert(static_cast<uint32_t>(RecipeAlong::Visible) == static_cast<uint32_t>(render::RibbonProfile::Visible));
static_assert(static_cast<uint32_t>(RecipeAlong::Whole) == static_cast<uint32_t>(render::RibbonProfile::Whole));
static_assert(MAX_RECIPE_STOPS == render::MAX_RIBBON_STOPS);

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

std::string misnamed(const std::string& who, uint32_t recipe, const RecipeTable& table, bool ribbon) {
    if (recipe >= table.count())
        return who + "names recipe " + std::to_string(recipe) + " of " + std::to_string(table.count());
    const bool drawn = table.row(recipe)->ribbon.width > 0;
    if (drawn == ribbon) return {};
    return who + "names recipe '" + table.name(recipe) + "', which " +
           (drawn ? "has a width and draws only ribbons and strokes" : "has no width and fills only shapes");
}

std::string misnamed(const RecipeTable& table, const RecipeSources& sources) {
    std::string error;
    for (uint32_t i = 0; sources.shapes != nullptr && error.empty() && i < sources.shapes->count(); ++i) {
        const uint32_t recipe = sources.shapes->shape(i).row->recipe;
        if (recipe != NO_RECIPE)
            error = misnamed(std::string("shape '") + sources.shapes->name(i) + "' ", recipe, table, false);
    }
    for (uint32_t i = 0; sources.ribbons != nullptr && error.empty() && i < sources.ribbons->count(); ++i)
        error = misnamed(std::string("ribbon '") + sources.ribbons->name(i) + "' ",
                         sources.ribbons->ribbon(i).row->recipe, table, true);
    return error;
}

} // namespace

render::FieldBounds shape_box(const ShapeRow& row) { return {row.min_x, row.min_y, row.max_x, row.max_y}; }

render::FieldBounds ribbon_box(const RibbonRow& row) { return {row.min_x, row.min_y, row.max_x, row.max_y}; }

RecipeBook::Line RecipeBook::line_of(const RecipeRibbon& r) {
    Line line;
    if (r.width == 0) return line;
    line.style.width = r.width;
    line.style.join = static_cast<render::RibbonJoin>(r.join);
    line.style.miter = r.miter;
    line.style.cap = static_cast<render::RibbonCap>(r.cap);
    line.style.along = static_cast<render::RibbonProfile>(r.along);
    line.style.dash = {r.dash.length, r.dash.gap, r.dash.shift};
    line.style.texture = {r.texture.along_path != 0, r.texture.repeat};
    line.style.once = r.once != 0;
    line.stop_count = r.stop_count;
    std::ranges::transform(r.stops, line.stops.begin(),
                           [](const RecipeStop& s) { return render::RibbonStop{s.at, s.width, s.rgba}; });
    return line;
}

bool RecipeBook::load(const RecipeTable& table, const RecipeSources& sources, std::string& error) {
    looks_.clear();
    lines_.clear();
    std::vector<Look> looks;
    std::vector<Line> lines;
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
        lines.push_back(line_of(row.ribbon));
    }
    const std::string misfit = misnamed(table, sources);
    if (!misfit.empty()) {
        error = misfit;
        return false;
    }
    looks_ = std::move(looks);
    lines_ = std::move(lines);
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

RibbonLook RecipeBook::ribbon_look(uint32_t recipe, const render::FieldBounds& box) const {
    const Look paint = look(recipe, box);
    RibbonLook out{{}, paint.material};
    if (recipe < lines_.size()) {
        const Line& line = lines_[recipe];
        out.style = line.style;
        out.style.profile = std::span(line.stops).first(line.stop_count);
    }
    out.style.fill = paint.fill;
    if (out.style.texture.along_path) std::ranges::copy(looks_[recipe].fill.axis, out.style.fill.axis);
    out.style.soft = paint.soft;
    return out;
}

} // namespace framework::graphics
