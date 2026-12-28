#include "load_measure.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <thread>

namespace renderload {
namespace {

using Clock = std::chrono::steady_clock;
constexpr uint32_t WARM_UP = 10, CALIBRATIONS = 3;

struct ClockPair {
    uint64_t tick = 0;
    Clock::time_point cpu;
};

bool shoot(PassTimer& timer, const DrawFrame& draw, ClockPair& out) {
    std::vector<uint64_t> ticks;
    for (uint32_t i = 0; i < WARM_UP; ++i) {
        timer.begin_frame();
        draw(timer);
        if (!timer.read(ticks)) return false;
        out.cpu = Clock::now();
    }
    out.tick = *std::max_element(ticks.begin(), ticks.end());
    return out.tick != 0;
}

double ns_per_tick_between(const ClockPair& a, const ClockPair& b) {
    if (b.tick <= a.tick) return 0;
    return std::chrono::duration<double, std::nano>(b.cpu - a.cpu).count() /
           static_cast<double>(b.tick - a.tick);
}

} // namespace

bool calibrate(PassTimer& timer, const DrawFrame& draw, uint32_t pause_ms, double& ns_per_tick) {
    for (uint32_t attempt = 0; attempt < CALIBRATIONS; ++attempt) {
        std::array<ClockPair, 3> marks;
        for (size_t i = 0; i < marks.size(); ++i) {
            if (i > 0) std::this_thread::sleep_for(std::chrono::milliseconds(pause_ms));
            if (!shoot(timer, draw, marks[i])) return false;
        }
        const auto ratio = steady_ratio(ns_per_tick_between(marks[0], marks[1]),
                                        ns_per_tick_between(marks[1], marks[2]));
        if (!ratio) continue;
        ns_per_tick = *ratio;
        return true;
    }
    return false;
}

bool measure_in_turn(PassTimer& timer, std::span<const DrawFrame> draws, double ns_per_tick,
                     uint32_t frames, std::vector<Measured>& out) {
    out.assign(draws.size(), Measured{});
    std::vector<uint64_t> ticks;
    uint64_t read_before = 0;
    for (uint32_t i = 0; i < WARM_UP + frames; ++i) {
        for (size_t d = 0; d < draws.size(); ++d) {
            timer.begin_frame();
            draws[d](timer);
            if (!timer.read(ticks)) return false;
            const auto times = frame_times(ticks, ns_per_tick, read_before);
            for (const uint64_t tick : ticks) read_before = std::max(read_before, tick);
            if (i < WARM_UP) continue;
            if (!times) {
                ++out[d].dropped;
                continue;
            }
            out[d].passes.resize(times->passes_ms.size());
            for (size_t p = 0; p < out[d].passes.size(); ++p)
                out[d].passes[p].add(times->passes_ms[p]);
            out[d].frame.add(times->frame_ms);
        }
    }
    return std::all_of(out.begin(), out.end(),
                       [frames](const Measured& m) { return m.frame.size() * 2 > frames; });
}

} // namespace renderload
