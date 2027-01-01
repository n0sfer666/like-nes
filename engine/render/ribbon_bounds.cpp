#include "ribbon_bounds.hpp"

#include <algorithm>
#include <limits>
#include <numbers>

namespace render {

float ribbon_margin(const RibbonShape& shape) {
    const bool miter = static_cast<RibbonJoin>(shape.flags >> RIBBON_JOIN_SHIFT & 3u) == RibbonJoin::Miter;
    const bool square = static_cast<RibbonCap>(shape.flags >> RIBBON_CAP_SHIFT & 3u) == RibbonCap::Square;
    const float stretch = std::max(miter ? shape.miter : 1.0f, square ? std::numbers::sqrt2_v<float> : 1.0f);
    return (std::max(shape.reach, 0.5f) + 1) * stretch;
}

bool ribbon_off_screen(const RibbonShape& shape, std::span<const RibbonPoint> path, float screen_w, float screen_h) {
    constexpr float FAR = std::numeric_limits<float>::infinity();
    const Point axis{shape.place[2] * shape.scale, shape.place[3] * shape.scale};
    Point low{FAR, FAR}, high{-FAR, -FAR};
    for (const RibbonPoint& p : path) {
        const Point at{shape.place[0] + axis.x * p.x - axis.y * p.y, shape.place[1] + axis.y * p.x + axis.x * p.y};
        low = {std::min(low.x, at.x), std::min(low.y, at.y)};
        high = {std::max(high.x, at.x), std::max(high.y, at.y)};
    }
    const float margin = ribbon_margin(shape);
    return high.x + margin < 0 || high.y + margin < 0 || low.x - margin > screen_w || low.y - margin > screen_h;
}

} // namespace render
