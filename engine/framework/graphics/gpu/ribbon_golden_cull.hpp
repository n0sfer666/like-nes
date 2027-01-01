#pragma once
#include <cstdint>
#include <vector>

#include "ribbon_golden.hpp"

namespace ribbon_golden {

inline constexpr uint32_t WIDE = 128, HIGH = 96, CROWD = 300;

std::vector<Ribbon> peeking_ribbons();
std::vector<Ribbon> ribbon_crowd();

} // namespace ribbon_golden
