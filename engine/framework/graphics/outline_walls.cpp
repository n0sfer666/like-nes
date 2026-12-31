#include <algorithm>
#include <cstdlib>

#include "outline_probe.hpp"

namespace framework::graphics::outline {

std::vector<Wall> walls_of(const Rim& rim) {
    std::vector<Wall> out;
    for (const std::vector<Corner>& loop : rim)
        for (std::size_t i = 0; i < loop.size(); ++i) {
            const Pt along = loop[(i + 1) % loop.size()].at - loop[i].at;
            out.push_back({loop[i].at, along, unit({along.y, -along.x}), dot(along, along),
                           std::max<int64_t>(1, root(dot(along, along) * Wall::FINE * Wall::FINE))});
        }
    return out;
}

int64_t clearance(const std::vector<Wall>& walls, Pt p) {
    int64_t best = WIDEST;
    for (const Wall& w : walls) {
        const Pt away = p - w.a;
        const int64_t foot = dot(away, w.along);
        if (foot < 0) best = std::min(best, root(dot(away, away)));
        else if (foot <= w.square) best = std::min(best, std::abs(dot(w.normal, away)) / UNIT);
    }
    return std::max<int64_t>(1, best);
}

} // namespace framework::graphics::outline
