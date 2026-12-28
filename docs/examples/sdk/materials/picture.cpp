#include "picture.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

using Color = std::array<uint8_t, 4>;
constexpr Color EMPTY = {0, 0, 0, 0};

Color pixel(const std::vector<uint8_t>& pixels, uint32_t cell, uint32_t x, uint32_t y) {
    const std::size_t at = std::size_t{4} * (std::size_t{y} * SIDE * CELLS + cell * SIDE + x);
    return {pixels[at], pixels[at + 1], pixels[at + 2], pixels[at + 3]};
}

bool close(const Color& a, const Color& b) {
    for (std::size_t i = 0; i < a.size(); ++i)
        if (std::abs(int{a[i]} - int{b[i]}) > 2) return false;
    return true;
}

Color half_light(const Color& color) {
    Color out = color;
    for (std::size_t i = 0; i < 3; ++i) {
        const double srgb = color[i] / 255.0;
        const double linear = 0.5 * (srgb <= 0.04045 ? srgb / 12.92 : std::pow((srgb + 0.055) / 1.055, 2.4));
        const double back = linear <= 0.0031308 ? linear * 12.92 : 1.055 * std::pow(linear, 1.0 / 2.4) - 0.055;
        out[i] = static_cast<uint8_t>(std::lround(back * 255.0));
    }
    return out;
}

bool report(const char* name, uint32_t wrong) {
    std::printf("sdk-materials: %s: %u wrong pixel(s)\n", name, wrong);
    return wrong == 0;
}

} // namespace

bool picture_matches(const std::vector<uint8_t>& pixels) {
    if (pixels.size() != std::size_t{4} * SIDE * SIDE * CELLS) return report("frame", SIDE * SIDE * CELLS);
    const Color dark = half_light(SPRITE);
    uint32_t plain = 0, scanlines = 0, melt = 0, library = 0, kept = 0;
    for (uint32_t y = 0; y < SIDE; ++y) {
        for (uint32_t x = 0; x < SIDE; ++x) {
            const Color melted = pixel(pixels, 2, x, y);
            const bool stays = close(melted, SPRITE);
            plain += close(pixel(pixels, 0, x, y), SPRITE) ? 0u : 1u;
            scanlines += close(pixel(pixels, 1, x, y), y % 4 < 2 ? SPRITE : dark) ? 0u : 1u;
            melt += stays || close(melted, EMPTY) ? 0u : 1u;
            library += close(pixel(pixels, 3, x, y), melted) ? 0u : 1u;
            kept += stays ? 1u : 0u;
        }
    }
    const uint32_t half = SIDE * SIDE / 2;
    const bool plain_ok = report("plain sprite", plain);
    const bool scanlines_ok = report("scanlines", scanlines);
    const bool melt_ok = report("melt", melt);
    const bool share_ok = report("half of the sprite is left", kept > half ? kept - half : half - kept);
    const bool library_ok = report("library dissolve", library);
    return plain_ok && scanlines_ok && melt_ok && share_ok && library_ok;
}
