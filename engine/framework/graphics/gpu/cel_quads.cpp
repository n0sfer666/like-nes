#include "cel_quads.hpp"

#include "graphics_sprite.hpp"

namespace framework::graphics {
namespace {

float px(fix32 v) { return static_cast<float>(v.raw) / static_cast<float>(fix32::ONE); }

uint8_t compose(uint8_t outer, uint8_t inner) {
    if ((inner & SPRITE_FLIP_D) != 0) {
        const uint8_t h = outer & SPRITE_FLIP_H;
        const uint8_t v = outer & SPRITE_FLIP_V;
        outer = static_cast<uint8_t>((outer & SPRITE_FLIP_D) | (h == 0 ? 0 : SPRITE_FLIP_V) |
                                     (v == 0 ? 0 : SPRITE_FLIP_H));
    }
    return static_cast<uint8_t>(outer ^ inner);
}

uint8_t rotation_flip(CelPlace::Rotation rotation) {
    switch (rotation) {
    case CelPlace::Rotation::Clockwise: return SPRITE_FLIP_D | SPRITE_FLIP_H;
    case CelPlace::Rotation::Half: return SPRITE_FLIP_H | SPRITE_FLIP_V;
    case CelPlace::Rotation::CounterClockwise: return SPRITE_FLIP_D | SPRITE_FLIP_V;
    case CelPlace::Rotation::None: return 0;
    }
    return 0;
}

} // namespace

bool cel_quad(const ClipCel& cel, const CelPlace& at, TextureSize sheet, render::Quad& out) {
    out = render::Quad{};
    if (at.zoom < 1 || cel.w == 0 || cel.h == 0 || (cel.flags & ~CLIP_CEL_FLAGS_ALL) != 0)
        return false;
    const bool packed_rotated = (cel.flags & CLIP_CEL_ROTATED) != 0;
    const uint16_t tex_w = packed_rotated ? cel.h : cel.w;
    const uint16_t tex_h = packed_rotated ? cel.w : cel.h;
    if (cel.x > sheet.w || tex_w > sheet.w - cel.x || cel.y > sheet.h || tex_h > sheet.h - cel.y) return false;
    const ScreenRect r = cel_screen_rect(cel, at);
    out.x = static_cast<float>(r.x);
    out.y = static_cast<float>(r.y);
    out.w = static_cast<float>(r.w);
    out.h = static_cast<float>(r.h);
    out.tx = static_cast<float>(cel.x);
    out.ty = static_cast<float>(cel.y);
    out.tw = static_cast<float>(tex_w);
    out.th = static_cast<float>(tex_h);
    uint8_t placement = rotation_flip(at.rotation);
    if (at.flip_h) placement = compose(placement, SPRITE_FLIP_H);
    // A clockwise-packed image is sampled with the inverse screen-to-source mapping D|V.
    const uint8_t packed = packed_rotated ? (SPRITE_FLIP_D | SPRITE_FLIP_V) : 0;
    out.flip = compose(packed, placement);
    return true;
}

DebugQuadStats debug_quads(std::span<const DebugQuad> in, std::span<render::Quad> out) {
    DebugQuadStats st;
    for (const DebugQuad& d : in) {
        if (st.quads == out.size()) {
            ++st.dropped;
            continue;
        }
        render::Quad& q = out[st.quads++];
        q = render::Quad{};
        if (d.dir.x.raw != fix32::ONE || d.dir.y.raw != 0) {
            ++st.rejected;
            continue;
        }
        q.x = px(d.center.x - d.half.x);
        q.y = px(d.center.y - d.half.y);
        q.w = px(d.half.x) * 2;
        q.h = px(d.half.y) * 2;
        q.tw = 1;
        q.th = 1;
        q.rgba = d.rgba;
    }
    return st;
}

} // namespace framework::graphics
