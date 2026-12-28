#include <cmath>
#include <numbers>
#include <utility>

#include "field_golden.hpp"
#include "field_make.hpp"

namespace field_golden {
namespace {

using render::paint_gradient;
using render::paint_none;
using render::paint_solid;
using render::paint_texture;

constexpr double PI = std::numbers::pi;

struct Sheet {
    std::vector<Shape> shapes;

    void add(std::vector<Part> parts, const render::ShapeStyle& style, double turn = 0, float scale = 1,
             Spot nudge = {0.3, -0.2}) {
        const auto at = static_cast<uint32_t>(shapes.size());
        const double x = at % 6 * CELL + CELL / 2.0 + nudge.x;
        const double y = at / 6 * CELL + CELL / 2.0 + nudge.y;
        const render::ShapePlace place{{static_cast<float>(x), static_cast<float>(y)},
                                       {static_cast<float>(std::cos(turn)), static_cast<float>(std::sin(turn))},
                                       scale};
        shapes.push_back({std::move(parts), place, style, style.stroke, 1});
    }

    void raise_stroke(double stroke, double fade) {
        shapes.back().stroke = stroke;
        shapes.back().stroke_fade = fade;
    }
};

render::ShapeStyle outlined(const render::ShapePaint& fill, float stroke, uint32_t rgba, float merge = 0) {
    return {.fill = fill, .stroke = stroke, .stroke_rgba = rgba, .merge = merge};
}

void add_kinds(Sheet& s) {
    s.add({circle({}, 17)}, {.fill = paint_solid(0xff6030ff)});
    s.add({ellipse({1, 0}, 20, 8, 0.5)}, {.fill = paint_solid(0x40ff80a0)}, 0.4);
    s.add({ring({}, 9, 17)}, {.fill = paint_solid(0xffe040ff)});
    s.add({arc({}, 14, 6, 0.3, 2.2)}, {.fill = paint_solid(0x60c0ffff)}, 1.1);
    s.add({arc({-6, 0}, 16, 5, 0, 0.7)}, {.fill = paint_solid(0xff80c0ff)}, 2.5);
    s.add({sector({-8, 0}, 22, 0.2, 0.6)}, {.fill = paint_solid(0xc0ff40ff)}, -0.7);
    s.add({sector({}, 18, 0, 2.4)}, {.fill = paint_solid(0xffa020ff)}, 0.9);
    s.add({capsule({-12, -8}, {11, 9}, 6)}, {.fill = paint_solid(0xa080ffff)}, 0.2);
    s.add({rect({}, 18, 9, 0.3)}, {.fill = paint_solid(0xf0f0f0ff)}, 0.35);
    s.add({round_rect({}, 17, 12, 6, 0)}, {.fill = paint_solid(0x30d0c0ff)}, -0.5);
    s.add({polygon({}, 20, 3, -PI / 2)}, {.fill = paint_solid(0xff4060ff)});
}

void add_strokes(Sheet& s) {
    s.add({polygon({}, 19, 6, 0.2)}, outlined(paint_solid(0x4060ffff), 3, 0xffffffff));
    s.add({circle({}, 18)}, outlined(paint_solid(0xffd000ff), 5, 0x00000080));
    s.add({rect({}, 17, 12, 0)}, outlined(paint_none(), 2.5f, 0xff30ffff), 0.6);
    render::ShapeStyle hard = outlined(paint_solid(0x208040ff), 4, 0xe0ffe0ff);
    hard.soft = false;
    s.add({round_rect({}, 18, 13, 5, 0)}, hard, 0.45);
}

void add_groups(Sheet& s) {
    s.add({circle({-8, 0}, 10), circle({9, 2}, 8)}, {.fill = paint_solid(0xff7050ff), .merge = 9});
    s.add({rect({0, 8}, 16, 5, 0), circle({0, -6}, 9), capsule({-14, -10}, {-4, 4}, 3)},
          outlined(paint_solid(0x50b0ffff), 2, 0x102040ff, 6), 0.3);
    std::vector<Part> beads;
    for (int i = 0; i < 16; ++i) {
        const double a = 2 * PI * i / 16;
        beads.push_back(circle({15 * std::cos(a), 15 * std::sin(a)}, i % 2 == 0 ? 3.0 : 2.0));
    }
    s.add(std::move(beads), {.fill = paint_solid(0xffffa0ff), .merge = 5});
    s.add({circle({-6, 0}, 13), rect({7, 0}, 10, 10, 0.4)}, {.fill = paint_solid(0xff3030a0)});
}

void add_paints(Sheet& s) {
    s.add({rect({}, 20, 14, 0)}, {.fill = paint_gradient({-20, 0}, 0x000000ff, {20, 0}, 0xffffffff)});
    s.add({circle({}, 18)}, {.fill = paint_gradient({-12, -12}, 0xff2020ff, {12, 12}, 0x20ff2020)}, 0.8);
    s.add({round_rect({}, 18, 18, 7, 0)}, {.fill = paint_texture(0, -12, -12, 24, 24, 0, 0, TEX, TEX)}, 0, 1, {});
    s.add({rect({}, 16, 12, 0)},
          outlined(paint_texture(0, -12, -9, 24, 18, 1, 1, 2, 3, 0xffa0ffc0), 2, 0xffffffff), PI / 2, 1, {});
}

void add_thin(Sheet& s) {
    const render::ShapeStyle white{.fill = paint_solid(0xffffffff)};
    s.add({thin(capsule({-18, -7}, {18, 9}, 0.2), capsule({-18, -7}, {18, 9}, 0.5), 0.4)}, white);
    s.add({thin(ring({}, 14.85, 15.15), ring({}, 14.5, 15.5), 0.3)}, white);
    s.add({thin(circle({}, 0.3), circle({}, 0.5), 0.36)}, white, 0, 1, {0.5, 0.5});
    s.add({circle({}, 16)}, outlined(paint_solid(0x202020ff), 0.25f, 0xffffffff));
    s.raise_stroke(1, 0.25);
    s.add({thin(rect({}, 0.15, 18, 0), rect({}, 0.5, 18, 0), 0.3)}, white, 0.7);
}

} // namespace

std::vector<uint8_t> texels() {
    std::vector<uint8_t> px;
    for (uint32_t i = 0; i < TEX * TEX; ++i) {
        const double alpha = i % 5 == 3 ? 128 / 255.0 : 1.0;
        const double straight[3] = {(40 + i * 13) / 255.0, (240 - i * 12) / 255.0, (i % 4 * 70) / 255.0};
        for (const double c : straight)
            px.push_back(static_cast<uint8_t>(std::lround(encoded(decoded(c) * alpha) * 255)));
        px.push_back(static_cast<uint8_t>(std::lround(alpha * 255)));
    }
    return px;
}

std::vector<Shape> scene() {
    Sheet s;
    add_kinds(s);
    add_strokes(s);
    add_groups(s);
    add_paints(s);
    add_thin(s);
    s.add({ellipse({}, 7, 2.5, 0.2), circle({0, 3}, 2)}, outlined(paint_solid(0xff9000ff), 0.8f, 0x4000ffff, 2), -0.3,
          2.5f);
    s.add({thin(capsule({-20, 0}, {20, 0}, 0.15), capsule({-20, 0}, {20, 0}, 0.5), 0.3), circle({0, 6}, 7)},
          {.fill = paint_solid(0x80c0e0ff), .merge = 8}, 0.15);
    return s.shapes;
}

} // namespace field_golden
