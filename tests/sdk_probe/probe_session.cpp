#include "probe_session.hpp"

#include <chrono>
#include <cstdio>
#include <thread>

#include "sim_tick.hpp"

namespace probe {
namespace {

using framework::tune::ReloadResult;

constexpr uint16_t KEY_RIGHT = 'D';
constexpr uint16_t KEY_LEFT = 'A';
constexpr uint16_t KEY_SWING = 'J';

input::Source key(uint16_t code) { return {input::SourceKind::Key, code, 1}; }

void rejected(uint64_t tick, const Tuning& kept, const std::string& where, const std::string& why) {
    std::printf("probe tune rejected tick=%llu kick_raw=%d width_raw=%d %s: %s\n",
                static_cast<unsigned long long>(tick), kept.kick.raw, kept.width.raw, where.c_str(), why.c_str());
    std::fflush(stdout);
}

} // namespace

bool Session::open(const std::string& bundle, const std::string& tuning_dir, std::string& error) {
    if (!data_.open(bundle, error)) return false;
    tuning_ = data_.tuning();
    if (!start(world_, tuning_, data_.clips())) {
        error = "the bundle has no probe clips";
        return false;
    }
    input::ActionLayout layout;
    layout.bind_axis(Across, key(KEY_RIGHT), key(KEY_LEFT), fix32{});
    layout.bind(Swing, key(KEY_SWING));
    if (!map_.set_layout(0, layout) || !lobby_.assign(0, {.use_kbd_mouse = true})) {
        error = "the keyboard has no player";
        return false;
    }
    live_ = !tuning_dir.empty();
    if (!live_) return true;
    std::printf("probe baked kick_raw=%d width_raw=%d\n", tuning_.kick.raw, tuning_.width.raw);
    framework::tune::Error issue;
    watching_ = reload_.start(tuning_dir, tuning_sources(), issue);
    if (!watching_) rejected(0, tuning_, issue.path, issue.message);
    return true;
}

void Session::retune() {
    if (!watching_) return;
    framework::tune::Error issue;
    const ReloadResult result = reload_.poll_at_tick(candidate_, issue);
    if (result == ReloadResult::Unchanged) return;
    if (result == ReloadResult::Rejected) {
        rejected(world_.tick, tuning_, issue.path + ":" + std::to_string(issue.line), issue.message);
        return;
    }
    std::string error;
    if (!decode(candidate_, tuning_, error)) {
        rejected(world_.tick, tuning_, "values", error);
        return;
    }
    std::printf("probe tune applied tick=%llu kick_raw=%d width_raw=%d\n",
                static_cast<unsigned long long>(world_.tick), tuning_.kick.raw, tuning_.width.raw);
    std::fflush(stdout);
}

void Session::press_keys() {
    const auto post = [this](uint16_t code, bool down) {
        const input::RawKind kind = down ? input::RawKind::KeyDown : input::RawKind::KeyUp;
        engine_.post({kind, input::DeviceKind::Keyboard, 0, code, 0, world_.tick});
    };
    const uint64_t phase = world_.tick % 120;
    if (phase == 5 || phase == 25) post(KEY_RIGHT, phase == 5);
    if (phase == 60 || phase == 90) post(KEY_LEFT, phase == 60);
    if (phase == 40 || phase == 42) post(KEY_SWING, phase == 40);
}

int Session::run(uint64_t frames) {
    const auto begin = std::chrono::steady_clock::now();
    while (world_.tick < frames) {
        retune();
        press_keys();
        step(world_, tuning_, data_.clips(), engine_.begin_tick(static_cast<uint32_t>(world_.tick)));
        if (live_)
            std::this_thread::sleep_until(begin +
                                          std::chrono::nanoseconds(world_.tick * 1000000000ULL / sim::TICK_HZ));
    }
    std::printf("probe ticks=%llu steps=%u hits=%u bounces=%u last_kick_raw=%d\n",
                static_cast<unsigned long long>(world_.tick), world_.steps, world_.hits, world_.bounces,
                world_.last_kick.raw);
    std::printf("probe state hash = 0x%016llx\n", static_cast<unsigned long long>(state_hash(world_)));
    return 0;
}

} // namespace probe
