#pragma once
#include <cstdint>
#include <optional>

#include "gpu.hpp"
#include "load_times.hpp"
#include "quad_batch.hpp"
#include "shape_material.hpp"

namespace renderload {

enum class EffectUse { Sprites, SpritesAndShapes };

struct EffectSet {
    EffectUse use = EffectUse::Sprites;
    float salt = 0;
    uint32_t count = 1;
};

struct EffectTimes {
    Samples sprites;
    Samples shapes;
    Samples next;
    Samples shapes_again;
};

std::optional<render::ShapeMaterial> add_effects(render::QuadRenderer& quads, const EffectSet& wanted);
std::optional<double> time_first_effect(const GpuContext& gpu);
bool time_effects(const GpuContext& gpu, uint32_t rounds, EffectTimes& out);

} // namespace renderload
