#include "field_make.hpp"

#include <cmath>
#include <numbers>

namespace render {
namespace {

constexpr float PI = std::numbers::pi_v<float>;

} // namespace

Field field_circle(Point center, float radius) { return {FieldKind::Circle, center, {1, 0}, {radius}}; }

Field field_ellipse(Point center, float radius_x, float radius_y, Point dir) {
    return {FieldKind::Ellipse, center, dir, {radius_x, radius_y}};
}

Field field_ring(Point center, float inner, float outer) {
    return {FieldKind::Ring, center, {1, 0}, {(inner + outer) / 2, (outer - inner) / 2}};
}

Field field_arc(Point center, float radius, float width, Point dir, float half_angle) {
    if (half_angle >= PI && radius > 0 && width / 2 > radius) return field_circle(center, radius + width / 2);
    if (half_angle >= PI) return field_ring(center, radius - width / 2, radius + width / 2);
    if (half_angle < 0) return {FieldKind::Arc, center, dir, {}};
    return {FieldKind::Arc, center, dir, {radius, width / 2, std::sin(half_angle), std::cos(half_angle)}};
}

Field field_sector(Point center, float radius, Point dir, float half_angle) {
    if (half_angle >= PI) return field_circle(center, radius);
    if (half_angle <= 0) return {FieldKind::Sector, center, dir, {}};
    return {FieldKind::Sector, center, dir, {radius, std::sin(half_angle), std::cos(half_angle)}};
}

Field field_capsule(Point from, Point to, float radius) {
    const float x = to.x - from.x, y = to.y - from.y;
    const float length = std::hypot(x, y);
    const Point dir = length > 0 ? Point{x / length, y / length} : Point{1, 0};
    return {FieldKind::Capsule, {(from.x + to.x) / 2, (from.y + to.y) / 2}, dir, {length / 2, radius}};
}

Field field_rect(Point center, float half_x, float half_y, Point dir) {
    return {FieldKind::Rect, center, dir, {half_x, half_y}};
}

Field field_round_rect(Point center, float half_x, float half_y, float corner, Point dir) {
    return {FieldKind::RoundRect, center, dir, {half_x, half_y, corner}};
}

Field field_polygon(Point center, float radius, uint32_t sides, Point dir) {
    if (sides < 3) return {FieldKind::Polygon, center, dir, {}};
    const float half = PI / static_cast<float>(sides);
    return {FieldKind::Polygon, center, dir, {radius, half, std::sin(half), std::cos(half)}};
}

ShapePaint paint_none() {
    ShapePaint p;
    p.kind = PaintKind::None;
    return p;
}

ShapePaint paint_solid(uint32_t rgba) {
    ShapePaint p;
    p.rgba = rgba;
    return p;
}

ShapePaint paint_gradient(Point from, uint32_t rgba, Point to, uint32_t rgba_end) {
    return {PaintKind::Gradient, rgba, rgba_end, {from.x, from.y, to.x, to.y}, {}, 0};
}

ShapePaint paint_texture(uint32_t texture, float x, float y, float w, float h, float tx, float ty, float tw,
                         float th, uint32_t rgba) {
    return {PaintKind::Texture, rgba, rgba, {x, y, w, h}, {tx, ty, tw, th}, texture};
}

} // namespace render
