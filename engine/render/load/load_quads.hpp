#pragma once
#include <cstdint>
#include <vector>

#include "quad_batch.hpp"

namespace renderload {

inline constexpr uint32_t FAR_LAYERS = 4;
inline constexpr uint32_t NEAR_LAYERS = 6;
inline constexpr uint32_t SPRITES = 1500;
inline constexpr uint32_t SCENE_QUADS = FAR_LAYERS + NEAR_LAYERS + SPRITES;

struct SceneQuads {
    std::vector<render::Quad> quads;
    std::vector<render::QuadRun> far_runs;
    std::vector<render::QuadRun> near_runs;
};

uint32_t mix(uint32_t v);
SceneQuads build_scene_quads(uint32_t w, uint32_t h, uint32_t tick);
render::Quad layer_quad(uint32_t w, uint32_t h, uint32_t scroll);
bool add_layer_texture(render::QuadRenderer& quads, uint32_t seed);
bool add_scene_textures(render::QuadRenderer& quads);

} // namespace renderload
