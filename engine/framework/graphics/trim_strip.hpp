#pragma once
#include <array>
#include <cstdint>
#include <span>

#include "trim_format.hpp"

namespace framework::graphics {

struct TrimSpan {
    int32_t lo = 0;
    int32_t hi = 0;
    bool empty() const { return lo == hi; }
};

struct TrimLevel {
    int32_t at = 0;
    int32_t lo = 0;
    int32_t hi = 0;
};

using TrimStrip = std::array<TrimLevel, TRIM_LEVELS>;

TrimStrip trim_strip(std::span<const TrimSpan> lines, int32_t width);

} // namespace framework::graphics
