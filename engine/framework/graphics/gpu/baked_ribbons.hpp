#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "recipe_read.hpp"
#include "ribbon_read.hpp"
#include "shape_import.hpp"
#include "shape_read.hpp"

namespace baked_ribbons {

struct Book {
    std::vector<uint64_t> bytes[3];
    framework::graphics::ShapeTable shapes;
    framework::graphics::RecipeTable recipes;
    framework::graphics::RibbonTable ribbons;
};

template <class Table>
bool open(const std::vector<uint8_t>& section, std::vector<uint64_t>& bytes, Table& table) {
    bytes.assign(section.size() / 8 + 1, 0);
    std::memcpy(bytes.data(), section.data(), section.size());
    return table.open(bytes.data(), section.size());
}

inline bool bake(const std::string& text, Book& out, std::string& error) {
    std::vector<framework::graphics::ShapeSrc> shapes;
    std::vector<framework::graphics::RecipeSrc> recipes;
    std::vector<framework::graphics::RibbonSrc> ribbons;
    std::vector<uint8_t> section;
    if (!framework::graphics::import_shapes("ribbons.shape", text, shapes, recipes, ribbons, error)) return false;
    if (!shapes.empty() && !(framework::graphics::bake_shapes(shapes, section, error, recipes) &&
                             open(section, out.bytes[0], out.shapes)))
        return false;
    if (!framework::graphics::bake_recipes(recipes, section, error) || !open(section, out.bytes[1], out.recipes))
        return false;
    return ribbons.empty() || (framework::graphics::bake_ribbons(ribbons, section, error, recipes) &&
                               open(section, out.bytes[2], out.ribbons));
}

} // namespace baked_ribbons
