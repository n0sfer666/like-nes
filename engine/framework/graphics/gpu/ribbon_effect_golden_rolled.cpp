#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "field_make.hpp"
#include "ribbon_effect_golden.hpp"

namespace ribbon_effect_golden {
namespace {

constexpr Size CELL{64, 64};
constexpr uint32_t LEFT = 10, TOP = 24, LENGTH = 44, TEXEL = 4, TEX = field_golden::TEX;
constexpr float REPEAT = TEX * TEXEL;

Ribbon strip() {
    Ribbon r{"a rolled texture", {{0, 0}, {LENGTH, 0}}, {{LEFT, TOP + REPEAT / 2}}, {}, {}};
    r.style.width = REPEAT;
    r.style.fill = render::paint_texture(0, 0, 0, 1, 1, 0, 0, TEX, TEX);
    r.style.texture.along_path = true;
    return r;
}

uint32_t wrong_texels(const std::vector<uint8_t>& px, const Ribbon& r, int along, int across, bool endless) {
    constexpr int SIDE = TEX;
    render::ShapePaint cell = r.style.fill;
    const float unit[] = {0, 0, SIDE, SIDE};
    std::ranges::copy(unit, cell.axis);
    uint32_t wrong = 0;
    for (uint32_t y = TOP; y < TOP + TEX * TEXEL; ++y)
        for (uint32_t x = LEFT; x < LEFT + LENGTH; ++x) {
            const int column = static_cast<int>((x - LEFT) / TEXEL % TEX) + along;
            const int row = static_cast<int>((y - TOP) / TEXEL) + across;
            uint8_t want[4];
            std::ranges::copy(field_golden::CLEAR, want);
            if (row >= 0 && row < SIDE && (endless || (column >= 0 && column < SIDE)))
                field_golden::blend(want, field_golden::painted(cell, {(column + SIDE) % SIDE + 0.5, row + 0.5},
                                                                field_golden::Rule::Right), false);
            const std::size_t at = (std::size_t{y} * CELL.w + x) * 4;
            bool same = at + 4 <= px.size();
            for (std::size_t c = 0; same && c < 4; ++c) same = std::abs(int{px[at + c]} - int{want[c]}) <= 2;
            wrong += same ? 0u : 1u;
        }
    return wrong;
}

} // namespace

int check_rolled(GpuContext& gpu, render::RibbonBuild build) {
    Stage s(1, 16);
    if (!expect(s.init(gpu, build), "the stage of the rolled texture is ready")) return 1;
    const Ribbon r = strip();
    bool ok = true;
    const struct {
        int along, across;
    } steps[] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {-2, 1}};
    for (const auto& step : steps) {
        render::ShapeMaterial m = s.use("beside");
        m.params.value[0] = static_cast<float>(step.along), m.params.value[1] = static_cast<float>(step.across);
        s.clear();
        ok = expect(s.push(r, 0, m) && s.close(CELL), "a ribbon with a rolled texture is taken") && ok;
        const std::vector<uint8_t> px = picture(gpu, s, CELL);
        const uint32_t wrong = wrong_texels(px, r, step.along, step.across, true);
        const uint32_t cut = wrong_texels(px, r, step.along, step.across, false);
        std::printf("ribbon-effect-golden: rolled%s: %d,%d: %u wrong, control: cut at the seam %u\n", name_of(build),
                    step.along, step.across, wrong, cut);
        ok = expect(wrong == 0, "a neighbour texel is found across the seam of the repeat and not across the ribbon") && ok;
        ok = expect(step.along == 0 || cut > 100, "a texture cut at the seam diverges") && ok;
    }
    return ok ? 0 : 1;
}

} // namespace ribbon_effect_golden
