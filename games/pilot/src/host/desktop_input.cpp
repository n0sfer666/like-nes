#include "desktop_input.hpp"

#include <GLFW/glfw3.h>

#include <cstdio>

#include "codes.hpp"
#include "source.hpp"
#include "world.hpp"

namespace pilot {
namespace {

input::Source key(int code) { return {input::SourceKind::Key, static_cast<uint16_t>(code), 1}; }
input::Source pad_button(int code) {
    return {input::SourceKind::PadButton, static_cast<uint16_t>(code), 1};
}
input::Source pad_axis(int code) {
    return {input::SourceKind::PadAxis, static_cast<uint16_t>(code), 1};
}

} // namespace

DesktopInput::DesktopInput() : engine_(map_), lobby_(map_, 2) {}

bool DesktopInput::configure_actions(fix32 deadzone) {
    using namespace input;
    ActionLayout keyboard;
    keyboard.bind_axis(Across, key(GLFW_KEY_D), key(GLFW_KEY_A), fix32{});
    keyboard.bind_axis(Depth, key(GLFW_KEY_S), key(GLFW_KEY_W), fix32{});
    keyboard.bind(Jump, key(GLFW_KEY_SPACE));
    keyboard.bind(Strike, key(GLFW_KEY_J));
    keyboard.bind(Grapple, key(GLFW_KEY_K));
    keyboard.bind(Restart, key(GLFW_KEY_F5));
    keyboard.bind(Overlay, key(GLFW_KEY_F3));

    if (!map_.set_layout(0, keyboard, &shared_) || !configure_gamepad(deadzone) ||
        !lobby_.assign(0, {.use_kbd_mouse = true}, &shared_)) {
        std::fprintf(stderr, "[pilot] input layout or keyboard assignment failed\n");
        return false;
    }
    deadzone_ = deadzone;
    return true;
}

bool DesktopInput::configure_gamepad(fix32 deadzone) {
    using namespace input;
    namespace c = input::code;
    ActionLayout gamepad;
    gamepad.bind_axis(Across, pad_axis(c::LX), {}, deadzone);
    gamepad.bind_axis(Depth, pad_axis(c::LY), {}, deadzone);
    gamepad.bind(Jump, pad_button(c::PadA));
    gamepad.bind(Strike, pad_button(c::PadX));
    gamepad.bind(Grapple, pad_button(c::PadB));
    return map_.set_layout(1, gamepad, &shared_);
}

bool DesktopInput::init(GLFWwindow* window, fix32 deadzone) {
    if (!configure_actions(deadzone)) return false;
    input::install_glfw_input(window, engine_);
    pad_.reset(input::make_gamepad_source());
    if (!pad_ || !pad_->init()) {
        std::fprintf(stderr, "[pilot] native gamepad backend unavailable; keyboard remains active\n");
        pad_.reset();
    } else {
        std::printf("[pilot] gamepad backend: %s\n", pad_->backend_name());
    }
    return true;
}

void DesktopInput::poll_devices() {
    if (pad_) pad_->poll(engine_);
}

void DesktopInput::join_on_start() {
    const input::DeviceState& devices = engine_.device();
    lobby_.update(devices);
    for (int slot = 0; slot < input::MAX_DEVICES; ++slot) {
        const bool down = devices.pad_connected[slot] && devices.pad_down(slot, input::code::Start);
        const bool pressed = down && !was_start_[slot];
        was_start_[slot] = down;
        if (!pressed || lobby_.state(1) == framework::input::SeatState::Present) continue;
        if (lobby_.assign(1, {.pad_slot = slot}, &shared_)) {
            std::printf("[pilot] player 2 joined with gamepad slot %d\n", slot);
            break;
        }
    }
}

FrameInputs DesktopInput::sample(uint32_t tick, bool& show_boxes, fix32 deadzone) {
    if (!(deadzone == deadzone_)) {
        if (configure_gamepad(deadzone)) deadzone_ = deadzone;
        else std::fprintf(stderr, "[pilot] could not apply tuned gamepad deadzone\n");
    }
    engine_.drain();
    join_on_start();
    const input::InputFrame p1 = engine_.resolve(tick, 0);
    const input::InputFrame p2 = engine_.resolve(tick, 1);
    if (p1.action_pressed(Overlay)) show_boxes = !show_boxes;

    FrameInputs frames{};
    frames[0] = {true, p1};
    constexpr uint64_t overlay = uint64_t{1} << Overlay;
    frames[0].frame.held &= ~overlay;
    frames[0].frame.pressed &= ~overlay;
    frames[0].frame.released &= ~overlay;
    frames[1] = {lobby_.state(1) == framework::input::SeatState::Present, p2};
    return frames;
}

} // namespace pilot
