#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

#include "field_golden.hpp"
#include "field_make.hpp"

namespace field_golden {
namespace {

constexpr double PI = std::numbers::pi;
constexpr int STEPS = 512;

render::Point point(Spot s) { return {static_cast<float>(s.x), static_cast<float>(s.y)}; }
render::Point facing(double turn) { return point({std::cos(turn), std::sin(turn)}); }
float real(double v) { return static_cast<float>(v); }

Spot placed(Spot c, double x, double y, double turn) {
    return {c.x + x * std::cos(turn) - y * std::sin(turn), c.y + x * std::sin(turn) + y * std::cos(turn)};
}

void sweep(Loop& loop, Spot c, double r, double from, double to) {
    for (int i = 0; i <= STEPS; ++i) loop.push_back(placed(c, r, 0, from + (to - from) * i / STEPS));
}

Loop round(Spot c, double r) {
    Loop loop;
    sweep(loop, c, r, 0, 2 * PI);
    return loop;
}

Loop box(Spot c, double hx, double hy, double turn) {
    return {placed(c, -hx, -hy, turn), placed(c, hx, -hy, turn), placed(c, hx, hy, turn),
            placed(c, -hx, hy, turn)};
}

double to_segment(Spot p, Spot a, Spot b) {
    const double x = b.x - a.x, y = b.y - a.y;
    const double length = x * x + y * y;
    const double t = length == 0 ? 0 : std::clamp(((p.x - a.x) * x + (p.y - a.y) * y) / length, 0.0, 1.0);
    return std::hypot(p.x - a.x - x * t, p.y - a.y - y * t);
}

} // namespace

Part circle(Spot c, double r) { return {render::field_circle(point(c), real(r)), {round(c, r)}}; }

Part ellipse(Spot c, double rx, double ry, double turn) {
    Loop loop;
    for (int i = 0; i < STEPS; ++i) {
        const double a = 2 * PI * i / STEPS;
        loop.push_back(placed(c, rx * std::cos(a), ry * std::sin(a), turn));
    }
    return {render::field_ellipse(point(c), real(rx), real(ry), facing(turn)), {loop}};
}

Part ring(Spot c, double inner, double outer) {
    return {render::field_ring(point(c), real(inner), real(outer)), {round(c, inner), round(c, outer)}};
}

Part arc(Spot c, double r, double width, double turn, double half) {
    Loop loop;
    sweep(loop, c, r + width / 2, turn - half, turn + half);
    sweep(loop, placed(c, r, 0, turn + half), width / 2, turn + half, turn + half + PI);
    sweep(loop, c, r - width / 2, turn + half, turn - half);
    sweep(loop, placed(c, r, 0, turn - half), width / 2, turn - half + PI, turn - half + 2 * PI);
    return {render::field_arc(point(c), real(r), real(width), facing(turn), real(half)), {loop}};
}

Part sector(Spot c, double r, double turn, double half) {
    Loop loop{c};
    sweep(loop, c, r, turn - half, turn + half);
    return {render::field_sector(point(c), real(r), facing(turn), real(half)), {loop}};
}

Part capsule(Spot from, Spot to, double r) {
    const double turn = std::atan2(to.y - from.y, to.x - from.x);
    Loop loop;
    sweep(loop, to, r, turn - PI / 2, turn + PI / 2);
    sweep(loop, from, r, turn + PI / 2, turn + 3 * PI / 2);
    return {render::field_capsule(point(from), point(to), real(r)), {loop}};
}

Part rect(Spot c, double hx, double hy, double turn) {
    return {render::field_rect(point(c), real(hx), real(hy), facing(turn)), {box(c, hx, hy, turn)}};
}

Part round_rect(Spot c, double hx, double hy, double corner, double turn) {
    Loop loop;
    const double x = hx - corner, y = hy - corner;
    sweep(loop, placed(c, x, y, turn), corner, turn, turn + PI / 2);
    sweep(loop, placed(c, -x, y, turn), corner, turn + PI / 2, turn + PI);
    sweep(loop, placed(c, -x, -y, turn), corner, turn + PI, turn + 3 * PI / 2);
    sweep(loop, placed(c, x, -y, turn), corner, turn + 3 * PI / 2, turn + 2 * PI);
    return {render::field_round_rect(point(c), real(hx), real(hy), real(corner), facing(turn)), {loop}};
}

Part polygon(Spot c, double r, uint32_t sides, double turn) {
    Loop loop;
    for (uint32_t i = 0; i < sides; ++i) loop.push_back(placed(c, r, 0, turn + 2 * PI * i / sides));
    return {render::field_polygon(point(c), real(r), sides, facing(turn)), {loop}};
}

Part thin(const Part& actual, const Part& raised, double fade) { return {actual.field, raised.loops, fade}; }

double signed_distance(const Part& part, Spot p) {
    double nearest = std::numeric_limits<double>::max();
    bool inside = false;
    for (const Loop& loop : part.loops) {
        for (std::size_t i = 0; i < loop.size(); ++i) {
            const Spot a = loop[i], b = loop[(i + 1) % loop.size()];
            nearest = std::min(nearest, to_segment(p, a, b));
            if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (p.y - a.y) / (b.y - a.y) * (b.x - a.x))
                inside = !inside;
        }
    }
    return inside ? -nearest : nearest;
}

} // namespace field_golden
