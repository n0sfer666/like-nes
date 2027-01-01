#include "ribbon_bounds.hpp"
#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

constexpr float W = 200, H = 100;
constexpr Point DASH[] = {{0, 0}, {10, 0}};

bool hidden(std::span<const Point> path, const RibbonStyle& style, const ShapePlace& place) {
    Frame f;
    check(f.push(path, style, place) && f.list.shapes().size() == 1, "a ribbon is taken");
    return ribbon_off_screen(f.list.shapes()[0], f.list.points(), W, H);
}

float margin(const RibbonStyle& style, float scale = 1) {
    Frame f;
    check(f.push(DASH, style, {{}, {1, 0}, scale}), "a ribbon is taken");
    return ribbon_margin(f.list.shapes()[0]);
}

RibbonStyle round(float width) {
    RibbonStyle s = wide(width);
    s.join = RibbonJoin::Round;
    return s;
}

void test_margin() {
    check(near(margin(round(8)), 5), "half the width and a pixel of soft edge");
    check(near(margin(round(8), 3), 13), "the scale widens it");
    check(near(margin(round(0.1f)), 1.5f), "a thin line is drawn a pixel wide");
    RibbonStyle s = round(8);
    const RibbonStop stops[] = {{0, 1}, {0.5f, 3}, {1, 0}};
    s.profile = stops;
    check(near(margin(s), 13), "the widest stop of the profile decides");
    s = round(8);
    s.cap = RibbonCap::Square;
    check(near(margin(s), 5 * std::sqrt(2.0f)), "a square cap reaches by its corner");
    s.join = RibbonJoin::Miter, s.miter = 3;
    check(near(margin(s), 15), "a miter join reaches by its limit");
    s.miter = 1;
    check(near(margin(s), 5 * std::sqrt(2.0f)), "a short miter leaves the corner of the cap");
    s.cap = RibbonCap::Round, s.join = RibbonJoin::Bevel, s.miter = 9;
    check(near(margin(s), 5), "the limit means nothing to another join");
}

void test_edges() {
    const RibbonStyle s = round(8);
    check(!hidden(DASH, s, {{50, 50}}), "a ribbon on the screen stays");
    check(!hidden(DASH, s, {{-14.9f, 50}}) && hidden(DASH, s, {{-15.1f, 50}}), "the left edge");
    check(!hidden(DASH, s, {{204.9f, 50}}) && hidden(DASH, s, {{205.1f, 50}}), "the right edge");
    check(!hidden(DASH, s, {{50, -4.9f}}) && hidden(DASH, s, {{50, -5.1f}}), "the top edge");
    check(!hidden(DASH, s, {{50, 104.9f}}) && hidden(DASH, s, {{50, 105.1f}}), "the bottom edge");
}

void test_place() {
    const RibbonStyle s = round(8);
    check(!hidden(DASH, s, {{50, -14.9f}, {0, 1}}) && hidden(DASH, s, {{50, -15.1f}, {0, 1}}), "a turn down");
    check(!hidden(DASH, s, {{50, 114.9f}, {0, -1}}) && hidden(DASH, s, {{50, 115.1f}, {0, -1}}), "a turn up");
    constexpr Point SIDE[] = {{0, 0}, {0, 10}};
    check(!hidden(SIDE, s, {{214.9f, 50}, {0, 1}}) && hidden(SIDE, s, {{215.1f, 50}, {0, 1}}), "a turned side");
    check(!hidden(DASH, s, {{-38.9f, 50}, {1, 0}, 3}) && hidden(DASH, s, {{-43.1f, 50}, {1, 0}, 3}), "a scale");
}

void test_far_points() {
    constexpr Point ACROSS[] = {{-500, 50}, {700, 50}};
    constexpr Point AROUND[] = {{-500, -500}, {700, -500}, {700, 600}};
    check(!hidden(ACROSS, round(8), {}), "a ribbon across the screen has no point on it and stays");
    check(!hidden(AROUND, round(8), {}), "the box of a path decides, not its segments");
    RibbonStyle s = wide(1e30f);
    s.miter = 1e30f;
    check(!hidden(DASH, s, {{-1e6f, 50}}), "an endless margin hides nothing");
}

} // namespace

int main() {
    test_margin();
    test_edges();
    test_place();
    test_far_points();
    return verdict("render-ribbon-bounds");
}
