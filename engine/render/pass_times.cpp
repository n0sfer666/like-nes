#include "pass_times.hpp"

#include <algorithm>
#include <cmath>

namespace render {
namespace {

constexpr double RATIO_TOLERANCE = 0.05;

} // namespace

std::size_t keep_written(std::span<const uint64_t> ticks, uint64_t before, std::span<uint64_t> kept,
                         std::span<uint32_t> passes) {
    std::size_t count = 0;
    for (std::size_t i = 0; i < ticks.size() / 2; ++i) {
        const uint64_t begin = ticks[i * 2], end = ticks[i * 2 + 1];
        if (begin <= before || end < begin) continue;
        kept[count * 2] = begin;
        kept[count * 2 + 1] = end;
        passes[count++] = static_cast<uint32_t>(i);
    }
    return count;
}

std::optional<double> pass_times(std::span<const uint64_t> ticks, const TickSpan& span, std::span<double> passes_ms) {
    if (ticks.empty() || ticks.size() != passes_ms.size() * 2 || !(span.ns_per_tick > 0)) return std::nullopt;
    if (ticks[0] < span.not_before) return std::nullopt;
    const double ms_per_tick = span.ns_per_tick / 1e6;
    const uint64_t start = std::max(ticks[0], span.busy_until);
    uint64_t busy_until = start;
    for (std::size_t i = 0; i < passes_ms.size(); ++i) {
        const uint64_t begin = ticks[i * 2], end = ticks[i * 2 + 1];
        if (begin == 0 || end < begin || begin < ticks[0]) return std::nullopt;
        const uint64_t from = std::max(begin, busy_until);
        passes_ms[i] = end > from ? static_cast<double>(end - from) * ms_per_tick : 0.0;
        busy_until = std::max(busy_until, end);
    }
    const double frame_ms = static_cast<double>(busy_until - start) * ms_per_tick;
    if (!(frame_ms > 0)) return std::nullopt;
    return frame_ms;
}

std::optional<double> steady_ratio(double first, double second) {
    if (!(first > 0) || !(second > 0)) return std::nullopt;
    const double mean = (first + second) / 2;
    if (std::abs(first - second) > mean * RATIO_TOLERANCE) return std::nullopt;
    return mean;
}

} // namespace render
