#include "ribbon_bake.hpp"

#include <algorithm>
#include <set>

#include "ribbon_read.hpp"
#include "section_bake.hpp"
#include "text_fields.hpp"

namespace framework::graphics {
namespace {

RibbonRow row_of(const RibbonSrc& s, std::span<const RecipeSrc> recipes) {
    RibbonRow r{};
    r.recipe = recipe_index(recipes, s.recipe);
    const float width = recipes[r.recipe].ribbon.width;
    r.line_count = static_cast<uint32_t>(s.lines.size());
    r.point_count = static_cast<uint32_t>(s.points.size());
    r.min_scale = s.min_scale;
    r.max_scale = s.max_scale;
    if (s.points.empty()) return r;
    const auto [left, right] = std::ranges::minmax(s.points, {}, &RibbonDot::x);
    const auto [top, bottom] = std::ranges::minmax(s.points, {}, &RibbonDot::y);
    r.min_x = left.x - width / 2;
    r.min_y = top.y - width / 2;
    r.max_x = right.x + width / 2;
    r.max_y = bottom.y + width / 2;
    return r;
}

} // namespace

std::string ribbon_title(const RibbonSrc& s) { return (s.stroke ? "the stroke of shape '" : "ribbon '") + s.name + "'"; }

std::string ribbon_refusal(const RibbonSrc& s, std::span<const RecipeSrc> recipes) {
    if (!core::ascii_identifier(s.name))
        return "ribbon name '" + s.name + "' must be letters, digits, '_', '-' or '.'";
    const std::string misfit = recipe_misfit(recipes, s.recipe, RecipeUse::Ribbon);
    if (!misfit.empty()) return ribbon_title(s) + " " + misfit;
    const RibbonRow row = row_of(s, recipes);
    if (!s.points.empty() && !(row.min_x < row.max_x && row.min_y < row.max_y))
        return ribbon_title(s) + " is thinner than a float can hold at this place";
    return ribbon_lines_ok(row, s.lines, s.points) ? "" : ribbon_title(s) + " has lines the reader would refuse";
}

bool bake_ribbons(std::span<const RibbonSrc> ribbons, std::vector<uint8_t>& out, std::string& error,
                  std::span<const RecipeSrc> recipes) {
    out.clear();
    error = ribbons.empty() ? "there are no ribbons to bake" : "";
    std::set<std::string> names;
    std::vector<RibbonRow> rows;
    std::vector<RibbonLine> lines;
    std::vector<RibbonDot> points;
    for (const RibbonSrc& s : ribbons) {
        error = ribbon_refusal(s, recipes);
        if (error.empty() && !names.insert(s.name).second) error = "ribbon '" + s.name + "' is declared twice";
        if (!error.empty()) return false;
        rows.push_back(row_of(s, recipes));
        lines.insert(lines.end(), s.lines.begin(), s.lines.end());
        points.insert(points.end(), s.points.begin(), s.points.end());
    }
    if (!error.empty()) return false;
    core::SectionBuilder b(rows.size() * sizeof(RibbonRow));
    uint32_t line_offset = b.block(lines.data(), lines.size() * sizeof(RibbonLine), alignof(RibbonLine));
    uint32_t point_offset = b.block(points.data(), points.size() * sizeof(RibbonDot), alignof(RibbonDot));
    for (std::size_t i = 0; i < rows.size(); ++i) {
        rows[i].name_offset = b.text(ribbons[i].name);
        rows[i].line_offset = line_offset;
        rows[i].point_offset = point_offset;
        line_offset += static_cast<uint32_t>(rows[i].line_count * sizeof(RibbonLine));
        point_offset += static_cast<uint32_t>(rows[i].point_count * sizeof(RibbonDot));
    }
    return b.finish(RIBBON_MAGIC, RIBBON_VERSION, static_cast<uint32_t>(rows.size()), rows.data(), out, error);
}

} // namespace framework::graphics
