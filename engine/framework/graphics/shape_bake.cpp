#include "shape_bake.hpp"

#include <limits>
#include <set>

#include "section_bake.hpp"
#include "shape_read.hpp"
#include "text_fields.hpp"

namespace framework::graphics {
namespace {

bool refuse(std::string& error, const std::string& message) {
    error = message;
    return false;
}

ShapeRow row_of(const ShapeSrc& s) {
    ShapeRow r{};
    r.vertex_count = static_cast<uint32_t>(s.vertices.size());
    r.index_count = static_cast<uint32_t>(s.indices.size());
    r.rim_index_count = s.rim_index_count;
    r.min_x = s.min_x;
    r.min_y = s.min_y;
    r.max_x = s.max_x;
    r.max_y = s.max_y;
    r.min_scale = s.min_scale;
    r.max_scale = s.max_scale;
    return r;
}

} // namespace

bool bake_shapes(std::span<const ShapeSrc> shapes, std::vector<uint8_t>& out, std::string& error,
                 std::span<const RecipeSrc> recipes) {
    out.clear();
    if (shapes.empty()) return refuse(error, "there are no shapes to bake");
    std::set<std::string> names;
    std::vector<ShapeRow> rows;
    std::vector<ShapeVertex> vertices;
    std::vector<uint16_t> indices;
    for (const ShapeSrc& s : shapes) {
        if (!core::ascii_identifier(s.name))
            return refuse(error, "shape name '" + s.name + "' must be letters, digits, '_', '-' or '.'");
        if (!names.insert(s.name).second) return refuse(error, "shape '" + s.name + "' is declared twice");
        ShapeRow row = row_of(s);
        const std::string misfit = s.recipe.empty() ? "" : recipe_misfit(recipes, s.recipe, RecipeUse::Fill);
        if (!misfit.empty()) return refuse(error, "shape '" + s.name + "' " + misfit);
        row.recipe = s.recipe.empty() ? NO_RECIPE : recipe_index(recipes, s.recipe);
        if (!shape_mesh_ok(row, s.vertices, s.indices))
            return refuse(error, "shape '" + s.name + "' has a mesh the reader would refuse");
        rows.push_back(row);
        vertices.insert(vertices.end(), s.vertices.begin(), s.vertices.end());
        indices.insert(indices.end(), s.indices.begin(), s.indices.end());
    }
    const uint64_t bytes = uint64_t{vertices.size()} * sizeof(ShapeVertex) + uint64_t{indices.size()} * sizeof(uint16_t);
    if (bytes > std::numeric_limits<int32_t>::max()) return refuse(error, "the shapes take more than 2 GiB");
    core::SectionBuilder b(rows.size() * sizeof(ShapeRow));
    uint32_t vertex_offset = b.block(vertices.data(), vertices.size() * sizeof(ShapeVertex), alignof(ShapeVertex));
    uint32_t index_offset = b.block(indices.data(), indices.size() * sizeof(uint16_t), alignof(uint16_t));
    for (std::size_t i = 0; i < rows.size(); ++i) {
        rows[i].name_offset = b.text(shapes[i].name);
        rows[i].vertex_offset = vertex_offset;
        rows[i].index_offset = index_offset;
        vertex_offset += static_cast<uint32_t>(rows[i].vertex_count * sizeof(ShapeVertex));
        index_offset += static_cast<uint32_t>(rows[i].index_count * sizeof(uint16_t));
    }
    return b.finish(SHAPE_MAGIC, SHAPE_VERSION, static_cast<uint32_t>(rows.size()), rows.data(), out, error);
}

} // namespace framework::graphics
