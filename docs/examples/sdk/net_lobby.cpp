#include "net_lobby.hpp"
#include "platform_args.hpp"

int main(int argc, char** argv) {
    platform::Args args(argc, argv);
    net::Lobby lobby{net::LobbyConfig{}};
    lobby.listen();
    return lobby.phase() == net::LobbyPhase::Waiting && !lobby.poll(0) ? 0 : 1;
}
