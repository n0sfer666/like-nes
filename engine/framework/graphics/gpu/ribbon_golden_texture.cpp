#include <algorithm>
#include <cmath>

#include "ribbon_golden.hpp"

namespace ribbon_golden {
namespace {

constexpr double TOUCH = 1e-3;

double walked_at(const Ribbon& r, const Outline& o, const Hit& hit, Rule rule) {
    const bool endless = r.style.closed && r.style.from == 0 && r.style.to == 1;
    const bool capped = r.style.cap != render::RibbonCap::Butt && rule != Rule::TextureCutAtCap;
    const double at = endless || capped ? hit.walked + TOUCH : std::min(hit.along + TOUCH, o.to - TOUCH);
    return rule == Rule::TextureFromVisible ? at - o.from : at;
}

} // namespace

double repeat_of(const Ribbon& r, double total, Rule rule) {
    const double scale = rule == Rule::UnscaledTexture ? 1 : double{r.place.scale};
    const render::ShapePaint& p = r.style.fill;
    const double natural = double{r.style.width} * double{p.texels[2]} / double{p.texels[3]};
    const double told = double{r.style.texture.repeat};
    const double repeat = std::max((told > 0 ? told : natural) * scale, 1.0);
    if (!r.style.closed || rule == Rule::UnfittedTexture) return repeat;
    return total / std::max(std::round(total / repeat), 1.0);
}

field_golden::Color textured(const Ribbon& r, const Outline& o, const Hit& hit, Rule rule) {
    const double half = rule == Rule::UnsqueezedTexture ? double{r.style.width} / 2 * double{r.place.scale}
                                                        : std::max(raw_half(r, o, hit.along, rule), 0.5);
    const double turn = walked_at(r, o, hit, rule) / o.repeat;
    const double across = hit.away / half * hit.side * (rule == Rule::MirroredTexture ? -1 : 1);
    render::ShapePaint cell = r.style.fill;
    const float unit[] = {0, -1, 1, 2};
    std::ranges::copy(unit, cell.axis);
    return field_golden::painted(cell, {turn - std::floor(turn), across}, field_golden::Rule::Right);
}

} // namespace ribbon_golden
