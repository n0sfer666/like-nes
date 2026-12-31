#include "trim_strip.hpp"

#include <algorithm>
#include <limits>
#include <vector>

namespace framework::graphics {
namespace {

struct Push {
    int64_t before = 0;
    int64_t after = 0;
    int64_t cost = 0;
};

struct Merge {
    Push lo;
    Push hi;
    int64_t cost = std::numeric_limits<int64_t>::max();
};

struct Corner {
    int64_t before, here, after;
    int64_t up, down;
    int64_t above, below;
    int64_t wall;
};

int64_t steps(int64_t lack, int64_t arm, int64_t room) {
    return lack <= 0 ? 0 : std::min(room, (lack + arm - 1) / arm);
}

Push push_from(const Corner& c, int64_t first) {
    const auto lack = [&](int64_t a, int64_t b) {
        return a * c.down + b * c.up - c.here * (c.up + c.down);
    };
    int64_t a = c.before - std::min(first, c.before - c.wall);
    const int64_t b = c.after - steps(lack(a, c.after), c.up, c.after - c.wall);
    a -= steps(lack(a, b), c.down, a - c.wall);
    Push p{a, b, 0};
    p.cost = (c.before - a) * c.above + (c.after - b) * c.below + (c.before + c.here) * c.up +
             (c.here + c.after) * c.down - (a + b) * (c.up + c.down);
    return p;
}

Push best_push(const Corner& c) {
    const int64_t lack = c.before * c.down + c.after * c.up - c.here * (c.up + c.down);
    Push best = push_from(c, 0);
    if (lack <= 0) return best;
    for (const int64_t arm : {c.up + c.down, c.down}) {
        const Push p = push_from(c, (lack + arm - 1) / arm);
        if (p.cost < best.cost) best = p;
    }
    return best;
}

Merge merge_at(const std::vector<TrimLevel>& l, std::size_t i, int32_t width) {
    if (i == 0 || i + 1 >= l.size()) return {};
    const TrimLevel &a = l[i - 1], &k = l[i], &b = l[i + 1];
    const int64_t above = i >= 2 ? a.at - l[i - 2].at : 0;
    const int64_t below = i + 2 < l.size() ? l[i + 2].at - b.at : 0;
    const int64_t up = k.at - a.at, down = b.at - k.at;
    Merge m;
    m.lo = best_push({a.lo, k.lo, b.lo, up, down, above, below, 0});
    m.hi = best_push({-a.hi, -k.hi, -b.hi, up, down, above, below, -int64_t{width}});
    m.cost = m.lo.cost + m.hi.cost;
    return m;
}

std::vector<TrimLevel> outline_of(std::span<const TrimSpan> lines) {
    std::size_t first = 0, last = lines.size();
    while (first < last && lines[first].empty()) ++first;
    while (last > first && lines[last - 1].empty()) --last;
    std::vector<TrimLevel> levels;
    if (first == last) return levels;
    levels.reserve(last - first + 1);
    for (std::size_t y = first; y <= last; ++y) {
        const TrimSpan above = y > first ? lines[y - 1] : TrimSpan{};
        const TrimSpan below = y < last ? lines[y] : TrimSpan{};
        TrimLevel l{static_cast<int32_t>(y), 0, 0};
        if (above.empty() && below.empty()) {
            l.lo = l.hi = (levels.back().lo + levels.back().hi) / 2;
        } else if (above.empty() || below.empty()) {
            const TrimSpan& s = above.empty() ? below : above;
            l.lo = s.lo;
            l.hi = s.hi;
        } else {
            l.lo = std::min(above.lo, below.lo);
            l.hi = std::max(above.hi, below.hi);
        }
        levels.push_back(l);
    }
    return levels;
}

} // namespace

TrimStrip trim_strip(std::span<const TrimSpan> lines, int32_t width) {
    std::vector<TrimLevel> levels = outline_of(lines);
    std::vector<Merge> merges(levels.size());
    for (std::size_t i = 0; i < levels.size(); ++i) merges[i] = merge_at(levels, i, width);
    while (levels.size() > TRIM_LEVELS) {
        const auto best = std::ranges::min_element(merges, {}, &Merge::cost);
        const std::size_t i = static_cast<std::size_t>(best - merges.begin());
        const Merge m = *best;
        levels[i - 1].lo = static_cast<int32_t>(m.lo.before);
        levels[i + 1].lo = static_cast<int32_t>(m.lo.after);
        levels[i - 1].hi = static_cast<int32_t>(-m.hi.before);
        levels[i + 1].hi = static_cast<int32_t>(-m.hi.after);
        levels.erase(levels.begin() + static_cast<std::ptrdiff_t>(i));
        merges.erase(best);
        for (std::size_t j = i < 3 ? 0 : i - 3; j < std::min(levels.size(), i + 3); ++j)
            merges[j] = merge_at(levels, j, width);
    }
    TrimStrip out{};
    if (levels.empty()) return out;
    for (std::size_t i = 0; i < out.size(); ++i) out[i] = levels[std::min(i, levels.size() - 1)];
    return out;
}

} // namespace framework::graphics
