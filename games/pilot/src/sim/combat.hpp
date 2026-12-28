#pragma once
#include "world.hpp"

namespace pilot {

void clear_attack(Actor& actor);
void release_grip(World& world, int holder);
void interrupt(World& world, int index);
bool can_hit(const Actor& attacker, const Actor& victim, int victim_index, const AttackSpec& attack, const Balance& b);
void grapple(World& world, const Balance& b, int player);
void strike(World& world, const Balance& b, int player, bool pressed);
void resolve_attacks(World& world, const Balance& b);

} // namespace pilot
