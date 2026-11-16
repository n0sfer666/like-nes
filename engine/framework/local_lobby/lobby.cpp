#include "lobby.hpp"

#include <algorithm>

namespace framework::input {

Lobby::Lobby(::input::ActionMap& map, int seats, Observer observer, void* context)
    : map_(map), seats_(std::clamp(seats, 0, ::input::MAX_PLAYERS)), observer_(observer), context_(context) {}

bool Lobby::assign(int player, ::input::PlayerAssign devices, ::input::SharedInput* shared) {
    if (!in_range(player) || devices.pad_slot < -1 || devices.pad_slot >= ::input::MAX_DEVICES) return false;
    if (devices.pad_slot >= 0 && pad_taken(player, devices.pad_slot)) return false;
    return change(player, devices, SeatState::Present, SeatEventKind::Assigned, shared);
}

void Lobby::leave(int player) {
    if (state(player) == SeatState::Free) return;
    change(player, {}, SeatState::Free, SeatEventKind::Released);
}

void Lobby::update(const ::input::DeviceState& devices) {
    for (int player = 0; player < seats_; ++player) {
        if (state_[player] != SeatState::Present) continue;
        auto assignment = map_.assignment(player);
        const int slot = assignment.pad_slot;
        if (slot < 0 || (slot < ::input::MAX_DEVICES && devices.pad_connected[slot])) continue;
        assignment.pad_slot = -1;
        change(player, assignment, SeatState::Lost, SeatEventKind::DeviceLost);
    }
}

SeatState Lobby::state(int player) const {
    return in_range(player) ? state_[player] : SeatState::Free;
}

bool Lobby::in_range(int player) const {
    return player >= 0 && player < seats_;
}

bool Lobby::pad_taken(int player, int slot) const {
    for (int other = 0; other < seats_; ++other) {
        if (other != player && state_[other] != SeatState::Free && map_.assignment(other).pad_slot == slot) return true;
    }
    return false;
}

bool Lobby::change(int player, ::input::PlayerAssign devices, SeatState state, SeatEventKind kind,
                   ::input::SharedInput* shared) {
    const auto before = map_.assignment(player);
    if (!map_.assign_player(player, devices, shared)) return false;
    state_[player] = state;
    if (observer_) observer_(context_, {player, kind, before, devices});
    return true;
}

} // namespace framework::input
