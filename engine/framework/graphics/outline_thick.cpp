#include "outline_thick.hpp"

#include <algorithm>
#include <utility>

namespace framework::graphics::outline {
namespace {

constexpr int64_t STEEP = 4;
constexpr int64_t BLUNT_STEEP = 2;

int64_t steepness(const std::vector<Corner>& loop, std::size_t i) {
    const Pt at = loop[i].at;
    const Pt back = unit(loop[(i + loop.size() - 1) % loop.size()].at - at);
    const Pt ahead = unit(loop[(i + 1) % loop.size()].at - at);
    return 2 * dot(back, ahead) > UNIT * UNIT ? STEEP : BLUNT_STEEP;
}

int64_t climb(const std::vector<Corner>& loop, const std::vector<Profile>& sides, std::size_t from, bool forward,
              int64_t base, int64_t widest, int64_t steep) {
    int64_t best = base;
    int64_t gone = 0;
    for (std::size_t n = 0; n < loop.size() && gone <= steep * widest; ++n) {
        const std::size_t side = (forward ? from + n : from + loop.size() - 1 - n) % loop.size();
        const Corner& passed = loop[forward ? side : (side + 1) % loop.size()];
        if (n > 0 && !passed.convex) break;
        const Profile& s = sides[side];
        for (const Probe& p : s.probes)
            if ((p.radius - base) * steep >= gone + (forward ? p.at : s.length - p.at)) best = std::max(best, p.radius);
        gone += s.length;
    }
    return best;
}

int64_t settle(const std::vector<Corner>& loop, const std::vector<Profile>& sides, std::size_t from, bool forward,
               int64_t widest) {
    const Profile& side = sides[forward ? from : (from + loop.size() - 1) % loop.size()];
    const std::size_t count = side.probes.size();
    const int64_t start = side.probes[forward ? 0 : count - 1].radius;
    int64_t low = start;
    for (std::size_t n = 0; n < (count + 1) / 2; ++n) {
        const Probe& p = side.probes[forward ? n : count - 1 - n];
        if ((start - p.radius) * STEEP >= (forward ? p.at : side.length - p.at)) low = std::min(low, p.radius);
    }
    return low < start ? low : climb(loop, sides, from, forward, start, widest, STEEP);
}

void measure_corners(std::vector<Corner>& loop, const std::vector<Profile>& sides) {
    int64_t widest = 0;
    for (const Profile& s : sides)
        for (const Probe& p : s.probes) widest = std::max(widest, p.radius);
    for (std::size_t i = 0; i < loop.size(); ++i) {
        Corner& c = loop[i];
        if (c.convex) {
            const int64_t last = sides[(i + loop.size() - 1) % loop.size()].probes.back().radius;
            const int64_t base = std::max(last, sides[i].probes.front().radius);
            const int64_t steep = steepness(loop, i);
            c.before = c.after = std::max(climb(loop, sides, i, false, base, widest, steep),
                                          climb(loop, sides, i, true, base, widest, steep));
        } else {
            c.before = settle(loop, sides, i, false, widest);
            c.after = settle(loop, sides, i, true, widest);
        }
    }
}

} // namespace

void measure_thickness(Rim& rim, const std::vector<Wall>& walls, int64_t wanted) {
    Prober prober(walls);
    std::size_t first = 0;
    for (std::vector<Corner>& loop : rim) {
        std::vector<Profile> sides;
        for (std::size_t i = 0; i < loop.size(); ++i) sides.push_back(prober.profile(first + i));
        measure_corners(loop, sides);
        std::vector<Corner> all;
        for (std::size_t i = 0; i < loop.size(); ++i) {
            const std::size_t wall = first + i;
            all.push_back(loop[i]);
            const std::vector<Corner> extra = split_wall(prober, wall, walls[wall].normal, sides[i], loop[i],
                                                         loop[(i + 1) % loop.size()], wanted);
            insert_apart(walls, wall, extra, all);
        }
        first += loop.size();
        loop = std::move(all);
    }
}

} // namespace framework::graphics::outline
