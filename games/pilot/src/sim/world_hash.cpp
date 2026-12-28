#include "world.hpp"

#include "hash.hpp"
#include "tuning_schema.hpp"

namespace pilot {
namespace {

template <typename T, std::size_t N>
uint64_t settings_hash(uint64_t hash, const T& values, const Field<T> (&fields)[N]) {
    for (const auto& field : fields)
        hash = asset::fnv1a_u32(hash, static_cast<uint32_t>((values.*field.member).raw));
    return hash;
}

} // namespace

uint64_t state_hash(const World& world, const Balance& b) {
    uint64_t hash = asset::fnv1a_u64(asset::FNV_OFFSET, world.tick);
    hash = settings_hash(hash, b.fighters, FIGHTER_FIELDS);
    hash = settings_hash(hash, b.enemies, ENEMY_FIELDS);
    hash = settings_hash(hash, b.wave, WAVE_FIELDS);
    const auto mix = [&](uint32_t v) { hash = asset::fnv1a_u32(hash, v); };
    mix(static_cast<uint32_t>(b.controls.buffer_ticks.raw));
    mix(world.sequence);
    mix(static_cast<uint32_t>(world.scenario));
    for (const auto& a : world.actors) {
        const uint32_t fields[] = {
            a.active, a.present, a.seq, static_cast<uint32_t>(a.floor.x.raw),
            static_cast<uint32_t>(a.floor.y.raw), static_cast<uint32_t>(a.height.raw),
            static_cast<uint32_t>(a.vy.raw), static_cast<uint32_t>(a.health), static_cast<uint32_t>(a.facing),
            static_cast<uint32_t>(a.attack), static_cast<uint32_t>(a.age), static_cast<uint32_t>(a.stun),
            a.swung, static_cast<uint32_t>(a.held), static_cast<uint32_t>(a.held_by),
            static_cast<uint32_t>(a.grip), a.buffer.action, a.buffer.ticks,
        };
        for (uint32_t field : fields) mix(field);
    }
    for (auto n : world.stats.chain) mix(n);
    mix(world.stats.player_hits);
    mix(world.stats.enemy_hits);
    mix(world.stats.grabs);
    mix(world.stats.throws);
    mix(world.stats.jumps);
    mix(static_cast<uint32_t>(world.stats.jump_peak.raw));
    mix(world.stats.restarts);
    return hash;
}

} // namespace pilot
