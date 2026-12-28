#include "lobby.hpp"
#include "platform_args.hpp"

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    using namespace framework::input;
    ::input::ActionMap map;
    int assignments = 0;
    Lobby lobby(map, 2, [](void* context, const SeatEvent& event) {
        if (event.player == 1 && event.kind == SeatEventKind::Assigned)
            ++*static_cast<int*>(context);
    }, &assignments);
    if (!lobby.assign(1, {.pad_slot = 0}) || assignments != 1) return 1;
    lobby.update({});
    return lobby.state(1) == SeatState::Lost ? 0 : 1;
}
