#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "field_shape.hpp"
#include "material_set.hpp"
#include "recipe_read.hpp"
#include "shape_material.hpp"
#include "shape_read.hpp"

namespace framework::graphics {

struct NamedTexture {
    const char* name = nullptr;
    uint32_t texture = 0;
};

struct RecipeSources {
    std::span<const NamedTexture> textures;
    std::span<const render::MaterialSet* const> materials;
    const ShapeTable* shapes = nullptr;
};

struct Look {
    render::ShapePaint fill{};
    render::ShapeMaterial material{};
    bool soft = true;
};

render::FieldBounds shape_box(const ShapeRow& row);

class RecipeBook {
public:
    bool load(const RecipeTable& table, const RecipeSources& sources, std::string& error);
    uint32_t count() const { return static_cast<uint32_t>(looks_.size()); }
    Look look(uint32_t recipe, const render::FieldBounds& box) const;

private:
    std::vector<Look> looks_;
};

} // namespace framework::graphics
