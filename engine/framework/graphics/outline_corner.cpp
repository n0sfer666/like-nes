#include <algorithm>
#include <utility>

#include "outline_rim.hpp"

namespace framework::graphics::outline {
namespace {

constexpr int64_t GENTLE = 15130 * UNIT;
constexpr int64_t LONGEST = 4;

Pt times(Pt v, int64_t num, int64_t den) { return {divide(v.x * num, den), divide(v.y * num, den)}; }

Pt right_of(Pt v) { return {v.y, -v.x}; }

Pt left_of(Pt v) { return {-v.y, v.x}; }

Pt halfway(Pt from, Pt to, bool convex) {
    const Pt sum = from + to;
    if (dot(sum, sum) > UNIT) return unit(sum);
    return convex ? left_of(from) : right_of(from);
}

std::vector<Pt> arc(Pt from, Pt to, bool convex) {
    std::vector<Pt> out{from, to};
    for (std::size_t i = 0; i + 1 < out.size();) {
        if (dot(out[i], out[i + 1]) >= GENTLE || out.size() > 16) ++i;
        else out.insert(out.begin() + static_cast<std::ptrdiff_t>(i) + 1, halfway(out[i], out[i + 1], convex));
    }
    for (Pt& p : out) p = times(p, SHAPE_OUT_ONE, UNIT);
    return out;
}

Pt miter(Pt from, Pt to, bool convex) {
    const Pt sum = from + to;
    const int64_t square = dot(sum, sum);
    if (square * LONGEST * LONGEST >= 4 * UNIT * UNIT) return times(sum, 2 * UNIT * SHAPE_OUT_ONE, square);
    return times(halfway(from, to, convex), LONGEST * SHAPE_OUT_ONE, UNIT);
}

Corner corner(Pt before, Pt at, Pt after) {
    const Pt in = unit(right_of(at - before));
    const Pt out = unit(right_of(after - at));
    const bool convex = turn(before, at, after) > 0;
    const Pt tip = miter(in, out, convex);
    Corner c;
    c.at = at;
    c.convex = convex;
    c.outward = {tip};
    c.inward = {tip};
    if (dot(in, out) < GENTLE) (convex ? c.outward : c.inward) = arc(in, out, convex);
    for (Pt& p : c.inward) p = Pt{} - p;
    return c;
}

} // namespace

Pt unit(Pt v) {
    int64_t square = dot(v, v);
    int32_t extra = 0;
    while (square < (int64_t{1} << 60) && square > 0) {
        square <<= 2;
        ++extra;
    }
    const int64_t length = root(square);
    if (length == 0) return {};
    const int32_t lift = std::min(extra, 28);
    const int64_t scale = int64_t{1} << (lift + UNIT_BITS);
    const int64_t size = length >> (extra - lift);
    return {divide(v.x * scale, size), divide(v.y * scale, size)};
}

std::vector<Pt> Corner::inset() const {
    if (room == 0) return {at};
    std::vector<Pt> out;
    for (const Pt way : inward) {
        const Pt p = at + times(way, room, SHAPE_OUT_ONE);
        if (out.empty() || out.back() != p) out.push_back(p);
    }
    return out;
}

Corner straight(Pt at, Pt normal, int64_t thick) {
    const Pt way{divide(normal.x * SHAPE_OUT_ONE, UNIT), divide(normal.y * SHAPE_OUT_ONE, UNIT)};
    return {at, {way}, {Pt{} - way}, true, thick, thick, 0};
}

Rim make_corners(const std::vector<Loop>& loops) {
    Rim rim;
    for (const Loop& l : loops) {
        std::vector<Corner> corners;
        for (std::size_t i = 0; i < l.size(); ++i)
            corners.push_back(corner(l[(i + l.size() - 1) % l.size()], l[i], l[(i + 1) % l.size()]));
        rim.push_back(std::move(corners));
    }
    return rim;
}

} // namespace framework::graphics::outline
