#pragma once
#include <cstdint>

namespace render {

inline constexpr uint32_t MAX_SHAPE_FIELDS = 16;

enum class FieldKind : uint32_t { Circle, Ellipse, Ring, Arc, Sector, Capsule, Rect, RoundRect, Polygon };

struct Point {
    float x = 0, y = 0;
};

struct Field {
    FieldKind kind = FieldKind::Circle;
    Point at{};
    Point dir{1, 0};
    float size[4] = {};
};

struct ShapePlace {
    Point at{};
    Point dir{1, 0};
    float scale = 1;
};

enum class PaintKind : uint32_t { None, Solid, Gradient, Texture };

struct ShapePaint {
    PaintKind kind = PaintKind::Solid;
    uint32_t rgba = 0xffffffffu;
    uint32_t rgba_end = 0xffffffffu;
    float axis[4] = {};
    float texels[4] = {};
    uint32_t texture = 0;
};

struct ShapeStyle {
    ShapePaint fill{};
    float stroke = 0;
    uint32_t stroke_rgba = 0xffffffffu;
    float merge = 0;
    bool soft = true;
};

struct FieldCell {
    float x = 0, y = 0, dx = 1, dy = 0;
    float size[4] = {};
    uint32_t kind = 0;
    float fade = 1;
};
static_assert(sizeof(FieldCell) == 40);

struct ShapeInstance {
    float place[4] = {};
    float bounds[4] = {};
    float scale = 1, merge = 0, stroke = 0, stroke_fade = 1;
    uint32_t first = 0, count = 0, flags = 0, stroke_rgba = 0;
    uint32_t rgba = 0, rgba_end = 0;
    float axis[4] = {};
    float texels[4] = {};
};
static_assert(sizeof(ShapeInstance) == 104);

inline constexpr uint32_t SHAPE_PAINT_MASK = 3;
inline constexpr uint32_t SHAPE_SOFT = 4;

} // namespace render
