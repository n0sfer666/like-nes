#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "field_shape.hpp"
#include "material_set.hpp"
#include "recipe_read.hpp"
#include "ribbon_read.hpp"
#include "ribbon_types.hpp"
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
    const RibbonTable* ribbons = nullptr;
};

struct Look {
    render::ShapePaint fill{};
    render::ShapeMaterial material{};
    bool soft = true;
};

struct RibbonLook {
    render::RibbonStyle style{};
    render::ShapeMaterial material{};
};

render::FieldBounds shape_box(const ShapeRow& row);
render::FieldBounds ribbon_box(const RibbonRow& row);

class RecipeBook {
public:
    bool load(const RecipeTable& table, const RecipeSources& sources, std::string& error);
    uint32_t count() const { return static_cast<uint32_t>(looks_.size()); }
    Look look(uint32_t recipe, const render::FieldBounds& box) const;
    RibbonLook ribbon_look(uint32_t recipe, const render::FieldBounds& box) const;

private:
    struct Line {
        render::RibbonStyle style{};
        std::array<render::RibbonStop, render::MAX_RIBBON_STOPS> stops{};
        uint32_t stop_count = 0;
    };

    static Line line_of(const RecipeRibbon& ribbon);

    std::vector<Look> looks_;
    std::vector<Line> lines_;
};

} // namespace framework::graphics
