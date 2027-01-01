#pragma once
#include <cmath>

#include "ribbon_golden.hpp"

namespace ribbon_golden {

struct Line {
    Spot at;
    Spot dir;
};

inline Spot plus(Spot a, Spot b) { return {a.x + b.x, a.y + b.y}; }
inline Spot minus(Spot a, Spot b) { return {a.x - b.x, a.y - b.y}; }
inline Spot times(Spot a, double by) { return {a.x * by, a.y * by}; }
inline Spot normal(Spot a) { return {-a.y, a.x}; }
inline double dot(Spot a, Spot b) { return a.x * b.x + a.y * b.y; }
inline double cross(Spot a, Spot b) { return a.x * b.y - a.y * b.x; }
inline double length(Spot a) { return std::hypot(a.x, a.y); }
inline double angle(Spot from, Spot to) { return std::atan2(cross(from, to), dot(from, to)); }

inline Spot crossing(const Line& a, const Line& b) {
    return plus(a.at, times(a.dir, cross(minus(b.at, a.at), b.dir) / cross(a.dir, b.dir)));
}

inline Edge through(Spot a, Spot b, Spot outward, bool soft) {
    const Spot along = minus(b, a);
    const Spot out = times(normal(along), 1 / length(along));
    return {a, dot(out, outward) < 0 ? times(out, -1) : out, soft};
}

} // namespace ribbon_golden
