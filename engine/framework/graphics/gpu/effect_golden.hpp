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

enum class Effect : uint8_t { Plain, Flash, Outline, Dissolve, Tone };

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
    FlipBlind,
    ToneRaw,
    ToneStraight
};

struct Picture {
    std::vector<uint8_t> px;
    uint32_t w = 0, h = 0;
};

struct Pictures {
    Picture atlas, noise, tone;
};

Pictures pictures();
std::vector<Item> scene();
Pictures bundle_pictures(Picture noise);
std::vector<Item> bundle_scene();
std::vector<uint8_t> reference(const Pictures& from, std::span<const Item> items, bool srgb, Rule rule);

} // namespace effect_golden
