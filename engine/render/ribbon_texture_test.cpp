#include <algorithm>

#include "ribbon_test_frame.hpp"

namespace {

using namespace render;
using namespace render::ribbon_test;

constexpr float FAR = std::numeric_limits<float>::max();

RibbonStyle rolled(float repeat = 0, float texels_wide = 8, float texels_high = 4) {
    RibbonStyle s = wide();
    s.fill = paint_texture(3, 1, 2, 30, 40, 16, 24, texels_wide, texels_high);
    s.texture = {true, repeat};
    return s;
}

const RibbonShape& last(const Frame& f) { return f.list.shapes().back(); }

bool lies(const RibbonShape& r, float period) {
    return (r.flags & RIBBON_ALONG_PATH) != 0 && r.axis[0] == 0 && r.axis[1] == -0.5f && near(r.axis[2], period) &&
           r.axis[3] == 1;
}

void test_refusals() {
    Frame f;
    uint32_t count = 0;
    for (const float bad : {-1.0f, NONE, ENDLESS, -ENDLESS}) {
        check(!f.push(CORNER, rolled(bad)) && f.list.rejected() == ++count, "a broken repeat is refused");
        RibbonStyle flat = rolled(bad);
        flat.texture.along_path = false;
        check(!f.push(CORNER, flat) && f.list.rejected() == ++count, "even when nothing asks for it");
    }
    RibbonStyle plain = wide();
    plain.texture.along_path = true;
    check(!f.push(CORNER, plain) && f.list.rejected() == ++count, "a colour has nothing to lay along the path");
    plain.fill = paint_gradient({0, 0}, 0xff, {1, 0}, 0xffffffff);
    check(!f.push(CORNER, plain) && f.list.rejected() == ++count, "neither has a gradient");
    check(f.untouched() && f.list.dropped() == 0, "a refusal leaves no trace");
}

void test_plain() {
    Frame f;
    RibbonStyle s = rolled(5);
    s.texture.along_path = false;
    check(f.push(CORNER, s) && (last(f).flags & RIBBON_ALONG_PATH) == 0, "a texture lies over the ribbon unless told");
    const float box[] = {1, 2, 30, 40};
    check(std::ranges::equal(last(f).axis, box), "and keeps its box");
}

void test_repeat() {
    Frame f(64, 16, 16);
    check(f.push(CORNER, rolled()) && lies(last(f), 16), "a picture twice as long as high repeats after two widths");
    check(f.push(CORNER, rolled(0, 2, 8)) && lies(last(f), 2), "a narrow one repeats sooner");
    check(f.push(CORNER, rolled(5)) && lies(last(f), 5), "a told repeat is kept");
    check(f.push(CORNER, rolled(5), {{}, {1, 0}, 3}) && lies(last(f), 5), "in units of the ribbon");
    check(last(f).texels[0] == 16 && last(f).texels[1] == 24 && last(f).texels[2] == 8 && last(f).texels[3] == 4,
          "the picture stays in its cell");
    RibbonStyle part = rolled(5);
    part.from = 0.25f;
    part.to = 0.5f;
    check(f.push(CORNER, part) && lies(last(f), 5), "a part of the path keeps the repeat");
    check(f.push(CORNER, rolled(0.25f)) && lies(last(f), 1), "a repeat is no shorter than a pixel");
    check(f.push(CORNER, rolled(0.25f), {{}, {1, 0}, 2}) && lies(last(f), 0.5f), "as the screen sees it");
    check(f.push(CORNER, rolled(0, FAR, 1)) && std::isfinite(last(f).axis[2]), "the longest picture stays a number");
}

void test_ring() {
    Frame f(64, 16, 16);
    RibbonStyle s = rolled(11);
    s.closed = true;
    check(f.push(CORNER, s) && near(last(f).length, 120) && lies(last(f), 120 / 11.0f), "a ring holds a whole number of repeats");
    s.texture.repeat = 21;
    check(f.push(CORNER, s) && lies(last(f), 20), "the nearest number");
    s.texture.repeat = 500;
    check(f.push(CORNER, s) && lies(last(f), 120), "at least one");
    s.texture.repeat = 0;
    check(f.push(CORNER, s) && lies(last(f), 15), "by the proportions too");
    s.texture.repeat = 11;
    s.to = 0.5f;
    check(f.push(CORNER, s) && lies(last(f), 120 / 11.0f), "a part of a ring keeps the repeat of the ring");
    s.closed = false;
    check(f.push(CORNER, s) && lies(last(f), 11), "an open ribbon keeps the told length");
}

void test_dashes() {
    Frame f;
    RibbonStyle s = rolled(5);
    s.dash = {6, 4};
    check(f.push(CORNER, s) && lies(last(f), 5) && near(last(f).dash[1], 10), "dashes and a texture do not meet");
}

} // namespace

int main() {
    std::printf("ribbon texture: refusals, the repeat and rings\n");
    test_refusals();
    test_plain();
    test_repeat();
    test_ring();
    test_dashes();
    return verdict("render-ribbon-texture");
}
