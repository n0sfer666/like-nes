#include <cmath>
#include <numbers>
#include <utility>

#include "field_make.hpp"
#include "ribbon_golden.hpp"

namespace ribbon_golden {
namespace {

using render::paint_gradient;
using render::paint_solid;
using render::paint_texture;
using render::Point;
using render::RibbonCap;
using render::RibbonJoin;
using render::RibbonProfile;
using render::RibbonStop;
using render::RibbonStyle;
using Path = std::vector<Point>;

constexpr double PI = std::numbers::pi;
const Path CORNER = {{-18, 13}, {0, -12}, {16, 12}};
const Path NARROW = {{-22, 6}, {10, 0}, {-22, -6}};
const Path WAVE = {{-24, 8}, {-10, -9}, {4, 9}, {16, -7}, {24, 6}};

struct Placed {
    double turn = 0;
    float scale = 1;
    Spot nudge = {0.3, -0.2};
};

struct Sheet {
    std::vector<Ribbon> ribbons;

    void add(const char* name, Path path, const RibbonStyle& style, const Placed& put = {},
             std::vector<RibbonStop> stops = {}) {
        const std::size_t at = ribbons.size();
        const double x = static_cast<double>(at % COLUMNS * CELL) + CELL / 2.0 + put.nudge.x;
        const double y = static_cast<double>(at / COLUMNS * CELL) + CELL / 2.0 + put.nudge.y;
        const render::ShapePlace place{{static_cast<float>(x), static_cast<float>(y)},
                                       {static_cast<float>(std::cos(put.turn)), static_cast<float>(std::sin(put.turn))},
                                       put.scale};
        ribbons.push_back({name, std::move(path), place, style, std::move(stops)});
    }
};

Path arc(double radius, double from, double sweep, int legs, double squash = 1) {
    Path path;
    const int points = std::abs(sweep) >= 2 * PI ? legs : legs + 1;
    for (int i = 0; i < points; ++i) {
        const double a = from + sweep * i / legs;
        path.push_back({static_cast<float>(radius * std::cos(a)), static_cast<float>(radius * squash * std::sin(a))});
    }
    return path;
}

Path hairpin() {
    Path path = {{-20, -7}};
    for (const Point& p : arc(7, -PI / 2, PI, 8)) path.push_back({p.x + 8, p.y});
    path.push_back({-20, 7});
    return path;
}

RibbonStyle line(float width, uint32_t rgba, RibbonJoin join = RibbonJoin::Miter, RibbonCap cap = RibbonCap::Butt) {
    RibbonStyle s;
    s.fill = paint_solid(rgba);
    s.width = width;
    s.join = join;
    s.cap = cap;
    return s;
}

RibbonStyle ring(RibbonStyle s) {
    s.closed = true;
    return s;
}

RibbonStyle part(RibbonStyle s, float from, float to, RibbonProfile along = RibbonProfile::Visible) {
    s.from = from;
    s.to = to;
    s.along = along;
    return s;
}

RibbonStyle painted(RibbonStyle s, const render::ShapePaint& fill) {
    s.fill = fill;
    return s;
}

void add_joins(Sheet& s) {
    s.add("miter", CORNER, line(10, 0xff6030ff));
    s.add("bevel", CORNER, line(11, 0x40ff8080, RibbonJoin::Bevel), {0.4});
    s.add("round join", CORNER, line(12, 0xffe040a0, RibbonJoin::Round), {-0.7});
    s.add("miter past its limit", NARROW, line(5, 0x60c0ffff));
    RibbonStyle spike = line(4, 0xff80c0c0);
    spike.miter = 8;
    s.add("miter within a wide limit", NARROW, spike, {0.2});
    s.add("zigzag", WAVE, line(7, 0xc0ff4090), {0.1});
    s.add("reversal, round", {{-18, 3}, {14, 3}, {-6, 3}}, line(12, 0xffa02080, RibbonJoin::Round), {0.3});
    s.add("reversal, bevel", {{-18, 0}, {16, 0}, {-6, 0}}, line(12, 0xa080ff80), {-0.5});
}

void add_caps(Sheet& s) {
    const Path straight = {{-16, -9}, {15, 10}};
    s.add("butt cap", straight, line(13, 0xf0f0f0a0));
    s.add("square cap", straight, line(13, 0x30d0c0a0, RibbonJoin::Miter, RibbonCap::Square));
    s.add("round cap", straight, line(13, 0xff4060a0, RibbonJoin::Miter, RibbonCap::Round));
    s.add("range inside the legs", CORNER, part(line(9, 0x4060ffff, RibbonJoin::Round, RibbonCap::Square), 0.2f, 0.7f));
    s.add("shorter than a pixel", straight, part(line(14, 0xffffffff), 0.5f, 0.51f), {0.3});
}

void add_curves(Sheet& s) {
    s.add("gentle arc", arc(18, 0.3, 4.5, 24), line(11, 0xffd00080, RibbonJoin::Miter, RibbonCap::Round));
    s.add("arc tighter than its half width", arc(8, 0, 3.4, 16), line(24, 0xff30ff80));
    s.add("tight ring", arc(8, 0, 2 * PI, 20), ring(line(26, 0x20c060a0, RibbonJoin::Round)));
    s.add("hexagon wider than its radius", arc(11, 0.2, 2 * PI, 6), ring(line(28, 0xff705090)));
    s.add("hairpin", hairpin(), line(12, 0x50b0ff90, RibbonJoin::Bevel, RibbonCap::Square));
    s.add("coincident points", {{-20, 8}, {-20, 8}, {0, -10}, {0, -10}, {0, -10}, {18, 9}, {18, 9}},
          line(9, 0xffffa0a0, RibbonJoin::Round, RibbonCap::Round));
    s.add("closing point given twice", {{-15, -15}, {15, -15}, {15, 15}, {-15, 15}, {-15, -15}},
          ring(line(8, 0xff3030a0)), {0, 1, {}});
    s.add("crossing itself", {{-22, -14}, {18, 12}, {20, -10}, {-20, 14}}, line(8, 0xffffff80, RibbonJoin::Round));
}

void add_profiles(Sheet& s) {
    s.add("thinner than a pixel", WAVE, line(0.4f, 0xffffffff, RibbonJoin::Round, RibbonCap::Round));
    s.add("taper to nothing", WAVE, line(12, 0xff9000ff, RibbonJoin::Round, RibbonCap::Round), {}, {{0, 1}, {1, 0}});
    const std::vector<RibbonStop> four = {
        {0.1f, 0.3f, 0xff4040ff}, {0.4f, 1, 0xffff40ff}, {0.6f, 0.6f, 0x40ff80c0}, {1, 1, 0x4080ffff}};
    s.add("profile over the visible part", WAVE, part(line(11, 0xffffffff, RibbonJoin::Round), 0.2f, 0.8f), {}, four);
    s.add("profile over the whole path", WAVE,
          part(line(11, 0xffffffff, RibbonJoin::Round, RibbonCap::Square), 0.2f, 0.8f, RibbonProfile::Whole), {}, four);
    s.add("part of a scaled ring", arc(7, 0, 2 * PI, 18, 0.8),
          part(ring(line(4, 0xffffffe0, RibbonJoin::Round, RibbonCap::Round)), 0.15f, 0.85f), {-0.3, 2.5f},
          {{0, 0.2f}, {0.5f, 1}, {1, 0.4f, 0xff8000ff}});
}

void add_paints(Sheet& s) {
    s.add("gradient", CORNER, painted(line(14, 0), paint_gradient({-20, 0}, 0x000000ff, {20, 0}, 0xffffffff)));
    s.add("fading gradient", arc(11, 2, 5, 20),
          painted(line(8, 0), paint_gradient({-8, -8}, 0xff2020ff, {8, 8}, 0x20ff2020)), {0.8, 1.5f});
    s.add("texture", {{-20, 0}, {0, 0}, {0, 20}},
          painted(line(16, 0), paint_texture(0, -20, -8, 28, 28, 0, 0, field_golden::TEX, field_golden::TEX)),
          {0, 1, {}});
    RibbonStyle hard = line(10, 0x208040ff, RibbonJoin::Round, RibbonCap::Round);
    hard.soft = false;
    s.add("hard edge", WAVE, hard, {0.45});
}

RibbonStyle dashed(RibbonStyle s, const render::RibbonDash& dash) {
    s.dash = dash;
    return s;
}

void add_dashes(Sheet& s) {
    const Path straight = {{-20, 0}, {20, 0}};
    s.add("dashes round the corners", WAVE, dashed(line(8, 0xffc04080), {7, 5.37f, 6.75f}));
    s.add("round dashes, tapered and scaled", WAVE,
          dashed(line(5, 0x60ff90a0, RibbonJoin::Round, RibbonCap::Round), {5, 6, -2}), {0.2, 1.1f}, {{0, 1.4f}, {1, 0.5f}});
    s.add("dots from end to end", straight, dashed(line(6, 0xffffffff, RibbonJoin::Miter, RibbonCap::Round), {0, 10}), {0.5});
    RibbonStyle hard = dashed(line(5, 0x40c0ffff, RibbonJoin::Bevel, RibbonCap::Square), {0, 9, 4});
    hard.soft = false;
    s.add("hard square dots", CORNER, hard, {0.3});
    s.add("dashes that fit a ring", arc(18, 0.4, 2 * PI, 24), dashed(ring(line(9, 0xff80ffa0)), {8, 7, 5}));
    s.add("crowded dots of a visible part", straight,
          dashed(part(line(14, 0xffe06090, RibbonJoin::Round, RibbonCap::Round), 0.2f, 0.7f), {0, 5}), {-0.2});
    s.add("dashes shorter than a pixel", straight, dashed(line(14, 0xffffffff), {0.4f, 2.6f}), {0.15});
    s.add("dashes closer than a pixel", straight, dashed(line(14, 0xffffffff), {0.3f, 0.2f}), {-0.4});
}

} // namespace

std::vector<Ribbon> sheet() {
    Sheet s;
    add_joins(s);
    add_caps(s);
    add_curves(s);
    add_profiles(s);
    add_paints(s);
    s.add("ring with a profile", arc(18, 0, 2 * PI, 24), ring(line(12, 0xffffffff)), {0.6},
          {{0, 0.4f}, {0.5f, 1, 0x40a0ffff}, {1, 0.4f}});
    add_dashes(s);
    s.add("widest at the screen edge", {{0, -20}, {0, 60}}, line(44, 0xe0b0ffc0), {0, 1, {38.3, 6.2}});
    return s.ribbons;
}

} // namespace ribbon_golden
