#include <algorithm>
#include <utility>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

bool filled(int32_t wind, Rule rule) { return rule == Rule::EvenOdd ? (wind & 1) != 0 : wind != 0; }

Pt flip(Pt p) { return {p.y, p.x}; }

int32_t wind_beyond(const std::vector<Edge>& edges, std::size_t self, bool upright) {
    const Pt middle = edges[self].a + edges[self].b;
    const Pt from = upright ? flip(middle) : middle;
    int32_t wind = 0;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        if (i == self) continue;
        Pt a = upright ? flip(edges[i].a) : edges[i].a;
        Pt b = upright ? flip(edges[i].b) : edges[i].b;
        if (a.x == b.x) continue;
        const int32_t way = a.x < b.x ? 1 : -1;
        if (way < 0) std::swap(a, b);
        if (from.x < 2 * a.x || from.x >= 2 * b.x) continue;
        if (turn(a + a, b + b, from) < 0) wind += way * edges[i].wind;
    }
    return wind;
}

struct Outgoing {
    const std::vector<Edge>& edges;

    std::pair<std::size_t, std::size_t> range(Pt p) const {
        const auto low = std::ranges::lower_bound(edges, p, {}, &Edge::a);
        const auto high = std::ranges::upper_bound(edges, p, {}, &Edge::a);
        return {static_cast<std::size_t>(low - edges.begin()), static_cast<std::size_t>(high - edges.begin())};
    }

    std::size_t next(std::size_t arrived) const {
        const Pt back = edges[arrived].a - edges[arrived].b;
        const auto [low, high] = range(edges[arrived].b);
        std::size_t best = edges.size();
        for (std::size_t i = low; i < high; ++i)
            if (best == edges.size() || before(back, dir(i), dir(best))) best = i;
        return best;
    }

    Pt dir(std::size_t i) const { return edges[i].b - edges[i].a; }

    static int32_t half(Pt back, Pt d) {
        const int64_t side = cross(back, d);
        return side < 0 || (side == 0 && dot(back, d) < 0) ? 0 : 1;
    }

    static bool before(Pt back, Pt p, Pt q) {
        const int32_t hp = half(back, p);
        const int32_t hq = half(back, q);
        return hp != hq ? hp < hq : cross(p, q) < 0;
    }
};

void drop_straight(Loop& loop) {
    Loop kept;
    for (std::size_t i = 0; i < loop.size(); ++i) {
        const Pt before = kept.empty() ? loop.back() : kept.back();
        if (turn(before, loop[i], loop[(i + 1) % loop.size()]) != 0) kept.push_back(loop[i]);
    }
    loop = std::move(kept);
}

} // namespace

void keep_border(std::vector<Edge>& edges, Rule rule) {
    std::vector<Edge> out;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        const Edge& e = edges[i];
        const bool upright = e.a.x == e.b.x;
        const int32_t beyond = wind_beyond(edges, i, upright);
        const bool far = filled(beyond, rule);
        if (far == filled(beyond + e.wind, rule)) continue;
        if (far != upright) out.push_back({e.a, e.b, 1});
        else out.push_back({e.b, e.a, 1});
    }
    std::ranges::sort(out);
    edges = std::move(out);
}

std::vector<Loop> trace(const std::vector<Edge>& border) {
    const Outgoing out{border};
    std::vector<uint8_t> used(border.size(), 0);
    std::vector<Loop> loops;
    for (std::size_t first = 0; first < border.size(); ++first) {
        Loop loop;
        for (std::size_t at = first; at != border.size() && used[at] == 0; at = out.next(at)) {
            used[at] = 1;
            loop.push_back(border[at].a);
        }
        if (!loop.empty()) loops.push_back(std::move(loop));
    }
    for (Loop& l : loops) drop_straight(l);
    std::erase_if(loops, [](const Loop& l) { return l.size() < 3; });
    return loops;
}

int64_t twice_area(const Loop& loop) {
    int64_t sum = 0;
    for (std::size_t i = 0; i < loop.size(); ++i) sum += cross(loop[i], loop[(i + 1) % loop.size()]);
    return sum;
}

} // namespace framework::graphics::outline
