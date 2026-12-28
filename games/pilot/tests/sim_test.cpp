#include <algorithm>
#include <cstdio>
#include <string>

#include "platform_fs.hpp"
#include "tuning_schema.hpp"
#include "world.hpp"

namespace {

using namespace pilot;
int failures = 0;

void check(bool ok, const char* message) {
    if (ok) return;
    std::fprintf(stderr, "pilot sim: FAIL: %s\n", message);
    ++failures;
}

FrameInputs solo() {
    FrameInputs inputs{};
    inputs[0].present = true;
    return inputs;
}

void action(FrameInputs& inputs, Action value, int player = 0) {
    inputs[player].frame.pressed = uint64_t{1} << value;
}

void idle(World& world, const Balance& b, int ticks, const FrameInputs& inputs = solo()) {
    for (int i = 0; i < ticks; ++i) step(world, b, inputs);
}

void jump(const Balance& b) {
    World world;
    restart_wave(world, b, false);
    auto inputs = solo();
    const auto depth = world.actors[0].floor.y;
    action(inputs, Jump);
    step(world, b, inputs);
    fix32 peak;
    int ticks = 1;
    while (world.actors[0].height.raw != 0 && ticks < 120) {
        peak = std::max(peak, world.actors[0].height);
        idle(world, b, 1);
        ++ticks;
    }
    check(peak == fix32::from_int(68) && ticks == 33, "default jump reaches 68 px and lands at tick 33");
    check(world.actors[0].floor.y == depth && world.stats.jumps == 1, "height is separate from road depth");
}

void combo(Balance b) {
    World world;
    b.wave.grab_enemy_depth = b.wave.player_depth;
    b.wave.grab_other_x = fix32::from_int(580);
    b.enemies.walk_x = b.enemies.walk_depth = {};
    b.enemies.attack_reach = fix32::from_int(1);
    world.scenario = Scenario::Grab;
    restart_wave(world, b, false);
    const auto pos = world.actors[2].floor;
    auto inputs = solo();
    action(inputs, Strike);
    step(world, b, inputs);
    idle(world, b, 3);
    step(world, b, inputs);   // second strike queued on the first contact tick
    check(world.actors[0].attack == Attack::First && world.stats.player_hits == 1 &&
              world.actors[2].floor.x == pos.x,
          "first contact deals damage without knockback and early press is buffered");
    idle(world, b, 3);
    check(world.actors[0].attack == Attack::Second, "buffer is consumed when the chain window opens");
    idle(world, b, 3);
    step(world, b, inputs);
    check(world.actors[2].floor.x == pos.x && world.stats.player_hits == 2, "second contact still has zero knockback");
    idle(world, b, 10);
    check(world.stats.chain == std::array<uint32_t, 3>{1, 1, 1} &&
              world.stats.player_hits == 3 && world.actors[2].floor.x == pos.x + b.fighters.final_knock,
          "third contact ends the chain with configured knockback");
}

void grab(Balance b) {
    World world;
    world.scenario = Scenario::Grab;
    b.wave.grab_other_x = b.wave.grab_enemy_x;
    b.wave.grab_other_depth = b.wave.grab_enemy_depth;
    b.enemies.walk_x = b.enemies.walk_depth = {};
    restart_wave(world, b, false);
    check(grab_target(world, b, 0) == 2, "equal horizontal distance chooses earlier enemy");
    auto& a = world.actors[2];
    auto& other = world.actors[3];
    a.floor.x = a.floor.x + fix32::from_int(1);
    check(grab_target(world, b, 0) == 3, "nearer eligible enemy wins");
    a.floor.x = other.floor.x;
    auto inputs = solo();
    action(inputs, Grapple);
    const int before = a.health, other_before = other.health;
    step(world, b, inputs);
    check(world.actors[0].held == 2 && a.held_by == 0 && other.held_by == NO_ACTOR &&
              world.stats.grabs == 1, "only one victim is held");
    step(world, b, inputs);
    check(world.actors[0].held == NO_ACTOR && a.held_by == NO_ACTOR &&
              a.health == before - b.fighters.throw_damage.to_int() && other.health == other_before &&
              world.stats.throws == 1, "throw affects only the held victim");
    action(inputs, Restart);
    step(world, b, inputs);
    check(a.health == b.enemies.health.to_int() && other.health == b.enemies.health.to_int() &&
              world.stats.restarts == 1 && world.tick == 3, "restart restores the selected wave");
}

void hotseat_and_ai(Balance b) {
    World world;
    b.enemies.walk_x = b.enemies.walk_depth = {};
    restart_wave(world, b, false);
    auto inputs = solo();
    inputs[0].frame.axes[Across] = fix32::from_int(1);
    inputs[1].present = true;
    inputs[1].frame.axes[Depth] = fix32::from_int(-1);
    step(world, b, inputs);
    auto& one = world.actors[0];
    auto& two = world.actors[1];
    check(one.floor.x == b.wave.player_x + b.fighters.walk_x && two.floor.x == b.wave.partner_x &&
              two.floor.y == b.wave.partner_depth - b.fighters.walk_depth, "hotseat uses independent axes");
    auto& enemy = world.actors[2];
    one.floor = {fix32::from_int(290), fix32::from_int(280)};
    two.floor = {fix32::from_int(310), fix32::from_int(280)};
    enemy.floor = {fix32::from_int(300), fix32::from_int(280)};
    check(nearest_player(world, 2) == 0, "AI tie follows spawn order");
    two.floor.x = fix32::from_int(305);
    check(nearest_player(world, 2) == 1, "AI chooses nearer player");
    inputs[1].present = false;
    step(world, b, inputs);
    check(!two.present && nearest_player(world, 2) == 0, "unplugged seat releases actions and is ignored by AI");
    const auto seq = two.seq;
    inputs[1].present = true;
    step(world, b, inputs);
    check(two.present && two.seq == seq, "reconnection keeps its actor");
}

} // namespace

int main() {
    pilot::Balance b;
    std::string error;
    if (!pilot::load_balance(platform::exe_dir() + "/pilot.bundle", b, error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    jump(b);
    combo(b);
    grab(b);
    hotseat_and_ai(b);
    std::printf("pilot sim: %s\n", failures ? "FAIL" : "PASS");
    return failures ? 1 : 0;
}
