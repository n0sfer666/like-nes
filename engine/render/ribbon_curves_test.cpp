#include "ribbon_curves.hpp"

#include <algorithm>

#include "ribbon_curves_ref.hpp"
#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

constexpr Point HUMP[] = {{0, 0}, {40, 80}, {80, 80}, {120, 0}};
constexpr Point CHAIN[] = {{0, 0}, {0, 50}, {60, 90}, {100, 40}, {120, 15}, {90, -70}, {200, -30}};
constexpr Point UNEVEN[] = {{0, 0}, {100, 0}, {104, 3}, {104, 90}, {-20, 60}};

struct Curve {
    std::vector<Point> points;
    uint32_t count = 99;
    bool ok = false;
};

bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }

Curve bezier(std::span<const Point> controls, float tolerance, uint32_t room = 4096) {
    Curve c{std::vector<Point>(room, Point{-7, -7})};
    c.ok = ribbon_bezier(controls, tolerance, c.points, c.count);
    return c;
}

Curve catmull(std::span<const Point> through, float tolerance, bool closed = false, uint32_t room = 4096) {
    Curve c{std::vector<Point>(room, Point{-7, -7})};
    c.ok = ribbon_catmull_rom(through, tolerance, c.points, c.count, closed);
    return c;
}

template <typename CurveAt>
double worst(const Curve& c, std::size_t pieces, bool closed, CurveAt at) {
    double most = 0;
    const std::size_t segments = closed ? c.count : c.count - 1;
    for (std::size_t i = 0; i < pieces; ++i)
        for (int k = 0; k <= 1000; ++k) {
            double least = 1e30;
            for (std::size_t s = 0; s < segments; ++s)
                least = std::min(least, to_segment(at(i, k / 1000.0), exact(c.points[s]),
                                                   exact(c.points[(s + 1) % c.count])));
            most = std::max(most, least);
        }
    return most;
}

template <typename CurveAt>
double off_curve(const Curve& c, std::size_t pieces, CurveAt at) {
    double most = 0;
    for (std::size_t s = 0; s < c.count; ++s) {
        double least = 1e30;
        for (std::size_t i = 0; i < pieces; ++i)
            for (int k = 0; k < 4000; ++k)
                least = std::min(least, to_segment(exact(c.points[s]), at(i, k / 4000.0), at(i, (k + 1) / 4000.0)));
        most = std::max(most, least);
    }
    return most;
}

std::ptrdiff_t times(const Curve& c, Point p) {
    return std::ranges::count_if(std::span(c.points).first(c.count), [&](Point q) { return same(p, q); });
}

void test_bezier() {
    const auto hump = [](std::size_t, double t) { return casteljau(HUMP, t); };
    const auto chain = [](std::size_t i, double t) { return casteljau(std::span(CHAIN).subspan(i * 3, 4), t); };
    for (const float tolerance : {4.0f, 0.5f, 0.05f}) {
        const Curve one = bezier(HUMP, tolerance), two = bezier(CHAIN, tolerance);
        check(one.ok && worst(one, 1, false, hump) <= tolerance, "a curve keeps the tolerance");
        check(two.ok && worst(two, 2, false, chain) <= tolerance, "a chain keeps the tolerance");
        check(off_curve(one, 1, hump) < 1e-3 && off_curve(two, 2, chain) < 1e-3, "every point is on the curve");
        check(same(two.points[0], CHAIN[0]) && same(two.points[two.count - 1], CHAIN[6]), "a chain keeps its ends");
        check(times(two, CHAIN[3]) == 1, "the shared point is there once");
    }
    const Curve fine = bezier(HUMP, 0.05f);
    check(worst(fine, 1, false, hump) > 0.04, "no more points than the tolerance asks for");
    const Point straight[] = {{0, 0}, {10, 0}, {20, 0}, {30, 0}};
    check(bezier(straight, 0.1f).count == 2, "a straight curve takes two points");
    const Point still[] = {{0, 0}, {10, 0}, {20, 0}, {30, 0}, {30, 0}, {30, 0}, {30, 0}};
    check(bezier(still, 0.1f).count == 2, "a curve without length adds nothing");
    const Point loop[] = {{5, 5}, {90, 5}, {5, 90}, {5, 5}};
    check(bezier(loop, 0.1f).count > 10, "a curve that comes back is not one without length");
}

void test_catmull() {
    for (const bool closed : {false, true}) {
        const std::size_t pieces = closed ? std::size(UNEVEN) : std::size(UNEVEN) - 1;
        const auto at = [&](std::size_t i, double t) { return pyramid(window(UNEVEN, i, closed), t); };
        for (const float tolerance : {4.0f, 0.5f, 0.05f}) {
            const Curve c = catmull(UNEVEN, tolerance, closed);
            check(c.ok && worst(c, pieces, closed, at) <= tolerance, "a spline keeps the tolerance");
            check(off_curve(c, pieces, at) < 1e-3, "every point is on the spline");
            check(std::ranges::all_of(UNEVEN, [&](Point p) { return times(c, p) == 1; }), "it goes through each point");
            check(same(c.points[0], UNEVEN[0]), "it starts at the first one");
            check(same(c.points[c.count - 1], UNEVEN[4]) != closed, "only an open one stops at the last");
        }
    }
    const Point pair[] = {{0, 0}, {30, 40}};
    check(catmull(pair, 0.1f).count == 2, "two points are a line");
    const Curve back = catmull(pair, 0.1f, true);
    const auto line = [&](std::size_t, double t) { return mix(exact(pair[0]), exact(pair[1]), t); };
    check(back.ok && off_curve(back, 1, line) < 1e-3 && times(back, pair[0]) == 1 && times(back, pair[1]) == 1,
          "and a ring goes there and back");
    check(catmull(std::span(pair).first(1), 0.1f).count == 1, "one point stays one");
}

void test_coincident() {
    const Point doubled[] = {{0, 0}, {0, 0}, {100, 0}, {104, 3}, {104, 3}, {104, 3}, {104, 90}, {-20, 60}, {-20, 60}};
    const Point wrapped[] = {{0, 0}, {100, 0}, {104, 3}, {104, 90}, {-20, 60}, {0, 0}};
    const auto equal = [](const Curve& a, const Curve& b) {
        return a.ok && b.ok && a.count == b.count && std::ranges::equal(a.points, b.points, same);
    };
    check(equal(catmull(doubled, 0.1f), catmull(UNEVEN, 0.1f)), "repeated points do not bend an open spline");
    check(equal(catmull(doubled, 0.1f, true), catmull(UNEVEN, 0.1f, true)), "nor a closed one");
    check(equal(catmull(wrapped, 0.1f, true), catmull(UNEVEN, 0.1f, true)), "a ring may repeat its first point");
    const Point still[] = {{3, 4}, {3, 4}, {3, 4}};
    const Curve open = catmull(still, 0.1f), ring = catmull(still, 0.1f, true);
    check(open.ok && open.count == 1 && same(open.points[0], still[0]), "one place is one point");
    check(ring.ok && ring.count == 0, "a ring without length has none");
}

void test_refusals() {
    for (const uint32_t size : {2u, 3u, 5u, 6u})
        check(!bezier(std::span(CHAIN).first(size), 0.1f).ok, "a broken chain is refused");
    for (const float bad : {0.0f, -1.0f, NONE, ENDLESS}) {
        const Curve b = bezier(HUMP, bad), c = catmull(UNEVEN, bad);
        check(!b.ok && !c.ok && b.count == 0 && c.count == 0, "a bad tolerance is refused");
    }
    for (const float bad : {NONE, ENDLESS}) {
        const Point broken[] = {{0, 0}, {1, 1}, {2, bad}, {3, 0}};
        const Curve b = bezier(broken, 1), c = catmull(broken, 1);
        check(!b.ok && !c.ok && b.count == 0 && c.count == 0, "a point that is not a number is refused");
    }
    const Point vast[] = {{0, 0}, {0, 1e30f}, {1e30f, 1e30f}, {1e30f, 0}};
    const Curve endless = bezier(vast, 1e-30f);
    check(!endless.ok && endless.count == 0, "a count that does not fit is refused without a size");
    const Curve b = bezier({}, 1), c = catmull({}, 1), ring = catmull({}, 1, true);
    check(b.ok && c.ok && ring.ok && b.count + c.count + ring.count == 0, "no points are no curve");
}

void test_room() {
    const auto untouched = [](const Curve& c) {
        return std::ranges::all_of(c.points, [](Point p) { return same(p, {-7, -7}); });
    };
    const uint32_t b = bezier(CHAIN, 0.1f).count, c = catmull(UNEVEN, 0.1f).count, r = catmull(UNEVEN, 0.1f, true).count;
    const Curve short_b = bezier(CHAIN, 0.1f, b - 1), short_c = catmull(UNEVEN, 0.1f, false, c - 1);
    const Curve short_r = catmull(UNEVEN, 0.1f, true, r - 1);
    check(!short_b.ok && !short_c.ok && !short_r.ok, "a short buffer is refused");
    check(short_b.count == b && short_c.count == c && short_r.count == r, "and the size is told");
    check(untouched(short_b) && untouched(short_c) && untouched(short_r), "nothing is written");
    check(bezier(CHAIN, 0.1f, b).ok && catmull(UNEVEN, 0.1f, false, c).ok && catmull(UNEVEN, 0.1f, true, r).ok,
          "the told size is enough");
}

void test_ribbon() {
    Frame f(512);
    const Curve open = bezier(CHAIN, 0.1f), ring = catmull(UNEVEN, 0.1f, true);
    RibbonStyle closed = wide();
    closed.closed = true;
    check(f.push(std::span(open.points).first(open.count)) && f.push(std::span(ring.points).first(ring.count), closed),
          "a ribbon takes the points");
    check(f.list.coincident() == 0 && f.list.points().size() == open.count + ring.count, "all of them");
}

} // namespace

int main() {
    std::printf("ribbon curves: bezier, catmull-rom, coincident points, refusals, room and ribbon\n");
    test_bezier();
    test_catmull();
    test_coincident();
    test_refusals();
    test_room();
    test_ribbon();
    return verdict("render-ribbon-curves");
}
