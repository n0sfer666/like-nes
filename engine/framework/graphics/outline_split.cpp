#include <algorithm>
#include <cstdlib>
#include <utility>

#include "outline_probe.hpp"
#include "outline_thick.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int64_t SLACK = 4;
constexpr int64_t SHARE = 8;

struct Splitter {
    Prober& prober;
    std::size_t wall = 0;
    int64_t wanted = 0;
    std::vector<Probe> line;
    std::vector<Probe> kept;

    void sharpen() {
        for (std::size_t i = 0; i + 1 < line.size();) {
            const Probe a = line[i];
            const Probe b = line[i + 1];
            const int64_t low = std::min(a.radius, b.radius);
            const bool even = low >= wanted || std::max(a.radius, b.radius) <= 2 * low;
            if (even || b.at - a.at <= std::max(CLOSEST_PROBE, low / SHARE)) {
                ++i;
                continue;
            }
            const int64_t middle = (a.at + b.at) / 2;
            line.insert(line.begin() + static_cast<std::ptrdiff_t>(i) + 1, {middle, prober.radius(wall, middle)});
        }
    }

    void forgive(int64_t thick) {
        std::size_t n = 0;
        int64_t top = 0;
        while (n < line.size() && line[n].radius < thick && line[n].radius >= top - top / SHARE)
            top = std::max(top, line[n++].radius);
        line.erase(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(n));
    }

    void divide_between(std::size_t first, std::size_t last) {
        const Probe a = line[first];
        const Probe b = line[last];
        std::size_t worst = first;
        int64_t most = 0;
        for (std::size_t i = first + 1; i < last; ++i) {
            const int64_t r = line[i].radius;
            const int64_t drawn = a.radius + (b.radius - a.radius) * (line[i].at - a.at) / (b.at - a.at);
            const int64_t low = std::min(r, drawn);
            const int64_t off = std::abs(r - drawn);
            if (low >= wanted || off <= low / SHARE + SLACK) continue;
            const int64_t weight = off * UNIT / (low + SLACK);
            if (weight > most) {
                most = weight;
                worst = i;
            }
        }
        if (worst == first) return;
        divide_between(first, worst);
        kept.push_back(line[worst]);
        divide_between(worst, last);
    }
};

} // namespace

std::vector<Corner> split_wall(Prober& prober, std::size_t wall, Pt normal, const Profile& side, const Corner& from,
                               const Corner& to, int64_t wanted) {
    if (side.probes.size() < 2) return {};
    Splitter s{prober, wall, wanted, side.probes, {}};
    s.sharpen();
    if (from.convex) s.forgive(from.after);
    if (to.convex) {
        std::ranges::reverse(s.line);
        s.forgive(to.before);
        std::ranges::reverse(s.line);
    }
    s.line.insert(s.line.begin(), {0, from.after});
    s.line.push_back({side.length, to.before});
    s.divide_between(0, s.line.size() - 1);
    std::vector<Corner> out;
    for (const Probe& p : s.kept) out.push_back(straight(prober.spot(wall, p.at), normal, p.radius));
    return out;
}

} // namespace framework::graphics::outline
