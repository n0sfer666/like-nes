#pragma once
#include <string>
#include <vector>

#include "world.hpp"

namespace pilot {

enum class RunMode { Standard, Tuning };

struct DrawRect {
    int32_t x, y, w, h;
    uint32_t rgba;
    bool outline = false;
};

class Session {
public:
    bool open(const std::string& bundle, const std::string& tuning_directory, Scenario scenario, std::string& error);
    void begin_tick();
    void advance(const FrameInputs& inputs);
    void draw(bool boxes, std::vector<DrawRect>& out) const;

    const World& world() const { return world_; }
    uint64_t tick() const { return world_.tick; }
    fix32 deadzone() const { return balance_.controls.pad_deadzone; }
    uint32_t view_limit_w() const { return static_cast<uint32_t>(balance_.camera.view_limit_w.to_int()); }
    uint32_t view_limit_h() const { return static_cast<uint32_t>(balance_.camera.view_limit_h.to_int()); }
    RunMode mode() const { return mode_; }
    bool network_allowed() const { return mode_ == RunMode::Standard; }
    bool replay_recording_allowed() const { return mode_ == RunMode::Standard; }
    uint64_t hash() const { return state_hash(world_, balance_); }

private:
    void update_tuning();

    Balance balance_{};
    World world_{};
    RunMode mode_ = RunMode::Standard;
    bool watching_ = false;
    std::string tuning_directory_;
    framework::tune::Reload reload_;
    std::vector<framework::tune::Settings> candidate_;
};

} // namespace pilot
