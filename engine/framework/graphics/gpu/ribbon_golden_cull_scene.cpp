#include <algorithm>
#include <cmath>
#include <numbers>

#include "field_make.hpp"
#include "ribbon_golden_cull.hpp"

namespace ribbon_golden {
namespace {

render::ShapePlace beyond(uint32_t edge, float along, float out) {
    switch (edge) {
        case 0: return {{WIDE + out, along}, {1, 0}};
        case 1: return {{along, HIGH + out}, {0, 1}};
        case 2: return {{-out, along}, {-1, 0}};
        default: return {{along, -out}, {0, -1}};
    }
}

class Dice {
public:
    float in(float from, float to) {
        state_ = state_ * 1664525u + 1013904223u;
        return from + (to - from) * static_cast<float>(state_ >> 8) / 16777216.0f;
    }
    uint32_t of(uint32_t sides) { return std::min(static_cast<uint32_t>(in(0, static_cast<float>(sides))), sides - 1); }

private:
    uint32_t state_ = 30;
};

} // namespace

std::vector<Ribbon> peeking_ribbons() {
    const float arm = 40, rise = arm / std::sqrt(3.5f * 3.5f - 1);
    render::RibbonStyle tip, corner, belly;
    tip.fill = corner.fill = belly.fill = render::paint_solid(0xffffffff);
    tip.width = 12;
    corner.width = 32, corner.join = render::RibbonJoin::Round, corner.cap = render::RibbonCap::Square;
    belly.width = 8, belly.join = render::RibbonJoin::Round;
    std::vector<Ribbon> out;
    for (uint32_t edge = 0; edge < 4; ++edge) {
        out.push_back({"a miter tip", {{arm, -rise}, {0, 0}, {arm, rise}}, beyond(edge, 16, 18), tip, {}});
        out.push_back({"out of sight", {{0, -8}, {0, 8}}, beyond(edge, 48, 60), belly, {}});
        out.push_back({"out of sight", {{0, -8}, {0, 8}}, beyond(edge, 48, 60), belly, {}});
        out.push_back({"a cap corner", {{0, 0}, {30, 30}}, beyond(edge, 48, 20), corner, {}});
        out.push_back({"a wide profile", {{0, -8}, {0, 8}}, beyond(edge, 80, 11), belly, {{0, 3}, {1, 3}}});
    }
    return out;
}

std::vector<Ribbon> ribbon_crowd() {
    Dice dice;
    std::vector<Ribbon> out;
    for (uint32_t i = 0; i < CROWD; ++i) {
        Ribbon r{"crowd", {}, beyond(dice.of(4), dice.in(0, WIDE), dice.in(-10, 60)), {}, {}};
        const float turn = dice.in(0, 2 * std::numbers::pi_v<float>);
        r.place.dir = {std::cos(turn), std::sin(turn)};
        r.place.scale = dice.in(0.5f, 2);
        for (uint32_t k = 0, count = 2 + dice.of(4); k < count; ++k)
            r.path.push_back({dice.in(-12, 12), dice.in(-12, 12)});
        r.style.fill = render::paint_solid(0xffffff60);
        r.style.width = dice.in(0.2f, 10);
        r.style.join = static_cast<render::RibbonJoin>(dice.of(3));
        r.style.cap = static_cast<render::RibbonCap>(dice.of(3));
        r.style.miter = dice.in(1, 4);
        r.style.closed = dice.of(4) == 0;
        if (dice.of(2) == 0) r.stops = {{0, dice.in(0, 2)}, {1, dice.in(0, 2)}};
        out.push_back(r);
    }
    return out;
}

} // namespace ribbon_golden
