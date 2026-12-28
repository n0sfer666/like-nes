#pragma once
#include <array>
#include <cstdint>
#include <vector>

inline constexpr uint32_t SIDE = 64;
inline constexpr uint32_t CELLS = 4;
inline constexpr std::array<uint8_t, 4> SPRITE = {200, 120, 40, 255};

bool picture_matches(const std::vector<uint8_t>& pixels);
