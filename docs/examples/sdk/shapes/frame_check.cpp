#include "frame_check.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <span>

#include "scene.hpp"

namespace {

constexpr uint32_t EMPTY = 0x000000ff;

struct Patch {
    uint32_t left, top, right, bottom;
    uint32_t color;
};

struct Check {
    const char* name;
    std::span<const Patch> patches;
};

constexpr Patch CIRCLE[] = {{22, 22, 42, 42, SKY}, {30, 13, 34, 15, WHITE}, {0, 0, 14, 14, EMPTY}};
constexpr Patch DROPS[] = {{77, 26, 89, 38, ROSE}, {103, 26, 115, 38, ROSE}, {95, 31, 97, 33, ROSE}, {92, 8, 100, 16, EMPTY}};
constexpr Patch BADGE[] = {{137, 9, 151, 55, GOLD}, {169, 9, 183, 55, GOLD}, {153, 25, 167, 39, LEAF}, {128, 0, 135, 64, EMPTY}};
constexpr Patch WAVES[] = {{209, 15, 222, 18, SKY}, {227, 15, 238, 18, EMPTY}, {227, 47, 239, 50, SKY}, {210, 47, 222, 50, EMPTY}};
constexpr Patch LINE[] = {{223, 0, 225, 64, WHITE}};
constexpr Patch TRAIL[] = {{285, 15, 291, 17, LEAF}, {306, 46, 311, 52, LEAF},
                           {271, 46, 274, 52, EMPTY}, {300, 58, 316, 64, EMPTY}};
constexpr Patch RING[] = {{287, 31, 289, 33, GOLD}, {287, 51, 289, 53, GOLD}, {277, 41, 279, 43, GOLD},
                          {297, 41, 299, 43, GOLD}, {281, 35, 283, 37, GOLD}, {284, 38, 292, 46, EMPTY}};
constexpr Patch ROPE[] = {{329, 5, 335, 11, GOLD}, {345, 5, 351, 11, GOLD}, {361, 5, 367, 11, GOLD},
                          {337, 5, 343, 11, EMPTY}, {353, 5, 359, 11, EMPTY}};
constexpr Patch PLATE[] = {{339, 27, 365, 29, ROSE}, {339, 51, 365, 53, ROSE}, {339, 27, 341, 53, ROSE},
                           {363, 27, 365, 53, ROSE}, {343, 31, 361, 49, EMPTY}};
constexpr Patch WAKE[] = {{418, 13, 422, 19, SKY}, {427, 13, 431, 19, SKY}, {408, 13, 416, 19, EMPTY},
                          {424, 13, 425, 19, EMPTY}, {433, 13, 440, 19, EMPTY}};
constexpr Patch CORD[] = {{414, 49, 418, 51, ROSE}, {392, 36, 393, 38, ROSE}, {411, 36, 421, 44, EMPTY},
                          {392, 48, 398, 60, EMPTY}};
constexpr Check CHECKS[] = {
    {"circle", CIRCLE}, {"merged drops", DROPS}, {"badge", BADGE}, {"wave", WAVES}, {"line above the wave", LINE},
    {"ribbon along a curve", TRAIL}, {"closed ribbon", RING}, {"dashes along a ribbon", ROPE},
    {"stroke of a shape", PLATE}, {"wake behind a ship", WAKE}, {"hanging cord", CORD}};

bool matches(const uint8_t* pixel, uint32_t color) {
    for (uint32_t i = 0; i < 4; ++i)
        if (std::abs(int{pixel[i]} - static_cast<int>(color >> (24 - 8 * i) & 0xff)) > 2) return false;
    return true;
}

uint32_t wrong(const std::vector<uint8_t>& pixels, const Patch& patch) {
    uint32_t count = 0;
    for (uint32_t y = patch.top; y < patch.bottom; ++y)
        for (uint32_t x = patch.left; x < patch.right; ++x)
            count += matches(&pixels[std::size_t{4} * (std::size_t{y} * WIDTH + x)], patch.color) ? 0u : 1u;
    return count;
}

} // namespace

bool picture_matches(const std::vector<uint8_t>& pixels) {
    if (pixels.size() != std::size_t{4} * WIDTH * HEIGHT) return false;
    bool ok = true;
    for (const Check& check : CHECKS) {
        uint32_t count = 0;
        for (const Patch& patch : check.patches) count += wrong(pixels, patch);
        std::printf("sdk-shapes: %s: %u wrong pixel(s)\n", check.name, count);
        ok = ok && count == 0;
    }
    return ok;
}
