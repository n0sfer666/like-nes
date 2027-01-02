#include "field_make.hpp"
#include "ribbon_golden_baked.hpp"

namespace ribbon_golden {
namespace {

using render::RibbonCap;
using render::RibbonJoin;
using render::RibbonProfile;

const char* const TEXT = "scale|1|4\n"
                         "recipe|cord|gradient|0,0|806040|1,1|40e0ff\nwidth|8\njoin|round\ncap|round\n"
                         "profile|whole|0,0.25|0.5,1,ffcc0080|1,0.5\n"
                         "recipe|wire|solid|ff6030c0\nwidth|10\njoin|miter|1.5\ncap|square\nprofile|visible|0,1|1,0.3\npattern|dash|0|13|7.75\n"
                         "recipe|band|solid|60ff90\nedge|hard\nwidth|5\njoin|bevel\npattern|dash|5|3\n"
                         "recipe|cloth|texture|swatch|0,0,4,4|0,0,1,1|ffffffe0\nwidth|10\n"
                         "recipe|ink|solid|3050ff90\nwidth|4\njoin|round\n"
                         "recipe|rim|gradient|0,0|ff2020|1,0|20ff20\nwidth|1.5\npattern|dash|3|0.15|1\n"
                         "recipe|bark|texture|swatch|0,0,4,4|0,0,1,1|ffffff\nwidth|9\njoin|round\ncap|round\n"
                         "pattern|texture|13.3\npattern|dash|15|12\n"
                         "ribbon|rope|cord\npath|M-22 9L-8 -11L8 10L21 -9\n"
                         "ribbon|hook|wire\npath|M-18 12L2 -12L8 13\n"
                         "ribbon|pair|band\npath|M-22 -16H14 M-12 0H12V16H-12Z\n"
                         "ribbon|loop|cloth\npath|M-15 -13H15V13H-15Z\n"
                         "ribbon|vine|bark\npath|M-22 8L-9 -10L6 9L20 -8\n"
                         "shape|cross|nonzero\nstroke|ink\npath|M-20 -7H20V7H-20Z M-7 -20H7V20H-7Z\n"
                         "shape|plate|evenodd\nstroke|rim\npath|M-11 -9H11V9H-11Z M-5 -4H5V4H-5Z\n";

render::RibbonStyle styled(const render::ShapePaint& fill, float width, RibbonJoin join = RibbonJoin::Miter,
                           float miter = 4, RibbonCap cap = RibbonCap::Butt) {
    render::RibbonStyle s;
    s.fill = fill;
    s.width = width;
    s.join = join;
    s.miter = miter;
    s.cap = cap;
    return s;
}

} // namespace

const char* baked_book() { return TEXT; }

std::vector<BakedWant> baked_sheet() {
    using render::paint_gradient;
    using render::paint_solid;
    render::RibbonStyle cord = styled(paint_gradient({-26, -15}, 0x806040ff, {25, 14}, 0x40e0ffff), 8, RibbonJoin::Round,
                                      4, RibbonCap::Round);
    cord.along = RibbonProfile::Whole;
    render::RibbonStyle band = styled(paint_solid(0x60ff90ff), 5, RibbonJoin::Bevel);
    band.soft = false;
    band.dash = {5, 3};
    render::RibbonStyle wire = styled(paint_solid(0xff6030c0), 10, RibbonJoin::Miter, 1.5f, RibbonCap::Square);
    wire.dash = {0, 13, 7.75f};
    render::RibbonStyle rim = styled(paint_gradient({-11.75f, 0}, 0xff2020ff, {11.75f, 0}, 0x20ff20ff), 1.5f);
    rim.dash = {3, 0.15f, 1};
    const render::ShapePaint cloth = render::paint_texture(0, -20, -18, 40, 36, 0, 0, 4, 4, 0xffffffe0);
    render::RibbonStyle bark = styled(render::paint_texture(0, -30, -30, 60, 60, 0, 0, 4, 4), 9, RibbonJoin::Round, 4,
                                      RibbonCap::Round);
    bark.texture = {true, 13.3f};
    bark.dash = {15, 12};
    return {
        {"rope", 0.2, 1, 0.15f, 0.8f, cord, {{0, 0.25f}, {0.5f, 1, 0xffcc0080}, {1, 0.5f}},
         {{{{-22, 9}, {-8, -11}, {8, 10}, {21, -9}}}}},
        {"hook", -0.4, 1, 0.1f, 0.9f, wire,
         {{0, 1}, {1, 0.3f}}, {{{{-18, 12}, {2, -12}, {8, 13}}}}},
        {"pair", 0.3, 1, 0, 1, band, {},
         {{{{-22, -16}, {14, -16}}}, {{{-12, 0}, {12, 0}, {12, 16}, {-12, 16}}, true}}},
        {"loop", 0, 1, 0, 1, styled(cloth, 10), {}, {{{{-15, -13}, {15, -13}, {15, 13}, {-15, 13}}, true}}},
        {"cross", 0.6, 1, 0, 1, styled(paint_solid(0x3050ff90), 4, RibbonJoin::Round), {},
         {{{{-20, -7}, {-7, -7}, {-7, -20}, {7, -20}, {7, -7}, {20, -7}, {20, 7}, {7, 7}, {7, 20}, {-7, 20}, {-7, 7}, {-20, 7}},
           true}}},
        {"plate", 0.5, 2, 0, 1, rim, {},
         {{{{-11, -9}, {11, -9}, {11, 9}, {-11, 9}}, true}, {{{-5, -4}, {-5, 4}, {5, 4}, {5, -4}}, true}}},
        {"vine", -0.3, 1.1f, 0.05f, 0.95f, bark, {}, {{{{-22, 8}, {-9, -10}, {6, 9}, {20, -8}}}}},
    };
}

} // namespace ribbon_golden
