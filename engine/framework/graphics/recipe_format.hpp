#pragma once
#include <cstddef>
#include <cstdint>

namespace framework::graphics {

inline constexpr uint8_t RECIPE_MAGIC[4] = {'L', 'N', 'R', 'C'};
inline constexpr uint32_t RECIPE_VERSION = 5;
inline constexpr uint32_t NO_RECIPE = 0xffffffffu;
inline constexpr uint32_t MAX_RECIPE_STOPS = 4;

enum class RecipePaint : uint32_t { Solid = 1, Gradient = 2, Texture = 3 };
enum class RecipeJoin : uint32_t { Miter, Bevel, Round };
enum class RecipeCap : uint32_t { Butt, Square, Round };
enum class RecipeAlong : uint32_t { Visible, Whole };

struct RecipeStop {
    float at;
    float width;
    uint32_t rgba;
};

struct RecipeDash {
    float length;
    float gap;
    float shift;
};

struct RecipeTexture {
    uint32_t along_path;
    float repeat;
};

struct RecipeRibbon {
    float width;
    uint32_t join;
    float miter;
    uint32_t cap;
    uint32_t along;
    uint32_t stop_count;
    RecipeStop stops[MAX_RECIPE_STOPS];
    RecipeDash dash;
    RecipeTexture texture;
    uint32_t once;
};
static_assert(sizeof(RecipeRibbon) == 96 && offsetof(RecipeRibbon, stops) == 24 && offsetof(RecipeRibbon, dash) == 72 &&
                  offsetof(RecipeRibbon, texture) == 84 && offsetof(RecipeRibbon, once) == 92,
              "RecipeRibbon layout pinned (zero-parse ABI)");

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
    RecipeRibbon ribbon;
};
static_assert(sizeof(RecipeRow) == 156 && offsetof(RecipeRow, axis) == 28 && offsetof(RecipeRow, ribbon) == 60,
              "RecipeRow layout pinned (zero-parse ABI)");

} // namespace framework::graphics
