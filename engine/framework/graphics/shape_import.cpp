#include "shape_import.hpp"

#include <cstdio>
#include <cstdlib>
#include <utility>

#include "outline.hpp"
#include "recipe_import.hpp"
#include "text_fields.hpp"

namespace framework::graphics {
namespace {

using outline::Fault;
using outline::Outline;

struct Drawn {
    Outline outline;
    std::string recipe;
};

struct Parser {
    const std::string& file;
    std::string& error;
    uint32_t line = 0;
    outline::Scale scale;
    std::vector<Drawn> shapes;
    std::vector<RecipeSrc> recipes;
    bool material_taken = false, edge_taken = false, in_recipe = false;

    bool fail(uint32_t where, const std::string& message) {
        error = file + ":" + std::to_string(where) + ": " + message;
        return false;
    }

    bool scales(const std::vector<std::string>& f) {
        fix32 smallest, largest;
        if (f.size() != 3) return fail(line, "scale takes 2 fields: scale|<smallest>|<largest>");
        if (scale.largest != 0) return fail(line, "the scale is already set");
        if (!shapes.empty()) return fail(line, "scale must come before the first shape");
        if (!core::parse_fix(f[1], smallest) || !core::parse_fix(f[2], largest))
            return fail(line, "scale takes plain decimals up to 32767, without an exponent");
        if (smallest.raw <= 0 || largest.raw < smallest.raw)
            return fail(line, "scale takes two positive numbers, the smallest first");
        scale = {smallest.raw, largest.raw};
        return true;
    }

    bool shape(const std::vector<std::string>& f) {
        if (f.size() != 3 && f.size() != 4)
            return fail(line, "shape takes 2 or 3 fields: shape|<name>|<evenodd or nonzero>|<recipe>");
        if (scale.largest == 0) return fail(line, "scale|<smallest>|<largest> must come before the first shape");
        if (!core::ascii_identifier(f[1]))
            return fail(line, "shape name '" + f[1] + "' must be letters, digits, '_', '-' or '.'");
        if (f[2] != "evenodd" && f[2] != "nonzero")
            return fail(line, "fill rule '" + f[2] + "' is not known, use evenodd or nonzero");
        if (f.size() == 4 && !core::ascii_identifier(f[3]))
            return fail(line, "recipe name '" + f[3] + "' must be letters, digits, '_', '-' or '.'");
        if (!finished()) return false;
        for (const Drawn& s : shapes)
            if (s.outline.name == f[1])
                return fail(line, "shape '" + f[1] + "' is already declared on line " + std::to_string(s.outline.line));
        const outline::Rule rule = f[2] == "evenodd" ? outline::Rule::EvenOdd : outline::Rule::NonZero;
        Drawn& drawn = shapes.emplace_back();
        drawn.outline.name = f[1];
        drawn.outline.rule = rule;
        drawn.outline.line = line;
        if (f.size() == 4) drawn.recipe = f[3];
        in_recipe = false;
        return true;
    }

    bool recipe(const std::vector<std::string>& f) {
        RecipeSrc next;
        std::string why;
        if (!finished()) return false;
        if (!read_recipe(f, next, why)) return fail(line, why);
        for (const RecipeSrc& r : recipes)
            if (r.name == next.name)
                return fail(line, "recipe '" + r.name + "' is already declared on line " + std::to_string(r.line));
        next.line = line;
        recipes.push_back(std::move(next));
        material_taken = edge_taken = false;
        in_recipe = true;
        return true;
    }

    bool option(const std::vector<std::string>& f) {
        std::string why;
        if (!in_recipe) return fail(line, f[0] + " belongs to a recipe, declare one above it");
        return read_recipe_option(f, recipes.back(), f[0] == "edge" ? edge_taken : material_taken, why) ||
               fail(line, why);
    }

    bool path(const std::string& raw, const std::vector<std::string>& f) {
        if (f.size() != 2) return fail(line, "path takes 1 field: path|<d>");
        if (shapes.empty() || in_recipe) return fail(line, "path belongs to a shape, declare one above it");
        const std::size_t from = raw.find_first_not_of(" \t", raw.find('|') + 1);
        std::string why;
        if (outline::read_path(f[1], line, (from == std::string::npos ? raw.size() : from) + 1, shapes.back().outline.contours,
                               why))
            return true;
        error = file + ":" + why;
        return false;
    }

    bool finished() {
        if (shapes.empty() || !shapes.back().outline.contours.empty()) return true;
        return fail(shapes.back().outline.line, "shape '" + shapes.back().outline.name + "' has no path");
    }

    bool record(const std::string& raw) {
        const std::vector<std::string> f = core::split_fields(raw);
        if (f[0] == "scale") return scales(f);
        if (f[0] == "shape") return shape(f);
        if (f[0] == "path") return path(raw, f);
        if (f[0] == "recipe") return recipe(f);
        if (f[0] == "material" || f[0] == "edge") return option(f);
        return fail(line, "unknown record '" + f[0] + "'; the known ones are scale, shape, path, recipe, material, edge");
    }
};

std::string decimal(int64_t raw) {
    const int64_t milli = outline::divide(raw * 1000, 65536);
    char text[32];
    std::snprintf(text, sizeof(text), "%s%d.%03d", milli < 0 ? "-" : "", static_cast<int>(std::abs(milli) / 1000),
                  static_cast<int>(std::abs(milli) % 1000));
    return text;
}

std::string described(const Outline& shape, const Fault& fault) {
    std::string text = "shape '" + shape.name + "': " + fault.message;
    if (fault.placed) text += " at (" + decimal(fault.at.x) + ", " + decimal(fault.at.y) + ")";
    return text;
}

} // namespace

bool import_shapes(const std::string& file, std::string_view text, std::vector<ShapeSrc>& shapes,
                   std::vector<RecipeSrc>& recipes, std::string& error) {
    Parser p{file, error, 0, {}, {}, {}};
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string raw(text.substr(0, end));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        ++p.line;
        raw = raw.substr(0, raw.find('#'));
        if (!core::trim(raw).empty() && !p.record(raw)) return false;
    }
    if (!p.finished()) return false;
    if (p.shapes.empty() && p.recipes.empty()) return p.fail(p.line, "the file declares no shape and no recipe");
    for (const Drawn& drawn : p.shapes) {
        const Outline& s = drawn.outline;
        ShapeSrc baked;
        Fault fault;
        if (!outline::bake_outline(s, p.scale, baked, fault))
            return p.fail(fault.line != 0 ? fault.line : s.line, described(s, fault));
        baked.recipe = drawn.recipe;
        baked.recipe_line = s.line;
        shapes.push_back(std::move(baked));
    }
    recipes.insert(recipes.end(), p.recipes.begin(), p.recipes.end());
    return true;
}

} // namespace framework::graphics
