#include "action_map.hpp"
#include "net_session_wire.hpp"
#include "platform_args.hpp"

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    input::ActionMap map;
    net::Datagram packet;
    if (net::wrap_session({}, {}, packet)) return 1;
    return map.assign_player(0, {.use_kbd_mouse = true}) ? 0 : 1;
}
