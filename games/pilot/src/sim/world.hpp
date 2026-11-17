#pragma once
#include <array>
#include <cstdint>

#include "action_buffer.hpp"
#include "balance.hpp"
#include "input_types.hpp"
#include "shape.hpp"

namespace pilot {

using framework::Vec2;

enum Action : int { Jump, Strike, Grapple, Restart, Overlay };
enum Axis : int { Across, Depth };
enum class Scenario { Road, Grab };

struct PlayerInput {
    bool present = false;
    input::InputFrame frame{};
};
using FrameInputs = std::array<PlayerInput, 2>;

inline constexpr int PLAYER_COUNT = 2, ACTOR_COUNT = 4, NO_ACTOR = -1;

enum class Attack : uint8_t { None, First, Second, Third, Enemy };

struct Actor {
    bool active = false;
    bool present = false;
    uint32_t seq = 0;
    Vec2 floor{};
    fix32 height, vy;
    int health = 0;
    int facing = 1;
    Attack attack = Attack::None;
    int age = 0, stun = 0;
    bool swung = false;
    int held = NO_ACTOR, held_by = NO_ACTOR, grip = 0;
    framework::input::ActionBuffer buffer;
};

struct FightStats {
    std::array<uint32_t, 3> chain{};
    fix32 jump_peak;
    uint32_t player_hits = 0, enemy_hits = 0, grabs = 0, throws = 0, jumps = 0, restarts = 0;
};

struct World {
    std::array<Actor, ACTOR_COUNT> actors{};
    FightStats stats;
    uint32_t sequence = 0;
    uint64_t tick = 0;
    Scenario scenario = Scenario::Road;
};

struct AttackSpec {
    int ticks, hit, open, damage;
    fix32 reach, height, half_height, half_depth, knock;
    int stun;
};

bool is_player(int index);
bool can_fight(const Actor& actor);
void restart_wave(World& world, const Balance& b, bool partner);
void step(World& world, const Balance& b, const FrameInputs& inputs);
int nearest_player(const World& world, int enemy);
int grab_target(const World& world, const Balance& b, int player);
AttackSpec attack_spec(const Balance& b, Attack attack);
framework::physics::Aabb hurt_box(const Actor& actor, const Balance& b, int index);
framework::physics::Aabb hit_box(const Actor& actor, const AttackSpec& attack);
framework::physics::Aabb grab_box(const Actor& actor, const Balance& b);
uint64_t state_hash(const World& world, const Balance& b);

} // namespace pilot
