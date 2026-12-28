#include "world.hpp"

#include <algorithm>
#include <limits>

#include "combat.hpp"

namespace pilot {
namespace {

void spawn(World& world, int index, Vec2 floor, int health) {
    auto& actor = world.actors[index];
    actor = {};
    actor.active = actor.present = true;
    actor.seq = ++world.sequence;
    actor.floor = floor;
    actor.health = health;
    actor.facing = is_player(index) ? 1 : -1;
}

bool pressed(const input::InputFrame& input, Action action) {
    return (input.pressed & (uint64_t{1} << action)) != 0;
}

void move_floor(Actor& a, Vec2 delta) {
    a.floor.x = std::clamp(a.floor.x + delta.x, fix32::from_int(ROAD_LEFT), fix32::from_int(ROAD_RIGHT));
    a.floor.y = std::clamp(a.floor.y + delta.y, fix32::from_int(ROAD_FAR), fix32::from_int(ROAD_NEAR));
}

void move_player(Actor& a, const Balance& b, const input::InputFrame& input) {
    move_floor(a, {input.axes[Across] * b.fighters.walk_x, input.axes[Depth] * b.fighters.walk_depth});
}

void step_player(World& world, const Balance& b, const FrameInputs& inputs, int i) {
    auto& a = world.actors[i];
    const auto& in = inputs[i].frame;
    if (a.attack == Attack::None && a.held == NO_ACTOR && in.axes[Across].raw != 0)
        a.facing = in.axes[Across].raw > 0 ? 1 : -1;
    if (pressed(in, Grapple)) grapple(world, b, i);
    if (pressed(in, Jump) && a.height.raw == 0 && a.held == NO_ACTOR && a.attack == Attack::None) {
        a.vy = b.fighters.jump_vy;
        ++world.stats.jumps;
    }
    strike(world, b, i, pressed(in, Strike));
    if (a.attack == Attack::None && a.held == NO_ACTOR) move_player(a, b, in);
}

void step_enemy(World& world, const Balance& b, int i) {
    auto& a = world.actors[i];
    if (a.attack != Attack::None) return;
    const int nearest = nearest_player(world, i);
    if (nearest == NO_ACTOR) return;
    const auto& target = world.actors[nearest];
    const auto dx = target.floor.x - a.floor.x, depth = target.floor.y - a.floor.y;
    const auto spec = attack_spec(b, Attack::Enemy);
    if (dx.raw != 0) a.facing = dx.raw > 0 ? 1 : -1;
    if (can_hit(a, target, nearest, spec, b)) {
        a.attack = Attack::Enemy;
        return;
    }
    move_floor(a, {std::clamp(dx, -b.enemies.walk_x, b.enemies.walk_x),
                   std::clamp(depth, -b.enemies.walk_depth, b.enemies.walk_depth)});
}

void step_height(Actor& a, fix32 gravity) {
    if (a.height.raw == 0 && a.vy.raw == 0) return;
    a.vy = a.vy - gravity;
    a.height = a.height + a.vy;
    if (a.height.raw > 0) return;
    a.height = a.vy = {};
}

void sync_players(World& world, const Balance& b, const FrameInputs& inputs) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& a = world.actors[i];
        if (!inputs[i].present) {
            if (a.present) interrupt(world, i);
            a.present = false;
        } else if (!a.active) {
            const auto pos = i == 0 ? Vec2{b.wave.player_x, b.wave.player_depth} : Vec2{b.wave.partner_x, b.wave.partner_depth};
            spawn(world, i, pos, b.fighters.health.to_int());
        } else {
            a.present = true;
        }
    }
}

void prepare(World& world, const Balance& b) {
    for (int i = 0; i < ACTOR_COUNT; ++i) {
        auto& a = world.actors[i];
        if (a.attack != Attack::None && a.age >= attack_spec(b, a.attack).ticks) clear_attack(a);
        if (a.held != NO_ACTOR && (--a.grip == 0 || !can_fight(world.actors[a.held]))) release_grip(world, i);
    }
}

} // namespace

bool is_player(int index) { return index < PLAYER_COUNT; }

bool can_fight(const Actor& actor) {
    return actor.active && actor.present && actor.health > 0;
}

void restart_wave(World& world, const Balance& b, bool partner) {
    world.actors = {};
    world.sequence = 0;
    if (world.tick != 0) ++world.stats.restarts;
    spawn(world, 0, {b.wave.player_x, b.wave.player_depth}, b.fighters.health.to_int());
    if (partner) spawn(world, 1, {b.wave.partner_x, b.wave.partner_depth}, b.fighters.health.to_int());
    const bool grab = world.scenario == Scenario::Grab;
    const auto pos = grab ? Vec2{b.wave.grab_enemy_x, b.wave.grab_enemy_depth} : Vec2{b.wave.enemy_x, b.wave.enemy_depth};
    spawn(world, 2, pos, b.enemies.health.to_int());
    if (grab) spawn(world, 3, {b.wave.grab_other_x, b.wave.grab_other_depth}, b.enemies.health.to_int());
}

int nearest_player(const World& world, int enemy) {
    const auto& a = world.actors[enemy];
    int nearest = NO_ACTOR;
    int64_t best = std::numeric_limits<int64_t>::max();
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& target = world.actors[i];
        if (!can_fight(target)) continue;
        const int64_t dx = int64_t{a.floor.x.raw} - target.floor.x.raw;
        const int64_t dy = int64_t{a.floor.y.raw} - target.floor.y.raw;
        const int64_t distance = dx * dx + dy * dy;
        if (distance < best || (distance == best && nearest != NO_ACTOR && target.seq < world.actors[nearest].seq)) {
            best = distance;
            nearest = i;
        }
    }
    return nearest;
}

void step(World& world, const Balance& b, const FrameInputs& inputs) {
    if (inputs[0].present && pressed(inputs[0].frame, Restart)) restart_wave(world, b, inputs[1].present);
    sync_players(world, b, inputs);
    prepare(world, b);
    for (int i = 0; i < ACTOR_COUNT; ++i) {
        auto& a = world.actors[i];
        if (!a.active) continue;
        if (a.stun > 0) --a.stun;
        else if (can_fight(a) && a.held_by == NO_ACTOR) {
            if (is_player(i)) step_player(world, b, inputs, i);
            else step_enemy(world, b, i);
        }
        step_height(a, b.fighters.gravity);
        if (is_player(i)) world.stats.jump_peak = std::max(world.stats.jump_peak, a.height);
    }
    resolve_attacks(world, b);
    for (auto& a : world.actors)
        if (a.attack != Attack::None) ++a.age;
    ++world.tick;
}

} // namespace pilot
