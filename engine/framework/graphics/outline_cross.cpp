#include <algorithm>
#include <cstdlib>
#include <utility>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int32_t MAX_ROUNDS = 32;

struct Cut {
    std::size_t edge = 0;
    int64_t along = 0;
    Pt at;
    auto operator<=>(const Cut&) const = default;
};

void merge(std::vector<Edge>& edges) {
    for (Edge& e : edges)
        if (e.b < e.a) {
            std::swap(e.a, e.b);
            e.wind = -e.wind;
        }
    std::ranges::sort(edges);
    std::vector<Edge> out;
    for (const Edge& e : edges) {
        if (e.a == e.b) continue;
        if (!out.empty() && out.back().a == e.a && out.back().b == e.b) out.back().wind += e.wind;
        else out.push_back(e);
    }
    std::erase_if(out, [](const Edge& e) { return e.wind == 0; });
    edges = std::move(out);
}

void cut_at(const std::vector<Edge>& edges, std::size_t i, Pt p, std::vector<Cut>& cuts) {
    const Edge& e = edges[i];
    if (p != e.a && p != e.b) cuts.push_back({i, dot(e.b - e.a, p - e.a), p});
}

bool inside_segment(const Edge& e, Pt p) {
    return p != e.a && p != e.b && dot(p - e.a, e.b - e.a) > 0 && dot(p - e.b, e.a - e.b) > 0;
}

bool pulled(const std::vector<Edge>& edges, std::size_t i, Pt end, int64_t doubled_area, std::vector<Cut>& cuts) {
    const Pt along = edges[i].b - edges[i].a;
    if (std::abs(doubled_area) > std::max(std::abs(along.x), std::abs(along.y))) return false;
    if (!inside_segment(edges[i], end)) return false;
    cut_at(edges, i, end, cuts);
    return true;
}

void cross_pair(const std::vector<Edge>& edges, std::size_t i, std::size_t j, std::vector<Cut>& cuts) {
    const Edge& e = edges[i];
    const Edge& f = edges[j];
    if (std::max(e.a.y, e.b.y) < std::min(f.a.y, f.b.y) || std::max(f.a.y, f.b.y) < std::min(e.a.y, e.b.y)) return;
    const int64_t fa = turn(e.a, e.b, f.a);
    const int64_t fb = turn(e.a, e.b, f.b);
    const int64_t ea = turn(f.a, f.b, e.a);
    const int64_t eb = turn(f.a, f.b, e.b);
    if (sign(fa) * sign(fb) < 0 && sign(ea) * sign(eb) < 0) {
        if (pulled(edges, i, f.a, fa, cuts) || pulled(edges, i, f.b, fb, cuts) || pulled(edges, j, e.a, ea, cuts) ||
            pulled(edges, j, e.b, eb, cuts))
            return;
        const Pt along = e.b - e.a;
        const int64_t whole = ea - eb;
        const Pt p{e.a.x + divide(along.x * ea, whole), e.a.y + divide(along.y * ea, whole)};
        cut_at(edges, i, p, cuts);
        cut_at(edges, j, p, cuts);
        return;
    }
    if (fa == 0 && inside_segment(e, f.a)) cut_at(edges, i, f.a, cuts);
    if (fb == 0 && inside_segment(e, f.b)) cut_at(edges, i, f.b, cuts);
    if (eb == 0 && inside_segment(f, e.b)) cut_at(edges, j, e.b, cuts);
}

void split(std::vector<Edge>& edges, std::vector<Cut>& cuts) {
    std::ranges::sort(cuts);
    std::vector<Edge> out;
    std::size_t next = 0;
    for (std::size_t i = 0; i < edges.size(); ++i) {
        Pt from = edges[i].a;
        for (; next < cuts.size() && cuts[next].edge == i; ++next) {
            out.push_back({from, cuts[next].at, edges[i].wind});
            from = cuts[next].at;
        }
        out.push_back({from, edges[i].b, edges[i].wind});
    }
    edges = std::move(out);
}

} // namespace

bool resolve(std::vector<Edge>& edges, Fault& fault) {
    for (int32_t round = 0; round < MAX_ROUNDS; ++round) {
        merge(edges);
        std::vector<Cut> cuts;
        for (std::size_t i = 0; i < edges.size(); ++i) {
            for (std::size_t j = i + 1; j < edges.size() && edges[j].a.x <= edges[i].b.x; ++j)
                cross_pair(edges, i, j, cuts);
            if (edges.size() + cuts.size() <= 2 * MAX_EDGES) continue;
            fault = {"the contours cross into more than " + std::to_string(MAX_EDGES) + " edges", edges[i].a, true, 0};
            return false;
        }
        if (cuts.empty()) {
            if (edges.size() <= MAX_EDGES) return true;
            fault = {"the contours take more than " + std::to_string(MAX_EDGES) + " edges", edges[0].a, true, 0};
            return false;
        }
        const Pt last = cuts.front().at;
        split(edges, cuts);
        if (round + 1 == MAX_ROUNDS) fault = {"the contours cross too densely to separate", last, true, 0};
    }
    return false;
}

} // namespace framework::graphics::outline
