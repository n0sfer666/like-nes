#include "load_times.hpp"

#include <algorithm>
#include <cmath>

namespace renderload {
namespace {

constexpr double RATIO_TOLERANCE = 0.05;

} // namespace

std::optional<FrameTimes> frame_times(std::span<const uint64_t> ticks, double ns_per_tick,
                                      uint64_t not_before) {
    if (ticks.empty() || ticks.size() % 2 != 0 || !(ns_per_tick > 0)) return std::nullopt;
    if (ticks[0] < not_before) return std::nullopt;
    const double ms_per_tick = ns_per_tick / 1e6;
    FrameTimes out;
    uint64_t busy_until = ticks[0];
    for (size_t i = 0; i < ticks.size(); i += 2) {
        const uint64_t begin = ticks[i], end = ticks[i + 1];
        if (begin == 0 || end < begin || begin < ticks[0]) return std::nullopt;
        const uint64_t from = std::max(begin, busy_until);
        out.passes_ms.push_back(end > from ? static_cast<double>(end - from) * ms_per_tick : 0.0);
        busy_until = std::max(busy_until, end);
    }
    out.frame_ms = static_cast<double>(busy_until - ticks[0]) * ms_per_tick;
    if (!(out.frame_ms > 0)) return std::nullopt;
    return out;
}

std::optional<double> steady_ratio(double first, double second) {
    if (!(first > 0) || !(second > 0)) return std::nullopt;
    const double mean = (first + second) / 2;
    if (std::abs(first - second) > mean * RATIO_TOLERANCE) return std::nullopt;
    return mean;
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
