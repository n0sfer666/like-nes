#include "outline_probe.hpp"

#include <algorithm>

namespace framework::graphics::outline {
namespace {

constexpr int64_t NEARLY_STRAIGHT = UNIT / 32;
constexpr int64_t PROBES = 16;
constexpr std::size_t BUNDLE = 32;

struct Touch {
    Pt from;
    Pt inward;
    int64_t at = 0;
    int64_t length = 1;
};

int64_t beyond(const Wall& w, int64_t area) { return area * (UNIT * Wall::FINE) / w.size; }

int64_t to_point(const Touch& t, const Wall& own, Pt p) {
    const Pt away = p - t.from;
    const int64_t ahead = beyond(own, cross(own.along, p - own.a));
    return ahead <= 0 ? WIDEST : std::min(WIDEST, dot(away, away) * UNIT / (2 * ahead));
}

int64_t to_wall(const Touch& t, const Wall& own, const Wall& w) {
    const int64_t nearest = to_point(t, own, w.a);
    const int64_t area = cross(w.along, own.a - w.a) * t.length + cross(w.along, own.along) * t.at;
    const int64_t height = area <= 0 ? 0 : std::max<int64_t>(1, beyond(w, area / t.length));
    const int64_t closing = UNIT + dot(t.inward, w.normal) / UNIT;
    if (height <= 0 || closing < NEARLY_STRAIGHT) return nearest;
    const int64_t reach = std::min(2 * WIDEST, height / closing);
    const Pt centre{t.from.x + divide(t.inward.x * reach, UNIT), t.from.y + divide(t.inward.y * reach, UNIT)};
    const int64_t foot = dot(centre - w.a, w.along);
    return foot >= 0 && foot <= w.square ? reach : nearest;
}

} // namespace

Prober::Prober(const std::vector<Wall>& walls) : walls_(walls) {
    for (std::size_t i = 0; i < walls.size(); ++i) {
        const Pt a = walls[i].a;
        const Pt b = a + walls[i].along;
        if (i % BUNDLE == 0) boxes_.push_back({a, a});
        Box& box = boxes_.back();
        box.low = {std::min({box.low.x, a.x, b.x}), std::min({box.low.y, a.y, b.y})};
        box.high = {std::max({box.high.x, a.x, b.x}), std::max({box.high.y, a.y, b.y})};
    }
}

int64_t Prober::length(std::size_t own) const { return std::max<int64_t>(1, walls_[own].size / Wall::FINE); }

Pt Prober::spot(std::size_t own, int64_t at) const {
    const Wall& w = walls_[own];
    return {w.a.x + divide(w.along.x * at, length(own)), w.a.y + divide(w.along.y * at, length(own))};
}

int64_t Prober::radius(std::size_t own, int64_t at) {
    const Wall& base = walls_[own];
    const Touch touch{spot(own, at), Pt{} - base.normal, at, length(own)};
    int64_t best = WIDEST;
    const auto meet = [&](std::size_t i) {
        const int64_t r = i == own ? WIDEST : to_wall(touch, base, walls_[i]);
        if (r < best) nearest_ = i;
        best = std::min(best, r);
    };
    meet(nearest_);
    for (std::size_t b = 0; b < boxes_.size(); ++b) {
        const Pt centre{touch.from.x + divide(touch.inward.x * best, UNIT),
                        touch.from.y + divide(touch.inward.y * best, UNIT)};
        const Box& box = boxes_[b];
        if (box.low.x > centre.x + best + 1 || box.high.x < centre.x - best - 1) continue;
        if (box.low.y > centre.y + best + 1 || box.high.y < centre.y - best - 1) continue;
        const std::size_t end = std::min(walls_.size(), (b + 1) * BUNDLE);
        for (std::size_t i = b * BUNDLE; i < end; ++i) meet(i);
    }
    return best == WIDEST ? 1 : std::max<int64_t>(1, best);
}

Profile Prober::profile(std::size_t own) {
    Profile out{length(own), {}};
    std::vector<int64_t> at{out.length / 2};
    if (out.length >= CLOSEST_PROBE && out.length * 2 > radius(own, at.front())) {
        for (int64_t i = 1; i < PROBES; ++i)
            if (i * 2 != PROBES) at.push_back(out.length * i / PROBES);
        for (int64_t near = out.length / (2 * PROBES); near >= CLOSEST_PROBE; near /= 2)
            at.insert(at.end(), {near, out.length - near});
    }
    std::ranges::sort(at);
    for (const int64_t s : at) out.probes.push_back({s, radius(own, s)});
    return out;
}

} // namespace framework::graphics::outline
