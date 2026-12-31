#include "load_measure.hpp"

#include <algorithm>

namespace renderload {
namespace {

constexpr uint32_t WARM_UP = 10;

} // namespace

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
