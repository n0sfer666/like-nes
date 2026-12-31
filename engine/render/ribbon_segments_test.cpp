#include <numbers>

#include "ribbon_segments.hpp"
#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

struct Leg {
    float length = 0, turn = 0;
};

float half_tan(float degrees) { return std::tan(degrees * std::numbers::pi_v<float> / 360); }

std::vector<Point> walk(std::span<const Leg> legs) {
    std::vector<Point> path{{0, 0}};
    float angle = 0;
    for (const Leg& leg : legs) {
        const Point at = path.back();
        path.push_back({at.x + leg.length * std::cos(angle), at.y + leg.length * std::sin(angle)});
        angle += leg.turn * std::numbers::pi_v<float> / 180;
    }
    return path;
}

struct Built {
    std::vector<RibbonSegment> segments;

    Built(std::span<const Point> path, const RibbonStyle& style, const ShapePlace& place = {}, uint32_t id = 7) {
        Frame f;
        check(f.push(path, style, place), "the path is taken");
        const std::span<const RibbonPoint> points = f.list.points();
        std::vector<RibbonArm> arms(points.size());
        segments.resize(points.size());
        build_ribbon_segments(f.list.shapes()[0], id, points, arms, segments);
    }
};

float inner_of(std::span<const Leg> legs, std::size_t segment) {
    return Built(walk(legs), wide()).segments[segment].inner[1];
}

bool same(Point a, Point b) { return near(a.x, b.x) && near(a.y, b.y); }

bool same(const RibbonReach& a, const RibbonReach& b) {
    return a.head == b.head && a.tail == b.tail && a.shown == b.shown && a.along == b.along;
}

void test_radius() {
    for (const float turn : {20.0f, 60.0f}) {
        const float radius = 5 / half_tan(turn);
        const Leg left[] = {{10, turn}, {10, turn}, {10, turn}, {10, turn}, {10, 0}};
        const Leg right[] = {{10, -turn}, {10, -turn}, {10, -turn}, {10, -turn}, {10, 0}};
        check(near(inner_of(left, 2), radius), "a left arc is cut at its centre");
        check(near(inner_of(right, 2), -radius), "a right arc is cut on the other side");
        check(inner_of(left, 0) == 0 && inner_of(left, 4) == 0, "an open end is not cut");
    }
    const Leg steep[] = {{10, 62}, {10, 62}, {10, 62}, {10, 62}, {10, 0}};
    check(inner_of(steep, 2) == 0, "a turn past sixty degrees is not cut");
    const Leg wave_in[] = {{10, -20}, {10, 20}, {10, 20}, {10, 20}, {10, 0}};
    const Leg wave_out[] = {{10, 20}, {10, 20}, {10, 20}, {10, -20}, {10, 0}};
    check(inner_of(wave_in, 2) == 0, "a wave before the arc is not cut");
    check(inner_of(wave_out, 2) == 0, "a wave behind the arc is not cut");
}

void test_short_neighbours() {
    const Leg before[] = {{10, 20}, {2, 20}, {10, 30}, {10, 20}, {10, 0}};
    const Leg behind[] = {{10, 20}, {10, 20}, {10, 30}, {2, 20}, {10, 0}};
    const Leg both[] = {{10, 20}, {2, 20}, {10, 30}, {2, 20}, {10, 0}};
    check(near(inner_of(before, 2), 8 / half_tan(30)), "a short leg before runs out first");
    check(near(inner_of(behind, 2), 8 / half_tan(20)), "a short leg behind runs out first");
    check(inner_of(both, 2) == 0, "two short legs are not cut");
}

void test_neighbours() {
    const Leg legs[] = {{10, 20}, {12, -30}, {14, 40}, {16, 10}, {18, 0}};
    RibbonStyle style = wide();
    style.from = 0.2f, style.to = 0.9f;
    const Built open(walk(legs), style);
    for (std::size_t k = 0; k + 1 < open.segments.size(); ++k) {
        const RibbonSegment &a = open.segments[k], &b = open.segments[k + 1];
        check(same(a.own, b.prev) && same(a.next, b.own), "neighbours see the same reach");
        check(same(a.at_own, b.at_prev) && same(a.at_next, b.at_own), "neighbours see the same points");
        check(same(a.dir_own, b.dir_prev) && same(a.dir_next, b.dir_own) && same(a.dir_past, b.dir_next),
              "neighbours see the same directions");
        check(a.inner[1] == b.inner[0] && a.inner[2] == b.inner[1], "neighbours see the same cut");
        check(a.ribbon == 7 && a.ends == (k == 0 ? 1u : 0u), "a segment knows its ribbon and its place");
    }
    const RibbonSegment& last = open.segments.back();
    check(last.ends == 2 && last.own.shown < 0, "the last point of an open path carries no segment");
    for (const Point& corner : last.corners) check(corner.x == 0 && corner.y == 0, "it covers nothing");
}

void test_ring() {
    constexpr Point SQUARE[] = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};
    RibbonStyle style = wide();
    style.closed = true;
    const Built ring(SQUARE, style, {{}, {1, 0}, 2});
    check(ring.segments.size() == 4, "a ring has a segment for every point");
    const RibbonSegment &first = ring.segments.front(), &last = ring.segments.back();
    check(same(last.own, first.prev) && same(last.next, first.own), "the ring closes its reach");
    check(same(last.dir_own, {0, -1}) && same(last.dir_next, {1, 0}) && same(last.dir_past, {0, 1}),
          "the ring closes its directions");
    check(near(last.own.along, 60) && near(last.own.shown, 20), "the way home is as long as the rest");
}

void test_corners() {
    constexpr Point LINE[] = {{0, 0}, {10, 0}};
    const auto corners = [&](RibbonCap cap, const ShapePlace& place, Point low, Point high) {
        RibbonStyle style = wide(4);
        style.cap = cap;
        const Built line(LINE, style, place);
        const RibbonSegment& s = line.segments[0];
        return same(s.corners[0], low) && same(s.corners[3], high);
    };
    check(corners(RibbonCap::Butt, {}, {-1, -3}, {11, 3}), "a butt end keeps a pixel");
    check(corners(RibbonCap::Square, {}, {-3, -3}, {13, 3}), "a square end keeps the half width");
    check(corners(RibbonCap::Butt, {{5, 5}, {0, 1}, 2}, {10, 4}, {0, 26}), "a turned place turns the corners");
    check(corners(RibbonCap::Butt, {{0.01f, 0.01f}}, {-1, -3}, {11, 3}), "corners sit on the grid");
}

void test_joins() {
    const auto reach = [](RibbonJoin join, float turn) {
        const Leg legs[] = {{100, turn}, {100, 0}};
        RibbonStyle style = wide(6);
        style.join = join;
        return Built(walk(legs), style).segments[0].corners[1].x - 100;
    };
    const auto rounded = [](float v) { return std::round(v * 16) / 16; };
    check(near(reach(RibbonJoin::Miter, 90), rounded(4.125f)), "a square corner reaches the half width");
    check(near(reach(RibbonJoin::Miter, 120), rounded(4 * half_tan(120) + 0.125f)), "a miter reaches its tip");
    check(near(reach(RibbonJoin::Bevel, 120), rounded(4.125f)), "a bevel does not");
    check(near(reach(RibbonJoin::Miter, 170), rounded(4.125f)), "nor does a miter past its limit");
    check(near(reach(RibbonJoin::Bevel, 30), rounded(2.125f)), "a gentle bevel keeps the wedge");
}

} // namespace

int main() {
    std::printf("ribbon segments: arcs, neighbours, ring and corners\n");
    test_radius();
    test_short_neighbours();
    test_neighbours();
    test_ring();
    test_corners();
    test_joins();
    return verdict("render-ribbon-segments");
}
