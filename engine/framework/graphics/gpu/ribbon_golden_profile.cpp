#include <algorithm>

#include "ribbon_golden.hpp"

namespace ribbon_golden {
namespace {

using field_golden::Color;

struct Mixed {
    render::RibbonStop low, high;
    double part = 0;
};

double place_of(const Outline& o, double along) {
    return std::clamp((along - o.profile_from) / (o.profile_to - o.profile_from), 0.0, 1.0);
}

Mixed mixed(const Ribbon& r, const Outline& o, double along) {
    if (r.stops.empty()) return {};
    const double t = place_of(o, along);
    const auto next = std::ranges::find_if(r.stops, [&](const render::RibbonStop& s) { return double{s.at} > t; });
    if (next == r.stops.begin()) return {r.stops.front(), r.stops.front(), 0};
    const render::RibbonStop& low = *(next - 1);
    if (next == r.stops.end()) return {low, low, 0};
    return {low, *next, (t - double{low.at}) / (double{next->at} - double{low.at})};
}

double full_half(const Ribbon& r, Rule rule) {
    return double{r.style.width} / 2 * (rule == Rule::UnscaledWidth ? 1.0 : double{r.place.scale});
}

} // namespace

double raw_half(const Ribbon& r, const Outline& o, double along, Rule rule) {
    const Mixed m = mixed(r, o, along);
    return full_half(r, rule) * (double{m.low.width} * (1 - m.part) + double{m.high.width} * m.part);
}

Color tint(const Ribbon& r, const Outline& o, double along) {
    const Mixed m = mixed(r, o, along);
    return field_golden::sum(field_golden::scaled(field_golden::unpacked(m.low.rgba), 1 - m.part),
                             field_golden::scaled(field_golden::unpacked(m.high.rgba), m.part));
}

std::vector<double> profile_cuts(const Ribbon& r, const Outline& o, Rule rule) {
    std::vector<double> cuts;
    const double span = o.profile_to - o.profile_from, half = full_half(r, rule);
    for (std::size_t i = 0; i < r.stops.size(); ++i) {
        cuts.push_back(o.profile_from + double{r.stops[i].at} * span);
        if (i == 0) continue;
        const double low = half * double{r.stops[i - 1].width}, high = half * double{r.stops[i].width};
        if ((low - 0.5) * (high - 0.5) >= 0) continue;
        const double part = (0.5 - low) / (high - low);
        const double from = double{r.stops[i - 1].at}, to = double{r.stops[i].at};
        cuts.push_back(o.profile_from + (from + (to - from) * part) * span);
    }
    std::ranges::sort(cuts);
    return cuts;
}

} // namespace ribbon_golden
