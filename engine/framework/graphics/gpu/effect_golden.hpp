#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "quad_types.hpp"

namespace effect_golden {

inline constexpr uint32_t W = 192, H = 80;
inline constexpr uint32_t CELL = 8, ATLAS_W = 2 * CELL, ATLAS_H = CELL;
inline constexpr uint8_t CLEAR[4] = {24, 32, 56, 255};

enum class Effect : uint8_t { Plain, Flash, Outline, Dissolve };

struct Item {
    Effect effect = Effect::Plain;
    render::Quad quad;
    render::QuadParams params;
};

enum class Rule : uint8_t {
    Right,
    GammaMix,
    ScreenPixels,
    NeighbourLeak,
    NoiseDecoded,
    ParamsShifted,
    FlipBlind
};

std::vector<uint8_t> atlas_straight();
std::vector<uint8_t> noise();
std::vector<Item> scene();
std::vector<uint8_t> reference(std::span<const Item> items, bool srgb, Rule rule);

} // namespace effect_golden
