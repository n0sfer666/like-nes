#include <algorithm>
#include <cstdlib>
#include <iterator>

#include "outline_thick.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int64_t GAP = 4;

bool near(const Wall& w, Pt p) {
    const Pt away = p - w.a;
    const Pt past = away - w.along;
    const int64_t foot = dot(away, w.along);
    if (foot <= 0) return dot(away, away) < GAP * GAP;
    if (foot >= w.square) return dot(past, past) < GAP * GAP;
    return std::abs(cross(w.along, away)) * Wall::FINE < GAP * w.size;
}

bool meets(const Wall& w, Pt p) { return w.a == p || w.a + w.along == p; }

bool stands_apart(const std::vector<Wall>& walls, std::size_t own) {
    const Wall& base = walls[own];
    return std::ranges::none_of(walls, [&](const Wall& w) { return !meets(base, w.a) && near(base, w.a); });
}

bool stands_apart(const std::vector<Wall>& walls, std::size_t own, Pt p) {
    return std::ranges::none_of(walls, [&](const Wall& w) { return &w != &walls[own] && near(w, p); });
}

} // namespace

void insert_apart(const std::vector<Wall>& walls, std::size_t own, const std::vector<Corner>& extra,
                  std::vector<Corner>& out) {
    if (extra.empty() || !stands_apart(walls, own)) return;
    std::ranges::copy_if(extra, std::back_inserter(out),
                         [&](const Corner& c) { return stands_apart(walls, own, c.at); });
}

} // namespace framework::graphics::outline
