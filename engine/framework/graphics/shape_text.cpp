#include "shape_text.hpp"

#include <set>
#include <utility>

#include "recipe_import.hpp"
#include "recipe_ribbon_import.hpp"
#include "text_fields.hpp"

namespace framework::graphics {
namespace {

struct Parser {
    const std::string& file;
    ShapeText& out;
    std::string& error;
    uint32_t line = 0;
    std::set<std::string> taken;
    std::string width_wanted_by;
    uint32_t width_wanted_line = 0;
    bool in_recipe = false;

    bool fail(uint32_t where, const std::string& message) {
        error = file + ":" + std::to_string(where) + ": " + message;
        return false;
    }

    bool identifier(const std::string& what, const std::string& name) {
        return core::ascii_identifier(name) ||
               fail(line, what + " name '" + name + "' must be letters, digits, '_', '-' or '.'");
    }

    bool scales(const std::vector<std::string>& f) {
        fix32 smallest, largest;
        if (f.size() != 3) return fail(line, "scale takes 2 fields: scale|<smallest>|<largest>");
        if (out.scale.largest != 0) return fail(line, "the scale is already set");
        if (!out.drawn.empty()) return fail(line, "scale must come before the first " + out.drawn.front().outline.noun);
        if (!core::parse_fix(f[1], smallest) || !core::parse_fix(f[2], largest))
            return fail(line, "scale takes plain decimals up to 32767, without an exponent");
        if (smallest.raw <= 0 || largest.raw < smallest.raw)
            return fail(line, "scale takes two positive numbers, the smallest first");
        out.scale = {smallest.raw, largest.raw};
        return true;
    }

    bool declare(const std::string& noun, const std::string& name, const std::string& recipe) {
        if (!finished()) return false;
        for (const Drawn& d : out.drawn)
            if (d.outline.name == name)
                return fail(line, d.outline.noun + " '" + name + "' is already declared on line " +
                                      std::to_string(d.outline.line));
        Drawn& drawn = out.drawn.emplace_back();
        drawn.outline.noun = noun;
        drawn.outline.name = name;
        drawn.outline.line = line;
        drawn.recipe = recipe;
        in_recipe = false;
        return true;
    }

    bool shape(const std::vector<std::string>& f) {
        if (f.size() != 3 && f.size() != 4)
            return fail(line, "shape takes 2 or 3 fields: shape|<name>|<evenodd or nonzero>|<recipe>");
        if (out.scale.largest == 0) return fail(line, "scale|<smallest>|<largest> must come before the first shape");
        if (!identifier("shape", f[1])) return false;
        if (f[2] != "evenodd" && f[2] != "nonzero")
            return fail(line, "fill rule '" + f[2] + "' is not known, use evenodd or nonzero");
        if (f.size() == 4 && !identifier("recipe", f[3])) return false;
        if (!declare("shape", f[1], f.size() == 4 ? f[3] : "")) return false;
        out.drawn.back().outline.rule = f[2] == "evenodd" ? outline::Rule::EvenOdd : outline::Rule::NonZero;
        return true;
    }

    bool ribbon(const std::vector<std::string>& f) {
        if (f.size() != 3) return fail(line, "ribbon takes 2 fields: ribbon|<name>|<recipe>");
        if (out.scale.largest == 0) return fail(line, "scale|<smallest>|<largest> must come before the first ribbon");
        if (!identifier("ribbon", f[1]) || !identifier("recipe", f[2]) || !declare("ribbon", f[1], f[2])) return false;
        out.drawn.back().ribbon = true;
        return true;
    }

    bool stroke(const std::vector<std::string>& f) {
        if (f.size() != 2) return fail(line, "stroke takes 1 field: stroke|<recipe>");
        if (out.drawn.empty() || in_recipe || out.drawn.back().ribbon)
            return fail(line, "stroke belongs to a shape, declare one above it");
        Drawn& drawn = out.drawn.back();
        if (drawn.stroke_line != 0) return fail(line, "the stroke of shape '" + drawn.outline.name + "' is already set");
        if (!identifier("recipe", f[1])) return false;
        drawn.stroke = f[1];
        drawn.stroke_line = line;
        return true;
    }

    bool recipe(const std::vector<std::string>& f) {
        RecipeSrc next;
        std::string why;
        if (!finished()) return false;
        if (!read_recipe(f, next, why)) return fail(line, why);
        for (const RecipeSrc& r : out.recipes)
            if (r.name == next.name)
                return fail(line, "recipe '" + r.name + "' is already declared on line " + std::to_string(r.line));
        next.line = line;
        out.recipes.push_back(std::move(next));
        taken.clear();
        width_wanted_by.clear();
        in_recipe = true;
        return true;
    }

    bool option(const std::vector<std::string>& f) {
        std::string why;
        if (!in_recipe) return fail(line, f[0] + " belongs to a recipe, declare one above it");
        if (!read_recipe_option(f, out.recipes.back(), taken, why)) return fail(line, why);
        if (!width_wanted_by.empty() || !ribbon_option(f[0])) return true;
        width_wanted_by = f[0];
        width_wanted_line = line;
        return true;
    }

    bool path(const std::string& raw, const std::vector<std::string>& f) {
        if (f.size() != 2) return fail(line, "path takes 1 field: path|<d>");
        if (out.drawn.empty() || in_recipe)
            return fail(line, "path belongs to a shape or a ribbon, declare one above it");
        const std::size_t from = raw.find_first_not_of(" \t", raw.find('|') + 1);
        const std::size_t column = (from == std::string::npos ? raw.size() : from) + 1;
        Drawn& drawn = out.drawn.back();
        std::string why;
        if (outline::read_path(f[1], line, column, drawn.ribbon ? outline::Ends::Any : outline::Ends::Closed,
                               drawn.outline.contours, why))
            return true;
        error = file + ":" + why;
        return false;
    }

    bool finished() {
        if (in_recipe && !width_wanted_by.empty() && !taken.contains("width"))
            return fail(width_wanted_line, width_wanted_by + " of recipe '" + out.recipes.back().name +
                                               "' needs a width: width|<units>");
        if (in_recipe && !dots_seen(out.recipes.back().ribbon))
            return fail(out.recipes.back().line, "a dash of recipe '" + out.recipes.back().name +
                                                     "' has no length and no cap, set cap round or square");
        if (out.drawn.empty() || !out.drawn.back().outline.contours.empty()) return true;
        const outline::Outline& last = out.drawn.back().outline;
        return fail(last.line, last.noun + " '" + last.name + "' has no path");
    }

    bool record(const std::string& raw) {
        const std::vector<std::string> f = core::split_fields(raw);
        if (f[0] == "scale") return scales(f);
        if (f[0] == "shape") return shape(f);
        if (f[0] == "ribbon") return ribbon(f);
        if (f[0] == "path") return path(raw, f);
        if (f[0] == "stroke") return stroke(f);
        if (f[0] == "recipe") return recipe(f);
        if (f[0] == "material" || f[0] == "edge" || ribbon_option(f[0])) return option(f);
        return fail(line, "unknown record '" + f[0] + "'; the known ones are scale, shape, ribbon, path, stroke, recipe, "
                          "material, edge, width, join, cap, profile, pattern, overlap");
    }
};

} // namespace

bool read_shape_text(const std::string& file, std::string_view text, ShapeText& out, std::string& error) {
    Parser p{file, out, error, 0, {}, {}};
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string raw(text.substr(0, end));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        ++p.line;
        raw = raw.substr(0, raw.find('#'));
        if (!core::trim(raw).empty() && !p.record(raw)) return false;
    }
    if (!p.finished()) return false;
    return !out.drawn.empty() || !out.recipes.empty() || p.fail(p.line, "the file declares no shape, ribbon or recipe");
}

} // namespace framework::graphics
