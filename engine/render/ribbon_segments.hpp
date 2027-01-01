#pragma once
#include <cstdint>
#include <span>

#include "ribbon_types.hpp"

namespace render {

struct RibbonReach {
    float head = -1, tail = -1, shown = -1, along = 0;
};

struct RibbonArm {
    Point at{}, dir{};
    RibbonReach reach{};
    float length = 0, turn = 0, inner = 0;
};

struct RibbonSegment {
    Point corners[4] = {};
    Point at_prev{}, at_own{}, at_next{}, dir_past{};
    Point dir_prev{}, dir_own{}, dir_next{};
    RibbonReach prev{}, own{}, next{};
    float inner[3] = {};
    uint32_t ribbon = 0, ends = 0;
};
static_assert(sizeof(RibbonSegment) == 156);

void build_ribbon_segments(const RibbonShape& shape, uint32_t id, std::span<const RibbonPoint> path,
                           std::span<RibbonArm> arms, std::span<RibbonSegment> to);

} // namespace render
