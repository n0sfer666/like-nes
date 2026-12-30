#include <algorithm>
#include <array>

#include "outline.hpp"

namespace framework::graphics::outline {
namespace {

bool blocks(Pt a, Pt b, Pt c, Pt p) {
    if (p == a || p == b || p == c) return false;
    return turn(a, b, p) >= 0 && turn(b, c, p) >= 0 && turn(c, a, p) >= 0;
}

struct Clipper {
    const Ring& ring;
    std::vector<std::size_t> next;
    std::vector<std::size_t> prev;
    std::vector<std::size_t> blocker;
    std::vector<bool> gone;

    explicit Clipper(const Ring& r)
        : ring(r), next(r.size()), prev(r.size()), blocker(r.size(), r.size()), gone(r.size()) {
        for (std::size_t i = 0; i < r.size(); ++i) {
            next[i] = (i + 1) % r.size();
            prev[i] = (i + r.size() - 1) % r.size();
        }
    }

    bool ear(std::size_t tip) {
        if (blocker[tip] != ring.size() && !gone[blocker[tip]]) return false;
        const Pt a = ring[prev[tip]].at;
        const Pt b = ring[tip].at;
        const Pt c = ring[next[tip]].at;
        if (turn(a, b, c) <= 0) return false;
        for (std::size_t i = next[next[tip]]; i != prev[tip]; i = next[i])
            if (blocks(a, b, c, ring[i].at)) {
                blocker[tip] = i;
                return false;
            }
        return true;
    }

    void emit(std::size_t tip, std::vector<uint32_t>& out) const {
        for (const std::size_t i : std::array{prev[tip], tip, next[tip]}) out.push_back(ring[i].vertex);
    }

    void cut(std::size_t tip) {
        gone[tip] = true;
        next[prev[tip]] = next[tip];
        prev[next[tip]] = prev[tip];
        blocker[prev[tip]] = blocker[next[tip]] = ring.size();
    }
};

} // namespace

bool clip_ears(const Ring& ring, std::vector<uint32_t>& out) {
    if (ring.size() < 3) return false;
    Clipper c(ring);
    std::size_t left = ring.size();
    std::size_t at = 0;
    for (std::size_t idle = 0; left > 3 && idle <= left; ++idle, at = c.next[at]) {
        if (!c.ear(at)) continue;
        c.emit(at, out);
        c.cut(at);
        --left;
        idle = 0;
        at = c.next[at];
    }
    if (left != 3 || !c.ear(at)) return false;
    c.emit(at, out);
    return true;
}

} // namespace framework::graphics::outline
