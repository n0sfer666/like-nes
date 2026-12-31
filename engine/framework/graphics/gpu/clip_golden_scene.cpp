#include <string>
#include <utility>

#include "cel_quads.hpp"
#include "clip_golden.hpp"
#include "graphics_sprite.hpp"
#include "sprite_flip.hpp"

namespace clip_golden {
namespace {

constexpr uint32_t CEL_W = 16;
constexpr uint32_t CEL_H = 24;
constexpr uint32_t CELS = 3;

Image sheet() {
    Image im;
    im.w = CEL_W * CELS;
    im.h = CEL_H;
    im.rgba.assign(std::size_t{4} * im.w * im.h, 0);
    for (uint32_t y = 0; y < im.h; ++y)
        for (uint32_t x = 0; x < im.w; ++x) {
            const uint32_t cx = x % CEL_W;
            if (cx + y < 4 || cx == 12) continue;
            uint8_t* p = im.rgba.data() + 4 * (std::size_t{y} * im.w + x);
            p[0] = static_cast<uint8_t>(cx * 15);
            p[1] = static_cast<uint8_t>(y * 10);
            p[2] = static_cast<uint8_t>(40 + 80 * (x / CEL_W));
            p[3] = 255;
        }
    return im;
}

ClipFrameSrc cel(uint16_t index, uint16_t duration, std::vector<ClipBoxSrc> boxes) {
    ClipFrameSrc f;
    f.x = static_cast<uint16_t>(index * CEL_W);
    f.w = CEL_W;
    f.h = CEL_H;
    f.anchor_x = 5;
    f.anchor_y = 22;
    f.duration = duration;
    f.boxes = std::move(boxes);
    return f;
}

} // namespace

bool build_scene(Scene& s) {
    s.src.name = "golden/punch";
    s.src.flags = CLIP_LOOP;
    s.src.texture_guid = 0xC1;
    s.src.frames = {
        cel(0, 3, {{"push", {-3, -12, 6, 12}}, {"body", {-4, -20, 9, 20}}}),
        cel(1, 2, {{"body", {-4, -18, 9, 18}}, {"strike", {3, -16, 10, 4}}}),
        cel(2, 3,
            {{"head", {-5, -22, 4, 6}}, {"tip", {2, -10, 8, 3}},
             {"body", {-4, -18, 9, 18}}, {"strike", {3, -16, 10, 4}}}),
    };
    std::string error;
    if (!bake_clips({&s.src, 1}, s.bytes, error) || !s.table.open(s.bytes.data(), s.bytes.size()))
        return false;
    s.clip = s.table.find("golden/punch");
    s.sheet = sheet();
    s.solid.w = 1;
    s.solid.h = 1;
    s.solid.rgba = {255, 255, 255, 255};
    return s.clip.row != nullptr;
}

bool test_cel_rotations() {
    const auto compose_reference = [](uint8_t outer, uint8_t inner) {
        constexpr uint32_t n = 7;
        constexpr Texel points[] = {{0, 0}, {0, n - 1}, {n - 1, 0}};
        for (uint8_t candidate = 0; candidate < 8; ++candidate) {
            bool match = true;
            for (const Texel point : points) {
                const Texel want = flip_source(outer, n, flip_source(inner, n, point));
                const Texel got = flip_source(candidate, n, point);
                if (got.x == want.x && got.y == want.y) continue;
                match = false;
                break;
            }
            if (match) return candidate;
        }
        return static_cast<uint8_t>(0xff);
    };
    constexpr uint8_t turns[] = {0, static_cast<uint8_t>(SPRITE_FLIP_D | SPRITE_FLIP_H),
                                 static_cast<uint8_t>(SPRITE_FLIP_H | SPRITE_FLIP_V),
                                 static_cast<uint8_t>(SPRITE_FLIP_D | SPRITE_FLIP_V)};
    ClipCel cel{0, 0, 3, 2, 1, 1, 0, 0, CLIP_CEL_ROTATED, 0};
    render::Quad q;
    for (uint32_t packed = 0; packed < 2; ++packed) {
        cel.flags = packed ? CLIP_CEL_ROTATED : 0;
        const uint8_t packed_flip = packed ? SPRITE_FLIP_D | SPRITE_FLIP_V : 0;
        const TextureSize sheet{packed ? 2u : 3u, packed ? 3u : 2u};
        for (uint32_t turn = 0; turn < 4; ++turn)
            for (uint32_t mirror = 0; mirror < 2; ++mirror) {
                CelPlace place{10, 20, 1, mirror != 0};
                place.rotation = static_cast<CelPlace::Rotation>(turn);
                const uint8_t placed = compose_reference(turns[turn], mirror ? SPRITE_FLIP_H : 0);
                const uint8_t expected = compose_reference(packed_flip, placed);
                if (!cel_quad(cel, place, sheet, q) || q.flip != expected) return false;
            }
    }
    return true;
}

} // namespace clip_golden
