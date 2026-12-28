#pragma once
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "load_timer.hpp"
#include "load_times.hpp"

namespace renderload {

using DrawFrame = std::function<void(PassTimer&)>;

struct Measured {
    std::vector<Samples> passes;
    Samples frame;
    uint32_t dropped = 0;
};

bool calibrate(PassTimer& timer, const DrawFrame& draw, uint32_t pause_ms, double& ns_per_tick);
bool measure_in_turn(PassTimer& timer, std::span<const DrawFrame> draws, double ns_per_tick,
                     uint32_t frames, std::vector<Measured>& out);

} // namespace renderload
