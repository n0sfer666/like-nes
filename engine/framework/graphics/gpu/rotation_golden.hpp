#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "fixmath.hpp"

namespace rotation_golden {

constexpr uint32_t W = 240;
constexpr uint32_t H = 180;
constexpr uint32_t TEX_W = 5;
constexpr uint32_t TEX_H = 3;
constexpr uint8_t CLEAR[4] = {40, 90, 160, 255};

struct Shape {
    framework::Vec2 center{};
    framework::Vec2 half{};
    framework::Vec2 dir{};
    uint32_t rgba = 0xffffffffu;
    uint8_t flip = 0;
    bool textured = false;
};

enum class Rule { Right, Opposite, Upright, Corner, FlipBlind };

struct Reference {
    std::vector<uint8_t> px;
    std::vector<uint8_t> certain;
};

std::vector<uint8_t> texels();
Reference reference(std::span<const Shape> shapes, Rule rule);

} // namespace rotation_golden
