#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "hash.hpp"
#include "premultiply.hpp"

namespace {

int fails = 0;

void check(bool ok, const char* what) {
    if (ok) return;
    std::printf("[asset-premultiply] FAIL: %s\n", what);
    ++fails;
}

double linear(uint32_t srgb) {
    const double c = srgb / 255.0;
    return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

uint8_t scaled(uint32_t color, uint32_t alpha) {
    std::array<uint8_t, 4> px{static_cast<uint8_t>(color), 0, 0, static_cast<uint8_t>(alpha)};
    asset::premultiply_rgba8(px);
    return px[0];
}

void known_values() {
    std::vector<uint8_t> px{255, 0, 200, 128, 90, 90, 90, 33, 250, 251, 252, 253,
                            12,  34, 56, 255, 70, 80, 90, 0};
    const std::vector<uint8_t> want{188, 0,  147, 128, 30, 30, 30, 33, 249, 250, 251, 253,
                                    12,  34, 56,  255, 0,  0,  0,  0};
    const std::vector<uint8_t> faint{1, 2, 3, 255, 1, 2, 3, 254};
    check(asset::has_transparency(faint), "alpha one step below opaque is noticed");
    asset::premultiply_rgba8(px);
    check(px == want, "known texels are scaled in linear light, opaque ones keep their bytes");
    const std::vector<uint8_t> opaque{1, 2, 3, 255, 0, 0, 0, 255};
    check(!asset::has_transparency(opaque), "an opaque image has no transparency");
}

void every_pair() {
    uint64_t hash = asset::FNV_OFFSET;
    bool nearest = true;
    for (uint32_t alpha = 0; alpha < 256; ++alpha)
        for (uint32_t color = 0; color < 256; ++color) {
            const uint8_t got = scaled(color, alpha);
            hash = asset::fnv1a(&got, 1, hash);
            const double want = linear(color) * alpha / 255.0;
            const double below = got > 0 ? (linear(got) + linear(got - 1u)) / 2 : 0.0;
            const double above = got < 255 ? (linear(got) + linear(got + 1u)) / 2 : 1.0;
            nearest = nearest && want >= below - 1e-7 && want <= above + 1e-7;
        }
    check(nearest, "every color and alpha pair gives the nearest sRGB byte");
    std::printf("  table hash = 0x%016llx\n", static_cast<unsigned long long>(hash));
    check(hash == 0xc0cd2481ecbf8cedull, "the table is the same on every platform");
}

} // namespace

int main() {
    known_values();
    every_pair();
    std::printf("asset-premultiply: %s\n", fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
