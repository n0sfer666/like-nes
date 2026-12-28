#include "rotation_golden.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

#include "graphics_sprite.hpp"

namespace rotation_golden {
namespace {

using namespace framework::graphics;
using Color = std::array<uint8_t, 4>;

constexpr double EDGE = 1.0 / 32.0;
constexpr Color BACK = {CLEAR[0], CLEAR[1], CLEAR[2], CLEAR[3]};

struct Point {
    double x = 0, y = 0;
};

Point point(framework::Vec2 v) { return {v.x.to_double(), v.y.to_double()}; }

Color texel(uint32_t x, uint32_t y) {
    return {static_cast<uint8_t>(40 + x * 50), static_cast<uint8_t>(30 + y * 100),
            static_cast<uint8_t>((x + y) % 2 * 200), 255};
}

struct Frame {
    Point center, half, dir;
};

Frame frame_of(const Shape& s, Rule rule) {
    Frame f{point(s.center), point(s.half), point(s.dir)};
    if (rule == Rule::Opposite) f.dir.y = -f.dir.y;
    if (rule == Rule::Upright) f.dir = {1, 0};
    if (rule == Rule::Corner) {
        const Point corner{f.center.x - f.half.x, f.center.y - f.half.y};
        f.center = {corner.x + f.half.x * f.dir.x - f.half.y * f.dir.y,
                    corner.y + f.half.x * f.dir.y + f.half.y * f.dir.x};
    }
    return f;
}

Color color_at(const Shape& s, const Frame& f, double along, double across, Rule rule) {
    if (std::abs(along) >= f.half.x || std::abs(across) >= f.half.y) return BACK;
    if (!s.textured)
        return {static_cast<uint8_t>(s.rgba >> 24), static_cast<uint8_t>(s.rgba >> 16),
                static_cast<uint8_t>(s.rgba >> 8), 255};
    double u = (along + f.half.x) / (2 * f.half.x), v = (across + f.half.y) / (2 * f.half.y);
    if (rule != Rule::FlipBlind) {
        if ((s.flip & SPRITE_FLIP_V) != 0) v = 1 - v;
        if ((s.flip & SPRITE_FLIP_H) != 0) u = 1 - u;
        if ((s.flip & SPRITE_FLIP_D) != 0) std::swap(u, v);
    }
    return texel(std::min(static_cast<uint32_t>(u * TEX_W), TEX_W - 1),
                 std::min(static_cast<uint32_t>(v * TEX_H), TEX_H - 1));
}

} // namespace

std::vector<uint8_t> texels() {
    std::vector<uint8_t> out;
    for (uint32_t y = 0; y < TEX_H; ++y)
        for (uint32_t x = 0; x < TEX_W; ++x)
            for (const uint8_t c : texel(x, y)) out.push_back(c);
    return out;
}

Reference reference(std::span<const Shape> shapes, Rule rule) {
    Reference out;
    out.certain.assign(std::size_t{W} * H, 1);
    for (std::size_t i = 0; i < out.certain.size(); ++i)
        out.px.insert(out.px.end(), BACK.begin(), BACK.end());
    for (const Shape& s : shapes) {
        const Frame f = frame_of(s, rule);
        for (std::size_t i = 0; i < out.certain.size(); ++i) {
            const double x = static_cast<double>(i % W) + 0.5 - f.center.x;
            const double y = static_cast<double>(i / W) + 0.5 - f.center.y;
            const double along = x * f.dir.x + y * f.dir.y, across = y * f.dir.x - x * f.dir.y;
            const Color c = color_at(s, f, along, across, rule);
            for (const double da : {-EDGE, EDGE})
                for (const double db : {-EDGE, EDGE})
                    if (color_at(s, f, along + da, across + db, rule) != c) out.certain[i] = 0;
            if (c != BACK) std::copy(c.begin(), c.end(), out.px.begin() + static_cast<std::ptrdiff_t>(i * 4));
        }
    }
    return out;
}

} // namespace rotation_golden
