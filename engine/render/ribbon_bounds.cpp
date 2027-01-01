#include "ribbon_bounds.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace render {
namespace {

constexpr float FAR = std::numeric_limits<float>::infinity();

struct Box {
    Point low{FAR, FAR}, high{-FAR, -FAR};

    void take(Point at, Point arm = {}) {
        low = {std::min(low.x, at.x - arm.x), std::min(low.y, at.y - arm.y)};
        high = {std::max(high.x, at.x + arm.x), std::max(high.y, at.y + arm.y)};
    }
};

RibbonJoin join_of(const RibbonShape& shape) {
    return static_cast<RibbonJoin>(shape.flags >> RIBBON_JOIN_SHIFT & 3u);
}

RibbonCap cap_of(const RibbonShape& shape) {
    return static_cast<RibbonCap>(shape.flags >> RIBBON_CAP_SHIFT & 3u);
}

Point arm_of(RibbonCap cap, Point dir, float reach) {
    const Point flat{std::abs(dir.x) * reach, std::abs(dir.y) * reach};
    if (cap == RibbonCap::Round) return {reach, reach};
    if (cap == RibbonCap::Square) return {flat.x + flat.y, flat.x + flat.y};
    return {flat.y, flat.x};
}

void take_join(Box& box, const RibbonShape& shape, Point at, Point dir, Point after, float reach) {
    if (join_of(shape) == RibbonJoin::Round) box.take(at, {reach, reach});
    if (join_of(shape) != RibbonJoin::Miter) return;
    const float half_turn = std::sqrt(std::max((1 + dir.x * after.x + dir.y * after.y) / 2, 0.0f));
    const Point tip{dir.x - after.x, dir.y - after.y};
    const float length = std::hypot(tip.x, tip.y);
    if (half_turn * shape.miter < 1 || length == 0) return;
    const float far = reach / half_turn / length;
    box.take({at.x + tip.x * far, at.y + tip.y * far});
}

} // namespace

void fill_ribbon_box(RibbonShape& shape, std::span<const RibbonPoint> path) {
    const bool closed = (shape.flags & RIBBON_CLOSED) != 0;
    const std::size_t count = path.size(), arms = closed ? count : count - 1;
    const auto dir_at = [&](std::size_t i) {
        const RibbonPoint &a = path[i % count], &b = path[(i + 1) % count];
        const float length = std::hypot(b.x - a.x, b.y - a.y);
        return Point{(b.x - a.x) / length, (b.y - a.y) / length};
    };
    const float reach = shape.reach / shape.scale;
    Box box;
    for (std::size_t i = 0; i < arms; ++i) {
        const RibbonPoint &a = path[i], &b = path[(i + 1) % count];
        const Point dir = dir_at(i), arm = arm_of(cap_of(shape), dir, reach);
        box.take({a.x, a.y}, arm);
        box.take({b.x, b.y}, arm);
        if (closed || i + 1 < arms) take_join(box, shape, {b.x, b.y}, dir, dir_at(i + 1), reach);
    }
    shape.box[0] = box.low.x, shape.box[1] = box.low.y;
    shape.box[2] = box.high.x - box.low.x, shape.box[3] = box.high.y - box.low.y;
}

float ribbon_margin(const RibbonShape& shape) {
    const bool miter = join_of(shape) == RibbonJoin::Miter;
    const bool square = cap_of(shape) == RibbonCap::Square;
    const float stretch = std::max(miter ? shape.miter : 1.0f, square ? std::numbers::sqrt2_v<float> : 1.0f);
    return (std::max(shape.reach, 0.5f) + 1) * stretch;
}

bool ribbon_off_screen(const RibbonShape& shape, std::span<const RibbonPoint> path, float screen_w, float screen_h) {
    const Point axis{shape.place[2] * shape.scale, shape.place[3] * shape.scale};
    Box box;
    for (const RibbonPoint& p : path) {
        box.take({shape.place[0] + axis.x * p.x - axis.y * p.y, shape.place[1] + axis.y * p.x + axis.x * p.y});
    }
    const float margin = ribbon_margin(shape);
    return box.high.x + margin < 0 || box.high.y + margin < 0 || box.low.x - margin > screen_w ||
           box.low.y - margin > screen_h;
}

} // namespace render
