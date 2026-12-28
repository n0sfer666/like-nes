#include "clip_parts.hpp"

#include <limits>

#include "sim_tick.hpp"
#include "text_fields.hpp"

namespace framework::graphics::clip_import {

bool word_ok(std::string_view name) {
    return core::ascii_identifier(name);
}

bool tag_ok(std::string_view tag) {
    return !tag.empty() && tag.find('/') == std::string_view::npos && tag.find('\0') == std::string_view::npos;
}

bool ticks_of_ms(int64_t ms, uint16_t& out) {
    if (ms <= 0 || ms > 1000000) return false;
    const uint64_t ticks = sim::ticks_from_ms(static_cast<uint64_t>(ms));
    if (ticks > std::numeric_limits<uint16_t>::max()) return false;
    out = static_cast<uint16_t>(ticks);
    return true;
}

void place(Pixel pivot, Pixel trim, ClipFrameSrc& frame) {
    frame.anchor_x = static_cast<int16_t>(pivot.x - trim.x);
    frame.anchor_y = static_cast<int16_t>(pivot.y - trim.y);
}

void add_box(ClipFrameSrc& frame, std::string_view name, Pixel pivot, const Box& at) {
    const Rect16 r{static_cast<int16_t>(at.x - pivot.x), static_cast<int16_t>(at.y - pivot.y),
                   static_cast<int16_t>(at.w), static_cast<int16_t>(at.h)};
    frame.boxes.push_back(ClipBoxSrc{std::string(name), r});
}

} // namespace framework::graphics::clip_import
