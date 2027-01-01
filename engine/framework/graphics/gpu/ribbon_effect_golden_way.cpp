#include "ribbon_effect_golden_way.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "ribbon_golden_plane.hpp"

namespace ribbon_effect_golden {
namespace {

using namespace ribbon_golden;
using render::RibbonCap;
using render::RibbonJoin;

struct Arm {
    Spot at, dir;
    double length = 0, along = 0;
};

struct Range {
    double from = 0, to = 0;
};

std::vector<Arm> arms_of(const Ribbon& r) {
    std::vector<Arm> out;
    double along = 0;
    const std::size_t count = r.path.size();
    for (std::size_t i = 0; i < (r.style.closed ? count : count - 1); ++i) {
        const render::Point a = r.path[i], b = r.path[(i + 1) % count];
        const Spot arm{double{b.x} - double{a.x}, double{b.y} - double{a.y}};
        const double reach = length(arm);
        out.push_back({{a.x, a.y}, times(arm, 1 / reach), reach, along});
        along += reach;
    }
    return out;
}

double total(const std::vector<Arm>& arms) { return arms.back().along + arms.back().length; }

std::optional<Way> on_arm(const Ribbon& r, const Arm& arm, Spot p, Range shown, double edge, bool long_caps) {
    const double inner = r.style.width / 2.0 - edge;
    const Spot q = minus(p, arm.at);
    const double s = dot(q, arm.dir), off = dot(q, normal(arm.dir));
    const double first = std::max(shown.from - arm.along, 0.0), last = std::min(shown.to - arm.along, arm.length);
    if (last <= first || std::abs(off) > inner) return {};
    const double past = std::max(first - s, s - last);
    const bool head = shown.from >= arm.along, tail = shown.to <= arm.along + arm.length;
    const bool capped = !r.style.closed && (s < (first + last) / 2 ? head : tail);
    if (past > 0 && !capped) return {};
    if (capped && r.style.cap == RibbonCap::Butt && past > -edge) return {};
    if (past > 0 && (r.style.cap == RibbonCap::Round ? std::hypot(past, off) : past) > inner) return {};
    return Way{arm.along + (long_caps ? s : std::clamp(s, first, last)), off};
}

std::optional<Way> at_join(const Ribbon& r, const Arm& in, const Arm& out, Spot p, Range shown, double edge) {
    const double along = in.along + in.length;
    const Spot q = minus(p, out.at);
    if (along < shown.from || along > shown.to || dot(q, in.dir) <= 0 || dot(q, out.dir) >= 0) return {};
    const double flat = std::max(std::abs(dot(q, normal(in.dir))), std::abs(dot(q, normal(out.dir))));
    const double away = r.style.join == RibbonJoin::Round ? length(q) : flat;
    if (away > r.style.width / 2.0 - edge) return {};
    return Way{along, cross(in.dir, out.dir) > 0 ? -away : away};
}

} // namespace

double path_length(const Ribbon& ribbon) { return total(arms_of(ribbon)); }

std::optional<Way> way(const Ribbon& r, Spot at, Rule rule) {
    const std::vector<Arm> arms = arms_of(r);
    const double edge = 1.0 / double{r.place.scale};
    const Range shown{double{r.style.from} * total(arms), double{r.style.to} * total(arms)};
    std::optional<Way> best;
    double next = std::numeric_limits<double>::infinity();
    const auto take = [&](const std::optional<Way>& w) {
        if (!w) return;
        const double away = std::abs(w->off), nearest = best ? std::abs(best->off) : next;
        next = std::min(next, std::max(away, nearest));
        if (away < nearest) best = w;
    };
    for (std::size_t i = 0; i < arms.size(); ++i) {
        take(on_arm(r, arms[i], at, shown, edge, rule == Rule::LongCaps));
        if (r.style.closed || i + 1 < arms.size())
            take(at_join(r, arms[i], arms[(i + 1) % arms.size()], at, shown, edge));
    }
    if (!best || next - std::abs(best->off) < edge / 2) return {};
    if (rule == Rule::Mirrored) best->off = -best->off;
    if (rule == Rule::FromVisible) best->along -= shown.from;
    if (rule == Rule::Screen) *best = {best->along / edge, best->off / edge};
    return best;
}

} // namespace ribbon_effect_golden
