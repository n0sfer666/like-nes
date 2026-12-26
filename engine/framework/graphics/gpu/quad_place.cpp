#include "quad_place.hpp"

#include <cstdint>

namespace framework::graphics {
namespace {

constexpr int64_t UNIT = fix32::ONE;
constexpr int64_t UNIT_SLACK = 64;

float px(fix32 v) { return static_cast<float>(v.raw) / static_cast<float>(fix32::ONE); }

bool within(int64_t v, int64_t limit) { return v >= -limit && v <= limit; }

bool is_unit(Vec2 dir) {
    const int64_t x = dir.x.raw, y = dir.y.raw;
    if (!within(x, UNIT + UNIT_SLACK) || !within(y, UNIT + UNIT_SLACK)) return false;
    return within(x * x + y * y - UNIT * UNIT, 2 * UNIT * UNIT_SLACK);
}

} // namespace

bool place_quad(Vec2 center, Vec2 half, Vec2 dir, render::Quad& out) {
    if (!is_unit(dir)) return false;
    out.x = px(center.x - half.x);
    out.y = px(center.y - half.y);
    out.w = px(half.x) * 2;
    out.h = px(half.y) * 2;
    out.dx = px(dir.x);
    out.dy = px(dir.y);
    return true;
}

} // namespace framework::graphics
