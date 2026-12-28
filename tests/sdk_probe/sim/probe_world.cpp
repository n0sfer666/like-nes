#include "probe_world.hpp"

#include <string_view>

#include "hash.hpp"

namespace probe {
namespace {

using namespace framework::graphics;

constexpr uint64_t SEED = 0x5eed;
constexpr uint32_t MAX_EVENTS = 4;

struct Events {
    std::array<AnimEvent, MAX_EVENTS> id{};
    uint32_t count = 0;
};

Events play(World& world, const ClipTable& clips, const char* name) {
    Events events;
    world.clip = clips.find(name);
    events.count = anim_play(world.player, world.clip.clip, events.id.data(), MAX_EVENTS);
    return events;
}

void kick(World& world, fix32 speed) {
    Body& body = world.bodies[framework::core::below(world.rng, BODY_COUNT)];
    body.speed.y = body.speed.y - speed;
    world.last_kick = speed;
    ++world.steps;
}

void hit(World& world, fix32 speed) {
    ClipBoxView hand;
    if (!find_box(world.clip, anim_frame(world.player), "hand", hand)) return;
    const Body& own = world.bodies[0];
    const fix32 left = own.at.x + fix32::from_int(hand.rect.x);
    const fix32 right = left + fix32::from_int(hand.rect.w * BODY_COUNT);
    for (std::size_t i = 1; i < world.bodies.size(); ++i) {
        Body& other = world.bodies[i];
        if (other.at.x < left || right < other.at.x) continue;
        other.speed.x = other.speed.x + speed;
        ++world.hits;
    }
}

void bounce(World& world, fix32& at, fix32& speed, fix32 limit, fix32 kept) {
    if (!(at < fix32{}) && !(limit < at)) return;
    at = at < fix32{} ? fix32{} : limit;
    speed = -(speed * kept);
    ++world.bounces;
}

} // namespace

bool start(World& world, const Tuning& tuning, const ClipTable& clips) {
    world = {};
    world.rng.state = SEED;
    for (int i = 0; i < BODY_COUNT; ++i) world.bodies[i].at = {tuning.spacing * fix32::from_int(i), {}};
    play(world, clips, "probe/walk");
    return world.clip.row != nullptr && clips.find("probe/swing").row != nullptr;
}

void step(World& world, const Tuning& tuning, const ClipTable& clips, const input::InputFrame& frame) {
    Events events;
    if (frame.action_pressed(Swing)) events = play(world, clips, "probe/swing");
    else if (anim_finished(world.player)) events = play(world, clips, "probe/walk");
    else events.count = anim_step(world.player, events.id.data(), MAX_EVENTS);

    for (uint32_t i = 0; i < events.count && i < MAX_EVENTS; ++i) {
        const std::string_view name = clip_event_name(world.clip, events.id[i]);
        if (name == "step") kick(world, tuning.kick);
        if (name == "hit") hit(world, tuning.kick);
    }
    world.bodies[0].speed.x = world.bodies[0].speed.x + frame.axes[Across] * tuning.push;
    for (Body& body : world.bodies) {
        body.speed.y = body.speed.y + tuning.gravity;
        body.at.x = body.at.x + body.speed.x;
        body.at.y = body.at.y + body.speed.y;
        bounce(world, body.at.x, body.speed.x, tuning.width, tuning.bounce);
        bounce(world, body.at.y, body.speed.y, tuning.height, tuning.bounce);
    }
    ++world.tick;
}

uint64_t state_hash(const World& world) {
    uint64_t hash = asset::fnv1a_u64(asset::FNV_OFFSET, world.tick);
    hash = asset::fnv1a_u64(hash, world.rng.state);
    const auto mix = [&hash](uint32_t value) { hash = asset::fnv1a_u32(hash, value); };
    for (const Body& body : world.bodies)
        for (const fix32 value : {body.at.x, body.at.y, body.speed.x, body.speed.y})
            mix(static_cast<uint32_t>(value.raw));
    for (const uint32_t value : {world.player.elapsed, uint32_t{anim_frame(world.player)}, world.steps, world.hits,
                                 world.bounces, static_cast<uint32_t>(world.last_kick.raw)})
        mix(value);
    return hash;
}

} // namespace probe
