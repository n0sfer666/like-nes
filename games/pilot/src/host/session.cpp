#include "pilot_session.hpp"

#include "sim_tick.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace pilot {
namespace {

void tuning_error(uint64_t tick, const std::string& path, uint32_t line, const std::string& error) {
    const auto at = line ? path + ":" + std::to_string(line) : path;
    std::printf("pilot tune rejected tick=%llu %s: %s\n", static_cast<unsigned long long>(tick),
                at.c_str(), error.c_str());
    std::fflush(stdout);
}

void rect(std::vector<DrawRect>& out, const framework::physics::Aabb& box, uint32_t rgba, bool outline = false) {
    const int x = box.min.x.to_int(), y = box.min.y.to_int();
    out.push_back({x, y, std::max(1, box.max.x.to_int() - x), std::max(1, box.max.y.to_int() - y), rgba, outline});
}

} // namespace

bool Session::open(const std::string& bundle, const std::string& tuning_directory, Scenario scenario, std::string& error) {
    mode_ = tuning_directory.empty() ? RunMode::Standard : RunMode::Tuning;
    if (!load_balance(bundle, balance_, error)) return false;
    world_.scenario = scenario;
    restart_wave(world_, balance_, false);
    tuning_directory_ = tuning_directory;
    if (mode_ == RunMode::Tuning) {
        std::printf("pilot mode=tuning network=%s replay=%s baked jump_vy_raw=%d\n",
                    network_allowed() ? "allowed" : "off", replay_recording_allowed() ? "allowed" : "off",
                    balance_.fighters.jump_vy.raw);
        std::fflush(stdout);
        framework::tune::Error issue;
        watching_ = reload_.start(tuning_directory, tuning_sources(), issue);
        if (!watching_) tuning_error(tick(), issue.path, issue.line, issue.message);
    }
    return true;
}

void Session::update_tuning() {
    if (mode_ != RunMode::Tuning) return;
    framework::tune::Error issue;
    if (!watching_) {
        if (tick() == 0 || tick() % sim::TICK_HZ != 0) return;
        watching_ = reload_.start(tuning_directory_, tuning_sources(), issue);
        if (!watching_) return;
    }
    switch (reload_.poll_at_tick(candidate_, issue)) {
    case framework::tune::ReloadResult::Unchanged:
        return;
    case framework::tune::ReloadResult::Rejected:
        tuning_error(tick(), issue.path, issue.line, issue.message);
        return;
    case framework::tune::ReloadResult::Applied:
        break;
    }

    Balance next;
    std::string error;
    if (!decode_balance(candidate_, next, error)) {
        tuning_error(tick(), tuning_directory_, 0, error);
        return;
    }
    balance_ = next;
    std::printf("pilot tune applied tick=%llu jump_vy_raw=%d\n", static_cast<unsigned long long>(tick()),
                balance_.fighters.jump_vy.raw);
    std::fflush(stdout);
}

void Session::begin_tick() { update_tuning(); }

void Session::advance(const FrameInputs& inputs) {
    step(world_, balance_, inputs);
}

void Session::draw(bool boxes, std::vector<DrawRect>& out) const {
    out = {
        {0, 0, ZONE_W, ZONE_H, 0x303238ff}, {0, 111, 125, 130, 0x44464aff},
        {139, 163, 192, 75, 0x3d4145ff}, {476, 130, 164, 110, 0x484b50ff},
        {0, ROAD_FAR, ZONE_W, ROAD_NEAR - ROAD_FAR, 0x626268ff},
        {0, ROAD_NEAR, ZONE_W, ZONE_H - ROAD_NEAR, 0x46494bff},
    };
    std::array<int, ACTOR_COUNT> order{0, 1, 2, 3};
    std::stable_sort(order.begin(), order.end(), [&](int left, int right) {
        return world_.actors[left].floor.y < world_.actors[right].floor.y;
    });
    for (int i : order) {
        const auto& a = world_.actors[i];
        if (!a.active) continue;
        uint32_t color = i == 0 ? 0xd9dcceff : (is_player(i) ? 0x9ebcceff : 0x976c63ff);
        if (!can_fight(a)) color = 0x4c4c51ff;
        else if (a.held_by != NO_ACTOR) color = 0xceb37aff;
        else if (a.stun > 0) color = 0xe7a789ff;
        const int x = a.floor.x.to_int(), y = a.floor.y.to_int();
        out.push_back({x - 14, y - 2, 28, 4, 0x35363aff});
        const auto body = hurt_box(a, balance_, i);
        rect(out, body, color);
        if (can_fight(a)) {
            out.push_back({x + (a.facing > 0 ? 4 : -7), body.min.y.to_int() + 9, 3, 4, 0x2b2d31ff});
            if (a.attack != Attack::None) {
                const auto attack = attack_spec(balance_, a.attack);
                const auto reach = hit_box(a, attack);
                const int hand_x = a.facing > 0 ? reach.max.x.to_int() - 9 : reach.min.x.to_int();
                out.push_back({hand_x, (reach.min.y.to_int() + reach.max.y.to_int()) / 2 - 4, 9, 8,
                               a.swung ? 0xebca86ff : 0x8e8c84ff});
            }
        }
        if (a.held != NO_ACTOR) {
            const int other = world_.actors[a.held].floor.x.to_int();
            out.push_back({std::min(x, other), y - 45, std::max(1, std::abs(x - other)), 3, 0xe0c38aff});
        }
        if (boxes && can_fight(a)) {
            rect(out, body, 0x85dc90ff, true);
            if (a.attack != Attack::None) rect(out, hit_box(a, attack_spec(balance_, a.attack)), 0xeb695eff, true);
            if (is_player(i) && a.height.raw == 0) rect(out, grab_box(a, balance_), 0x87a6dcff, true);
        }
    }
}

} // namespace pilot
