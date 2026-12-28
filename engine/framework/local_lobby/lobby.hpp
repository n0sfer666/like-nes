#pragma once

#include <array>
#include <cstdint>

#include "action_map.hpp"
#include "device_state.hpp"

namespace framework::input {

enum class SeatState : uint8_t { Free, Present, Lost };
enum class SeatEventKind : uint8_t { Assigned, Released, DeviceLost };

struct SeatEvent {
    int player;
    SeatEventKind kind;
    ::input::PlayerAssign before;
    ::input::PlayerAssign after;
};

class Lobby {
public:
    using Observer = void (*)(void* context, const SeatEvent& event);

    // Управляет назначениями ActionMap для первых seats игроков.
    Lobby(::input::ActionMap& map, int seats, Observer observer = nullptr, void* context = nullptr);

    // Явное назначение, в том числе после потери устройства. Отказ оставляет место и карту прежними.
    [[nodiscard]] bool assign(int player, ::input::PlayerAssign devices, ::input::SharedInput* shared = nullptr);
    void leave(int player);

    // Обнаруживает отключение назначенного пада и освобождает его номер, сохраняя место.
    // Назначение нового устройства выбирает потребитель.
    void update(const ::input::DeviceState& devices);

    int seats() const { return seats_; }
    SeatState state(int player) const;

private:
    bool in_range(int player) const;
    bool pad_taken(int player, int slot) const;
    bool change(int player, ::input::PlayerAssign devices, SeatState state, SeatEventKind kind,
                ::input::SharedInput* shared = nullptr);

    ::input::ActionMap& map_;
    int seats_;
    Observer observer_;
    void* context_;
    std::array<SeatState, ::input::MAX_PLAYERS> state_{};
};

} // namespace framework::input
