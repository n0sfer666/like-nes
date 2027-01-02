#include "recipe_fields.hpp"

#include <algorithm>

#include "text_fields.hpp"

namespace framework::graphics {
namespace {

int hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

} // namespace

bool refuse(std::string& why, const std::string& message) {
    why = message;
    return false;
}

bool named(const std::string& what, const std::string& name, std::string& why) {
    if (core::ascii_identifier(name)) return true;
    return refuse(why, what + " name '" + name + "' must be letters, digits, '_', '-' or '.'");
}

bool colour(const std::string& text, uint32_t& out, std::string& why) {
    const bool known = (text.size() == 6 || text.size() == 8) && std::ranges::all_of(text, [](char c) { return hex(c) >= 0; });
    if (!known) return refuse(why, "colour '" + text + "' is not rrggbb or rrggbbaa");
    out = 0;
    for (const char c : text) out = out << 4 | static_cast<uint32_t>(hex(c));
    if (text.size() == 6) out = out << 8 | 0xffu;
    return true;
}

bool numbers(const std::string& text, std::span<float> out) {
    std::size_t from = 0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        const std::size_t comma = text.find(',', from);
        if ((comma == std::string::npos) != (i + 1 == out.size())) return false;
        fix32 value;
        if (!core::parse_fix(core::trim(text.substr(from, comma - from)), value)) return false;
        out[i] = static_cast<float>(value.raw) / 65536.0f;
        from = comma + 1;
    }
    return true;
}

} // namespace framework::graphics
