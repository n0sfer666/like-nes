#include <algorithm>
#include <cstdlib>

#include "outline_rim.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int64_t WIDEST = int64_t{1} << 20;

int64_t to_point(const Corner& c, const Corner& other) {
    if (dot(c.axis, other.axis) >= 0) return WIDEST;
    const Pt away = other.at - c.at;
    const int64_t ahead = dot(c.axis, away);
    if (ahead <= 0) return WIDEST;
    return std::min(WIDEST, dot(away, away) * (UNIT / 2) / ahead);
}

int64_t to_wall(const Corner& c, const Wall& w) {
    const int64_t height = -dot(w.normal, c.at - w.a);
    const int64_t facing = dot(c.axis, w.normal);
    if (height <= 0 || facing <= 0) return WIDEST;
    const int64_t r = std::min(WIDEST, height / (UNIT + facing / UNIT));
    const Pt centre{c.at.x + divide(c.axis.x * r, UNIT), c.at.y + divide(c.axis.y * r, UNIT)};
    const int64_t foot = dot(centre - w.a, w.along);
    return foot >= 0 && foot <= w.square ? r : WIDEST;
}

} // namespace

std::vector<Wall> walls_of(const Rim& rim) {
    std::vector<Wall> out;
    for (const std::vector<Corner>& loop : rim)
        for (std::size_t i = 0; i < loop.size(); ++i) {
            const Corner& to = loop[(i + 1) % loop.size()];
            const Pt along = to.at - loop[i].at;
            out.push_back({loop[i].at, along, unit({along.y, -along.x}), dot(along, along), &loop[i], &to});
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

void measure_thickness(Rim& rim, const std::vector<Wall>& walls) {
    for (std::vector<Corner>& loop : rim)
        for (Corner& c : loop) {
            c.thick = WIDEST;
            for (const Wall& w : walls) {
                c.thick = std::min(c.thick, to_point(c, *w.from));
                if (w.from != &c && w.to != &c) c.thick = std::min(c.thick, to_wall(c, w));
            }
            c.thick = std::max<int64_t>(1, c.thick);
        }
}

} // namespace framework::graphics::outline
