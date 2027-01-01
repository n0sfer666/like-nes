#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

#include "field_types.hpp"

namespace render::ribbon_test {

struct Exact {
    double x = 0, y = 0;
};

inline Exact mix(Exact a, Exact b, double t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
inline Exact exact(Point p) { return {p.x, p.y}; }
inline double apart(Exact a, Exact b) { return std::hypot(a.x - b.x, a.y - b.y); }

inline Exact casteljau(std::span<const Point> p, double t) {
    const Exact a = mix(exact(p[0]), exact(p[1]), t), b = mix(exact(p[1]), exact(p[2]), t);
    const Exact c = mix(exact(p[2]), exact(p[3]), t);
    return mix(mix(a, b, t), mix(b, c, t), t);
}

inline Exact pyramid(const std::array<Exact, 4>& p, double t) {
    std::array<double, 4> knot{};
    for (std::size_t i = 1; i < 4; ++i) knot[i] = knot[i - 1] + std::sqrt(apart(p[i], p[i - 1]));
    const double at = knot[1] + (knot[2] - knot[1]) * t;
    std::array<Exact, 4> level = p;
    for (std::size_t span = 1; span < 3; ++span)
        for (std::size_t i = 0; i + span < 4; ++i)
            level[i] = mix(level[i], level[i + 1], (at - knot[i]) / (knot[i + span] - knot[i]));
    return mix(level[0], level[1], (at - knot[1]) / (knot[2] - knot[1]));
}

inline std::array<Exact, 4> window(std::span<const Point> p, std::size_t i, bool closed) {
    const std::size_t n = p.size();
    const Exact a = exact(p[i]), b = exact(p[(i + 1) % n]);
    const Exact before = closed || i > 0 ? exact(p[(i + n - 1) % n]) : Exact{2 * a.x - b.x, 2 * a.y - b.y};
    const Exact after = closed || i + 2 < n ? exact(p[(i + 2) % n]) : Exact{2 * b.x - a.x, 2 * b.y - a.y};
    return {before, a, b, after};
}

inline double to_segment(Exact p, Exact a, Exact b) {
    const double x = b.x - a.x, y = b.y - a.y, square = x * x + y * y;
    const double t = square == 0 ? 0 : std::clamp(((p.x - a.x) * x + (p.y - a.y) * y) / square, 0.0, 1.0);
    return apart(p, mix(a, b, t));
}

} // namespace render::ribbon_test
