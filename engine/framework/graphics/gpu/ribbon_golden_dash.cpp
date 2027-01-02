#include <algorithm>
#include <cmath>

#include "ribbon_golden.hpp"

namespace ribbon_golden {
namespace {

constexpr double TOUCH = 1e-3;
constexpr double WINDOW = 0.5;

double grown(const Ribbon& r, const Outline& o, double along, Rule rule) {
    return std::max(raw_half(r, o, along, rule), 0.5);
}

double boxed(const Ribbon& r, const Outline& o, const Dash& d, double walked, Rule rule) {
    const bool square = r.style.cap == render::RibbonCap::Square && rule != Rule::NoDashCaps;
    const double from = d.from - (square ? grown(r, o, d.from, rule) : 0);
    const double to = d.to + (square ? grown(r, o, d.to, rule) : 0);
    if (!r.style.soft) return walked > from && walked < to ? 1 : 0;
    return std::max(std::min(walked + WINDOW, to) - std::max(walked - WINDOW, from), 0.0);
}

double rounded(const Ribbon& r, const Outline& o, const Dash& d, double walked, double away, Rule rule) {
    if (walked >= d.from && walked <= d.to) return 1;
    const double end = walked < d.from ? d.from : d.to;
    const double out = std::hypot(walked - end, away) - grown(r, o, end, rule);
    return r.style.soft ? std::clamp(0.5 - out, 0.0, 1.0) : (out < 0 ? 1.0 : 0.0);
}

} // namespace

void lay_dashes(const Ribbon& r, double total, bool endless, Rule rule, Outline& o) {
    const render::RibbonDash& told = r.style.dash;
    if (told.gap == 0) return;
    const double scale = rule == Rule::UnscaledDash ? 1 : double{r.place.scale};
    double length = double{told.length} * scale, period = length + double{told.gap} * scale;
    double shift = double{told.shift} * scale * (rule == Rule::DashBackwards ? -1 : 1);
    if (r.style.closed && rule != Rule::UnfittedDash) {
        const double fit = total / std::max(std::round(total / period), 1.0) / period;
        length *= fit, period *= fit, shift *= fit;
    }
    if (rule == Rule::DashFromVisible) shift -= o.from;
    if (r.style.soft && rule != Rule::NoDashFade) o.dash_level = std::min(length, 1.0);
    if (period <= 1 && rule != Rule::NoDashFade) o.dash_level = length / period;
    if (r.style.cap != render::RibbonCap::Butt) o.dash_level = 1;
    o.dash_tone = period <= 1;
    const double low = endless ? -2 * period : o.from, high = endless ? total + 2 * period : o.to;
    const bool cut = r.style.soft && r.style.cap == render::RibbonCap::Butt && rule != Rule::DashPastEnd;
    const double touch = length == 0 ? TOUCH : -TOUCH;
    for (double k = std::floor((low + shift) / period) - 1; k * period - shift <= high + period; ++k) {
        const Dash d{k * period - shift, k * period - shift + length};
        if (rule != Rule::DashPastEnd && (d.from > high + touch || d.to < low - touch)) continue;
        o.dashes.push_back(cut ? Dash{std::max(d.from, low), std::min(d.to, high)} : d);
    }
}

double dashed(const Ribbon& r, const Outline& o, const Hit& hit, double cover, Rule rule) {
    if (r.style.dash.gap == 0 || rule == Rule::NoDash) return cover;
    if (o.dash_tone) return cover * o.dash_level;
    const bool round_caps = r.style.cap == render::RibbonCap::Round && rule != Rule::NoDashCaps;
    double drawn = 0;
    for (const Dash& d : o.dashes) {
        if (round_caps) drawn = std::max(drawn, rounded(r, o, d, hit.walked, hit.away, rule));
        else drawn += boxed(r, o, d, hit.walked, rule);
    }
    return std::min(cover, drawn / o.dash_level) * o.dash_level;
}

} // namespace ribbon_golden
