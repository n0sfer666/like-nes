#include "ribbon_segments.hpp"

#include <algorithm>
#include <cmath>

namespace render {
namespace {

constexpr float BEND = 0.5775f;
constexpr float SLACK = 0.125f;
constexpr float GRID = 16;

float dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
Point side(Point dir) { return {-dir.y, dir.x}; }

struct Arms {
    std::span<RibbonArm> all;
    bool closed = false;

    RibbonArm operator[](int k) const {
        const int count = static_cast<int>(all.size());
        if (closed) return all[static_cast<std::size_t>((k % count + count) % count)];
        return k >= 0 && k < count ? all[static_cast<std::size_t>(k)] : RibbonArm{};
    }
};

RibbonReach reach_of(const RibbonShape& r, float start, float end) {
    return {r.from >= start ? (r.from - start) * r.scale : -1, r.to <= end ? (r.to - start) * r.scale : -1,
            r.from < end && r.to > start ? (end - start) * r.scale : -1, start * r.scale};
}

RibbonArm arm_of(const RibbonShape& r, std::span<const RibbonPoint> path, std::size_t k, bool closed) {
    const bool last = k + 1 == path.size();
    const RibbonPoint& a = path[k];
    RibbonArm arm;
    arm.at = {a.x * r.scale, a.y * r.scale};
    if (last && !closed) return arm;
    const RibbonPoint& b = path[last ? 0 : k + 1];
    const Point way{b.x - a.x, b.y - a.y};
    const float length = std::sqrt(dot(way, way)), unit = std::max(length, 1e-30f);
    arm.dir = {way.x / unit, way.y / unit};
    arm.length = length * r.scale;
    arm.reach = reach_of(r, a.along, last ? r.length : b.along);
    return arm;
}

float turn_of(Point dir, Point after) { return dot(side(dir), after) / std::max(1 + dot(dir, after), 1e-6f); }

float inner_of(const Arms& arms, int k) {
    const float middle = arms[k - 1].turn;
    const float way = middle < 0 ? -1.0f : 1.0f;
    const float bends[4] = {arms[k - 2].turn * way, middle * way, arms[k].turn * way, arms[k + 1].turn * way};
    if (bends[1] <= 0 || bends[2] <= 0) return 0;
    if (std::ranges::any_of(bends, [](float b) { return b < 0 || b > BEND; })) return 0;
    const float before = arms[k - 1].length, own = arms[k].length, behind = arms[k + 1].length;
    const float even = own / (bends[1] + bends[2]);
    const bool first = even * bends[1] <= before, second = even * bends[2] <= behind;
    if (first && second) return way * even;
    if (!first && own - before <= behind) return way * (own - before) / bends[2];
    if (!second && own - behind <= before) return way * (own - behind) / bends[1];
    return 0;
}

float overhang(const RibbonShape& r, float reach, Point dir, Point after) {
    const float cosine = dot(dir, after);
    const float wedge = cosine > 0 ? std::fabs(dot(side(dir), after)) : 1;
    const bool miter = static_cast<RibbonJoin>(r.flags >> RIBBON_JOIN_SHIFT & 3u) == RibbonJoin::Miter;
    const float half_turn = std::sqrt(std::max((1 + cosine) / 2, 0.0f));
    if (!miter || half_turn * r.miter < 1) return reach * wedge;
    return reach * std::max(wedge, std::fabs(turn_of(dir, after)));
}

float on_grid(float v) { return std::round(v * GRID) / GRID; }

void place_corners(const RibbonShape& r, const RibbonArm& own, Point after, Point (&corners)[4]) {
    const float reach = std::max(r.reach, 0.5f) + 1;
    const bool butt = static_cast<RibbonCap>(r.flags >> RIBBON_CAP_SHIFT & 3u) == RibbonCap::Butt;
    const float cap = butt ? 1 : reach;
    const float first = own.reach.head >= 0 ? own.reach.head - cap : -SLACK;
    const float last = own.reach.tail >= 0 ? own.reach.tail + cap
                                           : own.reach.shown + overhang(r, reach, own.dir, after) + SLACK;
    const Point out = side(own.dir), axis{r.place[2], r.place[3]}, across = side(axis);
    for (uint32_t i = 0; i < 4; ++i) {
        const float s = i % 2 == 0 ? first : last, t = i < 2 ? -reach : reach;
        const Point at{own.at.x + own.dir.x * s + out.x * t, own.at.y + own.dir.y * s + out.y * t};
        corners[i] = {on_grid(r.place[0] + axis.x * at.x + across.x * at.y),
                      on_grid(r.place[1] + axis.y * at.x + across.y * at.y)};
    }
}

} // namespace

void build_ribbon_segments(const RibbonShape& shape, uint32_t id, std::span<const RibbonPoint> path,
                           std::span<RibbonArm> arms, std::span<RibbonSegment> to) {
    const bool closed = (shape.flags & RIBBON_CLOSED) != 0;
    const Arms ring{arms, closed};
    const int count = static_cast<int>(path.size());
    for (std::size_t k = 0; k < path.size(); ++k) arms[k] = arm_of(shape, path, k, closed);
    for (int k = 0; k < count; ++k) arms[static_cast<std::size_t>(k)].turn = turn_of(ring[k].dir, ring[k + 1].dir);
    for (int k = 0; k < count; ++k) arms[static_cast<std::size_t>(k)].inner = inner_of(ring, k);
    for (int k = 0; k < count; ++k) {
        const RibbonArm prev = ring[k - 1], own = ring[k], next = ring[k + 1];
        RibbonSegment& s = to[static_cast<std::size_t>(k)];
        s = RibbonSegment{.at_prev = prev.at, .at_own = own.at, .at_next = next.at, .dir_past = ring[k + 2].dir,
             .dir_prev = prev.dir, .dir_own = own.dir, .dir_next = next.dir,
             .prev = prev.reach, .own = own.reach, .next = next.reach,
             .inner = {prev.inner, own.inner, next.inner}, .ribbon = id,
             .ends = (k == 0 ? 1u : 0u) | (k == count - 1 ? 2u : 0u)};
        if (own.reach.shown >= 0) place_corners(shape, own, next.dir, s.corners);
    }
}

} // namespace render
