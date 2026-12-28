#pragma once

#include "net_session_wire.hpp"

namespace net {

using MatchData = std::array<uint8_t, 32>;

constexpr uint16_t MATCH_VERSION = 1;
enum class Refusal : uint8_t {
    None = 0, Version = 1, Data = 2, Settings = 6, Timeout = 7, Random = 8
};
enum class LobbyKind : uint8_t { Hello = 1, Challenge, Echo, Offer, Ready, Start, Started, Reject };

constexpr uint8_t RTT_ROUNDS = 3;
constexpr size_t LOBBY_BYTES = 8 + 5 * Token{}.size() + MatchData{}.size() + 8 + 3;

// Fields unused by a message are zero. All lobby replies fit in one request.
struct LobbyFrame {
    uint16_t version = MATCH_VERSION;
    LobbyKind kind = LobbyKind::Hello;
    uint8_t round = 0;
    Token attempt{};
    Token proof{};
    Token session{};
    Token host_key{};
    Token guest_key{};
    MatchData data{};
    uint64_t match_hash = 0;
    uint8_t probe = 0;
    uint8_t delay = 0;
    Refusal refusal = Refusal::None;
    bool operator==(const LobbyFrame&) const = default;
};

bool encode_lobby(const LobbyFrame& frame, Datagram& out);
bool decode_lobby(std::span<const uint8_t> bytes, LobbyFrame& out);
uint64_t match_hash(const MatchData& data, uint8_t delay);

} // namespace net
