#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "field_make.hpp"
#include "live_ribbon.hpp"
#include "ribbon_effect_golden.hpp"

namespace ribbon_effect_golden {
namespace {

constexpr Size CELL{64, 64};
constexpr uint32_t KEPT = 7, WALKED = 12, LOST = WALKED - KEPT, MARGIN = 8;
constexpr float STEP = 5, LEFT = 6, MIDDLE = 32, WIDTH = 12;
constexpr uint32_t COMMON = static_cast<uint32_t>(LEFT + STEP * LOST) + MARGIN;

struct Look {
    const char* name;
    render::RibbonStyle style;
    const char* material = nullptr;
};

std::vector<Look> looks() {
    render::RibbonStyle dashed{.fill = render::paint_solid(0xffcc00ff), .width = WIDTH, .dash = {6, 5, 2}};
    render::RibbonStyle rolled{.fill = render::paint_texture(0, 0, 0, 1, 1, 0, 0, field_golden::TEX, field_golden::TEX),
                               .width = WIDTH};
    rolled.texture = {true, 11};
    const render::RibbonStyle plain{.fill = render::paint_solid(0xffffffff), .width = WIDTH};
    return {{"dashes", dashed}, {"texture", rolled}, {"texture in an effect", rolled, "keep"}, {"way", plain, "way"}};
}

std::vector<uint8_t> drawn(GpuContext& gpu, Stage& s, const Look& look, const render::RibbonPath& path) {
    render::ShapeMaterial m = look.material == nullptr ? render::ShapeMaterial{} : s.use(look.material);
    if (look.material != nullptr && look.style.fill.kind == render::PaintKind::Solid) {
        m.params.value[0] = STEP * WALKED;
        m.params.value[1] = WIDTH * 2;
    }
    s.clear();
    if (!s.list.push(s.draws, 0, path, {{LEFT, MIDDLE}}, look.style, m) || !s.close(CELL)) return {};
    return picture(gpu, s, CELL);
}

uint32_t moved(const std::vector<uint8_t>& whole, const std::vector<uint8_t>& live) {
    if (whole.size() != live.size() || whole.empty()) return CELL.w * CELL.h;
    uint32_t count = 0;
    for (uint32_t y = 0; y < CELL.h; ++y)
        for (uint32_t x = COMMON; x < CELL.w; ++x) {
            const std::size_t at = (std::size_t{y} * CELL.w + x) * 4;
            bool same = true;
            for (std::size_t c = 0; c < 4; ++c) same = same && std::abs(int{whole[at + c]} - int{live[at + c]}) <= 1;
            count += same ? 0u : 1u;
        }
    return count;
}

} // namespace

int check_live(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(1, 16);
    if (!expect(s.init(gpu, build), "the stage of a live ribbon is ready")) return 1;
    std::vector<render::Point> path;
    render::LiveRibbon live(KEPT);
    bool ok = true;
    for (uint32_t i = 0; i < WALKED; ++i) {
        path.push_back({STEP * static_cast<float>(i), 0});
        ok = expect(live.add_point(path.back()), "a live ribbon takes a point") && ok;
    }
    for (const Look& look : looks()) {
        const std::vector<uint8_t> whole = drawn(gpu, s, look, path);
        const uint32_t crept = moved(whole, drawn(gpu, s, look, live.path()));
        const uint32_t control = moved(whole, drawn(gpu, s, look, live.points()));
        std::printf("ribbon-effect-golden: live%s: %s: %u moved, control: the way forgotten %u\n", name_of(build), look.name,
                    crept, control);
        ok = expect(crept == 0, "the pattern of a live ribbon stays where it was drawn") && ok;
        ok = expect(control > 60, "a pattern counted from the oldest point diverges") && ok;
    }
    return ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
