#include "ribbon_golden_sheet.hpp"

namespace ribbon_golden {
namespace {

using render::RibbonCap;
using render::RibbonJoin;
using render::RibbonStyle;

constexpr uint16_t TEX = field_golden::TEX;

RibbonStyle rolled(RibbonStyle s, float repeat = 0, const render::ShapePaint& fill =
                                                        render::paint_texture(0, -32, -32, 64, 64, 0, 0, TEX, TEX)) {
    s.texture = {true, repeat};
    return painted(s, fill);
}

} // namespace

void add_textures(Sheet& s) {
    const Path straight = {{-21, 0}, {21, 0}};
    s.add("a texture with its proportions", WAVE, rolled(line(12, 0, RibbonJoin::Round)), {0.1});
    s.add("a told repeat under dashes", WAVE, dashed(rolled(line(10, 0), 17.3f), {9, 5}), {-0.15});
    s.add("a repeat that fits a ring", arc(18, 0.4, 2 * PI, 24), ring(rolled(line(11, 0), 25)));
    s.add("a scaled texture", {{-9, 6}, {0, -6}, {8, 6}}, rolled(line(5, 0, RibbonJoin::Bevel, RibbonCap::Square)),
          {0.35, 2.2f});
    s.add("a texture squeezed by the profile", straight, rolled(line(26, 0), 15.1f), {0.5}, {{0.1f, 1}, {0.9f, 0.2f}});
    s.add("a texture of a visible part", CORNER,
          part(rolled(line(14, 0, RibbonJoin::Round, RibbonCap::Round), 19.7f), 0.3f, 0.8f), {-0.2});
    s.add("a cell of an atlas ends with its repeat", straight,
          rolled(line(15, 0), 14, render::paint_texture(0, -32, -32, 64, 64, 1, 1, 2, 2, 0xffc0ffc0)), {-0.6});
    RibbonStyle hard = rolled(line(9, 0, RibbonJoin::Miter, RibbonCap::Square), 11.9f);
    hard.soft = false;
    s.add("a texture with a hard edge", WAVE, hard, {0.25});
}

} // namespace ribbon_golden
