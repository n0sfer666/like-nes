#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace render {

struct TickSpan {
    double ns_per_tick = 0;
    uint64_t not_before = 0;
    uint64_t busy_until = 0;
};

std::size_t keep_written(std::span<const uint64_t> ticks, uint64_t before, std::span<uint64_t> kept,
                         std::span<uint32_t> passes);
std::optional<double> pass_times(std::span<const uint64_t> ticks, const TickSpan& span, std::span<double> passes_ms);
std::optional<double> steady_ratio(double first, double second);

} // namespace render
