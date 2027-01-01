#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "field_make.hpp"
#include "ribbon_effect_golden.hpp"
#include "ribbon_effect_golden_way.hpp"
#include "ribbon_golden_plane.hpp"

namespace ribbon_effect_golden {
namespace {

using field_golden::Spot;
using render::RibbonCap;
using render::RibbonJoin;

constexpr Size CELL{64, 64};
constexpr float MIDDLE = 32;

Ribbon ribbon(const char* name, std::vector<render::Point> path, const render::ShapePlace& place,
              const render::RibbonStyle& style) {
    Ribbon r{name, std::move(path), place, style, {}};
    r.style.fill = render::paint_solid(0xffffffff);
    return r;
}

std::vector<Ribbon> ribbons() {
    const render::ShapePlace mid{{MIDDLE, MIDDLE}}, big{{MIDDLE, MIDDLE}, {1, 0}, 2};
    return {ribbon("a turned line", {{-16, 0}, {16, 0}}, {{MIDDLE, MIDDLE}, {0.6f, 0.8f}, 1.5f},
                   {.width = 14, .cap = RibbonCap::Square}),
            ribbon("a miter to the right", {{-20, -10}, {12, -10}, {12, 20}}, mid, {.width = 14}),
            ribbon("a miter to the left", {{-20, 10}, {12, 10}, {12, -20}}, mid, {.width = 14}),
            ribbon("a round corner, scaled", {{-9, 5}, {6, 5}, {6, -8}}, big,
                   {.width = 9, .join = RibbonJoin::Round, .cap = RibbonCap::Round}),
            ribbon("the middle of a path", {{-26, 12}, {0, -12}, {26, 12}}, mid,
                   {.width = 10, .join = RibbonJoin::Round, .cap = RibbonCap::Round, .from = 0.3f, .to = 0.8f}),
            ribbon("a point on a straight line", {{-16, 0}, {-0.505f, 0}, {16, 0}}, mid, {.width = 14}),
            ribbon("a point on an upright line", {{0, -16}, {0, -0.505f}, {0, 16}}, mid, {.width = 14}),
            ribbon("a ring", {{-18, -18}, {18, -18}, {18, 18}, {-18, 18}}, mid, {.width = 12, .closed = true})};
}

struct Count {
    uint32_t judged = 0, wrong = 0;
};

Count judge(const std::vector<uint8_t>& px, const Ribbon& r, double length, double width, Rule rule) {
    Count out;
    for (std::size_t i = 0; i * 4 < px.size(); ++i) {
        const Spot arm{static_cast<double>(i % CELL.w) + 0.5 - double{r.place.at.x},
                       static_cast<double>(i / CELL.w) + 0.5 - double{r.place.at.y}};
        const Spot dir{r.place.dir.x, r.place.dir.y};
        const Spot p = ribbon_golden::times({ribbon_golden::dot(arm, dir), ribbon_golden::dot(arm, ribbon_golden::normal(dir))},
                                            1 / double{r.place.scale});
        const std::optional<Way> w = way(r, p, rule);
        if (!w) continue;
        ++out.judged;
        const double want[2] = {w->along / length, 0.5 + w->off / width};
        bool same = px[i * 4 + 2] == 0;
        for (std::size_t c = 0; c < 2; ++c)
            same = same && std::abs(field_golden::encoded(std::clamp(want[c], 0.0, 1.0)) * 255 - px[i * 4 + c]) < 1.6;
        out.wrong += same ? 0u : 1u;
    }
    return out;
}

} // namespace

int check_path(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(1, 16);
    if (!expect(s.init(gpu, build), "the stage of the path is ready")) return 1;
    bool ok = true;
    const Rule broken[] = {Rule::Mirrored, Rule::FromVisible, Rule::Screen, Rule::LongCaps};
    uint32_t astray[4] = {};
    for (const Ribbon& r : ribbons()) {
        const double length = path_length(r) + 8, width = double{r.style.width} * 2;
        render::ShapeMaterial m = s.use("way");
        m.params.value[0] = static_cast<float>(length), m.params.value[1] = static_cast<float>(width);
        s.clear();
        ok = expect(s.push(r, 0, m) && s.close(CELL), "a ribbon that shows its path is taken") && ok;
        const std::vector<uint8_t> px = picture(gpu, s, CELL);
        const Count right = judge(px, r, length, width, Rule::Right);
        std::printf("ribbon-effect-golden: path%s: %s: %u wrong of %u\n", name_of(build), r.name, right.wrong, right.judged);
        ok = expect(right.wrong == 0 && right.judged > 250, "an effect sees the distance along the path and across it") && ok;
        for (std::size_t i = 0; i < std::size(broken); ++i) astray[i] += judge(px, r, length, width, broken[i]).wrong;
    }
    std::printf("ribbon-effect-golden: path%s: control: mirrored %u, from the visible start %u, in pixels %u, past the cap %u\n",
                name_of(build), astray[0], astray[1], astray[2], astray[3]);
    return expect(std::ranges::all_of(astray, [](uint32_t n) { return n > 40; }), "a broken path diverges") && ok ? 0 : 1;
}

int check_box(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(1, 16);
    if (!expect(s.init(gpu, build), "the stage of the box is ready")) return 1;
    const Ribbon r = ribbon("a box", {{-11, -2}, {9, -2}}, {{MIDDLE, MIDDLE}, {0, 1}, 2}, {.width = 10});
    bool ok = expect(s.push(r, 0, s.use("box")) && s.close(CELL), "a ribbon that shows its box is taken");
    const std::vector<uint8_t> px = picture(gpu, s, CELL);
    uint32_t wrong = 0, judged = 0;
    for (uint32_t y = 11; y < 49; ++y)
        for (uint32_t x = 27; x < 45; ++x, ++judged) {
            const double want[2] = {(y + 0.5 - 10) / 40, (46 - x - 0.5) / 20};
            for (std::size_t c = 0; c < 2; ++c) {
                const int got = px.empty() ? -99 : int{px[(std::size_t{y} * CELL.w + x) * 4 + c]};
                wrong += std::abs(field_golden::encoded(want[c]) * 255 - got) < 1.6 ? 0u : 1u;
            }
        }
    std::printf("ribbon-effect-golden: box%s: %u wrong of %u\n", name_of(build), wrong, judged);
    return expect(wrong == 0, "an effect sees the box of the ribbon as its cell") && ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
