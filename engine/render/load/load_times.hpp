#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace renderload {

struct FrameTimes {
    std::vector<double> passes_ms;
    double frame_ms = 0;
};

std::optional<FrameTimes> frame_times(std::span<const uint64_t> ticks, double ns_per_tick,
                                      uint64_t not_before = 0);
std::optional<double> steady_ratio(double first, double second);

class Samples {
public:
    void add(double ms) { values_.push_back(ms); }
    size_t size() const { return values_.size(); }
    double percentile(uint32_t percent) const;

private:
    std::vector<double> values_;
};

struct LoadPoint {
    double units = 0;
    double ms = 0;
};

std::optional<double> price_per_unit(LoadPoint low, LoadPoint high);
double fit_error(const std::array<LoadPoint, 3>& points);

} // namespace renderload
