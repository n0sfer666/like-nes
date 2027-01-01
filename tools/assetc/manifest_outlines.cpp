#include "manifest_outlines.hpp"

#include <cstdio>
#include <string_view>
#include <utility>

#include "bakers.hpp"
#include "platform_fs.hpp"
#include "shape_import.hpp"

namespace asset::manifest {
namespace {

constexpr size_t MAX_SHAPE_BYTES = 4u << 20;

void report(const framework::graphics::ShapeSrc& s) {
    std::printf("[assetc] shape %s: points %u -> %u, %zu vertices, %zu triangles\n", s.name.c_str(), s.points_drawn,
                s.points_kept, s.vertices.size(), s.indices.size() / 3);
}

void report(const framework::graphics::RibbonSrc& s) {
    std::printf("[assetc] %s: points %u -> %zu, lines %zu\n", framework::graphics::ribbon_title(s).c_str(),
                s.points_drawn, s.points.size(), s.lines.size());
}

bool fits(Bake& b, const Outlines& outlines, const std::string& name, uint32_t line, const std::string& why) {
    return why.empty() || bake_fail(b, outlines.lines.at(name),
                                    outlines.files.at(name) + ":" + std::to_string(line) + ": " + why);
}

bool recipes_known(Bake& b, const Outlines& outlines) {
    for (const framework::graphics::ShapeSrc& s : outlines.shapes) {
        if (s.recipe.empty()) continue;
        const std::string misfit =
            framework::graphics::recipe_misfit(outlines.recipes, s.recipe, framework::graphics::RecipeUse::Fill);
        if (!fits(b, outlines, s.name, s.recipe_line, misfit.empty() ? "" : "shape '" + s.name + "' " + misfit))
            return false;
    }
    for (const framework::graphics::RibbonSrc& s : outlines.ribbons)
        if (!fits(b, outlines, s.name, s.line, framework::graphics::ribbon_refusal(s, outlines.recipes))) return false;
    return true;
}

bool name_free(Bake& b, const Record& r, const std::string& file, const std::string& title, const std::string& name,
               Outlines& out) {
    const auto [first, fresh] = out.files.emplace(name, file);
    if (!fresh) return bake_fail(b, r.line, file + ": " + title + " is already declared in " + first->second);
    out.lines.emplace(name, r.line);
    return true;
}

}

bool gather_outlines(Bake& b, const Record& r, const std::string& file, Outlines& out) {
    out.line = r.line;
    std::vector<uint8_t> bytes;
    if (!platform::read_bytes_capped(file, bytes, MAX_SHAPE_BYTES))
        return bake_fail(b, r.line, "cannot read " + file + " (missing, unreadable or over 4 MiB)");
    std::vector<framework::graphics::ShapeSrc> got;
    std::vector<framework::graphics::RecipeSrc> recipes;
    std::vector<framework::graphics::RibbonSrc> ribbons;
    std::string why;
    if (!framework::graphics::import_shapes(file, std::string(bytes.begin(), bytes.end()), got, recipes,
                                            ribbons, why))
        return bake_fail(b, r.line, why);
    for (framework::graphics::RecipeSrc& s : recipes) {
        const auto [first, fresh] = out.recipe_files.emplace(s.name, file);
        if (!fresh)
            return bake_fail(b, r.line, file + ":" + std::to_string(s.line) + ": recipe '" + s.name +
                                            "' is already declared in " + first->second);
        out.recipes.push_back(std::move(s));
    }
    for (framework::graphics::ShapeSrc& s : got) {
        if (!name_free(b, r, file, "shape '" + s.name + "'", s.name, out)) return false;
        report(s);
        out.shapes.push_back(std::move(s));
    }
    for (framework::graphics::RibbonSrc& s : ribbons) {
        if (!s.stroke && !name_free(b, r, file, framework::graphics::ribbon_title(s), s.name, out)) return false;
        report(s);
        out.ribbons.push_back(std::move(s));
    }
    return true;
}

bool finish_outlines(Bake& b, const Outlines& outlines) {
    if (!recipes_known(b, outlines)) return false;
    std::vector<uint8_t> table;
    std::string why;
    if (!outlines.shapes.empty()) {
        if (!framework::graphics::bake_shapes(outlines.shapes, table, why, outlines.recipes))
            return bake_fail(b, outlines.line, why);
        bakers::push_table("shapes", std::move(table), b.assets);
    }
    if (!outlines.ribbons.empty()) {
        if (!framework::graphics::bake_ribbons(outlines.ribbons, table, why, outlines.recipes))
            return bake_fail(b, outlines.line, why);
        bakers::push_table("ribbons", std::move(table), b.assets);
    }
    if (outlines.recipes.empty()) return true;
    if (!framework::graphics::bake_recipes(outlines.recipes, table, why)) return bake_fail(b, outlines.line, why);
    bakers::push_table("recipes", std::move(table), b.assets);
    return true;
}
}
