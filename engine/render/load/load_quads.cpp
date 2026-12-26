#include "load_quads.hpp"

#include <array>

namespace renderload {
namespace {

constexpr uint32_t LAYER_W = 2048, LAYER_H = 1088;
constexpr uint32_t LAYER_TEXTURES = 4;
constexpr uint32_t ATLAS_CELLS = 8, SPRITE_SIZE = 64;
constexpr uint32_t SCROLL_RANGE = 128;
constexpr std::array<uint32_t, NEAR_LAYERS> NEAR_HEIGHT_PERCENT = {100, 100, 70, 50, 40, 30};

uint32_t mix(uint32_t v) {
    v ^= v >> 16;
    v *= 0x7feb352du;
    v ^= v >> 15;
    v *= 0x846ca68bu;
    return v ^ (v >> 16);
}

bool add_noise(render::QuadRenderer& quads, uint32_t w, uint32_t h, uint32_t seed) {
    std::vector<uint8_t> texels(size_t{4} * w * h);
    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            const uint32_t n = mix((y / 4) * w + x / 4 + seed * 0x9e3779b9u);
            uint8_t* const t = &texels[size_t{4} * (size_t{y} * w + x)];
            t[0] = static_cast<uint8_t>(n);
            t[1] = static_cast<uint8_t>(n >> 8);
            t[2] = static_cast<uint8_t>(n >> 16);
            t[3] = 255;
        }
    }
    return quads.add_texture(texels.data(), w, h);
}

render::Quad sprite_quad(uint32_t index, uint32_t w, uint32_t h, uint32_t tick) {
    const uint32_t n = mix(index + 1);
    const uint32_t speed = 1 + n % 3;
    const uint32_t x = (mix(n) + tick * speed) % (w + SPRITE_SIZE);
    const uint32_t y = mix(n + 1) % (h + SPRITE_SIZE);
    render::Quad q;
    q.x = static_cast<float>(x) - SPRITE_SIZE;
    q.y = static_cast<float>(y) - SPRITE_SIZE;
    q.w = q.h = q.tw = q.th = SPRITE_SIZE;
    q.tx = static_cast<float>(n % ATLAS_CELLS * SPRITE_SIZE);
    q.ty = static_cast<float>(n / ATLAS_CELLS % ATLAS_CELLS * SPRITE_SIZE);
    q.rgba = 0xffffffc0u;
    return q;
}

} // namespace

render::Quad layer_quad(uint32_t w, uint32_t h, uint32_t scroll) {
    render::Quad q;
    q.w = q.tw = static_cast<float>(w);
    q.h = q.th = static_cast<float>(h);
    q.tx = static_cast<float>(scroll % SCROLL_RANGE);
    q.rgba = 0xffffff80u;
    return q;
}

SceneQuads build_scene_quads(uint32_t w, uint32_t h, uint32_t tick) {
    SceneQuads out;
    out.quads.reserve(SCENE_QUADS);
    const auto add_layer = [&](std::vector<render::QuadRun>& runs, uint32_t height, uint32_t speed) {
        const uint32_t index = static_cast<uint32_t>(out.quads.size());
        render::Quad q = layer_quad(w, height, tick * speed);
        q.y = static_cast<float>(h - height);
        out.quads.push_back(q);
        runs.push_back(render::QuadRun{index, 1, index % LAYER_TEXTURES});
    };
    for (uint32_t i = 0; i < FAR_LAYERS; ++i) add_layer(out.far_runs, h, 1);
    for (const uint32_t percent : NEAR_HEIGHT_PERCENT) add_layer(out.near_runs, h * percent / 100, 2);
    out.near_runs.push_back(render::QuadRun{FAR_LAYERS + NEAR_LAYERS, SPRITES, LAYER_TEXTURES});
    for (uint32_t i = 0; i < SPRITES; ++i) out.quads.push_back(sprite_quad(i, w, h, tick));
    return out;
}

bool add_layer_texture(render::QuadRenderer& quads, uint32_t seed) {
    return add_noise(quads, LAYER_W, LAYER_H, seed);
}

bool add_scene_textures(render::QuadRenderer& quads) {
    for (uint32_t i = 0; i < LAYER_TEXTURES; ++i)
        if (!add_layer_texture(quads, i)) return false;
    return add_noise(quads, ATLAS_CELLS * SPRITE_SIZE, ATLAS_CELLS * SPRITE_SIZE, LAYER_TEXTURES);
}

} // namespace renderload
