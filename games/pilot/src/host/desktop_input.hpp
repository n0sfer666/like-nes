#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "world.hpp"

#include "action_map.hpp"
#include "input_engine.hpp"
#include "source.hpp"
#include "lobby.hpp"

struct GLFWwindow;

namespace pilot {

class DesktopInput {
public:
    DesktopInput();
    bool init(GLFWwindow* window, fix32 deadzone);
    void poll_devices();
    FrameInputs sample(uint32_t tick, bool& show_boxes, fix32 deadzone);

private:
    bool configure_actions(fix32 deadzone);
    bool configure_gamepad(fix32 deadzone);
    void join_on_start();

    input::ActionMap map_;
    input::InputEngine engine_;
    input::SharedInput shared_;
    framework::input::Lobby lobby_;
    std::unique_ptr<input::GamepadSource> pad_;
    std::array<bool, input::MAX_DEVICES> was_start_{};
    fix32 deadzone_{};
};

} // namespace pilot
