#pragma once
#include "net_link.hpp"

#include <array>
#include <span>

namespace net {

using Token = std::array<uint8_t, 16>;
bool random_token(Token& token);

constexpr uint16_t SESSION_VERSION = 1;
enum class Role : uint8_t { Host = 1, Guest = 2 };

struct SessionKey {
    platform::net::Endpoint peer;
    Token session{};
    Token host_key{};
    Token guest_key{};
    Role local_role = Role::Host;
};

constexpr size_t SESSION_BYTES = 9 + 2 * Token{}.size();
constexpr size_t SESSION_PAYLOAD = MAX_PAYLOAD - SESSION_BYTES;
bool wrap_session(const SessionKey& key, std::span<const uint8_t> link, Datagram& out);
std::span<const uint8_t> unwrap_session(const SessionKey& key, const platform::net::Endpoint& from,
                                        std::span<const uint8_t> bytes);

} // namespace net
