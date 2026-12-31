#include <algorithm>
#include <functional>
#include <span>
#include <utility>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

int64_t twice_ring(const Ring& r) {
    int64_t sum = 0;
    for (std::size_t i = 0; i < r.size(); ++i) sum += cross(r[i].at, r[(i + 1) % r.size()].at);
    return sum;
}

bool holds(const Ring& r, Pt p) {
    bool in = false;
    for (std::size_t i = 0; i < r.size(); ++i) {
        const Pt a = r[i].at;
        const Pt b = r[(i + 1) % r.size()].at;
        if ((a.y > p.y) == (b.y > p.y)) continue;
        if ((turn(a, b, p) > 0) == (b.y > a.y)) in = !in;
    }
    return in;
}

bool opens_to(const Ring& r, std::size_t i, Pt to) {
    const Pt before = r[(i + r.size() - 1) % r.size()].at;
    const Pt at = r[i].at;
    const Pt after = r[(i + 1) % r.size()].at;
    const int64_t in = turn(before, at, to);
    const int64_t out = turn(at, after, to);
    return turn(before, at, after) > 0 ? in > 0 && out > 0 : in > 0 || out > 0;
}

bool hits(Pt a, Pt b, Pt p, Pt q) {
    const bool p_shared = p == a || p == b;
    const bool q_shared = q == a || q == b;
    if ((!p_shared && on_segment(a, b, p)) || (!q_shared && on_segment(a, b, q))) return true;
    if (p_shared || q_shared) return false;
    if (on_segment(p, q, a) || on_segment(p, q, b)) return true;
    return (turn(a, b, p) > 0) != (turn(a, b, q) > 0) && (turn(p, q, a) > 0) != (turn(p, q, b) > 0);
}

bool clear(const Ring& r, Pt a, Pt b) {
    for (std::size_t i = 0; i < r.size(); ++i)
        if (hits(a, b, r[i].at, r[(i + 1) % r.size()].at)) return false;
    return true;
}

std::size_t rightmost(const Ring& r) {
    return static_cast<std::size_t>(std::ranges::max_element(r, {}, &Node::at) - r.begin());
}

bool join_at(Ring& outer, const std::vector<Ring>& holes, std::size_t which, std::size_t from) {
    const Ring& hole = holes[which];
    const Pt h = hole[from].at;
    std::vector<std::pair<int64_t, std::size_t>> nearest;
    for (std::size_t i = 0; i < outer.size(); ++i) nearest.emplace_back(dot(outer[i].at - h, outer[i].at - h), i);
    std::ranges::make_heap(nearest, std::greater{});
    for (; !nearest.empty(); nearest.pop_back()) {
        std::ranges::pop_heap(nearest, std::greater{});
        const std::size_t to = nearest.back().second;
        const Pt o = outer[to].at;
        if (o == h || !opens_to(outer, to, h) || !opens_to(hole, from, o) || !clear(outer, h, o)) continue;
        if (!std::all_of(holes.begin() + static_cast<std::ptrdiff_t>(which), holes.end(),
                         [&](const Ring& r) { return clear(r, h, o); }))
            continue;
        Ring joined(outer.begin(), outer.begin() + static_cast<std::ptrdiff_t>(to) + 1);
        for (std::size_t i = 0; i <= hole.size(); ++i) joined.push_back(hole[(from + i) % hole.size()]);
        joined.insert(joined.end(), outer.begin() + static_cast<std::ptrdiff_t>(to), outer.end());
        outer = std::move(joined);
        return true;
    }
    return false;
}

bool join(Ring& outer, const std::vector<Ring>& holes, std::size_t which) {
    const Ring& hole = holes[which];
    const std::size_t first = rightmost(hole);
    for (std::size_t from = first; from < hole.size(); ++from)
        if (hole[from].at == hole[first].at && join_at(outer, holes, which, from)) return true;
    return false;
}

struct Island {
    Ring outer;
    int64_t area = 0;
    std::vector<Ring> holes;
};

Island* owner(std::vector<Island>& islands, const Ring& hole, int64_t area) {
    Island* best = nullptr;
    const Pt p = hole[rightmost(hole)].at;
    for (Island& i : islands)
        if (i.area > area && (best == nullptr || i.area < best->area) && holds(i.outer, p)) best = &i;
    return best;
}

} // namespace

bool fill(const std::vector<Ring>& rings, std::vector<uint32_t>& out, Pt& stuck) {
    std::vector<Island> islands;
    for (const Ring& r : rings)
        if (const int64_t area = twice_ring(r); area > 0) islands.push_back({r, area, {}});
    for (const Ring& r : rings) {
        const int64_t area = twice_ring(r);
        if (area > 0) continue;
        stuck = r.front().at;
        Island* home = owner(islands, r, -area);
        if (area == 0 || home == nullptr) return false;
        home->holes.push_back(r);
    }
    for (Island& i : islands) {
        std::ranges::sort(i.holes, [](const Ring& a, const Ring& b) {
            return b[rightmost(b)].at < a[rightmost(a)].at;
        });
        for (std::size_t h = 0; h < i.holes.size(); ++h) {
            stuck = i.holes[h][rightmost(i.holes[h])].at;
            if (!join(i.outer, i.holes, h)) return false;
        }
        stuck = i.outer.front().at;
        const std::size_t first = out.size();
        if (!clip_ears(i.outer, out)) return false;
        shorten_diagonals(i.outer, std::span(out).subspan(first));
    }
    return !out.empty();
}

} // namespace framework::graphics::outline
