#include "ribbon_curves.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace render {
namespace {

struct Spot {
    double x = 0, y = 0;
};

Spot operator+(Spot a, Spot b) { return {a.x + b.x, a.y + b.y}; }
Spot operator-(Spot a, Spot b) { return {a.x - b.x, a.y - b.y}; }
Spot operator*(Spot a, double k) { return {a.x * k, a.y * k}; }
Spot spot(Point p) { return {p.x, p.y}; }
double size(Spot a) { return std::hypot(a.x, a.y); }
bool same(Point a, Point b) { return a.x == b.x && a.y == b.y; }

struct Cubic {
    Spot from{}, leave{}, enter{}, to{};
};

double pieces(const Cubic& c, double tolerance) {
    const double first = size(c.from - c.leave * 2 + c.enter), second = size(c.leave - c.enter * 2 + c.to);
    const double extent = std::max({size(c.leave - c.from), size(c.enter - c.from), size(c.to - c.from)});
    return extent == 0 ? 0 : std::max(1.0, std::ceil(std::sqrt(0.75 * std::max(first, second) / tolerance)));
}

Point point_on(const Cubic& c, double t) {
    const double s = 1 - t;
    const Spot p = c.from * (s * s * s) + c.leave * (3 * s * s * t) + c.enter * (3 * s * t * t) + c.to * (t * t * t);
    return {static_cast<float>(p.x), static_cast<float>(p.y)};
}

bool input_valid(std::span<const Point> path, float tolerance) {
    return std::isfinite(tolerance) && tolerance > 0 &&
           std::ranges::all_of(path, [](Point p) { return std::isfinite(p.x) && std::isfinite(p.y); });
}

template <typename CurveAt>
bool flatten(std::size_t curves, CurveAt curve_at, const Point* last, float tolerance, std::span<Point> to,
             uint32_t& count) {
    double needed = last != nullptr ? 1 : 0;
    for (std::size_t i = 0; i < curves; ++i) needed += pieces(curve_at(i), tolerance);
    if (needed > std::numeric_limits<uint32_t>::max()) return false;
    count = static_cast<uint32_t>(needed);
    if (count > to.size()) return false;
    std::size_t at = 0;
    for (std::size_t i = 0; i < curves; ++i) {
        const Cubic curve = curve_at(i);
        const auto n = static_cast<uint32_t>(pieces(curve, tolerance));
        for (uint32_t k = 0; k < n; ++k) to[at++] = point_on(curve, static_cast<double>(k) / n);
    }
    if (last != nullptr) to[at] = *last;
    return true;
}

struct Knots {
    std::span<const Point> all;
    bool closed = false;

    std::size_t after(std::size_t i) const { return i + 1 == all.size() ? 0 : i + 1; }
    std::size_t before(std::size_t i) const { return i == 0 ? all.size() - 1 : i - 1; }

    Spot previous(std::size_t i, Spot mirrored) const {
        for (std::size_t k = i; closed || k != 0;) {
            k = before(k);
            if (!same(all[k], all[i])) return spot(all[k]);
        }
        return mirrored;
    }

    Spot next(std::size_t i, Spot mirrored) const {
        for (std::size_t k = i; closed || k + 1 != all.size();) {
            k = after(k);
            if (!same(all[k], all[i])) return spot(all[k]);
        }
        return mirrored;
    }

    Cubic curve(std::size_t i) const {
        const std::size_t j = after(i);
        const Spot a = spot(all[i]), b = spot(all[j]), way = b - a;
        if (same(all[i], all[j])) return {a, a, a, a};
        const Spot in = a - previous(i, a - way), out = next(j, b + way) - b;
        const double own = size(way), head = size(in), tail = size(out);
        const double own_root = std::sqrt(own), head_root = std::sqrt(head), tail_root = std::sqrt(tail);
        return {a, a + (way * head + in * own) * (1 / (3 * head_root * (head_root + own_root))),
                b - (way * tail + out * own) * (1 / (3 * tail_root * (tail_root + own_root))), b};
    }
};

} // namespace

bool ribbon_bezier(std::span<const Point> controls, float tolerance, std::span<Point> to, uint32_t& count) {
    count = 0;
    if (!input_valid(controls, tolerance)) return false;
    if (controls.empty()) return true;
    if (controls.size() % 3 != 1) return false;
    const auto curve_at = [&](std::size_t i) {
        const auto p = controls.subspan(i * 3, 4);
        return Cubic{spot(p[0]), spot(p[1]), spot(p[2]), spot(p[3])};
    };
    return flatten(controls.size() / 3, curve_at, &controls.back(), tolerance, to, count);
}

bool ribbon_catmull_rom(std::span<const Point> through, float tolerance, std::span<Point> to, uint32_t& count,
                        bool closed) {
    count = 0;
    if (!input_valid(through, tolerance)) return false;
    if (through.empty()) return true;
    const Knots knots{through, closed};
    return flatten(closed ? through.size() : through.size() - 1, [&](std::size_t i) { return knots.curve(i); },
                   closed ? nullptr : &through.back(), tolerance, to, count);
}

} // namespace render
