#include "ribbon_golden_once.hpp"
#include "ribbon_golden_sheet.hpp"

namespace ribbon_golden {
namespace {

using render::RibbonCap;
using render::RibbonJoin;
using render::RibbonStyle;

const Path LOOP = {{-22, -14}, {18, 12}, {20, -10}, {-20, 14}};

Path star() {
    Path path;
    for (int i = 0; i < 5; ++i) {
        const double a = 0.2 + PI * 0.8 * i;
        path.push_back({static_cast<float>(19 * std::cos(a)), static_cast<float>(19 * std::sin(a))});
    }
    return path;
}

Path coil() {
    Path path;
    for (int i = 0; i <= 40; ++i) {
        const double a = 0.4 * i, r = 21 - 0.35 * i;
        path.push_back({static_cast<float>(r * std::cos(a)), static_cast<float>(r * std::sin(a))});
    }
    return path;
}

} // namespace

std::vector<Ribbon> once_sheet() {
    Sheet s;
    s.add("crossing itself", LOOP, line(8, 0xffffff80, RibbonJoin::Round));
    s.add("colours along the path", LOOP, line(11, 0xffffffb0, RibbonJoin::Bevel, RibbonCap::Square), {0.3},
          {{0, 1, 0xff2020ff}, {0.5f, 1, 0x20ff20ff}, {1, 1, 0x2020ffff}});
    s.add("a ring over itself", star(), ring(line(7, 0x40c0ff90)), {0.1});
    s.add("turns that touch", coil(), line(7, 0xffb04080, RibbonJoin::Round, RibbonCap::Round));
    s.add("dashes over dashes", LOOP, dashed(line(9, 0x60ff90a0, RibbonJoin::Round, RibbonCap::Butt), {7, 4, 2}), {-0.2});
    s.add("thinner than a pixel", LOOP, line(0.6f, 0xffffffff), {0.15});
    RibbonStyle hard = line(9, 0x208040a0, RibbonJoin::Round);
    hard.soft = false;
    s.add("hard edge", LOOP, hard, {0.45});
    s.add("clear at first", LOOP, hard, {-0.4},
          {{0, 1, 0x20804000}, {0.5f, 1, 0x20804000}, {0.6f, 1, 0xffffffff}, {1, 1, 0xffffffff}});
    s.add("dashes shorter than a pixel", LOOP, dashed(line(9, 0xffffffff, RibbonJoin::Round, RibbonCap::Butt), {0.5f, 2}), {0.25});
    s.add("dashes closer than a pixel", LOOP, dashed(line(9, 0xffffffff, RibbonJoin::Round, RibbonCap::Butt), {0.3f, 0.4f}), {0.35});
    RibbonStyle cloth = painted(
        line(10, 0), render::paint_texture(0, 0, 0, 12, 8, 0, 0, field_golden::TEX, field_golden::TEX, 0xffffffa0));
    cloth.texture = {.along_path = true};
    s.add("texture along the path", LOOP, cloth);
    for (Ribbon& r : s.ribbons) r.style.once = true;
    return s.ribbons;
}

} // namespace ribbon_golden
