#include <array>
#include <cstddef>
#include <utility>

#include "effect_golden.hpp"

namespace effect_golden {
namespace {

constexpr uint32_t BIG = 64;
constexpr uint32_t FLIP_H = 4;

Picture big_atlas() {
    Picture out{{}, BIG, BIG};
    for (uint32_t y = 0; y < BIG; ++y)
        for (uint32_t x = 0; x < BIG; ++x) {
            const auto alpha = static_cast<uint8_t>(x < 8 ? 0 : x < 24 ? 140 : 255);
            out.px.insert(out.px.end(), {static_cast<uint8_t>(40 + 3 * y), 120,
                                         static_cast<uint8_t>(230 - 3 * x), alpha});
        }
    return out;
}

Picture tone() {
    constexpr std::array<std::array<uint8_t, 4>, 4> COLOURS = {
        {{220, 90, 30, 255}, {60, 160, 220, 128}, {130, 130, 130, 60}, {20, 200, 90, 200}}};
    Picture out{{}, CELL, CELL};
    for (uint32_t y = 0; y < CELL; ++y)
        for (uint32_t x = 0; x < CELL; ++x)
            for (const uint8_t c : COLOURS[y / 4 * 2 + x / 4]) out.px.push_back(c);
    return out;
}

Item big(Effect effect, float x, std::array<float, 8> params) {
    Item it;
    it.effect = effect;
    it.quad.x = x;
    it.quad.y = 8;
    it.quad.w = it.quad.h = it.quad.tw = it.quad.th = static_cast<float>(BIG);
    for (std::size_t i = 0; i < params.size(); ++i) it.params.value[i] = params[i];
    return it;
}

} // namespace

Pictures bundle_pictures(Picture noise) { return {big_atlas(), std::move(noise), tone()}; }

std::vector<Item> bundle_scene() {
    std::vector<Item> out;
    out.push_back(big(Effect::Dissolve, 0, {1, 0.55f, 0.1f, 1, 0.5f, 0.09f}));
    out.push_back(big(Effect::Tone, 64, {}));
    out.push_back(big(Effect::Dissolve, 128, {0.3f, 0.6f, 1, 0.8f, 0.3f, 0.15f}));
    out.back().quad.flip = FLIP_H;
    return out;
}

} // namespace effect_golden
