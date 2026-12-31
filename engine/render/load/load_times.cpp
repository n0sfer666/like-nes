#include "load_times.hpp"

#include <algorithm>
#include <cmath>

#include "pass_times.hpp"

namespace renderload {

std::optional<FrameTimes> frame_times(std::span<const uint64_t> ticks, double ns_per_tick,
                                      uint64_t not_before) {
    FrameTimes out;
    out.passes_ms.resize(ticks.size() / 2);
    const auto frame_ms = render::pass_times(ticks, {ns_per_tick, not_before}, out.passes_ms);
    if (!frame_ms) return std::nullopt;
    out.frame_ms = *frame_ms;
    return out;
}

double Samples::percentile(uint32_t percent) const {
    if (values_.empty()) return 0;
    std::vector<double> sorted = values_;
    std::sort(sorted.begin(), sorted.end());
    const size_t rank = (sorted.size() * percent + 99) / 100;
    return sorted[std::clamp<size_t>(rank, 1, sorted.size()) - 1];
}

std::optional<double> price_per_unit(LoadPoint low, LoadPoint high) {
    const double units = high.units - low.units;
    const double ms = high.ms - low.ms;
    if (!(units > 0) || !(ms > 0)) return std::nullopt;
    return ms / units;
}

double fit_error(const std::array<LoadPoint, 3>& points) {
    const auto& [low, middle, high] = points;
    const double growth = high.ms - low.ms;
    if (!(high.units > low.units) || !(growth > 0)) return 0;
    const double part = (middle.units - low.units) / (high.units - low.units);
    const double expected = low.ms + part * growth;
    return std::abs(middle.ms - expected) / growth;
}

} // namespace renderload
