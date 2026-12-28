#include "combat.hpp"

#include <algorithm>

namespace pilot {
namespace {

using framework::physics::Aabb;
using framework::physics::overlaps;

fix32 absolute(fix32 v) { return v.raw < 0 ? -v : v; }

fix32 front(const Actor& a, fix32 distance) {
    return a.floor.x + (a.facing > 0 ? distance : -distance);
}

Aabb front_box(const Actor& a, fix32 distance, fix32 low, fix32 high) {
    const fix32 edge = front(a, distance);
    return {{std::min(a.floor.x, edge), low}, {std::max(a.floor.x, edge), high}};
}

fix32 half_depth(const Balance& b, int index) {
    return is_player(index) ? b.fighters.half_depth : b.enemies.half_depth;
}

void damage(World& world, int target, int amount, fix32 knock, int facing, int stun) {
    auto& actor = world.actors[target];
    actor.health = std::max(0, actor.health - amount);
    actor.floor.x = std::clamp(actor.floor.x + (facing > 0 ? knock : -knock),
                               fix32::from_int(ROAD_LEFT), fix32::from_int(ROAD_RIGHT));
    interrupt(world, target);
    actor.stun = stun;
}

} // namespace

void clear_attack(Actor& actor) {
    actor.attack = Attack::None;
    actor.age = 0;
    actor.swung = false;
}

void release_grip(World& world, int holder) {
    auto& actor = world.actors[holder];
    if (actor.held == NO_ACTOR) return;
    world.actors[actor.held].held_by = NO_ACTOR;
    actor.held = NO_ACTOR;
    actor.grip = 0;
}

void interrupt(World& world, int index) {
    auto& actor = world.actors[index];
    release_grip(world, index);
    if (actor.held_by != NO_ACTOR) release_grip(world, actor.held_by);
    clear_attack(actor);
    framework::input::clear_action(actor.buffer);
}

AttackSpec attack_spec(const Balance& b, Attack attack) {
    const auto& f = b.fighters;
    const auto& e = b.enemies;
    AttackSpec result{0, 0, 0, 0, f.strike_reach, f.strike_height, f.strike_half_height, f.strike_depth,
                      {}, f.hit_stun.to_int()};
    switch (attack) {
    case Attack::None: break;
    case Attack::First:
        result.ticks = f.first_ticks.to_int();
        result.hit = f.first_hit.to_int();
        result.open = f.first_open.to_int();
        result.damage = f.first_damage.to_int();
        break;
    case Attack::Second:
        result.ticks = f.second_ticks.to_int();
        result.hit = f.second_hit.to_int();
        result.open = f.second_open.to_int();
        result.damage = f.second_damage.to_int();
        break;
    case Attack::Third:
        result.ticks = f.third_ticks.to_int();
        result.hit = f.third_hit.to_int();
        result.damage = f.third_damage.to_int();
        result.knock = f.final_knock;
        break;
    case Attack::Enemy:
        return {e.attack_ticks.to_int(), e.attack_hit.to_int(), 0, e.damage.to_int(), e.attack_reach,
                e.attack_height, e.attack_half_height, e.attack_depth, e.knock, e.stun.to_int()};
    }
    return result;
}

Aabb hurt_box(const Actor& a, const Balance& b, int index) {
    const fix32 width = is_player(index) ? b.fighters.half_width : b.enemies.half_width;
    const fix32 height = is_player(index) ? b.fighters.height : b.enemies.height;
    const fix32 foot = a.floor.y - a.height;
    return {{a.floor.x - width, foot - height}, {a.floor.x + width, foot}};
}

Aabb hit_box(const Actor& a, const AttackSpec& attack) {
    const fix32 center = a.floor.y - a.height - attack.height;
    return front_box(a, attack.reach, center - attack.half_height, center + attack.half_height);
}

Aabb grab_box(const Actor& a, const Balance& b) {
    return front_box(a, b.fighters.grab_reach, a.floor.y - b.fighters.height, a.floor.y);
}

bool can_hit(const Actor& a, const Actor& victim, int victim_index, const AttackSpec& attack, const Balance& b) {
    return can_fight(victim) &&
           absolute(a.floor.y - victim.floor.y).raw <= (attack.half_depth + half_depth(b, victim_index)).raw &&
           overlaps(hit_box(a, attack), hurt_box(victim, b, victim_index));
}

int grab_target(const World& world, const Balance& b, int player) {
    const auto& a = world.actors[player];
    int best = NO_ACTOR;
    fix32 distance;
    for (int i = PLAYER_COUNT; i < ACTOR_COUNT; ++i) {
        const auto& target = world.actors[i];
        if (!can_fight(target) || target.held_by != NO_ACTOR || target.height.raw != 0) continue;
        const fix32 dx = target.floor.x - a.floor.x;
        const fix32 gap = absolute(dx);
        if ((a.facing > 0 ? dx.raw < 0 : dx.raw > 0) || gap.raw > b.fighters.grab_reach.raw ||
            absolute(target.floor.y - a.floor.y).raw > b.fighters.grab_depth.raw) continue;
        if (best == NO_ACTOR || gap < distance || (gap == distance && target.seq < world.actors[best].seq)) {
            best = i;
            distance = gap;
        }
    }
    return best;
}

void grapple(World& world, const Balance& b, int player) {
    auto& a = world.actors[player];
    if (a.attack != Attack::None || a.height.raw != 0) return;
    if (a.held != NO_ACTOR) {
        const int victim = a.held;
        release_grip(world, player);
        damage(world, victim, b.fighters.throw_damage.to_int(), b.fighters.throw_knock,
               a.facing, b.fighters.hit_stun.to_int());
        ++world.stats.throws;
        return;
    }
    const int target = grab_target(world, b, player);
    if (target == NO_ACTOR) return;
    interrupt(world, target);
    a.held = target;
    a.grip = b.fighters.grab_ticks.to_int();
    world.actors[target].held_by = player;
    ++world.stats.grabs;
}

void strike(World& world, const Balance& b, int player, bool pressed) {
    auto& a = world.actors[player];
    if (pressed) framework::input::buffer_action(a.buffer, Strike, static_cast<uint16_t>(b.controls.buffer_ticks.to_int()));
    framework::input::take_action(a.buffer, [&](uint16_t) {
        if (a.held != NO_ACTOR) return false;
        const auto spec = attack_spec(b, a.attack);
        if (a.attack != Attack::None && (!a.swung || spec.open == 0 || a.age < spec.open)) return false;
        const auto next = static_cast<Attack>(static_cast<int>(a.attack) + 1);
        clear_attack(a);
        a.attack = next;
        ++world.stats.chain[static_cast<std::size_t>(next) - 1];
        return true;
    });
}

void resolve_attacks(World& world, const Balance& b) {
    struct Hit {
        int source, target, facing;
        AttackSpec spec;
    };
    std::array<Hit, ACTOR_COUNT * ACTOR_COUNT> hits{};
    std::size_t count = 0;
    for (int i = 0; i < ACTOR_COUNT; ++i) {
        auto& a = world.actors[i];
        if (!can_fight(a) || a.held_by != NO_ACTOR || a.attack == Attack::None || a.swung) continue;
        const auto spec = attack_spec(b, a.attack);
        if (a.age < spec.hit) continue;
        a.swung = true;
        for (int j = 0; j < ACTOR_COUNT; ++j)
            if (is_player(i) != is_player(j) && can_hit(a, world.actors[j], j, spec, b))
                hits[count++] = {i, j, a.facing, spec};
    }
    // Evaluate against the same positions, then apply in a stable order.
    for (std::size_t i = 0; i < count; ++i) {
        const auto& hit = hits[i];
        if (!can_fight(world.actors[hit.target])) continue;
        damage(world, hit.target, hit.spec.damage, hit.spec.knock, hit.facing, hit.spec.stun);
        if (is_player(hit.source)) ++world.stats.player_hits;
        else ++world.stats.enemy_hits;
    }
}

} // namespace pilot
