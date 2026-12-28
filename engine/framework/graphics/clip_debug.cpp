#include "clip_debug.hpp"

namespace framework::graphics {
namespace {

fix32 whole(int32_t v) { return fix32::from_int(v); }

Vec2 half_of(const ScreenRect& r) { return {whole(r.w) / whole(2), whole(r.h) / whole(2)}; }

Vec2 center_of(const ScreenRect& r) {
    const Vec2 h = half_of(r);
    return {whole(r.x) + h.x, whole(r.y) + h.y};
}

void outline(DebugDraw& dd, const ScreenRect& r, uint32_t rgba) {
    dd.frame(center_of(r), half_of(r), whole(1), rgba);
}

void fill(DebugDraw& dd, const ScreenRect& r, uint32_t rgba) { dd.fill(center_of(r), half_of(r), rgba); }

void pivot_cross(DebugDraw& dd, const CelPlace& at) {
    fill(dd, {at.x - 2, at.y, 5, 1}, PIVOT_DEBUG_RGBA);
    fill(dd, {at.x, at.y - 2, 1, 2}, PIVOT_DEBUG_RGBA);
    fill(dd, {at.x, at.y + 1, 1, 2}, PIVOT_DEBUG_RGBA);
}

ScreenRect placed_rect(int32_t x, int32_t y, int32_t w, int32_t h, const CelPlace& at) {
    int32_t rx = x;
    int32_t ry = y;
    int32_t rw = w;
    int32_t rh = h;
    switch (at.rotation) {
    case CelPlace::Rotation::Clockwise:
        rx = -(y + h); ry = x; rw = h; rh = w; break;
    case CelPlace::Rotation::Half:
        rx = -(x + w); ry = -(y + h); break;
    case CelPlace::Rotation::CounterClockwise:
        rx = y; ry = -(x + w); rw = h; rh = w; break;
    case CelPlace::Rotation::None: break;
    }
    if (at.flip_h) rx = -(rx + rw);
    return {at.x + rx * at.zoom, at.y + ry * at.zoom, rw * at.zoom, rh * at.zoom};
}

} // namespace

ScreenRect cel_screen_rect(const ClipCel& cel, const CelPlace& at) {
    return placed_rect(-int32_t{cel.anchor_x}, -int32_t{cel.anchor_y}, cel.w, cel.h, at);
}

ScreenRect box_screen_rect(const Rect16& box, const CelPlace& at) {
    return placed_rect(box.x, box.y, box.w, box.h, at);
}

void draw_cel_debug(DebugDraw& dd, const ClipView& view, uint16_t frame, const CelPlace& at,
                    std::span<const BoxDebugColor> palette) {
    const ClipCel* cel = frame_cel(view, frame);
    if (cel == nullptr) return;
    outline(dd, cel_screen_rect(*cel, at), CEL_DEBUG_RGBA);
    for (const ClipBoxView b : frame_boxes(view, frame)) {
        uint32_t rgba = BOX_DEBUG_RGBA;
        for (const BoxDebugColor& color : palette)
            if (color.name == b.name) { rgba = color.rgba; break; }
        outline(dd, box_screen_rect(b.rect, at), rgba);
    }
    pivot_cross(dd, at);
}

} // namespace framework::graphics
