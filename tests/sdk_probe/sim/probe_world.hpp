#pragma once
#include <array>
#include <cstdint>

#include "clip_read.hpp"
#include "fixmath.hpp"
#include "input_types.hpp"
#include "player.hpp"
#include "probe_tuning.hpp"
#include "world_rng.hpp"

namespace probe {

inline constexpr int BODY_COUNT = 6;

enum Axis : int { Across };
enum Action : int { Swing };

struct Body {
    framework::Vec2 at, speed;
};

struct World {
    uint64_t tick = 0;
    framework::core::WorldRng rng;
    std::array<Body, BODY_COUNT> bodies;
    framework::graphics::ClipView clip;
    framework::graphics::AnimPlayer player;
    uint32_t steps = 0, hits = 0, bounces = 0;
    fix32 last_kick;
};

bool start(World& world, const Tuning& tuning, const framework::graphics::ClipTable& clips);
void step(World& world, const Tuning& tuning, const framework::graphics::ClipTable& clips,
          const input::InputFrame& frame);
uint64_t state_hash(const World& world);

} // namespace probe
