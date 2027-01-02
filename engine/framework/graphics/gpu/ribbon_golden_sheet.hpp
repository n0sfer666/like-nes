#pragma once
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <utility>

#include "field_make.hpp"
#include "ribbon_golden.hpp"

namespace ribbon_golden {

using Path = std::vector<render::Point>;

inline constexpr double PI = std::numbers::pi;
inline const Path CORNER = {{-18, 13}, {0, -12}, {16, 12}};
inline const Path WAVE = {{-24, 8}, {-10, -9}, {4, 9}, {16, -7}, {24, 6}};

struct Placed {
    double turn = 0;
    float scale = 1;
    Spot nudge = {0.3, -0.2};
};

struct Sheet {
    std::vector<Ribbon> ribbons;

    void add(const char* name, Path path, const render::RibbonStyle& style, const Placed& put = {},
             std::vector<render::RibbonStop> stops = {}) {
        const std::size_t at = ribbons.size();
        const double x = static_cast<double>(at % COLUMNS * CELL) + CELL / 2.0 + put.nudge.x;
        const double y = static_cast<double>(at / COLUMNS * CELL) + CELL / 2.0 + put.nudge.y;
        const render::ShapePlace place{{static_cast<float>(x), static_cast<float>(y)},
                                       {static_cast<float>(std::cos(put.turn)), static_cast<float>(std::sin(put.turn))},
                                       put.scale};
        ribbons.push_back({name, std::move(path), place, style, std::move(stops)});
    }
};

inline Path arc(double radius, double from, double sweep, int legs, double squash = 1) {
    Path path;
    const int points = std::abs(sweep) >= 2 * PI ? legs : legs + 1;
    for (int i = 0; i < points; ++i) {
        const double a = from + sweep * i / legs;
        path.push_back({static_cast<float>(radius * std::cos(a)), static_cast<float>(radius * squash * std::sin(a))});
    }
    return path;
}

inline render::RibbonStyle painted(render::RibbonStyle s, const render::ShapePaint& fill) {
    s.fill = fill;
    return s;
}

inline render::RibbonStyle line(float width, uint32_t rgba, render::RibbonJoin join = render::RibbonJoin::Miter,
                                render::RibbonCap cap = render::RibbonCap::Butt) {
    render::RibbonStyle s;
    s.width = width;
    s.join = join;
    s.cap = cap;
    return painted(s, render::paint_solid(rgba));
}

inline render::RibbonStyle ring(render::RibbonStyle s) {
    s.closed = true;
    return s;
}

inline render::RibbonStyle part(render::RibbonStyle s, float from, float to,
                                render::RibbonProfile along = render::RibbonProfile::Visible) {
    s.from = from;
    s.to = to;
    s.along = along;
    return s;
}

inline render::RibbonStyle dashed(render::RibbonStyle s, const render::RibbonDash& dash) {
    s.dash = dash;
    return s;
}

void add_textures(Sheet& sheet);

} // namespace ribbon_golden
