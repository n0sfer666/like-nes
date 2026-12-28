#pragma once
#include <cstdint>

#include "field_types.hpp"

namespace render {

Field field_circle(Point center, float radius);
Field field_ellipse(Point center, float radius_x, float radius_y, Point dir = {1, 0});
Field field_ring(Point center, float inner, float outer);
Field field_arc(Point center, float radius, float width, Point dir, float half_angle);
Field field_sector(Point center, float radius, Point dir, float half_angle);
Field field_capsule(Point from, Point to, float radius);
Field field_rect(Point center, float half_x, float half_y, Point dir = {1, 0});
Field field_round_rect(Point center, float half_x, float half_y, float corner, Point dir = {1, 0});
Field field_polygon(Point center, float radius, uint32_t sides, Point dir = {1, 0});

ShapePaint paint_none();
ShapePaint paint_solid(uint32_t rgba);
ShapePaint paint_gradient(Point from, uint32_t rgba, Point to, uint32_t rgba_end);
ShapePaint paint_texture(uint32_t texture, float x, float y, float w, float h, float tx, float ty, float tw,
                         float th, uint32_t rgba = 0xffffffffu);

} // namespace render
