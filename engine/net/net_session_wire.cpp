#include "net_session_wire.hpp"

#include "net_wire.hpp"

namespace net {
namespace {

constexpr uint32_t SESSION_MAGIC = 0x59414c50u; // PLAY

const Token& key_for(const SessionKey& key, Role sender) {
    return sender == Role::Host ? key.host_key : key.guest_key;
}

} // namespace

bool random_token(Token& token) {
    return platform::net::secure_random(token) && token != Token{};
}

bool wrap_session(const SessionKey& key, std::span<const uint8_t> link, Datagram& out) {
    out.size = 0;
    if (key.local_role != Role::Host && key.local_role != Role::Guest) return false;
    const Token& token = key_for(key, key.local_role);
    if (key.session == Token{} || token == Token{} || link.size() < HEADER_BYTES ||
        link.size() > platform::net::MAX_DATAGRAM - SESSION_BYTES) return false;
    Writer w(out.bytes, sizeof(out.bytes));
    w.u32(SESSION_MAGIC);
    w.u16(SESSION_VERSION);
    w.u8(static_cast<uint8_t>(key.local_role));
    w.u16(static_cast<uint16_t>(link.size()));
    w.bytes(key.session.data(), key.session.size());
    w.bytes(token.data(), token.size());
    w.bytes(link.data(), link.size());
    if (!w.ok()) return false;
    out.size = w.size();
    return true;
}

std::span<const uint8_t> unwrap_session(const SessionKey& key, const platform::net::Endpoint& from,
                                        std::span<const uint8_t> bytes) {
    if (key.local_role != Role::Host && key.local_role != Role::Guest) return {};
    if (platform::net::normalized_endpoint(from) != key.peer || key.session == Token{} ||
        bytes.size() < SESSION_BYTES + HEADER_BYTES || bytes.size() > platform::net::MAX_DATAGRAM) return {};
    const Role sender = key.local_role == Role::Host ? Role::Guest : Role::Host;
    Reader r(bytes.data(), bytes.size());
    uint32_t magic = 0;
    uint16_t version = 0;
    uint8_t role = 0;
    uint16_t length = 0;
    Token session{}, token{};
    if (!r.u32(&magic) || magic != SESSION_MAGIC ||
        !r.u16(&version) || version != SESSION_VERSION ||
        !r.u8(&role) || role != static_cast<uint8_t>(sender) ||
        !r.u16(&length) || length != bytes.size() - SESSION_BYTES ||
        !r.bytes(session.data(), session.size()) || session != key.session ||
        !r.bytes(token.data(), token.size()) || token == Token{} || token != key_for(key, sender)) return {};
    return bytes.subspan(SESSION_BYTES);
}

} // namespace net
