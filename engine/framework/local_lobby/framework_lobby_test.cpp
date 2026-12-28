#include "lobby.hpp"

#include <cstdio>
#include <vector>

#include "platform_args.hpp"

using framework::input::Lobby;
using framework::input::SeatEvent;
using framework::input::SeatEventKind;
using framework::input::SeatState;

namespace {

int failures = 0;

void check(bool ok, const char* message) {
    if (ok) return;
    std::printf("framework-local-lobby: FAIL %s\n", message);
    ++failures;
}

void observe(void* context, const SeatEvent& event) {
    static_cast<std::vector<SeatEvent>*>(context)->push_back(event);
}

void check_lobby() {
    input::ActionMap map;
    std::vector<SeatEvent> events;
    Lobby lobby(map, 2, observe, &events);
    input::DeviceState devices{};
    devices.pad_connected[0] = true;
    devices.pad_connected[1] = true;
    devices.pad_btns[0] = 1;
    devices.keys[0] = 1;
    devices.touch_btns = 1;

    lobby.update(devices);
    check(lobby.state(0) == SeatState::Free && events.empty(), "button presses do not assign a seat");
    check(!lobby.assign(-1, {}) && !lobby.assign(2, {}) && !lobby.assign(0, {.pad_slot = input::MAX_DEVICES}),
          "invalid player and slot are refused");
    check(lobby.assign(1, {.pad_slot = 0, .use_kbd_mouse = true}) &&
          lobby.state(1) == SeatState::Present && events.size() == 1 &&
          events.back().kind == SeatEventKind::Assigned && events.back().player == 1,
          "explicit assignment selects the requested seat and notifies");
    check(!lobby.assign(0, {.pad_slot = 0}) && events.size() == 1 && map.assignment(0).pad_slot == -1,
          "a pad already occupied by another seat is refused");

    devices.pad_connected[0] = false;
    lobby.update(devices);
    check(lobby.state(1) == SeatState::Lost && map.assignment(1).pad_slot == -1 &&
          map.assignment(1).use_kbd_mouse, "disconnection clears just the lost pad");
    check(events.size() == 2 && events.back().kind == SeatEventKind::DeviceLost &&
          events.back().before.pad_slot == 0 && events.back().after.pad_slot == -1,
          "notification identifies the lost assignment");
    devices.pad_btns[1] = 1;
    lobby.update(devices);
    check(lobby.state(1) == SeatState::Lost && events.size() == 2, "another pad does not restore the seat");

    check(lobby.assign(0, {.pad_slot = 1}) && lobby.state(1) == SeatState::Lost,
          "the caller can use a free pad for a different seat");
    check(lobby.assign(1, {.use_touch = true}) && lobby.state(1) == SeatState::Present &&
          events.size() == 4 && events.back().kind == SeatEventKind::Assigned,
          "the caller can restore a seat with a different device");
    lobby.leave(1);
    lobby.leave(1);
    check(lobby.state(1) == SeatState::Free && !map.assignment(1).use_touch &&
          events.size() == 5 && events.back().kind == SeatEventKind::Released,
          "leaving releases the assignment and notifies once");
}

} // namespace

int main(int argc, char** argv) {
    platform::Args utf8_argv(argc, argv);
    check_lobby();
    if (failures == 0) std::puts("framework-local-lobby: PASS");
    return failures == 0 ? 0 : 1;
}
