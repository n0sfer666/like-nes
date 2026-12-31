#pragma once
#include <cstddef>
#include <cstdint>

namespace framework::graphics {

inline constexpr uint8_t RECIPE_MAGIC[4] = {'L', 'N', 'R', 'C'};
inline constexpr uint32_t RECIPE_VERSION = 1;
inline constexpr uint32_t NO_RECIPE = 0xffffffffu;

enum class RecipePaint : uint32_t { Solid = 1, Gradient = 2, Texture = 3 };

struct RecipeRow {
    uint32_t name_offset;
    uint32_t texture_offset;
    uint32_t material_offset;
    uint32_t paint;
    uint32_t soft;
    uint32_t rgba;
    uint32_t rgba_end;
    float axis[4];
    float texels[4];
};
static_assert(sizeof(RecipeRow) == 60 && offsetof(RecipeRow, axis) == 28, "RecipeRow layout pinned (zero-parse ABI)");

} // namespace framework::graphics
