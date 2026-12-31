#include <algorithm>
#include <span>
#include <utility>

#include "outline_rim.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int32_t MAX_ROUNDS = 1024;
constexpr int64_t SMALLEST_ROOM = 16;

struct Side {
    Pt a;
    Pt b;
    Corner* from = nullptr;
    Corner* to = nullptr;
    bool bad = false;
};

bool touch(const Side& s, const Side& t) {
    const int32_t ta = sign(turn(s.a, s.b, t.a));
    const int32_t tb = sign(turn(s.a, s.b, t.b));
    const int32_t sa = sign(turn(t.a, t.b, s.a));
    const int32_t sb = sign(turn(t.a, t.b, s.b));
    if (ta * tb < 0 && sa * sb < 0) return true;
    return on_segment(s.a, s.b, t.a) || on_segment(s.a, s.b, t.b) || on_segment(t.a, t.b, s.a) ||
           on_segment(t.a, t.b, s.b);
}

bool follows(const Side& s, const Side& t) {
    if (s.to != t.from || s.b != t.a) return false;
    return turn(s.a, s.b, t.b) != 0 || dot(s.b - s.a, t.b - t.a) > 0;
}

bool still(const Side& s) { return s.from->room == 0 && s.to->room == 0; }

bool strip_folds(const Corner& u, const Corner& v, Pt from, Pt to) {
    if (from == to) return true;
    if (v.room != 0 && turn(u.at, v.at, to) <= 0) return true;
    return u.room != 0 && turn(u.at, to, from) <= 0;
}

bool turned_over(std::span<const Side> ring, const std::vector<Corner>& loop) {
    int64_t drawn = 0;
    int64_t inner = 0;
    for (std::size_t i = 0; i < loop.size(); ++i) drawn += cross(loop[i].at, loop[(i + 1) % loop.size()].at);
    for (const Side& s : ring) inner += cross(s.a, s.b);
    return sign(drawn) != sign(inner);
}

std::vector<Side> sides_of(Rim& rim) {
    std::vector<Side> out;
    for (std::vector<Corner>& loop : rim) {
        const std::size_t first = out.size();
        for (std::size_t i = 0; i < loop.size(); ++i) {
            Corner& u = loop[i];
            Corner& v = loop[(i + 1) % loop.size()];
            const std::vector<Pt> own = u.inset();
            const std::vector<Pt> next = v.inset();
            for (std::size_t k = 0; k + 1 < own.size(); ++k)
                out.push_back({own[k], own[k + 1], &u, &u, turn(u.at, own[k + 1], own[k]) <= 0});
            out.push_back({own.back(), next.front(), &u, &v, strip_folds(u, v, own.back(), next.front())});
        }
        const std::span ring = std::span(out).subspan(first);
        if (turned_over(ring, loop))
            for (Side& s : ring) s.bad = true;
    }
    return out;
}

void mark(std::vector<Side>& sides) {
    std::ranges::sort(sides, {}, [](const Side& s) { return std::min(s.a.x, s.b.x); });
    for (std::size_t i = 0; i < sides.size(); ++i) {
        const int64_t end = std::max(sides[i].a.x, sides[i].b.x);
        for (std::size_t j = i + 1; j < sides.size() && std::min(sides[j].a.x, sides[j].b.x) <= end; ++j) {
            Side& s = sides[i];
            Side& t = sides[j];
            if ((still(s) && still(t)) || follows(s, t) || follows(t, s) || !touch(s, t)) continue;
            s.bad = t.bad = true;
        }
    }
}

bool shrink(const std::vector<Side>& sides) {
    std::vector<Corner*> tight;
    for (const Side& s : sides)
        if (s.bad) tight.insert(tight.end(), {s.from, s.to});
    std::ranges::sort(tight);
    const auto twice = std::ranges::unique(tight);
    tight.erase(twice.begin(), twice.end());
    bool changed = false;
    for (Corner* c : tight) {
        changed = changed || c->room != 0;
        c->room = c->room / 2 < SMALLEST_ROOM ? 0 : c->room / 2;
    }
    return changed;
}

} // namespace

int64_t widest_room(const Corner& c, int64_t wanted) {
    const int64_t room = std::min(wanted, std::min(c.before, c.after) * 15 / 16);
    return room < SMALLEST_ROOM ? 0 : room;
}

void open_rooms(Rim& rim, int64_t wanted) {
    for (std::vector<Corner>& loop : rim)
        for (Corner& c : loop) c.room = widest_room(c, wanted);
}

void settle_rooms(Rim& rim) {
    for (int32_t round = 0; round < MAX_ROUNDS; ++round) {
        std::vector<Side> sides = sides_of(rim);
        mark(sides);
        if (!shrink(sides)) return;
    }
    for (std::vector<Corner>& loop : rim)
        for (Corner& c : loop) c.room = 0;
}

} // namespace framework::graphics::outline
