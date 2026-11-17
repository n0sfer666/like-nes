#include "headless.hpp"

#include <chrono>
#include <cstdio>
#include <thread>

#include "sim_tick.hpp"

namespace pilot {
namespace {

void press(input::InputFrame& in, Action action) { in.pressed |= uint64_t{1} << action; }

fix32 toward(fix32 a, fix32 b, int tolerance) {
    const auto d = b - a;
    if (fix32::from_int(tolerance) < d) return fix32::from_int(1);
    if (d < fix32::from_int(-tolerance)) return fix32::from_int(-1);
    return {};
}

FrameInputs bot(const World& world) {
    FrameInputs inputs{};
    constexpr uint64_t WAVE_TICKS = 240;
    const uint64_t phase = world.tick % WAVE_TICKS;
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& p = inputs[i];
        p.present = i == 0 || (world.tick / WAVE_TICKS) % 2 == 1;
        if (!p.present) continue;
        auto& frame = p.frame;
        frame.tick = static_cast<uint32_t>(world.tick);
        const auto& a = world.actors[i];
        const Actor* opponent = &world.actors[2];
        if (!can_fight(*opponent) && can_fight(world.actors[3])) opponent = &world.actors[3];
        if (can_fight(*opponent)) {
            frame.axes[Across] = toward(a.floor.x, opponent->floor.x, 33);
            frame.axes[Depth] = toward(a.floor.y, opponent->floor.y, 2);
        }
        if (i == 0 && phase == 0 && world.tick != 0) press(frame, Restart);
        if (i == 0 && phase == 20) press(frame, Jump);
        if (phase >= 50 && (phase + static_cast<uint64_t>(i) * 2) % 9 == 0) press(frame, Strike);
        if (i == 0 && (phase == 126 || phase == 144 ||
                       (world.scenario == Scenario::Grab && (phase == 1 || phase == 10))))
            press(frame, Grapple);
    }
    return inputs;
}

} // namespace

int run_headless(Session& game, uint64_t frames) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    for (uint64_t tick = 0; tick < frames; ++tick) {
        game.begin_tick();
        game.advance(bot(game.world()));
        if (game.mode() == RunMode::Tuning) {
            const auto elapsed = std::chrono::nanoseconds((tick + 1) * 1000000000ULL / sim::TICK_HZ);
            std::this_thread::sleep_until(start + elapsed);
        }
    }
    const auto& stats = game.world().stats;
    std::printf("pilot ticks=%llu chain=%u,%u,%u hits=%u enemy_hits=%u grabs=%u throws=%u jumps=%u jump_peak_raw=%d restarts=%u\n",
                static_cast<unsigned long long>(game.tick()), stats.chain[0], stats.chain[1], stats.chain[2],
                stats.player_hits, stats.enemy_hits, stats.grabs, stats.throws, stats.jumps, stats.jump_peak.raw, stats.restarts);
    std::printf("pilot fight hash = 0x%016llx\n", static_cast<unsigned long long>(game.hash()));
    return 0;
}

} // namespace pilot
