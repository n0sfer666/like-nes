#include <algorithm>
#include <cmath>
#include <numbers>

#include "ribbon_golden.hpp"
#include "ribbon_golden_plane.hpp"

namespace ribbon_golden {
namespace {

constexpr double SAME_POINT = 1.0 / 256;
constexpr double GENTLE = 60.01 * std::numbers::pi / 180;

struct Track {
    std::vector<Spot> at;
    std::vector<Spot> dir;
    std::vector<double> along;
    bool closed = false;

    std::size_t legs() const { return dir.size(); }
    double turn(std::size_t leg, int step) const {
        const auto count = static_cast<int>(legs());
        int from = static_cast<int>(leg) + step;
        if (!closed && (from < 0 || from + 1 >= count)) return 0;
        from = (from + count) % count;
        return angle(dir[static_cast<std::size_t>(from)], dir[static_cast<std::size_t>((from + 1) % count)]);
    }
};

Track track(const Ribbon& r, Rule rule) {
    Track t;
    t.closed = r.style.closed && rule != Rule::OpenLoop;
    for (const render::Point& p : r.path) {
        const Spot at{double{p.x} * double{r.place.scale}, double{p.y} * double{r.place.scale}};
        if (t.at.empty() || length(minus(at, t.at.back())) >= SAME_POINT) t.at.push_back(at);
    }
    while (t.closed && length(minus(t.at.front(), t.at.back())) < SAME_POINT) t.at.pop_back();
    if (t.closed) t.at.push_back(t.at.front());
    double walked = 0;
    for (std::size_t i = 0; i + 1 < t.at.size(); ++i) {
        const Spot arm = minus(t.at[i + 1], t.at[i]);
        t.dir.push_back(times(arm, 1 / length(arm)));
        t.along.push_back(walked);
        walked += length(arm);
    }
    t.along.push_back(walked);
    return t;
}

bool folded(const Track& t, std::size_t leg) {
    double least = GENTLE, most = -GENTLE;
    for (int step = -2; step <= 1; ++step) {
        least = std::min(least, t.turn(leg, step));
        most = std::max(most, t.turn(leg, step));
    }
    const bool bent = t.turn(leg, -1) * t.turn(leg, 0) > 0;
    return bent && least * most >= 0 && least >= -GENTLE && most <= GENTLE;
}

Edge fold(const Track& t, std::size_t leg) {
    const std::size_t count = t.legs();
    const Spot dir = t.dir[leg];
    const Spot before = plus(t.dir[(leg + count - 1) % count], dir), after = plus(dir, t.dir[(leg + 1) % count]);
    const Spot meet = crossing({t.at[leg], normal(before)}, {t.at[leg + 1], normal(after)});
    const Spot side = times(normal(dir), t.turn(leg, 0) > 0 ? 1 : -1);
    return {meet, side, false};
}

void add_strips(const Ribbon& r, const Track& t, const Outline& o, std::size_t leg, double from, double to,
                const std::vector<Edge>& ends, bool open_from, bool open_to, Rule rule, Link& link) {
    const Spot dir = t.dir[leg], side = normal(dir);
    const auto on = [&](double along, double away) {
        return plus(plus(t.at[leg], times(dir, along - t.along[leg])), times(side, away));
    };
    std::vector<double> cuts{from};
    for (const double c : profile_cuts(r, o, rule))
        if (c > cuts.back() && c < to) cuts.push_back(c);
    cuts.push_back(to);
    for (std::size_t i = 0; i + 1 < cuts.size(); ++i) {
        const double a = cuts[i], b = cuts[i + 1], in = (b - a) * 1e-6;
        const double ha = std::max(raw_half(r, o, a + in, rule), 0.5), hb = std::max(raw_half(r, o, b - in, rule), 0.5);
        Part strip{ends, on(a, 0), 0, dir, a, b, 1, dir};
        strip.edges.push_back(through(on(a, ha), on(b, hb), side, true));
        strip.edges.push_back(through(on(a, -ha), on(b, -hb), times(side, -1), true));
        if (i > 0 || !open_from) strip.edges.push_back({on(a, 0), times(dir, -1), false});
        if (i + 2 < cuts.size() || !open_to) strip.edges.push_back({on(b, 0), dir, false});
        link.parts.push_back(std::move(strip));
    }
}

void add_cap(render::RibbonCap cap, Spot at, Spot out, double along, double onward, double half, Link& link) {
    Part part{{{at, times(out, -1), false}}, at, 0, out, along, along, onward, out};
    if (cap == render::RibbonCap::Round) {
        part.radius = half;
    } else {
        const Spot side = normal(out);
        part.edges.push_back({plus(at, times(out, half)), out});
        part.edges.push_back({plus(at, times(side, half)), side});
        part.edges.push_back({plus(at, times(side, -half)), times(side, -1)});
    }
    link.parts.push_back(std::move(part));
}

void add_join(const render::RibbonStyle& style, Spot at, Spot dir, Spot next, double along, double half, Rule rule,
              Link& link) {
    const double turn = angle(dir, next);
    if (std::abs(turn) < 1e-9) return;
    Part part{{{at, times(dir, -1), false}, {at, next, false}}, at, 0, dir, along, along, 0, next};
    if (style.join == render::RibbonJoin::Round) {
        part.radius = half;
        link.parts.push_back(std::move(part));
        return;
    }
    const double outer = turn > 0 ? -1 : 1;
    const Spot from = times(normal(dir), outer), to = times(normal(next), outer);
    const Spot a = plus(at, times(from, half)), b = plus(at, times(to, half));
    part.edges.push_back({a, from});
    part.edges.push_back({b, to});
    const bool parallel = std::abs(std::sin(turn)) < 1e-6 && std::abs(turn) > 1;
    const double reach = parallel ? HUGE_VAL : length(minus(crossing({a, dir}, {b, next}), at));
    const bool pointed = style.join == render::RibbonJoin::Miter &&
                         (rule == Rule::NoMiterLimit || reach <= double{style.miter} * half);
    if (!pointed) part.edges.push_back(through(a, b, dir, true));
    link.parts.push_back(std::move(part));
}

} // namespace

Outline outline(const Ribbon& r, Rule rule) {
    const Track t = track(r, rule);
    const bool endless = t.closed && r.style.from == 0 && r.style.to == 1;
    const double total = t.along.back();
    Outline o;
    o.from = double{r.style.from} * total;
    o.to = double{r.style.to} * total;
    const bool whole = (r.style.along == render::RibbonProfile::Whole) != (rule == Rule::OtherAnchor);
    o.profile_from = whole ? 0 : o.from;
    o.profile_to = whole ? total : o.to;
    const bool butt = r.style.cap == render::RibbonCap::Butt || rule == Rule::NoCaps;
    if (butt && !endless && rule != Rule::NoShortFade) o.fade = std::min(o.to - o.from, 1.0);
    if (r.style.texture.along_path) o.repeat = repeat_of(r, total, rule);
    lay_dashes(r, total, endless, rule, o);
    o.links.resize(t.legs());
    const auto half = [&](double along) { return std::max(raw_half(r, o, along, rule), 0.5); };
    for (std::size_t leg = 0; leg < t.legs(); ++leg) {
        const double from = t.along[leg], to = t.along[leg + 1];
        if (!endless && (o.from >= to || o.to <= from)) continue;
        const bool head = !endless && o.from >= from, tail = !endless && o.to <= to;
        const double first = head ? o.from : from, last = tail ? o.to : to;
        const Spot dir = t.dir[leg], back = times(dir, -1);
        const Spot start = plus(t.at[leg], times(dir, first - from)), stop = plus(t.at[leg], times(dir, last - from));
        std::vector<Edge> ends;
        if (head && butt) ends.push_back({start, back});
        if (tail && butt) ends.push_back({stop, dir});
        if (rule != Rule::NoTrim && folded(t, leg)) ends.push_back(fold(t, leg));
        add_strips(r, t, o, leg, first, last, ends, head && butt, tail && butt, rule, o.links[leg]);
        if (head && !butt) add_cap(r.style.cap, start, back, first, -1, half(first), o.links[leg]);
        if (tail && !butt) add_cap(r.style.cap, stop, dir, last, 1, half(last), o.links[leg]);
        if (tail || (!t.closed && leg + 1 == t.legs())) continue;
        o.links[leg].joined = true;
        add_join(r.style, t.at[leg + 1], dir, t.dir[(leg + 1) % t.legs()], to, half(to), rule, o.links[leg]);
    }
    return o;
}

} // namespace ribbon_golden
