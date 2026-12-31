#include <algorithm>
#include <cstdlib>
#include <optional>
#include <ranges>

#include "outline_thick.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int64_t SLACK = 16;

bool squeezed(const Corner& c, int64_t wanted) { return c.room < widest_room(c, wanted); }

template <std::ranges::input_range Probes>
std::optional<int64_t> first_roomy(const Probes& probes, int64_t enough, int64_t from) {
    for (const Probe& p : probes)
        if (p.radius >= enough && std::abs(p.at - from) >= enough) return p.at;
    return std::nullopt;
}

std::vector<Corner> relief(Prober& prober, std::size_t wall, Pt normal, const Corner& from, const Corner& to,
                           int64_t wanted) {
    const int64_t length = prober.length(wall);
    if (!squeezed(from, wanted) && !squeezed(to, wanted)) return {};
    const Profile side = prober.profile(wall);
    const int64_t most = std::ranges::max(side.probes, {}, &Probe::radius).radius;
    const int64_t enough = most < wanted ? most - most / SLACK : wanted;
    std::vector<Corner> out;
    const auto add = [&](int64_t at) {
        out.push_back(straight(prober.spot(wall, at), normal, from.after + (to.before - from.after) * at / length));
        out.back().room = std::min(widest_room(out.back(), wanted), enough);
    };
    const std::optional<int64_t> first = first_roomy(side.probes, enough, 0);
    const std::optional<int64_t> last = first_roomy(side.probes | std::views::reverse, enough, length);
    if (first && squeezed(from, wanted)) add(*first);
    if (last && squeezed(to, wanted) && (out.empty() || *last > *first)) add(*last);
    return out;
}

} // namespace

bool relieve_corners(Rim& rim, int64_t wanted) {
    const std::vector<Wall> walls = walls_of(rim);
    Prober prober(walls);
    bool changed = false;
    std::size_t wall = 0;
    for (std::vector<Corner>& loop : rim) {
        std::vector<Corner> all;
        for (std::size_t i = 0; i < loop.size(); ++i, ++wall) {
            all.push_back(loop[i]);
            const std::vector<Corner> extra =
                relief(prober, wall, walls[wall].normal, loop[i], loop[(i + 1) % loop.size()], wanted);
            insert_apart(walls, wall, extra, all);
        }
        changed = changed || all.size() != loop.size();
        loop = std::move(all);
    }
    return changed;
}

} // namespace framework::graphics::outline
