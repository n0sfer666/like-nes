#include <cstddef>

#include "effect_golden.hpp"

namespace effect_golden {
namespace {

using Color = std::array<uint8_t, 4>;

constexpr uint32_t FLIP_D = 1, FLIP_V = 2, FLIP_H = 4;

Color texel(uint32_t x, uint32_t y) {
    if (x >= CELL) return {40, 220, 120, 255};
    if (x < 1 || x > 4 || y < 2 || y > 5) return {0, 0, 0, 0};
    if (x == 1 && y == 2) return {250, 60, 30, 90};
    if (x == 4) return {30, 200, 240, 180};
    if (x == 2) return {0, 0, 0, 255};
    return {static_cast<uint8_t>(60 + 30 * y), 90, static_cast<uint8_t>(240 - 40 * y), 255};
}

Item item(Effect effect, float x, float y, float scale, std::array<float, 8> params = {}) {
    Item it;
    it.effect = effect;
    it.quad.x = x;
    it.quad.y = y;
    it.quad.w = it.quad.h = scale * static_cast<float>(CELL);
    it.quad.tw = it.quad.th = static_cast<float>(CELL);
    for (std::size_t i = 0; i < params.size(); ++i) it.params.value[i] = params[i];
    return it;
}

Color noise_texel(uint32_t x, uint32_t y) {
    const auto v = static_cast<uint8_t>(20 + (y * CELL + x) * 37 % 64 * 215 / 63);
    return {v, v, v, 255};
}

template <class F>
Picture painted(uint32_t w, uint32_t h, F at) {
    Picture out{{}, w, h};
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x)
            for (const uint8_t c : at(x, y)) out.px.push_back(c);
    return out;
}

} // namespace

Pictures pictures() {
    return {painted(ATLAS_W, ATLAS_H, texel), painted(CELL, CELL, noise_texel), {}};
}

std::vector<Item> scene() {
    std::vector<Item> out;
    out.push_back(item(Effect::Flash, 4, 4, 4, {1, 1, 1, 1, 0.5f}));
    out.push_back(item(Effect::Plain, 18, 4, 4));
    out.back().quad.tx = static_cast<float>(CELL);
    out.push_back(item(Effect::Flash, 44, 4, 4, {1, 0.85f, 0.25f, 0.5f, 0.8f}));
    out.push_back(item(Effect::Outline, 90, 4, 2, {0.95f, 0.1f, 0.1f, 1, 1}));
    out.push_back(item(Effect::Outline, 116, 4, 3, {0.2f, 0.4f, 0.9f, 1, 1.6f}));
    out.push_back(item(Effect::Dissolve, 4, 44, 4, {1, 0.55f, 0.1f, 1, 0.45f, 0.2f}));
    out.push_back(item(Effect::Dissolve, 40, 44, 4, {0.6f, 0.6f, 0.62f, 0.7f, 0.3f, 0.28f}));
    out.back().quad.flip = FLIP_D;
    out.back().quad.rgba = 0xffffff80u;
    out.push_back(item(Effect::Outline, 76, 44, 4, {0, 0, 0, 0.6f, 1}));
    out.back().quad.flip = FLIP_H;
    out.back().quad.dx = 0;
    out.back().quad.dy = 1;
    out.push_back(item(Effect::Flash, 112, 44, 4, {0.2f, 0.9f, 1, 1, 0.3f}));
    out.back().quad.rgba = 0xff8040a0u;
    out.push_back(item(Effect::Outline, 150, 44, 4, {1, 1, 0.4f, 1, 1}));
    out.back().quad.flip = FLIP_V;
    out.back().quad.rgba = 0xffffff80u;
    return out;
}

} // namespace effect_golden
